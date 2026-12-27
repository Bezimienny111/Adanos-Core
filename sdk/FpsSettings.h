// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Language.h"

#include <windows.h>
#include <atomic>
#include <algorithm>
#include <string>

namespace adanos {

constexpr unsigned ctrlKey=0x100,shiftKey=0x200,altKey=0x400;
constexpr unsigned defaultShortcut=ctrlKey|VK_OEM_PLUS;

inline unsigned modifiers(bool ctrl,bool shift,bool alt) {
    return (ctrl ? ctrlKey : 0) | (shift ? shiftKey : 0) | (alt ? altKey : 0);
}

inline bool allowedShortcut(unsigned shortcut) {
    unsigned key=shortcut&255;
    if (shortcut>0x7ff || key==VK_F6 || key==VK_F7 || key=='Y' || key==VK_ESCAPE ||
        key==VK_TAB || key==VK_DELETE || key==VK_LWIN || key==VK_RWIN ||
        (key==VK_END && (shortcut&(ctrlKey|shiftKey))==(ctrlKey|shiftKey)) ||
        (key==VK_F4 && (shortcut&altKey)) ||
        ((key==VK_OEM_PLUS || key==VK_OEM_MINUS) && (shortcut&shiftKey))) return false;
    return key==VK_BACK || key==VK_RETURN || (key>=VK_SPACE && key<=VK_DOWN) ||
           (key>='0' && key<='9') || (key>='A' && key<='Z') ||
           (key>=VK_NUMPAD0 && key<=VK_F24) || (key>=VK_OEM_1 && key<=VK_OEM_3) ||
           (key>=VK_OEM_4 && key<=VK_OEM_8) || key==VK_OEM_102;
}

inline std::wstring shortcutText(unsigned shortcut) {
    std::wstring result;
    if (shortcut&ctrlKey) result+=L"Ctrl + ";
    if (shortcut&shiftKey) result+=L"Shift + ";
    if (shortcut&altKey) result+=L"Alt + ";
    unsigned key=shortcut&255;
    if (key==VK_OEM_PLUS) return result+L"=";
    if (key==VK_OEM_MINUS) return result+L"−";
    UINT scan=MapVirtualKeyW(key,MAPVK_VK_TO_VSC_EX);
    wchar_t text[64]{};
    LONG data=LONG((scan&255)<<16) | (scan>255 ? 1<<24 : 0);
    if (GetKeyNameTextW(data,text,64)) return result+text;
    return result+L"VK "+std::to_wstring(key);
}

inline std::wstring rateText(unsigned tenths) {
    std::wstring label=L"×"+std::to_wstring(tenths/10);
    if (tenths%10) label+=tr(L",",L".")+std::to_wstring(tenths%10);
    return label;
}

// Shared by the HUD worker and the presentation callback.
struct FpsSettings {
    std::atomic<unsigned> active{0},rate{15},shortcut{defaultShortcut},visible{1};

    void load(const wchar_t* path,const wchar_t* fpsPath=nullptr) {
        auto key=GetPrivateProfileIntW(L"Time",L"Shortcut",int(shortcut.load()),path);
        shortcut=allowedShortcut(key) ? key : defaultShortcut;
        rate=std::clamp(GetPrivateProfileIntW(L"Time",L"RateTenths",int(rate.load()),path),11u,20u);
        visible=GetPrivateProfileIntW(L"Time",L"ShowFPS",int(visible.load()),fpsPath ? fpsPath : path)!=0;
    }
};

} // namespace adanos
