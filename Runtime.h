// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Hud.h"
#include "LanguageSettings.h"
#include "DistanceKeys.h"
#include "Version.h"
#include "Modules.h"
#include "MapTerrain.h"
#include "MapLayers.h"
#include "OutlineModels.h"
#include <dwmapi.h>
#include <bit>
#include <filesystem>
#include <fstream>
#include <future>

namespace adanos {
namespace fs=std::filesystem;
inline HudSurface gameSurface;

static bool down(int key) { return (GetAsyncKeyState(key)&0x8000)!=0; }

inline const wchar_t* lootLabel(LootNotice notice) {
    switch (notice) {
    case LootNotice::Active: return L"AutoLoot";
    case LootNotice::Hands: return tr(L"Loot • zajęte ręce",L"Loot • hands full");
    case LootNotice::Combat: return tr(L"Loot • walka",L"Loot • in combat");
    case LootNotice::Transformed: return tr(L"Loot • przemiana",L"Loot • transformed");
    case LootNotice::Nearby: return tr(L"Loot • NPC w pobliżu",L"Loot • NPC nearby");
    case LootNotice::Once: return tr(L"Loot • zebrano",L"Loot • collected");
    case LootNotice::Empty: return tr(L"Loot • brak łupu",L"Loot • nothing to collect");
    case LootNotice::Error: return tr(L"Loot • sprawdź konfigurację",L"Loot • check settings");
    case LootNotice::Waiting: return tr(L"Loot • gra wstrzymana",L"Loot • game paused");
    case LootNotice::Snapshot: return tr(L"Loot • brak danych gracza",L"Loot • no player data");
    case LootNotice::Busy: return tr(L"Loot • trwa interakcja",L"Loot • interacting");
    case LootNotice::Focus: return tr(L"Loot • brak kontroli",L"Loot • no player control");
    case LootNotice::Incapacitated: return tr(L"Loot • bohater nieaktywny",L"Loot • hero inactive");
    case LootNotice::Objects: return tr(L"Loot • brak danych świata",L"Loot • no world data");
    case LootNotice::Hidden: return tr(L"Loot • poza widokiem",L"Loot • out of view");
    case LootNotice::Refused: return tr(L"Loot • nie zebrano",L"Loot • not collected");
    case LootNotice::Disabled: return tr(L"AutoLoot wyłączony",L"AutoLoot disabled");
    default: return L"";
    }
}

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

// Full-world markers disappear from Reader when the map closes.
inline std::optional<Marker> waypointMarker(const Waypoint& target,const Reader& reader,const Scenery& scene) {
    if (target.object) {
        for (const auto& marker:reader.items)
            if ((marker.position-target.point).squared()==0 && marker.mapTitle(scene)==target.name) return marker;
    }
    return std::nullopt;
}

inline void refreshLanguage(const fs::path& dir,const Modules& modules,Scenery& scene,
                            Controls& ui,const std::optional<Marker>& targetMarker) {
    modules.updateLanguage();
    if (modules.features.map || modules.features.locator)
        g3::loadLabels(scene,dir.parent_path()/L"Data",false);
    if (!ui.target) return;
    if (!ui.target->object) ui.target->name=tr(L"Cel podróży",L"Destination");
    else if (targetMarker) ui.target->name=targetMarker->mapTitle(scene);
}

static void run(HANDLE process,const fs::path& dir,HANDLE stop,HINSTANCE owner) {
    selectLanguage(dir);
    std::ofstream(dir/L"AdanosPlugins.log",std::ios::app)
        <<"Adanos Core | Language="<<(englishUI ? "English" : "Polish")<<'\n';
    Modules modules;
    modules.discover(dir);
    auto features=modules.features;
    if (!modules.mask()) return;
    Reader reader(process);
    Options options((dir/L"VobLocator.ini").c_str());
    loadCoreDisplay((dir/L"AdanosCore.ini").c_str());
    Options mapConfig((dir/L"ItemMap.ini").c_str(),&options);
    options.timePath=dir/L"TimeMultiplier.ini";
    options.fpsPath=dir/L"AdanosFPS.ini";
    options.fps=&modules.settings;
    modules.settings.load(options.path.c_str());
    modules.settings.load(options.timePath.c_str(),options.fpsPath.c_str());
    options.loadMetrics();
    options.loadFrameStyle();
    mapConfig.loadMapDisplay();
    if (trailConfig)
        trailConfig->enabled=GetPrivateProfileIntW(L"Main",L"GoldenTrail",1,mapConfig.path.c_str())!=0;
    if (modules.experience) options.loadExperience((dir/L"ExperienceBar.ini").c_str());
    if (modules.utilities) options.loadUtilities((dir/L"UIUtilities.ini").c_str());
    if (modules.loot) {
        loadLoot((dir/L"AutoQuickLoot.ini").c_str());
        for (auto k:{LootToggle,LootOnce}) {
            if ((features.map && options[k]==mapConfig.mapKey) || (features.time && options[k]==options[Shortcut]) ||
                (k==LootOnce && options[k]==options[LootToggle])) (*lootConfig)[k]=0;
        }
    }
    modules.enable();
    Scenery scene;
    g3::MapTerrain terrain;
    const auto dataStart=GetTickCount64();
    const auto folder=dir.parent_path()/L"Data";
    std::atomic<bool> loadingTerrain=false;
    journal::Index quests;
    g3::Locations locations;
    journal::TrackedActor tracked;
    layers::Tracker tracking;
    journal::Clicks clicks;
    std::wstring questNotice;
    ULONGLONG questNoticeUntil=0;
    g3::OutlineModels outlineModels;
    std::future<Scenery> loading;
    if (features.map || features.locator) {
        // Publish the index to the HUD only when all readers have finished.
        loading=std::async(std::launch::async | std::launch::deferred,[&] {
            if (features.map) {
                quests=journal::load(folder);
                locations=journal::requestedLocations(quests);
            }
            auto result=g3::worldData(folder,stop,features.locator!=nullptr || trailConfig,false,
                                      features.map ? &locations : nullptr);
            if (features.map && WaitForSingleObject(stop,0)==WAIT_TIMEOUT) {
                loadingTerrain=true;
                terrain.load(folder,stop);
                locations.placeEnclaves(terrain);
            }
            if (itemOutlines) outlineModels.load(folder,stop);
            return result;
        });
    }
    Controls ui;
    std::optional<Marker> targetMarker;
    ui.available=modules.mask() | (1u<<CoreTab);
    ui.mapOptionsFile=&mapConfig;
    mapConfig.mapKey=ui.mapKey(options);
    if (questShortcut==mapConfig.mapKey || (features.time && questShortcut==options[Shortcut]) ||
        (modules.loot && (questShortcut==options[LootToggle] || questShortcut==options[LootOnce]))) questShortcut=0;
    bool questHeld=false;
    if (!ui.installed(ui.tab)) ui.nextTab(1);
    PanelPause pause(reader);
    Hud hud(scene,folder/L"gui.pak",ui,features,owner,modules.experience,modules.utilities);
    // Let Core place the FPS row on both the D3D12 and Windows surfaces.
    if (modules.fpsText) modules.fpsText(true);
    hud.focusDraw=modules.focusDraw;
    locator::Toggle toggle{features.locator!=nullptr,false};
    locator::DistanceKeys keys;
    ULONGLONG nextCounter=0;
    bool integrated=false;
    const wchar_t* lastNotice=nullptr;
    const bool allowGpu=GetPrivateProfileIntW(L"HUD",L"DirectX12",1,(dir/L"AdanosCore.ini").c_str())!=0;
    ULONGLONG nextStats=0;
    HudValues stats;
    CameraPacing pacing;
    Vec3 lastMapPosition{};
    ULONGLONG scan=0, items=0, actors=0, nextPanel=0;
    const auto pid=GetProcessId(process);
    bool loggedSubmit=false;
    unsigned loggedBoost=10;
    LootNotice loggedLoot=LootNotice::None;
    bool loggedActive=false,loggedPoseOnly=false;
    ULONGLONG nextTimeLog=0;
    MenuState trailWorld{};
    bool guiding=false;
    ULONGLONG nextTrailFrame=0,nextIcons=0;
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
        HWND game=hud.foregroundGame();
        DWORD foreground=0;
        const DWORD windowThread=GetWindowThreadProcessId(game,&foreground);
        const bool playing=foreground==pid && !IsIconic(game);
        if (features.time || modules.loot)
            modules.gameThread=playing ? windowThread : 0;
        if (features.time) {
            if (!playing) modules.boost=10;
            const auto speed=modules.boost.load();
            const bool submit=modules.timeOnSubmit;
            if (playing && now>=nextTimeLog && (submit!=loggedSubmit || speed!=loggedBoost)) {
                std::ofstream(dir/L"AdanosPlugins.log",std::ios::app)
                    <<"TimeMultiplier | "<<(submit ? "submit" : "present")<<" | x"<<speed*.1<<'\n';
                loggedSubmit=submit;
                loggedBoost=speed;
                nextTimeLog=now+1000;
            }
        }
        gameSurface.requested=allowGpu && playing ? game : nullptr;
        // Some window modes stop presenting while our panel owns the mouse.
        const bool inFrame=allowGpu && playing && gameSurface.connected==game &&
                           now<gameSurface.lastPresent.load()+750;
        const bool routeChanged=integrated!=inFrame;
        if (routeChanged) {
            integrated=inFrame;
            hud.route(integrated ? &gameSurface : nullptr);
            if (playing) std::ofstream(dir/L"AdanosPlugins.log",std::ios::app)
                <<(integrated ? "HUD | output D3D12\n" : "HUD | output Windows\n");
            nextCounter=nextPanel=0;
        }
        if (loading.valid()) {
            if (loading.wait_for(std::chrono::milliseconds(0))==std::future_status::timeout) {
                if (playing && features.locator && options[Status]) {
                    const auto* notice=loadingTerrain
                        ? tr(L"VobLocator    |    Wczytywanie terenu…",L"VobLocator    |    Loading terrain…")
                        : tr(L"VobLocator    |    Skanowanie danych świata…",L"VobLocator    |    Scanning world data…");
                    if (notice!=lastNotice || hud.needsRefresh(game)) {
                        if (!hud.draw(game,reader,options,nullptr,{},notice)) hud.hide();
                        lastNotice=notice;
                    }
                } else hud.hide();
                wait=100;
                continue;
            }
            scene=loading.get();
            if (itemOutlines) outlineModels.bind(*itemOutlines);
            if (WaitForSingleObject(stop,0)!=WAIT_TIMEOUT) return;
            hud.prepareIcons();
            hud.hide();
            std::ofstream(dir/L"AdanosPlugins.log",std::ios::app)
                <<(features.map ? "ItemMap" : "VobLocator")<<" | Data: "<<scene.traits.size()<<" templates, "<<scene.labels.size()
                <<" label keys, "<<scene.tiles.size()<<" icon keys, "<<scene.buildings.size()<<" buildings, "
                <<scene.stands.size()<<" stands, "<<terrain.size()<<" terrain cells, "
                <<GetTickCount64()-dataStart<<" ms\n";
        }
        bool counterChanged=false;
        if ((features.counter || modules.loot || features.map) && now>=nextCounter) {
            if (features.counter) features.counter(owner,modules.settings.visible!=0,modules.boost.load());
            StatusText text;
            if (modules.fpsText) text.fps=modules.fpsText(true);
            if (modules.loot) {
                const auto notice=lootConfig->notice.load();
                const bool active=options[LootActive]!=0;
                const auto* label=lootLabel(notice);
                if (active!=loggedActive || notice!=loggedLoot) {
                    char message[128]{};
                    WideCharToMultiByte(CP_UTF8,0,label,-1,message,sizeof(message),nullptr,nullptr);
                    std::ofstream(dir/L"AdanosPlugins.log",std::ios::app)
                        <<"AutoQuickLoot | "<<(modules.timeOnSubmit ? "submit" : "present")
                        <<" | active="<<active<<" | "<<message<<'\n';
                    loggedLoot=notice;
                    loggedActive=active;
                }
                if (options[LootStatus] && ui.panel==Panel::None && (*label || active)) {
                    text.loot=label;
                    if (active && text.loot.empty()) text.loot=L"AutoLoot";
                    else if (active && text.loot.starts_with(L"Loot • ")) text.loot.insert(0,L"Auto");
                }
            }
            if (features.map && questEnabled && playing && ui.panel==Panel::None) {
                const bool journalOpen=reader.bindWindow(game) && journal::open(reader);
                if (tracking.quest) {
                    text.quest=tr(L"Śledzone zadanie: ",L"Tracked quest: ")+tracking.description(scene,journalOpen);
                    if (!ui.target) text.quest+=tracking.unavailable ? tr(L" (brak lokalizacji)",L" (no location)") :
                        tr(L" (szukam celu)",L" (searching)");
                }
                if (journalOpen) {
                    text.help=now<questNoticeUntil ? questNotice :
                        mapConfig.valueText(QuestShortcut)+tr(L"  Wybrane zadanie    Shift + PPM / dwuklik  Wiersz",
                            L"  Selected quest    Shift + RMB / double click  Row");
                }
            }
            counterChanged=hud.status!=text;
            if (counterChanged) hud.status=std::move(text);
            nextCounter=now+100;
        }
        const bool shift=down(VK_SHIFT), ctrl=down(VK_CONTROL);
        if (playing && !ui.binding && ctrl && shift && down(VK_END)) return;
        input=ui.poll(options,playing,shift,ctrl) || input || routeChanged || counterChanged;
        if (tracking.quest && (!questEnabled || ui.held[VK_DELETE])) {
            ui.clearTarget();
            tracking={};
            tracked={};
            questNoticeUntil=0;
            nextCounter=0;
        }
        const bool questDown=features.map && questShortcut && down(questShortcut&255);
        const bool questPressed=questDown && !questHeld && (questShortcut&~255u)==modifiers(ctrl,shift,down(VK_MENU));
        questHeld=questDown;
        const bool left=down(VK_LBUTTON),right=down(VK_RBUTTON);
        const bool leftEdge=left && !clicks.left, rightEdge=right && !clicks.right && shift;
        clicks.left=left;
        clicks.right=right;
        bool changedQuest=false;
        if (features.map && questEnabled && (questPressed || leftEdge || rightEdge) &&
            previousPanel==Panel::None && ui.panel==Panel::None && playing &&
            reader.bindWindow(game) && journal::open(reader)) {
            const auto id=journal::selected(reader,!questPressed);
            if (questPressed || rightEdge || clicks.twice(id,now)) {
                clicks.first.clear();
                auto it=quests.find(id);
                auto state=layers::findQuest(reader,id);
                if (tracking.quest && id==tracking.quest->id) {
                    tracking={};
                    changedQuest=true;
                    questNotice=tr(L"Wyłączono śledzenie",L"Tracking stopped");
                } else if (it!=quests.end() && state && state->status==1) {
                    tracking={};
                    tracking.quest=&it->second;
                    tracking.world=reader.address.objects;
                    changedQuest=true;
                } else questNotice=tr(L"Wybierz aktywne zadanie",L"Select an active quest");
                questNoticeUntil=changedQuest && tracking.quest ? 0 : now+2000;
                nextCounter=0;
            }
        } else if (leftEdge || !playing) clicks.first.clear();
        if (changedQuest) {
            ui.clearTarget();
            tracked={};
        }
        if (tracking.quest && playing && (now>=tracking.next || (ui.panel==Panel::Map && previousPanel!=Panel::Map))) {
            tracking.next=now+500;
            if (questAll) input=true;
            if (reader.bindWindow(game) ? tracking.update(process,reader,scene,now,ui.target,tracked,locations) :
                tracking.suspend(ui.target,tracked)) {
                changedQuest=true;
                nextCounter=0;
            }
        }
        if (changedQuest) {
            input=true;
            targetMarker.reset();
            if (guiding) trailConfig->clear(false);
            guiding=false;
            trailWorld={};
        }
        if (languageMenu.requested) {
            if (applyLanguageRequest(dir)) {
                refreshLanguage(dir,modules,scene,ui,targetMarker);
                tracking.next=tracking.retry=0;
                std::ofstream(dir/L"AdanosPlugins.log",std::ios::app)
                    <<"Adanos Core | Language="<<(englishUI ? "English" : "Polish")<<'\n';
                nextCounter=0;
            }
            input=true;
        }
        if (modules.loot) lootConfig->blocked=!playing || ui.panel!=Panel::None;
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
            input=true;
        }
        ui.showMarkers=toggle.active;
        if (guiding && (!ui.target || !playing || !trailConfig->enabled)) {
            trailConfig->clear(!trailConfig->enabled);
            guiding=false;
            trailWorld={};
        }
        const bool xp=modules.experience && options.showExperience();
        const bool bars=modules.utilities && options.showUtilities();
        const bool focus=modules.focusDraw && options[UiEnabled] && options[UiFocus];
        const bool active=playing && ui.panel==Panel::None && (xp || bars || focus);
        const bool sampleStats=active && now>=nextStats;
        bool statsChanged=false;
        if (!active) {
            stats={};
            nextStats=0;
        } else if (sampleStats) {
            auto sample=reader.hudValues(game,xp,bars,focus);
            statsChanged=sample!=stats;
            stats=sample;
            nextStats=now+(focus ? 25 : bars ? 75 : 125);
        }
        if (!playing || (!toggle.active && !ui.target && ui.panel==Panel::None)) {
            nextPanel=0;
            pacing.reset();
            if (!playing || (!stats && hud.status.empty())) hud.hide();
            else if ((statsChanged || input || (sampleStats && hud.needsRefresh(game))) && (game!=hud.foregroundGame() ||
                     !hud.draw(game,reader,options,nullptr,stats))) hud.hide();
            keys.blocked=true;
            wait=playing ? (focus ? 12 : 25) : 100;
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
        const auto* waitingNotice=tr(L"VobLocator    |    Oczekiwanie na świat gry…",
                                     L"VobLocator    |    Waiting for game world…");
        const bool needActors=!map && toggle.active && (options[Characters] ||
            std::any_of(options.values+Filters+int(Npc),std::end(options.values),[](unsigned v){return v!=0;}));
        if (!playerMap && (!addr.view || !addr.objects || !addr.app || (needActors && !addr.actors)) && now>=scan) {
            const bool waiting=!addr.view || !addr.objects;
            bool done=reader.discover(waiting ? 6 : 2);
            scan=GetTickCount64()+(done ? 5000 : 10);
            if (waiting && addr.view && addr.objects) items=actors=0;
            if (!done && (!addr.view || !addr.objects)) {
                scan=0;
                const bool showWaiting=toggle.active && options[Status] && !map;
                if ((sampleStats && stats) || input || (showWaiting && (lastNotice!=waitingNotice || hud.needsRefresh(game)))) {
                    if (game!=hud.foregroundGame() || !hud.draw(game,reader,options,nullptr,stats,waitingNotice))
                        hud.hide();
                } else if (statsChanged && hud.status.empty()) hud.hide();
                lastNotice=waitingNotice;
                pacing.waitForChange();
                continue;
            }
        }
        lastNotice=nullptr;
        Camera camera{};
        if (playerMap && now>=actors && reader.view(camera)) ui.heading=camera.axis(3);
        auto revision=reader.itemRevision;
        bool hadPlayer=reader.player.has_value();
        bool ready=(playerMap || reader.view(camera)) && addr.objects;
        const bool updating=now>=items || now>=actors;
        if (ready && now>=items) {
            bool rebuilt=false;
            if (map && mapLayers && !playerMap) reader.beginMap();
            if ((map || toggle.active) &&
                !reader.refreshItems(map ? Vec3{} : camera.eye(),options[Range]*.01f+5,map,&scene,&rebuilt)) {
                addr.objects=0;
                ready=false;
            }
            if (rebuilt && map && mapLayers) layers::populate(reader,quests,locations);
            items=now+(playerMap ? 3000 : map ? 650 : 175);
        }
        if (ready && now>=actors) {
            if (needActors) {
                auto poseOnly=reader.refreshActors(now,camera.eye(),options[Range]*.01f+5,options[EnemyCenter]!=0);
                if (poseOnly && !loggedPoseOnly && features.locator) {
                    loggedPoseOnly=true;
                    std::ofstream(dir/L"AdanosPlugins.log",std::ios::app)
                        <<"VobLocator | live NPCs with active=0 before filters: "<<poseOnly<<'\n';
                }
            } else {
                reader.people.clear();
                reader.blockers.clear();
                if (!playerMap) reader.refreshPlayer();
            }
            actors=now+(playerMap ? 500 : map ? 100 : 65);
        }
        // Refresh the camera after the slower world reads, right before rendering.
        if (ready && updating && !playerMap)
            ready=reader.view(camera);
        if (!ready && guiding) {
            trailConfig->clear(false);
            guiding=false;
        }
        if (ready && !map) {
            ui.heading=camera.axis(3);
            if (updating && tracked.state && ui.target) {
                if (auto pos=tracked.position(reader)) ui.target->point=*pos;
                else {
                    ui.clearTarget();
                    tracked={};
                    tracking.next=tracking.retry=0;
                }
            }
            if (ui.target && reader.player) {
                const bool closeToTarget=ui.target->distance(*reader.player)<3.f;
                if (trailConfig && trailConfig->enabled) {
                    if (updating || !guiding) {
                        auto state=reader.menuState(game);
                        if (trailWorld.app && state.app && !state.sameWorld(trailWorld)) {
                            ui.clearTarget();
                            tracking={};
                            tracked={};
                        } else if (state.canToggle && !state.paused && !state.page) {
                            trailWorld=state;
                            guiding=true;
                            const bool atEnd=trailConfig->update(dir.c_str(),*reader.player,ui.target->point);
                            if (!tracking.quest && closeToTarget && atEnd && std::abs(ui.target->point.y-reader.player->y)<2.f)
                                ui.clearTarget();
                        } else if (guiding) {
                            trailConfig->clear(false);
                            guiding=false;
                        }
                    }
                } else if (!tracking.quest && closeToTarget) ui.clearTarget();
            } else if (guiding) {
                trailConfig->clear(false);
                guiding=false;
            }
        }
        if (map && ready) {
            const auto position=reader.player.value_or(camera.eye());
            if (!input && now<nextPanel && revision==reader.itemRevision && hadPlayer==reader.player.has_value()
                && position.x==lastMapPosition.x && position.z==lastMapPosition.z) {
                wait=16;
                continue;
            }
            lastMapPosition=position;
            nextPanel=now+1000;
        }
        const bool follow=ready && ui.panel==Panel::None && options[CameraSync];
        // Only refresh visibility and sprite artwork here. Present tracks motion independently.
        if (follow && integrated && modules.lateLocator && !ui.target) {
            if (!input && !updating && !statsChanged && now<nextIcons) {
                pacing.waitForChange();
                continue;
            }
            nextIcons=now+16;
        }
        const bool animate=guiding && !(integrated && modules.lateTrail) && now>=nextTrailFrame;
        if (animate) nextTrailFrame=now+16;
        if (!follow) pacing.reset();
        else if (!pacing.changed(camera,updating || input || statsChanged || animate)) {
            pacing.waitForChange();
            continue;
        }
        const bool picking=map && ui.request.has_value();
        const wchar_t* notice=nullptr;
        if (!ready) notice=waitingNotice;
        else if (needActors && !addr.actors)
            notice=tr(L"VobLocator    |    Wyszukiwanie NPC…",L"VobLocator    |    Finding NPCs…");
        if (questPins && questAll && tracking.quest && ui.target && !picking)
            *questPins={tracking.extra.data(),tracking.extra.size()};
        const bool drawn=game==hud.foregroundGame() && hud.draw(game,reader,options,ready ? &camera : nullptr,stats,notice);
        if (questPins) *questPins={};
        if (!drawn) {
            pacing.reset();
            hud.hide();
            wait=100;
        } else if (map) {
            if (picking && !ui.request && ui.target) {
                tracking={};
                questNoticeUntil=0;
                tracked={};
                targetMarker=waypointMarker(*ui.target,reader,scene);
                if (mapLayers && targetMarker) tracked=journal::TrackedActor::fromMarker(reader,*targetMarker);
                if (!tracked.state) terrain.place(*ui.target);
                if (guiding) trailConfig->clear(false);
                guiding=false;
                trailWorld={};
            }
            wait=16;
        } else if (!ready) wait=250;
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
