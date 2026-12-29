// SPDX-License-Identifier: MPL-2.0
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
    Localized name;
    COLORREF color;
    const wchar_t* glyph;
};

inline constexpr Style styles[Count]{
    {{L"Pozostałe przedmioty",L"Other items"},RGB(95,236,255),L"◆"},
    {{L"Rośliny",L"Plants"},RGB(141,250,104),L"♣"},
    {{L"Złoto",L"Gold"},RGB(255,215,59),L"●"},
    {{L"Broń biała i kostury",L"Melee weapons and staves"},RGB(255,170,97),L"⚔"},
    {{L"Mikstury",L"Potions"},RGB(247,123,245),L"⚗"},
    {{L"Rośliny specjalne",L"Special plants"},RGB(193,243,57),L"♣"},
    {{L"Mikstury z premią",L"Stat potions"},RGB(255,116,188),L"⚗"},
    {{L"Tablice wiedzy",L"Stone tablets"},RGB(246,230,166),L"▤"},
    {{L"Kamienie teleportacyjne",L"Teleport stones"},RGB(112,187,255),L"◈"},
    {{L"Smocze jaja",L"Dragon eggs"},RGB(250,154,124),L"◉"},
    {{L"Broń dystansowa",L"Ranged weapons"},RGB(255,199,119),L"➶"},
    {{L"Amunicja",L"Ammunition"},RGB(226,192,148),L"➤"},
    {{L"Pancerze",L"Armor"},RGB(171,218,250),L"♜"},
    {{L"Tarcze",L"Shields"},RGB(128,182,235),L"◒"},
    {{L"Hełmy",L"Helmets"},RGB(166,192,228),L"♞"},
    {{L"Pierścienie",L"Rings"},RGB(244,212,117),L"○"},
    {{L"Amulety",L"Amulets"},RGB(166,227,234),L"◇"},
    {{L"Zwoje",L"Scrolls"},RGB(205,178,255),L"✧"},
    {{L"Dokumenty i przepisy",L"Documents and recipes"},RGB(221,207,180),L"▥"},
    {{L"Żywność",L"Food"},RGB(231,155,122),L"●"},
    {{L"Trofea",L"Trophies"},RGB(209,170,134),L"♠"},
    {{L"Pulpity",L"Lecterns"},RGB(159,231,236),L"▤"},
    {{L"Kamienne koła",L"Millstones"},RGB(172,183,195),L"◎"},
    {{L"Bogate kufry",L"Large chests"},RGB(255,146,69),L"♦"},
    {{L"Ciężkie skrzynie",L"Heavy chests"},RGB(255,205,51),L"⚔"},
    {{L"Stare skrzynie",L"Old chests"},RGB(205,147,255),L"✦"},
    {{L"Kufry z zamkiem I",L"Locked chests I"},RGB(128,235,172),L"Ⅰ"},
    {{L"Kufry z zamkiem II",L"Locked chests II"},RGB(246,214,99),L"Ⅱ"},
    {{L"Kufry z zamkiem III",L"Locked chests III"},RGB(255,117,100),L"Ⅲ"},
    {{L"Kufry na klucz",L"Chests requiring a key"},RGB(233,163,255),L"⚿"},
    {{L"Pozostałe kufry",L"Other chests"},RGB(118,213,243),L"▣"},
    {{L"Obiekty interaktywne",L"Interactive objects"},RGB(190,196,230),L"⚙"},
    {{L"Neutralni i nierozpoznani",L"Neutral and unknown"},RGB(167,203,255),L"♟"},
    {{L"Przyjaźni",L"Friendly"},RGB(128,246,139),L"♟"},
    {{L"Drużyna bohatera",L"Party members"},RGB(65,242,224),L"★"},
    {{L"Nieprzychylni",L"Unfriendly"},RGB(255,178,65),L"♟"},
    {{L"Wrogowie",L"Enemies"},RGB(255,84,75),L"⚔"},
    {{L"Ciała",L"Corpses"},RGB(198,198,198),L"☠"}
};

enum Setting { Range, Size, Opacity, Images, ItemFrame, AboveItem, CameraSync, Distance, Status,
               Buildings, Hero, Characters, Empty, EmptyChests, UsedWheels, NpcFrame, EnemyCenter, Filters,
               Acceleration=Filters+int(Count), Rate, Shortcut, ShowFPS, ShowRAM, ShowVRAM, ShowCPU, ShowGPU, MapShortcut,
               XpEnabled, XpBar, XpLevel, XpPoints, XpNumbers, XpCustom, XpX, XpY, XpLength, XpMode, XpReset,
               UiEnabled, UiHealth, UiEndurance, UiMana, UiStacked,
               LootActive, LootToggle, LootOnce, LootRight, LootRange, LootItems, LootPlants,
               LootBodies, LootCaution, LootHands, LootCombat, LootTransform, LootStatus, GoldenTrail, UiFocus, FrameStyle,
               MapIconSize, TrailSize, TrailLength, QuestEnabled, QuestShortcut, QuestAll, StatusFrames, LooseItemStyle };
inline bool isShortcut(int i) { return i==Shortcut || i==MapShortcut || i==QuestShortcut || i==LootToggle || i==LootOnce; }
inline bool allowedMapKey(unsigned code) {
    if (code==VK_F7) return true;
    const auto key=code&255;
    // Keep map navigation and settings keys available while the map is open.
    return allowedShortcut(code) && key!=VK_RETURN && key!=VK_OEM_4 && key!=VK_OEM_6 &&
           key!=VK_OEM_PLUS && key!=VK_OEM_MINUS;
}
// Optional FPS extension. Only the Core HUD thread reads and writes this mask.
inline unsigned* metricFlags=nullptr;
// Populated only when the UIUtilities extension is loaded. Preserve API 1 row indices.
inline std::optional<unsigned> focusMode;
inline unsigned* frameStyle=nullptr;
// Optional VobLocator extension. All mesh storage belongs to Core's HUD worker.
struct OutlineMesh {
    struct Vertex { Vec3 point; float u,v; };
    struct Mask { unsigned width,height; std::vector<uint8_t> alpha; };
    struct Part { std::vector<Vertex> vertices; std::vector<uint32_t> indices; const Mask* mask{}; };
    std::vector<Part> parts;
};
struct ItemOutlinesV1 {
    unsigned enabled{};
    void* source{};
    const OutlineMesh* (*lookup)(void*,const char*,bool){};
};
inline ItemOutlinesV1* itemOutlines=nullptr;
// Optional ExperienceBar exports keep the API 1 Options layout unchanged.
inline unsigned* xpLength=nullptr;
inline unsigned* xpMode=nullptr;
inline unsigned metricBit(int setting) { return 1u<<(setting-ShowRAM); }
struct Row {
    const wchar_t* key;
    Localized label;
    unsigned initial, low=0, high=1, step=1;
    const wchar_t* inherit=nullptr;
};
inline constexpr Row rows[]{
    {L"SearchDistance",{L"Zasięg",L"Range"},3500,100,10000,100},
    {L"IconSize",{L"Rozmiar ikon",L"Icon size"},24,10,40},
    {L"IconOpacity",{L"Krycie ikon",L"Icon opacity"},70,10,100,5},
    {L"GameIcons",{L"Ikony ekwipunku G3",L"G3 inventory icons"},1},
    {L"ItemFrame",{L"Ramka przedmiotów",L"Item frames"},1,0,2},
    {L"AboveItem",{L"Ikony przedmiotów",L"Item icon position"},1},
    {L"CameraSync",{L"Odświeżanie ikon",L"Icon refresh"},1},
    {L"ShowDistance",{L"Odległość przy ikonie",L"Distance next to icons"},0},
    {L"ShowStatus",{L"Licznik w rogu",L"Corner counter"},1},
    {L"Buildings",{L"Zasłanianie przez budynki",L"Buildings block icons"},1},
    {L"Hero",{L"Zasłanianie przez bohatera",L"Hero blocks icons"},1},
    {L"Characters",{L"Zasłanianie przez NPC",L"NPCs block icons"},1},
    {L"HideEmptyBodies",{L"Ukryj opróżnione ciała",L"Hide looted corpses"},1},
    {L"HideEmptyChests",{L"Ukryj puste skrzynie",L"Hide empty chests"},1},
    {L"HideUsedWheels",{L"Ukryj użyte koła",L"Hide used millstones"},1},
    {L"NpcFrame",{L"Ramki żywych NPC",L"Frames for living NPCs"},1},
    {L"EnemyCenter",{L"Ikony przeciwników",L"Enemy icon position"},1},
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
    {L"",{L"Przyspieszenie gry",L"Speed up game"},0},
    {L"RateTenths",{L"Mnożnik",L"Multiplier"},15,11,20},
    {L"Shortcut",{L"Skrót przełączania",L"Toggle hotkey"},defaultShortcut,0,0x7ff},
    {L"ShowFPS",{L"Licznik FPS",L"FPS counter"},1},
    {L"ShowRAM",{L"Pamięć RAM",L"RAM usage"},0},
    {L"ShowVRAM",{L"Pamięć dedykowana GPU",L"Dedicated GPU memory"},0},
    {L"ShowCPU",{L"Obciążenie CPU",L"CPU usage"},0},
    {L"ShowGPU",{L"Obciążenie GPU",L"GPU usage"},0},
    {L"MapShortcut",{L"Skrót otwierania mapy",L"Map hotkey"},VK_F7,0,0x7ff},
    {L"Enabled",{L"Włącz wtyczkę",L"Enable plugin"},1},
    {L"Bar",{L"Pasek doświadczenia",L"Experience bar"},1},
    {L"Level",{L"Poziom bohatera",L"Hero level"},1},
    {L"Points",{L"Punkty nauki (PN)",L"Learning points (LP)"},1},
    {L"Numbers",{L"Doświadczenie (XP x/y)",L"Experience (XP x/y)"},1},
    {L"Custom",{L"Własna pozycja",L"Custom position"},0},
    {L"X",{L"Pozycja X",L"X position"},50,0,100},
    {L"Y",{L"Pozycja Y",L"Y position"},89,0,100},
    {L"LengthPercent",{L"Długość paska",L"Bar length"},100,25,200,5},
    {L"PerLevel",{L"Tryb licznika XP",L"XP counter mode"},0},
    {L"",{L"Przywróć pozycję",L"Reset position"},0},
    {L"Enabled",L"UIUtilities",1},
    {L"Health",{L"Zdrowie (HP)",L"Health (HP)"},1,0,2},
    {L"Endurance",{L"Wytrzymałość",L"Stamina"},1,0,2},
    {L"Mana",L"Mana",1,0,2},
    {L"Stacked",{L"Układ pasków w grze",L"In-game bar layout"},0},
    {L"",{L"AutoQuickLoot • automat",L"AutoQuickLoot • auto mode"},0},
    {L"Toggle",{L"Włącz / wyłącz automat",L"Toggle auto mode"},shiftKey|VK_OEM_1,0,0x7ff},
    {L"Once",{L"Zbierz okolicę raz",L"Loot nearby once"},VK_OEM_1,0,0x7ff},
    {L"AreaOnRightClick",{L"Zbieraj okolicę po PPM",L"Right-click to loot area"},0},
    {L"RadiusDm",{L"Promień",L"Radius"},75,10,200,5},
    {L"Items",{L"Luźne przedmioty",L"Loose items"},1},
    {L"Plants",{L"Rośliny",L"Plants"},1},
    {L"Bodies",{L"Ciała",L"Corpses"},1},
    {L"Caution",{L"Ochrona przed kradzieżą",L"Theft protection"},1,0,2},
    {L"AllowHands",{L"Zbieraj z zajętymi rękami",L"Loot with hands full"},0},
    {L"AllowInCombat",{L"Zbieraj w walce",L"Loot in combat"},0},
    {L"AllowWhenTransformed",{L"Zbieraj po przemianie",L"Loot while transformed"},0},
    {L"ShowStatus",{L"Pokazuj stan na ekranie",L"Show status on screen"},1},
    {L"GoldenTrail",{L"Złoty ślad do celu",L"Golden trail to target"},1},
    {L"NpcHealth",{L"HP wskazanej postaci",L"Target HP"},1},
    {L"FrameStyle",{L"Styl ramek",L"Frame style"},1,0,2},
    {L"IconSize",{L"Rozmiar ikon mapy",L"Map icon size"},24,10,72,2},
    {L"TrailSize",{L"Rozmiar punktów śladu",L"Trail dot size"},100,50,250,10},
    {L"TrailLength",{L"Długość śladu",L"Trail length"},18,6,36,3},
    {L"QuestEnabled",{L"Cel zadania z dziennika",L"Journal quest target"},1},
    {L"QuestShortcut",{L"Skrót celu zadania",L"Quest target hotkey"},shiftKey|'U',0,0x7ff},
    {L"QuestAll",{L"Cele śledzonego zadania",L"Tracked quest targets"},0},
    {L"StatusFrames",{L"Ramki napisów HUD",L"HUD text frames"},1},
    {L"LooseItemStyle",{L"Luźne przedmioty",L"Loose items"},1}
};
static_assert(std::size(rows)==LooseItemStyle+1);
inline std::wstring corePath;
inline bool statusFrames=true;
inline void loadCoreDisplay(const wchar_t* file) {
    corePath=file;
    statusFrames=GetPrivateProfileIntW(L"General",rows[StatusFrames].key,1,file)!=0;
}
// Core-only options. Do not extend the display settings array in the ItemMap DLL.
inline unsigned questEnabled=1, questShortcut=rows[QuestShortcut].initial, questAll=0;
// Borrowed for the duration of a map draw. Older map DLLs only receive the primary waypoint.
struct QuestPinsV1 { const Vec3* points{}; size_t count{}; };
inline QuestPinsV1* questPins=nullptr;

// Optional ItemMap export. Settings are owned by the map DLL and edited on the HUD thread.
struct MapDisplayV1 {
    unsigned values[3]{rows[MapIconSize].initial,rows[TrailSize].initial,rows[TrailLength].initial};
    unsigned& operator[](int i) { return values[i-MapIconSize]; }
    float scale() const { return values[TrailSize-MapIconSize]*.01f; }
};
inline MapDisplayV1* mapDisplay=nullptr;

// Optional extension: no change to the API 1 layout of Options, Frame or Hud.
struct TrailV1 {
    unsigned enabled;
    bool (*update)(const wchar_t* directory,Vec3 from,Vec3 goal);
    void (*clear)(bool release);
};
inline TrailV1* trailConfig=nullptr;

// Separate export so that existing API 1 DLLs keep the same Options and Hud layout.
enum class LootNotice {
    None, Active, Hands, Combat, Transformed, Nearby, Once, Empty, Error,
    Waiting, Snapshot, Busy, Focus, Incapacitated, Objects, Hidden, Refused, Disabled
};
struct LootSettings {
    std::atomic<unsigned> values[LootStatus-LootActive+1]{};
    std::atomic<bool> blocked{true};
    std::atomic<LootNotice> notice{LootNotice::None};
    char ignored[2048]{};
    std::atomic<unsigned>& operator[](int i) { return values[i-LootActive]; }
};
inline LootSettings* lootConfig=nullptr;
inline std::wstring lootPath;

inline void loadLoot(const wchar_t* file) {
    lootPath=file;
    for (int i=LootActive;i<=LootStatus;++i) {
        const auto& row=rows[i];
        unsigned v=i==LootActive ? 0 : GetPrivateProfileIntW(L"Main",row.key,row.initial,file);
        (*lootConfig)[i]=v>=row.low && v<=row.high && (!isShortcut(i) || allowedShortcut(v)) ? v : row.initial;
    }
    wchar_t ignored[2048]{};
    auto n=GetPrivateProfileStringW(L"Main",L"IgnoredItems",L"It_Bradley_SlaveList;",ignored,2048,file);
    if (n>=2047 || !WideCharToMultiByte(CP_UTF8,0,ignored,-1,lootConfig->ignored,2048,nullptr,nullptr))
        lootConfig->notice=LootNotice::Error;
}
inline const wchar_t* section(int i) {
    if (i>=MapShortcut) return L"Main";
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
    // Keep the API 1 prefix intact for existing DLLs.
    std::wstring xpPath;
    unsigned xp[XpLength-XpEnabled]{};
    std::wstring uiPath;
    unsigned uiValues[UiStacked-UiEnabled+1]{};

    void loadUtilities(const wchar_t* file) {
        uiPath=file;
        if (focusMode) *focusMode=GetPrivateProfileIntW(section(UiFocus),rows[UiFocus].key,1,file)!=0;
        for (int i=UiEnabled;i<=UiStacked;++i) {
            const auto& row=rows[i];
            unsigned v=GetPrivateProfileIntW(section(i),row.key,row.initial,file);
            uiValues[i-UiEnabled]=v<=row.high ? v : row.initial;
        }
    }
    bool showUtilities() const {
        return (*this)[UiEnabled] && ((*this)[UiHealth] || (*this)[UiEndurance] || (*this)[UiMana]);
    }

    unsigned* xpSetting(int i) {
        if (i==XpLength) return xpLength;
        if (i==XpMode) return xpMode;
        return &xp[i-XpEnabled];
    }

    void loadExperience(const wchar_t* file) {
        xpPath=file;
        for (int i=XpEnabled;i<XpReset;++i) {
            auto target=xpSetting(i);
            if (!target) continue;
            const auto& row=rows[i];
            unsigned v=GetPrivateProfileIntW(section(i),row.key,row.initial,file);
            *target=v>=row.low && v<=row.high ? v : row.initial;
        }
    }
    bool showExperience() const {
        return (*this)[XpEnabled] && ((*this)[XpBar] || (*this)[XpLevel] || (*this)[XpPoints] || (*this)[XpNumbers]);
    }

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

    void loadMapDisplay() const {
        questAll=GetPrivateProfileIntW(L"Main",rows[QuestAll].key,0,path.c_str())!=0;
        questEnabled=GetPrivateProfileIntW(L"Main",rows[QuestEnabled].key,1,path.c_str())!=0;
        auto code=GetPrivateProfileIntW(L"Main",rows[QuestShortcut].key,rows[QuestShortcut].initial,path.c_str());
        questShortcut=allowedShortcut(code) ? code : rows[QuestShortcut].initial;
        if (!mapDisplay) return;
        for (int i=MapIconSize;i<=TrailLength;++i) {
            const auto& row=rows[i];
            unsigned v=GetPrivateProfileIntW(section(i),row.key,row.initial,path.c_str());
            (*mapDisplay)[i]=std::clamp(v,row.low,row.high);
        }
    }
    void loadFrameStyle() const {
        if (itemOutlines)
            itemOutlines->enabled=GetPrivateProfileIntW(L"Main",rows[LooseItemStyle].key,1,path.c_str())==1;
        if (!frameStyle) return;
        const auto& row=rows[FrameStyle];
        unsigned v=GetPrivateProfileIntW(section(FrameStyle),row.key,row.initial,path.c_str());
        *frameStyle=v<=row.high ? v : row.initial;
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
        if (i==LooseItemStyle) return itemOutlines && itemOutlines->enabled;
        if (i==StatusFrames) return statusFrames;
        if (i==QuestAll) return questAll;
        if (i==QuestEnabled) return questEnabled;
        if (i==QuestShortcut) return questShortcut;
        if (i>=MapIconSize) return mapDisplay ? (*mapDisplay)[i] : rows[i].initial;
        if (i==FrameStyle) return frameStyle ? *frameStyle : 0;
        if (i==UiFocus) return focusMode.value_or(0);
        if (i==GoldenTrail) return trailConfig ? trailConfig->enabled : 0;
        if (i>=LootActive) return lootConfig ? (*lootConfig)[i].load() : rows[i].initial;
        if (i>=UiEnabled) return uiValues[i-UiEnabled];
        if (i==XpReset) return 0;
        if (i==XpLength) return xpLength ? *xpLength : rows[i].initial;
        if (i==XpMode) return xpMode ? *xpMode : rows[i].initial;
        if (i>=XpEnabled) return xp[i-XpEnabled];
        if (i==MapShortcut) return mapKey;
        if (i<Acceleration) return values[i];
        if (i>=ShowRAM) return metricFlags && (*metricFlags&metricBit(i));
        return fps ? fpsValue(i).load() : rows[i].initial;
    }
    bool framed(Category kind) const {
        if (kind>=Npc && kind<Corpse) return values[NpcFrame]!=0;
        return isLoose(kind) && (values[ItemFrame]==2 || (values[ItemFrame]==1 && isPlant(kind)));
    }
    void change(int i,unsigned value) {
        if (i==StatusFrames) {
            statusFrames=value!=0;
            saveFailed=corePath.empty() || !WritePrivateProfileStringW(L"General",rows[i].key,value ? L"1" : L"0",corePath.c_str());
            return;
        }
        if (i==QuestEnabled || i==QuestShortcut || i==QuestAll) {
            if (i==QuestShortcut && !allowedShortcut(value)) return;
            if (i==QuestEnabled) questEnabled=value!=0;
            else if (i==QuestAll) questAll=value!=0;
            else questShortcut=value;
            saveFailed=!WritePrivateProfileStringW(L"Main",rows[i].key,std::to_wstring((*this)[i]).c_str(),path.c_str());
            return;
        }
        if (i==LooseItemStyle || i==FrameStyle || i>=MapIconSize) {
            unsigned* target=i==LooseItemStyle ? (itemOutlines ? &itemOutlines->enabled : nullptr) :
                i==FrameStyle ? frameStyle : mapDisplay ? &(*mapDisplay)[i] : nullptr;
            if (!target) return;
            *target=std::clamp(value,rows[i].low,rows[i].high);
            saveFailed=!WritePrivateProfileStringW(section(i),rows[i].key,std::to_wstring(*target).c_str(),path.c_str());
            return;
        }
        if (i==UiFocus) {
            if (!focusMode || uiPath.empty()) return;
            *focusMode=value!=0;
            saveFailed=!WritePrivateProfileStringW(section(i),rows[i].key,value ? L"1" : L"0",uiPath.c_str());
            return;
        }
        if (i==GoldenTrail) {
            if (!trailConfig) return;
            trailConfig->enabled=value!=0;
            saveFailed=!WritePrivateProfileStringW(section(i),rows[i].key,value ? L"1" : L"0",path.c_str());
            return;
        }
        if (i>=LootActive) {
            if (!lootConfig || (isShortcut(i) && !allowedShortcut(value))) return;
            const auto& row=rows[i];
            value=std::clamp(value,row.low,row.high);
            (*lootConfig)[i]=value;
            if (i!=LootActive)
                saveFailed=!WritePrivateProfileStringW(section(i),row.key,std::to_wstring(value).c_str(),lootPath.c_str());
            return;
        }
        if (i>=UiEnabled) {
            if (uiPath.empty()) return;
            const auto& row=rows[i];
            value=std::min(value,row.high);
            uiValues[i-UiEnabled]=value;
            saveFailed=!WritePrivateProfileStringW(section(i),row.key,std::to_wstring(value).c_str(),uiPath.c_str());
            return;
        }
        if (i>=XpEnabled) {
            if (xpPath.empty()) return;
            auto write=[&](int key,unsigned v) {
                auto target=xpSetting(key);
                if (!target) return;
                *target=v;
                if (!WritePrivateProfileStringW(section(key),rows[key].key,std::to_wstring(v).c_str(),xpPath.c_str()))
                    saveFailed=true;
            };
            saveFailed=false;
            if (i==XpReset) {
                for (int key=XpCustom;key<=XpY;++key) write(key,rows[key].initial);
            } else {
                if ((i==XpX || i==XpY) && !(*this)[XpCustom]) write(XpCustom,1);
                write(i,std::clamp(value,rows[i].low,rows[i].high));
            }
            return;
        }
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
        if (i==LooseItemStyle) return (*this)[i] ? tr(L"Złoty obrys",L"Gold outline") : tr(L"Ikony",L"Icons");
        if (i==QuestAll) return questAll ? tr(L"Wszystkie",L"All") : tr(L"Najbliższy",L"Nearest");
        if (i==LootCaution) return (*this)[i]==2 ? tr(L"Gra + 10 m",L"Game + 10 m") : (*this)[i] ? tr(L"Gra",L"Game") : tr(L"Wył.",L"Off");
        if (i==LootRange) {
            unsigned dm=(*this)[i];
            return std::to_wstring(dm/10)+(dm%10 ? tr(L",",L".")+std::to_wstring(dm%10) : L"")+L" m";
        }
        if (i==UiStacked) return (*this)[i] ? tr(L"Pionowy",L"Vertical") : tr(L"Poziomy",L"Horizontal");
        if (i>=UiHealth && i<=UiMana)
            return (*this)[i]==2 ? tr(L"Nad",L"Above") : (*this)[i] ? tr(L"W środku",L"Inside") : tr(L"Wył.",L"Off");
        if (i==XpLength) return std::to_wstring((*this)[i])+L"%";
        if (i==XpMode) return (*this)[i] ? tr(L"Od awansu",L"This level") : tr(L"Łącznie",L"Total");
        if (i==XpX || i==XpY) return (*this)[XpCustom] ? std::to_wstring((*this)[i])+L"%" : L"Auto";
        if (isShortcut(i)) return (*this)[i] ? shortcutText((*this)[i]) : tr(L"Przypisz skrót",L"Set hotkey");
        if (i==Rate) return rateText((*this)[i]);
        if (i==Range) return std::to_wstring(values[i]/100)+L" m";
        if (i==Size || i==MapIconSize) return std::to_wstring((*this)[i])+L" px";
        if (i==TrailSize) return std::to_wstring((*this)[i])+L"%";
        if (i==TrailLength) return std::to_wstring((*this)[i])+L" m";
        if (i==Opacity) return std::to_wstring(values[i])+L"%";
        if (i==FrameStyle) return (*this)[i]==2 ? tr(L"Narożniki",L"Corners") : (*this)[i] ? tr(L"Cienkie",L"Thin") : tr(L"Klasyczne",L"Classic");
        if (i==ItemFrame) return values[i]==2 ? tr(L"Wszystkie",L"All") : values[i] ? tr(L"Rośliny",L"Plants") : tr(L"Wył.",L"Off");
        if (i==AboveItem) return values[i] ? tr(L"Nad",L"Above") : tr(L"Na obiekcie",L"On item");
        if (i==EnemyCenter) return values[i] ? tr(L"Tułów",L"Torso") : tr(L"Nad głową",L"Overhead");
        if (i==CameraSync) return values[i] ? tr(L"Kamera",L"Camera") : tr(L"Monitor",L"Display");
        return (*this)[i] ? tr(L"Tak",L"Yes") : tr(L"Nie",L"No");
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

// TabCount counts loadable modules only. Core is a built-in settings page.
enum Plugin { LocatorTab, MapTab, TimeTab, FpsTab, XpTab, UtilitiesTab, LootTab, TabCount, CoreTab=TabCount, MenuTabCount };
inline constexpr Localized pluginNames[]{L"VobLocator",{L"ItemMapa",L"ItemMap"},{L"Czas",L"Time"},L"FPS",L"XP",L"UI",L"Loot",L"Core"};
inline constexpr int mapOptions[]{Images,Size,EmptyChests,UsedWheels,MapShortcut,QuestEnabled,QuestShortcut,GoldenTrail,TrailSize,TrailLength,QuestAll};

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
        if (tab==CoreTab) return 1;
        if (tab==LootTab) return LootStatus-LootActive+1;
        if (tab==UtilitiesTab) return UiStacked-UiEnabled+1+focusMode.has_value();
        if (tab==XpTab) return XpLength-XpEnabled+1+(xpLength!=nullptr)+(xpMode!=nullptr);
        if (tab==FpsTab) return metricFlags ? ShowGPU-ShowFPS+1 : 1;
        if (tab==TimeTab) return ShowFPS-Acceleration;
        if (tab==MapTab) return !trailConfig ? 7 : !mapDisplay ? 8 : questPins ? int(std::size(mapOptions)) : 10;
        return Acceleration+(frameStyle!=nullptr)+(itemOutlines!=nullptr);
    }
    int option(int slot) const {
        if (tab==CoreTab) return StatusFrames;
        if (tab==LocatorTab && itemOutlines && slot>=AboveItem+(frameStyle!=nullptr)) {
            if (slot==AboveItem+(frameStyle!=nullptr)) return LooseItemStyle;
            --slot;
        }
        if (tab==LocatorTab && frameStyle && slot>ItemFrame)
            return slot==ItemFrame+1 ? FrameStyle : slot-1;
        if (tab==LootTab) return LootActive+slot;
        if (tab==UtilitiesTab) return slot==UiStacked-UiEnabled+1 ? UiFocus : UiEnabled+slot;
        if (tab==XpTab) {
            if (slot==count()-1) return XpReset;
            if (!xpLength && slot==XpLength-XpEnabled) return XpMode;
            return XpEnabled+slot;
        }
        if (tab==FpsTab) return ShowFPS+slot;
        if (tab==TimeTab) return Acceleration+slot;
        if (tab==MapTab && slot==1 && mapDisplay) return MapIconSize;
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
        for (int id=0;id<MenuTabCount;++id) {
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
    static constexpr int languageLeft=x+126, languageWidth=40;
    std::optional<LanguageMode> languageAt(int px,int py) const {
        int dx=px-languageLeft;
        if (py<y+12 || py>=y+40 || dx<0 || dx>=3*languageWidth || dx%languageWidth>=languageWidth-2)
            return std::nullopt;
        return LanguageMode(dx/languageWidth);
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
        layout(firstFilter(),Interactive,filter,space/22);
        gap=std::clamp(space/capacity,21,32);
    }
    bool inside(int px,int py) const {
        return size>=300 && px>=x && px<x+size && py>=y && py<y+size;
    }
    int row(int category) const { return y+88+(category-start)*gap; }
    int categoryAt(int px,int py) const {
        if (size<300 || px<legend || px>=legend+246 || py<row(start) || py>=row(end)) return firstFilter()-1;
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
        return paused ? tr(L"Pauza",L"Paused") : tr(L"Brak potwierdzenia pauzy",L"Pause unconfirmed");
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
        for (int i=1;i<=MenuTabCount;++i) {
            auto group=Plugin((tab+MenuTabCount+i*direction)%MenuTabCount);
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
        int key=tab==MapTab || tab==LootTab ? settings.option(selected) : Shortcut;
        conflict=!isShortcut(key) || !(key==MapShortcut ? allowedMapKey(code) : allowedShortcut(code)) ||
            (key!=Shortcut && installed(TimeTab) && code==options[Shortcut]) ||
            (key!=MapShortcut && installed(MapTab) && code==mapKey(options)) ||
            (key!=QuestShortcut && installed(MapTab) && code==questShortcut) ||
            (installed(LootTab) && ((key!=LootToggle && code==options[LootToggle]) ||
                                    (key!=LootOnce && code==options[LootOnce])));
        if (conflict) return;
        current(options).change(key,code);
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
        languageMenu.saveFailed=false;
        if (auto mode=settings.languageAt(x,y)) {
            languageMenu.requested=mode;
            return;
        }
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
        if (ticks && settings.option(i)!=XpReset) options.adjust(settings.option(i),ticks);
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
        if (category>=firstFilter()) filter=category;
        else if (int side=map.arrow(x-map.legend-134,y-map.y-5)) filter=map.turn(firstFilter(),side);
    }
    void mouseWheel(int x,int y,int delta) {
        bool legend=map.categoryAt(x,y)>=firstFilter();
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
            const int count=Interactive-firstFilter();
            filter=firstFilter()+(filter-firstFilter()+side+count)%count;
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
            bool enter=pressed(VK_RETURN,playing);
            if (enter && i==XpReset) {
                options.change(i,0);
                return true;
            }
            if (enter && isShortcut(i) && (i!=Shortcut || options.fps)) {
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
