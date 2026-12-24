#pragma once

#include "Plugin.h"
#include <bit>
#include <mutex>
#include <fstream>

namespace adanos {
inline constexpr const char* moduleNames[]{"VobLocator","ItemMap","TimeMultiplier","AdanosFPS"};
static_assert(std::size(moduleNames)==TabCount);

inline bool attach(Features& features,Plugin tab,const PluginV1* api) {
    if (!api || api->size!=sizeof(PluginV1) || api->abi!=1 || api->tab!=tab ||
        !api->engine || std::strcmp(api->engine,ADANOS_SHA256)!=0) return false;
    switch (tab) {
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
    FpsSettings settings;
    std::atomic<unsigned> boost{10};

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
        for (auto handle:handles) if (handle) FreeLibrary(handle);
    }
    bool load(Plugin tab,const std::filesystem::path& file) {
        if (handles[tab]) return false;
        auto dll=LoadLibraryExW(file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!dll) return false;
        auto query=std::bit_cast<Query>(GetProcAddress(dll,"GetAdanosPluginV1"));
        if (!query || !attach(features,tab,query())) {
            FreeLibrary(dll);
            return false;
        }
        if (tab==FpsTab) {
            using GetMetrics=unsigned*(*)();
            auto get=std::bit_cast<GetMetrics>(GetProcAddress(dll,"GetAdanosMetricsV1"));
            metricFlags=get ? get() : nullptr;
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
            log<<moduleNames[i]<<(ok ? " | OK API 1" : " | ERROR loading DLL or incompatible API")<<'\n';
        }
        if (!features.mask()) log<<"No compatible plugins in AdanosPlugins\n";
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
    if (hooks.time) modules.boost=hooks.time(modules.settings);
}
} // namespace adanos
