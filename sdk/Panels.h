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
        line(g,x+18,y+13,heading,gold,L"Wtyczki");
        int hoverTab=layout.tabAt(ui.mouseX,ui.mouseY);
        for (int n=0;n<TabCount;++n) {
            if (!ui.installed(Plugin(n))) continue;
            int left=layout.tabLeft(n);
            bool selected=n==ui.tab;
            SolidBrush fill(selected ? Color(255,87,68,34) :
                            n==hoverTab ? Color(255,55,65,68) : Color(255,35,43,47));
            g.FillRectangle(&fill,left,y+48,layout.tabWidth-2,32);
            line(g,left+14,y+53,body,selected?gold:text,pluginNames[n]);
        }
        line(g,x+18,y+84,caption,muted,L"Tab   Zmień wtyczkę            Esc / F6   Zamknij");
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
            line(g,x+18,baseline,body,slot==ui.selected || slot==hot?gold:text,rows[i].label);
            if (isShortcut(i)) {
                line(g,x+218,baseline,caption,gold,ui.binding ? L"Naciśnij skrót…" : options.valueText(i));
                continue;
            }
            for (int left:{layout.minus,layout.plus}) {
                bool hover=hot==slot && ui.mouseX>=left && ui.mouseX<left+layout.button;
                button(left,top,gap-1,left==layout.minus?L"−":L"+",hover);
            }
            line(g,x+315,baseline,body,options[i]?gold:muted,options.valueText(i));
        }
        auto note=options.saveFailed ? L"Błąd zapisu INI" :
            ui.binding ? (ui.conflict ? L"Skrót zajęty lub niedostępny. Wybierz inny." :
                          L"Naciśnij klawisz lub kombinację. Esc anuluje przypisanie.") :
            ui.tab==TimeTab ? L"Kliknij skrót, aby go zmienić. Gra zawsze startuje z ×1." :
            ui.tab==MapTab ? L"Zmiany zapisują się w ItemMap.ini" :
            ui.tab==FpsTab ? L"Zmiany zapisują się w AdanosFPS.ini" :
            !scenery ? L"Brak indeksu VobLocator.dat" :
            !player ? L"Oczekiwanie na pozycję postaci" : L"Zmiany zapisują się w VobLocator.ini";
        line(g,x+18,y+h-53,caption,muted,note);
        line(g,x+18,y+h-31,caption,gold,ui.pauseLabel());
        line(g,x+255,y+h-31,caption,muted,profile::label);
    }

    void map(Gdiplus::Graphics& g,int width,int height,Controls& ui,const Reader& world,
             const Camera& camera,Atlas& atlas,const Options& options,const Scenery& scene);
};
} // namespace adanos
