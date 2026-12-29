// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "G3Archive.h"
#include "sdk/Reader.h"
#include "sdk/Controls.h"
#include "LocatorWorld.h"
#include <charconv>

namespace adanos::journal {
struct Quest {
    std::string id;
    enum Kind { Unsupported, Person, Item, Container, Area, Enclave, Escort, Follow } kind=Unsupported;
    std::vector<std::string> names;
    std::string topic,recipient,destination,loot;
    std::vector<int> amounts;
    bool counted=false,returning=false;

    Quest remaining(const std::vector<int>& counts) const {
        if (counts.empty() || counts.size()>names.size() || amounts.size()!=names.size() ||
            (kind==Item && counts.size()!=names.size())) return *this;
        Quest next=*this;
        next.names.clear();
        next.amounts.clear();
        for (size_t i=0;i<names.size();++i) {
            const int held=i<counts.size() ? std::max(0,counts[i]) : 0;
            if (amounts[i]>0 && held>=amounts[i]) continue;
            next.names.push_back(names[i]);
            next.amounts.push_back(amounts[i]>0 ? amounts[i]-held : 1);
        }
        if (next.names.empty() && !recipient.empty()) {
            next.kind=Person;
            next.returning=true;
            next.names.push_back(recipient);
        }
        return next;
    }
    bool matches(std::string_view name) const {
        return std::find(names.begin(),names.end(),name)!=names.end();
    }
};

inline Quest parse(std::string_view text) {
    Quest quest;
    std::string_view type,delivery,destination,amounts;
    while (!text.empty()) {
        const auto end=text.find('\n');
        auto line=text.substr(0,end);
        text.remove_prefix(end==text.npos ? text.size() : end+1);
        if (line.ends_with('\r')) line.remove_suffix(1);
        if (line.starts_with("Name=")) quest.id=g3::lower(line.substr(5));
        if (line.starts_with("Type=")) type=line.substr(5);
        if (line.starts_with("LogTopic=")) quest.topic="topic:"+g3::lower(line.substr(9));
        if (line.starts_with("DeliveryAmounts=")) amounts=line.substr(16);
        if (line.starts_with("DeliveryEntities=")) delivery=line.substr(17);
        if (line.starts_with("DestinationEntity=")) destination=line.substr(18);
    }
    quest.destination=g3::lower(destination);
    if (type=="0") quest.kind=Quest::Item;
    else if (type=="1" && g3::lower(delivery)=="adanos_gate") {
        quest.kind=Quest::Area;
        quest.destination="adanos_gate";
    }
    else if (type=="6") quest.kind=Quest::Escort;
    else if (type=="7") quest.kind=Quest::Follow;
    else if (type=="8") quest.kind=Quest::Area;
    else if (type=="10") quest.kind=Quest::Enclave;
    else if (type=="11") {
        quest.kind=Quest::Container;
        quest.loot=g3::lower(delivery);
    }
    else if ((type.size()==1 && type[0]>='1' && type[0]<='5') || type=="13") quest.kind=Quest::Person;
    else return quest;
    quest.counted=quest.kind==Quest::Person || quest.kind==Quest::Enclave;
    if (quest.kind==Quest::Item || (quest.kind==Quest::Person && type!="5" && type!="13")) {
        quest.recipient=g3::lower(destination);
        if (quest.recipient=="hero" || quest.recipient=="pc_hero") quest.recipient.clear();
    }
    auto list=quest.kind==Quest::Container ? destination : delivery;
    bool complete=true;
    while (!list.empty()) {
        const auto end=list.find(';');
        auto name=g3::lower(list.substr(0,end));
        if (!name.empty() && name!="pc_hero" && name!="hero") quest.names.push_back(name);
        else complete=false;
        if (end==list.npos) break;
        list.remove_prefix(end+1);
    }
    while (complete && !amounts.empty()) {
        const auto end=amounts.find(';');
        const auto part=amounts.substr(0,end);
        int amount{};
        auto result=std::from_chars(part.data(),part.data()+part.size(),amount);
        if (result.ec!=std::errc{} || result.ptr!=part.data()+part.size() || amount<=0) {
            quest.amounts.clear();
            break;
        }
        quest.amounts.push_back(amount);
        if (end==amounts.npos) break;
        amounts.remove_prefix(end+1);
    }
    return quest;
}

using Index=std::map<std::string,Quest>;
inline g3::Locations requestedLocations(const Index& quests) {
    g3::Locations result;
    for (const auto& [id,q]:quests) {
        if ((q.kind==Quest::Area || q.kind==Quest::Follow) && !q.destination.empty())
            result.areas.try_emplace(q.destination);
        if (q.kind==Quest::Enclave) {
            for (const auto& name:q.names) {
                result.enclaves.try_emplace(name);
                result.areas.try_emplace(g3::Locations::entrance(name));
            }
        }
    }
    return result;
}
inline Index load(const g3::Path& folder) {
    Index quests;
    for (const auto& file:g3::layers(folder,"Quests",false)) {
        g3::Pak archive(file);
        for (const auto& [name,entry]:archive.entries) {
            if (!name.ends_with(".quest") || entry.size>1024*1024) continue;
            auto quest=parse(archive.read(entry));
            if (!quest.id.empty()) quests.insert_or_assign(quest.id,std::move(quest));
        }
    }
    return quests;
}

inline bool open(const Reader& reader) {
    uint8_t page{};
    return reader.address.app && reader.get(reader.address.app+profile::app::page,page) && page==4;
}

struct Clicks {
    bool left{},right{};
    ULONGLONG time{};
    std::string first;
    bool twice(const std::string& row,ULONGLONG now) {
        const bool same=!row.empty() && row==first && now-time<=GetDoubleClickTime();
        first=same ? std::string{} : row;
        time=now;
        return same;
    }
};

// QuestPage::click retains its previous selection when the region changes.
inline std::string selected(const Reader& reader,bool hovered=false) {
    uintptr_t page{};
    uint32_t tab{};
    uint8_t text[24]{};
    Array entries{};
    if (!open(reader) || !reader.get(reader.address.app+profile::app::journal,page) || page<=65536 ||
        !reader.get(page+0x40,tab) || tab!=0 || !reader.get(page+0x48,text) ||
        !reader.get(page+0x60,entries) || !entries.valid(sizeof(text)) || entries.end-entries.begin>4096*sizeof(text)) return {};
    if (hovered) {
        // App::updatePageInput and QuestPage::click use the row index even after scrolling.
        uint8_t valid{};
        struct Hit { int control,row; } hit{};
        if (!reader.get(reader.address.app+profile::app::hasHover,valid) || valid!=1 ||
            !reader.get(reader.address.app+profile::app::hover,hit) || hit.control!=0x4f98 ||
            hit.row<0 || size_t(hit.row)>=(entries.end-entries.begin)/sizeof(text) ||
            !reader.get(entries.begin+size_t(hit.row)*sizeof(text),text)) return {};
        return g3::lower(reader.engineString(text));
    }
    auto id=reader.engineString(text);
    if (id.empty()) return {};
    for (auto row=entries.begin;row<entries.end;row+=sizeof(text))
        if (reader.get(row,text) && reader.engineString(text)==id) return g3::lower(id);
    return {};
}

// GameSimulation::indexNames. Distant living NPCs can be asleep.
struct Name {
    uint32_t reserved;
    uint8_t kind,pad[3],text[24],gap[252];
    uint32_t slot,tail[2];
};
static_assert(sizeof(Name)==0x128 && offsetof(Name,slot)==0x11c);

struct TrackedActor {
    uintptr_t simulation{},table{},state{};
    uint32_t slot{};
    bool corpse{};

    static TrackedActor fromMarker(const Reader& reader,const Marker& marker) {
        uintptr_t sim{};
        Array actors{};
        const auto slot=marker.actorSlot;
        Actor actor{};
        if (marker.category!=Npc || slot==UINT16_MAX ||
            !reader.get(reader.address.app+profile::app::simulation,sim) || sim<=65536 ||
            !reader.get(sim+profile::simulation::actors,actors) || !actors.valid(sizeof(Actor)) ||
            slot>=(actors.end-actors.begin)/sizeof(Actor) ||
            !reader.get(actors.begin+slot*sizeof(Actor),actor) || actor.state<=65536 ||
            !((actor.position-marker.position).squared()<9.f)) return {};
        return {sim,actors.begin,actor.state,slot};
    }

    std::optional<Vec3> position(const Reader& reader) const {
        uintptr_t sim{};
        Array actors{};
        Actor actor{};
        bool dead{};
        if (!reader.get(reader.address.app+profile::app::simulation,sim) || sim!=simulation ||
            !reader.get(sim+profile::simulation::actors,actors) || !actors.valid(sizeof(Actor)) ||
            actors.begin!=table || slot>=(actors.end-table)/sizeof(Actor) ||
            !reader.get(table+slot*sizeof(Actor),actor) || actor.state!=state ||
            !reader.readNpcDeath(state,dead) || dead!=corpse || !(actor.position.squared()<1e8f)) return {};
        return actor.position;
    }
};

template<class Visitor>
inline bool visitActors(const Reader& reader,Visitor visit) {
    uintptr_t sim{};
    Array actors{},check{};
    size_t count{};
    if (!reader.get(reader.address.app+profile::app::simulation,sim) || sim<=65536 ||
        !reader.get(sim+profile::simulation::actors,actors) || !actors.valid(sizeof(Actor)) ||
        !reader.get(sim+profile::simulation::nameCount,count) ||
        count!=(actors.end-actors.begin)/sizeof(Actor)) return false;
    std::vector<Name> block(256);
    for (size_t start=0;start<count;start+=block.size()) {
        uintptr_t ptr{};
        const auto size=std::min(block.size(),count-start);
        if (!reader.get(sim+profile::simulation::nameBlocks+(start/256)*8,ptr) || ptr<=65536 ||
            !reader.read(ptr,block.data(),size*sizeof(Name))) return false;
        for (size_t i=0;i<size;++i) {
            const auto& row=block[i];
            if (row.kind!=1 || row.slot!=start+i) continue;
            auto id=g3::lower(reader.engineString(row.text));
            visit(id,sim,actors,row.slot);
        }
    }
    if (!reader.get(sim+profile::simulation::actors,check) || check.begin!=actors.begin || check.end!=actors.end) return false;
    return true;
}

} // namespace adanos::journal
