// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Panels.h"
#include "Plugin.h"
#include "HudSurface.h"
#include <windowsx.h>
#include <tuple>

namespace adanos {
struct Frame {
    Hud& hud;
    Gdiplus::Graphics& g;
    const Reader& world;
    const Options& options;
    const Camera* camera;
    RECT& current;
    int& count;
};
class Hud {
    Features features;
    void marker(Gdiplus::Graphics&,const Marker&,int,int,int,bool,bool,BYTE);
    RECT waypoint(Gdiplus::Graphics&,const Camera&,Vec3,const Waypoint&);
    const Scenery& scenery;
    Atlas atlas;
    Panels panels;
    Controls& ui;
    HINSTANCE owner;
    HWND window;
    HWND panelGame{};
    Options* activeSettings{};
    static constexpr DWORD baseStyle=WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_TOPMOST;
    static constexpr DWORD passiveStyle=baseStyle|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE;
    HDC dc=CreateCompatibleDC(nullptr);
    HBITMAP buffer{};
    std::unique_ptr<Gdiplus::Font> icons;
    using SpriteKey=std::tuple<Category,std::string,int,bool,BYTE>;
    std::map<SpriteKey,std::unique_ptr<Gdiplus::Bitmap>> sprites;
    unsigned iconSize=0;
    Gdiplus::Font labels{L"Segoe UI",13,Gdiplus::FontStyleRegular,Gdiplus::UnitPixel};
    Gdiplus::StringFormat center;
    void* bits{};
    int width{}, height{};
    RECT previousIcons{};
    POINT previousOrigin{};
    int lastCount=-1;
    unsigned lastRange{};
    HGDIOBJ original;
    RECT previousStats{};
    std::optional<HeroProgress> displayedXp;
    // Keep new fields after displayedXp for ExperienceBar 0.1.x.
    std::optional<HeroVitals> displayedVitals;
    Draw experience{},utilities{};
    HudSurface* output{};
    std::wstring lastCounter;

    void clearRegion(const RECT& area) {
        auto* pixels=static_cast<uint32_t*>(bits);
        for (LONG row=area.top;row<area.bottom;++row)
            std::fill(pixels+row*width+area.left,pixels+row*width+area.right,0u);
    }

    static bool coversMonitor(HWND game) {
        RECT area{};
        MONITORINFO monitor{sizeof(MONITORINFO)};
        if (!GetClientRect(game,&area) ||
            !GetMonitorInfoW(MonitorFromWindow(game,MONITOR_DEFAULTTONULL),&monitor)) return false;
        MapWindowPoints(game,nullptr,reinterpret_cast<POINT*>(&area),2);
        return EqualRect(&area,&monitor.rcMonitor);
    }

    // Keep exclusive fullscreen in the foreground. Only queued game input is
    // redirected, so the pause controller can still send Escape synchronously.
    static constexpr auto panelProperty=L"AdanosCore.Panel";
    static LRESULT CALLBACK panelMessage(int code,WPARAM mode,LPARAM data) {
        if (code==HC_ACTION && mode==PM_REMOVE) {
            auto& msg=*reinterpret_cast<MSG*>(data);
            const auto id=msg.message;
            if ((id>=WM_MOUSEFIRST && id<=WM_MOUSELAST) || id==WM_KEYDOWN || id==WM_KEYUP ||
                ((id==WM_SYSKEYDOWN || id==WM_SYSKEYUP) && msg.wParam!=VK_F4 && msg.wParam!=VK_TAB)) {
                if (auto target=static_cast<HWND>(GetPropW(msg.hwnd,panelProperty))) {
                    if (PostMessageW(target,id,msg.wParam,msg.lParam)) msg.message=WM_NULL;
                }
            }
        }
        return CallNextHookEx(nullptr,code,mode,data);
    }

    static LRESULT CALLBACK windowProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp) {
        auto* hud=reinterpret_cast<Hud*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        if (hud && hud->panelGame) {
            auto& controls=hud->ui;
            int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
            switch (message) {
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
                if (wp==VK_ESCAPE) {
                    controls.escapeHeld=true;
                    return 0;
                }
                if (hud->activeSettings && controls.binding) {
                    if (wp<256 && !(lp&(1L<<30)) && wp!=VK_SHIFT && wp!=VK_CONTROL && wp!=VK_MENU) {
                        auto mods=modifiers(GetAsyncKeyState(VK_CONTROL)<0,GetAsyncKeyState(VK_SHIFT)<0,GetAsyncKeyState(VK_MENU)<0);
                        controls.held[wp]=true;
                        controls.bindKey(*hud->activeSettings,unsigned(wp)|mods);
                    }
                    return 0;
                }
                break;
            case WM_KEYUP:
            case WM_SYSKEYUP:
                // Wait for release so the game's Escape handler can resume once.
                if (wp==VK_ESCAPE) {
                    if (controls.escapeHeld) controls.releaseEscape();
                    return 0;
                }
                break;
            case WM_RBUTTONDOWN:
                if (!hud->activeSettings) controls.chooseTarget(x,y);
                return 0;
            case WM_LBUTTONDOWN:
                if (hud->activeSettings) controls.settingsClick(*hud->activeSettings,x,y);
                else controls.mouseDown(x,y);
                if (controls.dragging && !hud->fullscreen) SetCapture(hwnd);
                return 0;
            case WM_MOUSEMOVE:
                controls.mouseMove(x,y);
                return 0;
            case WM_LBUTTONUP:
                controls.mouseMove(x,y);
                if (GetCapture()==hwnd) ReleaseCapture();
                controls.dragging=false;
                return 0;
            case WM_CAPTURECHANGED:
                controls.dragging=false;
                return 0;
            case WM_MOUSEWHEEL: {
                POINT pt{x,y};
                if (!ScreenToClient(hud->fullscreen ? hud->panelGame : hwnd,&pt)) return 0;
                int delta=GET_WHEEL_DELTA_WPARAM(wp);
                if (hud->activeSettings) controls.settingsWheel(*hud->activeSettings,pt.x,pt.y,delta);
                else controls.mouseWheel(pt.x,pt.y,delta);
                return 0;
            }
            }
        }
        if (message==WM_CLOSE) {
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd,message,wp,lp);
    }

    void panelInput(HWND game,Options* settings=nullptr,bool full=false) {
        if (panelGame==game && activeSettings==settings && fullscreen==full) return;
        HWND previous=panelGame;
        panelGame=game;
        activeSettings=settings;
        if (GetCapture()==window) ReleaseCapture();
        ui.dragging=false;
        ui.binding=ui.conflict=false;
        ui.wheel=0;
        ui.wheelRow=-1;
        ui.mouseX=ui.mouseY=-1;
        if (previous==game && fullscreen==full) return;
        if (inputHook) {
            RemovePropW(previous,panelProperty);
            UnhookWindowsHookEx(inputHook);
            inputHook=nullptr;
        }
        fullscreen=full;
        if (full) {
            DWORD pid{};
            DWORD thread=GetWindowThreadProcessId(game,&pid);
            if (thread && pid==GetCurrentProcessId() && SetPropW(game,panelProperty,window)) {
                inputHook=SetWindowsHookExW(WH_GETMESSAGE,panelMessage,nullptr,thread);
                if (!inputHook) RemovePropW(game,panelProperty);
            }
        }
        SetWindowLongPtrW(window,GWL_EXSTYLE,game && !full ? baseStyle : passiveStyle);
        SetWindowPos(window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
        if (game && !full) {
            if (GetForegroundWindow()==game) SetForegroundWindow(window);
        } else if (GetForegroundWindow()==window && IsWindow(previous)) SetForegroundWindow(previous);
    }
    void label(Gdiplus::Graphics& g, const Gdiplus::Font& font, int x,int y,
               COLORREF color,const wchar_t* value,BYTE alpha,bool centered=true) {
        using namespace Gdiplus;
        const auto* format=centered ? &center : StringFormat::GenericDefault();
        SolidBrush shadow(Color(BYTE(alpha*3/4),0,0,0));
        SolidBrush ink(Color(alpha,GetRValue(color),GetGValue(color),GetBValue(color)));
        g.DrawString(value,-1,&font,PointF(float(x),float(y+1)),format,&shadow);
        g.DrawString(value,-1,&font,PointF(float(x),float(y)),format,&ink);
    }
public:
    std::wstring counter;
    Draw focusDraw{};
    std::optional<Vital> displayedFocus;
    RECT previousFocus{};
private:
    HHOOK inputHook{};
    bool fullscreen{};
public:
    bool needsRefresh(HWND game) const {
        RECT client{};
        POINT origin{};
        return lastCount<0 || !GetClientRect(game,&client) || !ClientToScreen(game,&origin) ||
               client.right!=width || client.bottom!=height ||
               origin.x!=previousOrigin.x || origin.y!=previousOrigin.y;
    }
    void route(HudSurface* next) {
        if (next==output) return;
        if (output) output->hide();
        output=next;
        lastCount=-1;
        counter.clear();
        lastCounter.clear();
        // Reset WS_EX_LAYERED before returning from constant alpha to UpdateLayeredWindow.
        auto style=GetWindowLongPtrW(window,GWL_EXSTYLE);
        SetWindowLongPtrW(window,GWL_EXSTYLE,style & ~LONG_PTR(WS_EX_LAYERED));
        SetWindowLongPtrW(window,GWL_EXSTYLE,style);
        if (output) SetLayeredWindowAttributes(window,0,1,LWA_ALPHA);
    }
    void drawLocator(Frame& frame,bool late=false);
    void drawMap(Frame& frame,bool late=false);
    const std::optional<HeroProgress>& experienceValues() const { return displayedXp; }
    const std::optional<HeroVitals>& vitalValues() const { return displayedVitals; }
    Hud(const Scenery& scene,const std::filesystem::path& gui,Controls& controls,
        Features plugins,HINSTANCE module=GetModuleHandleW(nullptr),Draw xp=nullptr,Draw bars=nullptr)
        :features(plugins),scenery(scene),atlas(scene,gui),ui(controls),owner(module),experience(xp),utilities(bars) {
        WNDCLASSW cls{};
        cls.lpfnWndProc=windowProc;
        cls.hInstance=owner;
        cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        cls.hbrBackground=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        cls.lpszClassName=L"AdanosVobLocator";
        RegisterClassW(&cls);
        window=CreateWindowExW(passiveStyle,cls.lpszClassName,L"Adanos VobLocator",WS_POPUP,
            0,0,1,1,nullptr,nullptr,cls.hInstance,nullptr);
        SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
        original=GetCurrentObject(dc,OBJ_BITMAP);
        center.SetAlignment(Gdiplus::StringAlignmentCenter);
        center.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    }
    ~Hud() {
        if (output) output->hide();
        panelInput(nullptr);
        DestroyWindow(window);
        UnregisterClassW(L"AdanosVobLocator",owner);
        DeleteDC(dc);
        DeleteObject(buffer);
    }
    // API 1 plug-ins can draw icons directly, so initialize WIC before their first frame.
    void prepareIcons() { atlas.prepare(); }
    HWND foregroundGame() const {
        HWND active=GetForegroundWindow();
        return active==window ? panelGame : active;
    }
    void hide() {
        if (output) output->hide();
        panelInput(nullptr);
        lastCount=-1;
        if (IsWindowVisible(window)) ShowWindow(window,SW_HIDE);
    }
    bool draw(HWND game,const Reader& world,Options& options,const Camera* camera,HudValues stats={},
              const wchar_t* locatorNotice=nullptr) {
        RECT rect{};
        POINT origin{};
        if (!GetClientRect(game,&rect) || !ClientToScreen(game,&origin) || rect.right<1 || rect.bottom<1)
            return false;
        if (output) output->begin();
        if (width!=rect.right || height!=rect.bottom) {
            SelectObject(dc,original);
            if (buffer) DeleteObject(buffer);
            BITMAPINFO info{};
            info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth=rect.right;
            info.bmiHeader.biHeight=-rect.bottom;
            info.bmiHeader.biPlanes=1;
            info.bmiHeader.biBitCount=32;
            buffer=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
            if (!buffer) return false;
            SelectObject(dc,buffer);
            width=rect.right;
            height=rect.bottom;
            lastCount=-1;
            previousIcons={};
        }
        if (ui.panel!=Panel::None) stats={};
        if (!experience || !options.showExperience()) stats.progress.reset();
        if (!utilities || !options.showUtilities()) stats.vitals.reset();
        if (!focusDraw || !options[UiEnabled] || !options[UiFocus]) stats.focus.reset();
        const bool locatorStatus=features.locator && ui.panel==Panel::None && ui.showMarkers && options[Status];
        if (!locatorStatus) locatorNotice=nullptr;
        bool worldView=(camera || stats || !counter.empty() || locatorNotice) && ui.panel==Panel::None;
        bool partial=worldView && lastCount>=0 && origin.x==previousOrigin.x && origin.y==previousOrigin.y;
        RECT statusArea{0,0,std::min(840L,rect.right),std::min(90L,rect.bottom)};
        RECT current{};
        if (partial) {
            clearRegion(previousIcons);
            clearRegion(statusArea);
        }
        Gdiplus::Bitmap layer(width,height,width*4,PixelFormat32bppPARGB,static_cast<BYTE*>(bits));
        Gdiplus::Graphics g(&layer);
        // Keep mouse ownership across brief interruptions in the camera feed.
        bool interactive=ui.panel==Panel::Settings ||
            (ui.panel==Panel::Map && (camera || (panelGame && !activeSettings)) && width>=614 && height>=376);
        // A fully transparent layered pixel passes mouse clicks through to the game.
        if (!partial) g.Clear(Gdiplus::Color(interactive ? 48 : 0,0,0,0));
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        int count=0;
        // Keep stationary numbers out of the moving marker bounds.
        RECT statsDirty{},overlap{};
        bool changed=stats.progress!=displayedXp || stats.vitals!=displayedVitals;
        if (!partial || changed || IntersectRect(&overlap,&previousIcons,&previousStats) ||
            IntersectRect(&overlap,&statusArea,&previousStats)) {
            if (partial) clearRegion(previousStats);
            RECT area{};
            displayedXp=stats.progress;
            displayedVitals=stats.vitals;
            auto paint=[&](Draw callback) {
                RECT bounds{};
                int unused=0;
                Frame frame{*this,g,world,options,camera,bounds,unused};
                auto saved=g.Save();
                callback(frame);
                g.Restore(saved);
                UnionRect(&area,&area,&bounds);
            };
            if (displayedXp) paint(experience);
            if (displayedVitals) paint(utilities);
            IntersectRect(&area,&area,&rect);
            if (changed) UnionRect(&statsDirty,&previousStats,&area);
            previousStats=area;
        }
        // Keep top and bottom labels separate when the hero and NPC both take damage.
        RECT focusDirty{};
        const bool focusChanged=displayedFocus!=stats.focus;
        if (!partial || focusChanged || IntersectRect(&overlap,&previousIcons,&previousFocus) ||
            IntersectRect(&overlap,&statsDirty,&previousFocus) || IntersectRect(&overlap,&statusArea,&previousFocus)) {
            if (partial) clearRegion(previousFocus);
            RECT area{};
            displayedFocus=stats.focus;
            if (stats.focus) {
                int unused=0;
                Frame frame{*this,g,world,options,camera,area,unused};
                auto saved=g.Save();
                focusDraw(frame);
                g.Restore(saved);
                IntersectRect(&area,&area,&rect);
            }
            if (focusChanged) UnionRect(&focusDirty,&previousFocus,&area);
            previousFocus=area;
        }
        if (interactive) {
            POINT cursor;
            if (GetCursorPos(&cursor) && !ui.dragging) ui.mouseMove(cursor.x-origin.x,cursor.y-origin.y);
        }
        if (ui.panel==Panel::Settings) {
            panels.settings(g,height,ui.current(options),ui,!scenery.grids.empty(),world.player.has_value());
        } else if (camera) {
            Frame frame{*this,g,world,options,camera,current,count};
            if (ui.panel==Panel::None && ui.showMarkers && features.locator) features.locator(frame);
            if (features.map && (interactive || (ui.panel==Panel::None && ui.target))) features.map(frame);
        }
        if (locatorNotice) {
            label(g,labels,18,39,RGB(255,231,173),locatorNotice,245,false);
            // Erase the notice on the first normal frame even with zero markers.
            UnionRect(&current,&current,&statusArea);
        } else if ((camera && locatorStatus) ||
            (!camera && !stats && counter.empty() && ui.panel!=Panel::Settings && (ui.panel==Panel::Map || !features.locator))) {
            wchar_t text[96];
            if (camera) swprintf_s(text,L"VobLocator    %u m    |    %d",options[Range]/100,count);
            else wcscpy_s(text,tr(L"Adanos    |    czekam na świat gry",L"Adanos    |    waiting for the game world"));
            label(g,labels,18,39,RGB(255,231,173),text,200,false);
        }
        if (!counter.empty()) {
            Gdiplus::RectF extent;
            g.MeasureString(counter.c_str(),-1,&labels,Gdiplus::PointF{},&extent);
            Gdiplus::SolidBrush strip(Gdiplus::Color(218,0,0,0));
            int top=output ? 12 : 62;
            g.FillRectangle(&strip,16,top,int(extent.Width)+18,23);
            label(g,labels,24,top+3,RGB(255,230,167),counter.c_str(),255,false);
        }
        g.Flush(Gdiplus::FlushIntentionSync);
        SIZE pixels{width,height};
        POINT zero{};
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        // Include old positions to erase moving or removed markers. The counter
        // only expands the dirty region when its text changes.
        IntersectRect(&current,&current,&rect);
        RECT dirty{};
        UnionRect(&dirty,&previousIcons,&current);
        UnionRect(&dirty,&dirty,&focusDirty);
        if (!output) UnionRect(&dirty,&dirty,&statsDirty);
        if (counter!=lastCounter || (options[Status] && (lastCount!=count || lastRange!=options[Range])))
            UnionRect(&dirty,&dirty,&statusArea);
        lastCounter=counter;
        const bool full=interactive && coversMonitor(game);
        if (output) {
            output->publish(bits,width,height,partial ? dirty : rect,partial ? statsDirty : RECT{},
                            mapDisplay ? mapDisplay->scale() : 1.f);
            // Only interactive panels need a nearly invisible mouse/keyboard target.
            if (interactive && !full) SetWindowPos(window,HWND_TOPMOST,origin.x,origin.y,width,height,SWP_NOACTIVATE);
            else if (IsWindowVisible(window)) ShowWindow(window,SW_HIDE);
        } else if (!partial || !IsRectEmpty(&dirty)) {
            UPDATELAYEREDWINDOWINFO update{sizeof(update),nullptr,&origin,&pixels,dc,&zero,0,&blend,
                                           ULW_ALPHA,partial ? &dirty : nullptr};
            if (!UpdateLayeredWindowIndirect(window,&update)) return false;
        }
        previousOrigin=origin;
        previousIcons=current;
        lastCount=worldView ? count : -1;
        lastRange=options[Range];
        if ((!output || (interactive && !full)) && !IsWindowVisible(window)) ShowWindow(window,SW_SHOWNOACTIVATE);
        panelInput(interactive ? game : nullptr,ui.panel==Panel::Settings ? &options : nullptr,full);
        return true;
    }
};
} // namespace adanos
