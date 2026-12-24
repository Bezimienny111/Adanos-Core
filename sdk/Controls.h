#pragma once

#include <windows.h>
#include "Scenery.h"
#include "FpsSettings.h"
#include <array>
#include <bit>
#include <optional>
#include <string>

namespace adanos {

struct Style {
    const wchar_t* name;
    COLORREF color;
    const wchar_t* glyph;
};

inline constexpr Style styles[Count]{
    {L"Pozostałe przedmioty",RGB(95,236,255),L"◆"},
    {L"Rośliny",RGB(141,250,104),L"♣"},
    {L"Złoto",RGB(255,215,59),L"●"},
    {L"Broń biała i kostury",RGB(255,170,97),L"⚔"},
    {L"Mikstury",RGB(247,123,245),L"⚗"},
    {L"Rośliny specjalne",RGB(193,243,57),L"♣"},
    {L"Mikstury z premią",RGB(255,116,188),L"⚗"},
    {L"Tablice wiedzy",RGB(246,230,166),L"▤"},
    {L"Kamienie teleportacyjne",RGB(112,187,255),L"◈"},
    {L"Smocze jaja",RGB(250,154,124),L"◉"},
    {L"Broń dystansowa",RGB(255,199,119),L"➶"},
    {L"Amunicja",RGB(226,192,148),L"➤"},
    {L"Pancerze",RGB(171,218,250),L"♜"},
    {L"Tarcze",RGB(128,182,235),L"◒"},
    {L"Hełmy",RGB(166,192,228),L"♞"},
    {L"Pierścienie",RGB(244,212,117),L"○"},
    {L"Amulety",RGB(166,227,234),L"◇"},
    {L"Zwoje",RGB(205,178,255),L"✧"},
    {L"Dokumenty i przepisy",RGB(221,207,180),L"▥"},
    {L"Żywność",RGB(231,155,122),L"●"},
    {L"Trofea",RGB(209,170,134),L"♠"},
    {L"Pulpity",RGB(159,231,236),L"▤"},
    {L"Kamienne koła",RGB(172,183,195),L"◎"},
    {L"Bogate kufry",RGB(255,146,69),L"♦"},
    {L"Ciężkie skrzynie",RGB(255,205,51),L"⚔"},
    {L"Stare skrzynie",RGB(205,147,255),L"✦"},
    {L"Kufry z zamkiem I",RGB(128,235,172),L"Ⅰ"},
    {L"Kufry z zamkiem II",RGB(246,214,99),L"Ⅱ"},
    {L"Kufry z zamkiem III",RGB(255,117,100),L"Ⅲ"},
    {L"Kufry na klucz",RGB(233,163,255),L"⚿"},
    {L"Pozostałe kufry",RGB(118,213,243),L"▣"},
    {L"Obiekty interaktywne",RGB(190,196,230),L"⚙"},
    {L"Neutralni i nierozpoznani",RGB(167,203,255),L"♟"},
    {L"Przyjaźni",RGB(128,246,139),L"♟"},
    {L"Drużyna bohatera",RGB(65,242,224),L"★"},
    {L"Nieprzychylni",RGB(255,178,65),L"♟"},
    {L"Wrogowie",RGB(255,84,75),L"⚔"},
    {L"Ciała",RGB(198,198,198),L"☠"}
};

enum Setting { Range, Size, Opacity, Images, ItemFrame, AboveItem, CameraSync, Distance, Status,
               Buildings, Hero, Characters, Empty, EmptyChests, UsedWheels, NpcFrame, EnemyCenter, Filters,
               Acceleration=Filters+int(Count), Rate, Shortcut, ShowFPS, ShowRAM, ShowVRAM, ShowCPU, ShowGPU, MapShortcut };
inline bool isShortcut(int i) { return i==Shortcut || i==MapShortcut; }
inline bool allowedMapKey(unsigned code) {
    if (code==VK_F7) return true;
    const auto key=code&255;
    // Keep map navigation and settings keys available while the map is open.
    return allowedShortcut(code) && key!=VK_RETURN && key!=VK_OEM_4 && key!=VK_OEM_6 &&
           key!=VK_OEM_PLUS && key!=VK_OEM_MINUS;
}
// Optional FPS extension. Only the Core HUD thread reads and writes this mask.
inline unsigned* metricFlags=nullptr;
inline unsigned metricBit(int setting) { return 1u<<(setting-ShowRAM); }
struct Row {
    const wchar_t* key;
    const wchar_t* label;
    unsigned initial, low=0, high=1, step=1;
    const wchar_t* inherit=nullptr;
};
inline constexpr Row rows[]{
    {L"SearchDistance",L"Zasięg",3500,100,10000,100},
    {L"IconSize",L"Rozmiar ikon",24,10,40},
    {L"IconOpacity",L"Krycie ikon",70,10,100,5},
    {L"GameIcons",L"Ikony ekwipunku G3",1},
    {L"ItemFrame",L"Ramka przedmiotów",1,0,2},
    {L"AboveItem",L"Ikony przedmiotów",1},
    {L"CameraSync",L"Odświeżanie ikon",1},
    {L"ShowDistance",L"Odległość przy ikonie",0},
    {L"ShowStatus",L"Licznik w rogu",1},
    {L"Buildings",L"Zasłanianie przez budynki",1},
    {L"Hero",L"Zasłanianie przez bohatera",1},
    {L"Characters",L"Zasłanianie przez NPC",1},
    {L"HideEmptyBodies",L"Ukryj opróżnione ciała",1},
    {L"HideEmptyChests",L"Ukryj puste skrzynie",1},
    {L"HideUsedWheels",L"Ukryj użyte koła",1},
    {L"NpcFrame",L"Ramki wrogów i sojuszników",1},
    {L"EnemyCenter",L"Ikony przeciwników",1},
    {L"Items",styles[Item].name,1},
    {L"Plants",styles[Plant].name,1},
    {L"Gold",styles[Gold].name,1},
    {L"Weapons",styles[Weapon].name,1},
    {L"Potions",styles[Potion].name,1},
    {L"RarePlants",styles[RarePlant].name,1,0,1,1,L"Plants"},
    {L"BonusPotions",styles[BoostPotion].name,1,0,1,1,L"Potions"},
    {L"Tablets",styles[Tablet].name,1,0,1,1,L"Items"},
    {L"Teleports",styles[Teleport].name,1,0,1,1,L"Items"},
    {L"DragonEggs",styles[Egg].name,1,0,1,1,L"Items"},
    {L"RangedWeapons",styles[Ranged].name,1,0,1,1,L"Weapons"},
    {L"Ammunition",styles[Ammo].name,1,0,1,1,L"Weapons"},
    {L"Armor",styles[Armor].name,1,0,1,1,L"Items"},
    {L"Shields",styles[Shield].name,1,0,1,1,L"Weapons"},
    {L"Helmets",styles[Helmet].name,1,0,1,1,L"Items"},
    {L"Rings",styles[Ring].name,1,0,1,1,L"Items"},
    {L"Amulets",styles[Amulet].name,1,0,1,1,L"Items"},
    {L"Scrolls",styles[Scroll].name,1,0,1,1,L"Items"},
    {L"Documents",styles[Document].name,1,0,1,1,L"Items"},
    {L"Food",styles[Food].name,1,0,1,1,L"Items"},
    {L"Trophies",styles[Trophy].name,1,0,1,1,L"Items"},
    {L"Bookstands",styles[Bookstand].name,0,0,1,1,L"Interactive"},
    {L"StoneWheels",styles[Boulder].name,0,0,1,1,L"Interactive"},
    {L"RichChests",styles[RichChest].name,1,0,1,1,L"Chests"},
    {L"HeavyChests",styles[HeavyChest].name,1,0,1,1,L"Chests"},
    {L"OldChests",styles[OldChest].name,1,0,1,1,L"Chests"},
    {L"LockI",styles[LockI].name,1,0,1,1,L"Chests"},
    {L"LockII",styles[LockII].name,1,0,1,1,L"Chests"},
    {L"LockIII",styles[LockIII].name,1,0,1,1,L"Chests"},
    {L"KeyChests",styles[KeyChest].name,1,0,1,1,L"Chests"},
    {L"Chests",styles[Chest].name,1},
    {L"Interactive",styles[Interactive].name,0},
    {L"NPCs",styles[Npc].name,1},
    {L"Friendly",styles[Friendly].name,1,0,1,1,L"NPCs"},
    {L"Companions",styles[Companion].name,1,0,1,1,L"NPCs"},
    {L"Unfriendly",styles[Unfriendly].name,1,0,1,1,L"NPCs"},
    {L"Hostile",styles[Hostile].name,1,0,1,1,L"NPCs"},
    {L"Corpses",styles[Corpse].name,1},
    {L"",L"Przyspieszenie gry",0},
    {L"RateTenths",L"Mnożnik",15,11,20},
    {L"Shortcut",L"Skrót przełączania",defaultShortcut,0,0x7ff},
    {L"ShowFPS",L"Licznik FPS",1},
    {L"ShowRAM",L"Pamięć RAM",0},
    {L"ShowVRAM",L"Pamięć dedykowana GPU",0},
    {L"ShowCPU",L"Obciążenie CPU",0},
    {L"ShowGPU",L"Obciążenie GPU",0},
    {L"MapShortcut",L"Skrót otwierania mapy",VK_F7,0,0x7ff}
};
static_assert(std::size(rows)==MapShortcut+1);
inline const wchar_t* section(int i) {
    if (i==MapShortcut) return L"Main";
    if (i>=ShowRAM) return L"Metrics";
    if (i>=Acceleration) return L"Time";
    return i>=Filters ? L"Filter" : i>=Buildings ? L"Visibility" : L"Main";
}

struct Options {
    std::wstring path;
    std::wstring timePath,fpsPath;
    unsigned values[Acceleration]{};
    FpsSettings* fps=nullptr;
    bool saveFailed=false;
    unsigned mapKey=VK_F7;

    explicit Options(const wchar_t* ini,const Options* fallback=nullptr):path(ini),timePath(ini),fpsPath(ini) {
        auto code=GetPrivateProfileIntW(section(MapShortcut),rows[MapShortcut].key,VK_F7,ini);
        if (allowedMapKey(code)) mapKey=code;
        for (int i=0;i<Acceleration;++i) {
            const auto& row=rows[i];
            unsigned initial=fallback ? fallback->values[i] : row.initial;
            if (!fallback && row.inherit) initial=GetPrivateProfileIntW(L"Filter",row.inherit,initial,ini);
            unsigned v=GetPrivateProfileIntW(section(i),row.key,initial,ini);
            values[i]=std::clamp(v,row.low,row.high);
        }
    }

    void loadMetrics() const {
        if (!metricFlags) return;
        *metricFlags=0;
        for (int i=ShowRAM;i<=ShowGPU;++i)
            if (GetPrivateProfileIntW(section(i),rows[i].key,0,fpsPath.c_str())) *metricFlags|=metricBit(i);
    }
    std::atomic<unsigned>& fpsValue(int i) const {
        if (i==Acceleration) return fps->active;
        if (i==Rate) return fps->rate;
        if (i==Shortcut) return fps->shortcut;
        return fps->visible;
    }
    unsigned operator[](int i) const {
        if (i==MapShortcut) return mapKey;
        if (i<Acceleration) return values[i];
        if (i>=ShowRAM) return metricFlags && (*metricFlags&metricBit(i));
        return fps ? fpsValue(i).load() : rows[i].initial;
    }
    bool framed(Category kind) const {
        if (kind==Friendly || kind==Companion || kind==Hostile) return values[NpcFrame]!=0;
        return isLoose(kind) && (values[ItemFrame]==2 || (values[ItemFrame]==1 && isPlant(kind)));
    }
    void change(int i,unsigned value) {
        if (i==MapShortcut && !allowedMapKey(value)) return;
        if (i>=Acceleration && i!=MapShortcut && !fps) return;
        if (i==Shortcut && !allowedShortcut(value)) return;
        const auto& row=rows[i];
        value=std::clamp(value,row.low,row.high);
        if (i<Acceleration) values[i]=value;
        else if (i==MapShortcut) mapKey=value;
        else if (i>=ShowRAM) {
            if (!metricFlags) return;
            if (value) *metricFlags|=metricBit(i);
            else *metricFlags&=~metricBit(i);
        } else fpsValue(i)=value;
        const auto& file=(i<Acceleration || i==MapShortcut) ? path : i>=ShowFPS ? fpsPath : timePath;
        if (i!=Acceleration)
            saveFailed=!WritePrivateProfileStringW(section(i),row.key,std::to_wstring(value).c_str(),file.c_str());
    }
    void adjust(int i,int direction) {
        if (isShortcut(i)) return;
        change(i,unsigned(std::max(0,int((*this)[i])+direction*int(rows[i].step))));
    }
    std::wstring valueText(int i) const {
        if (isShortcut(i)) return shortcutText((*this)[i]);
        if (i==Rate) return rateText((*this)[i]);
        if (i==Range) return std::to_wstring(values[i]/100)+L" m";
        if (i==Size) return std::to_wstring(values[i])+L" px";
        if (i==Opacity) return std::to_wstring(values[i])+L"%";
        if (i==ItemFrame) return values[i]==2 ? L"Wszystkie" : values[i] ? L"Rośliny" : L"Wył.";
        if (i==AboveItem) return values[i] ? L"Nad" : L"Na obiekcie";
        if (i==EnemyCenter) return values[i] ? L"Tułów" : L"Nad głową";
        if (i==CameraSync) return values[i] ? L"Kamera" : L"Monitor";
        return (*this)[i] ? L"Tak" : L"Nie";
    }
};

enum class Panel { None, Settings, Map };

struct Pages {
    int start{},end{},page{},pages=1,capacity{};
    void layout(int first,int limit,int current,int maxRows) {
        capacity=std::max(1,maxRows);
        pages=(limit-first+capacity-1)/capacity;
        capacity=(limit-first+pages-1)/pages;
        page=(std::clamp(current,first,limit-1)-first)/capacity;
        start=first+page*capacity;
        end=std::min(start+capacity,limit);
    }
    int turn(int first,int direction) const {
        return first+((page+direction+pages)%pages)*capacity;
    }
    int arrow(int x,int y) const {
        if (pages==1 || y<0 || y>=28) return 0;
        return x>=0 && x<28 ? -1 : x>=82 && x<110 ? 1 : 0;
    }
};

enum Plugin { LocatorTab, MapTab, TimeTab, FpsTab, TabCount };
inline constexpr const wchar_t* pluginNames[]{L"VobLocator",L"ItemMapa",L"Czas",L"FPS"};
inline constexpr int mapOptions[]{Images,Size,EmptyChests,UsedWheels,MapShortcut};

struct SettingsLayout : Pages {
    static constexpr int x=24, width=468, minus=x+272, plus=x+422, button=32;
    static constexpr int arrows=x+252;
    unsigned tabs;
    int tabWidth;
    int tabLeft(int id) const {
        return x+9+tabWidth*std::popcount(tabs&((1u<<id)-1));
    }
    int gap,y,height,screenHeight;
    Plugin tab;
    int count() const {
        if (tab==FpsTab) return metricFlags ? ShowGPU-ShowFPS+1 : 1;
        if (tab==TimeTab) return ShowFPS-Acceleration;
        if (tab==MapTab) return int(std::size(mapOptions));
        return Acceleration;
    }
    int option(int slot) const {
        if (tab==FpsTab) return ShowFPS+slot;
        if (tab==TimeTab) return Acceleration+slot;
        return tab==MapTab ? mapOptions[slot] : slot;
    }
    explicit SettingsLayout(int screen=900,int selected=0,Plugin group=LocatorTab,
                            unsigned mask=(1u<<TabCount)-1)
        :tabs(mask),tabWidth((width-18)/std::max(1,std::popcount(mask))),screenHeight(screen),tab(group) {
        int space=std::min(900,screen)-190;
        layout(0,count(),selected,std::max(1,space/24));
        gap=std::clamp(space/capacity,20,30);
        height=gap*capacity+172;
        y=std::max(6,(screen-900)/2);
    }
    int top(int i) const { return y+108+(i-start)*gap; }
    int tabAt(int px,int py) const {
        if (py<y+48 || py>=y+80) return -1;
        for (int id=0;id<TabCount;++id) {
            if (!(tabs&(1u<<id))) continue;
            int left=tabLeft(id);
            if (px>=left && px<left+tabWidth) return id;
        }
        return -1;
    }
    int rowAt(int px,int py) const {
        if (px<x+10 || px>=x+width-10 || py<top(start) || py>=top(end)) return -1;
        return start+(py-top(start))/gap;
    }
    bool closeAt(int px,int py) const {
        return px>=plus && px<plus+button && py>=y+10 && py<y+42;
    }
};

struct MapLayout : Pages {
    int x{},y{},size{},legend{},gap{};
    MapPoint hero{};

    MapLayout()=default;
    MapLayout(int width,int height,MapPoint player,int filter=Important):hero(player) {
        size=std::min(width-314,height-76);
        x=(width-size-268)/2;
        y=(height-size)/2;
        legend=x+size+20;
        int space=size-140;
        layout(Important,Interactive,filter,space/22);
        gap=std::clamp(space/std::min(capacity,Interactive-Important),21,32);
    }
    bool inside(int px,int py) const {
        return size>=300 && px>=x && px<x+size && py>=y && py<y+size;
    }
    int row(int category) const { return y+88+(category-start)*gap; }
    int categoryAt(int px,int py) const {
        if (size<300 || px<legend || px>=legend+246 || py<row(start) || py>=row(end)) return Important-1;
        return start+(py-row(start))/gap;
    }
};

struct Waypoint {
    Vec3 point{};
    std::wstring name;
    bool object=false;
    float distance(Vec3 from) const {
        return std::hypot(point.x-from.x,point.z-from.z);
    }
};

struct Controls {
    Panel panel{};
    std::optional<Waypoint> target;
    std::optional<POINT> request;
    Vec3 heading{};
    bool showMarkers=true;
    bool paused=false;
    const wchar_t* pauseLabel() const {
        return paused ? L"Pauza" : L"Brak potwierdzenia pauzy";
    }
    int selected=0, zoom=1, filter=Important;
    float panX=0,panY=0;
    MapLayout map;
    SettingsLayout settings;
    Plugin tab=LocatorTab;
    bool binding=false,conflict=false,escapeHeld=false;
    unsigned available=(1u<<TabCount)-1;
    Options* mapOptionsFile=nullptr;
    Options& current(Options& base) const {
        return tab==MapTab && mapOptionsFile ? *mapOptionsFile : base;
    }
    bool installed(Plugin group) const { return (available & (1u<<group))!=0; }
    void nextTab(int direction) {
        for (int i=1;i<=TabCount;++i) {
            auto group=Plugin((tab+TabCount+i*direction)%TabCount);
            if (installed(group)) {
                selectTab(group);
                break;
            }
        }
    }
    void selectTab(Plugin group) {
        if (!installed(group)) return;
        tab=group;
        settings=SettingsLayout(settings.screenHeight,0,tab,available);
        selected=wheel=0;
        wheelRow=-1;
        binding=conflict=false;
    }
    void closePanel() {
        binding=conflict=escapeHeld=false;
        panel=Panel::None;
        request.reset();
        dragging=false;
    }
    void releaseEscape() {
        escapeHeld=false;
        if (binding) binding=conflict=false;
        else closePanel();
    }
    bool pollEscape(bool playing,bool keyDown) {
        if (!playing || panel==Panel::None) {
            escapeHeld=false;
            return false;
        }
        if (escapeHeld && !keyDown) {
            releaseEscape();
            return true;
        }
        escapeHeld=keyDown;
        return false;
    }
    void bindKey(Options& options,unsigned code) {
        if (!binding) return;
        const bool mapBinding=tab==MapTab;
        conflict=mapBinding ? !allowedMapKey(code) || (installed(TimeTab) && code==options[Shortcut])
                            : !allowedShortcut(code) || (installed(MapTab) && code==mapKey(options));
        if (conflict) return;
        current(options).change(mapBinding ? MapShortcut : Shortcut,code);
        held[code&255]=true;
        binding=false;
    }
    int mouseX=-1,mouseY=-1,wheel=0;
    int wheelRow=-1;
    bool dragging=false;
    bool held[256]{};

    void chooseTarget(int x,int y) {
        if (panel==Panel::Map && map.inside(x,y) && !dragging) request=POINT{x,y};
    }
    void clearTarget() {
        request.reset();
        target.reset();
    }

    void settingsClick(Options& base,int x,int y) {
        auto& options=current(base);
        binding=conflict=false;
        int group=settings.tabAt(x,y);
        if (group>=0) {
            selectTab(Plugin(group));
            return;
        }
        if (int side=settings.arrow(x-settings.arrows,y-settings.y-12)) {
            selected=settings.turn(0,side);
            return;
        }
        if (settings.closeAt(x,y)) {
            closePanel();
            return;
        }
        int slot=settings.rowAt(x,y);
        if (slot<0 || (tab==TimeTab && !options.fps)) return;
        selected=slot;
        int i=settings.option(slot);
        if (isShortcut(i)) {
            binding=true;
            return;
        }
        if (x>=settings.plus && x<settings.plus+settings.button) options.adjust(i,1);
        else if (x>=settings.minus && x<settings.minus+settings.button) options.adjust(i,-1);
        else if (rows[i].high<=2) options.adjust(i,options[i]==rows[i].high ? -int(rows[i].high) : 1);
    }
    void settingsWheel(Options& base,int x,int y,int delta) {
        auto& options=current(base);
        int i=settings.rowAt(x,y);
        if (binding || (tab==TimeTab && !options.fps)) return;
        if (i!=wheelRow) wheel=0;
        wheelRow=i;
        if (i<0) return;
        selected=i;
        wheel+=delta;
        int ticks=wheel/WHEEL_DELTA;
        wheel%=WHEEL_DELTA;
        if (ticks) options.adjust(settings.option(i),ticks);
    }
    MapPoint center() const {
        float margin=.5f/zoom;
        return {std::clamp(map.hero.u+panX,margin,1-margin),
                std::clamp(map.hero.v+panY,margin,1-margin)};
    }
    void setCenter(float u,float v) {
        float margin=.5f/zoom;
        panX=std::clamp(u,margin,1-margin)-map.hero.u;
        panY=std::clamp(v,margin,1-margin)-map.hero.v;
    }
    void mouseMove(int x,int y) {
        if (dragging && map.size>=300) {
            auto p=center();
            setCenter(p.u+float(mouseX-x)/(map.size*zoom),p.v+float(mouseY-y)/(map.size*zoom));
        }
        mouseX=x;
        mouseY=y;
    }
    void mouseDown(int x,int y) {
        mouseX=x;
        mouseY=y;
        dragging=map.inside(x,y);
        int category=map.categoryAt(x,y);
        if (category>=Important) filter=category;
        else if (int side=map.arrow(x-map.legend-134,y-map.y-5)) filter=map.turn(Important,side);
    }
    void mouseWheel(int x,int y,int delta) {
        bool legend=map.categoryAt(x,y)>=Important;
        if (!legend && !map.inside(x,y)) return;
        wheel+=delta;
        while (std::abs(wheel)>=WHEEL_DELTA) {
            int direction=wheel>0 ? 1 : -1;
            wheel-=direction*WHEEL_DELTA;
            if (legend) {
                mapStep(-direction,0,false,false);
                continue;
            }
            int next=std::clamp(direction>0 ? zoom*2 : zoom/2,1,64);
            if (next==zoom) continue;
            // Preserve the world point under the pointer, even near a map edge.
            float scale=1.f/zoom-1.f/next;
            auto p=center();
            zoom=next;
            setCenter(p.u+(float(x-map.x)/map.size-.5f)*scale,p.v+(float(y-map.y)/map.size-.5f)*scale);
        }
    }
    bool pressed(int key,bool playing) {
        bool down=(GetAsyncKeyState(key)&0x8000)!=0;
        bool edge=down && !held[key];
        held[key]=down;
        return playing && edge;
    }
    void mapStep(int side,int step,bool shift,bool ctrl) {
        if (step) {
            zoom=std::clamp(step>0 ? zoom*2 : zoom/2,1,64);
            panX=panY=0;
        }
        if (!side) return;
        if (shift || ctrl) {
            float delta=side*.25f/zoom;
            auto p=center();
            setCenter(p.u+(shift ? delta : 0),p.v+(shift ? 0 : delta));
        } else {
            constexpr int count=Interactive-Important;
            filter=Important+(filter-Important+side+count)%count;
        }
    }
    unsigned mapKey(const Options& options) const {
        const auto code=mapOptionsFile ? mapOptionsFile->mapKey : options.mapKey;
        return installed(TimeTab) && code==options[Shortcut] ? VK_F7 : code;
    }
    bool toggleMap(unsigned code,bool edge,unsigned mods) {
        if (!edge || !installed(MapTab) || (code&~255u)!=mods) return false;
        panel=panel==Panel::Map ? Panel::None : Panel::Map;
        dragging=false;
        request.reset();
        return true;
    }
    bool poll(Options& options,bool playing,bool shift,bool ctrl) {
        Panel before=panel;
        if (pollEscape(playing,(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0)) return true;
        if (binding) return false;
        if (pressed(VK_F6,playing)) panel=panel==Panel::Settings ? Panel::None : Panel::Settings;
        if (installed(MapTab)) {
            const unsigned code=mapKey(options);
            if (toggleMap(code,pressed(code&255,playing),modifiers(ctrl,shift,GetAsyncKeyState(VK_MENU)<0)))
                return true;
        }
        if (panel!=Panel::Map) request.reset();
        bool clear=pressed(VK_DELETE,playing && panel!=Panel::Settings) && (target || request);
        if (clear) clearTarget();
        int side=int(pressed(VK_OEM_6,playing))-int(pressed(VK_OEM_4,playing));
        int step=int(pressed(VK_OEM_PLUS,playing))-int(pressed(VK_OEM_MINUS,playing));
        if (panel==Panel::Settings) {
            if (pressed(VK_TAB,playing)) {
                nextTab(shift ? -1 : 1);
                return true;
            }
            int n=settings.count();
            selected=(selected+side+n)%n;
            int i=settings.option(selected);
            if (pressed(VK_RETURN,playing) && (i==MapShortcut || (i==Shortcut && options.fps))) {
                binding=true;
                conflict=false;
                return true;
            }
            if (step) current(options).adjust(i,step);
        } else if (panel==Panel::Map) mapStep(side,step,shift,ctrl);
        return clear || panel!=before || (panel!=Panel::None && (side || step));
    }
};
} // namespace adanos
