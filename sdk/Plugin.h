// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Controls.h"
#include "AdanosProfile.h"

namespace adanos {
#ifdef ADANOS_PLUGIN
extern "C" __declspec(dllexport) inline void SetAdanosLanguageV1(unsigned english) {
    englishUI=english!=0;
}
#endif

class Hud;
class Reader;
struct Camera;
struct Frame;
using Draw=void(*)(Frame&);

struct PluginV1 {
    unsigned size=sizeof(PluginV1);
    unsigned abi=1;
    const char* engine=ADANOS_SHA256;
    Plugin tab;
    Draw draw=nullptr;
    void (*countFrame)()=nullptr;
    void (*counter)(HINSTANCE owner,bool visible,unsigned speed)=nullptr;
    unsigned (*time)(FpsSettings& settings)=nullptr;
};
using Query=const PluginV1*(*)();

struct Features {
    Draw locator{},map{};
    void (*countFrame)(){};
    void (*counter)(HINSTANCE,bool,unsigned){};
    unsigned (*time)(FpsSettings&){};
    unsigned mask() const {
        return (locator ? 1u<<LocatorTab : 0) | (map ? 1u<<MapTab : 0) |
               (time ? 1u<<TimeTab : 0) | (counter ? 1u<<FpsTab : 0);
    }
};
} // namespace adanos
