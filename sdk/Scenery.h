// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "World.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace adanos {

struct Tile {
    uint32_t offset;
    uint16_t x,y,w,h;
    auto operator<=>(const Tile&) const=default;
};

struct Grid {
    uint32_t nx{},ny{},nz{};
    std::vector<uint8_t> bits;

    bool solid(Vec3 p) const {
        if (!(p.x>=0 && p.x<nx && p.y>=0 && p.y<ny && p.z>=0 && p.z<nz)) return false;
        size_t i=(size_t(p.x)*ny+size_t(p.y))*nz+size_t(p.z);
        return (bits[i/8] & (1u<<(i%8)))!=0;
    }
};

struct Building {
    uint32_t grid;
    Vec3 low, high;
    Vec3 transform[3], origin;

    Vec3 local(Vec3 p) const {
        return origin+transform[0]*p.x+transform[1]*p.y+transform[2]*p.z;
    }

    bool blocks(Vec3 from, Vec3 to, float distance, const Grid& voxels) const {
        if (distance<.75f) return false;
        float start=.15f/distance, end=1-.45f/distance;
        auto slab=[&](float a,float b,float lo,float hi) {
            if (std::abs(b-a)<1e-6f) return a>=lo && a<=hi;
            float t0=(lo-a)/(b-a), t1=(hi-a)/(b-a);
            start=std::max(start,std::min(t0,t1));
            end=std::min(end,std::max(t0,t1));
            return start<=end;
        };
        if (!slab(from.x,to.x,low.x,high.x) || !slab(from.z,to.z,low.z,high.z)
            || !slab(from.y,to.y,low.y,high.y)) return false;
        auto a=local(from), ray=local(to)-a;
        float steps=std::sqrt(ray.squared())*(end-start)*2;
        if (!(steps>=0 && steps<4096)) return false;
        int n=int(steps)+1;
        for (int i=0;i<=n;++i)
            if (voxels.solid(a+ray*(start+(end-start)*i/n))) return true;
        return false;
    }
};
static_assert(sizeof(Building)==76 && sizeof(Tile)==12);

// Approximate a person by a vertical cylinder. Ignore the target itself.
inline bool behindPerson(Vec3 from, Vec3 to, Vec3 feet) {
    auto ray=to-from, p=feet-from;
    float length=ray.x*ray.x+ray.z*ray.z;
    if (length<.01f || (to-feet).squared()<.09f) return false;
    float t=(ray.x*p.x+ray.z*p.z)/length;
    if (t<=0 || t>=1) return false;
    auto delta=ray*t-p;
    return delta.y>0 && delta.y<1.88f && delta.x*delta.x+delta.z*delta.z<.1156f;
}

struct Scenery {
    struct Stand { Vec3 point; char name[96]; };
    struct Surface { int16_t minX,minZ,maxX,maxZ; uint32_t count; };
    struct Cell { Surface bounds; std::streamoff offset; };
    using Face=std::array<int16_t,9>;
    static_assert(sizeof(Stand)==108 && sizeof(Surface)==12 && sizeof(Face)==18);
    std::vector<Stand> stands;
    std::vector<Cell> terrain;
    std::filesystem::path indexPath;
    struct Sheet { uint32_t layer, offset, size; };
    struct Traits { uint32_t use; uint16_t bonus,teleport{}; };
    static_assert(sizeof(Traits)==8);
    std::map<uint32_t, Sheet> sheets;
    std::map<std::string, Traits, std::less<>> traits;
    std::map<std::string, std::string, std::less<>> aliases;
    std::map<std::string, Tile, std::less<>> tiles;
    std::map<std::string, std::wstring, std::less<>> labels;
    std::vector<Grid> grids;
    std::vector<Building> buildings;
    uint32_t archiveSize{};

    bool load(const std::filesystem::path& path) {
        std::ifstream in(path,std::ios::binary);
        auto read=[&](auto& v) { return bool(in.read(reinterpret_cast<char*>(&v),sizeof(v))); };
        uint32_t magic, names, count, instances;
        if (!read(magic) || (magic!=0x314c5641 && magic!=0x324c5641) || !read(archiveSize) || !read(names)
            || !read(count) || !read(instances) || names>10000 || count>1000 || instances>30000) return false;
        for (uint32_t i=0;i<names;++i) {
            char name[96];
            Tile tile;
            if (!read(name) || name[95] || !read(tile) || !tile.w || !tile.h ||
                tile.x+tile.w>1024 || tile.y+tile.h>1024) return false;
            tiles.emplace(name,tile);
        }
        grids.resize(count);
        size_t total=0;
        for (auto& g:grids) {
            if (!read(g.nx) || !read(g.ny) || !read(g.nz) || g.nx>160 || g.ny>160 || g.nz>160) return false;
            const size_t size=(g.nx*g.ny*g.nz+7)/8;
            total+=size;
            if (!size || total>64000000) return false;
            g.bits.resize(size);
            if (!in.read(reinterpret_cast<char*>(g.bits.data()),size)) return false;
        }
        buildings.resize(instances);
        for (auto& b:buildings)
            if (!read(b) || b.grid>=count) return false;
        if (magic==0x324c5641) {
            if (!read(names) || names>10000) return false;
            for (uint32_t i=0;i<names;++i) {
                char key[96];
                wchar_t label[64];
                if (!read(key) || key[95] || !read(label) || label[63]) return false;
                labels.emplace(key,label);
            }
        }
        if (in.peek()==EOF) return true;
        uint32_t overrides,items,ids;
        if (!read(magic) || magic!=0x31444f4d || !read(overrides) || !read(items) || !read(ids)
            || overrides>128 || items>10000 || ids>20000) return false;
        for (uint32_t i=0;i<overrides;++i) {
            uint32_t base;
            Sheet sheet{};
            if (!read(base) || !read(sheet) || sheet.layer>99 || sheet.offset>=sheet.size) return false;
            sheets.emplace(base,sheet);
        }
        for (uint32_t i=0;i<items;++i) {
            char key[96];
            Traits value{};
            if (!read(key) || key[95] || !read(value)) return false;
            traits.emplace(key,value);
        }
        for (uint32_t i=0;i<ids;++i) {
            char alias[34],name[96];
            if (!read(alias) || alias[33] || !read(name) || name[95]) return false;
            aliases.emplace(alias,name);
        }
        if (in.peek()==EOF) return true;
        uint32_t sections;
        if (!read(magic) || magic!=0x3150414d || !read(count) || count>4096 ||
            !read(sections) || sections>16000) return false;
        stands.resize(count);
        for (auto& s:stands)
            if (!read(s) || s.name[95] || !(s.point.squared()<1e8f)) return false;
        indexPath=path;
        for (uint32_t i=0;i<sections;++i) {
            Surface bounds;
            if (!read(bounds) || !bounds.count || bounds.count>500000) return false;
            terrain.push_back({bounds,in.tellg()});
            if (!in.seekg(std::streamoff(bounds.count)*sizeof(Face)-1,std::ios::cur) || in.get()==EOF)
                return false;
        }
        return true;
    }

    // A pin on a blank part of the map uses the highest landscape surface.
    // Read only matching cells, once on right-click, never on a HUD frame.
    std::optional<float> ground(Vec3 point) const {
        float x=(point.x+910)*10,z=(point.z-115)*10;
        std::optional<float> top;
        std::ifstream in;
        std::vector<Face> faces;
        for (const auto& cell:terrain) {
            const auto& b=cell.bounds;
            if (x<b.minX || x>b.maxX || z<b.minZ || z>b.maxZ) continue;
            if (!in.is_open()) in.open(indexPath,std::ios::binary);
            faces.resize(b.count);
            if (!in.seekg(cell.offset) || !in.read(reinterpret_cast<char*>(faces.data()),b.count*sizeof(Face)))
                return {};
            for (const auto& f:faces) {
                float bx=float(f[3]-f[0]),bz=float(f[5]-f[2]),cx=float(f[6]-f[0]),cz=float(f[8]-f[2]);
                float det=bx*cz-bz*cx;
                if (!det) continue;
                float u=((x-f[0])*cz-(z-f[2])*cx)/det;
                float v=((z-f[2])*bx-(x-f[0])*bz)/det;
                if (u<0 || v<0 || u+v>1) continue;
                float y=(f[1]+u*(f[4]-f[1])+v*(f[7]-f[1]))*.1f-53;
                if (!top || y>*top) top=y;
            }
        }
        return top;
    }

    bool blocked(Vec3 eye, Vec3 point, float distance) const {
        for (const auto& building:buildings)
            if (building.blocks(eye,point,distance,grids[building.grid])) return true;
        return false;
    }
};

// WorldTopLeft and WorldBottomRight in It_Map_World, converted from cm to scene metres.
struct MapPoint { float u,v; };
inline constexpr float mapWidth=3576.5475f, mapWest=-3274.15875f, mapNorth=1826.27875f;
inline MapPoint onMap(Vec3 point) {
    return {(point.x-mapWest)/mapWidth,(mapNorth-point.z)/mapWidth};
}
inline Vec3 fromMap(MapPoint point) {
    return {mapWest+point.u*mapWidth,0,mapNorth-point.v*mapWidth};
}

} // namespace adanos
