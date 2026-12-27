// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <zlib.h>

namespace adanos::g3 {
using Bytes=std::string_view;
using Path=std::filesystem::path;

// G3V0 and GENOMFLE records are little-endian and often unaligned.
template<class T> T get(Bytes data,size_t offset) {
    T value{};
    if (offset<=data.size() && sizeof(T)<=data.size()-offset)
        std::memcpy(&value,data.data()+offset,sizeof(T));
    return value;
}

inline std::string lower(Bytes text) {
    std::string result(text);
    for (char& ch:result) if (ch>='A' && ch<='Z') ch+='a'-'A';
    return result;
}

struct Pak {
    struct Entry { uint64_t offset,length,size; uint32_t flags,codec; };
    static_assert(sizeof(Entry)==32);
    std::ifstream file;
    uint64_t size{};
    std::map<std::string,Entry,std::less<>> entries;

    explicit Pak(const Path& path):file(path,std::ios::binary|std::ios::ate) {
        if (!file || file.tellg()<48) return;
        size=uint64_t(file.tellg());
        std::string header(48,0);
        if (!file.seekg(0).read(header.data(),48) || header.compare(4,4,"G3V0")!=0) return;
        uint64_t start=get<uint64_t>(header,24);
        if (start<48 || start>=size || size-start>32*1024*1024) return;
        std::string dir(size-start,0);
        if (!file.seekg(start).read(dir.data(),dir.size())) return;
        // A file descriptor precedes the length-prefixed name in the CP directory.
        for (size_t i=sizeof(Entry);i+5<dir.size();++i) {
            uint32_t n=get<uint32_t>(dir,i);
            if (!n || n>1024 || i+4+n>=dir.size() || dir[i+4+n]) continue;
            auto e=get<Entry>(dir,i-sizeof(Entry));
            if (e.offset<48 || e.offset>=start || !e.length || e.length>start-e.offset ||
                (e.codec!=0 && e.codec!=2) || (!e.codec && e.length!=e.size)) continue;
            Bytes name(dir.data()+i+4,n);
            if (name.find('\0')!=name.npos || name.find('.')==name.npos) continue;
            entries[lower(name.substr(name.find_last_of("/\\")+1))]=e;
            i+=4+n;
        }
    }

    static std::string read(std::ifstream& input,const Entry& entry) {
        constexpr size_t limit=96*1024*1024;
        if (!entry.size || entry.size>limit || entry.length>limit) return {};
        input.clear();
        std::string data(entry.length,0);
        if (!input.seekg(entry.offset).read(data.data(),entry.length)) return {};
        if (!entry.codec) return data;
        uLongf length=static_cast<uLongf>(entry.size);
        std::string result(length,0);
        if (uncompress(reinterpret_cast<Bytef*>(result.data()),&length,
                       reinterpret_cast<const Bytef*>(data.data()),uLong(data.size()))!=Z_OK ||
            length!=entry.size) return {};
        return result;
    }
    std::string read(const Entry& entry) { return read(file,entry); }
    std::string read(Bytes name) {
        auto it=entries.find(name);
        return it==entries.end() ? std::string{} : read(it->second);
    }
};

inline std::vector<Path> layers(const Path& folder,const std::string& stem,bool baseOnly) {
    std::vector<Path> result;
    for (const std::string ext:{"pak","cpt","mod","nod"}) {
        auto path=folder/(stem+"."+ext);
        std::error_code error;
        if (!std::filesystem::is_regular_file(path,error)) continue;
        result.push_back(path);
        if (baseOnly) break;
        for (unsigned i=0;i<100;++i) {
            auto layer=folder/(stem+"."+ext[0]+std::to_string(100+i).substr(1));
            if (!std::filesystem::is_regular_file(layer,error)) break;
            result.push_back(layer);
        }
    }
    return result;
}

inline std::vector<Bytes> strings(Bytes data) {
    if (!data.starts_with("GENOMFLE")) return {};
    size_t pos=get<uint32_t>(data,10);
    if (pos<14 || pos+9>data.size()) return {};
    uint32_t count=get<uint32_t>(data,pos+5);
    if (count>65536) return {};
    pos+=9;
    std::vector<Bytes> names;
    names.reserve(count);
    for (uint32_t i=0;i<count;++i) {
        uint16_t n=get<uint16_t>(data,pos);
        pos+=2;
        if (pos+n>data.size()) return {};
        names.push_back(data.substr(pos,n));
        pos+=n;
    }
    return names;
}
} // namespace adanos::g3
