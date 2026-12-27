// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Controls.h"
#include "LocatorWorld.h"

namespace adanos::g3 {

// Retain only the footprint of each landscape cell. Decode matching meshes on a click.
class MapTerrain {
    struct Cell {
        Path path;
        Pak::Entry entry;
        Vec3 low{10000,10000,10000},high{-10000,-10000,-10000};
    };
    std::vector<Cell> cells;

public:
    size_t size() const { return cells.size(); }

    void load(const Path& folder,HANDLE stop) {
        cells.clear();
        std::map<std::string,std::pair<Path,Pak::Entry>> selected;
        for (const auto& path:layers(folder,"_compiledMesh",false)) {
            Pak pak(path);
            for (const auto& [key,entry]:pak.entries)
                if (key.ends_with(".xnvmsh") && key.find("_landscape_cell_")!=key.npos)
                    selected[key]={path,entry};
        }
        for (const auto& [key,source]:selected) cells.push_back({source.first,source.second});
        std::sort(cells.begin(),cells.end(),[](const Cell& a,const Cell& b) {
            return a.path==b.path ? a.entry.offset<b.entry.offset : a.path<b.path;
        });
        Path current;
        std::ifstream file;
        for (auto& cell:cells) {
            if (stop && WaitForSingleObject(stop,0)!=WAIT_TIMEOUT) return;
            if (cell.path!=current) {
                current=cell.path;
                file=std::ifstream(current,std::ios::binary);
            }
            triangles(Pak::read(file,cell.entry),10000,[&](const auto& face) {
                for (auto v:face) {
                    cell.low=minimum(cell.low,v);
                    cell.high=maximum(cell.high,v);
                }
            });
        }
        std::erase_if(cells,[](const Cell& cell){return cell.low.x>=cell.high.x || cell.low.z>=cell.high.z;});
    }

    std::optional<float> ground(Vec3 point) const {
        auto p=point+worldOrigin;
        std::optional<float> top;
        for (const auto& cell:cells) {
            if (p.x<cell.low.x || p.x>cell.high.x || p.z<cell.low.z || p.z>cell.high.z) continue;
            std::ifstream file(cell.path,std::ios::binary);
            triangles(Pak::read(file,cell.entry),10000,[&](const auto& face) {
                auto a=face[0],b=face[1]-a,c=face[2]-a,d=p-a;
                float normal=b.z*c.x-b.x*c.z;
                if (normal<=1e-8f) return;
                float u=(d.z*c.x-d.x*c.z)/normal;
                float v=(b.z*d.x-b.x*d.z)/normal;
                if (u<0 || v<0 || u+v>1) return;
                float y=a.y+u*b.y+v*c.y-worldOrigin.y;
                if (!top || y>*top) top=y;
            });
        }
        return top;
    }

    void place(Waypoint& target) const {
        if (target.object) return;
        if (auto height=ground(target.point)) target.point.y=*height;
    }
};
} // namespace adanos::g3
