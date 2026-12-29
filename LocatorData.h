// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "G3Archive.h"
#include "Scenery.h"
#include "Language.h"

namespace adanos::g3 {

inline void labels(Scenery& scene,Bytes data) {
    if (!data.starts_with("\xff\xfe") || data.size()%2) return;
    std::wstring text(data.size()/2,0);
    std::memcpy(text.data(),data.data(),data.size());
    size_t column=std::wstring::npos;
    for (size_t pos=0;pos<text.size();) {
        auto end=text.find(L'\n',pos);
        if (end==text.npos) end=text.size();
        std::wstring_view line(text.data()+pos,end-pos);
        pos=end+1;
        if (line.ends_with(L'\r')) line.remove_suffix(1);
        auto eq=line.find(L'=');
        if (eq==line.npos) continue;
        auto fields=line.substr(eq+1);
        if (line.starts_with(L"Languages=")) {
            for (size_t i=0;!fields.empty();++i) {
                auto split=fields.find(L';');
                if (fields.substr(0,split)==tr(L"Polish",L"English")) { column=i*2; break; }
                if (split==fields.npos) break;
                fields.remove_prefix(split+1);
            }
            continue;
        }
        if (column==text.npos || eq<=3 || eq>160) continue;
        const bool focus=_wcsnicmp(line.data(),L"fo_",3)==0;
        if (!focus && !line.starts_with(L"QUEST_") && !line.starts_with(L"SKALVERAM")) continue;
        std::string key=focus ? "" : "topic:";
        for (auto ch:line.substr(focus ? 3 : 0,eq-(focus ? 3 : 0))) if (ch<128) key+=char(ch);
        key=lower(key);
        // Quest waypoints also use NPC and creature focus names.
        for (size_t i=0;i<column;++i) {
            auto split=fields.find(L';');
            if (split==fields.npos) { fields={}; break; }
            fields.remove_prefix(split+1);
        }
        auto value=fields.substr(0,fields.find(L';'));
        auto first=value.find_first_not_of(L" \t");
        if (first==value.npos) continue;
        value=value.substr(first,value.find_last_not_of(L" \t")-first+1);
        if (value!=L"-" && value.size()<256) scene.labels[key]=value;
    }
}

inline void atlas(Scenery& scene,const Path& folder,bool baseOnly) {
    Pak gui(folder/"gui.pak");
    if (gui.entries.empty() || gui.size>UINT32_MAX) return;
    scene.archiveSize=uint32_t(gui.size);
    std::map<std::string,uint32_t> sheets;
    for (const auto& layer:layers(folder,"Library",baseOnly)) {
        auto data=Pak(layer).read("g3.igl");
        auto names=strings(data);
        if (names.empty()) continue;
        const size_t end=get<uint32_t>(data,10);
        for (size_t i=14;i+20<=end;i+=2) {
            auto image=get<uint16_t>(data,i),sheet=get<uint16_t>(data,i+2);
            if (image>=names.size() || sheet>=names.size()) continue;
            auto filename=[&](size_t index) {
                Bytes name=names[index];
                return lower(name.substr(name.find_last_of("/\\")+1));
            };
            auto key=filename(image);
            if (!key.ends_with(".tga")) continue;
            auto texture=gui.entries.find(filename(sheet));
            if (texture==gui.entries.end() || texture->second.codec) continue;
            auto [x,y,r,b]=get<std::array<uint32_t,4>>(data,i+4);
            if (x>=r || y>=b || r>1024 || b>1024) continue;
            key.resize(key.size()-4);
            if (!key.starts_with("it_") && key.find("arrow")==key.npos &&
                key.find("bolt")==key.npos && key!="g3_map_world") continue;
            uint32_t offset=uint32_t(texture->second.offset);
            scene.tiles[key]={offset,uint16_t(x),uint16_t(y),uint16_t(r-x),uint16_t(b-y)};
            sheets[texture->first]=offset;
        }
    }
    // Atlas::loadSheet can use an uncompressed gui.mNN in place of its base DDS.
    for (const auto& path:layers(folder,"gui",baseOnly)) {
        auto ext=path.extension().string();
        if (!ext.starts_with(".m") || ext==".mod") continue;
        Pak mod(path);
        if (mod.size>UINT32_MAX) continue;
        for (const auto& [name,base]:sheets) {
            auto it=mod.entries.find(name);
            if (it==mod.entries.end() || it->second.codec || it->second.length<128) continue;
            auto header=get<std::array<uint32_t,32>>(mod.read(it->second),0);
            auto original=get<std::array<uint32_t,32>>(gui.read(name),0);
            if (header[0]!=0x20534444 || header[3]!=original[3] || header[4]!=original[4]) continue;
            scene.sheets[base]={unsigned((ext[2]-'0')*10+ext[3]-'0'),uint32_t(it->second.offset),uint32_t(mod.size)};
        }
    }
}

inline std::string property(const std::vector<Bytes>& names,Bytes name,Bytes type,uint32_t size) {
    auto field=std::find(names.begin(),names.end(),name),kind=std::find(names.begin(),names.end(),type);
    if (field==names.end() || kind==names.end()) return {};
    uint16_t ids[]={uint16_t(field-names.begin()),uint16_t(kind-names.begin()),30};
    std::string header(reinterpret_cast<const char*>(ids),sizeof(ids));
    header.append(reinterpret_cast<const char*>(&size),sizeof(size));
    return header;
}

struct SpellLinks {
    std::map<std::string,std::string> spells,items;
};

inline void item(Scenery& scene,Bytes data,SpellLinks& links) {
    auto names=strings(data);
    if (names.size()<2) return;
    size_t start=31+size_t(get<uint32_t>(data,27))*2;
    bool version62=get<uint32_t>(data,start+4)==2 && get<uint16_t>(data,start+8)==62;
    auto id=version62 ? get<uint16_t>(data,start+48) : uint16_t(1);
    if (id>=names.size()) return;
    auto key=lower(names[id]);
    if (version62 && key.starts_with("spl_")) {
        for (size_t offset:{start+8,start+275})
            if (offset+20<=data.size() && get<uint16_t>(data,offset)==62)
                links.spells[std::string(data.substr(offset+4,16))]=key;
        return;
    }
    if (!key.starts_with("it_") && key.find("arrow")==key.npos && key.find("bolt")==key.npos) return;
    auto field=[&](Bytes name,Bytes type,uint32_t size)->Bytes {
        auto header=property(names,name,type,size);
        if (header.empty()) return {};
        auto pos=data.find(header);
        if (pos==data.npos || pos+header.size()+size>data.size()) return {};
        return data.substr(pos+header.size(),size);
    };
    auto stringField=[&](Bytes name)->Bytes {
        auto value=field(name,"bCString",2);
        auto index=get<uint16_t>(value,0);
        return !value.empty() && index<names.size() ? names[index] : Bytes{};
    };
    auto use=get<uint32_t>(field("UseType","bTPropertyContainer<enum gEUseType>",6),2);
    bool bonus=false;
    for (int i=1;i<=6 && !bonus;++i) {
        auto prefix="ModAttrib"+std::to_string(i);
        auto stat=stringField(prefix+"Tag");
        if (stat.empty() || get<int32_t>(field(prefix+"Value","int",4),0)<=0) continue;
        auto op=field(prefix+"Op","bTPropertyContainer<enum EAttribModOperation>",6);
        if (op.empty()) continue;
        auto mode=get<uint32_t>(op,2);
        bonus=mode==1 || (mode==0 && (stat.starts_with("PROT_") || stat=="STR" || stat=="DEX" ||
            stat=="INT" || stat=="SMT" || stat=="THF" || stat=="ALC"));
    }
    scene.traits[key]={use,bonus};
    auto spell=field("Spell","eCTemplateEntityProxy",23);
    if (!spell.empty() && spell[2]==1) links.items[key]=std::string(spell.substr(3,16));
    else links.items.erase(key);
    auto image=lower(stringField("Texture"));
    if (image.ends_with(".tga")) image.resize(image.size()-4);
    if (auto it=scene.tiles.find(image);it!=scene.tiles.end()) scene.tiles[key]=it->second;
    if (!version62) return;
    for (size_t offset:{start+8,start+275}) {
        if (offset+20>data.size() || get<uint16_t>(data,offset)!=62) continue;
        std::string alias="@";
        constexpr char hex[]="0123456789abcdef";
        for (unsigned char ch:data.substr(offset+4,16)) {
            alias+=hex[ch>>4];
            alias+=hex[ch&15];
        }
        scene.aliases[alias]=key;
    }
}

inline void loadLabels(Scenery& scene,const Path& folder,bool baseOnly) {
    scene.labels.clear();
    auto sources=layers(folder,"Strings",baseOnly);
    for (auto it=sources.rbegin();it!=sources.rend();++it) {
        labels(scene,Pak(*it).read("stringtable.ini"));
        if (!scene.labels.empty()) break;
    }
    for (const auto& [alias,key]:scene.aliases)
        if (auto it=scene.labels.find(key);it!=scene.labels.end()) scene.labels[alias]=it->second;
}

inline void items(Scenery& scene,const Path& folder,bool baseOnly) {
    atlas(scene,folder,baseOnly);
    SpellLinks links;
    for (const auto& path:layers(folder,"Templates",baseOnly)) {
        Pak pak(path);
        for (const auto& [name,entry]:pak.entries) {
            if (!name.ends_with(".tple") || name.starts_with("_deleted")) continue;
            if (name.find("_it_")!=name.npos || name.find("arrow")!=name.npos || name.find("bolt")!=name.npos ||
                name.find("_spl_")!=name.npos) item(scene,pak.read(entry),links);
        }
    }
    for (const auto& [key,id]:links.items) {
        auto it=links.spells.find(id);
        if (it!=links.spells.end() && it->second.find("teleport")!=std::string::npos) scene.traits[key].teleport=1;
    }
    // Both the map and the locator can receive an object with only a template GUID.
    for (const auto& [alias,key]:scene.aliases) {
        if (auto it=scene.tiles.find(key);it!=scene.tiles.end()) scene.tiles[alias]=it->second;
    }
    loadLabels(scene,folder,baseOnly);
}
} // namespace adanos::g3
