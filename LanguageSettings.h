// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <string>
#include "Language.h"

#pragma comment(lib,"shell32.lib")

namespace adanos {
inline bool useEnglish(const std::filesystem::path& dir,const std::filesystem::path& documents,
                       LanguageMode* selected=nullptr) {
    auto read=[](const std::filesystem::path& path,const wchar_t* section,const wchar_t* key) {
        wchar_t value[64]{};
        GetPrivateProfileStringW(section,key,L"",value,64,path.c_str());
        return std::wstring(value);
    };
    auto polish=[](const std::wstring& value) {
        return !_wcsicmp(value.c_str(),L"Polish") || !_wcsicmp(value.c_str(),L"pl") ||
               !_wcsicmp(value.c_str(),L"pl-PL");
    };
    auto mode=read(dir/L"AdanosCore.ini",L"General",L"Language");
    auto choice=polish(mode) ? LanguageMode::Polish :
                !_wcsicmp(mode.c_str(),L"English") ? LanguageMode::English : LanguageMode::Auto;
    if (selected) *selected=choice;
    if (choice!=LanguageMode::Auto) return choice==LanguageMode::English;

    std::wstring text;
    if (!documents.empty()) {
        text=read(documents/L"Adanos"/L"Settings.ini",L"Audio",L"text-language");
        if (text.empty() || !_wcsicmp(text.c_str(),L"Auto"))
            text=read(documents/L"gothic3"/L"UserOptions.ini",L"Options.Audio",L"SubtitleLanguage");
    }
    if (text.empty()) text=read(dir.parent_path()/L"Ini"/L"ge3.ini",L"Language",L"Text");
    return !polish(text);
}

inline void selectLanguage(const std::filesystem::path& dir) {
    wchar_t documents[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr,CSIDL_PERSONAL,nullptr,SHGFP_TYPE_CURRENT,documents)))
        documents[0]=0;
    languageMenu={};
    englishUI=useEnglish(dir,documents,&languageMenu.mode);
}

inline bool applyLanguageRequest(const std::filesystem::path& dir) {
    if (!languageMenu.requested) return false;
    auto mode=*languageMenu.requested;
    languageMenu.requested.reset();
    const auto value=mode==LanguageMode::Polish ? L"Polish" : mode==LanguageMode::English ? L"English" : L"Auto";
    if (!WritePrivateProfileStringW(L"General",L"Language",value,(dir/L"AdanosCore.ini").c_str())) {
        languageMenu.saveFailed=true;
        return false;
    }
    const bool previous=englishUI;
    selectLanguage(dir);
    return englishUI!=previous;
}
} // namespace adanos
