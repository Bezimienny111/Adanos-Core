# SPDX-License-Identifier: MPL-2.0
"""Read-only Adanos PE/COFF comparison. No code from the examined file runs."""
import argparse
import csv
from hashlib import sha256
from pathlib import Path
import re
import struct
import sys

import pefile

HERE = Path(__file__).resolve().parent
REFERENCE = HERE / 'functions.tsv'
DEFAULT = Path(r'D:\Steam\steamapps\common\Gothic 3\Adanos\adanos.exe')


def functions(data):
    pe = pefile.PE(data=data, fast_load=True)
    if pe.FILE_HEADER.Machine != 0x8664 or pe.OPTIONAL_HEADER.Magic != 0x20b:
        raise ValueError('Oczekiwano PE x64')
    offset = pe.FILE_HEADER.PointerToSymbolTable
    strings = offset + 18 * pe.FILE_HEADER.NumberOfSymbols
    if not offset or strings == offset:
        return {}
    if strings + 4 > len(data):
        raise ValueError('Niepełna tabela COFF')
    end = strings + struct.unpack_from('<I', data, strings)[0]
    if end > len(data) or end < strings + 4:
        raise ValueError('Niepoprawna tabela nazw COFF')
    directory = pe.OPTIONAL_HEADER.DATA_DIRECTORY[3]
    unwind = pe.get_data(directory.VirtualAddress, directory.Size) if directory.Size else b''
    limits = {a: b for a, b, _ in struct.iter_unpack('<III', unwind)}
    result = {}
    while offset < strings:
        name, value, section, kind, _, aux = struct.unpack_from('<8sIhHBB', data, offset)
        offset += 18 * (1 + aux)
        if kind != 0x20 or not 1 <= section <= len(pe.sections):
            continue
        if name[:4] == bytes(4):
            start = strings + int.from_bytes(name[4:], 'little')
            stop = data.find(b'\0', start, end)
            if start < strings + 4 or stop < 0:
                raise ValueError('Niepoprawna nazwa symbolu')
            name = data[start:stop]
        symbol = name.rstrip(b'\0').decode('ascii', errors='replace')
        rva = pe.sections[section - 1].VirtualAddress + value
        # A leaf without an unwind entry has no reliable end address.
        length = limits.get(rva, rva) - rva
        if not 0 <= length <= len(data):
            raise ValueError('Niepoprawny zakres funkcji')
        code = pe.get_data(rva, length) if length else b''
        if len(code) != length:
            raise ValueError('Niepełny zakres funkcji')
        digest = sha256(code).hexdigest() if code else '-'
        result.setdefault(symbol, set()).add((rva, digest))
    return result


def compare(row, candidates):
    if not candidates:
        return 'BRAK', None
    if len(candidates) != 1:
        return 'NIEJEDNOZNACZNA', None
    rva, digest = next(iter(candidates))
    changes = []
    if int(row['RVA'], 16) != rva:
        changes.append('PRZENIESIONA')
    if '-' in (row['SHA256'], digest):
        changes.append('BEZ ZAKRESU')
    elif digest != row['SHA256']:
        changes.append('ZMIANA KODU')
    return ', '.join(changes) or 'OK', (rva, digest)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exe', nargs='?', type=Path, default=DEFAULT)
    parser.add_argument('--export', type=Path, help='Zapisz nową tabelę do osobnego pliku TSV')
    args = parser.parse_args()
    data = args.exe.read_bytes()
    profile = (HERE / 'sdk' / 'AdanosProfile.h').read_text('utf-8')
    expected = re.search(r'#define ADANOS_SHA256 "([0-9a-f]{64})"', profile)[1]
    actual = sha256(data).hexdigest()
    print(f'{args.exe} | {len(data)} B | SHA256 {actual}')
    print('EXE zgodny z profilem' if actual == expected else 'BLOKADA: inna kompilacja')
    symbols = functions(data)
    if not symbols:
        raise ValueError('Brak symboli funkcji COFF. Wymagane porównanie w REA.')
    with REFERENCE.open(encoding='utf-8') as file:
        rows = list(csv.DictReader(file, delimiter='\t'))
    if not rows or len({row['COFF'] for row in rows}) != len(rows):
        raise ValueError('Pusta lub niejednoznaczna tabela odniesienia')
    updated = []
    changed = 0
    no_range = 0
    for row in rows:
        status, match = compare(row, symbols.get(row['COFF']))
        new = f'0x{match[0]:06x}' if match else '-'
        print(f"{row['Modul']:9} {row['RVA']} -> {new:8} {status:18} {row['Funkcja']}")
        if match:
            updated.append(dict(row, RVA=new, SHA256=match[1]))
        if status == 'BEZ ZAKRESU' and match[1] == row['SHA256']:
            no_range += 1
        elif status != 'OK':
            changed += 1
    print(f'{len(updated)}/{len(rows)} jednoznacznych dopasowań, {changed} różnic, {no_range} bez granic kodu.')
    if args.export:
        if len(updated) != len(rows) or not updated:
            raise ValueError('Niepełne dopasowanie. Nie zapisano tabeli.')
        with args.export.open('x', encoding='utf-8', newline='') as file:
            table = csv.DictWriter(file, fieldnames=rows[0].keys(), delimiter='\t', lineterminator='\n')
            table.writeheader()
            table.writerows(updated)
    return 0 if actual == expected and not changed else 1


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, struct.error, pefile.PEFormatError) as error:
        sys.exit(f'Błąd porównania: {error}')
