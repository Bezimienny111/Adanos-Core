// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Atlas.h"
#include "Controls.h"
#include "Reader.h"

namespace adanos {

inline void chestFrame(Gdiplus::Graphics& g,Category kind,int x,int y,int side,BYTE alpha) {
    auto c=styles[kind].color;
    Gdiplus::Pen outline(Gdiplus::Color(alpha,22,17,13),4);
    Gdiplus::Pen border(Gdiplus::Color(alpha,GetRValue(c),GetGValue(c),GetBValue(c)),2);
    Gdiplus::Rect box(x-side/2,y-side/2,side,side);
    g.DrawRectangle(&outline,box);
    g.DrawRectangle(&border,box);
}

class Panels {
    struct MapKey {
        const Reader* world{};
        uint64_t revision{};
        int size{},span{},left{},top{},filter{},side{};
        bool images{}, hideEmpty{}, hideUsed{};
        bool operator==(const MapKey&) const=default;
    };
    MapKey cached{};
    std::vector<uint32_t> mapPixels;
    bool hasMap{};

    // The points are opaque, with a dark one-pixel rim. Avoid thousands of
    // separate GDI+ pens, brushes and ellipse calls when zoomed out.
    void dot(int x,int y,int radius,COLORREF color,int size) {
        uint32_t ink=0xff000000u|(GetRValue(color)<<16)|(GetGValue(color)<<8)|GetBValue(color);
        for (int dy=std::max(-radius,-y);dy<=std::min(radius,size-1-y);++dy) {
            auto* row=mapPixels.data()+(y+dy)*size+x;
            for (int dx=std::max(-radius,-x);dx<=std::min(radius,size-1-x);++dx) {
                int d=dx*dx+dy*dy;
                if (d<=radius*radius) row[dx]=d<=(radius-1)*(radius-1) ? ink : 0xff181410u;
            }
        }
    }
    Gdiplus::Font heading{L"Georgia",22,Gdiplus::FontStyleBold,Gdiplus::UnitPixel};
    Gdiplus::Font body{L"Segoe UI",15,Gdiplus::FontStyleRegular,Gdiplus::UnitPixel};
    Gdiplus::Font caption{L"Segoe UI",13,Gdiplus::FontStyleRegular,Gdiplus::UnitPixel};
    const Gdiplus::Color gold{255,240,201,125}, text{255,238,238,226}, muted{255,166,178,180};
    static void line(Gdiplus::Graphics& g,int x,int y,const Gdiplus::Font& font,
                     Gdiplus::Color color,const std::wstring& value) {
        Gdiplus::SolidBrush ink(color);
        g.DrawString(value.c_str(),-1,&font,Gdiplus::PointF(float(x),float(y)),&ink);
    }
    static void panel(Gdiplus::Graphics& g,int x,int y,int w,int h) {
        Gdiplus::SolidBrush background(Gdiplus::Color(237,15,22,27));
        Gdiplus::Pen edge(Gdiplus::Color(220,173,140,83),1);
        g.FillRectangle(&background,x,y,w,h);
        g.DrawRectangle(&edge,x,y,w,h);
    }

    void pageButtons(Gdiplus::Graphics& g,const Pages& p,int x,int y) {
        if (p.pages<=1) return;
        Gdiplus::SolidBrush fill(Gdiplus::Color(255,47,55,59));
        for (int dx:{0,82}) {
            g.FillRectangle(&fill,x+dx,y,28,28);
            line(g,x+dx+7,y+2,body,gold,dx ? L"▶" : L"◀");
        }
        line(g,x+36,y+4,caption,text,std::to_wstring(p.page+1)+L" / "+std::to_wstring(p.pages));
    }
public:
    void settings(Gdiplus::Graphics& g,int height,const Options& options,Controls& ui,
                  bool scenery,bool player) {
        using namespace Gdiplus;
        ui.settings=SettingsLayout(height,ui.selected,ui.tab,ui.available);
        const auto& layout=ui.settings;
        int h=layout.height,x=layout.x,y=layout.y,gap=layout.gap;
        int hot=layout.rowAt(ui.mouseX,ui.mouseY);
        panel(g,x,y,layout.width,h);
        auto button=[&](int left,int top,int size,const wchar_t* symbol,bool hover) {
            SolidBrush fill(hover ? Color(255,126,91,42) : Color(255,47,55,59));
            g.FillRectangle(&fill,left,top,layout.button,size);
            line(g,left+9,top+(size-21)/2,body,hover?text:gold,symbol);
        };
        button(layout.plus,y+10,32,L"×",layout.closeAt(ui.mouseX,ui.mouseY));
        pageButtons(g,layout,layout.arrows,y+12);
        line(g,x+18,y+13,heading,gold,tr(L"Wtyczki",L"Plugins"));
        const auto hoverLanguage=layout.languageAt(ui.mouseX,ui.mouseY);
        constexpr const wchar_t* choices[]{L"Auto",L"PL",L"EN"};
        for (int i=0;i<3;++i) {
            const int left=layout.languageLeft+i*layout.languageWidth;
            bool selected=languageMenu.mode==LanguageMode(i);
            SolidBrush fill(selected ? Color(255,87,68,34) :
                            hoverLanguage==LanguageMode(i) ? Color(255,76,67,48) : Color(255,35,43,47));
            g.FillRectangle(&fill,left,y+12,layout.languageWidth-2,28);
            line(g,left+(i ? 9 : 3),y+17,caption,selected ? gold : text,choices[i]);
        }
        int hoverTab=layout.tabAt(ui.mouseX,ui.mouseY);
        for (int n=0;n<MenuTabCount;++n) {
            if (!ui.installed(Plugin(n))) continue;
            int left=layout.tabLeft(n);
            bool selected=n==ui.tab;
            SolidBrush fill(selected ? Color(255,87,68,34) :
                            n==hoverTab ? Color(255,55,65,68) : Color(255,35,43,47));
            g.FillRectangle(&fill,left,y+48,layout.tabWidth-2,32);
            auto title=layout.tabWidth<80 && n==LocatorTab ? L"Locator" : pluginNames[n].get();
            if (layout.tabWidth<70 && n==MapTab) title=tr(L"Mapa",L"Map");
            line(g,left+(layout.tabWidth<100 ? 4 : 14),y+53,layout.tabWidth<100 ? caption : body,selected?gold:text,title);
        }
        line(g,x+18,y+84,caption,muted,tr(L"Tab   Zmień wtyczkę            Esc / F6   Zamknij",L"Tab   Switch plugin            Esc / F6   Close"));
        for (int slot=layout.start;slot<layout.end;++slot) {
            int top=layout.top(slot);
            int i=layout.option(slot);
            if (slot==ui.selected || slot==hot) {
                SolidBrush fill(slot==hot ? Color(255,76,67,48) : Color(255,44,51,55));
                g.FillRectangle(&fill,x+10,top,layout.width-20,gap-1);
            }
            if (i==Buildings || i==Filters) {
                Pen rule(Color(100,185,158,104));
                g.DrawLine(&rule,x+12,top-1,x+layout.width-12,top-1);
            }
            int baseline=top+(gap-21)/2;
            line(g,x+18,baseline,body,slot==ui.selected || slot==hot?gold:text,rows[i].label.get());
            if (i==XpReset) {
                line(g,x+286,baseline,caption,gold,tr(L"Kliknij lub Enter",L"Click or Enter"));
                continue;
            }
            if (isShortcut(i)) {
                line(g,x+218,baseline,caption,gold,ui.binding ? tr(L"Naciśnij skrót…",L"Press hotkey…") : options.valueText(i));
                continue;
            }
            for (int left:{layout.minus,layout.plus}) {
                bool hover=hot==slot && ui.mouseX>=left && ui.mouseX<left+layout.button;
                button(left,top,gap-1,left==layout.minus?L"−":L"+",hover);
            }
            line(g,x+315,baseline,body,options[i]?gold:muted,options.valueText(i));
        }
        auto note=languageMenu.saveFailed ? tr(L"Nie zapisano języka w AdanosCore.ini",L"Could not save language to AdanosCore.ini") :
            hoverLanguage ? tr(L"Język wtyczek. Auto wybiera język tekstów gry.",L"Plugin language. Auto follows the game text language.") :
            options.saveFailed ? tr(L"Błąd zapisu INI",L"Could not save INI file") :
            ui.binding ? (ui.conflict ? tr(L"Skrót zajęty lub niedostępny. Wybierz inny.",L"Hotkey in use or unavailable. Choose another.") :
                          tr(L"Naciśnij klawisz lub kombinację. Esc anuluje przypisanie.",L"Press a key or combination. Esc cancels.")) :
            ui.tab==CoreTab ? tr(L"FPS i diagnostyka, Locator, zadanie i AutoLoot.",L"FPS and metrics, Locator, quest and AutoLoot.") :
            ui.tab==LootTab ? tr(L"Automat startuje wyłączony. PPM obsługuje też gra.",L"Auto loot starts off. The game also uses right-click.") :
            ui.tab==UtilitiesTab ? tr(L"Dopasuj napisy do układu gry. Paski pozostają na miejscu.",L"Match labels to the layout. Bars stay in place.") :
            ui.tab==XpTab ? tr(L"Auto: nad skrótami. Zmień X lub Y, by przesunąć pasek.",L"Auto places it above the hotbar. Adjust X or Y to move it.") :
            ui.tab==TimeTab ? tr(L"Kliknij skrót, aby go zmienić. Gra zawsze startuje z ×1.",L"Click the hotkey to change it. The game starts at ×1.") :
            ui.tab==MapTab ? tr(L"Zmiany zapisują się w ItemMap.ini",L"Settings saved in ItemMap.ini") :
            ui.tab==FpsTab ? tr(L"Zmiany zapisują się w AdanosFPS.ini",L"Settings saved in AdanosFPS.ini") :
            !scenery && options[Buildings] ? tr(L"Brak danych o zasłanianiu przez budynki",L"Building occlusion data unavailable") :
            !player ? tr(L"Oczekiwanie na pozycję postaci",L"Waiting for player position") : tr(L"Zmiany zapisują się w VobLocator.ini",L"Settings saved in VobLocator.ini");
        line(g,x+18,y+h-53,caption,muted,note);
        line(g,x+18,y+h-31,caption,gold,ui.pauseLabel());
        line(g,x+255,y+h-31,caption,muted,profile::label);
    }

    void map(Gdiplus::Graphics& g,int width,int height,Controls& ui,const Reader& world,
             const Camera& camera,Atlas& atlas,const Options& options,const Scenery& scene);
};
} // namespace adanos
