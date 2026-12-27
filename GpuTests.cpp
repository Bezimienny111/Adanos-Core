// SPDX-License-Identifier: MPL-2.0
#include "GpuHud.h"
#include <dxgi1_4.h>
#include <cassert>
#include <cstdio>

using Microsoft::WRL::ComPtr;

static void ok(HRESULT result) {
    if (FAILED(result)) throw result;
}

int main() try {
    // Software D3D12 device. No game, ReShade or desktop capture is needed.
    ComPtr<IDXGIFactory4> factory;
    ComPtr<IDXGIAdapter> warp;
    ComPtr<ID3D12Device> device;
    ok(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    ok(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp)));
    ok(D3D12CreateDevice(warp.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)));
    ComPtr<ID3D12CommandQueue> queue;
    D3D12_COMMAND_QUEUE_DESC config{};
    ok(device->CreateCommandQueue(&config,IID_PPV_ARGS(&queue)));
    ComPtr<ID3D12Resource> target,readback;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width=desc.Height=8;
    desc.DepthOrArraySize=desc.MipLevels=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count=1;
    desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type=D3D12_HEAP_TYPE_DEFAULT;
    ok(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_RENDER_TARGET,
                                        nullptr,IID_PPV_ARGS(&target)));
    ComPtr<ID3D12DescriptorHeap> views;
    D3D12_DESCRIPTOR_HEAP_DESC rtv{D3D12_DESCRIPTOR_HEAP_TYPE_RTV,1,D3D12_DESCRIPTOR_HEAP_FLAG_NONE,0};
    ok(device->CreateDescriptorHeap(&rtv,IID_PPV_ARGS(&views)));
    auto handle=views->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target.Get(),nullptr,handle);
    ComPtr<ID3D12CommandAllocator> commands;
    ComPtr<ID3D12GraphicsCommandList> list;
    ok(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&commands)));
    ok(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,commands.Get(),nullptr,IID_PPV_ARGS(&list)));
    const float blue[]={0,0,1,1};
    list->ClearRenderTargetView(handle,blue,0,nullptr);
    auto barrier=[&](D3D12_RESOURCE_STATES before,D3D12_RESOURCE_STATES after) {
        D3D12_RESOURCE_BARRIER b{};
        b.Transition={target.Get(),0,before,after};
        list->ResourceBarrier(1,&b);
    };
    auto execute=[&] {
        ok(list->Close());
        ID3D12CommandList* batch[]={list.Get()};
        queue->ExecuteCommandLists(1,batch);
    };
    barrier(D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PRESENT);
    execute();
    adanos::HudSurface surface;
    adanos::GpuHud renderer;
    renderer.init(device.Get(),desc.Format);
    auto draw=[&] { return renderer.draw(device.Get(),queue.Get(),target.Get(),surface); };
    assert(!draw());
    uint32_t empty[16]{};
    surface.publish(empty,4,4,{});
    assert(draw());
    uint32_t pixels[64]{};
    pixels[0]=0xffff0000;
    surface.publish(pixels,8,8,{});
    for (int i=0;i<5;++i) assert(draw());
    surface.begin();
    assert(draw());
    pixels[0]=0xff00ff00; // Outside the changed rows. Red must remain.
    pixels[8]=0xff00ff00;
    pixels[9]=0x80800000;
    pixels[7*8]=0xff00ff00;
    pixels[3*8]=0xff00ff00; // Unchanged middle rows must stay untouched.
    surface.publish(pixels,8,8,{0,1,1,2},{0,7,1,8});
    assert(draw());
    // Change the camera and a pose between two Presents of the same HUD.
    using namespace adanos;
    Camera camera{{1,0,0,0, 0,1,0,0, 0,0,0,1, 0,0,.2f,0}};
    View view{{1,100,101,102},camera,{103,1}};
    Pose pose{};
    pose.id=13;
    pose.matrix[12]=-.75f;
    pose.matrix[13]=-2.5f;
    pose.matrix[14]=1;
    const auto address=reinterpret_cast<uintptr_t>(&pose);
    Array poses{address,address+sizeof(Pose),address+sizeof(Pose)};
    auto& batch=surface.staging;
    batch.camera=camera;
    batch.view=reinterpret_cast<uintptr_t>(&view);
    batch.poses=reinterpret_cast<uintptr_t>(&poses);
    batch.icons={WorldIcon{{0,0,1}},WorldIcon{pose.anchor(false)}};
    batch.icons[1].pose=0;
    batch.icons[1].id=pose.id;
    batch.atlas.resize(IconBatch::stride*IconBatch::cell);
    const int center=IconBatch::centerY*IconBatch::stride+IconBatch::cell/2;
    batch.atlas[center]=0xffff0000;
    batch.atlas[center+IconBatch::cell]=0xff00ff00;
    surface.pendingTrail.push_back({{.375f,.375f,1},0.f,1.f});
    pixels[9]=0; // Do not blend the translucent sample a second time.
    surface.publish(pixels,8,8,{0,1,2,2},{},1.f);
    assert(surface.trailScale==1.f && draw());
    surface.begin();
    view.camera.m[12]=.375f;
    view.after[4]=-.375f;
    pose.matrix[12]=-.375f;
    assert(view.valid() && draw());
    auto artwork=surface.artworkRevision;
    surface.staging=surface.front;
    surface.staging.icons[0].point.x+=1;
    surface.publish(pixels,8,8,{});
    assert(surface.artworkRevision==artwork && surface.trail.empty());
    surface.begin();
    surface.staging=surface.front;
    surface.staging.atlas[center]=0;
    surface.publish(pixels,8,8,{});
    assert(surface.artworkRevision==artwork+1);
    surface.hide();
    assert(!draw());

    D3D12_TEXTURE_COPY_LOCATION dest{},src{};
    dest.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    UINT64 total=0;
    device->GetCopyableFootprints(&desc,0,1,0,&dest.PlacedFootprint,nullptr,nullptr,&total);
    heap.Type=D3D12_HEAP_TYPE_READBACK;
    desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width=total;
    desc.Height=1;
    desc.Format=DXGI_FORMAT_UNKNOWN;
    desc.Flags=D3D12_RESOURCE_FLAG_NONE;
    desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ok(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,
                                        nullptr,IID_PPV_ARGS(&readback)));
    dest.pResource=readback.Get();
    src.pResource=target.Get();
    src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    ok(list->Reset(commands.Get(),nullptr));
    barrier(D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_COPY_SOURCE);
    list->CopyTextureRegion(&dest,0,0,0,&src,nullptr);
    execute();
    ComPtr<ID3D12Fence> fence;
    ok(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
    ok(queue->Signal(fence.Get(),1));
    ok(fence->SetEventOnCompletion(1,nullptr));
    void* data{};
    ok(readback->Map(0,nullptr,&data));
    const auto* rgba=static_cast<uint32_t*>(data);
    auto second=rgba+dest.PlacedFootprint.Footprint.RowPitch/4;
    printf("Readback %08x %08x %08x %08x\n",rgba[0],second[0],second[1],second[2]);
    assert(rgba[0]==0xff0000ff && second[0]==0xff00ff00);
    assert(second[1]==0xff7f0080 && second[2]==0xffff0000);
    auto pitch=dest.PlacedFootprint.Footprint.RowPitch/4;
    assert(rgba[7*pitch]==0xff00ff00 && rgba[3*pitch]==0xffff0000);
    puts("D3D12 WARP: independent HUD bands and icon reuse OK");
    // A single publication must cover both the original and the shifted camera.
    auto row=rgba+2*pitch;
    assert((row[5]&255)>65 && (row[5]&255)<180 && (row[7]&255)>10);
    assert(row[2]==0xffff0000);
    puts("D3D12 WARP: translucent trail follows camera between Presents OK");
    auto fourth=rgba+4*dest.PlacedFootprint.Footprint.RowPitch/4;
    auto sixth=rgba+6*dest.PlacedFootprint.Footprint.RowPitch/4;
    assert(fourth[4]==0xff0000ff && fourth[5]==fourth[6] && (fourth[5]&255)==128);
    assert(sixth[1]==0xff00ff00 && sixth[4]==0xff00ff00 && sixth[3]==0xffff0000);
    puts("D3D12 WARP: late camera, fractional pixel and moving NPC OK");
    readback->Unmap(0,nullptr);
    puts("D3D12 WARP: blending, resize, ring reuse, partial upload, hide OK");
    return 0;
} catch (HRESULT result) {
    fprintf(stderr,"GPU test failed: 0x%08x\n",unsigned(result));
    return 1;
}
