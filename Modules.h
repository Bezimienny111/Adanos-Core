// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Plugin.h"
#include <bit>
#include <chrono>
#include <mutex>
#include <fstream>

namespace adanos {
inline constexpr const char* moduleNames[]{"VobLocator","ItemMap","TimeMultiplier","AdanosFPS","ExperienceBar","UIUtilities","AutoQuickLoot"};
static_assert(std::size(moduleNames)==TabCount);

using LootTick=void(*)();
inline bool attach(Features& features,Plugin tab,const PluginV1* api,Draw* experience=nullptr,Draw* utilities=nullptr,LootTick* loot=nullptr) {
    if (!api || api->size!=sizeof(PluginV1) || api->abi!=1 || api->tab!=tab ||
        !api->engine || std::strcmp(api->engine,ADANOS_SHA256)!=0) return false;
    switch (tab) {
    case LootTab: return loot && (*loot=api->countFrame)!=nullptr;
    case XpTab: return experience && (*experience=api->draw)!=nullptr;
    case UtilitiesTab: return utilities && (*utilities=api->draw)!=nullptr;
    case LocatorTab: return (features.locator=api->draw)!=nullptr;
    case MapTab: return (features.map=api->draw)!=nullptr;
    case TimeTab: return (features.time=api->time)!=nullptr;
    case FpsTab:
        if (!api->countFrame || !api->counter) return false;
        features.countFrame=api->countFrame;
        features.counter=api->counter;
        return true;
    default: return false;
    }
}

// One owner on the HUD thread. Wait for in-flight present callbacks before unloading DLLs.
struct Modules;
inline std::mutex frameLock;
inline Modules* activeModules{};

struct Modules {
    HMODULE handles[TabCount]{};
    Features features;
    bool lateLocator=false,lateTrail=false;
    // Features is embedded at the start of Hud in older modules.
    Draw experience{},utilities{},focusDraw{};
    LootTick loot{};
    using FpsText=const wchar_t*(*)(bool);
    FpsText fpsText{};
    unsigned mask() const {
        return features.mask() | (experience ? 1u<<XpTab : 0) | (utilities ? 1u<<UtilitiesTab : 0) |
               (loot ? 1u<<LootTab : 0);
    }
    FpsSettings settings;
    std::atomic<unsigned> boost{10};
    std::atomic<DWORD> gameThread{};
    std::atomic<bool> timeOnSubmit{};
    using Clock=std::chrono::steady_clock;
    Clock::time_point lastPresent{},lastUpdate{};

    // Frame generation can present on another thread. Only the game thread
    // may advance the simulation. A frame can submit several command lists.
    void updateGame(bool submit,Clock::time_point now) {
        using namespace std::chrono_literals;
        if ((!features.time && !loot) || gameThread!=GetCurrentThreadId()) return;
        if (submit && now-lastPresent<45ms) return;
        if (!submit) lastPresent=now;
        if (now-lastUpdate<4ms) return;
        lastUpdate=now;
        timeOnSubmit=submit;
        if (features.time) boost=features.time(settings);
        if (loot) loot();
    }

    Modules()=default;
    Modules(const Modules&)=delete;
    Modules& operator=(const Modules&)=delete;
    ~Modules() {
        {
            std::lock_guard lock(frameLock);
            if (activeModules==this) activeModules=nullptr;
        }
        if (features.counter) {
            metricFlags=nullptr;
            features.counter(nullptr,false,10);
        }
        if (experience) xpLength=xpMode=nullptr;
        if (focusDraw) focusMode.reset();
        if (features.locator) {
            frameStyle=nullptr;
            itemOutlines=nullptr;
        }
        if (features.map) {
            mapDisplay=nullptr;
            questPins=nullptr;
            mapLayers=false;
        }
        if (features.map && trailConfig) {
            trailConfig->clear(true);
            trailConfig=nullptr;
        }
        if (loot) lootConfig=nullptr;
        for (auto handle:handles) if (handle) FreeLibrary(handle);
    }
    static void sendLanguage(HMODULE dll) {
        if (auto set=GetProcAddress(dll,"SetAdanosLanguageV1"))
            std::bit_cast<void(*)(unsigned)>(set)(englishUI);
    }
    void updateLanguage() const {
        std::lock_guard lock(frameLock);
        for (auto dll:handles) if (dll) sendLanguage(dll);
    }
    bool load(Plugin tab,const std::filesystem::path& file) {
        if (handles[tab]) return false;
        auto dll=LoadLibraryExW(file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!dll) return false;
        auto query=std::bit_cast<Query>(GetProcAddress(dll,"GetAdanosPluginV1"));
        if (!query || !attach(features,tab,query(),&experience,&utilities,&loot)) {
            FreeLibrary(dll);
            return false;
        }
        sendLanguage(dll);
        if (tab==UtilitiesTab) {
            focusDraw=std::bit_cast<Draw>(GetProcAddress(dll,"DrawAdanosFocusHpV1"));
            if (focusDraw) focusMode=1;
        }
        if (tab==LocatorTab) {
            if (auto late=GetProcAddress(dll,"DrawAdanosLocatorV2")) {
                features.locator=std::bit_cast<Draw>(late);
                lateLocator=true;
            }
        }
        if (tab==MapTab) {
            if (auto enable=GetProcAddress(dll,"EnableAdanosMapLayersV1")) {
                std::bit_cast<void(*)()>(enable)();
                mapLayers=true;
            }
            auto get=std::bit_cast<TrailV1*(*)()>(GetProcAddress(dll,"GetAdanosTrailV1"));
            trailConfig=get ? get() : nullptr;
            auto display=std::bit_cast<MapDisplayV1*(*)()>(GetProcAddress(dll,"GetAdanosMapDisplayV1"));
            mapDisplay=display ? display() : nullptr;
            auto pins=std::bit_cast<QuestPinsV1*(*)()>(GetProcAddress(dll,"GetAdanosQuestPinsV1"));
            questPins=pins ? pins() : nullptr;
            if (auto late=GetProcAddress(dll,"DrawAdanosMapV2")) {
                features.map=std::bit_cast<Draw>(late);
                lateTrail=true;
            }
        }
        if (tab==LootTab) {
            auto get=std::bit_cast<LootSettings*(*)()>(GetProcAddress(dll,"GetAdanosLootV1"));
            if (!get || !(lootConfig=get())) {
                loot=nullptr;
                FreeLibrary(dll);
                return false;
            }
        }
        auto setting=[dll](const char* name) {
            using GetSetting=unsigned*(*)();
            auto get=std::bit_cast<GetSetting>(GetProcAddress(dll,name));
            return get ? get() : nullptr;
        };
        if (tab==LocatorTab) {
            frameStyle=setting("GetAdanosFrameStyleV1");
            auto get=std::bit_cast<ItemOutlinesV1*(*)()>(GetProcAddress(dll,"GetAdanosItemOutlinesV1"));
            itemOutlines=get ? get() : nullptr;
        }
        if (tab==FpsTab) {
            metricFlags=setting("GetAdanosMetricsV1");
            fpsText=std::bit_cast<FpsText>(GetProcAddress(dll,"GetAdanosFpsTextV1"));
        }
        if (tab==XpTab) {
            xpLength=setting("GetAdanosXpLengthV1");
            xpMode=setting("GetAdanosXpModeV1");
        }
        handles[tab]=dll;
        return true;
    }
    void discover(const std::filesystem::path& root) {
        std::ofstream log(root/L"AdanosPlugins.log",std::ios::app);
        for (int i=0;i<TabCount;++i) {
            auto file=root/L"AdanosPlugins"/(std::string(moduleNames[i])+".dll");
            std::error_code ec;
            if (!std::filesystem::exists(file,ec) && !ec) continue;
            bool ok=load(Plugin(i),file);
            if (i==MapTab && lateTrail) log<<"ItemMap | DX12 trail projection available\n";
            if (i==UtilitiesTab && focusDraw) log<<"UIUtilities | NPC health available\n";
            if (i==LocatorTab && lateLocator) log<<"VobLocator | DX12 camera projection available\n";
            log<<moduleNames[i]<<(ok ? " | OK API 1" : " | ERROR loading DLL or incompatible API")<<'\n';
        }
        if (!mask()) log<<"No compatible plugins in AdanosPlugins\n";
    }
    void enable() {
        std::lock_guard lock(frameLock);
        activeModules=this;
    }
};

inline void presented(void*,void*) {
    std::lock_guard lock(frameLock);
    if (!activeModules) return;
    auto& modules=*activeModules;
    const auto& hooks=modules.features;
    if (hooks.countFrame) hooks.countFrame();
    modules.updateGame(false,Modules::Clock::now());
}

inline void submitted(void*,void*) {
    std::unique_lock lock(frameLock,std::try_to_lock);
    if (lock && activeModules) activeModules->updateGame(true,Modules::Clock::now());
}
} // namespace adanos
