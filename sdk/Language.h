// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <optional>

namespace adanos {
// Shared by the settings panel and the HUD loop without changing API 1 structures.
enum class LanguageMode { Auto, Polish, English };
struct LanguageMenu {
    LanguageMode mode{};
    std::optional<LanguageMode> requested;
    bool saveFailed=false;
};
inline LanguageMenu languageMenu;

inline bool englishUI=false;

inline const wchar_t* tr(const wchar_t* pl,const wchar_t* en) {
    return englishUI ? en : pl;
}

// Resolve static menu entries only when they are drawn.
struct Localized {
    const wchar_t* pl;
    const wchar_t* en;
    constexpr Localized(const wchar_t* polish,const wchar_t* english):pl(polish),en(english) {}
    constexpr Localized(const wchar_t* both):Localized(both,both) {}
    const wchar_t* get() const { return tr(pl,en); }
};
} // namespace adanos
