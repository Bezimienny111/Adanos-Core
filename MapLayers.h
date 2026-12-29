// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "QuestTarget.h"
#include <set>

namespace adanos::layers {
using Names=std::set<std::string,std::less<>>;

inline bool boss(std::string_view id) {
    static constexpr std::string_view names[]{
        "dragon","demon_ice","demon_cursed","ogre_bobo","ogre_black","ogre_icetitan","ogre_warrior",
        "ogre_whitehand","ogre_female","mummy_leper","mummy_forestdeity","golem_iceboss","golem_fireboss",
        "golem_crystalboss","undeadpriest_light","undeadpriest_red","undeadpriest_blue","undeadpriest_preacher",
        "undeadpriest_caster","undeadpriest_cursed","undeadpriest_gotha","watermageundead","skeleton_bighead",
        "skeleton_warlord","skeleton_piratenovice","skeleton_piratewarrior","skeleton_pirateelite",
        "skeleton_lord","queen_gadar","minecrawler_queen","spider_queen","trex_lord"
    };
    return std::find(std::begin(names),std::end(names),id)!=std::end(names);
}

using journal::Quest;
// Multiple quests may ask for the same items. A single stack counts for each of them.
struct ItemPins {
    struct Group {
        size_t limit{};
        std::vector<std::pair<float,size_t>> places;
    };
    std::map<std::string,Group,std::less<>> groups;

    void add(const Quest& pending) {
        if (pending.kind!=Quest::Item) return;
        for (size_t i=0;i<pending.names.size();++i) {
            const int missing=i<pending.amounts.size() ? pending.amounts[i] : 1;
            auto& limit=groups[pending.names[i]].limit;
            limit=std::max(limit,2*size_t(std::max(1,missing)));
        }
    }
    void consider(const std::string& id,size_t index,float distance) {
        if (auto it=groups.find(id);it!=groups.end() && std::isfinite(distance))
            it->second.places.emplace_back(distance,index);
    }
    template<class Show> void nearest(Show show) {
        for (auto& [id,group]:groups) {
            auto& places=group.places;
            if (places.size()>group.limit) {
                std::nth_element(places.begin(),places.begin()+group.limit,places.end());
                places.resize(group.limit);
            }
            for (auto [distance,index]:places) show(index);
        }
    }
};

struct Objectives {
    Names people,items,areas,enclaves;
    ItemPins pins;
    std::map<std::string,std::string> chests;
    std::map<std::string,std::string> escorts;
    void add(const journal::Quest& quest) {
        if (quest.kind==Quest::Unsupported) return;
        pins.add(quest);
        if (quest.kind==Quest::Container) {
            chests[quest.destination]=quest.loot;
            return;
        }
        if (quest.kind==Quest::Area || quest.kind==Quest::Follow) areas.insert(quest.destination);
        if (quest.kind==Quest::Area) return;
        if (quest.kind==Quest::Escort && !quest.destination.empty()) {
            for (const auto& id:quest.names) escorts[id]=quest.destination;
            return;
        }
        auto& list=quest.kind==Quest::Enclave ? enclaves : quest.kind==Quest::Item ? items : people;
        list.insert(quest.names.begin(),quest.names.end());
    }
};

template<class T> bool snapshot(const Reader& reader,uintptr_t address,std::vector<T>& data,size_t limit) {
    Array before{},after{};
    if (!reader.get(address,before) || !before.valid(sizeof(T)) || before.end-before.begin>limit*sizeof(T)) return false;
    data.resize((before.end-before.begin)/sizeof(T));
    return !data.empty() && reader.read(before.begin,data.data(),before.end-before.begin) &&
        reader.get(address,after) && before.begin==after.begin && before.end==after.end;
}

using Id=std::array<uint8_t,20>;
struct CatalogEntry {
    Id id;
    uint8_t pad[4],name[24],gap[300],mission,tail[595];
};
struct Prototype {
    uint8_t pad[32];
    Array stacks;
    uint8_t gap[848],present,tail[7];
};
static_assert(sizeof(CatalogEntry)==0x3b0 && offsetof(CatalogEntry,mission)==0x15c);
static_assert(sizeof(Prototype)==0x390 && offsetof(Prototype,present)==0x388);

struct QuestNode {
    uintptr_t left,right,parent,color;
    uint8_t name[24];
    uint32_t status,pad;
    Array counters;
};
static_assert(offsetof(QuestNode,status)==0x38 && offsetof(QuestNode,counters)==0x40);

inline uintptr_t questRoot(const Reader& reader) {
    uintptr_t owner{},root{};
    if (!reader.get(reader.address.app+profile::app::progressOwner,owner) || owner<=65536 ||
        !reader.get(owner+profile::progress::questStates,root)) return 0;
    return root;
}

// QuestBook::find compares uppercase identifiers. Never retain a node across frames.
inline std::optional<QuestNode> findQuest(const Reader& reader,std::string id) {
    for (auto& ch:id) if (ch>='a' && ch<='z') ch+='A'-'a';
    const auto root=questRoot(reader);
    auto address=root;
    for (int depth=0;address>65536 && depth<64;++depth) {
        QuestNode node{};
        if (!reader.get(address,node)) return {};
        auto key=reader.engineString(node.name);
        if (key.empty()) return {};
        if (key==id) {
            if (questRoot(reader)!=root) return {};
            return node;
        }
        address=id<key ? node.left : node.right;
    }
    return {};
}

struct HeroStack { Id id; int amount; uint8_t extra[16]; };
static_assert(sizeof(HeroStack)==profile::interaction::stackSize);

// Inventory::count sums all stacks with the same 20-byte template ID.
struct Progress {
    std::map<Id,std::string> catalog;
    uintptr_t source{};
    std::map<std::string,int> amounts;
    bool inventory(const Reader& reader) {
        uintptr_t address{},interaction{};
        if (!reader.get(reader.address.app+profile::app::npcBodies+profile::npc::catalog,address) || address<=65536 ||
            !reader.get(reader.address.app+profile::app::interaction,interaction) || interaction<=65536) return false;
        if (source!=address) {
            std::vector<CatalogEntry> entries;
            if (!snapshot(reader,address,entries,20000)) return false;
            catalog.clear();
            for (const auto& entry:entries) catalog.emplace(entry.id,g3::lower(reader.engineString(entry.name)));
            source=address;
        }
        amounts.clear();
        std::vector<HeroStack> stacks;
        if (!snapshot(reader,interaction+profile::interaction::heroStacks,stacks,32768)) {
            Array check{};
            return reader.get(interaction+profile::interaction::heroStacks,check) && check.begin==check.end &&
                ((!check.begin && !check.limit) || check.valid(sizeof(HeroStack)));
        }
        for (const auto& stack:stacks) {
            auto it=catalog.find(stack.id);
            if (it==catalog.end() || stack.amount<=0) continue;
            auto& count=amounts[it->second];
            if (stack.amount>INT_MAX-count) return false;
            count+=stack.amount;
        }
        return true;
    }
    std::vector<int> counts(const Reader& reader,const journal::Quest& quest,const QuestNode& node) const {
        std::vector<int> result;
        if (quest.kind==journal::Quest::Item) {
            for (const auto& name:quest.names) {
                auto it=amounts.find(name);
                result.push_back(it==amounts.end() ? 0 : it->second);
            }
        } else if (quest.counted && node.counters.valid(sizeof(int)) && node.counters.begin!=node.counters.end &&
                   node.counters.end-node.counters.begin<=quest.names.size()*sizeof(int)) {
            result.resize((node.counters.end-node.counters.begin)/sizeof(int));
            if (!reader.read(node.counters.begin,result.data(),result.size()*sizeof(int))) return {};
        }
        return result;
    }
};

// The open journal only lists one region. The map uses the global state tree.
inline Objectives running(const Reader& reader,const journal::Index& definitions) {
    const auto root=questRoot(reader);
    if (!root) return {};
    Progress progress;
    const bool inventory=progress.inventory(reader);
    Objectives result;
    std::vector<uintptr_t> todo{root};
    size_t visited=0;
    while (!todo.empty()) {
        const auto address=todo.back();
        todo.pop_back();
        if (!address) continue;
        QuestNode node{};
        if (++visited>8192 || address<=65536 || !reader.get(address,node)) return {};
        todo.push_back(node.left);
        todo.push_back(node.right);
        if (node.status!=1) continue;
        auto it=definitions.find(g3::lower(reader.engineString(node.name)));
        if (it==definitions.end()) continue;
        const auto& quest=it->second;
        if (quest.kind==journal::Quest::Item && !inventory) result.add(quest);
        else result.add(quest.remaining(progress.counts(reader,quest,node)));
    }
    if (questRoot(reader)!=root) return {};
    return result;
}

// NpcBodies::holdsMissionItem uses the rolled inventory first. Merchant stock
// is separate. A real, empty inventory must never fall back to its prototype.
struct Inventory {
    const Reader& reader;
    const Names& active;
    std::map<Id,std::string> wanted;
    std::vector<Prototype> prototypes;
    uintptr_t bodies{},equipment{},containers{};

    Names plunder;
    Inventory(const Reader& source,const Names& deliveries,bool includeMission,Names loot={}):
        reader(source),active(deliveries),plunder(std::move(loot)) {
        if (deliveries.empty() && !includeMission && plunder.empty()) return;
        auto base=reader.address.app+profile::app::npcBodies;
        uintptr_t catalog{},interaction{};
        std::vector<CatalogEntry> entries;
        if (!reader.get(base+profile::npc::catalog,catalog) || catalog<=65536 ||
            !snapshot(reader,catalog,entries,20000)) return;
        for (const auto& entry:entries) {
            auto name=g3::lower(reader.engineString(entry.name));
            if (!name.empty() && ((includeMission && entry.mission==1) || deliveries.contains(name) || plunder.contains(name)))
                wanted.emplace(entry.id,std::move(name));
        }
        if (wanted.empty()) return;
        if (includeMission || !deliveries.empty()) {
            if (!snapshot(reader,base,prototypes,32768)) prototypes.clear();
            reader.get(reader.address.app+profile::app::bodies,bodies);
            reader.get(base+profile::npc::equipment,equipment);
        }
        if (reader.get(reader.address.app+profile::app::interaction,interaction) && interaction>65536)
            reader.get(interaction+profile::interaction::containers,containers);
    }

    mutable std::vector<uint8_t> stackBuffer;
    std::string match(Array stacks,size_t stride,std::string_view required={}) const {
        if (wanted.empty() || stacks.begin==stacks.end || !stacks.valid(stride) || stacks.end-stacks.begin>stride*4096) return {};
        auto& data=stackBuffer;
        data.resize(stacks.end-stacks.begin);
        if (!reader.read(stacks.begin,data.data(),data.size())) return {};
        std::string mission;
        for (size_t i=0;i<data.size();i+=stride) {
            Id id{};
            int32_t amount{};
            std::memcpy(id.data(),data.data()+i,id.size());
            std::memcpy(&amount,data.data()+i+20,4);
            if (amount<=0) continue;
            if (auto found=wanted.find(id);found!=wanted.end()) {
                if (!required.empty()) {
                    if (found->second==required) return found->second;
                    continue;
                }
                if (active.contains(found->second)) return found->second;
                if (plunder.contains(found->second)) continue;
                if (mission.empty()) mission=found->second;
            }
        }
        return mission;
    }
    std::string carried(uint32_t slot,bool dead=false) const {
        InventoryNode node{};
        if (reader.findNode(bodies,slot,node)) return match(node.stacks,40);
        if (dead || slot>=prototypes.size() || prototypes[slot].present!=1) return {};
        auto name=match(prototypes[slot].stacks,64);
        if (name.empty() && reader.findNode(equipment,slot,node)) return match(node.stacks,40);
        return name;
    }
    std::string stored(uint32_t index,const Object& object) const {
        InventoryNode node{};
        if (reader.findNode(containers,index,node)) return match(node.stacks,40);
        return object.lootGenerated ? std::string{} : match(object.placedStacks,28);
    }
    bool hasLoot(uint32_t index,const Object& object,std::string_view required) const {
        if (required.empty()) return true;
        InventoryNode node{};
        if (reader.findNode(containers,index,node)) return !match(node.stacks,40,required).empty();
        // A quest chest can roll its contents on first opening.
        return !object.lootGenerated;
    }
};

inline bool travelling(const Reader& reader,uintptr_t state) {
    uint8_t waiting{};
    return reader.get(state+profile::npc::waiting,waiting) && !waiting && reader.heroParty(state);
}

inline void resolveEscorts(const Reader& reader,Objectives& active) {
    if (active.escorts.empty()) return;
    Names joined;
    if (!journal::visitActors(reader,[&](const std::string& id,uintptr_t,Array actors,uint32_t slot) {
        Actor actor{};
        bool dead{};
        if (active.escorts.contains(id) && reader.get(actors.begin+slot*sizeof(Actor),actor) &&
            reader.readNpcDeath(actor.state,dead) && !dead && travelling(reader,actor.state))
            joined.insert(id);
    })) return;
    for (const auto& [id,end]:active.escorts) active.people.insert(joined.contains(id) ? end : id);
}

inline void addPoints(Reader& reader) {
    uintptr_t sim{},state{},interaction{},used{},spots{};
    std::vector<HeroUsePoint> points;
    if (!reader.get(reader.address.app+profile::app::simulation,sim) || sim<=65536 ||
        !reader.get(sim+profile::simulation::state,state) || state<=65536 ||
        !reader.get(reader.address.app+profile::app::interaction,interaction) || interaction<=65536 ||
        !reader.get(interaction+profile::interaction::usedPoints,used) ||
        !reader.get(interaction+profile::interaction::digSpots,spots) ||
        !snapshot(reader,state+profile::simulation::usePoints,points,32768)) return;
    for (const auto& point:points) {
        if ((point.type!=67 && point.type!=87) || !(point.position.squared()<1e8f)) continue;
        UsedPointNode taken{};
        InventoryNode dug{};
        if (point.type==87 && reader.findNode(spots,point.entity,dug)) {
            if (!dug.stacks.valid(40) || dug.stacks.begin==dug.stacks.end) continue;
        } else if (point.used || reader.findNode(used,point.entity,taken)) continue;
        auto name=g3::lower(reader.engineString(point.name));
        auto icon=point.type==87 || name.find("_gold_")!=name.npos ? "it_gold" :
            name.find("_iron_")!=name.npos ? "it_ironore" : name.find("_sulfur_")!=name.npos ? "it_sulfur" : "it_ore";
        reader.items.push_back({point.position,Interactive,icon,false,name});
        reader.items.back().layers=point.type==87 ? Treasure : Ore;
    }
}

inline void classifyChest(const Reader& reader,Marker& marker,const Object& object) {
    const auto& sets=object.treasureSets;
    if (!sets.valid(24) || sets.end-sets.begin>24*32) return;
    uint8_t text[24]{};
    for (auto address=sets.begin;address<sets.end;address+=24) {
        if (!reader.get(address,text)) return;
        auto id=g3::lower(reader.engineString(text));
        if (id.starts_with("ts_unique_weapons")) marker.category=HeavyChest;
        else if (id.starts_with("ts_unique_magic")) marker.category=OldChest;
        else if (id.starts_with("ts_treasure_valuable") || id.starts_with("ts_treasure_gold") ||
                 id.starts_with("ts_unique_gold")) marker.category=RichChest;
        else continue;
        marker.icon=marker.category==HeavyChest ? "it_chest_gold" :
            marker.category==RichChest ? "it_chest_good" : "it_chest_normal";
        return;
    }
}

inline void populate(Reader& reader,const journal::Index& definitions,const g3::Locations& locations={}) {
    auto active=running(reader,definitions);
    resolveEscorts(reader,active);
    Names loot;
    for (const auto& [id,item]:active.chests) if (!item.empty()) loot.insert(item);
    Inventory inventory(reader,active.items,true,std::move(loot));
    const auto& objects=reader.mapObjects();
    auto placeItem=[&](const std::string& id,Marker& marker) {
        if (active.items.contains(id))
            active.pins.consider(id,size_t(&marker-reader.items.data()),(marker.position-reader.player.value_or(Vec3{})).squared());
    };
    for (auto& marker:reader.items) {
        if (isLoose(marker.category)) placeItem(marker.name,marker);
        if (!isChest(marker.category) || marker.empty || marker.container>=objects.size()) continue;
        auto& object=objects[marker.container];
        classifyChest(reader,marker,object);
        const auto item=inventory.stored(marker.container,object);
        if (!item.empty()) marker.layers|=Mission;
        auto chest=active.chests.find(marker.name);
        placeItem(item,marker);
        if (chest!=active.chests.end() && inventory.hasLoot(marker.container,object,chest->second)) marker.layers|=Objective;
    }
    auto addLocations=[&](const Names& ids,const g3::Locations::Points& points) {
        for (const auto& id:ids) {
            auto it=points.find(id);
            if (it==points.end()) continue;
            for (auto position:it->second) {
                reader.items.push_back({position,Interactive,"",false,id});
                reader.items.back().layers=Objective;
            }
        }
    };
    addLocations(active.areas,locations.areas);
    addLocations(active.enclaves,locations.enclaves);
    const auto before=reader.items.size();
    bool stable=journal::visitActors(reader,[&](const std::string& id,uintptr_t,Array actors,uint32_t slot) {
        if (id.empty() || id.starts_with("zz_dummy_")) return;
        Actor actor{};
        bool dead{};
        if (!reader.get(actors.begin+slot*sizeof(Actor),actor) || !reader.readNpcDeath(actor.state,dead) ||
            !(actor.position.squared()<1e8f)) return;
        auto item=inventory.carried(slot,dead);
        const bool objective=!dead && active.people.contains(id);
        const bool leader=!dead && boss(id);
        if (!objective && !leader && item.empty()) return;
        reader.items.push_back({actor.position,dead ? Corpse : Npc,item.empty() ? "it_shield_skull_01" : item,false,id});
        reader.items.back().layers=uint8_t((leader ? Boss : 0) | (objective ? Objective : 0) | (!item.empty() ? Mission : 0));
        placeItem(item,reader.items.back());
        if (slot<UINT16_MAX) reader.items.back().actorSlot=uint16_t(slot);
    });
    if (!stable) reader.items.resize(before);
    active.pins.nearest([&](size_t i) {
        if (i<reader.items.size()) reader.items[i].layers|=Objective;
    });
    addPoints(reader);
    ++reader.itemRevision;
}

struct Candidate {
    Waypoint waypoint;
    journal::TrackedActor actor;
    std::string item;
};

inline std::vector<Candidate> targets(Reader& reader,const Quest& quest,const Scenery& scene,
                                      const g3::Locations& locations={}) {
    if (quest.kind==Quest::Unsupported || (quest.names.empty() && quest.kind!=Quest::Area)) return {};
    std::vector<Candidate> results;
    auto consider=[&](Vec3 pos,const std::string& id,journal::TrackedActor actor={},std::string held={}) {
        if (!(pos.squared()<1e8f)) return;
        auto label=scene.labels.find(id);
        auto name=label==scene.labels.end() ? std::wstring(id.begin(),id.end()) : label->second;
        if (actor.corpse) name=tr(L"Ciało – ",L"Body – ")+name;
        if (quest.returning) name=tr(L"Powrót – ",L"Return – ")+name;
        if (quest.kind==Quest::Enclave) name=tr(L"Osada – ",L"Settlement – ")+name;
        if (quest.kind==Quest::Area) name=tr(L"Strefa – ",L"Area – ")+name;
        if (quest.kind==Quest::Item && held.empty()) held=id;
        results.push_back({{pos,std::move(name),true},actor,std::move(held)});
    };
    auto place=[&](const g3::Locations::Points& points,const std::string& id) {
        if (auto it=points.find(id);it!=points.end())
            for (auto pos:it->second) consider(pos,id);
    };
    if (quest.kind==Quest::Area) {
        place(locations.areas,quest.destination);
        return results;
    }
    if (quest.kind==Quest::Enclave) {
        for (const auto& id:quest.names) place(locations.enclaves,id);
        return results;
    }
    Names deliveries,loot;
    if (quest.kind==Quest::Item) deliveries.insert(quest.names.begin(),quest.names.end());
    if (quest.kind==Quest::Container && !quest.loot.empty()) loot.insert(quest.loot);
    Inventory inventory(reader,deliveries,false,std::move(loot));
    if (quest.kind==Quest::Item || quest.kind==Quest::Container) {
        if (!reader.refreshItems({},0,true,&scene)) return {};
        const auto& objects=reader.mapObjects();
        for (const auto& item:reader.items) {
            if (quest.kind==Quest::Item ? !isLoose(item.category) : !isChest(item.category) || item.empty) continue;
            if (!quest.matches(item.name)) continue;
            if (quest.kind==Quest::Container && (item.container>=objects.size() ||
                !inventory.hasLoot(item.container,objects[item.container],quest.loot))) continue;
            consider(item.position,item.name);
        }
        if (quest.kind==Quest::Container) return results;
    }
    if (!deliveries.empty()) {
        const auto& objects=reader.mapObjects();
        for (const auto& marker:reader.items) {
            if (!isChest(marker.category) || marker.empty || marker.container>=objects.size()) continue;
            auto held=inventory.stored(marker.container,objects[marker.container]);
            if (!held.empty()) consider(marker.position,held);
        }
    }
    bool joined=false;
    const bool stable=journal::visitActors(reader,[&](const std::string& id,uintptr_t sim,Array actors,uint32_t slot) {
        if (id.empty() || id.starts_with("zz_dummy_")) return;
        if (quest.kind!=Quest::Item && !quest.matches(id)) return;
        Actor actor{};
        bool dead{};
        if (!reader.get(actors.begin+slot*sizeof(Actor),actor) || !reader.readNpcDeath(actor.state,dead)) return;
        auto held=quest.kind==Quest::Item ? inventory.carried(slot,dead) : std::string{};
        if (quest.kind==Quest::Item ? held.empty() : dead) return;
        if (quest.kind==Quest::Escort && travelling(reader,actor.state)) joined=true;
        consider(actor.position,id,{sim,actors.begin,actor.state,slot,dead},std::move(held));
    });
    if (!stable) {
        std::erase_if(results,[](const Candidate& candidate){return candidate.actor.state!=0;});
        joined=false;
    }
    if (joined && !quest.destination.empty()) {
        Quest destination;
        destination.kind=Quest::Person;
        destination.names={quest.destination};
        auto end=targets(reader,destination,scene,locations);
        if (!end.empty()) return end;
    }
    if (quest.kind==Quest::Follow && results.empty()) place(locations.areas,quest.destination);
    return results;
}

struct Tracker {
    const journal::Quest* quest{};
    Progress progress;
    std::vector<int> counts;
    std::vector<Candidate> candidates;
    std::vector<Vec3> extra;
    size_t primary=SIZE_MAX;
    uintptr_t world{},simulation{};
    ULONGLONG next{},retry{};
    bool unavailable=false;

    std::wstring description(const Scenery& scene,bool details=false) const {
        if (!quest) return {};
        auto it=scene.labels.find(quest->topic);
        std::wstring text=it==scene.labels.end() ? std::wstring(quest->id.begin(),quest->id.end()) : it->second;
        if (counts.empty() || quest->amounts.size()!=quest->names.size()) return text;
        size_t finished=0;
        for (size_t i=0;i<quest->names.size();++i) {
            const bool known=i<counts.size() && counts[i]>=0;
            if (known && counts[i]>=quest->amounts[i]) ++finished;
            if (quest->names.size()>1) {
                if (!details || i>=3) continue;
                auto label=scene.labels.find(quest->names[i]);
                text+=L"  •  "+(label!=scene.labels.end() ? label->second :
                    std::wstring(quest->names[i].begin(),quest->names[i].end()));
            }
            text+=L"  "+(known ? std::to_wstring(counts[i]) : L"?")+L"/"+std::to_wstring(quest->amounts[i]);
        }
        if (quest->names.size()>1 && (!details || quest->names.size()>3))
            text+=tr(L"  Cele ",L"  Goals ")+std::to_wstring(finished)+L"/"+std::to_wstring(quest->names.size());
        return text;
    }

    bool choose(Vec3 player,std::optional<Waypoint>& target,journal::TrackedActor& actor) {
        size_t closest=SIZE_MAX;
        float distance=1e9f;
        for (size_t i=0;i<candidates.size();++i) {
            const auto d=(candidates[i].waypoint.point-player).squared();
            if (d<distance) { closest=i; distance=d; }
        }
        extra.clear();
        if (questAll) {
            auto show=[&](size_t i) {
                if (i!=closest) extra.push_back(candidates[i].waypoint.point);
            };
            ItemPins pins;
            if (quest && quest->kind==Quest::Item) pins.add(quest->remaining(counts));
            for (size_t i=0;i<candidates.size();++i) {
                const auto& c=candidates[i];
                if (c.item.empty()) show(i);
                else pins.consider(c.item,i,(c.waypoint.point-player).squared());
            }
            pins.nearest(show);
        }
        const bool changed=primary!=closest || target.has_value()!=(closest!=SIZE_MAX);
        primary=closest;
        if (primary==SIZE_MAX) {
            actor={};
            target.reset();
        } else {
            target=candidates[primary].waypoint;
            actor=candidates[primary].actor;
        }
        return changed;
    }

    bool suspend(std::optional<Waypoint>& target,journal::TrackedActor& actor) {
        const bool changed=target.has_value();
        target.reset();
        actor={};
        candidates.clear();
        extra.clear();
        counts.clear();
        primary=SIZE_MAX;
        retry=0;
        unavailable=false;
        return changed;
    }

    bool update(HANDLE process,const Reader& reader,const Scenery& scene,ULONGLONG now,
                std::optional<Waypoint>& target,journal::TrackedActor& actor,const g3::Locations& locations={}) {
        auto stop=[&] {
            *this={};
            actor={};
            target.reset();
            return true;
        };
        if (!reader.address.objects) return suspend(target,actor);
        uintptr_t currentSimulation{};
        if (reader.get(reader.address.app+profile::app::simulation,currentSimulation) && currentSimulation>65536) {
            if (simulation && simulation!=currentSimulation) return stop();
            simulation=currentSimulation;
        }
        auto state=findQuest(reader,quest->id);
        if (world!=reader.address.objects || (state && state->status!=1)) return stop();
        if (!state) return suspend(target,actor);
        Reader snapshot(process);
        snapshot.address=reader.address;
        snapshot.refreshPlayer();
        if (!snapshot.player) return suspend(target,actor);
        const bool item=quest->kind==journal::Quest::Item;
        if (item && !progress.inventory(reader)) return suspend(target,actor);
        auto current=progress.counts(reader,*quest,*state);
        const bool dynamic=item || quest->kind==Quest::Container || quest->kind==Quest::Escort ||
            quest->kind==Quest::Follow;
        bool rebuild=!retry || current!=counts || (!unavailable && (dynamic || candidates.empty()) && now>=retry);
        if (!rebuild) {
            for (auto& candidate:candidates) {
                if (!candidate.actor.state) continue;
                auto pos=candidate.actor.position(reader);
                if (!pos) { rebuild=true; break; }
                candidate.waypoint.point=*pos;
            }
        }
        if (rebuild) {
            auto remaining=quest->remaining(current);
            candidates=targets(snapshot,remaining,scene,locations);
            unavailable=candidates.empty() && (remaining.kind==Quest::Area || remaining.kind==Quest::Enclave ||
                remaining.kind==Quest::Unsupported || remaining.names.empty());
            const auto check=findQuest(reader,quest->id);
            if (!check) return suspend(target,actor);
            if (check->status!=1) return stop();
            counts=std::move(current);
            retry=now+3000;
        }
        const auto old=rebuild ? target : std::nullopt;
        auto previous=actor.state;
        bool changed=choose(*snapshot.player,target,actor);
        if (questAll && quest->kind==Quest::Follow && actor.state) {
            if (auto it=locations.areas.find(quest->destination);it!=locations.areas.end())
                extra.insert(extra.end(),it->second.begin(),it->second.end());
        }
        return changed || previous!=actor.state || (rebuild && old && target &&
            (old->name!=target->name || (!actor.state && (old->point-target->point).squared()>.01f)));
    }
};
} // namespace adanos::layers
