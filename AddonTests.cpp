#include <windows.h>
#include <bit>
#include <cassert>
#include <cstdint>
#include <cstdio>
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

int wmain(int argc,wchar_t** argv) {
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
    puts("ReShade API 21, engine guard, mismatched plugins and cleanup OK");
    if (argc==1) return 0;
    assert(argc==TabCount+1);
    for (unsigned mask=0;mask<(1u<<TabCount);++mask) {
        Modules modules;
        for (int i=0;i<TabCount;++i) {
            if (!(mask&(1u<<i))) continue;
            assert(modules.load(Plugin(i),argv[i+1]));
            assert(!modules.load(Plugin(i),argv[i+1]));
        }
        assert(mask==modules.features.mask());
        Controls ui;
        ui.available=mask;
        if (!ui.installed(ui.tab)) ui.nextTab(1);
        unsigned visited=0;
        for (int i=0;mask && i<TabCount;++i) {
            assert(ui.installed(ui.tab));
            SettingsLayout layout(900,0,ui.tab,mask);
            assert(layout.tabAt(layout.tabLeft(ui.tab)+3,layout.y+52)==ui.tab);
            visited|=1u<<ui.tab;
            ui.nextTab(1);
        }
        assert(visited==mask);
        modules.enable();
        presented(nullptr,nullptr);
        if (modules.features.counter) {
            if (metricFlags) *metricFlags=15;
            modules.features.counter(GetModuleHandleW(nullptr),false,10);
            if (metricFlags) {
                Sleep(25);
                *metricFlags=0;
            }
            modules.features.counter(GetModuleHandleW(nullptr),false,10);
        }
    }
    presented(nullptr,nullptr);
    puts("All 16 module combinations, F6 navigation and unload OK");
}
