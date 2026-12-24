#pragma once

#include <windows.h>
#include "Scenery.h"
#include "AdanosProfile.h"
#include <chrono>
#include <string>
#include <optional>
#include <vector>

namespace adanos {

inline bool bonusStand(std::string_view id) {
    return id=="bs_alchemy" || id=="bs_smith" || id=="bs_ancientwisdom" ||
           id.find("bookstand_alchemy")!=id.npos || id.find("bookstand_smith")!=id.npos ||
           id.find("bookstand_ancientwisdom")!=id.npos || id.find("stoneplate_ancientwisdom")!=id.npos;
}

struct Marker {
    Vec3 position;
    Category category;
    std::string icon{};
    bool empty=false;
    std::string name{};
    float rise{};
    bool bonus=false;
    uint32_t container=UINT32_MAX;
    Category lock=Chest;
    bool keyAlternative=false;
    bool used=false;
    uint32_t blocker=UINT32_MAX;

    bool onPage(int filter) const {
        if (category>=Interactive) return false;
        if (category==Bookstand && (used || !bonusStand(name))) return false;
        if (filter==Important)
            return bonus || category==RarePlant || category==Tablet || category==Teleport ||
                   category==Egg || category==Bookstand || (category>=RichChest && category<=OldChest);
        if (filter==Bonuses) return bonus || category==Tablet || category==Bookstand;
        if (filter==Plant) return isPlant(category);
        if (filter==Potion) return category==Potion || category==BoostPotion;
        return filter==AllItems || category==filter;
    }

    std::wstring title(const Scenery& scene) const {
        if (category==Bookstand) {
            if (name.find("alchemy")!=name.npos) return L"Pulpit alchemii";
            if (name.find("smith")!=name.npos) return L"Pulpit kowalstwa";
            if (name.find("ancientwisdom")!=name.npos)
                return name.find("stoneplate")!=name.npos ? L"Kamienna tablica pradawnej wiedzy" :
                    L"Pulpit pradawnej wiedzy";
        }
        if (auto it=scene.labels.find(name);it!=scene.labels.end()) return it->second;
        if (category==HeavyChest) return L"Ciężka skrzynia";
        if (category==OldChest) return L"Stara skrzynia";
        if (category==RichChest) return L"Bogaty kufer";
        if (isChest(category)) return L"Kufer";
        if (category==Egg) return L"Smocze jajo";
        if (category==Boulder) return L"Kamienne koło";
        if (category==Bookstand) return icon=="it_stoneplate" ? L"Kamienna tablica" : L"Pulpit";
        if (auto it=scene.labels.find(icon);it!=scene.labels.end()) return it->second;
        std::string_view raw=name.empty() ? icon : name;
        if (raw.starts_with("it_")) raw.remove_prefix(3);
        if (raw.empty() || raw.starts_with('@')) return L"Przedmiot";
        std::wstring value(raw.begin(),raw.end());
        std::replace(value.begin(),value.end(),L'_',L' ');
        return value;
    }
};
struct Addresses { uintptr_t view{}, objects{}, actors{}, app{}; };

struct MenuState {
    uintptr_t app{},simulation{},menu{};
    uintptr_t clock{};
    uint8_t page{};
    bool paused{},canToggle{};
    bool sameWorld(const MenuState& other) const {
        return app && app==other.app && simulation==other.simulation && menu==other.menu;
    }
};

class Reader {
    HANDLE process;
    std::vector<Object> objects;
    std::vector<Object> mapSnapshot;
    std::vector<Actor> actors;
    std::vector<Pose> poses;
    std::vector<const Pose*> poseById;
    std::vector<size_t> active;
    uintptr_t scanCursor{};
    std::vector<uint8_t> scanBlock;
    Array previous{};
    ViewCache cache;
    ULONGLONG nextActors{};

    bool read(uintptr_t p, void* dest, size_t bytes) const {
        SIZE_T got{};
        return ReadProcessMemory(process, reinterpret_cast<const void*>(p), dest, bytes, &got) && got==bytes;
    }
    template<class T> bool get(uintptr_t p, T& value) const {
        return read(p, &value, sizeof(value));
    }
    std::string name(const Object& obj) const {
        if (!(obj.name[0]&1)) {
            if (obj.name[0]>44) return {};
            return {reinterpret_cast<const char*>(obj.name+1), size_t(obj.name[0]/2)};
        }
        size_t length;
        uintptr_t text;
        std::memcpy(&length, obj.name+8, 8);
        std::memcpy(&text, obj.name+16, 8);
        if (!length || length>128) return {};
        std::string result(length, '\0');
        if (!read(text,result.data(),length)) return {};
        return result;
    }
    bool actorTable(Array a) const {
        if (!a.valid(sizeof(Actor)) || a.end-a.begin<1000*sizeof(Actor)) return false;
        Actor sample[3];
        if (!read(a.begin+sizeof(Actor),sample,sizeof(sample))) return false;
        for (const auto& actor:sample)
            if (actor.state<65536 || actor.active>1 || actor.scale!=1.f || !(actor.position.squared()<1e8f))
                return false;
        return true;
    }
    // Both paths (App -> WorldInteraction and the live world descriptors)
    // must lead to the same interaction array before using App offsets.
    uintptr_t appWorld(uintptr_t app, const Array& characters) const {
        if (!characters.valid(sizeof(Pose)) || characters.end==characters.begin
            || characters.end-characters.begin>10000*sizeof(Pose)) return 0;
        uintptr_t interaction{}, world{}, objectsPtr{};
        Interactions table;
        if (!get(app+profile::app::objects,objectsPtr) || objectsPtr<=65536 ||
            !get(app+profile::app::interaction,interaction) || interaction<=65536 ||
            !get(interaction+profile::interaction::world,world) || objectsPtr!=world || !get(world,table) || !table.valid()) return 0;
        return world;
    }

    void updatePoses() {
        poses.clear();
        player.reset();
        auto app=address.app;
        if (!app) return;
        Array characters;
        if (!get(app+profile::app::poses,characters) || appWorld(app,characters)!=address.objects) return;
        poses.resize((characters.end-characters.begin)/sizeof(Pose));
        if (!read(characters.begin,poses.data(),poses.size()*sizeof(Pose))) poses.clear();
        refreshPlayer();
    }
    void inspect(uintptr_t base, const uint8_t* block, size_t size) {
        for (size_t i=0; i+sizeof(Interactions)<=size; i+=8) {
            uint32_t first;
            std::memcpy(&first,block+i,4);
            if (first==0x3f800000 && !address.view) {
                View v;
                std::memcpy(&v,block+i,sizeof(v));
                if (v.valid()) address.view=base+i;
            }
            if ((first&7) || !first || (address.app && address.objects && address.actors)) continue;
            Array entries;
            std::memcpy(&entries,block+i,sizeof(entries));
            if (!address.app || !address.objects) {
                auto app=base+i-profile::app::poses;
                if (auto world=appWorld(app,entries)) {
                    address.app=app;
                    address.objects=world;
                }
            }
            if (!address.objects && entries.valid(sizeof(Object)) && entries.end-entries.begin>=1000*sizeof(Object)) {
                Interactions table;
                std::memcpy(&table,block+i,sizeof(table));
                if (!table.valid()) continue;
                Object sample[4];
                if (read(table.entries.begin,sample,sizeof(sample))
                    && std::all_of(std::begin(sample),std::end(sample),[](const Object& o){
                        return o.kind>=2 && o.kind<=4 && o.removed<=1 && o.position.squared()<1e8f;
                    })) address.objects=base+i;
            }
            if (!address.actors && actorTable(entries)) address.actors=base+i;
        }
    }

public:
    Addresses address;
    std::vector<Marker> items, people;
    uint64_t itemRevision{};
    std::vector<Vec3> blockers;
    std::optional<Vec3> player;
    explicit Reader(HANDLE h):process(h) {}

    // Adanos 1.3.1 windowProc stores App in GWLP_USERDATA. Cross-check the
    // window, character list and both references to the interaction table.
    bool bindWindow(HWND game) {
        if (process!=GetCurrentProcess()) return false;
        DWORD pid=0;
        GetWindowThreadProcessId(game,&pid);
        if (pid!=GetCurrentProcessId()) return false;
        auto app=uintptr_t(GetWindowLongPtrW(game,GWLP_USERDATA));
        HWND owner{};
        Array characters;
        if (app<=65536 || !get(app,owner) || owner!=game || !get(app+profile::app::poses,characters)) return false;
        auto world=appWorld(app,characters);
        if (!world) return false;
        address.app=app;
        address.objects=world;
        return true;
    }

    MenuState menuState(HWND game) {
        if (!bindWindow(game)) return {};
        MenuState state{address.app};
        auto app=state.app;
        uint8_t paused{};
        if (!get(app+profile::app::simulation,state.simulation) || state.simulation<=65536 ||
            !get(state.simulation+profile::simulation::clock,state.clock) || state.clock<=65536 ||
            !get(state.clock+profile::clock::paused,paused) || paused>1 ||
            !get(app+profile::app::menu,state.menu) || state.menu<=65536 || !get(app+profile::app::page,state.page)) return {};
        state.paused=paused!=0;
        if (state.page!=0 && state.page!=7) return state;
        auto is=[&](uintptr_t address,uint8_t expected) {
            uint8_t value{};
            return get(address,value) && value==expected;
        };
        // Only normal gameplay and the top-level Escape menu are eligible.
        // Exclude pending Escape, console, free camera, dialogue and loading.
        state.canToggle=is(app+profile::app::running,1) && is(app+profile::app::playerValid,1)
            && is(app+profile::app::escape,0);
        for (auto offset:profile::app::blockers)
            if (!is(app+offset,0)) state.canToggle=false;
        if (state.page==7)
            for (auto offset:profile::app::menuBlockers)
                if (!is(state.menu+offset,0)) state.canToggle=false;
        return state;
    }

    template<class Node> bool findNode(uintptr_t node,uint32_t id,Node& entry) const {
        for (int level=0; node>65536 && level<32; ++level) {
            if (!get(node,entry)) break;
            if (id==entry.id) return true;
            node=id<entry.id ? entry.left : entry.right;
        }
        return false;
    }

    bool emptyInventory(uintptr_t node,uint32_t id) const {
        InventoryNode entry;
        if (!findNode(node,id,entry)) return false;
        const auto& a=entry.stacks;
        return a.begin==a.end && ((!a.begin && !a.limit) || a.valid(profile::interaction::stackSize));
    }

    // Reading a fixed lectern changes the used-point set independently of world objects.
    void refreshStands(const std::vector<size_t>& stands) {
        uintptr_t simulation{},state{},interaction{},root{};
        Array characters,points,check;
        auto app=address.app;
        if (stands.empty() || !app || !get(app+profile::app::poses,characters) ||
            appWorld(app,characters)!=address.objects ||
            !get(app+profile::app::interaction,interaction) || interaction<=65536 ||
            !get(interaction+profile::interaction::usedPoints,root) ||
            !get(app+profile::app::simulation,simulation) || simulation<=65536 ||
            !get(simulation+profile::simulation::state,state) || state<=65536 ||
            !get(state+profile::simulation::usePoints,points) || !points.valid(sizeof(HeroUsePoint))) return;
        std::vector<HeroUsePoint> data((points.end-points.begin)/sizeof(HeroUsePoint));
        if (data.empty() || !read(points.begin,data.data(),points.end-points.begin) ||
            !get(state+profile::simulation::usePoints,check) || check.begin!=points.begin || check.end!=points.end) return;
        for (const auto& point:data) {
            if (point.type!=64 && point.type!=99) continue;
            UsedPointNode node;
            if (point.used!=1 && !findNode(root,point.entity,node)) continue;
            for (auto i:stands)
                if ((items[i].position-point.position).squared()<.25f) items[i].used=true;
        }
    }

    void beginMap() { mapSnapshot.clear(); }

    void refreshChests() {
        uintptr_t interaction{}, world{}, root{};
        if (address.app && get(address.app+profile::app::interaction,interaction) && interaction>65536 &&
            get(interaction+profile::interaction::world,world) && world==address.objects) {
            if (!get(interaction+profile::interaction::containers,root)) root=0;
        }
        bool changed=false;
        for (auto& marker:items) {
            if (marker.container==UINT32_MAX) continue;
            bool empty=emptyInventory(root,marker.container);
            changed|=empty!=marker.empty;
            marker.empty=empty;
        }
        if (changed) ++itemRevision;
    }

    // Locate small CPU-side descriptors only, never scan graphics buffers.
    bool discover(unsigned budgetMs=0) {
        using Clock=std::chrono::steady_clock;
        const auto deadline=Clock::now()+std::chrono::milliseconds(budgetMs);
        MEMORY_BASIC_INFORMATION region{};
        ULONG_PTR low{},high{};
        // In the DLL our stack contains temporary copies of valid game descriptors.
        if (process==GetCurrentProcess()) GetCurrentThreadStackLimits(&low,&high);
        while (VirtualQueryEx(process,reinterpret_cast<void*>(scanCursor),&region,sizeof(region))) {
            auto base=reinterpret_cast<uintptr_t>(region.BaseAddress);
            scanCursor=base+region.RegionSize;
            if (!(base<high && scanCursor>low) && region.State==MEM_COMMIT && region.Type==MEM_PRIVATE &&
                region.Protect==PAGE_READWRITE && region.RegionSize<=2*1024*1024) {
                if (scanBlock.size()<region.RegionSize) scanBlock.resize(region.RegionSize);
                auto scratch=reinterpret_cast<uintptr_t>(scanBlock.data());
                if ((process!=GetCurrentProcess() || scratch>=scanCursor || scratch+scanBlock.size()<=base) &&
                    read(base,scanBlock.data(),region.RegionSize)) inspect(base,scanBlock.data(),region.RegionSize);
            }
            if (address.view && address.objects && address.actors && address.app) break;
            if (budgetMs && Clock::now()>=deadline) return false;
        }
        scanCursor=0;
        return true;
    }

    bool view(Camera& out) {
        if (!address.view) return false;
        View data{};
        if (!get(address.view,data) || !data.valid()) {
            SwitchToThread();
            if (!get(address.view,data)) data={};
        }
        if (!cache.update(data,GetTickCount64())) {
            address.view=0;
            return false;
        }
        out=cache.last;
        return true;
    }

    bool refreshItems(Vec3 eye, float range, bool wholeWorld=false, const Scenery* scenery=nullptr) {
        Interactions table, check;
        if (!get(address.objects,table) || !table.valid()) return false;
        objects.resize(table.count());
        if (!read(table.entries.begin,objects.data(),objects.size()*sizeof(Object))
            || !get(address.objects,check) || check.entries.begin!=table.entries.begin
            || check.entries.end!=table.entries.end) return false;
        if (wholeWorld && mapSnapshot.size()==objects.size() &&
            std::memcmp(mapSnapshot.data(),objects.data(),objects.size()*sizeof(Object))==0) {
            // Taking the last stack changes the inventory, not the world object.
            refreshChests();
            return true;
        }
        items.clear();
        ++itemRevision;
        if (!wholeWorld) mapSnapshot.clear();
        std::vector<Vec3> removedStands;
        for (const auto& o:objects) {
            const bool stand=wholeWorld && o.kind==3 && (o.useType==64 || o.useType==99);
            if (!o.visible()) {
                if (stand) removedStands.push_back(o.position);
                continue;
            }
            if (!(o.position.squared()<1e8f)) continue;
            if (!wholeWorld && !((o.position-eye).squared()<range*range)) continue;
            auto id=name(o);
            if (id.empty() && (stand || (o.kind==3 && o.useType==64))) id="bookstand";
            if (id.empty()) continue;
            for (auto& ch:id) if (ch>='A' && ch<='Z') ch+='a'-'A';
            unsigned use=o.useType;
            bool bonus=false;
            std::string alias;
            if (o.kind==2 && scenery) {
                auto trait=scenery->traits.find(id);
                if (trait==scenery->traits.end() && o.hasItemId==1) {
                    constexpr char hex[]="0123456789abcdef";
                    alias="@";
                    for (int j=0;j<16;++j) {
                        alias+=hex[o.itemId[j]>>4];
                        alias+=hex[o.itemId[j]&15];
                    }
                    if (auto match=scenery->aliases.find(alias);match!=scenery->aliases.end()) {
                        id=match->second;
                        trait=scenery->traits.find(id);
                    }
                }
                if (trait!=scenery->traits.end()) {
                    use=trait->second.use;
                    bonus=trait->second.bonus!=0;
                }
            }
            auto kind=stand ? Bookstand : classify(o.kind,id,use,bonus);
            const auto lock=isChest(kind) ? chestLock(o) : Chest;
            if (kind==Chest) kind=lock;
            bonus=bonus && (kind==Ring || kind==Amulet || kind==BoostPotion || kind==Food || kind==Document);
            std::string key;
            if (wholeWorld) key=id;
            if (isChest(kind)) id=kind==HeavyChest ? "it_chest_gold" : kind==RichChest ? "it_chest_good" : "it_chest_normal";
            else if (kind==Bookstand) id=use==99 || id.find("stoneplate")!=id.npos ? "it_stoneplate" : "it_book";
            else if (!alias.empty() && !scenery->tiles.contains(id)) id=std::move(alias);
            float fallback=isPlant(kind) ? .85f : isChest(kind) ? .95f : .25f;
            items.push_back({o.position,kind,std::move(id),false,std::move(key),o.topOffset(fallback),bonus});
            // ObjectRules::rolledContainer uses the array index as the key.
            if (isChest(kind)) {
                auto& marker=items.back();
                if (o.lootGenerated==1) marker.container=uint32_t(&o-objects.data());
                marker.lock=lock;
                marker.keyAlternative=o.hasKey==1 && marker.lock>=LockI && marker.lock<=LockIII;
            }
            if (kind==Boulder || (wholeWorld && kind==Bookstand)) items.back().used=o.usedByPlayer==1;
        }
        // Fixed lecterns are also placed in world nodes outside WorldInteraction.
        if (scenery || wholeWorld) {
            std::vector<size_t> known;
            for (size_t i=0;i<items.size();++i)
                if (items[i].category==Bookstand) known.push_back(i);
            if (scenery) for (const auto& stand:scenery->stands) {
                if (!wholeWorld && (stand.point-eye).squared()>=range*range) continue;
                auto matches=[&](Vec3 p){return (p-stand.point).squared()<.25f;};
                if (std::any_of(removedStands.begin(),removedStands.end(),matches)) continue;
                auto found=std::find_if(known.begin(),known.end(),[&](size_t i){return matches(items[i].position);});
                bool stone=std::string_view(stand.name).find("stoneplate")!=std::string_view::npos;
                auto icon=stone ? "it_stoneplate" : "it_book";
                if (found!=known.end()) {
                    // Fill in a missing template without losing the live read flag.
                    auto& item=items[*found];
                    if (wholeWorld && !bonusStand(item.name) && bonusStand(stand.name)) {
                        item.name=stand.name;
                        item.icon=icon;
                    }
                    continue;
                }
                known.push_back(items.size());
                items.push_back({stand.point,Bookstand,icon,false,stand.name,1.6f});
            }
            if (wholeWorld) refreshStands(known);
        }
        refreshChests();
        if (wholeWorld) mapSnapshot.swap(objects);
        return true;
    }

    void refreshPlayer() {
        player.reset();
        auto app=address.app;
        uintptr_t objectsPtr{};
        Vec3 point{};
        uint8_t valid{};
        if (app && get(app+profile::app::objects,objectsPtr) && objectsPtr==address.objects &&
            get(app+profile::app::playerValid,valid) && valid==1 && get(app+profile::app::player,point) && point.squared()<1e8f)
            player=point;
    }

    // GameSimulation::heroParty also includes companions waiting for the hero.
    bool heroParty(uintptr_t state) const {
        uint8_t member{},waiting{},following{};
        uint32_t leader{};
        return get(state+profile::npc::member,member) && member==1 &&
            ((get(state+profile::npc::waiting,waiting) && waiting==1) ||
             (get(state+profile::npc::following,following) && following==1 && get(state+profile::npc::leader,leader) && leader==0));
    }

    void refreshActors(ULONGLONG now,Vec3 eye={},float range=10000.f,bool enemyCenter=false) {
        people.clear();
        blockers.clear();
        updatePoses();
        if (!address.actors) return;
        Array a;
        if (!get(address.actors,a) || !actorTable(a)) {
            address.actors=0;
            return;
        }
        if (now>=nextActors || previous.begin!=a.begin || previous.end!=a.end) {
            previous={};
            actors.resize((a.end-a.begin)/sizeof(Actor));
            if (!read(a.begin,actors.data(),actors.size()*sizeof(Actor))) return;
            active.clear();
            for (size_t i=1;i<actors.size();++i)
                if (actors[i].active==1) active.push_back(i);
            nextActors=now+800;
            previous=a;
        }
        poseById.assign(actors.size(),nullptr);
        uintptr_t bodies{};
        if (player && !get(address.app+profile::app::bodies,bodies)) bodies=0;
        for (const auto& pose:poses)
            if (pose.id<poseById.size()) poseById[pose.id]=&pose;
        for (auto i:active) {
            Actor actor;
            uint8_t dead;
            if (!read(a.begin+i*sizeof(Actor),&actor,offsetof(Actor,tail))
                || actor.active!=1 || actor.scale!=1.f || actor.state<65536) continue;
            auto pose=poseById[i];
            auto feet=actor.position;
            if (pose && (pose->feet()-feet).squared()<2500) feet=pose->feet();
            else pose=nullptr;
            if ((feet-eye).squared()>range*range && (!pose || !pose->hasRagdoll ||
                (pose->ragdoll-eye).squared()>range*range)) continue;
            if (!get(actor.state+profile::npc::dead,dead) || dead>1) continue;
            auto category=dead ? Corpse : disposition(pose);
            if (!dead && pose && pose->party==1 && heroParty(actor.state)) category=Companion;
            bool center=enemyCenter && (category==Hostile || category==Unfriendly);
            auto anchor=pose ? pose->anchor(dead!=0,center) : feet+Vec3{0,dead?.45f:2.1f,0};
            people.push_back({anchor,category,{},dead && emptyInventory(bodies,uint32_t(i))});
            if (!dead) {
                people.back().blocker=uint32_t(blockers.size());
                blockers.push_back(feet);
            }
        }
    }
};
} // namespace adanos
