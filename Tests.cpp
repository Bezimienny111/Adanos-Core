// SPDX-License-Identifier: MPL-2.0
#include "Runtime.h"
#include "../Adanos-TimeMultiplier/TimeMultiplier.h"
#include "../Adanos-ItemMap/ItemMap.h"
#include "../Adanos-VobLocator/VobLocator.h"
#include "../Adanos-FPS/FpsMeter.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <psapi.h>
#include <tlhelp32.h>
#pragma comment(lib,"psapi.lib")

using namespace adanos;

// A hidden test window records directed key pairs. The test drives the game's
// delayed menu/clock acknowledgement independently from the request.
static int keyDowns{},keyUps{};
static LRESULT CALLBACK menuWindow(HWND window,UINT message,WPARAM key,LPARAM data) {
    if (key==VK_ESCAPE && message==WM_KEYDOWN) ++keyDowns;
    if (key==VK_ESCAPE && message==WM_KEYUP) ++keyUps;
    return DefWindowProcW(window,message,key,data);
}

static void testPause(Reader& reader,uint8_t* app) {
    WNDCLASSW cls{};
    cls.lpfnWndProc=menuWindow;
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.lpszClassName=L"AdanosOfflineMenu";
    assert(RegisterClassW(&cls));
    HWND game=CreateWindowW(cls.lpszClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,cls.hInstance,nullptr);
    assert(game);
    std::vector<uint8_t> simulation(0x10808),clock(0x1270),menu(0xb10);
    auto pointer=[](uint8_t* to,void* value) { std::memcpy(to,&value,sizeof(value)); };
    pointer(app,game);
    pointer(app+0xfc0,simulation.data());
    pointer(simulation.data()+0x10800,clock.data());
    pointer(app+0x2fd0,menu.data());
    app[0x741]=1;
    SetWindowLongPtrW(game,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(app));
    auto& page=app[0x2b10];
    auto& paused=clock[0x1250];
    {
        std::vector<uint8_t> owner(0x5f8);
        int32_t sample[]{6250,123,4,7};
        std::memcpy(owner.data()+0x5e8,sample,sizeof(sample));
        pointer(app+0x2f38,owner.data());
        const HeroProgress expected{6250,4,7};
        const HeroVitals bars{{{123,200},{0,150},{89,120}}};
        std::memcpy(app+0x15b0,&bars,sizeof(bars));
        auto both=reader.hudValues(game,true,true);
        assert(both.progress==expected && both.vitals==bars);
        assert(!reader.hudValues(game,true,false).vitals);
        assert(!reader.hudValues(game,false,true).progress);
        Actor actors[2]{};
        uint8_t state[256]{};
        actors[1].state=reinterpret_cast<uintptr_t>(state);
        auto first=reinterpret_cast<uintptr_t>(actors);
        Array table{first,first+sizeof(actors),first+sizeof(actors)};
        std::memcpy(simulation.data()+0x10278,&table,sizeof(table));
        int32_t points[]{1000,40,40,75,993};
        std::memcpy(reinterpret_cast<uint8_t*>(&actors[1])+0x700,points,sizeof(points));
        uint32_t id=1;
        std::memcpy(app+0x1b20,&id,sizeof(id));
        app[0x1b24]=1;
        auto focus=[&] { return reader.hudValues(game,false,false,true).focus; };
        const Vital expectedHp{993,1000};
        assert(focus()==expectedHp && !reader.hudValues(game,true,true).focus);
        app[0x1b24]=0;
        assert(!focus());
        app[0x1b24]=1;
        app[0x1b20]=2;
        assert(!focus());
        app[0x1b20]=1;
        state[0x94]=0x10;
        assert(!focus());
        state[0x94]=0;
        page=7;
        assert(!reader.hudValues(game,true,true,true));
        page=0;
        paused=1;
        assert(!reader.hudValues(game,true,true,true));
        paused=0;
        assert(focus()==expectedHp);
        app[0x1b24]=0;
        puts("Focus HP: current/max, deselection, invalid id, death and pause OK");
        pointer(app+0x2f38,nullptr);
        auto onlyBars=reader.hudValues(game,true,true);
        assert(!onlyBars.progress && onlyBars.vitals==bars);
        puts("XP and UIUtilities memory layouts, menu, pause and independent reads OK");
    }
    {
        TimeMultiplier speed;
        pointer(simulation.data()+0x107f8,game);
        auto epoch=[&]() {
            int64_t value;
            std::memcpy(&value,clock.data()+0x1248,sizeof(value));
            return value;
        };
        FpsSettings settings;
        auto frame=[&](int64_t ms,bool toggle=false) {
            return speed.frame(game,ms*1000000,settings,toggle);
        };
        assert(frame(10)==10 && frame(20,true)==15 && epoch()==0);
        assert(frame(40,true)==15 && epoch()==-10000000);
        assert(frame(60)==15 && frame(80,true)==10 && !settings.active && epoch()==-20000000);
        settings.rate=17;
        settings.active=1;
        assert(frame(100)==17 && frame(120)==17 && epoch()==-34000000);
        paused=1;
        assert(frame(140)==10 && epoch()==-34000000);
        paused=0;
        page=7;
        assert(frame(160)==10);
        page=0;
        assert(frame(180)==17 && frame(500)==17 && epoch()==-34000000);
        assert(frame(520,true)==10 && frame(540)==10 && epoch()==-34000000);
        {
            using namespace std::chrono_literals;
            static HWND owner;
            static int64_t ns;
            owner=game;
            Modules modules;
            modules.gameThread=GetCurrentThreadId();
            modules.settings.rate=20;
            modules.settings.active=1;
            modules.features.time=[](FpsSettings& config) {
                static TimeMultiplier multiplier;
                return multiplier.frame(owner,ns,config,false);
            };
            const auto start=Modules::Clock::time_point{}+1s;
            const auto before=epoch();
            // 50 game frames with several submits each. Presentation moves
            // to a worker for half a second and then returns to the game.
            for (int i=0;i<=50;++i) {
                auto at=start+i*20ms;
                ns=1000000000LL+i*20000000LL;
                if (!i || i>25) modules.updateGame(false,at);
                modules.updateGame(true,at);
                if (i==25) assert(modules.timeOnSubmit && before-epoch()==500000000);
                ns+=1000000;
                modules.updateGame(true,at+1ms);
            }
            assert(modules.boost==20 && !modules.timeOnSubmit && before-epoch()==1000000000);
            puts("TimeMultiplier x2: one extra second over 1 s across both render paths OK");
        }
        pointer(simulation.data()+0x107f8,nullptr);
        assert(frame(560,true)==10 && !settings.active);
        puts("Time toggle: hold, fixed 1.7x, pause, menu, long frame, reset and stopped thread OK");
    }
    {
        PanelPause pause(reader);
        assert(!pause.update(game,true,100) && keyDowns==1);
        assert(!pause.update(game,true,115) && keyDowns==1);
        page=7;
        assert(!pause.update(game,true,130));
        paused=1;
        assert(pause.update(game,true,145) && keyDowns==1);
        assert(!pause.update(game,false,160) && keyDowns==2);
        assert(pause.update(game,true,180)); // already paused by player
        assert(!pause.update(game,false,200) && keyDowns==2);
        page=1;
        paused=0;
        assert(!pause.update(game,true,220) && keyDowns==2);
        pause.update(game,false,240);
        page=0;
        pause.update(game,true,260);
        pause.update(game,false,270); // closed before the first game frame
        page=7;
        pause.update(game,false,290);
        assert(keyDowns==4);
        page=0;
        pause.update(game,true,310);
        page=7;
        menu[0x30]=1;
        pause.update(game,false,330);
        assert(keyDowns==5); // user has entered a submenu
        page=menu[0x30]=0;
        pause.update(game,true,350);
        page=7;
    }
    assert(keyDowns==7 && keyUps==7);
    {
        PanelPause pause(reader);
        page=0;
        app[0x640]=1;
        assert(!pause.update(game,true,400) && keyDowns==7);
        pause.update(game,false,415);
        app[0x640]=0;
        pause.update(game,true,430);
        assert(keyDowns==8);
        pause.update(game,true,2100);
        page=7;
        paused=1;
        assert(pause.update(game,true,2200));
        pause.update(game,false,2300);
        assert(keyDowns==8 && keyUps==8);
    }
    assert(DestroyWindow(game));
    assert(UnregisterClassW(cls.lpszClassName,cls.hInstance));
    puts("F6/F7 pause, delayed acknowledgement, existing pause, submenu and shutdown OK");
}

static void simulatedWorld() {
    std::vector<Object> entries(1000);
    auto place=[&](size_t i,const char* name,Vec3 point) {
        Object& object=entries[i];
        object.kind=2;
        object.focusable=1;
        object.position=point;
        object.name[0]=uint8_t(std::strlen(name)*2);
        std::memcpy(object.name+1,name,std::strlen(name));
    };
    place(0,"It_Apple",{4,0,9});
    place(1,"It_Potion_Health",{-1625,80,900});
    auto start=reinterpret_cast<uintptr_t>(entries.data());
    uintptr_t end=start+entries.size()*sizeof(Object);
    Interactions table{{start,end,end},{500000,732000,732000},{},1000};
    Reader reader(GetCurrentProcess());
    reader.address.objects=reinterpret_cast<uintptr_t>(&table);
    assert(reader.refreshItems({},35) && reader.items.size()==1);
    assert(reader.refreshItems({},35,true) && reader.items.size()==2);
    auto revision=reader.itemRevision;
    assert(reader.refreshItems({},35,true) && reader.itemRevision==revision);
    assert(reader.items[0].name=="it_apple");
    assert(reader.items[1].icon=="it_potion_health");
    entries[0].removed=1;
    assert(reader.refreshItems({},35,true) && reader.items.size()==1);
    assert(reader.itemRevision!=revision);
    entries[0].removed=0;
    place(0,"It_Axe_Orc_01",{6,0,8});
    assert(reader.refreshItems({},35) && reader.items[0].category==Weapon);
    place(0,"Old_Potion",{6,0,8});
    entries[0].hasItemId=1;
    entries[0].itemId[0]=0xfa;
    Scenery scene;
    assert(reader.refreshItems({},35,false,&scene));
    assert(reader.items[0].icon=="@fa000000000000000000000000000000");
    scene.aliases.emplace(reader.items[0].icon,"it_potion_mcmax");
    scene.traits["it_potion_mcmax"]={16,1};
    entries[0].name[0]=0;
    assert(reader.refreshItems({},35,false,&scene) && reader.items.size()==1);
    assert(reader.items[0].category==BoostPotion);
    assert(reader.refreshItems({},35,true,&scene));
    assert(reader.items[0].category==BoostPotion && reader.items[0].name=="it_potion_mcmax");
    assert(reader.items[0].onPage(Important) && reader.items[0].onPage(Potion));
    assert(reader.items[0].onPage(Bonuses) && !reader.items[0].onPage(Food));
    place(0,"Chest_Unique_Weapon",{6,0,8});
    entries[0].kind=3;
    assert(reader.refreshItems({},35,true,&scene) && reader.items[0].category==HeavyChest);
    assert(reader.items[0].icon=="it_chest_gold" && reader.items[0].title(scene)==L"Ciężka skrzynia");
    place(0,"Unique_Mage",{6,0,8});
    entries[0].kind=3;
    assert(reader.refreshItems({},35,true,&scene) && reader.items[0].category==OldChest);
    assert(reader.items[0].icon=="it_chest_normal" && reader.items[0].title(scene)==L"Stara skrzynia");

    uint8_t state[0x1da]{};
    // Ardea, 1.3.1: looted orcs and slaves have 0x10 at +0x94 and zero at +0x99.
    state[0x94]=0x10;
    std::vector<Actor> characters(1000);
    for (auto& actor:characters) {
        actor.scale=1;
        actor.state=reinterpret_cast<uintptr_t>(state);
    }
    characters[29].active=1;
    start=reinterpret_cast<uintptr_t>(characters.data());
    end=start+characters.size()*sizeof(Actor);
    Array actorList{start,end,end};
    reader.address.actors=reinterpret_cast<uintptr_t>(&actorList);

    Pose pose{};
    pose.id=29;
    pose.hasRagdoll=1;
    pose.ragdoll={-3,0,7};
    start=reinterpret_cast<uintptr_t>(&pose);
    Array poses{start,start+sizeof(pose),start+sizeof(pose)};
    InventoryNode inventory{};
    inventory.id=29;
    inventory.stacks={100000,100040,100080};
    std::array<uint8_t,0xc000> app{};
    std::array<uint8_t,0xc38> interaction{};
    auto set=[&](size_t offset,const auto& value) {
        std::memcpy(app.data()+offset,&value,sizeof(value));
    };
    std::memcpy(interaction.data()+0xf0,&reader.address.objects,sizeof(uintptr_t));
    set(0x2880,reader.address.objects);
    set(0x28a0,interaction.data());
    set(0x1478,poses);
    set(0x1490,Vec3{1,2,3});
    set(0x1630,uint8_t(1));
    set(0x37b0,&inventory);
    reader.address.app=reinterpret_cast<uintptr_t>(app.data());
    InventoryNode chest{};
    chest.id=0;
    entries[0].entity=512;
    auto root=&chest;
    std::memcpy(interaction.data()+0xbe8,&root,sizeof(root));
    assert(reader.refreshItems({},35) && !reader.items[0].empty);
    entries[0].lootGenerated=1;
    chest.stacks={100000,100040,100080};
    assert(reader.refreshItems({},35,true) && !reader.items[0].empty);
    revision=reader.itemRevision;
    chest.stacks.end=chest.stacks.begin;
    assert(reader.refreshItems({},35,true) && reader.items[0].empty && reader.itemRevision!=revision);
    assert(reader.refreshItems({},35) && reader.items[0].empty);
    chest.stacks.limit++;
    assert(reader.refreshItems({},35) && !reader.items[0].empty);
    chest.stacks={};
    chest.id=512;
    assert(reader.refreshItems({},35) && !reader.items[0].empty);
    chest.id=0;
    assert(reader.refreshItems({},35) && reader.items[0].empty);
    puts("Generated, partial, depleted, malformed and missing chest inventories OK");
    auto& box=entries[0];
    box.locked=1;
    box.lockLevel=2;
    box.hasKey=1;
    assert(reader.refreshItems({},35) && reader.items[0].category==OldChest);
    assert(reader.items[0].lock==LockII && reader.items[0].keyAlternative);
    place(0,"Chest_Normal",{6,0,8});
    box.kind=3;
    for (int level=1;level<=3;++level) {
        box.lockLevel=level;
        assert(reader.refreshItems({},35,true));
        assert(reader.items[0].category==int(LockI)+level-1 && !reader.items[0].onPage(Important));
    }
    box.lockLevel=4;
    assert(reader.refreshItems({},35,true) && reader.items[0].category==KeyChest);
    box.locked=0;
    assert(reader.refreshItems({},35,true) && reader.items[0].category==Chest);
    puts("Special chests, key alternatives, lock tiers and unlocking OK");
    box.useType=102;
    assert(reader.refreshItems({},35) && reader.items[0].category==Boulder && !reader.items[0].used);
    box.usedByPlayer=1;
    assert(reader.refreshItems({},35,true) && reader.items[0].used);
    box.useType=64;
    box.name[0]=0;
    scene.stands={{box.position,"bookstand_alchemy_01"},{{1000,0,20},"bookstand_chronicles_01"},
                  {{1100,0,20},"stoneplate_ancientwisdom_01"}};
    assert(reader.refreshItems({},35,false,&scene) && reader.items.size()==1);
    assert(reader.refreshItems({},35,true,&scene) && reader.items.size()==4);
    assert(reader.items[0].used && reader.items[0].title(scene)==L"Pulpit alchemii");
    for (int filter:{int(Bookstand),Important,Bonuses,AllItems}) {
        assert(!reader.items[0].onPage(filter) && !reader.items[2].onPage(filter));
        assert(reader.items.back().onPage(filter));
    }
    box.usedByPlayer=0;
    assert(reader.refreshItems({},35,true,&scene) && reader.items[0].onPage(Bookstand));
    box.removed=1;
    assert(reader.refreshItems({},35,true,&scene) && reader.items.size()==3);
    box.removed=0;
    assert(bonusStand("g3_object_interact_bookstand_ancientwisdom_01"));
    assert(!bonusStand("bookstand_01") && !bonusStand("stoneplate_02"));
    assert(bonusStand("bookstand_smith_01") && bonusStand("bs_ancientwisdom"));
    HeroUsePoint point{};
    point.type=99;
    point.position=scene.stands.back().point;
    point.entity=177;
    auto first=reinterpret_cast<uintptr_t>(&point);
    Array usePoints{first,first+sizeof(point),first+sizeof(point)};
    std::vector<uint8_t> sim(0x10608),stateData(0xa88);
    auto statePtr=stateData.data();
    std::memcpy(sim.data()+0x10600,&statePtr,sizeof(statePtr));
    std::memcpy(statePtr+0xa70,&usePoints,sizeof(usePoints));
    set(0xfc0,sim.data());
    UsedPointNode readPoint{0,0,0,0,177};
    auto usedRoot=&readPoint;
    std::memcpy(interaction.data()+0xc18,&usedRoot,sizeof(usedRoot));
    assert(reader.refreshItems({},35,true,&scene) && !reader.items.back().onPage(Bookstand));
    assert(reader.items[0].onPage(Bookstand));
    readPoint.id=178;
    reader.beginMap();
    assert(reader.refreshItems({},35,true,&scene) && reader.items.back().onPage(Bookstand));
    point.used=1;
    reader.beginMap();
    assert(reader.refreshItems({},35,true,&scene) && !reader.items.back().onPage(Bookstand));
    puts("Map: bonus lecterns and stones, duplicate, read and removed markers OK");
    const auto fixedCount=reader.items.size();
    point.type=67;
    layers::addPoints(reader);
    assert(reader.items.size()==fixedCount);
    point.used=0;
    layers::addPoints(reader);
    assert(reader.items.size()==fixedCount+1 && reader.items.back().layers==Ore);
    point.type=87;
    readPoint.id=point.entity;
    layers::addPoints(reader);
    assert(reader.items.size()==fixedCount+1);
    InventoryNode dug{};
    dug.id=point.entity;
    auto dugRoot=&dug;
    std::memcpy(interaction.data()+profile::interaction::digSpots,&dugRoot,sizeof(dugRoot));
    dug.stacks={first,first+40,first+40};
    layers::addPoints(reader);
    assert(reader.items.size()==fixedCount+2 && reader.items.back().layers==Treasure);
    dug.stacks.end=first;
    layers::addPoints(reader);
    assert(reader.items.size()==fixedCount+2);
    puts("Map: used ore, dug treasures with remaining loot and empty spots OK");
    reader.refreshActors(1000);
    assert(reader.player && reader.player->z==3);
    assert(reader.people.size()==1 && reader.people[0].category==Corpse);
    assert(reader.people[0].position.x==-3 && !reader.people[0].empty);
    reader.refreshActors(1050,{200,0,0},40);
    assert(reader.people.empty());
    reader.refreshActors(1070,{-3,0,7},2);
    assert(reader.people.size()==1);
    inventory.stacks.end=inventory.stacks.begin;
    reader.refreshActors(1100);
    assert(reader.people[0].empty && reader.people[0].category==Corpse && reader.blockers.empty());
    pose.hasRagdoll=0;
    pose.attitude=1;
    state[0x94]=0x11;
    reader.refreshActors(1150);
    assert(reader.people[0].empty && reader.people[0].category==Corpse && reader.personPoses[0].dead);
    set(0x37b0,uintptr_t(0));
    reader.refreshActors(1200);
    assert(!reader.people[0].empty);
    state[0x94]=0x01;
    state[0x99]=1;
    pose.attitude=0;
    pose.height=1.8f;
    reader.refreshActors(1300);
    assert(reader.people[0].category==Npc && reader.blockers.size()==1);
    state[0x99]=0;
    state[0x94]=0;
    puts("Ardea: corpse flag, empty inventory, ragdoll and live NPC OK");
    for (auto [code,expected]:{std::pair{1,Friendly},{2,Npc},{3,Unfriendly},{4,Hostile},{255,Npc}}) {
        pose.attitude=uint8_t(code);
        reader.refreshActors(1350);
        assert(reader.people.size()==1 && reader.people[0].category==expected);
        assert(std::abs(reader.people[0].position.y-1.9f)<.001f);
        reader.refreshActors(1360,{},35,true);
        const float y=(expected==Hostile || expected==Unfriendly) ? .99f : 1.9f;
        assert(reader.people[0].blocker==0 && std::abs(reader.people[0].position.y-y)<.001f);
    }
    pose.party=state[0x1d8]=state[0x9a]=1;
    pose.attitude=1;
    reader.refreshActors(1400);
    assert(reader.people[0].category==Companion);
    state[0x1b8]=3;
    reader.refreshActors(1420);
    assert(reader.people[0].category==Friendly);
    state[0x1d9]=1;
    reader.refreshActors(1440);
    assert(reader.people[0].category==Companion);
    state[0x94]=0x10;
    reader.refreshActors(1460);
    assert(reader.people[0].category==Corpse);
    puts("NPC attitudes, party membership and death priority OK");
    // A displayed character may be missing from the simulation's active set.
    // The verified simulation table also drives UIUtilities' focus HP.
    state[0x94]=0;
    std::vector<uint8_t> simulation(profile::simulation::actors+sizeof(Array));
    set(profile::app::simulation,simulation.data());
    std::memcpy(simulation.data()+profile::simulation::actors,&actorList,sizeof(actorList));
    set(profile::app::focusNpc,uint32_t(30));
    set(profile::app::focusNpc+4,uint8_t(1));
    int32_t hp[]{400,0,0,0,400};
    std::memcpy(reinterpret_cast<uint8_t*>(&characters[30])+profile::npc::maxHealth,hp,sizeof(hp));
    assert(reader.focusHealth(reader.address.app,uintptr_t(simulation.data()))==Vital(400,400));
    Pose visible[6]{};
    for (int i=0;i<6;++i) {
        visible[i].id=uint32_t(i+29);
        visible[i].height=1.8f;
        visible[i].matrix[12]=float(i+1);
        visible[i].matrix[14]=6.f;
    }
    visible[1].attitude=1;
    visible[2].attitude=4;
    visible[3].id=0;
    visible[4].id=30;
    visible[5].id=UINT32_MAX;
    characters[30].position={280,0,40};
    characters[31].scale=1.15f;
    characters[31].active=1;
    start=uintptr_t(visible);
    set(profile::app::poses,Array{start,start+sizeof(visible),start+sizeof(visible)});
    reader.address.actors=0;
    assert(reader.refreshActors(2000,{},40)==1);
    assert(reader.people.size()==3 && reader.blockers.size()==3 && reader.personPoses.size()==3);
    assert(reader.address.actors==uintptr_t(simulation.data())+profile::simulation::actors);
    auto hasPerson=[&](uint32_t id,Category kind) {
        for (size_t i=0;i<reader.people.size();++i)
            if (reader.personPoses[i].id==id && reader.people[i].category==kind) return true;
        return false;
    };
    assert(hasPerson(29,Npc) && hasPerson(30,Friendly) && hasPerson(31,Hostile));
    visible[1].attitude=0;
    visible[1].id=visible[4].id=32;
    assert(reader.refreshActors(2065,{},40)==1);
    assert(reader.people.size()==3 && !hasPerson(30,Friendly) && hasPerson(32,Npc));
    visible[1].id=visible[4].id=0;
    assert(reader.refreshActors(2130,{},40)==0);
    assert(reader.people.size()==2 && !hasPerson(32,Npc));
    characters[1].scale=.9f;
    reader.refreshActors(2900,{},40);
    assert(reader.people.size()==2 && hasPerson(31,Hostile));
    set(profile::app::poses,poses);
    set(profile::app::simulation,uintptr_t(0));
    set(profile::app::focusNpc+4,uint8_t(0));
    puts("VobLocator: direct table, focus HP, inactive poses, scaled NPC, duplicate IDs and despawn OK");
    testPause(reader,app.data());
    puts("Simulated world, distant items, loot and poses OK");
}

static void smallWorldDescriptor() {
    std::vector<Object> entries(1000);
    for (auto& obj:entries) obj.kind=2;
    uintptr_t begin=reinterpret_cast<uintptr_t>(entries.data());
    uintptr_t end=begin+entries.size()*sizeof(Object);
    auto* region=VirtualAlloc(nullptr,24576,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    assert(region);
    auto* table=new(region) Interactions{{begin,end,end},{500000,732000,732000},{},1000,0xbd5061a1};
    assert(table->valid());
    Reader reader(GetCurrentProcess());
    int slices=0;
    while (!reader.discover(1)) {
        ++slices;
        assert(slices<5000);
    }
    if (reader.address.objects!=reinterpret_cast<uintptr_t>(table))
        printf("Descriptor expected %p, observed %llx\n",region,reader.address.objects);
    assert(reader.address.objects==reinterpret_cast<uintptr_t>(table));
    assert(VirtualFree(region,0,MEM_RELEASE));
    puts("24 KiB world descriptor with non-zero data after the count OK");
}

static void iconPlacement() {
    Object plant{};
    plant.position={2,12,8};
    assert(plant.topOffset(.85f)==.85f);
    plant.low={1,11,7};
    plant.high={3,13,9};
    assert(plant.topOffset(.85f)==1.f);
    plant.high.y=400;
    assert(plant.topOffset(.85f)==.85f);
    assert(aboveItemY(990,1440,27,false)+27==942);
    assert(aboveItemY(990,1440,27,true)+27==924);
    assert(aboveItemY(3,1440,27,false)==29);

    CameraPacing pacing;
    Camera sample{};
    int redraws=0;
    for (int i=0;i<500;++i) {
        sample.m[12]=float(i*60/500);
        redraws+=pacing.changed(sample,false);
    }
    assert(redraws==60 && pacing.changed(sample,true));
    pacing.reset();
    assert(pacing.changed(sample,false));
    puts("Above-item placement and 60 camera changes in 500 samples OK");
}

static void offlineShutdown() {
    EngineVersion known{ADANOS_BYTES,ADANOS_SHA256};
    assert(known.supported());
    known.hash.front()^=1;
    assert(!known.supported());
    assert(!inspectEngine(L"Tests.exe").supported());
    assert(!inspectEngine(L"").supported());
    HANDLE stop=CreateEventW(nullptr,TRUE,TRUE,nullptr);
    assert(stop);
    HMODULE module=GetModuleHandleW(nullptr);
    for (int i=0;i<2;++i) {
        assert(runCore(GetCurrentProcess(),std::filesystem::current_path(),stop,module)==0);
        WNDCLASSW cls{};
        assert(!GetClassInfoW(module,L"AdanosVobLocator",&cls));
    }
    CloseHandle(stop);
    puts("In-process HUD: two initialization and shutdown cycles OK");
}

static void mapMouse(const Scenery& scene) {
    Controls ui;
    assert(ui.filter==Important);
    ui.panel=Panel::Settings;
    assert(!ui.pollEscape(true,true) && ui.panel==Panel::Settings);
    assert(!ui.pollEscape(false,false) && ui.panel==Panel::Settings);
    assert(!ui.pollEscape(true,true) && ui.pollEscape(true,false) && ui.panel==Panel::None);
    ui.map=MapLayout(1280,720,{});
    assert(ui.map.pages>1);
    ui.mouseDown(ui.map.legend+228,ui.map.y+12);
    assert(ui.filter==ui.map.end);
    auto place=fromMap(onMap({-100,34,928}));
    assert(std::abs(place.x+100)<.001f && std::abs(place.z-928)<.001f);
    for (int height:{480,720,768,900,1080,1440}) {
        for (Plugin group:{LocatorTab,MapTab,TimeTab,FpsTab,XpTab,UtilitiesTab,LootTab}) {
            int count=SettingsLayout(height,0,group).count();
            for (int i=0;i<count;++i) {
                SettingsLayout layout(height,i,group);
                assert(layout.top(layout.end)<=height-48 && layout.rowAt(56,layout.top(i)+4)==i);
                assert(layout.option(i)>=0 && layout.option(i)<=QuestAll);
            }
        }
        for (int i=Important;i<Interactive;++i) {
            MapLayout layout(1280,height,{},i);
            assert(layout.row(layout.end)<=layout.y+layout.size-50);
            assert(layout.categoryAt(layout.legend+5,layout.row(i)+4)==i);
        }
    }
    ui.map=MapLayout(1440,1080,{.9f,.42f});
    const auto& m=ui.map;
    for (int i=Important;i<Interactive;++i) {
        ui.mouseDown(m.legend+6,m.row(i)+8);
        assert(ui.filter==i && !ui.dragging);
    }
    ui.mouseDown(m.legend,m.row(Interactive));
    assert(ui.filter==Chest);
    int x=m.x+m.size/4,y=m.y+m.size/2;
    ui.mouseWheel(m.legend,y,120);
    assert(ui.zoom==1);
    ui.mouseWheel(x,y,60);
    assert(ui.zoom==1);
    ui.mouseWheel(x,y,60);
    assert(ui.zoom==2 && std::abs(ui.center().u-.375f)<.0001f);
    ui.mouseDown(x,y);
    ui.mouseMove(x+m.size/4,y);
    assert(ui.dragging && std::abs(ui.center().u-.25f)<.0001f);
    ui.dragging=false;
    ui.mouseWheel(x,y,1200);
    assert(ui.zoom==64);
    ui.mouseWheel(x,y,-1200);
    assert(ui.zoom==1 && ui.center().u==.5f);
    ui.mouseMove(x,y);
    MapHover hover;
    Marker apple{{},Item,"it_apple"};
    Marker potion{{},Potion,"@afb494ac7a569f40b12c6aebf0a0d2d6"};
    Marker chest{{},Chest,"it_chest_normal",false,"g3_object_interact_animated_chest_03"};
    assert(chest.title(scene)==L"Metalowy kufer");
    assert(scene.labels.at("g3_object_interact_animated_chest_unique_weapon")==L"Ciężka skrzynia");
    assert(scene.labels.at("g3_object_interact_animated_unique_mage")==L"Stara skrzynia");
    assert(scene.labels.at("g3_object_interact_animated_unique_gold")==L"Metalowy kufer");
    hover.consider(ui,0,true,x+6,y,5,apple,scene);
    assert(hover.slot==-1);
    hover.consider(ui,1,true,x+4,y,5,apple,scene);
    hover.consider(ui,1,false,x+5,y,5,potion,scene);
    hover.consider(ui,1,false,x+6,y,5,apple,scene);
    assert(hover.names.size()==2 && hover.names[0].first==L"Jabłko" && hover.names[0].second==2);
    assert(hover.names[1].first==L"Mikstura lecznicza");
    hover.consider(ui,3,true,x,y,5,chest,scene);
    assert(hover.slot==3 && hover.names.size()==1 && hover.names[0].first==chest.title(scene));
    chest.lock=LockIII;
    chest.keyAlternative=true;
    hover={};
    hover.consider(ui,4,true,x,y,5,chest,scene);
    assert(hover.names.front().first==L"Metalowy kufer (zamek III lub klucz)");
    puts("Map clicks, cursor zoom, drag, Polish labels and overlapping markers OK");
}

// Exercise the real window procedure with a local stand-in outside the virtual desktop.
static void mapWindow(const Scenery& scene,const char* gui,Reader& world,const Camera& camera,Options& opts) {
    HWND mock=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,GetSystemMetrics(SM_XVIRTUALSCREEN)-1600,
                              0,1440,900,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(mock);
    Controls ui;
    Modules modules;
    const auto root=fs::current_path().parent_path().parent_path();
    assert(modules.load(LocatorTab,root/L"Adanos-VobLocator/build/VobLocator.dll"));
    assert(modules.load(MapTab,root/L"Adanos-ItemMap/build/ItemMap.dll"));
    assert(modules.load(XpTab,root/L"Adanos-ExperienceBar/build/ExperienceBar.dll"));
    assert(modules.load(UtilitiesTab,root/L"Adanos-UIUtilities/build/UIUtilities.dll"));
    assert(modules.load(LootTab,root/L"Adanos-AutoQuickLoot/build/AutoQuickLoot.dll"));
    auto lootFile=fs::absolute(L"AutoQuickLoot.ini");
    loadLoot(lootFile.c_str());
    HudSurface surface;
    Hud hud(scene,gui,ui,modules.features,GetModuleHandleW(nullptr),modules.experience,modules.utilities);
    assert(modules.focusDraw);
    hud.focusDraw=modules.focusDraw;
    hud.route(&surface);
    ui.panel=Panel::Map;
    assert(hud.draw(mock,world,opts,&camera));
    assert(surface.visible && surface.pixels && surface.width==1440 && surface.height==900);
    HWND overlay=nullptr;
    EnumThreadWindows(GetCurrentThreadId(),[](HWND handle,LPARAM data) -> BOOL {
        wchar_t name[64]{};
        GetClassNameW(handle,name,64);
        if (wcscmp(name,L"AdanosVobLocator")) return TRUE;
        *reinterpret_cast<HWND*>(data)=handle;
        return FALSE;
    },reinterpret_cast<LPARAM>(&overlay));
    DWORD pid=0;
    assert(overlay && GetWindowThreadProcessId(overlay,&pid) && pid==GetCurrentProcessId());
    auto passive=[&] { return GetWindowLongPtrW(overlay,GWL_EXSTYLE)&(WS_EX_TRANSPARENT|WS_EX_NOACTIVATE); };
    assert(!passive());
    assert(ui.map.pages==2);
    LPARAM nextPage=MAKELPARAM(ui.map.legend+228,ui.map.y+12);
    SendMessageW(overlay,WM_LBUTTONDOWN,MK_LBUTTON,nextPage);
    SendMessageW(overlay,WM_LBUTTONUP,0,nextPage);
    assert(hud.draw(mock,world,opts,&camera));
    LPARAM category=MAKELPARAM(ui.map.legend+10,ui.map.row(Chest)+4);
    SendMessageW(overlay,WM_LBUTTONDOWN,MK_LBUTTON,category);
    SendMessageW(overlay,WM_LBUTTONUP,0,category);
    assert(ui.filter==Chest && !ui.dragging);
    SendMessageW(overlay,WM_RBUTTONDOWN,MK_RBUTTON,MAKELPARAM(ui.map.x+70,ui.map.y+30));
    assert(ui.request && hud.draw(mock,world,opts,&camera));
    assert(ui.target && !ui.target->object && !ui.request);
    assert(std::abs(onMap(ui.target->point).u*ui.map.size-70)<.01f);
    ui.clearTarget();
    POINT pt{ui.map.x+50,ui.map.y+50};
    LPARAM point=MAKELPARAM(pt.x,pt.y);
    assert(ClientToScreen(overlay,&pt));
    SendMessageW(overlay,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),MAKELPARAM(pt.x,pt.y));
    assert(ui.zoom==2);
    SendMessageW(overlay,WM_LBUTTONDOWN,MK_LBUTTON,point);
    assert(ui.dragging);
    assert(hud.draw(mock,world,opts,nullptr) && !passive());
    ui.panel=Panel::Settings;
    assert(hud.draw(mock,world,opts,nullptr) && !passive() && !ui.dragging);
    auto click=[&](int x,int y) {
        SendMessageW(overlay,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        SendMessageW(overlay,WM_LBUTTONUP,0,MAKELPARAM(x,y));
    };
    auto& layout=ui.settings;
    int sx=layout.x+24;
    unsigned original=opts[Images];
    click(sx,layout.top(Images)+4);
    assert(ui.selected==Images && opts[Images]!=original && !opts.saveFailed);
    assert(Options(opts.path.c_str())[Images]==opts[Images]);
    click(sx,layout.top(Images)+4);
    assert(opts[Images]==original);
    original=opts[Range];
    click(layout.plus+3,layout.top(Range)+4);
    assert(opts[Range]==original+100);
    click(layout.minus+3,layout.top(Range)+4);
    assert(opts[Range]==original);
    POINT cursor{sx,layout.top(Range)+3};
    assert(ClientToScreen(overlay,&cursor));
    for (int delta:{60,60,-120}) {
        SendMessageW(overlay,WM_MOUSEWHEEL,MAKEWPARAM(0,delta),MAKELPARAM(cursor.x,cursor.y));
        assert(opts[Range]==original+(ui.wheel==0 && delta>0 ? 100 : 0));
    }
    for (int i=0;i<3;++i) click(sx,layout.top(ItemFrame)+4);
    assert(opts[ItemFrame]==1);
    assert(frameStyle && layout.option(ItemFrame+1)==FrameStyle);
    assert(layout.option(layout.count()-1)==Acceleration-1);
    opts.loadFrameStyle();
    if (itemOutlines) {
        assert(layout.count()==Acceleration+2 && layout.option(ItemFrame+2)==LooseItemStyle);
        original=opts[LooseItemStyle];
        for (unsigned i=1;i<=2;++i) {
            click(sx,layout.top(ItemFrame+2)+4);
            itemOutlines->enabled=99;
            opts.loadFrameStyle();
            assert(opts[LooseItemStyle]==(original+i)%2 && !opts.saveFailed);
        }
    } else {
        assert(layout.count()==Acceleration+1 && layout.option(ItemFrame+2)==AboveItem);
        assert(!opts[LooseItemStyle]);
        puts("VobLocator: gold outlines disabled, F6 icons only OK");
    }
    original=opts[FrameStyle];
    for (unsigned i=1;i<=3;++i) {
        click(sx,layout.top(ItemFrame+1)+4);
        assert(opts[FrameStyle]==(original+i)%3 && !opts.saveFailed);
        *frameStyle=99;
        opts.loadFrameStyle();
        assert(opts[FrameStyle]==(original+i)%3);
    }
    assert(layout.pages>1);
    click(layout.arrows+94,layout.y+20);
    assert(hud.draw(mock,world,opts,nullptr) && layout.page==1);
    click(layout.arrows+4,layout.y+20);
    assert(hud.draw(mock,world,opts,nullptr) && layout.page==0);
    auto tab=[&](Plugin page) {
        click(layout.x+20+int(page)*layout.tabWidth,layout.y+56);
        assert(hud.draw(mock,world,opts,nullptr) && ui.tab==page);
    };
    ui.available|=1u<<CoreTab;
    const auto coreIni=fs::absolute(L"AdanosCore.ini");
    loadCoreDisplay(coreIni.c_str());
    const bool originalFrames=statusFrames;
    assert(hud.draw(mock,world,opts,nullptr));
    tab(CoreTab);
    assert(layout.count()==1 && layout.option(0)==StatusFrames);
    click(sx,layout.top(0)+4);
    assert(statusFrames!=originalFrames && !opts.saveFailed);
    statusFrames=originalFrames;
    loadCoreDisplay(coreIni.c_str());
    assert(statusFrames!=originalFrames);
    click(sx,layout.top(0)+4);
    assert(statusFrames==originalFrames);
    Options mapIni(fs::absolute(L"ItemMap.ini").c_str());
    ui.mapOptionsFile=&mapIni;
    tab(MapTab);
    auto previousSize=opts[Size];
    assert(modules.lateTrail && trailConfig && mapDisplay && questPins && layout.count()==11 && layout.option(7)==GoldenTrail);
    assert(layout.option(10)==QuestAll);
    mapIni.change(QuestAll,1);
    questAll=0;
    mapIni.loadMapDisplay();
    assert(questAll);
    mapIni.change(QuestAll,0);
    assert(layout.option(1)==MapIconSize && layout.option(3)==UsedWheels && layout.option(4)==MapShortcut);
    assert(layout.option(8)==TrailSize && layout.option(9)==TrailLength);
    mapIni.change(MapIconSize,68);
    mapIni.change(TrailSize,140);
    mapIni.change(TrailLength,24);
    for (int slot:{1,8,9}) click(layout.plus+4,layout.top(slot)+4);
    *mapDisplay=MapDisplayV1{};
    mapIni.loadMapDisplay();
    assert(opts[Size]==previousSize && mapIni[MapIconSize]==70);
    assert(mapIni[TrailSize]==150 && mapIni[TrailLength]==27);
    assert(hud.draw(mock,world,opts,nullptr) && surface.trailScale==1.5f);
    for (int i:{MapIconSize,TrailSize,TrailLength}) {
        mapIni.change(i,999);
        assert(mapIni[i]==rows[i].high);
        mapIni.change(i,rows[i].initial);
    }
    puts("ItemMap: independent map icon size, trail size, visible length, INI and F6 OK");
    // No navmesh in the test directory. Keep the marker and allow a clean DLL unload.
    const auto testDir=fs::current_path();
    assert(!trailConfig->update(testDir.c_str(),{0,0,0},{10,0,10}));
    for (int i=0;i<200 && !trailConfig->update(testDir.c_str(),{0,0,0},{10,0,10});++i) Sleep(5);
    assert(trailConfig->update(testDir.c_str(),{0,0,0},{10,0,10}));
    trailConfig->clear(false);
    trailConfig->clear(true);
    click(sx,layout.top(7)+4);
    assert(!mapIni[GoldenTrail] && !GetPrivateProfileIntW(L"Main",L"GoldenTrail",1,mapIni.path.c_str()));
    click(sx,layout.top(7)+4);
    assert(mapIni[GoldenTrail] && GetPrivateProfileIntW(L"Main",L"GoldenTrail",0,mapIni.path.c_str()));
    mapIni.change(MapShortcut,VK_F7);
    click(sx,layout.top(4)+4);
    assert(ui.binding);
    ui.bindKey(opts,VK_F6);
    assert(ui.binding && ui.conflict && ui.mapKey(opts)==VK_F7);
    constexpr unsigned mapCode=ctrlKey|'M';
    ui.bindKey(opts,mapCode);
    assert(!ui.binding && ui.mapKey(opts)==mapCode && Options(mapIni.path.c_str())[MapShortcut]==mapCode);
    assert(layout.option(5)==QuestEnabled && layout.option(6)==QuestShortcut);
    mapIni.change(QuestEnabled,1);
    click(sx,layout.top(5)+4);
    assert(!mapIni[QuestEnabled]);
    click(sx,layout.top(6)+4);
    ui.bindKey(opts,mapCode);
    assert(ui.binding && ui.conflict);
    ui.bindKey(opts,ctrlKey|'Q');
    assert(!ui.binding && mapIni[QuestShortcut]==(ctrlKey|'Q') && ui.mapKey(opts)==mapCode);
    questShortcut=questEnabled=0;
    mapIni.loadMapDisplay();
    assert(!questEnabled && questShortcut==(ctrlKey|'Q'));
    mapIni.change(QuestEnabled,1);
    mapIni.change(QuestShortcut,rows[QuestShortcut].initial);
    Controls probe;
    assert(!probe.toggleMap(mapCode,true,0) && !probe.toggleMap(mapCode,false,ctrlKey));
    assert(probe.toggleMap(mapCode,true,ctrlKey) && probe.panel==Panel::Map);
    assert(probe.toggleMap(mapCode,true,ctrlKey) && probe.panel==Panel::None);
    tab(TimeTab);
    click(sx,layout.top(0)+4);
    assert(!opts.fps && !opts[Acceleration]);
    FpsSettings settings;
    opts.fps=&settings;
    opts.timePath=fs::absolute(L"TimeMultiplier.ini");
    opts.fpsPath=fs::absolute(L"AdanosFPS.ini");
    assert(opts.fps && !opts.fps->active && opts.fps->visible);
    click(sx,layout.top(0)+4);
    assert(opts.fps->active==1);
    click(layout.plus+4,layout.top(1)+4);
    assert(opts.fps->rate==16 && opts.valueText(Rate)==L"×1,6");
    opts.adjust(Rate,99);
    assert(opts[Rate]==20);
    opts.adjust(Rate,-99);
    assert(opts[Rate]==11);
    opts.change(Rate,15);
    auto key=[&](int code) {
        SendMessageW(overlay,WM_KEYDOWN,code,1);
        SendMessageW(overlay,WM_KEYUP,code,0xc0000001);
    };
    click(sx,layout.top(2)+4);
    assert(ui.binding);
    key(VK_F7);
    assert(ui.binding && ui.conflict);
    ui.bindKey(opts,mapCode);
    assert(ui.binding && ui.conflict);
    mapIni.change(MapShortcut,VK_F7);
    ui.mapOptionsFile=nullptr;
    assert(ui.binding && ui.conflict && opts[Shortcut]==defaultShortcut);
    key(VK_ESCAPE);
    assert(!ui.binding && ui.panel==Panel::Settings);
    click(sx,layout.top(2)+4);
    key(VK_F10);
    assert(!ui.binding && opts[Shortcut]==VK_F10);
    click(sx,layout.top(2)+4);
    ui.bindKey(opts,ctrlKey|shiftKey|'P');
    assert(opts[Shortcut]==(ctrlKey|shiftKey|'P'));
    unsigned flags=0;
    assert(!metricFlags && SettingsLayout(900,0,FpsTab).count()==1);
    metricFlags=&flags;
    tab(FpsTab);
    assert(layout.count()==5);
    click(sx,layout.top(0)+4);
    assert(!opts.fps->visible);
    for (int i=1;i<=4;++i) {
        click(sx,layout.top(i)+4);
        assert(flags==(1u<<i)-1 && opts[ShowFPS+i]);
    }
    flags=0;
    opts.loadMetrics();
    assert(flags==15 && !opts.fps->visible);
    for (int i=1;i<=4;++i) click(sx,layout.top(i)+4);
    opts.loadMetrics();
    assert(flags==0);
    metricFlags=nullptr;
    puts("FPS independent RAM, VRAM, CPU, GPU controls, old module and INI OK");
    FpsSettings saved;
    saved.load(opts.timePath.c_str(),opts.fpsPath.c_str());
    assert(!saved.active && !saved.visible && saved.rate==15 && saved.shortcut==opts[Shortcut]);
    opts.change(Shortcut,defaultShortcut);
    opts.change(ShowFPS,1);
    auto xpFile=fs::absolute(L"ExperienceBar.ini");
    opts.loadExperience(xpFile.c_str());
    tab(XpTab);
    assert(layout.count()==11 && opts.showExperience() && xpLength && xpMode);
    const int modeRow=layout.top(XpMode-XpEnabled)+4;
    opts.change(XpMode,0);
    assert(opts.valueText(XpMode)==L"Łącznie");
    click(sx,modeRow);
    *xpMode=0;
    opts.loadExperience(xpFile.c_str());
    assert(*xpMode==1 && opts.valueText(XpMode)==L"Od awansu" && opts[XpNumbers]);
    const int lengthRow=layout.top(XpLength-XpEnabled)+4;
    opts.change(XpLength,100);
    click(layout.minus+3,lengthRow);
    *xpLength=100;
    opts.loadExperience(xpFile.c_str());
    assert(opts[XpLength]==95 && opts.valueText(XpLength)==L"95%" && !opts[XpCustom]);
    click(sx,layout.top(0)+4);
    assert(!opts.showExperience());
    click(sx,layout.top(0)+4);
    click(layout.plus+3,layout.top(XpX-XpEnabled)+4);
    opts.loadExperience(xpFile.c_str());
    assert(opts[XpCustom] && opts[XpX]==51);
    click(sx,layout.top(XpReset-XpEnabled)+4);
    opts.loadExperience(xpFile.c_str());
    assert(!opts[XpCustom] && opts[XpX]==50 && opts.showExperience() && opts[XpLength]==95);
    assert(*xpMode==1);
    click(sx,modeRow);
    assert(*xpMode==0 && opts[XpLength]==95);
    puts("XP mode: F6 click, INI persistence, independent length and reset OK");
    click(layout.plus+3,lengthRow);
    assert(opts[XpLength]==100);
    opts.change(XpLength,0);
    assert(opts[XpLength]==25);
    opts.change(XpLength,300);
    assert(opts[XpLength]==200);
    opts.change(XpLength,100);
    puts("XP length: F6 +/- buttons, INI persistence, limits and independent position reset OK");
    const auto utilitiesFile=fs::absolute(L"UIUtilities.ini");
    opts.loadUtilities(utilitiesFile.c_str());
    tab(UtilitiesTab);
    assert(layout.count()==6 && opts.showUtilities() && layout.option(5)==UiFocus && opts[UiFocus]);
    click(sx,layout.top(5)+4);
    opts.loadUtilities(utilitiesFile.c_str());
    assert(!opts[UiFocus] && opts.showUtilities());
    click(sx,layout.top(5)+4);
    assert(opts[UiFocus]);
    for (int i=UiHealth;i<=UiMana;++i) {
        const auto row=layout.top(i-UiEnabled)+4;
        click(sx,row);
        opts.loadUtilities(utilitiesFile.c_str());
        assert(opts[i]==2 && opts.valueText(i)==L"Nad");
        click(sx,row);
        assert(!opts[i]);
        click(sx,row);
        assert(opts[i]==1);
    }
    click(sx,layout.top(0)+4);
    assert(!opts.showUtilities() && opts.showExperience());
    click(sx,layout.top(0)+4);
    puts("UIUtilities: F6 clicks, independent bars, XP and saved modes OK");
    tab(LootTab);
    assert(!opts[LootActive] && layout.count()==LootStatus-LootActive+1);
    click(sx,layout.top(0)+4);
    assert(opts[LootActive]);
    opts.change(LootRange,75);
    click(layout.plus+4,layout.top(LootRange-LootActive)+4);
    loadLoot(lootFile.c_str());
    assert(!opts[LootActive] && opts[LootRange]==80 && opts.valueText(LootRange)==L"8 m");
    click(sx,layout.top(LootToggle-LootActive)+4);
    ui.bindKey(opts,opts[LootOnce]);
    assert(ui.binding && ui.conflict);
    ui.bindKey(opts,shiftKey|VK_OEM_1);
    assert(!ui.binding && opts[LootToggle]==(shiftKey|VK_OEM_1));
    puts("AutoQuickLoot: F6, bindings, radius and inactive after reload OK");
    key(VK_ESCAPE);
    assert(ui.panel==Panel::None);
    opts.fps=nullptr;
    ui.panel=Panel::Map;
    assert(hud.draw(mock,world,opts,&camera));
    key(VK_ESCAPE);
    assert(ui.panel==Panel::None);
    ui.panel=Panel::Settings;
    assert(hud.draw(mock,world,opts,nullptr));
    tab(LocatorTab);
    puts("F6 plug-in tabs, FPS add-on, toggle, binding, conflict, INI and Escape in F6/F7 OK");
    click(layout.plus+4,layout.y+20);
    assert(ui.panel==Panel::None);
    puts("F6 clicks, saved toggle, +/-, wheel, F7 drag release and close OK");
    assert(hud.draw(mock,world,opts,&camera) && passive() && !ui.dragging);
    assert(!IsWindowVisible(overlay));
    statusFrames=true;
    hud.status.fps=L"84 FPS   GPU 49%";
    assert(hud.draw(mock,world,opts,nullptr));
    assert(static_cast<const uint32_t*>(surface.pixels)[13*1440+18]>>24);
    auto noticePixels=[&] {
        auto data=static_cast<const uint32_t*>(surface.pixels);
        for (int y=39;y<59;++y)
            for (int x=18;x<350;++x)
                if (data[y*1440+x]) return true;
        return false;
    };
    const auto oldStatus=opts[Status];
    opts.values[Status]=1;
    ui.showMarkers=true;
    for (auto notice:{L"VobLocator    |    Skanowanie danych świata…",L"VobLocator    |    Finding NPCs…"}) {
        assert(hud.draw(mock,world,opts,nullptr,{},notice) && noticePixels());
        assert(hud.draw(mock,world,opts,nullptr) && !noticePixels());
        assert(static_cast<const uint32_t*>(surface.pixels)[13*1440+18]>>24);
    }
    opts.values[Status]=0;
    assert(hud.draw(mock,world,opts,nullptr,{},L"VobLocator") && !noticePixels());
    opts.values[Status]=1;
    ui.showMarkers=false;
    assert(hud.draw(mock,world,opts,nullptr,{},L"VobLocator") && !noticePixels());
    opts.values[Status]=oldStatus;
    puts("VobLocator startup notices, FPS coexistence, clearing and visibility OK");
    hud.status.quest=L"Śledzone zadanie: Towary Urkrassa  1/3";
    hud.status.loot=L"AutoLoot";
    ui.showMarkers=true;
    opts.values[Status]=1;
    auto framed=[&](int row) {
        return static_cast<const uint32_t*>(surface.pixels)[(13+row*26)*1440+18]>>24;
    };
    assert(hud.draw(mock,world,opts,&camera));
    assert(framed(0) && framed(1) && framed(2) && framed(3));
    hud.status.fps.clear();
    ui.showMarkers=false;
    assert(hud.draw(mock,world,opts,nullptr));
    assert(framed(0) && framed(1) && !framed(2) && !framed(3));
    assert(surface.dirty.bottom>=113);
    statusFrames=false;
    assert(hud.draw(mock,world,opts,nullptr));
    assert(!framed(0) && !framed(1) && noticePixels());
    hud.status.quest.clear();
    assert(hud.draw(mock,world,opts,nullptr) && !noticePixels());
    hud.status={};
    statusFrames=originalFrames;
    opts.values[Status]=oldStatus;
    puts("Core HUD: F6 persistence, compact FPS/locator/quest/loot rows, text only and clearing OK");
    const HeroVitals bars{{{100,200},{130,150},{45,60}}};
    assert(hud.draw(mock,world,opts,nullptr,{HeroProgress{6250,4,7},bars}));
    assert(hud.vitalValues()==bars && hud.experienceValues()->level==4);
    assert(hud.draw(mock,world,opts,nullptr,{{},bars}));
    assert(hud.vitalValues()==bars && !hud.experienceValues());
    const Vital npc{993,1000};
    auto focusPixels=[&] {
        auto data=static_cast<const uint32_t*>(surface.pixels);
        for (int y=10;y<36;++y)
            for (int x=620;x<820;++x)
                if (data[y*1440+x]) return true;
        return false;
    };
    assert(!focusPixels());
    assert(hud.draw(mock,world,opts,nullptr,{{},bars,npc}) && focusPixels());
    surface.dirty=surface.statsDirty={};
    assert(hud.draw(mock,world,opts,nullptr,{{},bars,npc}) && focusPixels());
    assert(IsRectEmpty(&surface.dirty) && IsRectEmpty(&surface.statsDirty));
    assert(hud.draw(mock,world,opts,nullptr,{{},bars}) && !focusPixels());
    assert(!IsRectEmpty(&surface.dirty) && surface.dirty.bottom<60);
    puts("UIUtilities DLL: selected NPC painted, stable, erased without Locator OK");
    assert(hud.draw(mock,world,opts,&camera,{HeroProgress{7500,5,17},{}}));
    assert(!hud.vitalValues() && hud.experienceValues()->level==5);
    assert(hud.draw(mock,world,opts,&camera));
    puts("XP tab, saved position, reset, camera-independent draw and hide OK");
    ui.target=Waypoint{{2,1,16},L"Kamień teleportacyjny",true};
    assert(hud.draw(mock,world,opts,&camera));
    ui.target->point={10,0,-12};
    assert(hud.draw(mock,world,opts,&camera));
    ui.target->object=false;
    assert(hud.draw(mock,world,opts,&camera));
    ui.clearTarget();
    ui.showMarkers=true;
    assert(hud.draw(mock,world,opts,&camera));
    puts("F7 right-click, marker in view, off screen and with Y hidden OK");
    // A hidden stand-in covering the display must keep input without activating another window.
    MONITORINFO screen{sizeof(MONITORINFO)};
    assert(GetMonitorInfoW(MonitorFromWindow(mock,MONITOR_DEFAULTTOPRIMARY),&screen));
    auto bounds=screen.rcMonitor;
    assert(SetWindowPos(mock,nullptr,bounds.left,bounds.top,bounds.right-bounds.left,
                        bounds.bottom-bounds.top,SWP_NOZORDER|SWP_NOACTIVATE));
    auto queued=[&](UINT id,WPARAM wp,LPARAM lp) {
        MSG m{};
        assert(PostMessageW(mock,id,wp,lp));
        assert(PeekMessageW(&m,mock,id,id,PM_REMOVE) && m.message==WM_NULL);
        assert(PeekMessageW(&m,overlay,id,id,PM_REMOVE));
        DispatchMessageW(&m);
    };
    ui.panel=Panel::Settings;
    assert(hud.draw(mock,world,opts,nullptr) && passive() && !IsWindowVisible(overlay));
    auto beforeRange=opts[Range];
    queued(WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(layout.plus+3,layout.top(Range)+4));
    assert(opts[Range]==beforeRange+100);
    queued(WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(layout.minus+3,layout.top(Range)+4));
    assert(opts[Range]==beforeRange);
    ui.panel=Panel::Map;
    assert(hud.draw(mock,world,opts,&camera) && passive() && !IsWindowVisible(overlay));
    queued(WM_KEYDOWN,VK_ESCAPE,1);
    queued(WM_KEYUP,VK_ESCAPE,1);
    assert(ui.panel==Panel::None);
    hud.hide();
    MSG restored{};
    assert(PostMessageW(mock,WM_KEYDOWN,VK_F6,1));
    assert(PeekMessageW(&restored,mock,WM_KEYDOWN,WM_KEYDOWN,PM_REMOVE) && restored.message==WM_KEYDOWN);
    assert(SetWindowPos(mock,nullptr,GetSystemMetrics(SM_XVIRTUALSCREEN)-1600,0,1440,900,
                        SWP_NOZORDER|SWP_NOACTIVATE));
    puts("Fullscreen F6 click, F7 Escape, passive HUD and game input restored OK");
    hud.route(nullptr);
    assert(!surface.visible && !surface.pixels);
    assert(hud.draw(mock,world,opts,&camera) && IsWindowVisible(overlay));
    puts("Game surface: counter, markers, XP, vitals, F6/F7 mouse input and Windows fallback OK");
    ui.filter=-1;
    SendMessageW(overlay,WM_LBUTTONDOWN,MK_LBUTTON,category);
    assert(ui.filter==-1);
    using Clock=std::chrono::steady_clock;
    assert(SetWindowPos(mock,nullptr,GetSystemMetrics(SM_XVIRTUALSCREEN)-2700,0,2560,1440,
                        SWP_NOZORDER|SWP_NOACTIVATE));
    Options demo=opts;
    demo.values[Size]=40;
    demo.values[ItemFrame]=1;
    demo.values[AboveItem]=1;
    demo.values[Buildings]=0;
    Reader plants(GetCurrentProcess());
    for (int i=0;i<20;++i)
        plants.items.push_back({{float(i%5)-.5f,0,float(i/5)+2},Plant,"it_plant_health_04",false,{},.85f});
    assert(modules.lateLocator);
    hud.route(&surface);
    demo.values[CameraSync]=1;
    demo.values[Filters+int(Plant)]=1;
    demo.values[Distance]=1;
    Reader crowd(GetCurrentProcess());
    Options npcOptions=demo;
    npcOptions.values[Size]=21;
    npcOptions.values[Opacity]=90;
    npcOptions.values[Distance]=0;
    npcOptions.values[NpcFrame]=1;
    for (auto kind:{Npc,Friendly,Companion,Unfriendly,Hostile}) {
        npcOptions.values[Filters+int(kind)]=1;
        crowd.people.push_back({{2,1,16},kind,""});
    }
    npcOptions.values[Images]=1;
    npcOptions.values[Filters+int(Chest)]=npcOptions.values[Filters+int(LockII)]=1;
    crowd.items={{{2,1,16},Chest,"it_chest_normal"},{{2,1,16},LockII,""}};
    Gdiplus::Bitmap preview(7*IconBatch::cell,3*IconBatch::cell,PixelFormat32bppPARGB);
    Gdiplus::Graphics canvas(&preview);
    canvas.Clear(Gdiplus::Color(255,60,66,63));
    for (unsigned style:{0u,1u,2u}) {
        *frameStyle=style;
        assert(hud.draw(mock,crowd,npcOptions,&camera) && surface.front.icons.size()==7);
        auto& pixels=surface.front.atlas;
        for (int j=0;j<7;++j) {
            auto alphaAt=[&](int x,int y) {
                return pixels[(IconBatch::centerY+y)*IconBatch::stride+j*IconBatch::cell+IconBatch::cell/2+x]>>24;
            };
            if (j>=5 && !style) {
                assert(alphaAt(0,-12)>100);
                continue;
            }
            assert(alphaAt(-15,-15)>100);
            assert((alphaAt(0,-15)>100)==(style!=2));
            assert((alphaAt(0,-17)>100)==(style==0));
        }
        Gdiplus::Bitmap strip(IconBatch::stride,IconBatch::cell,IconBatch::stride*4,
            PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(pixels.data()));
        canvas.DrawImage(&strip,0,int(style)*IconBatch::cell);
    }
    const CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    assert(preview.Save(L"NpcFrames.png",&png)==Gdiplus::Ok);
    opts.loadFrameStyle();
    puts("VobLocator: five NPC groups, chest icon and glyph, F6, INI and three frame styles OK");
    if (itemOutlines) {
        g3::OutlineModels models;
        models.load(fs::path(gui).parent_path(),nullptr);
        auto savedOutlines=*itemOutlines;
        models.bind(*itemOutlines);
        itemOutlines->enabled=1;
        std::vector<Object> entries(1000);
        std::vector<uint8_t> visuals(232*entries.size());
        Interactions table{};
        auto start=uintptr_t(entries.data()),base=uintptr_t(visuals.data());
        table.entries={start,start+336000,start+336000};
        table.visuals={base,base+232000,base+232000};
        table.liveCount=1000;
        crowd.address.objects=uintptr_t(&table);
        ItemVisual model{};
        model.matrix[0]=model.matrix[5]=model.matrix[10]=.01f;
        model.matrix[12]=2; model.matrix[15]=1;
        const char* modelName="g3_item_health_02.xcmsh:0";
        const uintptr_t text[]{1,strlen(modelName),uintptr_t(modelName)};
        memcpy(model.model,text,sizeof(text));
        memcpy(visuals.data(),&model,sizeof(model));
        crowd.items.push_back({{2,0,0},Plant,"it_plant_health_02"});
        crowd.items.back().visualSlot=0;
        assert(hud.draw(mock,crowd,npcOptions,&camera));
        auto& icons=surface.front.icons;
        assert(icons.size()>8 && icons[7].gap<0);
        for (size_t i=0;i<7;++i) assert(icons[i].gap>=0);
        unsigned goldPixels=0;
        for (size_t i=7;i<icons.size();++i) {
            const auto offset=(i/IconBatch::columns*IconBatch::stride+i%IconBatch::columns)*IconBatch::cell;
            for (int j=0;j<IconBatch::cell;++j) for (int k=0;k<IconBatch::cell;++k) {
                uint32_t p=surface.front.atlas[offset+j*IconBatch::stride+k];
                if ((p>>24)>100 && (p>>24)==((p>>16)&255) && (p&255)<100) ++goldPixels;
            }
        }
        assert(goldPixels>40);
        const auto startTime=Clock::now();
        for (int i=0;i<30;++i) assert(hud.draw(mock,crowd,npcOptions,&camera));
        printf("Outline DLL: plant with %zu tiles, 5 NPCs and 2 chests, %.2f ms per frame\n",icons.size()-7,
               std::chrono::duration<double,std::milli>(Clock::now()-startTime).count()/30);
        itemOutlines->enabled=0;
        assert(hud.draw(mock,crowd,npcOptions,&camera) && icons.size()==8 && icons.back().gap>=0);
        itemOutlines->enabled=1;
        model.matrix[12]+=1;
        memcpy(visuals.data(),&model,sizeof(model));
        assert(hud.draw(mock,crowd,npcOptions,&camera) && icons.size()==8 && icons.back().gap>=0);
        *itemOutlines=savedOutlines;
    }
    auto initialArtwork=surface.artworkRevision;
    for (int i=0;i<3;++i) {
        assert(hud.draw(mock,plants,demo,&camera));
        assert(surface.front.icons.size()==20);
        assert(surface.artworkRevision==initialArtwork+1);
        const auto& atlas=surface.front.atlas;
        assert(std::any_of(atlas.begin(),atlas.end(),[](auto p){return p!=0;}));
        if (i) assert(IsRectEmpty(&surface.dirty));
        surface.dirty={};
    }
    demo.values[CameraSync]=0;
    assert(hud.draw(mock,plants,demo,&camera) && surface.front.icons.empty());
    assert(!IsRectEmpty(&surface.dirty));
    hud.route(nullptr);
    demo.values[Distance]=0;
    puts("VobLocator: GPU sprites, repeated batch, distances and monitor fallback OK");
    for (int n:{20,2,0}) {
        plants.items.resize(n);
        assert(hud.draw(mock,plants,demo,&camera));
        auto start=Clock::now();
        for (int i=0;i<48;++i) {
            Camera frame=camera;
            frame.m[12]+=.01f*i;
            assert(hud.draw(mock,plants,demo,&frame));
        }
        printf("Offline 2560x1440, %d plant markers: %.2f ms per layer update\n",n,
               std::chrono::duration<double,std::milli>(Clock::now()-start).count()/48);
    }
    ui.panel=Panel::Map;
    ui.zoom=1;
    ui.panX=ui.panY=0;
    for (int i=0;i<8021;++i) {
        float u=float(i%100)/100.f+.005f,v=float(i/100)/81.f+.005f;
        plants.items.push_back({{u*3576.5475f-3274.15875f,0,1826.27875f-v*3576.5475f},
                                Plant,"it_plant_health_04"});
    }
    assert(hud.draw(mock,plants,demo,&camera));
    auto start=Clock::now();
    for (int i=0;i<12;++i) {
        ui.mouseMove(ui.map.x+100+i*9,ui.map.y+246);
        assert(hud.draw(mock,plants,demo,&camera));
    }
    printf("Offline F7 2560x1440, 8021 plants: %.2f ms per draw\n",
           std::chrono::duration<double,std::milli>(Clock::now()-start).count()/12);
    for (int cycle=1;cycle<=50;++cycle) {
        ui.panel=Panel::None;
        ui.clearTarget();
        hud.hide();
        ui.panel=Panel::Map;
        ++plants.itemRevision;
        ui.chooseTarget(ui.map.x+cycle*3,ui.map.y+150);
        assert(hud.draw(mock,plants,demo,&camera) && ui.target);
        if (cycle!=10 && cycle!=30 && cycle!=50) continue;
        HANDLE self=GetCurrentProcess();
        PROCESS_MEMORY_COUNTERS_EX usage{};
        DWORD handles{},threads=0;
        assert(GetProcessMemoryInfo(self,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&usage),sizeof(usage)));
        assert(GetProcessHandleCount(self,&handles));
        auto list=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
        THREADENTRY32 thread{};
        thread.dwSize=sizeof(thread);
        assert(list!=INVALID_HANDLE_VALUE && Thread32First(list,&thread));
        do { if (thread.th32OwnerProcessID==GetCurrentProcessId()) ++threads; } while (Thread32Next(list,&thread));
        CloseHandle(list);
        printf("Map cycle %d: private %zu KiB, handles %lu, GDI %lu, USER %lu, threads %lu\n",
               cycle,usage.PrivateUsage/1024,handles,GetGuiResources(self,GR_GDIOBJECTS),GetGuiResources(self,GR_USEROBJECTS),threads);
    }
    hud.hide();
    DestroyWindow(mock);
    puts("Offline mouse messages, camera interruption and passive overlay restored OK");
}

static Scenery testLocatorData(const fs::path& gui,bool baseOnly,g3::Locations* places=nullptr) {
    auto start=GetTickCount64();
    auto scene=g3::worldData(gui.parent_path(),nullptr,true,baseOnly,places);
    size_t blocked=0;
    for (const auto& building:scene.buildings) {
        auto a=building.low,b=building.high;
        if (building.blocks(a,b,std::sqrt((b-a).squared()),scene.grids[building.grid])) ++blocked;
    }
    printf("Live world: %zu stands, %zu grids, %zu / %zu buildings blocked\n",
        scene.stands.size(),scene.grids.size(),blocked,scene.buildings.size());
    printf("Locator %s: %zu label keys, %zu icon keys, %zu DDS overrides, %zu templates, %zu aliases, %llu ms\n",
        baseOnly ? "base" : "mods",scene.labels.size(),scene.tiles.size(),scene.sheets.size(),
        scene.traits.size(),scene.aliases.size(),GetTickCount64()-start);
    fflush(stdout);
    assert(scene.stands.size()>30 && scene.buildings.size()>100 && blocked>scene.buildings.size()/2);
    assert(scene.labels.contains("it_apple") && scene.tiles.contains("it_apple"));
    assert(scene.traits.contains("it_potion_hpmax") && scene.traits.at("it_potion_hpmax").bonus);
    assert(scene.traits.at("it_apple").use==19 && !scene.traits.at("it_apple").bonus);
    if (baseOnly) assert(scene.traits.at("it_teleport_ardea").teleport);
    assert(scene.aliases.at("@afb494ac7a569f40b12c6aebf0a0d2d6")=="it_potion_health");
    assert(scene.tiles.at("@afb494ac7a569f40b12c6aebf0a0d2d6")==scene.tiles.at("it_potion_health"));
    assert(scene.labels.at("@afb494ac7a569f40b12c6aebf0a0d2d6")==scene.labels.at("it_potion_health"));
    Atlas atlas(scene,gui);
    Gdiplus::Bitmap target(64,64,PixelFormat32bppPARGB);
    Gdiplus::Graphics g(&target);
    for (auto key:{"it_apple","it_potion_health","it_axe_orcsword_01","it_chest_normal"})
        assert(atlas.draw(g,key,{0,0,64,64}));
    assert(scene.indexPath.empty() && scene.terrain.empty());
    Modules modules;
    assert(modules.load(LocatorTab,fs::absolute(L"../../Adanos-VobLocator/build/VobLocator.dll")));
    assert(modules.features.locator && !modules.features.map);
    Controls ui;
    ui.showMarkers=true;
    Options options(fs::absolute(L"VobLocator.ini").c_str());
    options.values[Buildings]=0;
    options.values[Filters+int(Plant)]=1;
    Reader reader(GetCurrentProcess());
    reader.items.push_back({{2,0,3},Plant,"it_plant_health_04"});
    Camera camera{{1,0,0,0, 0,1,0,0, 0,0,0,1, -2,-1,.2f,3}};
    HWND mock=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,-2000,0,1280,720,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(mock);
    Hud hud(scene,gui,ui,modules.features,GetModuleHandleW(nullptr));
    assert(hud.draw(mock,reader,options,&camera));
    RECT bounds{};
    int count=0;
    Frame frame{hud,g,reader,options,&camera,bounds,count};
    modules.features.locator(frame);
    assert(count==1);
    reader.items.clear();
    count=0;
    modules.features.locator(frame);
    assert(count==0);
    hud.hide();
    DestroyWindow(mock);
    return scene;
}

static void testLanguages() {
    auto root=fs::absolute(L"language-test");
    auto game=root/L"Adanos",docs=root/L"Docs";
    fs::create_directories(game);
    fs::create_directories(docs/L"Adanos");
    fs::create_directories(docs/L"gothic3");
    fs::create_directories(root/L"Ini");
    auto set=[](fs::path file,const wchar_t* section,const wchar_t* key,const wchar_t* value) {
        assert(WritePrivateProfileStringW(section,key,value,file.c_str()));
    };
    set(root/L"Ini"/L"ge3.ini",L"Language",L"Text",L"Polish");
    set(game/L"AdanosCore.ini",L"General",L"Language",L"Auto");
    set(docs/L"Adanos"/L"Settings.ini",L"Audio",L"text-language",L"");
    set(docs/L"gothic3"/L"UserOptions.ini",L"Options.Audio",L"SubtitleLanguage",L"English");
    assert(!useEnglish(game,{}) && useEnglish(game,docs));
    set(docs/L"Adanos"/L"Settings.ini",L"Audio",L"text-language",L"polish");
    assert(!useEnglish(game,docs));
    set(game/L"AdanosCore.ini",L"General",L"Language",L"English");
    assert(useEnglish(game,docs));
    set(docs/L"Adanos"/L"Settings.ini",L"Audio",L"text-language",L"German");
    set(game/L"AdanosCore.ini",L"General",L"Language",L"Polish");
    assert(!useEnglish(game,docs));
    set(game/L"AdanosCore.ini",L"General",L"Language",L"Auto");
    assert(useEnglish(game,docs));
    Controls ui;
    ui.panel=Panel::Settings;
    Options base(L"");
    const auto& layout=ui.settings;
    set(game/L"AdanosCore.ini",L"HUD",L"DirectX12",L"0");
    for (auto mode:{LanguageMode::English,LanguageMode::Polish,LanguageMode::Auto}) {
        int left=layout.languageLeft+int(mode)*layout.languageWidth;
        assert(!layout.languageAt(left-1,layout.y+15));
        ui.settingsClick(base,left+10,layout.y+15);
        assert(languageMenu.requested==mode && ui.panel==Panel::Settings && !ui.binding);
        applyLanguageRequest(game);
        assert(!languageMenu.requested && !languageMenu.saveFailed && languageMenu.mode==mode);
        selectLanguage(game);
        assert(languageMenu.mode==mode);
        if (mode!=LanguageMode::Auto) assert(englishUI==(mode==LanguageMode::English));
    }
    assert(GetPrivateProfileIntW(L"HUD",L"DirectX12",1,(game/L"AdanosCore.ini").c_str())==0);
    assert(!layout.languageAt(layout.arrows,layout.y+20));
    assert(!layout.languageAt(layout.plus,layout.y+20));
    englishUI=false;
    puts("PL/EN: F6 clicks, persistence, HUD settings, subtitles and fallback OK");
}

static void standaloneMap(const fs::path& gui) {
    auto scene=g3::worldData(gui.parent_path(),nullptr,false);
    assert(scene.indexPath.empty() && scene.grids.empty() && scene.buildings.empty());
    assert(scene.tiles.contains("g3_map_world") && scene.stands.size()>30);
    Modules modules;
    assert(modules.load(MapTab,fs::absolute(L"../../Adanos-ItemMap/build/ItemMap.dll")));
    assert(modules.features.map && !modules.features.locator);
    Controls ui;
    ui.panel=Panel::Map;
    ui.filter=AllItems;
    Options options(fs::absolute(L"ItemMap.ini").c_str());
    Reader reader(GetCurrentProcess());
    reader.player=Vec3{};
    reader.items.push_back({{-1100,22,650},Food,"it_apple"});
    Camera camera{};
    HWND mock=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,-2000,0,1280,720,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(mock);
    {
        auto loaded=std::move(scene);
        scene={};
        HudSurface pixels;
        Hud hud(scene,gui,ui,modules.features);
        hud.route(&pixels);
        scene=std::move(loaded);
        hud.prepareIcons();
        assert(hud.draw(mock,reader,options,&camera));
        auto apple=onMap(reader.items[0].position);
        assert(mapDisplay);
        int px=ui.map.x+int(apple.u*ui.map.size),py=ui.map.y+int(apple.v*ui.map.size);
        assert(mapLayers);
        // A mission tag or chest type must not add a border to the same artwork.
        options.values[Images]=1;
        (*mapDisplay)[MapIconSize]=24;
        auto iconPixels=[&](Category category,uint8_t layers) {
            reader.items[0].category=category;
            reader.items[0].layers=layers;
            ++reader.itemRevision;
            assert(hud.draw(mock,reader,options,&camera));
            const auto* data=static_cast<const uint32_t*>(pixels.pixels);
            std::vector<uint32_t> result;
            for (int y=py-16;y<py+16;++y)
                result.insert(result.end(),data+y*1280+px-16,data+y*1280+px+16);
            return result;
        };
        const auto plain=iconPixels(RarePlant,0);
        assert(plain!=iconPixels(Food,0));
        assert(plain==iconPixels(Food,Mission));
        assert(plain==iconPixels(Chest,Mission));
        puts("ItemMap: quest item and chest render identical unframed artwork OK");
        for (int i=QuestLayer;i<=TreasureLayer;++i) {
            ui.filter=i;
            reader.items[0].layers=uint8_t(1u<<(i-QuestLayer));
            reader.items[0].category=i<=BossLayer ? Npc : Interactive;
            ++reader.itemRevision;
            ui.clearTarget();
            ui.chooseTarget(px,py);
            assert(hud.draw(mock,reader,options,&camera));
            assert(ui.target && ui.target->object);
            assert(ui.map.categoryAt(ui.map.legend+5,ui.map.row(i)+4)==i);
        }
        reader.items[0].layers=0;
        ui.filter=AllItems;
        ui.clearTarget();
        for (auto category:{Food,RarePlant}) {
            reader.items[0].category=category;
            ++reader.itemRevision;
            for (unsigned size:{24u,72u}) {
                (*mapDisplay)[MapIconSize]=size;
                ui.chooseTarget(px+(category==Food ? 10 : 30),py);
                assert(hud.draw(mock,reader,options,&camera));
                assert(ui.target && ui.target->object==(size==72));
            }
        }
        reader.items[0].category=Food;
        ++reader.itemRevision;
        (*mapDisplay)[MapIconSize]=24;
        ui.chooseTarget(px,py);
        assert(hud.draw(mock,reader,options,&camera));
        assert(ui.target && ui.target->object && ui.target->name==tr(L"Jabłko",L"Apple") && ui.target->point.y==22);
        auto marker=waypointMarker(*ui.target,reader,scene);
        assert(marker);
        const auto initial=englishUI;
        for (bool english:{!initial,initial}) {
            englishUI=english;
            refreshLanguage(gui.parent_path().parent_path()/L"Adanos",modules,scene,ui,marker);
            assert(ui.target->name==(english ? L"Apple" : L"Jabłko"));
            assert(ui.target->object && ui.target->distance(marker->position)==0);
            assert(scene.labels.at("@afb494ac7a569f40b12c6aebf0a0d2d6")==scene.labels.at("it_potion_health"));
            ui.chooseTarget(px+60,py);
            assert(hud.draw(mock,reader,options,&camera));
            assert(ui.target && !ui.target->object && ui.target->name==(english ? L"Destination" : L"Cel podróży"));
            ui.chooseTarget(px,py);
            assert(hud.draw(mock,reader,options,&camera));
            assert(ui.target && ui.target->object);
        }
        puts("Live language switch: map DLL, aliases and active destination OK");
        hud.hide();
    }
    ui.clearTarget();
    scene.tiles.erase("g3_map_world");
    reader.items[0].position={4200,13,-4100};
    ++reader.itemRevision;
    auto area=MapArea::fit(reader,*reader.player);
    auto p=area.project(reader.items[0].position);
    assert(p.u<1 && p.v<1 && area.step(640)>0);
    {
        Hud hud(scene,gui,ui,modules.features);
        assert(hud.draw(mock,reader,options,&camera));
        int x=ui.map.x+int(p.u*ui.map.size),y=ui.map.y+int(p.v*ui.map.size);
        ui.chooseTarget(x,y);
        assert(hud.draw(mock,reader,options,&camera));
        assert(ui.target && ui.target->object && ui.target->point.x==4200);
        ui.filter=Chest;
        ui.chooseTarget(x,y);
        assert(hud.draw(mock,reader,options,&camera));
        assert(ui.target && !ui.target->object && ui.target->distance(reader.items[0].position)<12);
        assert(ui.target->name==tr(L"Cel podróży",L"Destination"));
        ui.filter=AllItems;
        ui.mouseWheel(x,y,120);
        ui.chooseTarget(x,y);
        assert(hud.draw(mock,reader,options,&camera));
        assert(ui.zoom==2 && ui.target && ui.target->object);
        hud.hide();
    }
    DestroyWindow(mock);
    printf("Standalone map DLL: %s names, grid, filters, zoom and pins OK\n",englishUI ? "English" : "Polish");
}

static void testJournal() {
    Reader reader(GetCurrentProcess());
    std::vector<uint8_t> app(0x4000),sim(0x10300),state(0x200);
    auto put=[](uint8_t* addr,auto value) { std::memcpy(addr,&value,sizeof(value)); };
    reader.address.app=uintptr_t(app.data());
    uint8_t page[0x80]{},row[24]{8,'T','E','S','T'};
    put(app.data()+profile::app::journal,uintptr_t(page));
    app[profile::app::page]=4;
    std::memcpy(page+0x48,row,sizeof(row));
    auto start=uintptr_t(row);
    put(page+0x60,Array{start,start+24,start+24});
    assert(journal::selected(reader)=="test");
    app[profile::app::hasHover]=1;
    put(app.data()+profile::app::hover,0x4f98);
    assert(journal::selected(reader,true)=="test");
    put(app.data()+profile::app::hover+4,-1);
    assert(journal::selected(reader,true).empty());
    put(app.data()+profile::app::hover+4,1);
    assert(journal::selected(reader,true).empty());
    put(app.data()+profile::app::hover+4,0);
    row[1]='B';
    assert(journal::selected(reader,true)=="best");
    journal::Clicks clicks;
    assert(!clicks.twice("a",10) && !clicks.twice("b",20) && clicks.twice("b",30));
    assert(!clicks.twice("b",40) && !clicks.twice("b",41+GetDoubleClickTime()));
    assert(journal::selected(reader).empty());
    row[1]='T';
    page[0x40]=1;
    assert(journal::selected(reader).empty());
    assert(journal::selected(reader,true).empty());
    auto delivery=journal::parse("Name=Test\nType=0\nDeliveryEntities=A;B\nDeliveryAmounts=3;1\nDestinationEntity=Jens\n");
    assert(delivery.remaining({3,0}).names==std::vector<std::string>{"b"});
    assert(delivery.remaining({3,0}).amounts==std::vector<int>{1});
    assert(delivery.remaining({1,1}).amounts==std::vector<int>{2});
    assert(delivery.remaining({3,1}).matches("jens") && delivery.remaining({2,1}).matches("a"));
    assert(delivery.remaining({3}).names.size()==2);
    auto kill=journal::parse("Type=2\nDeliveryEntities=Wolf;Boar\nDeliveryAmounts=12;2\nDestinationEntity=Guard");
    assert(kill.remaining({11,2}).matches("wolf") && kill.remaining({12,2}).matches("guard"));
    auto quest=journal::parse("Type=2\nDeliveryEntities=Wolf\nDeliveryAmounts=12\nDestinationEntity=PC_Hero");
    assert(quest.remaining({12}).names.empty());
    layers::QuestNode node{};
    std::memcpy(node.name,row,sizeof(row));
    node.status=1;
    int counters[]{11,2};
    auto begin=uintptr_t(counters);
    node.counters={begin,begin+8,begin+8};
    put(app.data()+profile::app::progressOwner,uintptr_t(sim.data()));
    put(sim.data()+profile::progress::questStates,uintptr_t(&node));
    assert(layers::findQuest(reader,"test")->status==1 && !layers::findQuest(reader,"absent"));
    layers::Progress progress;
    assert(kill.remaining(progress.counts(reader,kill,node)).matches("wolf"));
    node.counters.end=begin+4;
    counters[0]=12;
    auto partial=kill.remaining(progress.counts(reader,kill,node));
    assert(!partial.matches("wolf") && partial.matches("boar") && !partial.returning);
    node.counters.end=begin+8;
    counters[0]=11;
    node.status=2;
    assert(layers::findQuest(reader,"test")->status==2);
    layers::CatalogEntry item{};
    item.name[0]=2;
    item.name[1]='A';
    auto entry=uintptr_t(&item);
    Array catalog{entry,entry+sizeof(item),entry+sizeof(item)};
    put(app.data()+profile::app::npcBodies+profile::npc::catalog,uintptr_t(&catalog));
    put(app.data()+profile::app::interaction,uintptr_t(sim.data()));
    layers::HeroStack bag[2]{};
    bag[0].amount=1;
    bag[1].amount=2;
    begin=uintptr_t(bag);
    put(sim.data()+profile::interaction::heroStacks,Array{begin,begin+sizeof(bag),begin+sizeof(bag)});
    assert(progress.inventory(reader) && progress.amounts.at("a")==3);
    assert(delivery.remaining(progress.counts(reader,delivery,node)).matches("b"));
    puts("Journal hover, stacked inventory, combat counters, return and status OK");

    Actor actor{};
    actor.state=uintptr_t(state.data());
    auto table=uintptr_t(&actor);
    put(app.data()+profile::app::simulation,uintptr_t(sim.data()));
    put(sim.data()+profile::simulation::actors,Array{table,table+sizeof(actor),table+sizeof(actor)});
    journal::TrackedActor tracked{uintptr_t(sim.data()),table,actor.state,0};
    actor.position.x=42.f;
    assert(tracked.position(reader)->x==42.f);
    state[0x94]=0x10;
    assert(!tracked.position(reader));
    tracked.corpse=true;
    assert(tracked.position(reader));
    tracked.corpse=false;
    state[0x94]=0;
    state[profile::npc::member]=state[profile::npc::following]=1;
    assert(layers::travelling(reader,actor.state));
    state[profile::npc::waiting]=1;
    assert(!layers::travelling(reader,actor.state));
    journal::Name name{};
    name.kind=1;
    name.text[0]=8;
    std::memcpy(name.text+1,"Jens",4);
    put(sim.data()+profile::simulation::nameBlocks,uintptr_t(&name));
    put(sim.data()+profile::simulation::nameCount,size_t(1));
    reader.address.objects=uintptr_t(sim.data());
    put(app.data()+profile::app::objects,reader.address.objects);
    app[profile::app::playerValid]=1;
    auto skins=journal::parse("Name=Test\nType=0\nDeliveryEntities=A\nDeliveryAmounts=3\nDestinationEntity=Jens");
    node.status=1;
    layers::Tracker tracker;
    tracker.quest=&skins;
    tracker.world=reader.address.objects;
    std::optional<Waypoint> target;
    Scenery scene;
    scene.labels["jens"]=L"Jens";
    auto hunt=journal::parse("Type=2\nDeliveryEntities=Jens\nDeliveryAmounts=1");
    assert(layers::targets(reader,hunt,scene).size()==1);
    state[0x94]=0x10;
    assert(layers::targets(reader,hunt,scene).empty());
    state[0x94]=0;
    puts("Quest targets: dead actors excluded from hunt OK");
    auto update=[&](ULONGLONG now) {return tracker.update(GetCurrentProcess(),reader,scene,now,target,tracked);};
    assert(update(100) && target && target->point.x==42 && target->name.ends_with(L"Jens"));
    assert(!update(600) && tracked.state);
    put(sim.data()+profile::progress::questStates,uintptr_t{});
    assert(update(700) && !target && tracker.quest && tracker.extra.empty() && !tracked.state);
    put(sim.data()+profile::progress::questStates,uintptr_t(&node));
    assert(update(800) && target && tracked.state);
    bag[1].amount=1;
    assert(update(1100) && !target && tracker.quest && !tracked.state);
    bag[1].amount=2;
    assert(update(1600) && target && tracked.state);
    node.status=2;
    assert(update(2100) && !target && !tracker.quest && !tracked.state);
    auto unknown=journal::parse("Name=Test\nType=99\nLogTopic=X");
    scene.labels["topic:x"]=L"Title";
    node.status=1;
    tracker.quest=&unknown;
    tracker.world=reader.address.objects;
    target=Waypoint{{},L"Old",true};
    assert(update(2200) && !target && tracker.unavailable && tracker.description(scene)==L"Title");
    ++tracker.world;
    assert(update(2300) && !tracker.quest);
    {
        Actor pair[2]{actor,actor};
        pair[1].position.x=64;
        std::vector<uint8_t> receiverState(0x200);
        pair[1].state=uintptr_t(receiverState.data());
        journal::Name people[2]{name,name};
        people[1].slot=1;
        std::memcpy(people[1].text+1,"Bram",4);
        auto first=uintptr_t(pair);
        put(sim.data()+profile::simulation::actors,Array{first,first+sizeof(pair),first+sizeof(pair)});
        put(sim.data()+profile::simulation::nameBlocks,uintptr_t(people));
        put(sim.data()+profile::simulation::nameCount,size_t(2));
        auto escort=journal::parse("Name=Test\nType=6\nDeliveryEntities=Jens\nDestinationEntity=Bram");
        auto selected=[&] {
            auto pins=layers::targets(reader,escort,scene);
            assert(pins.size()==1);
            return pins.front().actor.slot;
        };
        assert(selected()==0);
        state[profile::npc::waiting]=0;
        assert(selected()==1);
        state[profile::npc::following]=0;
        assert(selected()==0);
        put(sim.data()+profile::simulation::actors,Array{table,table+sizeof(actor),table+sizeof(actor)});
        put(sim.data()+profile::simulation::nameBlocks,uintptr_t(&name));
        put(sim.data()+profile::simulation::nameCount,size_t(1));
        puts("Escort: waiting, following hero, separated OK");
    }
    tracker.quest=&kill;
    tracker.counts={12};
    assert(tracker.description(scene,true).find(L"?/2")!=std::wstring::npos);
    tracker={};
    tracker.candidates={{{{1,0,0},L"Left",true},{}},{{{9,0,0},L"Right",true},{}}};
    assert(tracker.choose({},target,tracked) && target->name==L"Left" && tracker.extra.empty());
    questAll=1;
    assert(tracker.choose({8,0,0},target,tracked) && target->name==L"Right");
    assert(tracker.extra.size()==1 && tracker.extra[0].x==1);
    questAll=0;
    assert(!tracker.choose({8,0,0},target,tracked) && tracker.extra.empty());
    puts("Quest pins: nearest changes with player position, all excludes primary, toggle OK");
    tracker={};
    tracker.quest=&delivery;
    tracker.counts={2,0};
    for (int i=1;i<=10;++i)
        tracker.candidates.push_back({{{float(i),0,0},L"Item",true},{},i<=5 ? "a" : "b"});
    questAll=1;
    assert(tracker.choose({},target,tracked) && target->point.x==1 && tracker.extra.size()==3);
    for (auto p:tracker.extra) assert(p.x==2 || p.x==6 || p.x==7);
    assert(tracker.choose({11,0,0},target,tracked) && target->point.x==10 && tracker.extra.size()==3);
    for (auto p:tracker.extra) assert(p.x==9 || p.x==4 || p.x==5);
    questAll=0;
    puts("Item pins: nearest 2x missing per type including primary, movement OK");
    puts("Tracked quest: hand-in, stable NPC, missing item, regained item and success OK");
    actor.state=0;
    assert(!tracked.position(reader));
}

static void testMapLayers() {
    mapLayers=true;
    assert(layers::boss("dragon") && layers::boss("trex_lord") && !layers::boss("dragon_egg"));
    Marker marker{{},Npc};
    marker.layers=Boss|Objective;
    assert(marker.onPage(BossLayer) && marker.onPage(QuestLayer) && marker.onPage(Important));
    assert(!marker.onPage(OreLayer) && !marker.onPage(MissionLayer));
    for (int i=firstFilter();i<=TreasureLayer;++i) {
        MapLayout layout(1280,720,{},i);
        assert(layout.categoryAt(layout.legend+5,layout.row(i)+4)==i);
        assert(layout.categoryAt(0,0)<firstFilter());
    }

    Reader reader(GetCurrentProcess());
    layers::Names wanted{"it_delivery"};
    layers::Inventory inventory(reader,wanted,false);
    layers::Id id{12};
    inventory.wanted.emplace(id,"it_delivery");
    uint8_t stack[64]{12};
    stack[20]=1;
    auto address=uintptr_t(stack);
    inventory.prototypes.resize(2);
    auto& prototype=inventory.prototypes[1];
    prototype.present=1;
    prototype.stacks={address,address+64,address+64};
    assert(inventory.carried(1)=="it_delivery");
    assert(inventory.carried(1,true).empty());
    InventoryNode rolled{};
    rolled.id=1;
    inventory.bodies=inventory.containers=uintptr_t(&rolled);
    assert(inventory.carried(1).empty());
    Object chest{};
    chest.placedStacks={address,address+28,address+28};
    assert(inventory.stored(1,chest).empty() && inventory.stored(2,chest)=="it_delivery");
    assert(!inventory.hasLoot(1,chest,"it_delivery") && inventory.hasLoot(2,chest,"it_delivery"));
    rolled.stacks={address,address+40,address+40};
    assert(inventory.carried(1)=="it_delivery" && inventory.stored(1,chest)=="it_delivery");
    assert(inventory.carried(1,true)=="it_delivery" && inventory.hasLoot(1,chest,"it_delivery"));
    assert(!inventory.hasLoot(1,chest,"it_gold"));
    stack[20]=0;
    assert(inventory.carried(1).empty());
    mapLayers=false;
    assert(!marker.onPage(Important) && firstFilter()==Important);
}

static void testOutlines(const fs::path& data) {
    g3::OutlineModels models;
    models.load(data,nullptr);
    auto bottle=models.find("g3_item_potion_empty_01.xcmsh",false);
    auto leaf=models.find("g3_item_health_02.xcmsh",true);
    auto sword=models.find("g3_weapon_1h_sword_01.xcmsh",false);
    assert(bottle && !bottle->parts.empty() && sword && !sword->parts.empty());
    assert(leaf && !leaf->parts.empty() && leaf->parts.front().mask);
    assert(!models.find("unknown.xact",false));
    ItemVisual visual{};
    visual.matrix[0]=visual.matrix[5]=visual.matrix[10]=.01f;
    visual.matrix[15]=1;
    Camera camera{{1,0,0,0, 0,1,0,0, 0,0,0,1, 0,0,.2f,3}};
    ItemOutline shape;
    assert(shape.project(*bottle,visual,camera,900,900,200));
    assert(shape.w>20 && shape.h>30 && shape.image()[shape.w*(450-shape.top)+450-shape.left]==0);
    assert(shape.image().front()==0);
    assert(shape.project(*sword,visual,camera,900,900,200));
    assert(shape.project(*leaf,visual,camera,900,900,200));
    auto masked=shape.image();
    auto solid=*leaf;
    for (auto& part:solid.parts) part.mask=nullptr;
    assert(shape.project(solid,visual,camera,900,900,200) && masked!=shape.image());
    visual.matrix[14]=-5;
    assert(!shape.project(*bottle,visual,camera,900,900,200));
    float x,y;
    WorldIcon tile{{},-24,-1,18};
    assert(tile.project(camera,900,900,x,y) && x==426 && y==468);
    assert(!isLoose(Chest) && !isLoose(Interactive) && !isLoose(Corpse) && !isLoose(Npc));
    puts("Outlines OK: transparent interior, plant alpha, sword, rear clipping, tile placement");
}

static void offlineTests(const char* gui) {
    testOutlines(fs::path(gui).parent_path());
    testMapLayers();
    testJournal();
    auto destinations=journal::load(fs::path(gui).parent_path());
    assert(destinations.at("bufford_wolves").matches("kapdun_wolf"));
    assert(!destinations.at("bufford_wolves").matches("zz_dummy_kapdun_wolf"));
    assert(destinations.at("kapdun_urkrasssupplies").matches("it_urkrass_supply"));
    assert(journal::parse("Type=10\nDeliveryEntities=Ardea").matches("ardea"));
    assert(journal::parse("Type=11\nDestinationEntity=Chest\nDeliveryEntities=It_Gold").matches("chest"));
    assert(journal::parse("Type=2\nDeliveryEntities=A;Hero;B;\r\n").names.size()==2);
    assert(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token{};
    assert(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok);
    {
        testLanguages();
        selectLanguage(fs::path(gui).parent_path().parent_path()/L"Adanos");
        printf("Detected language for this installation: %s\n",englishUI ? "English" : "Polish");
        englishUI=false;
        testLocatorData(gui,true);
        for (bool english:{false,true}) {
            englishUI=english;
            assert(std::wstring_view(rows[Range].label.get())==(english ? L"Range" : L"Zasięg"));
            assert(std::wstring_view(styles[Food].name.get())==(english ? L"Food" : L"Żywność"));
            assert(std::wstring_view(lootLabel(LootNotice::Empty))==(english ? L"Loot • nothing to collect" : L"Loot • brak łupu"));
            assert(rateText(15)==(english ? L"×1.5" : L"×1,5"));
            standaloneMap(gui);
        }
        englishUI=false;
        auto locations=journal::requestedLocations(destinations);
        auto scene=testLocatorData(gui,false,&locations);
        g3::MapTerrain terrain;
        auto start=GetTickCount64();
        terrain.load(fs::path(gui).parent_path(),nullptr);
        printf("Native terrain: %zu cells, %llu ms\n",terrain.size(),GetTickCount64()-start);
        assert(terrain.size()>500);
        locations.placeEnclaves(terrain);
        assert(!locations.areas.at("xardas_tower").empty());
        assert(!locations.areas.at("bram_huntwolvescheckpoint").empty());
        assert(!locations.enclaves.at("ardea").empty());
        Reader offline(GetCurrentProcess());
        auto xardas=layers::targets(offline,destinations.at("xardas_findxardas"),scene,locations);
        assert(xardas.size()==1 && xardas[0].waypoint.point.z>1400);
        auto liberated=layers::targets(offline,destinations.at("ardea_revolution"),scene,locations);
        assert(liberated.size()==1);
        auto file=trail::selectCache(fs::path(gui).parent_path().parent_path()/L"Adanos/cache/navmesh");
        trail::Navigation navigation;
        bool nav=!file.empty() && navigation.load(file);
        if (nav) {
            const auto tower=xardas.front().waypoint.point;
            bool reachable=false;
            for (auto offset:{Vec3{10,0,0},Vec3{-10,0,0},Vec3{0,0,10},Vec3{0,0,-10}}) {
                if (!navigation.path(tower+offset,tower).empty()) { reachable=true;break; }
            }
            printf("Xardas local approach: %s\n",reachable ? "OK" : "no nearby start");
        }
        for (auto kind:{journal::Quest::Area,journal::Quest::Follow,journal::Quest::Enclave}) {
            size_t found=0,total=0,snapped=0;
            for (const auto& [id,q]:destinations) {
                if (q.kind!=kind) continue;
                if (q.kind==journal::Quest::Area && q.destination=="adanos_gate") continue;
                ++total;
                auto points=layers::targets(offline,q,scene,locations);
                if (points.empty()) {printf("No static point: %s\n",id.c_str());continue;}
                ++found;
                if (nav && std::any_of(points.begin(),points.end(),[&](const auto& pin) {
                    return navigation.snap(pin.waypoint.point,true).ref!=0;
                })) ++snapped;
                else if (nav) printf("No nearby polygon: %s\n",id.c_str());
            }
            if (kind==journal::Quest::Follow) assert(found>=50);
            printf("Locations kind %d: %zu / %zu, %zu near navmesh\n",int(kind),found,total,snapped);
        }
        assert(locations.areas.at("adanos_gate").size()==1);
        assert(destinations.at("adanos_opengate").kind==journal::Quest::Area);
        assert(destinations.at("adanos_opengatexardasdead").kind==journal::Quest::Area);
        assert(!locations.areas.at("fp_hammer_mine").empty());
        puts("Report: both Adanos gate objectives resolved OK");
        {
            auto y=terrain.ground({-2.915f,0,-2.043f});
            assert(y && std::abs(*y+1.88f)<.2f);
            assert(!terrain.ground({9000,0,9000}));
            Waypoint pin{{-2.915f,100,-2.043f},L"test",true};
            terrain.place(pin);
            assert(pin.point.y==100);
            pin.object=false;
            terrain.place(pin);
            assert(pin.point.y==*y);
            auto ardea=std::count_if(scene.stands.begin(),scene.stands.end(),
                [](const auto& s){return s.point.squared()<50*50;});
            assert(ardea>=5 && scene.tiles.contains("it_book"));
            auto stone=std::count_if(scene.stands.begin(),scene.stands.end(),
                [](const auto& s){return std::strstr(s.name,"stoneplate")!=nullptr;});
            assert(stone>0 && scene.tiles.contains("it_stoneplate"));
            auto bonuses=std::count_if(scene.stands.begin(),scene.stands.end(),
                [](const auto& s){return bonusStand(s.name);});
            printf("Bonus lecterns and fixed stones: %td / %zu\n",bonuses,scene.stands.size());
            printf("Ardea: %td lecterns, ground %.2f m, world: %zu lecterns, %td fixed stones\n",
                   ardea,*y,scene.stands.size()-stone,stone);
        }
        mapMouse(scene);
        assert(scene.tiles.size()>500 && scene.buildings.size()>100);
        assert(scene.tiles.contains("it_chest_normal"));
        if (scene.traits.contains("it_apm_counter")) assert(scene.traits.at("it_apm_counter").use!=19);
        Atlas atlas(scene,gui);
        Gdiplus::Bitmap target(1440,900,PixelFormat32bppPARGB);
        Gdiplus::Graphics g(&target);
        size_t named=0;
        for (const auto& [key,rect]:scene.tiles) {
            if (key.starts_with('@')) continue;
            assert(rect.w>0 && rect.h>0 && atlas.draw(g,key,{0,0,18,18},130));
            ++named;
        }
        printf("Atlas names drawn %zu\n",named);
        for (auto key:{"it_apple","it_potion_health","it_axe_orcsword_01","it_chest_normal","g3_map_world"}) {
            g.Clear(Gdiplus::Color(0,0,0,0));
            assert(atlas.draw(g,key,{0,0,64,64},180));
            int drawn=0;
            for (int x=0;x<64;x+=2) for (int y=0;y<64;y+=2) {
                Gdiplus::Color pixel;
                target.GetPixel(x,y,&pixel);
                if (pixel.GetAlpha()) ++drawn;
            }
            printf("%s %d opaque samples\n",key,drawn);
            assert(drawn>10);
        }
        Options opts(std::filesystem::absolute(L"VobLocator.ini").c_str());
        opts.values[ItemFrame]=1;
        assert(opts.framed(Plant) && !opts.framed(Item));
        opts.values[ItemFrame]=2;
        assert(opts.framed(Weapon) && !opts.framed(Chest));
        opts.values[ItemFrame]=0;
        assert(!opts.framed(Plant));
        for (unsigned enabled:{1u,0u}) {
            opts.values[NpcFrame]=enabled;
            for (auto kind:{Npc,Friendly,Companion,Unfriendly,Hostile})
                assert(opts.framed(kind)==bool(enabled));
            assert(!opts.framed(Corpse));
        }
        opts.values[ItemFrame]=1;
        g.Clear(Gdiplus::Color(0,0,0,0));
        itemSlot(g,60,60,44,178);
        Gdiplus::Color inside,edge;
        target.GetPixel(60,60,&inside);
        target.GetPixel(60,34,&edge);
        assert(inside.GetAlpha()>=175 && edge.GetR()>inside.GetR()+80);
        assert(atlas.draw(g,"it_plant_health_04",{38,38,44,44},178));
        Controls ui;
        Panels panels;
        Reader world(GetCurrentProcess());
        world.items={{{-30,-2,13},Gold,"it_gold"},{{-1600,10,1100},Chest,"it_chest_normal"}};
        Camera camera{{1,0,0,0, 0,1,0,0, 0,0,0,1, -2,-1,.2f,3}};
        auto behind=edgeArrow(camera,{0,0,-90},2560,1440);
        assert(behind.x==1280 && behind.y>1100 && behind.y<1210 && behind.dy==1);
        auto left=edgeArrow(camera,{-80,0,0},2560,1440);
        assert(left.x==36 && left.y==720 && left.dx==-1);
        auto front=edgeArrow(camera,{0,0,90},2560,1440);
        assert(front.x==1280 && front.y==78 && front.dy==-1);
        auto diagonal=edgeArrow(camera,{-80,0,-90},2560,1440);
        assert(diagonal.x<1280 && diagonal.y==behind.y && diagonal.dx<0 && diagonal.dy>0);
        auto tilted=camera;
        tilted.m[7]=.8f;
        tilted.m[11]=.6f;
        auto right=edgeArrow(tilted,{80,40,0},2560,1440);
        assert(right.x==2560-left.x && right.y==720 && right.dx==1);
        auto rotated=Camera{{0,0,0,1, 0,1,0,0, -1,0,0,0, 0,0,.2f,0}};
        assert(edgeArrow(rotated,{0,0,90},2560,1440).x==left.x);
        puts("Waypoint arrows: left, right, ahead, behind, diagonal and camera rotation OK");
        mapWindow(scene,gui,world,camera,opts);
        for (bool english:{false,true}) {
            englishUI=english;
            Controls menu;
            menu.available=(1u<<MenuTabCount)-1;
            for (int tab=0;tab<MenuTabCount;++tab) {
                menu.tab=Plugin(tab);
                menu.selected=0;
                do {
                    panels.settings(g,900,opts,menu,true,true);
                    menu.selected=menu.settings.end;
                } while (menu.selected<menu.settings.count());
            }
        }
        englishUI=false;
        puts("F6 render: all tabs and pages in PL and EN OK");
        panels.settings(g,900,opts,ui,true,true);
        auto chestPoint=onMap(world.items[1].position);
        auto chestPixel=[&] {
            panels.map(g,1440,900,ui,world,camera,atlas,opts,scene);
            g.Flush();
            Gdiplus::Color pixel;
            assert(target.GetPixel(ui.map.x+int(chestPoint.u*ui.map.size),
                                   ui.map.y+int(chestPoint.v*ui.map.size),&pixel)==Gdiplus::Ok);
            return RGB(pixel.GetR(),pixel.GetG(),pixel.GetB());
        };
        assert(ui.filter==Important && chestPixel()!=styles[Chest].color);
        ui.filter=AllItems;
        assert(chestPixel()==styles[Chest].color);
        world.items[1].empty=true;
        ++world.itemRevision;
        opts.values[EmptyChests]=1;
        assert(chestPixel()!=styles[Chest].color);
        opts.values[EmptyChests]=0;
        assert(chestPixel()==styles[Chest].color);
        ui.panel=Panel::Map;
        ui.chooseTarget(ui.map.x+int(chestPoint.u*ui.map.size),ui.map.y+int(chestPoint.v*ui.map.size));
        chestPixel();
        assert(ui.target && ui.target->name.ends_with(L" (bez łupu)"));
        ui.clearTarget();
        opts.values[EmptyChests]=1;
        world.items[1].empty=false;
        ++world.itemRevision;
        assert(chestPixel()==styles[Chest].color);
        ui.chooseTarget(ui.map.x+int(chestPoint.u*ui.map.size),ui.map.y+int(chestPoint.v*ui.map.size));
        chestPixel();
        assert(ui.target && ui.target->object && ui.target->point.x==-1600);
        assert(ui.target->distance({-1600,200,1100})==0);
        ui.clearTarget();
        assert(!ui.target);
        opts.values[Images]=1;
        for (auto category:{RarePlant,BoostPotion,Tablet,Bookstand}) {
            std::string icon=category==RarePlant ? "it_plant_str" : category==Tablet ? "it_stoneplate_int_01" : "it_potion_hpmax";
            if (category==Bookstand) icon="it_book";
            world.items.push_back({world.items[1].position,category,icon,false,category==Bookstand ? "bookstand_alchemy_01" : ""});
            ++world.itemRevision;
            ui.filter=category;
            const auto dedicated=chestPixel();
            assert(dedicated!=styles[category].color);
            ui.filter=AllItems;
            ui.chooseTarget(ui.map.x+int(chestPoint.u*ui.map.size),ui.map.y+int(chestPoint.v*ui.map.size));
            chestPixel();
            assert(ui.target && ui.target->name==world.items.back().title(scene));
            ui.clearTarget();
            opts.values[Images]=0;
            ui.filter=category;
            assert(chestPixel()==styles[category].color);
            opts.values[Images]=1;
            world.items.pop_back();
            ++world.itemRevision;
        }
        ui.filter=AllItems;
        puts("Special markers at 1x, overlapping targets, NPC frames and camera pitch OK");
        world.player=Vec3{-30,-2,13};
        ui.paused=true;
        panels.map(g,1440,900,ui,world,Camera{},atlas,opts,scene);
        assert(ui.map.hero.u==onMap(*world.player).u && g.GetLastStatus()==Gdiplus::Ok);
        world.player.reset();
        ui.paused=false;
        world.items.pop_back();
        ++world.itemRevision;
        assert(chestPixel()!=styles[Chest].color);
        auto p=onMap(world.items[0].position);
        MapLayout map(1440,900,{});
        ui.mouseMove(map.x+int(p.u*map.size),map.y+int(p.v*map.size));
        panels.map(g,1440,900,ui,world,camera,atlas,opts,scene);
        assert(g.GetLastStatus()==Gdiplus::Ok);
        ui.filter=Chest;
        panels.map(g,1440,900,ui,world,camera,atlas,opts,scene);
        for (auto category:{HeavyChest,OldChest,RichChest,LockI,LockII,LockIII,KeyChest,Chest}) {
            ui.mouseDown(ui.map.legend+10,ui.map.row(category)+5);
            assert(ui.filter==category);
            world.items.front().category=category;
            world.items.front().icon=category==HeavyChest ? "it_chest_gold" : "it_chest_normal";
            panels.map(g,1440,900,ui,world,camera,atlas,opts,scene);
            assert(g.GetLastStatus()==Gdiplus::Ok);
        }
        ui.filter=-1;
        ui.zoom=64;
        assert(atlas.draw(g,"g3_map_world",{-26700,-25800,54000,54000}));
        panels.map(g,1440,900,ui,world,camera,atlas,opts,scene);
        assert(g.GetLastStatus()==Gdiplus::Ok);
        ui.zoom=1;
        ui.mapStep(-1,1,false,false);
        assert(ui.filter==Bonuses && ui.zoom==2);
        ui.mapStep(1,1,false,false);
        assert(ui.filter==-1 && ui.zoom==4);
        ui.mapStep(1,1,true,false);
        assert(ui.zoom==8 && ui.panX>0);
        panels.map(g,1440,900,ui,world,camera,atlas,opts,scene);
        assert(g.GetLastStatus()==Gdiplus::Ok);
    }
    Gdiplus::GdiplusShutdown(token);
    CoUninitialize();
}

static void testBodies() {
    Pose p{};
    p.matrix[5]=.01f;
    p.matrix[12]=12;
    assert(p.anchor(true).y==.5f);
    p.ragdoll={10,0,3};
    p.hasRagdoll=1;
    assert(p.anchor(true).x==10 && p.anchor(true).z==3);
    p.ragdoll.x=1000;
    assert(p.anchor(true).x==12);
    InventoryNode body{};
    body.id=29;
    uintptr_t root=reinterpret_cast<uintptr_t>(&body);
    Reader reader(GetCurrentProcess());
    assert(reader.emptyInventory(root,29) && !reader.emptyInventory(root,28));
    body.stacks={100000,100040,100080};
    assert(!reader.emptyInventory(root,29));
    body.stacks.end=body.stacks.begin;
    assert(reader.emptyInventory(root,29));
}

static int checkCamera(DWORD pid,HWND journalWindow=nullptr) {
    HANDLE process=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid);
    if (!process) return 1;
    wchar_t file[MAX_PATH];
    DWORD length=MAX_PATH;
    int result=1;
    if (QueryFullProcessImageNameW(process,0,file,&length) &&
        !_wcsicmp(fs::path(file).filename().c_str(),L"adanos.exe") && inspectEngine(file).supported()) {
        Reader reader(process);
        if (journalWindow) {
            DWORD owner{};
            GetWindowThreadProcessId(journalWindow,&owner);
            reader.address.app=uintptr_t(GetWindowLongPtrW(journalWindow,GWLP_USERDATA));
            if (owner==pid && reader.get(reader.address.app+profile::app::objects,reader.address.objects)) {
                const auto id=journal::selected(reader);
                auto quests=journal::load(fs::path(file).parent_path().parent_path()/L"Data");
                printf("Selected %s, definitions %zu\n",id.c_str(),quests.size());
                mapLayers=true;
                if (reader.refreshItems({},0,true)) {
                    auto start=GetTickCount64();
                    layers::populate(reader,quests);
                    printf("Map extras: %llu ms\n",GetTickCount64()-start);
                    for (int layer=QuestLayer;layer<=TreasureLayer;++layer) {
                        int count=0,npcs=0,chests=0,wolves=0,supplies=0;
                        for (const auto& m:reader.items) if (m.onPage(layer)) {
                            ++count;
                            npcs+=m.category==Npc;
                            chests+=isChest(m.category);
                            wolves+=m.name=="kapdun_wolf";
                            supplies+=m.name=="it_urkrass_supply";
                        }
                        printf("Layer %d: %d total (%d NPC, %d containers, %d wolves, %d supplies)\n",
                            layer,count,npcs,chests,wolves,supplies);
                    }
                    if (id.empty()) result=0;
                }
                if (auto q=quests.find(id);q!=quests.end()) {
                    layers::Progress progress;
                    auto node=layers::findQuest(reader,id);
                    if (!node || node->status!=1 || !progress.inventory(reader)) return 8;
                    auto counts=progress.counts(reader,q->second,*node);
                    printf("Active quest, hover %s, inventory %zu types, counts:",journal::selected(reader,true).c_str(),progress.amounts.size());
                    for (int count:counts) printf(" %d",count);
                    puts("");
                    journal::TrackedActor tracked;
                    reader.refreshPlayer();
                    layers::Tracker tracker;
                    tracker.candidates=layers::targets(reader,q->second.remaining(counts),Scenery{});
                    std::optional<Waypoint> point;
                    if (reader.player && tracker.choose(*reader.player,point,tracked) && point) {
                        assert(!tracked.state || tracked.position(reader).has_value());
                        printf("Target %ls (%.2f %.2f %.2f), %.1f m\n",point->name.c_str(),
                            point->point.x,point->point.y,point->point.z,point->distance(*reader.player));
                        result=0;
                    }
                }
            }
            CloseHandle(process);
            return result;
        }
        for (int pass=0;pass<3 && !reader.address.view;++pass) reader.discover();
        Camera camera{};
        reader.refreshPlayer();
        printf("World %d, actors %d, camera %d, player %d\n",!!reader.address.objects,
               !!reader.address.actors,!!reader.address.view,!!reader.player);
        int samples=0;
        for (;samples<500;++samples) {
            if (!reader.view(camera)) break;
            if (samples%20==0 && !reader.refreshItems(camera.eye(),40)) break;
            Sleep(10);
        }
        printf("Camera samples %d/500, items within 40 m: %zu\n",samples,reader.items.size());
        result=samples==500 ? 0 : 2;
    }
    CloseHandle(process);
    return result;
}

int main(int argc, char** argv) {
    if (argc==4 && !strcmp(argv[1],"--quest"))
        return checkCamera(std::strtoul(argv[2],nullptr,10),reinterpret_cast<HWND>(std::strtoull(argv[3],nullptr,10)));
    if (argc==3 && !strcmp(argv[1],"--camera")) return checkCamera(std::strtoul(argv[2],nullptr,10));
    setvbuf(stdout,nullptr,_IONBF,0);
    using namespace std::chrono_literals;
    auto begin=FpsMeter::Clock::now();
    FpsMeter meter{begin,8};
    assert(!meter.sample(begin+250ms,23));
    assert(meter.sample(begin+500ms,38)==60u);
    assert(meter.sample(begin+1250ms,128)==120u);
    assert(meter.sample(begin+1750ms,128)==0u);
    testBodies();
    simulatedWorld();
    assert(behindPerson({0,1,-2},{0,1,2},{0,0,0}));
    assert(!behindPerson({0,1,-2},{0,1,2},{0,0,4}));
    assert(!behindPerson({0,1,-2},{0,1,2},{1,0,0}));
    Grid wall{3,1,1,{2}};
    Building room{0,{0,0,0},{3,1,1},{{1,0,0},{0,1,0},{0,0,1}},{}};
    assert(room.blocks({-1,.5f,.5f},{4,.5f,.5f},5,wall));
    assert(!room.blocks({-1,2,.5f},{4,2,.5f},5,wall));
    assert(!room.blocks({-1,.5f,.5f},{.9f,.5f,.5f},1.9f,wall));
    wall.bits[0]=0;
    assert(!room.blocks({-1,.5f,.5f},{4,.5f,.5f},5,wall));
    auto corner=onMap({-3274.15875f,0,1826.27875f});
    assert(std::abs(corner.u)<.001f && std::abs(corner.v)<.001f);
    Camera camera{{1,0,0,0, 0,1,0,0, 0,0,0,1, -2,-1,.2f,3}};
    assert(camera.valid());
    const auto eye=camera.eye();
    assert(eye.x==2 && eye.y==1 && eye.z==-3);
    int x,y;
    assert(camera.project({2,1,0},1440,900,x,y) && x==720 && y==450);
    assert(!camera.project({2,1,-4},1440,900,x,y));
    assert(!camera.project({8,1,0},1440,900,x,y));
    View view{{1,100,101,102},camera,{103,1,0,0,2,-3}};
    assert(view.valid());
    ViewCache cache;
    assert(!cache.update({},1));
    assert(cache.update(view,2) && cache.update({},40) && cache.last.eye().x==2);
    assert(cache.update(view,80) && !cache.update({},281));
    view.after[4]=44;
    assert(!view.valid());
    View noEye{{1,2126,2127,2128},camera,{2129,1,9.85f,64,0,0,0,0,1,2130}};
    assert(noEye.valid() && cache.update(noEye,300));
    noEye.after[8]=.99812853f;
    assert(noEye.valid());
    View ray{{},camera,{2129,1,9.8485f,64,0,0,0,0,1,2130}};
    assert(ray.valid() && cache.update(ray,301));
    ray.before[2]=2127;
    assert(!ray.valid());
    ray.before[2]=0;
    ray.after[9]=2129;
    assert(!ray.valid());
    ray.after[9]=2130;
    ray.after[3]=0;
    assert(!ray.valid());
    ray.after[3]=64;
    ray.after[4]=44;
    assert(!ray.valid());
    ray.after[4]=2;
    ray.after[5]=-3;
    assert(ray.valid() && cache.update(noEye,302));
    noEye.after[9]=2129;
    assert(!noEye.valid());
    noEye.after[9]=2130;
    noEye.after[6]=1;
    assert(!noEye.valid());
    noEye.after[6]=0;
    noEye.camera={};
    assert(!noEye.valid());
    puts("Camera: explicit eye and verified empty vector OK");
    Interactions a{{100000,436000,436000},{500000,732000,732000},{},1000};
    assert(a.valid());
    a.liveCount=0;
    assert(!a.valid());
    a.liveCount=1000;
    a.adjacent=0xbd5061a1;
    assert(a.valid());
    a.visuals.end-=232;
    assert(!a.valid());
    Object o{};
    o.kind=2;
    assert(!o.visible());
    o.focusable=1;
    assert(o.visible());
    o.removed=1;
    assert(!o.visible());
    assert(classify(3,"g3_object_interact_animated_unique_gold")==RichChest);
    assert(classify(3,"g3_object_interact_animated_chest_unique_weapon",106)==HeavyChest);
    assert(classify(3,"g3_object_interact_animated_unique_mage",106)==OldChest);
    assert(classify(3,"g3_object_interact_animated_chestpod_01",106)==Interactive);
    assert(classify(2,"it_chest_normal")==Item);
    assert(classify(3,"other_container",106)==Chest);
    assert(classify(2,"it_plant_mana_04")==Plant);
    assert(classify(2,"it_axe_orcsword_01")==Weapon);
    assert(classify(2,"it_plant_dex_snow")==RarePlant);
    assert(classify(2,"it_teleport_ardea")==Teleport);
    assert(classify(2,"it_stoneplate_int_02")==Tablet);
    assert(classify(2,"it_dragon_egg")==Egg);
    assert(classify(2,"it_potion_mcmax",16,true)==BoostPotion);
    assert(classify(2,"it_apple",19)==Food && classify(2,"arrow",4)==Ammo);
    assert(classify(3,"test",64)==Bookstand && classify(3,"test",102)==Boulder);
    Marker herb{{},RarePlant};
    assert(herb.onPage(Plant) && herb.onPage(Important) && herb.onPage(AllItems));
    herb.category=Plant;
    assert(!herb.onPage(Important) && herb.onPage(Plant));
    herb.category=Ring;
    herb.bonus=true;
    assert(herb.onPage(Important) && herb.onPage(Bonuses) && herb.onPage(Ring));
    assert(iconAlpha(70,0,35)==178 && iconAlpha(70,35,35)==98);
    assert(iconAlpha(70,5,35)>iconAlpha(70,25,35));
    locator::Toggle toggle;
    assert(toggle.poll(true,true) && !toggle.poll(true,true) && toggle.active);
    if (argc==3 && !strcmp(argv[1],"--offline")) {
        iconPlacement();
        smallWorldDescriptor();
        offlineShutdown();
        auto game=fs::path(argv[2]).parent_path().parent_path()/L"Adanos"/L"adanos.exe";
        auto engine=inspectEngine(game);
        printf("Offline EXE %s, %s, SHA256 %s\n",resourceVersion(game).c_str(),engine.status(),engine.hash.c_str());
        offlineTests(argv[2]);
    }
    puts("Tests OK");
    return 0;
}
