// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "LocatorData.h"
#include <DirectXMath.h>

namespace adanos::g3 {

inline Vec3 minimum(Vec3 a,Vec3 b) {
    return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};
}
inline Vec3 maximum(Vec3 a,Vec3 b) {
    return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};
}

struct Collision {
    Vec3 low{500,500,500};
    float cell{};
    uint32_t index=UINT32_MAX;
};

template<class Visit>
inline void triangles(Bytes data,float limit,Visit visit) {
    size_t remaining=500000;
    for (size_t pos=0;(pos=data.find("NXS\1MESH",pos))!=data.npos;pos+=8) {
        auto flags=get<uint32_t>(data,pos+12);
        auto points=get<uint32_t>(data,pos+28),count=get<uint32_t>(data,pos+32);
        if (!points || points>=500000 || !count || count>=500000) continue;
        size_t stride=flags&8 ? 1 : flags&16 ? 2 : 4;
        size_t indices=pos+36+points*sizeof(Vec3);
        if (indices+count*3*stride>data.size() || count>remaining) continue;
        remaining-=count;
        for (unsigned i=0;i<count;++i) {
            std::array<Vec3,3> face;
            bool valid=true;
            for (auto& vertex:face) {
                unsigned id=stride==1 ? get<uint8_t>(data,indices) :
                            stride==2 ? get<uint16_t>(data,indices) : get<uint32_t>(data,indices);
                indices+=stride;
                vertex=get<Vec3>(data,pos+36+size_t(id)*sizeof(Vec3));
                valid=valid && id<points && std::abs(vertex.x)<limit && std::abs(vertex.y)<limit && std::abs(vertex.z)<limit;
            }
            if (valid) visit(face);
        }
    }
}

// Only wall surfaces occupy cells so open doors and interiors stay passable.
inline Collision voxelize(Scenery& scene,Bytes data) {
    Collision result;
    Vec3 high{-500,-500,-500};
    std::vector<std::array<Vec3,3>> faces;
    triangles(data,500,[&](const auto& face) {
        faces.push_back(face);
        for (auto v:face) {
            result.low=minimum(result.low,v);
            high=maximum(high,v);
        }
    });
    if (faces.empty() || scene.grids.size()>=1000) return result;
    auto extent=high-result.low;
    result.cell=std::max(.30f,std::max({extent.x,extent.y,extent.z})/150.f);
    Grid grid;
    grid.nx=uint32_t(extent.x/result.cell)+2;
    grid.ny=uint32_t(extent.y/result.cell)+2;
    grid.nz=uint32_t(extent.z/result.cell)+2;
    grid.bits.resize((grid.nx*grid.ny*grid.nz+7)/8);
    size_t samples=0;
    for (auto [a,b,c]:faces) {
        auto span=maximum(a,maximum(b,c))-minimum(a,minimum(b,c));
        unsigned n=1;
        while (n*result.cell<2*std::max({span.x,span.y,span.z})) n*=2;
        samples+=(n+1)*(n+2)/2;
        if (samples>16000000) return result;
        auto u=(b-a)*(1.f/(result.cell*n)),v=(c-a)*(1.f/(result.cell*n));
        auto origin=(a-result.low)*(1.f/result.cell);
        for (unsigned i=0;i<=n;++i) {
            auto row=origin+u*float(i);
            for (unsigned j=0;j<=n-i;++j) {
                auto p=row+v*float(j);
                size_t bit=(size_t(p.x)*grid.ny+size_t(p.y))*grid.nz+size_t(p.z);
                if (bit/8<grid.bits.size()) grid.bits[bit/8]|=uint8_t(1u<<(bit%8));
            }
        }
    }
    result.index=uint32_t(scene.grids.size());
    scene.grids.push_back(std::move(grid));
    return result;
}

inline constexpr Vec3 worldOrigin{910,53,-115};
inline bool worldBounds(Vec3 low,Vec3 high) {
    return low.x<high.x && low.y<high.y && low.z<high.z &&
        low.x>-500000 && low.y>-500000 && low.z>-500000 &&
        high.x<500000 && high.y<500000 && high.z<500000;
}

inline void buildings(Scenery& scene,Bytes data,const std::vector<Bytes>& names,
                      std::map<std::string,Pak*>& meshes,std::map<std::string,Collision>& cache) {
    using namespace DirectX;
    auto pattern=property(names,"ResourceFilePath","bCMeshResourceString",2);
    if (pattern.empty()) return;
    for (size_t i=218;(i=data.find(pattern,i))!=data.npos;i+=pattern.size()) {
        auto id=get<uint16_t>(data,i+10);
        if (id>=names.size() || i+12>data.size()) continue;
        auto name=lower(names[id].substr(0,names[id].find('.')))+"_col.xnvmsh";
        auto mesh=meshes.find(name);
        if (mesh==meshes.end() || name.find("wallhang")!=name.npos || name.find("clothesline")!=name.npos) continue;
        constexpr Bytes parts[]={"house","castle","palisad","tower","_wall","_gate","_hut","_city",
            "_temple","_shed","_village","_fort","_ruin","_bridge","_roof","_mill","_mine_"};
        if (std::none_of(std::begin(parts),std::end(parts),[&](Bytes s){return name.find(s)!=name.npos;})) continue;
        auto mat=get<XMFLOAT4X4>(data,i-218);
        auto low=get<Vec3>(data,i-154),high=get<Vec3>(data,i-142);
        if (mat._14 || mat._24 || mat._34 || mat._44!=1 || !worldBounds(low,high)) continue;
        auto matrix=XMLoadFloat4x4(&mat);
        if (XMMatrixIsNaN(matrix) || XMMatrixIsInfinite(matrix) ||
            std::abs(XMVectorGetX(XMMatrixDeterminant(matrix)))<.01f) continue;
        auto [it,added]=cache.try_emplace(name);
        if (added) it->second=voxelize(scene,mesh->second->read(name));
        const auto& collision=it->second;
        if (collision.index==UINT32_MAX || scene.buildings.size()>=30000) continue;
        Building b{collision.index,low*.01f-worldOrigin,high*.01f-worldOrigin,{},{}};
        auto inverse=XMMatrixInverse(nullptr,matrix);
        if (XMMatrixIsNaN(inverse) || XMMatrixIsInfinite(inverse)) continue;
        for (int j=0;j<3;++j) {
            XMFLOAT3 row;
            XMStoreFloat3(&row,inverse.r[j]);
            b.transform[j]=Vec3{row.x,row.y,row.z}*(1.f/collision.cell);
        }
        b.origin=b.local(worldOrigin-Vec3{mat._41,mat._42,mat._43}*.01f)-collision.low*(1.f/collision.cell);
        scene.buildings.push_back(b);
    }
}

struct Locations {
    using Points=std::map<std::string,std::vector<Vec3>,std::less<>>;
    Points areas,enclaves;

    static std::string entrance(const std::string& id) {
        // The Nordmar mine is underground. Its gathering point is by Reto.
        if (id=="nrd_bigmine") return "fp_hammer_mine";
        return "teleport_"+id;
    }

    void placeEnclaves(const auto& terrain) {
        for (auto& [id,points]:enclaves) {
            // Town anchors can float above buildings or underground camps.
            // Prefer a nearby authored arrival point over an arbitrary roof.
            auto it=areas.find(entrance(id));
            for (auto& point:points) {
                if (it!=areas.end() && it->second.size()==1) {
                    const auto delta=it->second.front()-point;
                    if (delta.x*delta.x+delta.z*delta.z<100.f*100.f) {
                        point=it->second.front();
                        continue;
                    }
                }
                if (auto height=terrain.ground(point)) point.y=*height;
            }
        }
    }
};

inline void stands(Scenery& scene,Bytes data,const std::vector<Bytes>& names,Locations* locations=nullptr) {
    for (size_t i=0;i<names.size();++i) {
        if (names[i].size()>=96 || names[i].empty()) continue;
        auto name=lower(names[i]);
        bool standName=name.starts_with("g3_object_interact_bookstand_") ||
                       name.starts_with("g3_object_interact_stoneplate_");
        const bool enclave=locations && locations->enclaves.contains(name);
        const bool area=locations && locations->areas.contains(name);
        if (!standName && !enclave && !area) continue;
        uint16_t index=uint16_t(i);
        Bytes key(reinterpret_cast<const char*>(&index),2);
        for (size_t p=0;(p=data.find(key,p))!=data.npos && p+154<=data.size();p+=2) {
            auto m=get<DirectX::XMFLOAT4X4>(data,p+2);
            if (m._14 || m._24 || m._34 || m._44!=1) continue;
            auto low=get<Vec3>(data,p+130),high=get<Vec3>(data,p+142);
            Vec3 pos{m._41,m._42,m._43};
            const auto point=pos*.01f-worldOrigin;
            if (!(point.squared()<1e8f)) continue;
            // Enclave anchors have coincident bounds. Ignore actors with the same name.
            if (enclave && (low-high).squared()==0 && (pos-low).squared()<.01f && pos.squared()>1.f) {
                auto& list=locations->enclaves.at(name);
                if (list.size()<32) list.push_back(point);
                continue;
            }
            if (!worldBounds(low,high) || !(m._41>=low.x-1 && m._41<=high.x+1 &&
                m._42>=low.y-1 && m._42<=high.y+1 && m._43>=low.z-1 && m._43<=high.z+1)) continue;
            if (area) {
                auto& list=locations->areas.at(name);
                if (list.size()<32) list.push_back(point);
            }
            if (!standName) continue;
            if (scene.stands.size()>=4096) return;
            Scenery::Stand stand{Vec3{m._41,m._42,m._43}*.01f-worldOrigin,{}};
            std::memcpy(stand.name,name.data(),name.size());
            scene.stands.push_back(stand);
        }
    }
}

inline void world(Scenery& scene,const Path& folder,bool baseOnly,HANDLE stop,bool walls,Locations* locations=nullptr) {
    std::vector<std::unique_ptr<Pak>> archives;
    std::map<std::string,Pak*> nodes,meshes;
    for (const std::string stem:{"Projects_compiled","_compiledPhysic"}) {
        if (!walls && stem=="_compiledPhysic") continue;
        for (const auto& layer:layers(folder,stem,baseOnly)) {
            auto& pak=archives.emplace_back(std::make_unique<Pak>(layer));
            for (const auto& [key,entry]:pak->entries) {
                if (key.ends_with(".xnvmsh")) meshes[key]=pak.get();
                if (!walls && key.ends_with("_cstat.node")) continue;
                if (key.ends_with(".node") || key.ends_with(".lrentdat"))
                    nodes[key]=pak.get();
            }
        }
    }
    // Read each winning entry once, in disk order even when mods replace nodes.
    struct Node { Pak* pak; Pak::Entry entry; bool staticMesh; };
    std::vector<Node> order;
    for (const auto& [key,pak]:nodes)
        order.push_back({pak,pak->entries.at(key),key.ends_with("_cstat.node")});
    std::sort(order.begin(),order.end(),[](const Node& a,const Node& b) {
        return a.pak==b.pak ? a.entry.offset<b.entry.offset : std::less<Pak*>{}(a.pak,b.pak);
    });
    std::map<std::string,Collision> cache;
    for (const auto& [pak,entry,staticMesh]:order) {
        if (stop && WaitForSingleObject(stop,0)!=WAIT_TIMEOUT) return;
        auto data=pak->read(entry);
        auto names=strings(data);
        if (names.empty()) continue;
        if (staticMesh) buildings(scene,data,names,meshes,cache);
        else stands(scene,data,names,locations);
    }
}

inline Scenery worldData(const Path& folder,HANDLE stop,bool walls,bool baseOnly=false,Locations* locations=nullptr) {
    Scenery scene;
    items(scene,folder,baseOnly);
    world(scene,folder,baseOnly,stop,walls,locations);
    return scene;
}

} // namespace adanos::g3
