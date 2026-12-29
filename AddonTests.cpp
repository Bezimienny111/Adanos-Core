// SPDX-License-Identifier: MPL-2.0
#include <windows.h>
#include <bit>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <thread>
#include "Modules.h"
using namespace adanos;

namespace {
HMODULE addon{};
bool allowRegistration{};
unsigned starts{},stops{};
}

extern "C" __declspec(dllexport) bool ReShadeRegisterAddon(void* module,uint32_t version) {
    assert(module==addon && version==21);
    ++starts;
    return allowRegistration;
}

extern "C" __declspec(dllexport) void ReShadeUnregisterAddon(void* module) {
    assert(module==addon);
    ++stops;
}

extern "C" __declspec(dllexport) void ReShadeRegisterEventForAddon(void*,uint32_t,void*) {
    assert(false);
}

extern "C" __declspec(dllexport) void ReShadeUnregisterEventForAddon(void*,uint32_t,void*) {
    assert(false);
}

static void checkAddon(const wchar_t* file) {
    starts=stops=0;
    allowRegistration=false;
    addon=LoadLibraryW(file);
    assert(addon);
    auto init=std::bit_cast<bool(*)(HMODULE,HMODULE)>(GetProcAddress(addon,"AddonInit"));
    auto uninit=std::bit_cast<void(*)(HMODULE,HMODULE)>(GetProcAddress(addon,"AddonUninit"));
    HMODULE host=GetModuleHandleW(nullptr);
    assert(init && uninit && GetProcAddress(addon,"NAME") && GetProcAddress(addon,"DESCRIPTION"));
    assert(!init(addon,addon) && starts==0);
    assert(!init(addon,host) && starts==1 && stops==0);
    allowRegistration=true;
    // This test process is not the supported game. Registration must roll back.
    assert(!init(addon,host) && starts==2 && stops==1);
    uninit(addon,host);
    assert(stops==1 && FreeLibrary(addon));
}

static void checkFrameGeneration() {
    using namespace std::chrono_literals;
    static int ticks{};
    static int counted{}, scans{};
    Modules modules;
    modules.features.time=[](FpsSettings&) { ++ticks; return 20u; };
    modules.features.countFrame=[] { ++counted; };
    modules.loot=[] { ++scans; };
    modules.gameThread=GetCurrentThreadId();
    modules.enable();
    presented(nullptr,nullptr);
    assert(ticks==1 && counted==1 && !modules.timeOnSubmit);
    auto start=modules.lastPresent;
    modules.updateGame(true,start+16ms);
    assert(ticks==1);
    std::thread generator([] { presented(nullptr,nullptr); submitted(nullptr,nullptr); });
    generator.join();
    assert(scans==1 && ticks==1 && counted==2 && modules.boost==20 && modules.lastPresent==start);
    modules.lastPresent-=100ms;
    modules.lastUpdate-=100ms;
    submitted(nullptr,nullptr);
    assert(scans==2 && ticks==2 && counted==2 && modules.timeOnSubmit);
    auto at=modules.lastUpdate;
    modules.updateGame(true,at+1ms);
    modules.updateGame(false,at+2ms);
    modules.updateGame(true,at+10ms);
    assert(ticks==2);
    modules.updateGame(false,at+16ms);
    assert(ticks==3 && !modules.timeOnSubmit);
    modules.gameThread=0;
    modules.updateGame(true,at+100ms);
    assert(scans==3 && ticks==3);
    modules.features.time=nullptr;
    modules.gameThread=GetCurrentThreadId();
    modules.updateGame(true,at+120ms);
    modules.updateGame(true,at+121ms);
    assert(scans==4 && ticks==3);
    puts("TimeMultiplier and Loot: worker presents, game-thread fallback, duplicate submits and standalone loot OK");
}

int wmain(int argc,wchar_t** argv) {
    checkFrameGeneration();
    checkAddon(L".\\AdanosCore.addon64");
    Features reject;
    PluginV1 incompatible{.tab=MapTab,.draw=[](Frame&){}};
    assert(!attach(reject,LocatorTab,&incompatible));
    incompatible.abi=2;
    assert(!attach(reject,MapTab,&incompatible));
    incompatible.abi=1;
    incompatible.engine="different build";
    assert(!attach(reject,MapTab,&incompatible));
    assert(!attach(reject,MapTab,nullptr) && !reject.mask());
    SettingsLayout oldXp(900,0,XpTab);
    assert(!xpLength && !xpMode && oldXp.count()==9 && oldXp.option(8)==XpReset);
    unsigned length=100;
    xpLength=&length;
    assert(oldXp.count()==10 && oldXp.option(8)==XpLength && oldXp.option(9)==XpReset);
    xpLength=nullptr;
    puts("ReShade API 21, engine guard, mismatched plugins and cleanup OK");
    if (argc==1) return 0;
    assert(argc==TabCount+1);
    for (unsigned variant=0;variant<(2u<<TabCount);++variant) {
        englishUI=variant>=(1u<<TabCount);
        const unsigned mask=variant&((1u<<TabCount)-1);
        Modules modules;
        for (int i=0;i<TabCount;++i) {
            if (!(mask&(1u<<i))) continue;
            assert(modules.load(Plugin(i),argv[i+1]));
            assert(GetProcAddress(modules.handles[i],"SetAdanosLanguageV1"));
            assert(!modules.load(Plugin(i),argv[i+1]));
        }
        assert(mask==modules.mask());
        Controls ui;
        ui.available=mask | (1u<<CoreTab);
        if (!ui.installed(ui.tab)) ui.nextTab(1);
        unsigned visited=0;
        for (int i=0;i<MenuTabCount;++i) {
            assert(ui.installed(ui.tab));
            SettingsLayout layout(900,0,ui.tab,ui.available);
            assert(layout.tabAt(layout.tabLeft(ui.tab)+3,layout.y+52)==ui.tab);
            visited|=1u<<ui.tab;
            ui.nextTab(1);
        }
        assert(visited==ui.available);
        modules.enable();
        presented(nullptr,nullptr);
        if (modules.features.counter) {
            if (modules.fpsText) assert(modules.fpsText(true));
            if (metricFlags) *metricFlags=15;
            modules.features.counter(GetModuleHandleW(nullptr),false,10);
            if (metricFlags) {
                Sleep(25);
                *metricFlags=0;
            }
            modules.features.counter(GetModuleHandleW(nullptr),false,10);
            if (modules.fpsText) assert(modules.fpsText(false));
        }
    }
    presented(nullptr,nullptr);
    submitted(nullptr,nullptr);
    assert(!xpLength && !xpMode && !lootConfig && !trailConfig && !mapDisplay);
    assert(SettingsLayout(900,0,MapTab).count()==7);
    printf("All %u module combinations in PL and EN, F6 navigation and unload OK\n",1u<<TabCount);
}
