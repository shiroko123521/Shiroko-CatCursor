#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <commdlg.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "cat_rig.h"

namespace companion {

constexpr int CatCount = 10;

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

inline int coatIndex(cat::CatCoat coat) {
    switch (coat) {
        case cat::CatCoat::Black:   return 0;
        case cat::CatCoat::Orange:  return 1;
        case cat::CatCoat::Calico:  return 2;
        case cat::CatCoat::Ragdoll: return 3;
        case cat::CatCoat::Tabby:   return 4;
        case cat::CatCoat::Siamese: return 5;
        case cat::CatCoat::Abyssinian: return 6;
        case cat::CatCoat::Wolf:     return 7;
        case cat::CatCoat::LuoXiaohei: return 8;
        case cat::CatCoat::Cow:        return 9;
        default:                    return -1;
    }
}

inline std::wstring defaultName(int idx) {
    static const wchar_t* names[CatCount] = {L"黑猫", L"橘猫", L"三花猫", L"布偶猫", L"狸花猫", L"暹罗猫", L"阿比西尼亚猫", L"小蓝咪", L"罗小黑", L"奶牛猫"};
    return (idx >= 0 && idx < CatCount) ? names[idx] : L"小猫";
}

struct CatInfo {
    std::wstring name;
    std::vector<std::wstring> days;
    double companionSeconds = 0.0; // cumulative active runtime for this companion
};

inline std::wstring formatCompanionTime(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) seconds = 0.0;
    long long total = static_cast<long long>(std::floor(seconds));
    long long h = total / 3600;
    long long m = (total % 3600) / 60;
    return std::to_wstring(h) + L"H" + std::to_wstring(m) + L"Min";
}

struct State {
    bool visible = true;
    bool locked = false;
    bool simple = false;
    std::wstring color = L"auto";
    std::wstring fontFace = L"Microsoft YaHei UI";
    double fontPt = 9.0;
    double letterSpacing = 0.0; // extra DIP between glyphs (0 = off)
    bool bold = false;
    bool italic = false;
    bool hasOffsetX = false;
    bool hasOffsetY = false;
    double offsetX = 0.0;
    double offsetY = 0.0;
    std::array<CatInfo, CatCount> cats;
};

inline State makeDefaultState() {
    State s;
    for (int i = 0; i < CatCount; ++i) s.cats[i].name = defaultName(i);
    return s;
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

inline bool validDate(const std::wstring& s) {
    if (s.size() != 10 || s[4] != L'-' || s[7] != L'-') return false;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (s[i] < L'0' || s[i] > L'9') return false;
    }
    int m = _wtoi(s.substr(5, 2).c_str());
    int d = _wtoi(s.substr(8, 2).c_str());
    return m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

inline std::wstring todayIso() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[24]{};
    std::swprintf(buf, 24, L"%04u-%02u-%02u",
                  static_cast<unsigned>(st.wYear), static_cast<unsigned>(st.wMonth), static_cast<unsigned>(st.wDay));
    return buf;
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

class Overlay {
public:
    ~Overlay() { destroy(); }

    bool create(HINSTANCE hInst, const std::wstring& dataPath) {
        hInst_ = hInst;
        path_ = dataPath;
        load();
        activeIndex_ = -1;

        WNDCLASSW wc{};
        wc.lpfnWndProc = &Overlay::wndProc;
        wc.hInstance = hInst_;
        wc.lpszClassName = L"CatCursorCompanionWnd";
        RegisterClassW(&wc); // already registered is harmless

        hwnd_ = CreateWindowExW(
            WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
            wc.lpszClassName, L"", WS_POPUP,
            -20000, -20000, 1, 1, nullptr, nullptr, hInst_, this);
        if (!hwnd_) return false;
        applyHitTestStyle();
        return true;
    }

    void destroy() {
        if (activeIndex_ >= 0 && !path_.empty()) {
            accumulateCompanionTime();
            save();
            unsavedTime_ = 0.0;
        }
        if (dragging_) {
            dragging_ = false;
            if (hwnd_) ReleaseCapture();
        }
        if (hwnd_) {
            DestroyWindow(hwnd_);
            hwnd_ = nullptr;
        }
        shown_ = false;
        windowRect_ = {};
        lastKey_.clear();
    }

    void start(cat::CatCoat coat) {
        int idx = coatIndex(coat);
        if (idx < 0) return;
        activeIndex_ = idx;
        lastTimeTick_ = std::chrono::steady_clock::now();
        hasTimeTick_ = true;
        if (addDay(idx, todayIso())) save();
    }

    std::wstring activeTimeText() const {
        if (activeIndex_ < 0 || activeIndex_ >= CatCount) return L"0H0Min";
        return formatCompanionTime(state_.cats[activeIndex_].companionSeconds);
    }

    void selectCoat(cat::CatCoat oldCoat, cat::CatCoat newCoat) {
        accumulateCompanionTime();
        int oldIdx = coatIndex(oldCoat);
        int newIdx = coatIndex(newCoat);
        if (newIdx < 0) return;
        bool changed = false;
        if (activeIndex_ >= 0) {
            int handled = activeIndex_;
            changed |= addDay(handled, todayIso());
            (void)oldIdx;
        }
        activeIndex_ = newIdx;
        changed |= addDay(newIdx, todayIso());
        save();
        (void)changed;
    }

    // Marks the active day and updates/positions the overlay. allowDisplay is false
    // while a fullscreen game/video is auto-silencing the cat.
    void update(bool allowDisplay) {
        accumulateCompanionTime();
        if (hwnd_ && activeIndex_ >= 0 && addDay(activeIndex_, todayIso())) save();
        if (dragging_) return;
        if (!hwnd_ || !allowDisplay || !state_.visible || activeIndex_ < 0) {
            hideWindow();
            return;
        }

        HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (!taskbar || !IsWindowVisible(taskbar)) { hideWindow(); return; }
        RECT tb{};
        if (!GetWindowRect(taskbar, &tb) || tb.right - tb.left < 24 || tb.bottom - tb.top < 24) {
            hideWindow();
            return;
        }
        HMONITOR mon = MonitorFromWindow(taskbar, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (!mon || !GetMonitorInfoW(mon, &mi)) { hideWindow(); return; }
        RECT inter{};
        inter.left = std::max(tb.left, mi.rcMonitor.left);
        inter.top = std::max(tb.top, mi.rcMonitor.top);
        inter.right = std::min(tb.right, mi.rcMonitor.right);
        inter.bottom = std::min(tb.bottom, mi.rcMonitor.bottom);
        if (inter.right <= inter.left || inter.bottom <= inter.top) { hideWindow(); return; }
        bool horizontal = (tb.right - tb.left) >= (tb.bottom - tb.top);
        int visibleThickness = horizontal ? (inter.bottom - inter.top) : (inter.right - inter.left);
        if (visibleThickness < 12) { hideWindow(); return; }

        HWND tray = FindWindowExW(taskbar, nullptr, L"TrayNotifyWnd", nullptr);
        RECT trayRect{};
        if (!tray || !GetWindowRect(tray, &trayRect)) trayRect = tb;

        double scale = 1.0;
        using GetDpiForWindowFn = UINT (WINAPI *)(HWND);
        static GetDpiForWindowFn getDpi = reinterpret_cast<GetDpiForWindowFn>(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
        if (getDpi) {
            UINT dpi = getDpi(taskbar);
            if (dpi >= 48) scale = static_cast<double>(dpi) / 96.0;
        }

        std::wstring display = buildText();
        bool light = lightTaskbarTheme();
        COLORREF textColor;
        if (state_.color == L"auto") {
            textColor = light ? RGB(32, 32, 32) : RGB(245, 245, 245);
        } else if (isHexColor(state_.color)) {
            textColor = parseHexColor(state_.color);
        } else {
            textColor = light ? RGB(32, 32, 32) : RGB(245, 245, 245);
        }

        HFONT font = makeFont(scale);
        if (!font) { hideWindow(); return; }
        HDC measureDc = GetDC(nullptr);
        HGDIOBJ oldFont = SelectObject(measureDc, font);
        TEXTMETRICW tm{};
        GetTextMetricsW(measureDc, &tm);
        int lineHeight = std::max(8, static_cast<int>(tm.tmHeight) + 1);
        int spacingPx = std::max(0, static_cast<int>(std::lround(state_.letterSpacing * scale)));

        std::vector<std::wstring> lines;
        int textW = 0;
        if (horizontal) {
            lines.push_back(display);
            if (spacingPx > 0) {
                auto chars = glyphs(display);
                for (const auto& ch : chars) {
                    SIZE sz{};
                    GetTextExtentPoint32W(measureDc, ch.c_str(), static_cast<int>(ch.size()), &sz);
                    textW += static_cast<int>(sz.cx);
                }
                if (chars.size() > 1) textW += spacingPx * static_cast<int>(chars.size() - 1);
            } else {
                SIZE sz{};
                GetTextExtentPoint32W(measureDc, display.c_str(), static_cast<int>(display.size()), &sz);
                textW = sz.cx;
            }
        } else {
            lines = glyphs(display);
            for (const auto& line : lines) {
                SIZE sz{};
                GetTextExtentPoint32W(measureDc, line.c_str(), static_cast<int>(line.size()), &sz);
                textW = std::max(textW, static_cast<int>(sz.cx));
            }
        }
        SelectObject(measureDc, oldFont);
        ReleaseDC(nullptr, measureDc);

        int lineStride = lineHeight + (horizontal ? 0 : spacingPx);
        int winW = textW + 16;
        int winH = horizontal ? (lineHeight + 9) : (lineStride * static_cast<int>(lines.size()) + 9);
        winW = std::max(winW, 20);
        winH = std::max(winH, 20);
        int tbW = tb.right - tb.left;
        int tbH = tb.bottom - tb.top;
        if (horizontal) {
            if (winH > tbH) winH = tbH;
            if (winW > tbW) winW = tbW;
        } else {
            if (winW > tbW) winW = tbW;
            if (winH > tbH) winH = tbH;
        }

        int posX = 0, posY = 0;
        if (horizontal) {
            int minX = tb.left, maxX = tb.right - winW;
            if (maxX < minX) maxX = minX;
            if (state_.hasOffsetX) {
                posX = tb.left + static_cast<int>(std::lround(state_.offsetX * scale));
            } else {
                posX = trayRect.left - winW - static_cast<int>(std::lround(8.0 * scale));
            }
            posX = std::clamp(posX, minX, maxX);
            posY = tb.top + (tbH - winH) / 2;
        } else {
            int minY = tb.top, maxY = tb.bottom - winH;
            if (maxY < minY) maxY = minY;
            if (state_.hasOffsetY) {
                posY = tb.top + static_cast<int>(std::lround(state_.offsetY * scale));
            } else {
                posY = trayRect.top - winH - static_cast<int>(std::lround(8.0 * scale));
            }
            posY = std::clamp(posY, minY, maxY);
            posX = tb.left + (tbW - winW) / 2;
        }

        windowHorizontal_ = horizontal;
        dpiScale_ = scale;
        taskbarRect_ = tb;
        applyHitTestStyle();

        std::wstring key = display + L"|" + state_.fontFace + L"|" + std::to_wstring(state_.fontPt) +
                           (state_.bold ? L"|b" : L"|n") + (state_.italic ? L"|i" : L"|r") +
                           L"|" + std::to_wstring(static_cast<int>(textColor)) +
                           L"|" + (horizontal ? L"h" : L"v") +
                           L"|s" + std::to_wstring(spacingPx) +
                           L"|" + std::to_wstring(winW) + L"|" + std::to_wstring(winH) +
                           L"|" + std::to_wstring(posX) + L"|" + std::to_wstring(posY);

        if (!shown_ || key != lastKey_) {
            if (!drawAndPresent(posX, posY, winW, winH, lines, font, textColor, horizontal, lineHeight, spacingPx)) {
                DeleteObject(font);
                hideWindow();
                return;
            }
            lastKey_ = key;
        }
        DeleteObject(font);
        if (shown_) {
            SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        }
    }

    bool hitTest(POINT pt) const {
        return shown_ && PtInRect(&windowRect_, pt) != FALSE;
    }
    bool visiblePref() const { return state_.visible; }
    bool locked() const { return state_.locked; }
    bool simple() const { return state_.simple; }
    const std::wstring& color() const { return state_.color; }
    const std::wstring& fontFace() const { return state_.fontFace; }
    double fontPt() const { return state_.fontPt; }
    double letterSpacing() const { return state_.letterSpacing; }
    void setLetterSpacing(double value) {
        if (!std::isfinite(value)) return;
        state_.letterSpacing = std::clamp(value, 0.0, 8.0);
        save();
    }
    bool bold() const { return state_.bold; }
    bool italic() const { return state_.italic; }
    int activeCatIndex() const { return activeIndex_; }

    void toggleVisible() { state_.visible = !state_.visible; save(); }
    void toggleSimple() { state_.simple = !state_.simple; save(); }
    void toggleLocked() {
        if (!state_.locked) captureCurrentOffset();
        state_.locked = !state_.locked;
        applyHitTestStyle();
        save();
    }

    void setColorAuto() { state_.color = L"auto"; save(); }
    void setPaletteColor(int idx) {
        const auto& p = palette();
        if (idx < 0 || idx >= static_cast<int>(p.size())) return;
        state_.color = p[idx].hex;
        save();
    }

    bool chooseFont(HWND owner) {
        HDC screen = GetDC(nullptr);
        int dpiY = screen ? std::max(48, GetDeviceCaps(screen, LOGPIXELSY)) : 96;
        if (screen) ReleaseDC(nullptr, screen);
        LOGFONTW lf{};
        lf.lfHeight = -MulDiv(static_cast<int>(std::lround(state_.fontPt)), dpiY, 72);
        lf.lfWeight = state_.bold ? FW_BOLD : FW_NORMAL;
        lf.lfItalic = state_.italic ? TRUE : FALSE;
        lf.lfCharSet = DEFAULT_CHARSET;
        lf.lfQuality = ANTIALIASED_QUALITY;
        wcsncpy(lf.lfFaceName, state_.fontFace.c_str(), LF_FACESIZE - 1);
        lf.lfFaceName[LF_FACESIZE - 1] = L'\0';
        CHOOSEFONTW cf{};
        cf.lStructSize = sizeof(cf);
        cf.hwndOwner = owner;
        cf.lpLogFont = &lf;
        cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOVERTFONTS |
                   CF_LIMITSIZE | CF_NOSCRIPTSEL;
        cf.nSizeMin = 6;
        cf.nSizeMax = 30;
        cf.iPointSize = static_cast<LONG>(std::lround(state_.fontPt * 10.0));
        if (!ChooseFontW(&cf)) return false;

        double pt = cf.iPointSize > 0 ? static_cast<double>(cf.iPointSize) / 10.0
                                       : -static_cast<double>(lf.lfHeight) * 72.0 / dpiY;
        if (pt < 6.0) pt = 6.0;
        if (pt > 30.0) pt = 30.0;
        state_.fontPt = pt;
        state_.fontFace = lf.lfFaceName;
        if (state_.fontFace.empty()) state_.fontFace = L"Microsoft YaHei UI";
        state_.bold = lf.lfWeight >= FW_SEMIBOLD;
        state_.italic = lf.lfItalic != FALSE;
        save();
        return true;
    }

    bool editCurrentName(HWND owner) {
        if (activeIndex_ < 0 || activeIndex_ >= CatCount) return false;
        NameDialogContext ctx;
        ctx.initial = state_.cats[activeIndex_].name;
        if (ctx.initial.empty()) ctx.initial = defaultName(activeIndex_);
        if (!promptName(owner, std::wstring(L"自定义猫名 - ") + defaultName(activeIndex_), ctx)) return false;
        std::wstring value = ctx.result;
        while (!value.empty() && (value.back() == L'\r' || value.back() == L'\n' || value.back() == L' ')) value.pop_back();
        while (!value.empty() && value.front() == L' ') value.erase(value.begin());
        if (value.empty()) value = defaultName(activeIndex_);
        if (value == state_.cats[activeIndex_].name) return false;
        state_.cats[activeIndex_].name = value;
        save();
        return true;
    }

    void captureCurrentOffset() {
        if (!shown_) return;
        double scale = std::max(0.001, dpiScale_);
        if (windowHorizontal_) {
            state_.offsetX = (windowRect_.left - taskbarRect_.left) / scale;
            state_.hasOffsetX = true;
        } else {
            state_.offsetY = (windowRect_.top - taskbarRect_.top) / scale;
            state_.hasOffsetY = true;
        }
    }

    // Sync history from older CatCursor folders after a version update.
    // Paths are ordered newest-first. Existing local data always wins for
    // appearance; days are unioned and elapsed time keeps the larger total.
    // If this version has no companion file yet, the newest legacy file also
    // supplies its settings. Custom names survive default-name resets.
    bool mergeLegacyHistory(const std::vector<std::wstring>& legacyPaths) {
        if (path_.empty() || legacyPaths.empty()) return false;
        std::error_code existsEc;
        bool hadCurrent = std::filesystem::exists(path_, existsEc);
        State original = state_;
        std::wstring originalPath = path_;
        std::vector<State> legacyStates;
        legacyStates.reserve(legacyPaths.size());
        for (const auto& legacyPath : legacyPaths) {
            if (legacyPath.empty() || _wcsicmp(legacyPath.c_str(), originalPath.c_str()) == 0) continue;
            path_ = legacyPath;
            bool ok = load();
            if (ok) legacyStates.push_back(state_);
        }
        path_ = originalPath;
        state_ = original;
        if (legacyStates.empty()) return false;

        bool changed = false;
        if (!hadCurrent) {
            state_ = legacyStates.front();
            changed = true;
        }
        for (const State& legacy : legacyStates) {
            for (int i = 0; i < CatCount; ++i) {
                if (legacy.cats[i].companionSeconds > state_.cats[i].companionSeconds) {
                    state_.cats[i].companionSeconds = legacy.cats[i].companionSeconds;
                    changed = true;
                }
                for (const auto& day : legacy.cats[i].days) {
                    auto& days = state_.cats[i].days;
                    if (std::find(days.begin(), days.end(), day) == days.end()) {
                        days.push_back(day);
                        changed = true;
                    }
                }
                std::sort(state_.cats[i].days.begin(), state_.cats[i].days.end());
            }
        }
        // On a first run in a freshly unzipped folder the newest legacy state
        // (adopted above) is the base. Pull a custom name from any older
        // source only if that base still has the default name. Once a local
        // companion file exists its names are never overwritten automatically.
        if (!hadCurrent) {
            for (const State& legacy : legacyStates) {
                for (int i = 0; i < CatCount; ++i) {
                    bool currentIsDefault = state_.cats[i].name.empty() ||
                                            state_.cats[i].name == defaultName(i);
                    bool legacyIsCustom = !legacy.cats[i].name.empty() &&
                                          legacy.cats[i].name != defaultName(i);
                    if (currentIsDefault && legacyIsCustom) {
                        state_.cats[i].name = legacy.cats[i].name;
                        changed = true;
                    }
                }
            }
        }
        if (changed) save();
        return changed;
    }

    const State& state() const { return state_; }

private:
    struct NameDialogContext {
        std::wstring initial;
        std::wstring result;
    };

    HINSTANCE hInst_ = nullptr;
    std::wstring path_;
    State state_;
    HWND hwnd_ = nullptr;
    int activeIndex_ = -1;
    bool shown_ = false;
    bool dragging_ = false;
    bool windowHorizontal_ = true;
    RECT windowRect_{};
    RECT taskbarRect_{};
    RECT dragStartWindow_{};
    POINT dragStartCursor_{};
    double dpiScale_ = 1.0;
    std::wstring lastKey_;
    std::chrono::steady_clock::time_point lastTimeTick_{};
    bool hasTimeTick_ = false;
    double unsavedTime_ = 0.0;

    void accumulateCompanionTime() {
        auto now = std::chrono::steady_clock::now();
        if (!hasTimeTick_) {
            lastTimeTick_ = now;
            hasTimeTick_ = true;
            return;
        }
        double dt = std::chrono::duration<double>(now - lastTimeTick_).count();
        lastTimeTick_ = now;
        if (!(dt > 0.0)) return;
        // A timer can arrive late (system sleep/standby). Do not turn a long gap
        // into apparent companionship time; retain at most a small catch-up.
        dt = std::min(dt, 2.0);
        if (activeIndex_ < 0 || activeIndex_ >= CatCount) return;
        state_.cats[activeIndex_].companionSeconds += dt;
        unsavedTime_ += dt;
        if (unsavedTime_ >= 5.0) {
            save();
            unsavedTime_ = 0.0;
        }
    }

    std::wstring buildText() const {
        if (activeIndex_ < 0) return {};
        const CatInfo& c = state_.cats[activeIndex_];
        int days = static_cast<int>(c.days.size());
        std::wstring name = c.name.empty() ? defaultName(activeIndex_) : c.name;
        if (state_.simple) return name + std::to_wstring(days) + L"天";
        return name + L"已陪伴" + std::to_wstring(days) + L"天";
    }

    bool addDay(int idx, const std::wstring& date) {
        if (idx < 0 || idx >= CatCount || !validDate(date)) return false;
        auto& days = state_.cats[idx].days;
        if (std::find(days.begin(), days.end(), date) != days.end()) return false;
        days.push_back(date);
        std::sort(days.begin(), days.end());
        return true;
    }

    bool load() {
        state_ = makeDefaultState();
        std::ifstream in(std::filesystem::path(path_), std::ios::binary);
        if (!in) return false;
        std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF &&
            static_cast<unsigned char>(raw[1]) == 0xBB && static_cast<unsigned char>(raw[2]) == 0xBF) {
            raw.erase(0, 3);
        }
        State s = makeDefaultState();
        std::wstring text = utf8ToWide(raw);
        std::wstringstream ss(text);
        std::wstring line;
        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == L'\r') line.pop_back();
            if (line.empty() || line[0] == L'#') continue;
            size_t eq = line.find(L'=');
            if (eq == std::wstring::npos) continue;
            std::wstring key = line.substr(0, eq);
            std::wstring value = line.substr(eq + 1);
            if (key == L"visible") s.visible = value == L"1";
            else if (key == L"locked") s.locked = value == L"1";
            else if (key == L"simple") s.simple = value == L"1";
            else if (key == L"color" && (value == L"auto" || isHexColor(value))) s.color = value;
            else if (key == L"font" && !value.empty()) s.fontFace = value;
            else if (key == L"fontpt") {
                double v = wcstod(value.c_str(), nullptr);
                if (v >= 6.0 && v <= 30.0) s.fontPt = v;
            } else if (key == L"spacing") {
                double v = wcstod(value.c_str(), nullptr);
                if (std::isfinite(v) && v >= 0.0 && v <= 8.0) s.letterSpacing = v;
            } else if (key == L"bold") s.bold = value == L"1";
            else if (key == L"italic") s.italic = value == L"1";
            else if (key == L"offsetx") {
                if (!value.empty()) { double v = wcstod(value.c_str(), nullptr); if (std::isfinite(v)) { s.hasOffsetX = true; s.offsetX = v; } }
            } else if (key == L"offsety") {
                if (!value.empty()) { double v = wcstod(value.c_str(), nullptr); if (std::isfinite(v)) { s.hasOffsetY = true; s.offsetY = v; } }
            } else if (key.rfind(L"name", 0) == 0 && key.size() == 5) {
                int idx = key[4] - L'0';
                if (idx >= 0 && idx < CatCount && !value.empty()) s.cats[idx].name = value;
            } else if (key.rfind(L"days", 0) == 0 && key.size() == 5) {
                int idx = key[4] - L'0';
                if (idx >= 0 && idx < CatCount) {
                    s.cats[idx].days.clear();
                    size_t pos = 0;
                    while (pos <= value.size()) {
                        size_t comma = value.find(L',', pos);
                        std::wstring d = value.substr(pos, comma == std::wstring::npos ? value.size() - pos : comma - pos);
                        if (validDate(d) && std::find(s.cats[idx].days.begin(), s.cats[idx].days.end(), d) == s.cats[idx].days.end())
                            s.cats[idx].days.push_back(d);
                        if (comma == std::wstring::npos) break;
                        pos = comma + 1;
                    }
                    std::sort(s.cats[idx].days.begin(), s.cats[idx].days.end());
                }
            } else if (key.rfind(L"time", 0) == 0 && key.size() == 5) {
                int idx = key[4] - L'0';
                double v = wcstod(value.c_str(), nullptr);
                if (idx >= 0 && idx < CatCount && std::isfinite(v) && v >= 0.0 && v < 4.0e12)
                    s.cats[idx].companionSeconds = v;
            }
        }
        for (int i = 0; i < CatCount; ++i) {
            if (s.cats[i].name.empty()) s.cats[i].name = defaultName(i);
            if (!std::isfinite(s.cats[i].companionSeconds) || s.cats[i].companionSeconds < 0.0)
                s.cats[i].companionSeconds = 0.0;
        }
        // 1.1.4 called this wolf "小狼"; migrate the untouched default name to
        // its new name while preserving any custom name the user chose.
        if (CatCount > 7 && s.cats[7].name == L"小狼") s.cats[7].name = defaultName(7);
        if (s.fontFace.empty()) s.fontFace = L"Microsoft YaHei UI";
        if (!(s.fontPt >= 6.0 && s.fontPt <= 30.0)) s.fontPt = 9.0;
        if (!std::isfinite(s.letterSpacing) || s.letterSpacing < 0.0 || s.letterSpacing > 8.0)
            s.letterSpacing = 0.0;
        if (!(s.color == L"auto" || isHexColor(s.color))) s.color = L"auto";
        if (!std::isfinite(s.offsetX)) s.hasOffsetX = false;
        if (!std::isfinite(s.offsetY)) s.hasOffsetY = false;
        state_ = std::move(s);
        return true;
    }

    void save() const {
        if (path_.empty()) return;
        std::ofstream out(std::filesystem::path(path_), std::ios::binary | std::ios::trunc);
        if (!out) return;
        auto line = [&](const char* key, const std::wstring& value) {
            out << key << '=' << wideToUtf8(value) << '\n';
        };
        line("visible", state_.visible ? L"1" : L"0");
        line("locked", state_.locked ? L"1" : L"0");
        line("simple", state_.simple ? L"1" : L"0");
        line("color", state_.color);
        line("font", state_.fontFace);
        line("fontpt", std::to_wstring(state_.fontPt));
        line("spacing", std::to_wstring(state_.letterSpacing));
        line("bold", state_.bold ? L"1" : L"0");
        line("italic", state_.italic ? L"1" : L"0");
        line("offsetx", state_.hasOffsetX ? std::to_wstring(state_.offsetX) : L"");
        line("offsety", state_.hasOffsetY ? std::to_wstring(state_.offsetY) : L"");
        for (int i = 0; i < CatCount; ++i) {
            out << "name" << i << '=' << wideToUtf8(state_.cats[i].name) << '\n';
            out << "days" << i << '=';
            for (size_t j = 0; j < state_.cats[i].days.size(); ++j) {
                if (j) out << ',';
                out << wideToUtf8(state_.cats[i].days[j]);
            }
            out << '\n';
            wchar_t secBuf[64]{};
            swprintf_s(secBuf, L"%.3f", state_.cats[i].companionSeconds);
            out << "time" << i << '=' << wideToUtf8(secBuf) << '\n';
        }
        out.flush();
    }

    HFONT makeFont(double scale) const {
        int height = std::max(8, static_cast<int>(std::lround(state_.fontPt * scale * 96.0 / 72.0)));
        return CreateFontW(-height, 0, 0, 0, state_.bold ? FW_BOLD : FW_NORMAL,
                           state_.italic ? TRUE : FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                           state_.fontFace.c_str());
    }

    void applyHitTestStyle() {
        if (!hwnd_) return;
        LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
        LONG_PTR want = ex | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE;
        if (state_.locked) want |= WS_EX_TRANSPARENT;
        else want &= ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT);
        if (want != ex) SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, want);
    }

    void hideWindow() {
        if (dragging_) {
            dragging_ = false;
            if (hwnd_) ReleaseCapture();
        }
        if (hwnd_ && shown_) ShowWindow(hwnd_, SW_HIDE);
        shown_ = false;
        lastKey_.clear();
    }

    bool drawAndPresent(int x, int y, int w, int h, const std::vector<std::wstring>& lines,
                        HFONT font, COLORREF color, bool horizontal, int lineHeight, int spacingPx) {
        HDC screen = GetDC(nullptr);
        HDC dc = CreateCompatibleDC(screen);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        ReleaseDC(nullptr, screen);
        if (!dc || !bmp || !bits) {
            if (dc) DeleteDC(dc);
            if (bmp) DeleteObject(bmp);
            return false;
        }
        HGDIOBJ oldBmp = SelectObject(dc, bmp);
        std::memset(bits, 0, static_cast<size_t>(w) * h * 4);
        HGDIOBJ oldFont = SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        if (horizontal) {
            int ty = std::max(0, (h - lineHeight) / 2);
            if (spacingPx > 0) {
                auto chars = glyphs(lines[0]);
                int totalW = 0;
                for (const auto& ch : chars) {
                    SIZE sz{};
                    GetTextExtentPoint32W(dc, ch.c_str(), static_cast<int>(ch.size()), &sz);
                    totalW += static_cast<int>(sz.cx);
                }
                if (chars.size() > 1) totalW += spacingPx * static_cast<int>(chars.size() - 1);
                int tx = std::max(0, (w - totalW) / 2);
                for (const auto& ch : chars) {
                    SIZE sz{};
                    GetTextExtentPoint32W(dc, ch.c_str(), static_cast<int>(ch.size()), &sz);
                    TextOutW(dc, tx, ty, ch.c_str(), static_cast<int>(ch.size()));
                    tx += static_cast<int>(sz.cx) + spacingPx;
                }
            } else {
                SIZE sz{};
                GetTextExtentPoint32W(dc, lines[0].c_str(), static_cast<int>(lines[0].size()), &sz);
                int tx = std::max(0, (w - static_cast<int>(sz.cx)) / 2);
                TextOutW(dc, tx, ty, lines[0].c_str(), static_cast<int>(lines[0].size()));
            }
        } else {
            int stride = lineHeight + spacingPx;
            int totalH = stride * static_cast<int>(lines.size());
            int ty = std::max(0, (h - totalH) / 2);
            for (const auto& line : lines) {
                SIZE sz{};
                GetTextExtentPoint32W(dc, line.c_str(), static_cast<int>(line.size()), &sz);
                int tx = std::max(0, (w - static_cast<int>(sz.cx)) / 2);
                TextOutW(dc, tx, ty, line.c_str(), static_cast<int>(line.size()));
                ty += stride;
            }
        }
        SelectObject(dc, oldFont);

        uint8_t cr = GetRValue(color), cg = GetGValue(color), cb = GetBValue(color);
        uint32_t* px = static_cast<uint32_t*>(bits);
        for (int i = 0; i < w * h; ++i) {
            uint8_t b = static_cast<uint8_t>(px[i] & 0xFF);
            uint8_t g = static_cast<uint8_t>((px[i] >> 8) & 0xFF);
            uint8_t r = static_cast<uint8_t>((px[i] >> 16) & 0xFF);
            uint8_t cov = std::max(r, std::max(g, b));
            if (cov == 0) {
                px[i] = 1u << 24; // alpha 1 keeps the padded widget hittable
            } else {
                uint32_t a = cov;
                px[i] = (a << 24) |
                        (static_cast<uint32_t>((cr * cov) / 255) << 16) |
                        (static_cast<uint32_t>((cg * cov) / 255) << 8) |
                        static_cast<uint32_t>((cb * cov) / 255);
            }
        }
        POINT dst{x, y};
        POINT src{0, 0};
        SIZE size{w, h};
        BLENDFUNCTION bf{};
        bf.BlendOp = AC_SRC_OVER;
        bf.SourceConstantAlpha = 255;
        bf.AlphaFormat = AC_SRC_ALPHA;
        BOOL ok = UpdateLayeredWindow(hwnd_, nullptr, &dst, &size, dc, &src, 0, &bf, ULW_ALPHA);
        SelectObject(dc, oldBmp);
        DeleteObject(bmp);
        DeleteDC(dc);
        if (!ok) return false;
        windowRect_ = {x, y, x + w, y + h};
        if (!shown_) {
            ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
            shown_ = true;
        }
        return true;
    }

    // ---- Dragging (the unlocked overlay owns the mouse; locked is click-through) ----
    LRESULT onLButtonDown() {
        if (state_.locked || !shown_) return 0;
        if (!GetCursorPos(&dragStartCursor_)) return 0;
        GetWindowRect(hwnd_, &dragStartWindow_);
        dragging_ = true;
        SetCapture(hwnd_);
        return 0;
    }

    LRESULT onMouseMove() {
        if (!dragging_) return 0;
        POINT cur{};
        GetCursorPos(&cur);
        int dx = cur.x - dragStartCursor_.x;
        int dy = cur.y - dragStartCursor_.y;
        int left = dragStartWindow_.left;
        int top = dragStartWindow_.top;
        if (windowHorizontal_) {
            int maxLeft = taskbarRect_.right - (dragStartWindow_.right - dragStartWindow_.left);
            int minLeft = taskbarRect_.left;
            if (maxLeft < minLeft) maxLeft = minLeft;
            left = std::clamp(left + dx, minLeft, maxLeft);
        } else {
            int maxTop = taskbarRect_.bottom - (dragStartWindow_.bottom - dragStartWindow_.top);
            int minTop = taskbarRect_.top;
            if (maxTop < minTop) maxTop = minTop;
            top = std::clamp(top + dy, minTop, maxTop);
        }
        if (left != windowRect_.left || top != windowRect_.top) {
            SetWindowPos(hwnd_, HWND_TOPMOST, left, top, 0, 0,
                         SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            int w = windowRect_.right - windowRect_.left;
            int h = windowRect_.bottom - windowRect_.top;
            windowRect_ = {left, top, left + w, top + h};
        }
        return 0;
    }

    LRESULT onLButtonUp() {
        if (!dragging_) return 0;
        dragging_ = false;
        ReleaseCapture();
        finishDragSave();
        return 0;
    }

    void finishDragSave() {
        if (windowRect_.right == 0 && windowRect_.bottom == 0) return;
        double scale = std::max(0.001, dpiScale_);
        if (windowHorizontal_) {
            state_.offsetX = (windowRect_.left - taskbarRect_.left) / scale;
            state_.hasOffsetX = true;
        } else {
            state_.offsetY = (windowRect_.top - taskbarRect_.top) / scale;
            state_.hasOffsetY = true;
        }
        save();
        lastKey_.clear();
    }

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        Overlay* self = reinterpret_cast<Overlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = static_cast<Overlay*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            if (self) self->hwnd_ = hwnd;
            return TRUE;
        }
        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
        switch (msg) {
            case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
            case WM_LBUTTONDOWN: return self->onLButtonDown();
            case WM_MOUSEMOVE: return self->onMouseMove();
            case WM_LBUTTONUP: return self->onLButtonUp();
            case WM_CAPTURECHANGED:
                if (self->dragging_) {
                    self->dragging_ = false;
                    self->finishDragSave();
                }
                return 0;
            case WM_SETCURSOR:
                if (LOWORD(lp) == HTCLIENT && !self->state_.locked) {
                    SetCursor(LoadCursorW(nullptr, IDC_SIZEALL));
                    return TRUE;
                }
                break;
            case WM_ERASEBKGND: return 1;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    static INT_PTR CALLBACK nameDialogProc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_INITDIALOG) {
            auto* ctx = reinterpret_cast<NameDialogContext*>(lp);
            SetWindowLongPtrW(hDlg, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(ctx));
            SetDlgItemTextW(hDlg, 102, ctx->initial.c_str());
            SendDlgItemMessageW(hDlg, 102, EM_SETLIMITTEXT, 24, 0);
            SetFocus(GetDlgItem(hDlg, 102));
            SendDlgItemMessageW(hDlg, 102, EM_SETSEL, 0, -1);
            return FALSE;
        }
        auto* ctx = reinterpret_cast<NameDialogContext*>(GetWindowLongPtrW(hDlg, GWLP_USERDATA));
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id == IDOK) {
                wchar_t buf[128]{};
                GetDlgItemTextW(hDlg, 102, buf, 128);
                if (ctx) ctx->result = buf;
                EndDialog(hDlg, 1);
                return TRUE;
            }
            if (id == IDCANCEL) {
                EndDialog(hDlg, 0);
                return TRUE;
            }
        } else if (msg == WM_CLOSE) {
            EndDialog(hDlg, 0);
            return TRUE;
        }
        return FALSE;
    }

    bool promptName(HWND owner, const std::wstring& title, NameDialogContext& ctx) {
        std::vector<BYTE> buf;
        auto put16 = [&](uint16_t v) {
            buf.push_back(static_cast<BYTE>(v & 0xFF));
            buf.push_back(static_cast<BYTE>((v >> 8) & 0xFF));
        };
        auto put32 = [&](uint32_t v) {
            put16(static_cast<uint16_t>(v & 0xFFFF));
            put16(static_cast<uint16_t>((v >> 16) & 0xFFFF));
        };
        auto putStr = [&](const wchar_t* s) {
            size_t n = wcslen(s) + 1;
            const BYTE* p = reinterpret_cast<const BYTE*>(s);
            buf.insert(buf.end(), p, p + n * sizeof(wchar_t));
        };
        auto align4 = [&]() { while ((buf.size() & 3u) != 0) buf.push_back(0); };

        put32(DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_SETFONT);
        put32(0); // extended style
        put16(4); // item count
        put16(0); put16(0); put16(220); put16(92);
        put16(0); put16(0); // menu, class
        putStr(title.c_str());
        put16(9); // font point size in dialog template
        putStr(L"Microsoft YaHei UI");
        align4();

        auto addItem = [&](DWORD style, DWORD exStyle, short x, short y, short cx, short cy,
                           WORD id, WORD classAtom, const wchar_t* text) {
            align4();
            put32(style); put32(exStyle);
            put16(static_cast<uint16_t>(x)); put16(static_cast<uint16_t>(y));
            put16(static_cast<uint16_t>(cx)); put16(static_cast<uint16_t>(cy));
            put16(id);
            put16(0xFFFF); put16(classAtom);
            putStr(text);
            put16(0); // no creation data
        };

        addItem(WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 12, 12, 196, 12, 101, 0x0082, L"当前猫名（最多 24 个字，留空恢复默认）：");
        addItem(WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL | ES_LEFT, 0,
                12, 28, 196, 14, 102, 0x0081, L"");
        addItem(WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 62, 57, 44, 14, IDOK, 0x0080, L"确定");
        addItem(WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, 114, 57, 44, 14, IDCANCEL, 0x0080, L"取消");

        INT_PTR result = DialogBoxIndirectParamW(hInst_, reinterpret_cast<LPCDLGTEMPLATEW>(buf.data()),
                                                 owner, nameDialogProc, reinterpret_cast<LPARAM>(&ctx));
        return result > 0;
    }
};

} // namespace companion
