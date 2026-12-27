# SPDX-License-Identifier: MPL-2.0
"""Build local atlas references and coarse line-of-sight grids from a Gothic 3 install."""
from io import BytesIO
from pathlib import Path
import re
import struct
import sys
import zlib

import numpy as np


class Pak:
    def __init__(self, path):
        self.path = path
        self.files = {}
        with path.open('rb') as f:
            header = f.read(48)
            if header[4:8] != b'G3V0':
                raise ValueError(path)
            directory = struct.unpack_from('<Q', header, 24)[0]
            f.seek(directory)
            data = f.read()
        # Paths in the CP 1.75 directory have a length prefix and a 32-byte file descriptor.
        for match in re.finditer(rb'[a-zA-Z0-9_][a-zA-Z0-9_/ .{}-]+\.[a-zA-Z_0-9]+\0', data):
            i = match.start()
            if i < 36 or struct.unpack_from('<I', data, i-4)[0] != len(match[0])-1:
                continue
            offset, length, size, _, codec = struct.unpack_from('<QQQII', data, i-36)
            # The source path may repeat the file name without a second descriptor.
            if offset < 48 or offset+length > directory or codec not in (0, 2) or (not codec and length != size):
                continue
            self.files[match[0][:-1].decode().lower().split('/')[-1]] = offset, length, size, codec

    def read(self, key):
        offset, length, size, codec = self.files[key]
        with self.path.open('rb') as f:
            f.seek(offset)
            data = f.read(length)
        if codec:
            data = zlib.decompress(data)
        if len(data) != size:
            raise ValueError(key)
        return data


def strings(data):
    if not data.startswith(b'GENOMFLE'):
        return
    pos = struct.unpack_from('<I', data, 10)[0]
    count = struct.unpack_from('<I', data, pos+5)[0]
    pos += 9
    for _ in range(count):
        size = struct.unpack_from('<H', data, pos)[0]
        pos += 2
        yield data[pos:pos+size].decode('cp1252', errors='replace')
        pos += size


def layers(folder, stem):
    for extension in ('pak', 'cpt', 'mod', 'nod'):
        path = folder / f'{stem}.{extension}'
        if not path.is_file():
            continue
        yield Pak(path)
        if extension in ('mod', 'nod'):
            for number in range(100):
                path = folder / f'{stem}.{extension[0]}{number:02}'
                if not path.is_file():
                    break
                yield Pak(path)


def polish_names(folder):
    source = next(pak for pak in reversed(list(layers(folder, 'Strings'))) if 'stringtable.ini' in pak.files)
    print('Polish labels:', source.path.name)
    table = source.read('stringtable.ini').decode('utf-16').splitlines()
    languages = next(s[10:].split(';') for s in table if s.startswith('Languages='))
    column = 2 * languages.index('Polish')
    names = {}
    for line in table:
        key, _, translations = line.partition('=')
        if not key.lower().startswith('fo_'):
            continue
        key = key[3:].lower()
        if not (key.startswith(('it_', 'g3_object_interact_', 'arrow', 'bolt')) or
                key.endswith(('arrow','bolt')) or 'chest' in key):
            continue
        fields = translations.split(';')
        if column < len(fields) and fields[column].strip() not in ('', '-'):
            names[key] = fields[column].strip()
    return names


def item_traits(template, names):
    # Version 30 property records use string table indices for both name and type.
    ids = {s: i for i, s in enumerate(names)}

    def field(name, kind, size):
        if name not in ids or kind not in ids:
            return b''
        header = struct.pack('<HHHI', ids[name], ids[kind], 30, size)
        pos = template.find(header)
        return template[pos+10:pos+10+size] if pos>=0 else b''

    use = int.from_bytes(field('UseType', 'bTPropertyContainer<enum gEUseType>', 6)[2:], 'little')
    texture = int.from_bytes(field('Texture', 'bCString', 2), 'little')
    image = names[texture].lower() if texture<len(names) else ''
    bonus = False
    for i in range(1, 7):
        prefix = f'ModAttrib{i}'
        tag = field(prefix+'Tag', 'bCString', 2)
        op = field(prefix+'Op', 'bTPropertyContainer<enum EAttribModOperation>', 6)
        if not tag or not op or int.from_bytes(field(prefix+'Value', 'int', 4), 'little', signed=True) <= 0:
            continue
        index = int.from_bytes(tag, 'little')
        stat = names[index] if index < len(names) else ''
        operation = int.from_bytes(op[2:], 'little')
        if stat and (operation == 1 or (operation == 0 and
                (stat.startswith('PROT_') or stat in ('STR','DEX','INT','SMT','THF','ALC')))):
            bonus = True
            break
    return use, bonus, image.removesuffix('.tga')


def sheet_overrides(folder, gui, icons):
    offsets = {rect[0] for rect in icons.values()}
    sheets = {}
    for layer in layers(folder, 'gui'):
        ext = layer.path.suffix
        if not re.fullmatch(r'\.m\d\d', ext):
            continue
        for key in layer.files.keys() & gui.files.keys():
            base = gui.files[key][0]
            offset, length, _, codec = layer.files[key]
            if base not in offsets or codec or not length:
                continue
            header = layer.read(key)[:128]
            if (header[:4] == b'DDS ' and header[84:88] in (b'DXT1', b'DXT3', b'DXT5')
                    and header[12:20] == gui.read(key)[12:20]):
                sheets[base] = (int(ext[2:]), offset, layer.path.stat().st_size)
    return sheets


def atlas(folder, labels):
    gui = Pak(folder / 'gui.pak')
    data = Pak(folder / 'Library.pak').read('g3.igl')
    names = [name.split('\\')[-1].lower().lstrip('/') for name in strings(data)]
    end = struct.unpack_from('<I', data, 10)[0]
    icons = {}
    for i in range(14, end-19, 2):
        image, sheet, x, y, right, bottom = struct.unpack_from('<HH4I', data, i)
        if max(image, sheet) >= len(names) or not names[image].endswith('.tga'):
            continue
        texture = gui.files.get(names[sheet])
        if not texture or texture[3] or not (x < right <= 1024 and y < bottom <= 1024):
            continue
        name = names[image][:-4]
        if name.startswith(('it_', 'arrow', 'bolt')) or name.endswith(('arrow','bolt')) or name == 'g3_map_world':
            icons[name] = (texture[0], x, y, right-x, bottom-y)
    traits, aliases = {}, {}
    for pak in layers(folder, 'Templates'):
        for key in pak.files:
            if not key.endswith('.tple') or not ('_it_' in key or 'arrow' in key or 'bolt' in key):
                continue
            template = pak.read(key)
            names = list(strings(template))
            if len(names)<2 or key.startswith('_deleted'):
                continue
            # Edited templates can retain the original donor item's strings.
            start = 31 + struct.unpack_from('<I', template, 27)[0]*2
            version62 = template[start+4:start+10] == struct.pack('<IH', 2, 62)
            name_id = struct.unpack_from('<H', template, start+48)[0] if version62 else 1
            if name_id >= len(names):
                continue
            item = names[name_id].lower()
            if not (item.startswith(('it_', 'arrow', 'bolt')) or item.endswith(('arrow','bolt'))):
                continue
            use, bonus, image = item_traits(template, names)
            traits[item] = (use, bonus)
            if image in icons:
                icons[item] = icons[image]
            if version62:
                for offset in (start+8, start+275):
                    if template[offset:offset+2] == struct.pack('<H', 62):
                        aliases['@'+template[offset+4:offset+20].hex()] = item
    for alias, item in aliases.items():
        if item in icons:
            icons[alias] = icons[item]
        if item in labels:
            labels[alias] = labels[item]
    assert icons['it_potion_health'][3:] == (64, 64)
    assert icons['g3_map_world'][3:] == (510, 510)
    assert icons['it_gold_stack_01'] == icons['it_goldstack_01']
    assert icons['@afb494ac7a569f40b12c6aebf0a0d2d6'] == icons['it_potion_health']
    assert traits['it_potion_hpmax'] == (16, True) and traits['it_potion_health'] == (16, False)
    assert traits['it_apple'] == (19, False)
    return gui.path.stat().st_size, icons, sheet_overrides(folder, gui, icons), traits, aliases


def buildings(folder, physics):
    world = Pak(folder / 'Projects_compiled.pak')
    for key in world.files:
        if not key.endswith('_cstat.node'):
            continue
        data = world.read(key)
        if b'.xnvmsh' not in data:
            continue
        names = list(strings(data))
        if 'ResourceFilePath' not in names or 'bCMeshResourceString' not in names:
            continue
        pattern = struct.pack('<HHHI', names.index('ResourceFilePath'),
                              names.index('bCMeshResourceString'), 30, 2)
        for match in re.finditer(re.escape(pattern), data):
            i = match.start()
            idx = struct.unpack_from('<H', data, i+10)[0]
            if i < 218 or idx >= len(names):
                continue
            name = names[idx].lower().split('.')[0] + '_col.xnvmsh'
            if name not in physics.files or 'wallhang' in name or 'clothesline' in name or not re.search(
                    r'house|castle|palisad|tower|_wall|_gate|_hut|_city|_temple|_shed|_village|_fort|_ruin|_bridge|_roof|_mill|_mine_', name):
                continue
            # World matrix and world bounds preceding the mesh property in CStat nodes.
            matrix = np.frombuffer(data, '<f4', 16, i-218).reshape(4, 4)
            if not np.allclose(matrix[:, 3], (0, 0, 0, 1)) or not np.isfinite(matrix).all():
                continue
            if abs(np.linalg.det(matrix[:3, :3])) < 0.01:
                continue
            bounds = np.frombuffer(data, '<f4', 6, i-154).reshape(2, 3)
            if not np.all(bounds[0] < bounds[1]) or not np.all(np.abs(bounds) < 500000):
                continue
            yield name, matrix, bounds


def bookstands(folder):
    # A later archive replaces the entire world node, including its transforms.
    nodes = {key: pak for pak in layers(folder, 'Projects_compiled')
             for key in pak.files if key.endswith(('.node', '.lrentdat'))}
    for key, pak in nodes.items():
        data = pak.read(key)
        if b'g3_object_interact_' not in data.lower():
            continue
        for i, name in enumerate(strings(data)):
            if not re.fullmatch(r'g3_object_interact_(bookstand|stoneplate)_\w+', name.lower()):
                continue
            for match in re.finditer(re.escape(struct.pack('<H', i)), data):
                start = match.end()
                if start+152 > len(data):
                    continue
                # The world matrix precedes the local one, then world bounds.
                world = struct.unpack_from('<16f', data, start)
                if world[3::4] != (0, 0, 0, 1):
                    continue
                low = struct.unpack_from('<3f', data, start+128)
                high = struct.unpack_from('<3f', data, start+140)
                if not all(-500000 < a < b < 500000 and a-1 <= x <= b+1
                           for a, b, x in zip(low, high, world[12:15])):
                    continue
                x, y, z = world[12:15]
                yield struct.pack('<3f96s', x*.01-910, y*.01-53, z*.01+115, index_key(name.lower()))


def triangles(data, limit=500):
    for match in re.finditer(b'NXS\x01MESH', data):
        offset = match.start()
        flags = struct.unpack_from('<I', data, offset+12)[0]
        vertices, faces = struct.unpack_from('<II', data, offset+28)
        start = offset+36
        if not (0 < vertices < 500000 and 0 < faces < 500000):
            continue
        points = np.frombuffer(data, '<f4', vertices*3, start).reshape(-1, 3)
        dtype = 'u1' if flags & 8 else '<u2' if flags & 16 else '<u4'
        indices = np.frombuffer(data, dtype, faces*3, start+vertices*12)
        if indices.max() < vertices and np.isfinite(points).all() and np.abs(points).max() < limit:
            yield points[indices].reshape(-1, 3, 3)


def landscape(folder):
    # Store only upward-facing surfaces. Coordinates in the archive are in metres.
    mesh = Pak(folder / '_compiledMesh.pak')
    for key in mesh.files:
        if not key.endswith('.xnvmsh') or '_landscape_cell_' not in key:
            continue
        for faces in triangles(mesh.read(key), 3200):
            quantized = np.rint(faces*10).astype('<i2')
            a, b, c = quantized.astype(np.float32).transpose(1, 0, 2)
            normal_y = (b[:, 2]-a[:, 2])*(c[:, 0]-a[:, 0]) - (b[:, 0]-a[:, 0])*(c[:, 2]-a[:, 2])
            surface = quantized[normal_y > 0]
            if not len(surface):
                continue
            points = surface.reshape(-1, 3)
            yield struct.pack('<4hI', *points.min(0)[::2], *points.max(0)[::2], len(surface)) + surface.tobytes()


def occupancy(data):
    parts = list(triangles(data))
    if not parts:
        return None
    faces = np.concatenate(parts)
    low = faces.min(axis=(0, 1))
    extent = faces.max(axis=(0, 1)) - low
    cell = max(0.30, float(extent.max())/150)
    shape = np.floor(extent/cell).astype(int) + 2
    grid = np.zeros(shape, dtype=bool)
    # Cover triangle surfaces only. Open doors and the interiors remain passable.
    faces = (faces-low)/cell
    levels = np.ceil(np.log2(np.maximum(1, np.ptp(faces,axis=1).max(axis=1)*2))).astype(int)
    for level in np.unique(levels):
        steps = 1 << level
        u, v = np.tril_indices(steps+1)
        weights = np.array([steps-u, v, u-v], dtype='f').T / steps
        batch = max(1, 150000 // len(u))
        group = faces[levels == level]
        for j in range(0, len(group), batch):
            samples = (weights @ group[j:j+batch]).reshape(-1, 3).astype(int)
            grid[tuple(samples.T)] = True
    return low, cell, shape, np.packbits(grid, bitorder='little').tobytes()


def index_key(key):
    encoded = key.encode('utf-8')
    if len(encoded) >= 96 or b'\0' in encoded:
        raise ValueError(key)
    return encoded


def build(folder, target):
    labels = polish_names(folder)
    size, icons, sheets, traits, aliases = atlas(folder, labels)
    physics = Pak(folder / '_compiledPhysic.pak')
    grids, instances, cache = [], [], {}
    for name, matrix, bounds in buildings(folder, physics):
        if name not in cache:
            grid = occupancy(physics.read(name))
            cache[name] = len(grids) if grid else None
            if grid:
                grids.append(grid)
        idx = cache[name]
        if idx is None:
            continue
        low, cell, shape, _ = grids[idx]
        origin = np.array([910, 53, -115])
        transform = np.linalg.inv(matrix[:3, :3])/cell
        translation = (origin - matrix[3, :3]*.01) @ transform - low/cell
        instances.append(struct.pack('<I18f', idx, *(bounds*.01-origin).ravel(),
                                     *transform.ravel(), *translation))
    if not instances:
        raise ValueError('No buildings found')
    # Validate all mod strings before replacing the previous index.
    with BytesIO() as out:
        out.write(struct.pack('<4s4I', b'AVL2', size, len(icons), len(grids), len(instances)))
        for key, rect in sorted(icons.items()):
            out.write(struct.pack('<96sI4H', index_key(key), *rect))
        for _, _, shape, bits in grids:
            out.write(struct.pack('<3I', *shape))
            out.write(bits)
        out.writelines(instances)
        out.write(struct.pack('<I', len(labels)))
        for key, name in sorted(labels.items()):
            encoded = name.encode('utf-16le')
            if len(encoded) >= 128:
                raise ValueError(key)
            out.write(struct.pack('<96s128s', index_key(key), encoded))
        # Optional tail keeps existing AVL2 readers and their base GUI offsets usable.
        out.write(struct.pack('<4s3I', b'MOD1', len(sheets), len(traits), len(aliases)))
        for offset, values in sorted(sheets.items()):
            out.write(struct.pack('<4I', offset, *values))
        for key, values in sorted(traits.items()):
            out.write(struct.pack('<96sII', index_key(key), *values))
        for key, item in sorted(aliases.items()):
            out.write(struct.pack('<34s96s', key.encode('ascii'), index_key(item)))
        stands = list(bookstands(folder))
        terrain = list(landscape(folder))
        out.write(struct.pack('<4sII', b'MAP1', len(stands), len(terrain)))
        out.writelines(stands)
        out.writelines(terrain)
        print(f'{len(stands)} bookstands, {len(terrain)} terrain sections')
        target.write_bytes(out.getvalue())
    print(f'{len(sheets)} mod sheets, {len(traits)} templates, {len(aliases)} aliases')
    print(f'{len(labels)} Polish labels including template IDs')
    names = sum(not key.startswith('@') for key in icons)
    print(f'{names} names, {len(icons)-names} IDs, {len(grids)} grids, {len(instances)} building instances, {target.stat().st_size} bytes')


if __name__ == '__main__':
    build(Path(sys.argv[1]), Path(sys.argv[2]))
