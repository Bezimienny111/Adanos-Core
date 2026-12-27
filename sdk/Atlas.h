// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Scenery.h"
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <memory>

namespace adanos {

// Read the installed DDS sheets on demand. No game images are saved with the locator.
class Atlas {
    const Scenery& scenery;
    std::filesystem::path folder;
    std::ifstream gui;
    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    std::map<uint32_t,std::unique_ptr<Gdiplus::Bitmap>> sheets;
    std::map<Tile,std::unique_ptr<Gdiplus::Bitmap>> icons;

    std::unique_ptr<Gdiplus::Bitmap> decode(std::ifstream& archive,uint32_t offset) {
        using Microsoft::WRL::ComPtr;
        if (!factory) return {};
        archive.clear();
        archive.seekg(offset);
        uint32_t header[32];
        if (!archive.read(reinterpret_cast<char*>(header),sizeof(header)) || header[0]!=0x20534444 ||
            (header[21]!=0x31545844 && header[21]!=0x33545844 && header[21]!=0x35545844) ||
            !header[3] || !header[4] || header[3]>1024 || header[4]>1024) return {};
        const UINT h=header[3],w=header[4];
        const auto size=((w+3)/4)*((h+3)/4)*(header[21]==0x31545844 ? 8 : 16);
        std::vector<BYTE> bytes(sizeof(header)+size);
        header[7]=1; // Only the highest resolution is needed.
        std::memcpy(bytes.data(),header,sizeof(header));
        if (!archive.read(reinterpret_cast<char*>(bytes.data()+sizeof(header)),size)) return {};
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICBitmapSource> source;
        if (FAILED(factory->CreateStream(&stream)) ||
            FAILED(stream->InitializeFromMemory(bytes.data(),UINT(bytes.size()))) ||
            FAILED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder)) ||
            FAILED(decoder->GetFrame(0,&frame)) ||
            FAILED(WICConvertBitmapSource(GUID_WICPixelFormat32bppPBGRA,frame.Get(),&source))) return {};
        auto image=std::make_unique<Gdiplus::Bitmap>(int(w),int(h),PixelFormat32bppPARGB);
        Gdiplus::BitmapData pixels{};
        Gdiplus::Rect area(0,0,int(w),int(h));
        if (image->LockBits(&area,Gdiplus::ImageLockModeWrite,PixelFormat32bppPARGB,&pixels)!=Gdiplus::Ok)
            return {};
        auto status=source->CopyPixels(nullptr,pixels.Stride,pixels.Stride*h,static_cast<BYTE*>(pixels.Scan0));
        image->UnlockBits(&pixels);
        if (FAILED(status)) return {};
        return image;
    }

    std::unique_ptr<Gdiplus::Bitmap> loadSheet(uint32_t base) {
        auto it=scenery.sheets.find(base);
        if (it!=scenery.sheets.end()) {
            auto [layer,offset,size]=it->second;
            wchar_t name[16];
            swprintf_s(name,L"gui.m%02u",layer);
            std::ifstream mod(folder/name,std::ios::binary|std::ios::ate);
            if (mod && mod.tellg()==size)
                if (auto result=decode(mod,offset)) return result;
        }
        return decode(gui,base);
    }

public:
    Atlas(const Scenery& scene,const std::filesystem::path& pak)
        :scenery(scene),folder(pak.parent_path()),gui(pak,std::ios::binary|std::ios::ate) {
        prepare();
    }

    void prepare() {
        if (!factory && gui && gui.tellg()==scenery.archiveSize)
            CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory));
    }

    Gdiplus::Bitmap* image(std::string_view key) {
        auto it=scenery.tiles.find(key);
        if (it==scenery.tiles.end()) return nullptr;
        const Tile& t=it->second;
        auto [sheet,added]=sheets.try_emplace(t.offset);
        if (added) sheet->second=loadSheet(t.offset);
        if (!sheet->second) return nullptr;
        // GDI+ applies colour transforms to the source bitmap. Keep the input
        // small and share the same pixels across item names and template IDs.
        auto [icon,first]=icons.try_emplace(t);
        if (first) icon->second.reset(sheet->second->Clone(int(t.x),int(t.y),int(t.w),int(t.h),PixelFormat32bppPARGB));
        return icon->second.get();
    }

    bool draw(Gdiplus::Graphics& g, std::string_view key, const Gdiplus::Rect& target, BYTE alpha=255) {
        auto* bitmap=image(key);
        if (!bitmap) return false;
        Gdiplus::ImageAttributes attributes;
        Gdiplus::ColorMatrix matrix{{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,alpha/255.f,0},{0,0,0,0,1}}};
        if (alpha!=255) attributes.SetColorMatrix(&matrix);
        return g.DrawImage(bitmap,target,0,0,int(bitmap->GetWidth()),int(bitmap->GetHeight()),
                           Gdiplus::UnitPixel,&attributes)==Gdiplus::Ok;
    }
};

} // namespace adanos
