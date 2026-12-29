// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <vector>
#include "World.h"

namespace adanos {

struct WorldIcon {
    Vec3 point{};
    float rise{},gap{},minimum{};
    uint32_t pose=UINT32_MAX,id{};
    bool dead{},center{};
    bool project(const Camera& camera,int width,int height,float& x,float& y) const {
        if (!camera.project(point,width,height,x,y)) return false;
        // A negative gap identifies a tile of a projected silhouette. Keep its
        // pixel offset relative to the live anchor, even between HUD updates.
        if (gap<0) {
            x+=rise;
            y+=minimum;
        } else if (gap>0) {
            float tx,ty;
            if (camera.project(point+Vec3{0,rise,0},width,height,tx,ty)) {
                x=tx;
                y=std::min(y,ty);
            }
            y=std::max(minimum,y-gap);
        }
        return true;
    }
};

// The worker paints local sprites. Present places them with the current view.
struct IconBatch {
    static constexpr int cell=80, columns=16, stride=cell*columns, capacity=256, centerY=34;
    std::vector<uint32_t> atlas;
    std::vector<WorldIcon> icons;
    Camera camera{};
    uintptr_t view{},poses{};
    static int rows(int count) { return (count+columns-1)/columns*cell; }
};

// World positions are fixed. A travelling pulse changes the light, not the route.
struct TrailDot {
    Vec3 point;
    float metres,fade;
    struct Sprite { float x,y,radius,opacity; };
    static constexpr unsigned capacity=128;
    static float phase() {
        using Clock=std::chrono::steady_clock;
        static const auto epoch=Clock::now();
        return float(std::fmod(std::chrono::duration<double>(Clock::now()-epoch).count(),2.0));
    }
    bool project(const Camera& camera,int width,int height,float seconds,Sprite& out,float size=1.f) const {
        if (!camera.project(point,width,height,out.x,out.y)) return false;
        float depth=camera.axis(3).dot(point)+camera.m[15];
        float scale=.5f*height*std::sqrt(camera.axis(1).squared())/depth;
        out.radius=size*std::clamp(scale*.12f,2.f,std::max(2.f,height*.018f));
        float pulse=.5f+.5f*std::cos(6.2831853f*(metres/2.8f-seconds*.5f));
        out.opacity=fade*(.32f+.27f*pulse*pulse);
        return out.opacity>0;
    }
};

// The HUD thread owns the DIB. Present can copy it only between paint calls.
struct HudSurface {
    std::atomic<HWND> requested{},connected{};
    std::atomic<ULONGLONG> lastPresent{};
    std::mutex lock;
    const void* pixels{};
    int width{},height{};
    RECT dirty{};
    bool visible{};
    IconBatch staging,front;
    uint64_t revision{};
    RECT statsDirty{};
    uint64_t artworkRevision{};
    std::vector<TrailDot> pendingTrail,trail;
    float trailScale=1.f;

    void begin() {
        if (!staging.icons.empty())
            std::fill_n(staging.atlas.begin(),IconBatch::stride*IconBatch::rows(int(staging.icons.size())),0u);
        staging.icons.clear();
        pendingTrail.clear();
        std::lock_guard guard(lock);
        pixels=nullptr;
    }
    void publish(const void* data,int w,int h,RECT changed,RECT stats={},float scale=1.f) {
        // Only the worker changes the atlases. Compare before taking the Present lock.
        auto count=staging.icons.size();
        auto words=size_t(IconBatch::rows(int(count)))*IconBatch::stride;
        bool artworkChanged=count!=front.icons.size() || words>staging.atlas.size() ||
            words>front.atlas.size() || (words && !std::equal(staging.atlas.begin(),
                staging.atlas.begin()+words,front.atlas.begin()));
        std::lock_guard guard(lock);
        if (!visible || w!=width || h!=height) {
            dirty={0,0,w,h};
            statsDirty={};
        } else {
            UnionRect(&dirty,&dirty,&changed);
            UnionRect(&statsDirty,&statsDirty,&stats);
        }
        if (artworkChanged) ++artworkRevision;
        width=w;
        height=h;
        pixels=data;
        std::swap(staging,front);
        trail.swap(pendingTrail);
        trailScale=scale;
        ++revision;
        visible=true;
    }
    void hide() {
        std::lock_guard guard(lock);
        pixels=nullptr;
        visible=false;
    }
};

} // namespace adanos
