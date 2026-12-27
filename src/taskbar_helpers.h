#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <array>
#include <string>
#include <vector>

namespace taskbarui {

struct PaletteColor {
    const wchar_t* name;
    const wchar_t* hex;
};

inline const std::array<PaletteColor, 24>& palette() {
    static const std::array<PaletteColor, 24> colors = {{
        {L"黑色",   L"#000000"}, {L"深灰", L"#404040"}, {L"灰色", L"#808080"}, {L"浅灰", L"#C0C0C0"},
        {L"白色",   L"#FFFFFF"}, {L"红色", L"#FF0000"}, {L"深红", L"#8B0000"}, {L"橙色", L"#FF8C00"},
        {L"金色",   L"#FFD700"}, {L"黄色", L"#FFFF00"}, {L"黄绿", L"#9ACD32"}, {L"绿色", L"#008000"},
        {L"亮绿",   L"#00FF00"}, {L"青绿", L"#008080"}, {L"青色", L"#00FFFF"}, {L"天蓝", L"#00BFFF"},
        {L"蓝色",   L"#0000FF"}, {L"深蓝", L"#000080"}, {L"紫色", L"#800080"}, {L"紫罗兰", L"#8A2BE2"},
        {L"品红",   L"#FF00FF"}, {L"粉色", L"#FFC0CB"}, {L"棕色", L"#8B4513"}, {L"米色", L"#F5DEB3"}
    }};
    return colors;
}

inline std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int need = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (need <= 0) return {};
    std::wstring w(static_cast<size_t>(need), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), need);
    return w;
}

inline std::string wideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int need = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (need <= 0) return {};
    std::string s(static_cast<size_t>(need), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), need, nullptr, nullptr);
    return s;
}

inline bool isHexColor(const std::wstring& s) {
    if (s.size() != 7 || s[0] != L'#') return false;
    for (size_t i = 1; i < 7; ++i) {
        wchar_t c = s[i];
        if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f') || (c >= L'A' && c <= L'F')))
            return false;
    }
    return true;
}

inline int hexVal(wchar_t c) {
    if (c >= L'0' && c <= L'9') return c - L'0';
    if (c >= L'a' && c <= L'f') return c - L'a' + 10;
    return c - L'A' + 10;
}

inline COLORREF parseHexColor(const std::wstring& s) {
    int r = hexVal(s[1]) * 16 + hexVal(s[2]);
    int g = hexVal(s[3]) * 16 + hexVal(s[4]);
    int b = hexVal(s[5]) * 16 + hexVal(s[6]);
    return RGB(r, g, b);
}

inline std::vector<std::wstring> glyphs(const std::wstring& s) {
    std::vector<std::wstring> result;
    for (size_t i = 0; i < s.size();) {
        wchar_t ch = s[i];
        size_t step = (ch >= 0xD800 && ch <= 0xDBFF && i + 1 < s.size()) ? 2 : 1;
        result.push_back(s.substr(i, step));
        i += step;
    }
    return result;
}

inline bool lightTaskbarTheme() {
    DWORD value = 0;
    DWORD bytes = sizeof(value);
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
        LSTATUS st = RegQueryValueExW(key, L"SystemUsesLightTheme", nullptr, nullptr,
                                      reinterpret_cast<BYTE*>(&value), &bytes);
        RegCloseKey(key);
        if (st == ERROR_SUCCESS) return value != 0;
    }
    return false;
}

} // namespace taskbarui
