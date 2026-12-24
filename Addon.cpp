#include "Runtime.h"
#include "AddonHost.h"

extern "C" {
    __declspec(dllexport) const char* NAME="Adanos Core";
    __declspec(dllexport) const char* DESCRIPTION="Plugin host for Adanos " ADANOS_TARGET;
}

// ReShade 6.9.1, finish_present. Works with effect runtimes disabled.
constexpr uint32_t finishPresent=100;
using Event=void(*)(void*,uint32_t,void*);

extern "C" __declspec(dllexport) bool AddonInit(HMODULE module,HMODULE host) {
    if (!host) return false;
    auto subscribe=std::bit_cast<Event>(GetProcAddress(host,"ReShadeRegisterEventForAddon"));
    if (!subscribe || !GetProcAddress(host,"ReShadeUnregisterEventForAddon") ||
        !registerWorker(module,host,L"Local\\AdanosVobLocator",adanos::runCore,NAME)) return false;
    subscribe(module,finishPresent,reinterpret_cast<void*>(&adanos::presented));
    return true;
}

extern "C" __declspec(dllexport) void AddonUninit(HMODULE module,HMODULE host) {
    if (!stopRequested) return;
    auto unsubscribe=std::bit_cast<Event>(GetProcAddress(host,"ReShadeUnregisterEventForAddon"));
    if (unsubscribe) unsubscribe(module,finishPresent,reinterpret_cast<void*>(&adanos::presented));
    unregisterWorker(module,host);
}
