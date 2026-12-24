#include "Runtime.h"
#include "../Adanos-TimeMultiplier/TimeMultiplier.h"
#include "../Adanos-ItemMap/ItemMap.h"
#include "../Adanos-VobLocator/VobLocator.h"
#include "../Adanos-FPS/FpsMeter.h"
#include <cassert>
#include <chrono>
#include <cstdio>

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
    state[153]=1;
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
    std::array<uint8_t,0xc28> interaction{};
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
    assert(reader.people[0].empty);
    set(0x37b0,uintptr_t(0));
    reader.refreshActors(1200);
    assert(!reader.people[0].empty);
    state[153]=0;
    pose.hasRagdoll=0;
    pose.height=1.8f;
    reader.refreshActors(1300);
    assert(reader.people[0].category==Npc && reader.blockers.size()==1);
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
    state[153]=1;
    reader.refreshActors(1460);
    assert(reader.people[0].category==Corpse);
    puts("NPC attitudes, party membership and death priority OK");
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
        for (Plugin group:{LocatorTab,MapTab,TimeTab,FpsTab}) {
            int count=SettingsLayout(height,0,group).count();
            for (int i=0;i<count;++i) {
                SettingsLayout layout(height,i,group);
                assert(layout.top(layout.end)<=height-48 && layout.rowAt(56,layout.top(i)+4)==i);
                assert(layout.option(i)>=0 && layout.option(i)<=MapShortcut);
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
    Hud hud(scene,gui,ui,modules.features);
    ui.panel=Panel::Map;
    assert(hud.draw(mock,world,opts,&camera));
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
    assert(layout.pages>1);
    click(layout.arrows+94,layout.y+20);
    assert(hud.draw(mock,world,opts,nullptr) && layout.page==1);
    click(layout.arrows+4,layout.y+20);
    assert(hud.draw(mock,world,opts,nullptr) && layout.page==0);
    auto tab=[&](Plugin page) {
        click(layout.x+20+int(page)*layout.tabWidth,layout.y+56);
        assert(hud.draw(mock,world,opts,nullptr) && ui.tab==page);
    };
    Options mapIni(fs::absolute(L"ItemMap.ini").c_str());
    ui.mapOptionsFile=&mapIni;
    tab(MapTab);
    auto previousSize=opts[Size];
    mapIni.change(Size,24);
    click(layout.plus+4,layout.top(1)+4);
    assert(opts[Size]==previousSize && mapIni[Size]==25 && Options(mapIni.path.c_str())[Size]==25);
    assert(layout.option(1)==Size && layout.option(3)==UsedWheels && layout.option(4)==MapShortcut);
    mapIni.change(MapShortcut,VK_F7);
    click(sx,layout.top(4)+4);
    assert(ui.binding);
    ui.bindKey(opts,VK_F6);
    assert(ui.binding && ui.conflict && ui.mapKey(opts)==VK_F7);
    constexpr unsigned mapCode=ctrlKey|'M';
    ui.bindKey(opts,mapCode);
    assert(!ui.binding && ui.mapKey(opts)==mapCode && Options(mapIni.path.c_str())[MapShortcut]==mapCode);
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
    ui.showMarkers=false;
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
    hud.hide();
    DestroyWindow(mock);
    puts("Offline mouse messages, camera interruption and passive overlay restored OK");
}

static void offlineTests(const char* gui) {
    assert(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token{};
    assert(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok);
    {
        Scenery scene;
        assert(scene.load(fs::path(gui).parent_path().parent_path()/L"Adanos"/L"VobLocator.dat"));
        if (!scene.terrain.empty()) {
            auto y=scene.ground({-2.915f,0,-2.043f});
            assert(y && std::abs(*y+1.88f)<.2f);
            assert(!scene.ground({9000,0,9000}));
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
        if (!scene.traits.empty()) {
            assert(scene.traits.at("it_apple").use==19 && !scene.traits.at("it_apple").bonus);
            assert(scene.aliases.at("@afb494ac7a569f40b12c6aebf0a0d2d6")=="it_potion_health");
            if (scene.traits.contains("it_apm_counter")) assert(scene.traits.at("it_apm_counter").use!=19);
        }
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
        assert(opts.framed(Weapon) && !opts.framed(Chest) && !opts.framed(Npc));
        opts.values[ItemFrame]=0;
        assert(!opts.framed(Plant));
        opts.values[NpcFrame]=1;
        assert(opts.framed(Hostile) && opts.framed(Friendly) && opts.framed(Companion));
        assert(!opts.framed(Corpse) && !opts.framed(Npc) && !opts.framed(Unfriendly));
        opts.values[NpcFrame]=0;
        assert(!opts.framed(Hostile) && !opts.framed(Friendly) && !opts.framed(Companion));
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
        assert(std::wstring_view(offscreenDirection(camera,{0,0,-90}))==L"Za Tobą");
        assert(std::wstring_view(offscreenDirection(camera,{-80,0,90}))==L"W lewo");
        auto tilted=camera;
        tilted.m[7]=.8f;
        tilted.m[11]=.6f;
        assert(std::wstring_view(offscreenDirection(tilted,{80,40,90}))==L"W prawo");
        mapWindow(scene,gui,world,camera,opts);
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
        unsigned hits=0;
        for (const auto& building:scene.buildings) {
            auto a=building.low, b=building.high;
            if (building.blocks(a,b,std::sqrt((b-a).squared()),scene.grids[building.grid])) ++hits;
        }
        printf("Building diagonals blocked %u / %zu\n",hits,scene.buildings.size());
        assert(hits>scene.buildings.size()/2);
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

static int checkCamera(DWORD pid) {
    HANDLE process=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid);
    if (!process) return 1;
    wchar_t file[MAX_PATH];
    DWORD length=MAX_PATH;
    int result=1;
    if (QueryFullProcessImageNameW(process,0,file,&length) &&
        !_wcsicmp(fs::path(file).filename().c_str(),L"adanos.exe") && inspectEngine(file).supported()) {
        Reader reader(process);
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
