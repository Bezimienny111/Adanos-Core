// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Language.h"

#include <windows.h>
#include <array>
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
    union { uint16_t actorSlot=UINT16_MAX; uint16_t visualSlot; };
    uint32_t container=UINT32_MAX;
    Category lock=Chest;
    bool keyAlternative=false;
    bool used=false;
    uint8_t layers=0; // API 1 padding before blocker
    uint32_t blocker=UINT32_MAX;

    bool onPage(int filter) const {
        if (mapLayers && layers) {
            if (filter>=QuestLayer && filter<=TreasureLayer) return layers & (1u<<(filter-QuestLayer));
            if (filter==Important || filter==AllItems) return true;
        }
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
        if (mapLayers && (layers&Treasure)) return tr(L"Piracki skarb",L"Pirate treasure");
        if (mapLayers && (layers&Ore)) {
            if (icon=="it_gold") return tr(L"Złoże złota",L"Gold vein");
            if (icon=="it_ironore") return tr(L"Złoże żelaza",L"Iron vein");
            if (icon=="it_sulfur") return tr(L"Złoże siarki",L"Sulfur vein");
            return tr(L"Złoże magicznej rudy",L"Magic ore vein");
        }
        if (category==Bookstand) {
            if (name.find("alchemy")!=name.npos) return tr(L"Pulpit alchemii",L"Alchemy lectern");
            if (name.find("smith")!=name.npos) return tr(L"Pulpit kowalstwa",L"Smithing lectern");
            if (name.find("ancientwisdom")!=name.npos)
                return name.find("stoneplate")!=name.npos ? tr(L"Kamienna tablica pradawnej wiedzy",L"Ancient knowledge tablet") :
                    tr(L"Pulpit pradawnej wiedzy",L"Ancient knowledge lectern");
        }
        if (auto it=scene.labels.find(name);it!=scene.labels.end()) return it->second;
        if (category==HeavyChest) return tr(L"Ciężka skrzynia",L"Heavy chest");
        if (category==OldChest) return tr(L"Stara skrzynia",L"Old chest");
        if (category==RichChest) return tr(L"Bogaty kufer",L"Large chest");
        if (isChest(category)) return tr(L"Kufer",L"Chest");
        if (category==Egg) return tr(L"Smocze jajo",L"Dragon egg");
        if (category==Boulder) return tr(L"Kamienne koło",L"Millstone");
        if (category==Bookstand) return icon=="it_stoneplate" ? tr(L"Kamienna tablica",L"Stone tablet") : tr(L"Pulpit",L"Lectern");
        if (auto it=scene.labels.find(icon);it!=scene.labels.end()) return it->second;
        std::string_view raw=name.empty() ? icon : name;
        if (raw.starts_with("it_")) raw.remove_prefix(3);
        if (raw.empty() || raw.starts_with('@')) return tr(L"Przedmiot",L"Item");
        std::wstring value(raw.begin(),raw.end());
        std::replace(value.begin(),value.end(),L'_',L' ');
        return value;
    }
    std::wstring mapTitle(const Scenery& scene) const {
        auto label=title(scene);
        if (mapLayers && (layers&Mission) && (category==Npc || category==Corpse)) {
            if (category==Corpse) label=tr(L"Ciało – ",L"Body – ")+label;
            auto item=scene.labels.find(icon);
            if (item!=scene.labels.end() && item->second!=label) label+=L" • "+item->second;
        }
        if (lock==KeyChest) label+=tr(L" (klucz)",L" (key)");
        if (lock>=LockI && lock<=LockIII) {
            label+=tr(L" (zamek ",L" (lock ");
            label+=std::wstring(int(lock)-int(LockI)+1,L'I');
            label+=keyAlternative ? tr(L" lub klucz)",L" or key)") : L")";
        }
        if (empty && isChest(category)) label+=tr(L" (bez łupu)",L" (empty)");
        if (used) label+=tr(L" (użyte)",L" (used)");
        return label;
    }
};
static_assert(sizeof(Marker)==112 && offsetof(Marker,container)==96 && offsetof(Marker,blocker)==108);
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

struct HeroProgress {
    int32_t xp,level,points;
    bool operator==(const HeroProgress&) const=default;
};

struct Vital {
    int32_t current,maximum;
    bool valid() const { return maximum>0 && current>=0; }
    bool operator==(const Vital&) const=default;
};
using HeroVitals=std::array<Vital,3>; // Health, Endurance, Mana in App::fillHudState.
static_assert(sizeof(HeroVitals)==24);

struct HudValues {
    std::optional<HeroProgress> progress;
    std::optional<HeroVitals> vitals;
    std::optional<Vital> focus;
    bool operator==(const HudValues&) const=default;
    explicit operator bool() const { return progress || vitals || focus; }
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

public:
    bool read(uintptr_t p, void* dest, size_t bytes) const {
        SIZE_T got{};
        return ReadProcessMemory(process, reinterpret_cast<const void*>(p), dest, bytes, &got) && got==bytes;
    }
    template<class T> bool get(uintptr_t p, T& value) const {
        return read(p, &value, sizeof(value));
    }
    bool readNpcDeath(uintptr_t state,bool& dead) const {
        uint8_t flags{};
        if (state<=65536 || !get(state+profile::npc::lifeFlags,flags)) return false;
        dead=(flags & profile::npc::deadMask)!=0;
        return true;
    }
    std::string name(const Object& obj) const { return engineString(obj.name); }
    std::string engineString(const uint8_t (&bytes)[24]) const {
        if (!(bytes[0]&1)) {
            if (bytes[0]>44) return {};
            return {reinterpret_cast<const char*>(bytes+1), size_t(bytes[0]/2)};
        }
        size_t length;
        uintptr_t text;
        std::memcpy(&length, bytes+8, 8);
        std::memcpy(&text, bytes+16, 8);
        if (!length || length>128) return {};
        std::string result(length, '\0');
        if (!read(text,result.data(),length)) return {};
        return result;
    }
private:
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
            if (!address.view && (first==0x3f800000 || first==0)) {
                // Skip zero-filled blocks before copying an entire RT view.
                float slice;
                std::memcpy(&slice,block+i+offsetof(View,after)+sizeof(float),sizeof(slice));
                View v;
                if (slice==1) {
                    std::memcpy(&v,block+i,sizeof(v));
                    if (v.valid()) address.view=base+i;
                }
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
    // Kept outside Marker so existing ItemMap and Locator DLLs keep their stride.
    struct PoseRef { uint32_t slot,id; bool dead,center; };
    std::vector<PoseRef> personPoses;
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

    std::optional<HeroProgress> readProgress(uintptr_t app) const {
        uintptr_t owner{},check{};
        int32_t fields[4]{};
        if (app<=65536 || !get(app+profile::app::progressOwner,owner) || owner<=65536 ||
            owner>UINTPTR_MAX-profile::progress::data-sizeof(fields) ||
            !get(owner+profile::progress::data,fields) ||
            !get(app+profile::app::progressOwner,check) || check!=owner) return {};
        return HeroProgress{fields[0],fields[2],fields[3]};
    }

    // App::fillFocus uses an optional actor id, separate from the combat lock.
    std::optional<Vital> focusHealth(uintptr_t app,uintptr_t simulation) const {
        struct Target { uint32_t id; uint8_t present; };
        Target target{},after{};
        Array entries{},check{};
        const auto focusAddress=app+profile::app::focusNpc;
        const auto table=simulation+profile::simulation::actors;
        if (!get(focusAddress,target) || target.present!=1 || !target.id ||
            !get(table,entries) || !entries.valid(sizeof(Actor)) ||
            target.id>=(entries.end-entries.begin)/sizeof(Actor)) return {};
        const auto actor=entries.begin+target.id*sizeof(Actor);
        uintptr_t state{};
        bool dead{};
        int32_t points[5]{};
        static_assert(profile::npc::health==profile::npc::maxHealth+4*sizeof(int32_t));
        if (!get(actor,state) || !readNpcDeath(state,dead) || dead || !get(actor+profile::npc::maxHealth,points) ||
            points[0]<=0 || points[4]<=0 || !get(table,check) || check.begin!=entries.begin ||
            check.end!=entries.end || !get(focusAddress,after) || after.present!=1 || after.id!=target.id) return {};
        return Vital{points[4],points[0]};
    }

    HudValues hudValues(HWND game,bool xp,bool vitals,bool focus=false) {
        const auto state=menuState(game);
        if (!state.canToggle || state.paused || state.page!=0) return {};
        HudValues values;
        if (xp) values.progress=readProgress(state.app);
        if (focus) values.focus=focusHealth(state.app,state.simulation);
        HeroVitals bars{};
        if (vitals && get(state.app+profile::app::vitals,bars)) values.vitals=bars;
        const auto after=menuState(game);
        if (!state.sameWorld(after) || !after.canToggle || after.paused || after.page!=0) return {};
        return values;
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
    const std::vector<Object>& mapObjects() const { return mapSnapshot; }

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

    bool refreshItems(Vec3 eye, float range, bool wholeWorld=false, const Scenery* scenery=nullptr,bool* rebuilt=nullptr) {
        if (rebuilt) *rebuilt=false;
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
            for (auto& ch:id) if (ch>='A' && ch<='Z') ch+='a'-'A';
            unsigned use=o.useType;
            bool bonus=false;
            bool teleport=false;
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
                    teleport=trait->second.teleport!=0;
                }
            }
            if (id.empty()) continue;
            auto kind=stand ? Bookstand : teleport ? Teleport : classify(o.kind,id,use,bonus);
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
            if (!wholeWorld && o.kind==2 && isLoose(kind)) {
                const auto index=&o-objects.data();
                items.back().visualSlot=index<UINT16_MAX ? uint16_t(index) : UINT16_MAX;
            }
            // ObjectRules::rolledContainer uses the array index as the key.
            if (isChest(kind)) {
                auto& marker=items.back();
                if (o.lootGenerated==1 || (wholeWorld && mapLayers)) marker.container=uint32_t(&o-objects.data());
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
        if (rebuilt) *rebuilt=true;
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

    unsigned refreshActors(ULONGLONG now,Vec3 eye={},float range=10000.f,bool enemyCenter=false) {
        unsigned poseOnly=0;
        personPoses.clear();
        people.clear();
        blockers.clear();
        updatePoses();
        // Use the same ID table as focusHealth when the current world has
        // published poses. Only the legacy discovery path needs a sample heuristic.
        Array a{};
        uintptr_t simulation{};
        const bool direct=!poses.empty() && get(address.app+profile::app::simulation,simulation) &&
            simulation>65536 && simulation<(1ull<<47) &&
            get(simulation+profile::simulation::actors,a) && a.valid(sizeof(Actor)) && a.end>a.begin;
        if (direct) address.actors=simulation+profile::simulation::actors;
        else if (!address.actors || !get(address.actors,a) || !actorTable(a)) {
            address.actors=0;
            return 0;
        }
        if (now>=nextActors || previous.begin!=a.begin || previous.end!=a.end) {
            previous={};
            actors.resize((a.end-a.begin)/sizeof(Actor));
            if (!read(a.begin,actors.data(),actors.size()*sizeof(Actor))) return 0;
            active.clear();
            for (size_t i=1;i<actors.size();++i)
                if (actors[i].active==1) active.push_back(i);
            nextActors=now+800;
            previous=a;
        }
        poseById.assign(actors.size(),nullptr);
        uintptr_t bodies{};
        if (player && !get(address.app+profile::app::bodies,bodies)) bodies=0;
        // Keep the 800 ms cache for distant actors, but include live poses
        // immediately, even when active is zero. Never cache these extra IDs.
        const auto cachedCount=active.size();
        for (const auto& pose:poses) {
            if (!pose.id || pose.id>=poseById.size() || poseById[pose.id] ||
                !(pose.feet().squared()<1e8f)) continue;
            poseById[pose.id]=&pose;
            if (actors[pose.id].active!=1) active.push_back(pose.id);
        }
        for (auto i:active) {
            Actor actor;
            bool dead{};
            if (!read(a.begin+i*sizeof(Actor),&actor,offsetof(Actor,tail))
                || actor.state<65536 || actor.active>1) continue;
            auto pose=poseById[i];
            if (pose && !direct && !((pose->feet()-actor.position).squared()<2500)) pose=nullptr;
            if (!pose && (actor.active!=1 || !(actor.position.squared()<1e8f))) continue;
            auto feet=pose ? pose->feet() : actor.position;
            if ((feet-eye).squared()>range*range && (!pose || !pose->hasRagdoll ||
                (pose->ragdoll-eye).squared()>range*range)) continue;
            if (!readNpcDeath(actor.state,dead)) continue;
            auto category=dead ? Corpse : disposition(pose);
            if (!dead && pose && pose->party==1 && heroParty(actor.state)) category=Companion;
            bool center=enemyCenter && (category==Hostile || category==Unfriendly);
            auto anchor=pose ? pose->anchor(dead,center) : feet+Vec3{0,dead?.45f:2.1f,0};
            people.push_back({anchor,category,{},dead && emptyInventory(bodies,uint32_t(i))});
            personPoses.push_back({pose ? uint32_t(pose-poses.data()) : UINT32_MAX,uint32_t(i),dead,center});
            if (!dead) {
                if (!actor.active) ++poseOnly;
                people.back().blocker=uint32_t(blockers.size());
                blockers.push_back(feet);
            }
        }
        active.resize(cachedCount);
        return poseOnly;
    }
};
} // namespace adanos
