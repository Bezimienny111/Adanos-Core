// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <windows.h>
#include <wincrypt.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "AdanosProfile.h"

#pragma comment(lib,"version.lib")

namespace adanos {
struct EngineVersion {
    std::streamoff bytes=-1;
    std::string hash;
    bool supported() const { return bytes==ADANOS_BYTES && hash==ADANOS_SHA256; }
    const char* status() const {
        if (supported()) return "OK";
        if (hash.empty()) return "BLOKADA: brak odczytu EXE lub SHA-256";
        return "BLOKADA: nieznana kompilacja, wymagana weryfikacja";
    }
};

inline EngineVersion inspectEngine(const std::filesystem::path& path) {
    EngineVersion result;
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if (!file) return result;
    result.bytes=file.tellg();
    if (result.bytes<=0 || result.bytes>128*1024*1024) return result;
    std::vector<BYTE> bytes(size_t(result.bytes));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes.data()),result.bytes)) return result;
    BYTE hash[32];
    DWORD size=sizeof(hash);
    if (!CryptHashCertificate2(L"SHA256",0,nullptr,bytes.data(),DWORD(bytes.size()),hash,&size)
        || size!=sizeof(hash)) return result;
    constexpr char digits[]="0123456789abcdef";
    for (BYTE value:hash) {
        result.hash+=digits[value>>4];
        result.hash+=digits[value&15];
    }
    return result;
}

// The Windows version is for diagnostics only. Rebuilds can share that value.
inline std::string resourceVersion(const std::filesystem::path& path) {
    auto size=GetFileVersionInfoSizeW(path.c_str(),nullptr);
    if (!size || size>1024*1024) return "?";
    std::vector<BYTE> data(size);
    void* raw{};
    UINT length{};
    if (!GetFileVersionInfoW(path.c_str(),0,size,data.data()) ||
        !VerQueryValueW(data.data(),L"\\",&raw,&length) || length<sizeof(VS_FIXEDFILEINFO)) return "?";
    auto& v=*static_cast<VS_FIXEDFILEINFO*>(raw);
    char text[48];
    sprintf_s(text,"%u.%u.%u.%u",HIWORD(v.dwFileVersionMS),LOWORD(v.dwFileVersionMS),
              HIWORD(v.dwFileVersionLS),LOWORD(v.dwFileVersionLS));
    return text;
}

inline bool checkEngine(const std::filesystem::path& path,const char* plugin) {
    const auto engine=inspectEngine(path);
    SYSTEMTIME now{};
    GetLocalTime(&now);
    char line[512];
    sprintf_s(line,"%04u-%02u-%02u %02u:%02u:%02u | %s | %s | EXE %s | %lld B | SHA256 %s | profil %s\n",
        now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond,plugin,engine.status(),
        resourceVersion(path).c_str(),static_cast<long long>(engine.bytes),
        engine.hash.empty() ? "?" : engine.hash.c_str(),ADANOS_TARGET);
    OutputDebugStringA(line);
    std::ofstream log(path.parent_path()/L"AdanosPlugins.log",std::ios::app);
    log<<line;
    return engine.supported();
}
} // namespace adanos
