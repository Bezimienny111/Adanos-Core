// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "HudSurface.h"
#include <d3d12.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <utility>
#include <cstring>

namespace adanos {

// All GPU objects belong to one swap chain. No reference to a game's back buffer
// survives Present. The worker's premultiplied BGRA pixels are blended as-is.
class GpuHud {
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    struct Slot {
        Ptr<ID3D12CommandAllocator> commands;
        Ptr<ID3D12Resource> upload;
        uint64_t last{};
    };
    Slot slots[3];
    Ptr<ID3D12Fence> fence;
    Ptr<ID3D12GraphicsCommandList> list;
    Ptr<ID3D12DescriptorHeap> views;
    Ptr<ID3D12RootSignature> root;
    Ptr<ID3D12PipelineState> pipeline;
    Ptr<ID3D12Resource> pixels;
    uint64_t submitted{};
    int width{},height{};
    bool populated{};
    uint64_t revision{},artworkRevision{};
    std::vector<WorldIcon> icons;
    std::vector<TrailDot> trail;
    float trailScale=1.f;
    uint64_t trailOffset{};
    Camera camera{};
    uintptr_t viewAddress{},poseAddress{};
    HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr);

    static void check(HRESULT hr) { if (FAILED(hr)) throw hr; }
    void wait(uint64_t value) {
        if (value && fence->GetCompletedValue()<value) {
            check(fence->SetEventOnCompletion(value,event));
            if (WaitForSingleObject(event,5000)!=WAIT_OBJECT_0) throw DXGI_ERROR_DEVICE_HUNG;
        }
    }

    static Ptr<ID3DBlob> shader(const char* entry,const char* profile) {
        static constexpr char source[]=R"(
            ByteAddressBuffer pixels : register(t0);
            cbuffer Dimensions : register(b0) {
                uint2 size; uint2 screen;
                float2 origin; uint start; uint stride;
                uint side;
            }
            float4 vs(uint id:SV_VertexID,uint instance:SV_InstanceID,out float3 glow:TEXCOORD0):SV_Position {
                glow=0;
                if (stride) {
                    float2 corner=float2(id==1 || id==4 || id==5,id==2 || id==3 || id==5);
                    float2 xy=origin+corner*side;
                    if (stride==1) {
                        float4 dotData=asfloat(pixels.Load4(instance*16));
                        glow=float3(corner*2-1,dotData.w);
                        xy=dotData.xy+glow.xy*dotData.z;
                    }
                    return float4(xy/size*float2(2,-2)+float2(-1,1),0,1);
                }
                return float4(id==1 ? 3 : -1,id==2 ? 3 : -1,0,1);
            }
            float4 color(uint index) {
                uint c=pixels.Load(4*index);
                return float4((c>>16)&255,(c>>8)&255,c&255,c>>24)/255.0;
            }
            float4 ps(float4 p:SV_Position,float3 glow:TEXCOORD0):SV_Target {
                if (stride==1) {
                    float d=dot(glow.xy,glow.xy);
                    float edge=saturate(1-d),core=saturate(1-20*d);
                    float alpha=glow.z*(.34*edge*edge*edge+.66*core*core);
                    return float4(1,.82745,.44314,1)*alpha;
                }
                if (stride) {
                    float2 uv=clamp(p.xy*size/screen-origin-0.5,0,side-1.001);
                    uint i=start+uint(uv.y)*stride+uint(uv.x);
                    float2 t=frac(uv);
                    return lerp(lerp(color(i),color(i+1),t.x),
                                lerp(color(i+stride),color(i+stride+1),t.x),t.y);
                }
                uint2 xy=min(uint2(p.xy*size/screen),size-1);
                return color(xy.y*size.x+xy.x);
            }
        )";
        Ptr<ID3DBlob> code;
        check(D3DCompile(source,sizeof(source)-1,nullptr,nullptr,nullptr,entry,profile,
                         D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,nullptr));
        return code;
    }

    void resize(ID3D12Device* device,int w,int h) {
        if (w<=0 || h<=0 || w>16384 || h>16384 || uint64_t(w)*h>33554432) throw E_INVALIDARG;
        wait(submitted);
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Width=(uint64_t(w)*h+IconBatch::capacity*IconBatch::cell*IconBatch::cell)*4;
        desc.Height=desc.DepthOrArraySize=desc.MipLevels=1;
        desc.SampleDesc.Count=1;
        desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        D3D12_HEAP_PROPERTIES heap{};
        heap.Type=D3D12_HEAP_TYPE_DEFAULT;
        check(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(pixels.ReleaseAndGetAddressOf())));
        // Separate tail in each fenced upload slot. No trail pixels in the fullscreen DIB.
        trailOffset=(desc.Width+255)&~uint64_t(255);
        desc.Width=trailOffset+TrailDot::capacity*sizeof(TrailDot::Sprite);
        heap.Type=D3D12_HEAP_TYPE_UPLOAD;
        for (auto& slot:slots)
            check(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,
                D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(slot.upload.ReleaseAndGetAddressOf())));
        width=w;
        height=h;
        populated=false;
    }

    template<class T> static bool sample(uintptr_t address,T& out) {
        return address && ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),
                                            &out,sizeof(out),nullptr);
    }

    void drawTrail(ID3D12Resource* upload) {
        static_assert(sizeof(TrailDot::Sprite)==16);
        TrailDot::Sprite dots[TrailDot::capacity];
        unsigned count=0;
        const float phase=TrailDot::phase();
        for (const auto& dot:trail) {
            if (count>=TrailDot::capacity) break;
            if (dot.project(camera,width,height,phase,dots[count],trailScale)) ++count;
        }
        if (!count) return;
        void* mapped{};
        D3D12_RANGE empty{};
        check(upload->Map(0,&empty,&mapped));
        size_t bytes=count*sizeof(dots[0]);
        std::memcpy(static_cast<unsigned char*>(mapped)+trailOffset,dots,bytes);
        D3D12_RANGE written{trailOffset,trailOffset+bytes};
        upload->Unmap(0,&written);
        list->SetGraphicsRootShaderResourceView(0,upload->GetGPUVirtualAddress()+trailOffset);
        list->SetGraphicsRoot32BitConstant(1,1,7); // stride 1 selects procedural trail instances.
        list->DrawInstanced(6,count,0,0);
        list->SetGraphicsRootShaderResourceView(0,pixels->GetGPUVirtualAddress());
    }

    void drawIcons() {
        if (icons.empty()) return;
        Array poses{};
        const bool valid=sample(poseAddress,poses) && poses.valid(sizeof(Pose)) &&
                         poses.end-poses.begin<=10000*sizeof(Pose);
        for (unsigned i=0;i<icons.size();++i) {
            auto icon=icons[i];
            if (valid && icon.pose<(poses.end-poses.begin)/sizeof(Pose)) {
                Pose pose{};
                if (sample(poses.begin+icon.pose*sizeof(Pose),pose) && pose.id==icon.id) {
                    auto anchor=pose.anchor(icon.dead,icon.center);
                    if ((anchor-icon.point).squared()<25.f) icon.point=anchor;
                }
            }
            float x,y;
            if (!icon.project(camera,width,height,x,y)) continue;
            constexpr unsigned side=IconBatch::cell;
            unsigned start=unsigned(width*height)+(i/IconBatch::columns*IconBatch::stride+i%IconBatch::columns)*side;
            struct {float left,top; unsigned start,stride,cell;} sprite{
                x-side*.5f,y-IconBatch::centerY,start,IconBatch::stride,side};
            list->SetGraphicsRoot32BitConstants(1,5,&sprite,4);
            list->DrawInstanced(6,1,0,0);
        }
    }

public:
    GpuHud()=default;
    GpuHud(const GpuHud&)=delete;
    ~GpuHud() {
        try { wait(submitted); } catch (...) {}
        if (event) CloseHandle(event);
    }
    void init(ID3D12Device* device,DXGI_FORMAT format) {
        if (!event) throw E_OUTOFMEMORY;
        if (format!=DXGI_FORMAT_R8G8B8A8_UNORM && format!=DXGI_FORMAT_B8G8R8A8_UNORM)
            throw DXGI_ERROR_UNSUPPORTED;
        D3D12_ROOT_PARAMETER args[2]{};
        args[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        args[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        args[1].Constants.Num32BitValues=9;
        D3D12_ROOT_SIGNATURE_DESC signature{2,args,0,nullptr,D3D12_ROOT_SIGNATURE_FLAG_NONE};
        Ptr<ID3DBlob> blob;
        check(D3D12SerializeRootSignature(&signature,D3D_ROOT_SIGNATURE_VERSION_1,&blob,nullptr));
        check(device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)));
        auto vs=shader("vs","vs_5_0"),ps=shader("ps","ps_5_0");
        D3D12_GRAPHICS_PIPELINE_STATE_DESC state{};
        state.pRootSignature=root.Get();
        state.VS={vs->GetBufferPointer(),vs->GetBufferSize()};
        state.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
        state.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;
        state.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;
        state.RasterizerState.DepthClipEnable=TRUE;
        state.BlendState.RenderTarget[0]={TRUE,FALSE,D3D12_BLEND_ONE,D3D12_BLEND_INV_SRC_ALPHA,D3D12_BLEND_OP_ADD,
            D3D12_BLEND_ONE,D3D12_BLEND_INV_SRC_ALPHA,D3D12_BLEND_OP_ADD,D3D12_LOGIC_OP_NOOP,
            D3D12_COLOR_WRITE_ENABLE_RED|D3D12_COLOR_WRITE_ENABLE_GREEN|D3D12_COLOR_WRITE_ENABLE_BLUE};
        state.SampleMask=UINT_MAX;
        state.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        state.NumRenderTargets=1;
        state.RTVFormats[0]=format;
        state.SampleDesc.Count=1;
        check(device->CreateGraphicsPipelineState(&state,IID_PPV_ARGS(&pipeline)));
        D3D12_DESCRIPTOR_HEAP_DESC heap{D3D12_DESCRIPTOR_HEAP_TYPE_RTV,1,D3D12_DESCRIPTOR_HEAP_FLAG_NONE,0};
        check(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&views)));
        check(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
        for (auto& slot:slots)
            check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&slot.commands)));
        check(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,slots[0].commands.Get(),nullptr,IID_PPV_ARGS(&list)));
        check(list->Close());
    }

    bool draw(ID3D12Device* device,ID3D12CommandQueue* queue,ID3D12Resource* target,HudSurface& hud) {
        auto& slot=slots[submitted%3];
        struct Band { size_t offset,bytes; };
        Band bands[2]{};
        size_t imageBytes=0,iconBytes=0;
        {
            std::unique_lock lock(hud.lock);
            if (!hud.visible) return false;
            if (hud.pixels && (width!=hud.width || height!=hud.height)) {
                const int w=hud.width,h=hud.height;
                lock.unlock();
                resize(device,w,h);
                lock.lock();
                hud.dirty={0,0,hud.width,hud.height};
                if (!hud.visible || !hud.pixels || width!=hud.width || height!=hud.height) return false;
            }
        }
        if (!pixels) return false;
        wait(slot.last);
        const size_t iconOffset=size_t(width)*height*4;
        {
            std::lock_guard lock(hud.lock);
            if (!hud.visible || hud.width!=width || hud.height!=height) return false;
            if (!populated && !hud.pixels) return false;
            if (!populated) hud.dirty={0,0,width,height};
            if (!populated || revision!=hud.revision) {
                const auto& batch=hud.front;
                if (batch.icons.size()>IconBatch::capacity) throw E_INVALIDARG;
                if (!populated || artworkRevision!=hud.artworkRevision) {
                    iconBytes=size_t(IconBatch::rows(int(batch.icons.size())))*IconBatch::stride*4;
                    if (iconBytes>batch.atlas.size()*4) throw E_INVALIDARG;
                    artworkRevision=hud.artworkRevision;
                }
                icons=batch.icons;
                trail=hud.trail;
                trailScale=hud.trailScale;
                camera=batch.camera;
                viewAddress=batch.view;
                poseAddress=batch.poses;
                revision=hud.revision;
            }
            if (hud.pixels) {
                // A hit can change both HP bars without changing anything in between.
                RECT areas[]{hud.dirty,hud.statsDirty};
                hud.dirty=hud.statsDirty={};
                if (areas[0].top<=areas[1].bottom && areas[1].top<=areas[0].bottom) {
                    UnionRect(&areas[0],&areas[0],&areas[1]);
                    areas[1]={};
                }
                for (int i=0;i<2;++i) {
                    auto area=areas[i];
                    if (IsRectEmpty(&area)) continue;
                    if (area.top<0 || area.bottom>height) throw E_INVALIDARG;
                    bands[i]={size_t(area.top)*width*4,size_t(area.bottom-area.top)*width*4};
                    imageBytes+=bands[i].bytes;
                }
            }
            if (imageBytes || iconBytes) {
                void* mapped{};
                D3D12_RANGE empty{};
                check(slot.upload->Map(0,&empty,&mapped));
                auto out=static_cast<unsigned char*>(mapped);
                for (auto band:bands) if (band.bytes) {
                    std::memcpy(out,static_cast<const unsigned char*>(hud.pixels)+band.offset,band.bytes);
                    out+=band.bytes;
                }
                if (iconBytes) std::memcpy(out,hud.front.atlas.data(),iconBytes);
                D3D12_RANGE written{0,imageBytes+iconBytes};
                slot.upload->Unmap(0,&written);
            }
        }
        check(slot.commands->Reset());
        check(list->Reset(slot.commands.Get(),pipeline.Get()));
        auto transition=[&](ID3D12Resource* resource,D3D12_RESOURCE_STATES before,D3D12_RESOURCE_STATES after) {
            D3D12_RESOURCE_BARRIER barrier{};
            barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            barrier.Transition={resource,0,before,after};
            list->ResourceBarrier(1,&barrier);
        };
        if (imageBytes || iconBytes) {
            transition(pixels.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
            size_t source=0;
            for (auto band:bands) if (band.bytes) {
                list->CopyBufferRegion(pixels.Get(),band.offset,slot.upload.Get(),source,band.bytes);
                source+=band.bytes;
            }
            if (iconBytes) list->CopyBufferRegion(pixels.Get(),iconOffset,slot.upload.Get(),imageBytes,iconBytes);
            transition(pixels.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        }
        transition(target,D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_RENDER_TARGET);
        const auto desc=target->GetDesc();
        auto view=views->GetCPUDescriptorHandleForHeapStart();
        device->CreateRenderTargetView(target,nullptr,view);
        list->OMSetRenderTargets(1,&view,FALSE,nullptr);
        D3D12_VIEWPORT viewport{0,0,float(desc.Width),float(desc.Height),0,1};
        D3D12_RECT rect{0,0,LONG(desc.Width),LONG(desc.Height)};
        list->RSSetViewports(1,&viewport);
        list->RSSetScissorRects(1,&rect);
        list->SetGraphicsRootSignature(root.Get());
        list->SetGraphicsRootShaderResourceView(0,pixels->GetGPUVirtualAddress());
        UINT size[]={UINT(width),UINT(height),UINT(desc.Width),desc.Height,0,0,0,0,0};
        list->SetGraphicsRoot32BitConstants(1,9,size,0);
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        if (!icons.empty() || !trail.empty()) {
            View latest{};
            if (sample(viewAddress,latest) && latest.valid()) camera=latest.camera;
        }
        if (!trail.empty()) {
            drawTrail(slot.upload.Get());
            list->SetGraphicsRoot32BitConstant(1,0,7);
        }
        list->DrawInstanced(3,1,0,0);
        drawIcons();
        transition(target,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PRESENT);
        check(list->Close());
        ID3D12CommandList* batch[]={list.Get()};
        queue->ExecuteCommandLists(1,batch);
        check(queue->Signal(fence.Get(),submitted+1));
        slot.last=++submitted;
        populated=true;
        return true;
    }
};
} // namespace adanos
