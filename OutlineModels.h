// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Controls.h"
#include "G3Archive.h"

namespace adanos::g3 {
class OutlineModels {
    using Mask=OutlineMesh::Mask;
    std::vector<Pak> meshes,materials,images;
    std::map<std::string,OutlineMesh,std::less<>> models;
    std::map<std::string,Mask,std::less<>> masks;

    static std::string read(std::vector<Pak>& files,Bytes key) {
        for (auto i=files.rbegin();i!=files.rend();++i) {
            auto entry=i->entries.find(key);
            if (entry!=i->entries.end())
                return entry->second.size<=16*1024*1024 ? i->read(entry->second) : std::string{};
        }
        return {};
    }

    // Only the alpha channel is needed for foliage cards. Use a smaller mip for large atlases.
    static Mask decode(Bytes data) {
        if (data.size()<87 || data.substr(38,5)!="G3IMG") return {};
        auto w=get<unsigned>(data,47),h=get<unsigned>(data,51);
        auto codec=data.substr(71,4);
        if (!w || !h || w>8192 || h>8192 || (codec!="DXT1" && codec!="DXT3" && codec!="DXT5")) return {};
        const unsigned block=codec=="DXT1" ? 8 : 16;
        size_t pos=87;
        for (unsigned level=1; std::max(w,h)>512 && level<get<unsigned>(data,63);++level) {
            pos+=((w+3)/4)*((h+3)/4)*block;
            w=std::max(1u,w/2);
            h=std::max(1u,h/2);
        }
        if (w*h>1024*1024 || pos+((w+3)/4)*((h+3)/4)*block>data.size()) return {};
        Mask result{w,h,std::vector<uint8_t>(w*h)};
        for (unsigned y=0;y<h;y+=4) for (unsigned x=0;x<w;x+=4,pos+=block) {
            auto bits=get<uint64_t>(data,pos);
            const unsigned a=bits&255,b=(bits>>8)&255;
            for (unsigned j=0;j<4 && y+j<h;++j) for (unsigned i=0;i<4 && x+i<w;++i) {
                unsigned k=j*4+i,alpha=255;
                if (block==8) {
                    if (uint16_t(bits)<=uint16_t(bits>>16) && ((bits>>(32+2*k))&3)==3) alpha=0;
                } else if (codec=="DXT3") alpha=unsigned((bits>>(4*k))&15)*17;
                else {
                    unsigned n=unsigned((bits>>(16+3*k))&7),d=a>b ? 7 : 5;
                    alpha=n==0 ? a : n==1 ? b : n>d ? (n==7 ? 255 : 0) : ((d+1-n)*a+(n-1)*b)/d;
                }
                result.alpha[(y+j)*w+x+i]=uint8_t(alpha);
            }
        }
        return result;
    }

    const Mask* foliage(Bytes material) {
        auto mat=lower(read(materials,lower(material)));
        auto end=mat.find("_diffuse");
        if (end==mat.npos) return nullptr;
        auto start=mat.find_last_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-",end)+1;
        end=mat.find('.',end);
        if (end==mat.npos || end-start>180) return nullptr;
        auto key=mat.substr(start,end-start)+".ximg";
        auto [it,inserted]=masks.try_emplace(key);
        if (inserted) it->second=decode(read(images,key));
        return it->second.alpha.empty() ? nullptr : &it->second;
    }

    // Validate every XCMSH submesh and its streams before publishing any geometry.
    OutlineMesh parse(Bytes data,bool plant) {
        auto head=data.find(Bytes("#\0\x1e\0",4),40);
        if (head==data.npos || head>300) return {};
        auto count=get<unsigned>(data,head+12);
        if (!count || count>32) return {};
        auto names=strings(data);
        OutlineMesh mesh;
        size_t pos=head+16,total=0;
        while (mesh.parts.size()<count) {
            Bytes material;
            for (pos+=40;pos+11<=data.size();++pos) {
                if (data[pos+1] || get<unsigned>(data,pos+3)!=0x01000100) continue;
                auto streams=get<unsigned>(data,pos-4);
                if (streams<4 || streams>12) continue;
                auto id=get<uint16_t>(data,pos-6);
                if (id<names.size()) material=names[id];
                else if (names.empty()) {
                    for (size_t s=pos-7;pos-s<=200 && s>0;--s)
                        if (get<uint16_t>(data,s)==pos-s-6) { material=data.substr(s+2,pos-s-6); break; }
                }
                if (material.size()>=7 && lower(material.substr(material.size()-7))==".xshmat") break;
            }
            if (pos+11>data.size()) return {};
            size_t vertices=0,uv=0,indices=0;
            unsigned nv=0,nu=0,ni=0;
            for (auto left=get<unsigned>(data,pos-4);left;--left) {
                auto k=get<unsigned>(data,pos),n=get<unsigned>(data,pos+7);
                if (get<unsigned>(data,pos+3)!=0x01000100 || !n || n>60000) return {};
                pos+=11;
                if (k==0) { indices=pos; ni=n; }
                if (k==1) { vertices=pos; nv=n; }
                if (k==12) { uv=pos; nu=n; }
                unsigned width=k==0 || k==4 || k==5 ? 1 : k==1 || k==3 || k==64 ? 3 :
                    k==12 || k==15 || k==18 || k==21 || k==73 ? 2 : 0;
                pos+=size_t(n)*width*4;
                if (!width || pos>data.size()) return {};
            }
            total+=nv+ni;
            if (!nv || !ni || ni%3 || total>80000) return {};
            auto& part=mesh.parts.emplace_back();
            if (plant && nu==nv) part.mask=foliage(material.substr(material.find_last_of("/\\")+1));
            part.vertices.reserve(nv);
            for (unsigned j=0;j<nv;++j) {
                auto v=get<Vec3>(data,vertices+12*j);
                auto u=part.mask ? get<float>(data,uv+8*j) : 0.f;
                auto t=part.mask ? get<float>(data,uv+8*j+4) : 0.f;
                if (!(v.squared()<1e8f && std::abs(u)<1000 && std::abs(t)<1000)) return {};
                part.vertices.push_back({v,u,t});
            }
            part.indices.resize(ni);
            std::memcpy(part.indices.data(),data.data()+indices,ni*4);
            for (auto i:part.indices) if (i>=nv) return {};
        }
        return mesh;
    }
public:
    void load(const Path& folder,HANDLE stop) {
        auto open=[&](auto& files,const char* stem) {
            for (const auto& file:layers(folder,stem,false)) {
                if (stop && WaitForSingleObject(stop,0)!=WAIT_TIMEOUT) return;
                files.emplace_back(file);
            }
        };
        open(meshes,"_compiledMesh");
        open(materials,"_compiledMaterial");
        open(images,"_compiledImage");
    }
    const OutlineMesh* find(Bytes key,bool plant) {
        if (!key.ends_with(".xcmsh")) return nullptr;
        if (auto i=models.find(key);i!=models.end()) return &i->second;
        if (models.size()>=2048) return nullptr;
        return &models.emplace(key,parse(read(meshes,key),plant)).first->second;
    }
    void bind(ItemOutlinesV1& config) {
        config.source=this;
        config.lookup=[](void* source,const char* key,bool plant) {
            return static_cast<OutlineModels*>(source)->find(key,plant);
        };
    }
};
} // namespace adanos::g3
