#pragma once

#include "Hud.h"
#include "DistanceKeys.h"
#include "Version.h"
#include "Modules.h"
#include <dwmapi.h>
#include <bit>
#include <filesystem>
#include <fstream>

namespace adanos {
namespace fs=std::filesystem;

static bool down(int key) { return (GetAsyncKeyState(key)&0x8000)!=0; }

// Use the game's own Escape handling. Never force the simulation clock,
// suspend a thread or send input to the currently focused application.
class PanelPause {
    Reader& reader;
    HWND window{};
    MenuState requested{};
    ULONGLONG pendingUntil{};
    bool open=false;

    static bool escape(HWND game) {
        constexpr UINT flags=SMTO_ABORTIFHUNG|SMTO_ERRORONEXIT;
        DWORD_PTR result{};
        if (down(VK_ESCAPE) ||
            !SendMessageTimeoutW(game,WM_KEYDOWN,VK_ESCAPE,0x00010001,flags,150,&result)) return false;
        SendMessageTimeoutW(game,WM_KEYUP,VK_ESCAPE,0xc0010001,flags,150,&result);
        return true;
    }
    void release(const MenuState& state) {
        if (requested.sameWorld(state) && state.page==7 && state.canToggle) escape(window);
        window=nullptr;
    }
public:
    explicit PanelPause(Reader& world):reader(world) {}
    ~PanelPause() {
        if (window) release(reader.menuState(window));
    }
    bool update(HWND game,bool panel,ULONGLONG now) {
        bool entering=panel && !open;
        open=panel;
        if (!panel && !window) return false;
        auto state=reader.menuState(game);
        if (window) {
            if (game!=window || !requested.sameWorld(state) ||
                (state.page!=7 && (state.page!=0 || now>=pendingUntil))) {
                window=nullptr;
            } else if (state.page==7) {
                pendingUntil=0;
                if (!panel && !down(VK_ESCAPE)) release(state);
            }
        } else if (entering && state.canToggle && !state.paused && state.page==0 && escape(game)) {
            window=game;
            requested=state;
            pendingUntil=now+1500;
        }
        return panel && state.paused;
    }
};

// Sample changes between display refreshes without changing Windows timer resolution globally.
class CameraPacing {
    HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                        TIMER_MODIFY_STATE|SYNCHRONIZE);
    Camera shown{};
    bool active=false;
public:
    ~CameraPacing() { if (timer) CloseHandle(timer); }
    void reset() { active=false; }
    bool changed(const Camera& next,bool refresh) {
        if (active && !refresh && shown.sameView(next)) return false;
        shown=next;
        active=true;
        return true;
    }
    void waitForChange() const {
        LARGE_INTEGER delay{};
        delay.QuadPart=-20000; // 2 ms
        if (timer && SetWaitableTimer(timer,&delay,0,nullptr,nullptr,FALSE))
            WaitForSingleObject(timer,16);
        else Sleep(1);
    }
};

static void run(HANDLE process,const fs::path& dir,HANDLE stop,HINSTANCE owner) {
    Modules modules;
    modules.discover(dir);
    auto features=modules.features;
    if (!features.mask()) return;
    Reader reader(process);
    Options options((dir/L"VobLocator.ini").c_str());
    Options mapConfig((dir/L"ItemMap.ini").c_str(),&options);
    options.timePath=dir/L"TimeMultiplier.ini";
    options.fpsPath=dir/L"AdanosFPS.ini";
    options.fps=&modules.settings;
    modules.settings.load(options.path.c_str());
    modules.settings.load(options.timePath.c_str(),options.fpsPath.c_str());
    options.loadMetrics();
    modules.enable();
    Scenery scene;
    if ((features.map || features.locator) && !scene.load(dir/L"VobLocator.dat")) scene={};
    Controls ui;
    ui.available=features.mask();
    ui.mapOptionsFile=&mapConfig;
    mapConfig.mapKey=ui.mapKey(options);
    if (!ui.installed(ui.tab)) ui.nextTab(1);
    PanelPause pause(reader);
    Hud hud(scene,dir.parent_path()/L"Data"/L"gui.pak",ui,features,owner);
    locator::Toggle toggle{features.locator!=nullptr,false};
    locator::DistanceKeys keys;
    ULONGLONG nextCounter=0;
    CameraPacing pacing;
    ULONGLONG scan=0, items=0, actors=0, nextPanel=0;
    const auto pid=GetProcessId(process);
    DWORD wait=1;
    while (WaitForSingleObject(stop,wait)==WAIT_TIMEOUT) {
        const auto previousPanel=ui.panel;
        bool input=false;
        MSG msg;
        while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            if (msg.message==WM_QUIT) return;
            if ((msg.message>=WM_MOUSEFIRST && msg.message<=WM_MOUSELAST) ||
                (msg.message>=WM_KEYFIRST && msg.message<=WM_KEYLAST)) input=true;
            DispatchMessageW(&msg);
        }
        const auto now=GetTickCount64();
        if (features.counter && now>=nextCounter) {
            features.counter(owner,modules.settings.visible!=0,modules.boost.load());
            nextCounter=now+100;
        }
        HWND game=hud.foregroundGame();
        DWORD foreground=0;
        GetWindowThreadProcessId(game,&foreground);
        const bool playing=foreground==pid && !IsIconic(game);
        const bool shift=down(VK_SHIFT), ctrl=down(VK_CONTROL);
        if (playing && !ui.binding && ctrl && shift && down(VK_END)) return;
        input=ui.poll(options,playing,shift,ctrl) || input;
        // App::openPage recaptures the mouse only if its window is foreground.
        if (previousPanel!=Panel::None && ui.panel==Panel::None) hud.hide();
        if (playing) {
            bool paused=pause.update(game,ui.panel!=Panel::None,now);
            if (ui.paused!=paused) {
                ui.paused=paused;
                input=true;
                items=actors=0;
            }
        }
        if (ui.panel!=previousPanel) {
            items=actors=nextPanel=0;
            if (ui.panel==Panel::Map) reader.beginMap();
        }
        if (features.locator && toggle.poll(down('Y'),playing && ui.panel==Panel::None)) {
            items=actors=0;
            hud.hide();
        }
        ui.showMarkers=toggle.active;
        if (!playing || (!toggle.active && !ui.target && ui.panel==Panel::None)) {
            nextPanel=0;
            pacing.reset();
            hud.hide();
            keys.blocked=true;
            wait=playing ? 25 : 100;
            continue;
        }
        wait=0;
        if (ui.panel==Panel::Settings) {
            pacing.reset();
            if (input || now>=nextPanel) {
                if (game!=hud.foregroundGame() || !hud.draw(game,reader,options,nullptr)) hud.hide();
                nextPanel=now+500;
            }
            wait=16;
            continue;
        }
        if (features.locator && keys.poll(options.values[Range],shift && ui.panel==Panel::None,down(VK_OEM_MINUS),down(VK_OEM_PLUS),now))
            items=0;
        auto& addr=reader.address;
        if ((!addr.app || !addr.objects) && now>=scan) reader.bindWindow(game);
        const bool map=ui.panel==Panel::Map;
        if (map && ui.paused && now>=actors) reader.refreshPlayer();
        const bool playerMap=map && ui.paused && reader.player.has_value();
        const bool needActors=!map && toggle.active && (options[Characters] ||
            std::any_of(options.values+Filters+int(Npc),std::end(options.values),[](unsigned v){return v!=0;}));
        if (!playerMap && (!addr.view || !addr.objects || !addr.app || (needActors && !addr.actors)) && now>=scan) {
            const bool waiting=!addr.view || !addr.objects;
            bool done=reader.discover(waiting ? 6 : 2);
            scan=GetTickCount64()+(done ? 5000 : 10);
            if (waiting && addr.view && addr.objects) items=actors=0;
            if (!done && (!addr.view || !addr.objects)) {
                scan=0;
                pacing.waitForChange();
                continue;
            }
        }
        Camera camera{};
        if (playerMap && now>=actors && reader.view(camera)) ui.heading=camera.axis(3);
        auto revision=reader.itemRevision;
        bool hadPlayer=reader.player.has_value();
        bool ready=(playerMap || reader.view(camera)) && addr.objects;
        const bool updating=now>=items || now>=actors;
        if (ready && now>=items) {
            if ((map || toggle.active) &&
                !reader.refreshItems(map ? Vec3{} : camera.eye(),options[Range]*.01f+5,map,&scene)) {
                addr.objects=0;
                ready=false;
            }
            items=now+(playerMap ? 3000 : map ? 650 : 175);
        }
        if (ready && now>=actors) {
            if (needActors) reader.refreshActors(now,camera.eye(),options[Range]*.01f+5,options[EnemyCenter]!=0);
            else {
                reader.people.clear();
                reader.blockers.clear();
                if (!playerMap) reader.refreshPlayer();
            }
            actors=now+(playerMap ? 500 : map ? 100 : 65);
        }
        // Refresh the camera after the slower world reads, right before rendering.
        if (ready && updating && !playerMap)
            ready=reader.view(camera);
        if (ready && !map) {
            ui.heading=camera.axis(3);
            if (ui.target && reader.player && ui.target->distance(*reader.player)<3.f)
                ui.clearTarget();
        }
        if (map && ready) {
            const auto hero=onMap(reader.player ? *reader.player : camera.eye());
            const float scale=float(ui.map.size*ui.zoom);
            if (!input && now<nextPanel && revision==reader.itemRevision && hadPlayer==reader.player.has_value()
                && std::abs(hero.u-ui.map.hero.u)*scale<.5f && std::abs(hero.v-ui.map.hero.v)*scale<.5f) {
                wait=16;
                continue;
            }
            nextPanel=now+1000;
        }
        const bool follow=ready && ui.panel==Panel::None && options[CameraSync];
        if (!follow) pacing.reset();
        else if (!pacing.changed(camera,updating || input)) {
            pacing.waitForChange();
            continue;
        }
        if (game!=hud.foregroundGame() || !hud.draw(game,reader,options,ready ? &camera : nullptr)) {
            pacing.reset();
            hud.hide();
            wait=100;
        } else if (map) wait=16;
        else if (!ready) wait=250;
        else if (!follow && FAILED(DwmFlush())) wait=8;
    }
}

static int runCore(HANDLE process,const fs::path& dir,HANDLE stop,HINSTANCE owner) {
    if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 3;
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token{};
    int result=3;
    if (Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok) {
        try {
            run(process,dir,stop,owner);
            result=0;
        } catch (...) {
            result=4;
        }
        Gdiplus::GdiplusShutdown(token);
    }
    CoUninitialize();
    return result;
}
} // namespace adanos
