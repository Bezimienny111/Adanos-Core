// SPDX-License-Identifier: MPL-2.0
#include "Runtime.h"
#include "AddonHost.h"
#include "GpuHud.h"
#pragma warning(push,0)
#include <reshade_events.hpp>
#pragma warning(pop)

extern "C" {
    __declspec(dllexport) const char* NAME="Adanos Core";
    __declspec(dllexport) const char* DESCRIPTION="Plugin host for Adanos " ADANOS_TARGET;
}

namespace {
using reshade::addon_event;
namespace api=reshade::api;
using Event=void(*)(void*,addon_event,void*);
std::mutex renderLock;
api::swapchain* activeChain{};
std::unique_ptr<adanos::GpuHud> renderer;
bool firstFrame{};

void logRenderer(const char* message,HRESULT result=S_OK) noexcept {
    try {
        wchar_t path[MAX_PATH]{};
        if (GetModuleFileNameW(nullptr,path,MAX_PATH)<MAX_PATH)
            std::ofstream(adanos::fs::path(path).parent_path()/L"AdanosPlugins.log",std::ios::app)
                <<"HUD | "<<message<<" | 0x"<<std::hex<<unsigned(result)<<'\n';
    } catch (...) {}
}

void resetRenderer(api::swapchain* chain,bool) {
    std::lock_guard guard(renderLock);
    if (chain && chain!=activeChain) return;
    adanos::gameSurface.connected=nullptr;
    renderer.reset();
    activeChain=nullptr;
}

// ReShade calls present before DXGI Present, even with effect runtimes disabled.
void paintFrame(api::command_queue* queue,api::swapchain* chain,const api::rect*,const api::rect*,
                uint32_t,const api::rect*) {
    auto& surface=adanos::gameSurface;
    HWND game=surface.requested.load();
    if (!game || !queue || !chain || chain->get_hwnd()!=game ||
        queue->get_device()->get_api()!=api::device_api::d3d12) return;
    std::lock_guard guard(renderLock);
    if (activeChain && activeChain!=chain) return;
    if (activeChain && !renderer) return;
    HRESULT error=E_FAIL;
    try {
        auto* device=reinterpret_cast<ID3D12Device*>(queue->get_device()->get_native());
        auto* native=reinterpret_cast<ID3D12CommandQueue*>(queue->get_native());
        auto* target=reinterpret_cast<ID3D12Resource*>(chain->get_current_back_buffer().handle);
        if (!device || !native || !target) return;
        if (!activeChain) {
            activeChain=chain;
            renderer=std::make_unique<adanos::GpuHud>();
            const auto backBuffer=target->GetDesc();
            if (backBuffer.SampleDesc.Count!=1 || backBuffer.DepthOrArraySize!=1 ||
                !(backBuffer.Flags&D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET)) throw DXGI_ERROR_UNSUPPORTED;
            renderer->init(device,backBuffer.Format);
            firstFrame=true;
            surface.connected=game;
            logRenderer("D3D12 ready");
        }
        surface.lastPresent=GetTickCount64();
        if (renderer->draw(device,native,target,surface) && firstFrame) {
            firstFrame=false;
            logRenderer("D3D12 first frame submitted");
        }
        return;
    } catch (HRESULT hr) { error=hr; } catch (...) {}
    surface.connected=nullptr;
    renderer.reset();
    logRenderer("Windows fallback",error);
}
void events(Event change,HMODULE module) {
    change(module,addon_event::present,reinterpret_cast<void*>(&paintFrame));
    change(module,addon_event::destroy_swapchain,reinterpret_cast<void*>(&resetRenderer));
    change(module,addon_event::finish_present,reinterpret_cast<void*>(&adanos::presented));
    change(module,addon_event::finish_execute_command_list,reinterpret_cast<void*>(&adanos::submitted));
}
}

extern "C" __declspec(dllexport) bool AddonInit(HMODULE module,HMODULE host) {
    if (!host) return false;
    auto subscribe=std::bit_cast<Event>(GetProcAddress(host,"ReShadeRegisterEventForAddon"));
    if (!subscribe || !GetProcAddress(host,"ReShadeUnregisterEventForAddon") ||
        !registerWorker(module,host,L"Local\\AdanosVobLocator",adanos::runCore,NAME)) return false;
    events(subscribe,module);
    return true;
}

extern "C" __declspec(dllexport) void AddonUninit(HMODULE module,HMODULE host) {
    if (!stopRequested) return;
    auto unsubscribe=std::bit_cast<Event>(GetProcAddress(host,"ReShadeUnregisterEventForAddon"));
    if (unsubscribe) events(unsubscribe,module);
    resetRenderer(nullptr,false);
    unregisterWorker(module,host);
}
