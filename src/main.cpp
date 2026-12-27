#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <psapi.h>

#include "canvas2d.h"
#include "cat_pose.h"
#include "cat_clips.h"
#include "cat_rig.h"
#include "cat_controller.h"
#include "yarn.h"
#include "laser.h"
#include "taskbar_helpers.h"
#include "audio_nod.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "comdlg32.lib")

namespace {

constexpr UINT IDI_APPICON = 101;
constexpr UINT WM_APP_TRAY  = WM_APP + 1;
constexpr UINT WM_APP_MOUSE = WM_APP + 2;
constexpr UINT WM_APP_GUARD_DEAD = WM_APP + 3;
constexpr UINT WM_APP_WAKE  = WM_APP + 4;

constexpr UINT IDM_COAT_BLACK  = 1001;
constexpr UINT IDM_COAT_ORANGE = 1002;
constexpr UINT IDM_COAT_CALICO = 1003;
constexpr UINT IDM_COAT_JIANZHOU = 1004;
constexpr UINT IDM_COAT_RAGDOLL = 1005;
constexpr UINT IDM_COAT_TABBY   = 1006;
constexpr UINT IDM_COAT_SIAMESE = 1007;
constexpr UINT IDM_COAT_ABYSSINIAN = 1008;
constexpr UINT IDM_COAT_WOLF = 1009;
constexpr UINT IDM_SIZE_SMALL  = 1010;
constexpr UINT IDM_SIZE_MEDIUM = 1011;
constexpr UINT IDM_SIZE_LARGE  = 1012;
constexpr UINT IDM_FPS_AUTO    = 1015;
constexpr UINT IDM_FPS_60      = 1016;
constexpr UINT IDM_FPS_30      = 1017;
constexpr UINT IDM_CUR_CATNIP        = 1030;
constexpr UINT IDM_CUR_NATIVE        = 1031;
constexpr UINT IDM_CUR_CATNIP_STATIC = 1032;
constexpr UINT IDM_CUR_LASER_DOT     = 1033;
constexpr UINT IDM_CUR_LEGACY        = 1034;
constexpr UINT IDM_AUTO_FS           = 1035;
constexpr UINT IDM_AUTOSTART         = 1036;
constexpr UINT IDM_HIDE_CAPTURE      = 1037;
constexpr UINT IDM_YARN_ALWAYS       = 1040;
constexpr UINT IDM_YARN_HIDE_FILE    = 1041;
constexpr UINT IDM_YARN_OFF          = 1042;
constexpr UINT IDM_TOGGLE            = 1020;
constexpr UINT IDM_EXIT              = 1021;
constexpr UINT IDM_TRAY_SETTINGS     = 1056;
constexpr UINT IDM_PIN_CAT           = 1057;
constexpr UINT IDM_HIDE_CAT          = 1058;
constexpr UINT IDM_MUSIC_NOD         = 1059;
constexpr UINT IDM_COAT_LUOXIAOHEI   = 1060;
constexpr UINT IDM_COAT_COW          = 1062;
constexpr UINT IDM_TASKBAR_TEXT_VISIBLE       = 1160;
constexpr UINT IDM_TASKBAR_TEXT_LOCKED        = 1161;
constexpr UINT IDM_TASKBAR_TEXT_EDIT          = 1162;
constexpr UINT IDM_TASKBAR_TEXT_FONT          = 1163;
constexpr UINT IDM_TASKBAR_TEXT_BG_ACRYLIC    = 1164;
constexpr UINT IDM_TASKBAR_TEXT_BG_FROSTED    = 1165;
constexpr UINT IDM_TASKBAR_TEXT_BG_SOLID      = 1166;
constexpr UINT IDM_TASKBAR_TEXT_BG_OUTLINE    = 1167;
constexpr UINT IDM_TASKBAR_TEXT_RESET_POS     = 1170;
constexpr UINT IDM_TASKBAR_TEXT_BG_TRANSPARENT = 1171;
constexpr UINT IDM_TASKBAR_TEXT_COLOR_BASE    = 1240; // 24 solid background colors
constexpr UINT IDM_CAT_DISTANCE_BASE          = 1300; // cat-to-cursor distance presets
constexpr int kCursorDistanceValues[]         = {0, 20, 40, 60, 80, 100, 120, 140};
constexpr UINT IDM_SLEEP_CANCELLED            = 1061;
constexpr UINT IDM_SLEEP_DELAY_BASE           = 1320;
constexpr int kSleepDelayValues[]             = {5, 15, 30, 60, 120, 300, 600}; // seconds
constexpr UINT IDM_CAT_OPACITY_BASE           = 1340;
constexpr int kCatOpacityValues[]             = {100, 90, 80, 70, 60, 50, 40, 30, 20, 10};

bool isCursorDistanceOption(int value) {
    for (int option : kCursorDistanceValues) {
        if (option == value) return true;
    }
    return false;
}

bool isSleepDelayOption(int value) {
    for (int option : kSleepDelayValues) {
        if (option == value) return true;
    }
    return false;
}
bool isCatOpacityOption(int value) {
    for (int option : kCatOpacityValues) {
        if (option == value) return true;
    }
    return false;
}

// Win10 2004+ / Win11 display affinity flag: completely invisible to screenshots & screen capture (no black box)
constexpr DWORD kWdaNone               = 0x00000000u;
constexpr DWORD kWdaExcludeFromCapture = 0x00000011u;
constexpr wchar_t kPrefsRegKey[]       = L"Software\\CatCursor";

enum class YarnMode : int {
    Always         = 0, // 始终显示毛线球
    HideOnFileDrag = 1, // 拖动文件时自动隐藏毛线球（保持光标可见）
    Disabled       = 2  // 全部关闭毛线球
};

constexpr UINT_PTR IDT_FULLSCREEN_CHECK = 1;
constexpr double kLongPressMs = 600.0;
constexpr double kTimeBubbleLingerMs = 1800.0;

struct SpriteBox {
    double dipSize;
    double anchorX;
    double anchorY;
    double yarnDip;
};

SpriteBox spriteBoxForSize(int sizeVal) {
    if (sizeVal <= 55) return {200.0, 100.0, 127.0, 180.0};
    if (sizeVal <= 78) return {240.0, 120.0, 152.0, 220.0};
    return {300.0, 150.0, 190.0, 300.0};
}

// High-resolution monotonic clock in milliseconds
double nowMs() {
    static LARGE_INTEGER freq = []() {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER cnt;
    QueryPerformanceCounter(&cnt);
    return static_cast<double>(cnt.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
}

std::wstring getExePath() {
    wchar_t buf[MAX_PATH * 4]{};
    DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    return std::wstring(buf, n);
}

std::wstring getExeDir() {
    std::wstring p = getExePath();
    size_t pos = p.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : p.substr(0, pos);
}

// Screen backdrop capture + separable box blur for the frosted-glass tooltip.
// Returns BGRA pixels; uses a neutral grey if screen capture is unavailable.
std::vector<uint32_t> captureBlurredBackdrop(int sx, int sy, int w, int h, int radius) {
    const size_t N = static_cast<size_t>(w) * h;
    if (N == 0) return {};
    std::vector<uint32_t> pixels(N, 0x00808080u);
    HDC screen = GetDC(nullptr);
    if (screen) {
        HDC mem = CreateCompatibleDC(screen);
        if (mem) {
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            void* bits = nullptr;
            HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (bmp && bits) {
                HGDIOBJ old = SelectObject(mem, bmp);
                BOOL ok = BitBlt(mem, 0, 0, w, h, screen, sx, sy, SRCCOPY | CAPTUREBLT);
                if (!ok) ok = BitBlt(mem, 0, 0, w, h, screen, sx, sy, SRCCOPY);
                if (ok) std::memcpy(pixels.data(), bits, N * sizeof(uint32_t));
                SelectObject(mem, old);
            }
            if (bmp) DeleteObject(bmp);
            DeleteDC(mem);
        }
        ReleaseDC(nullptr, screen);
    }
    for (auto& p : pixels) p &= 0x00FFFFFFu; // screenshot alpha is not used

    radius = std::clamp(radius, 0, 48);
    if (radius > 0) {
        std::vector<uint32_t> temp(N, 0);
        auto pass = [&](const std::vector<uint32_t>& src, std::vector<uint32_t>& dst, bool horizontal) {
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    int sb = 0, sg = 0, sr = 0, n = 0;
                    int a0 = horizontal ? std::max(0, x - radius) : std::max(0, y - radius);
                    int a1 = horizontal ? std::min(w - 1, x + radius) : std::min(h - 1, y + radius);
                    for (int k = a0; k <= a1; ++k) {
                        uint32_t p = horizontal ? src[static_cast<size_t>(y) * w + k]
                                                : src[static_cast<size_t>(k) * w + x];
                        sb += p & 0xFF;
                        sg += (p >> 8) & 0xFF;
                        sr += (p >> 16) & 0xFF;
                        ++n;
                    }
                    dst[static_cast<size_t>(y) * w + x] =
                        (static_cast<uint32_t>(sr / n) << 16) |
                        (static_cast<uint32_t>(sg / n) << 8) |
                        static_cast<uint32_t>(sb / n);
                }
            }
        };
        for (int p = 0; p < 2; ++p) {
            pass(pixels, temp, true);
            pass(temp, pixels, false);
        }
    }
    return pixels;
}

// Bundled fonts are loaded as process-private font resources. They become
// enumerable in the app's font chooser (including after a restart) without
// installing anything system-wide. Keep their paths for the process lifetime
// so the OS releases the resources when the process exits.
std::vector<std::wstring> g_bundledFontPaths;

int loadBundledFonts() {
    static bool attempted = false;
    static int loaded = 0;
    if (attempted) return loaded;
    attempted = true;
    std::wstring fontDir = getExeDir() + L"\\fonts";
    std::error_code ec;
    if (!std::filesystem::is_directory(fontDir, ec)) return 0;
    std::filesystem::directory_iterator it(fontDir, std::filesystem::directory_options::skip_permission_denied, ec);
    const std::filesystem::directory_iterator end;
    while (!ec && it != end) {
        std::error_code fec;
        if (it->is_regular_file(fec)) {
            std::wstring path = it->path().wstring();
            std::wstring ext = it->path().extension().wstring();
            if (_wcsicmp(ext.c_str(), L".ttf") == 0 || _wcsicmp(ext.c_str(), L".otf") == 0 ||
                _wcsicmp(ext.c_str(), L".ttc") == 0) {
                if (AddFontResourceExW(path.c_str(), 0x10 /* FR_PRIVATE */, nullptr) > 0) {
                    g_bundledFontPaths.push_back(path);
                    ++loaded;
                }
            }
        }
        it.increment(ec);
    }
    if (loaded > 0) {
        DWORD_PTR unusedResult = 0;
        SendMessageTimeoutW(HWND_BROADCAST, WM_FONTCHANGE, 0, 0,
                            SMTO_ABORTIFHUNG | SMTO_BLOCK, 1000, &unusedResult);
    }
    return loaded;
}

// Find a data file (taskbar-text.txt) from previous CatCursor
// folders so a freshly unzipped or renamed version can automatically restore
// it. Parent/grandparent version folders, user folders and fixed-drive roots
// are checked (directories whose name contains "CatCursor", including the
// renamed "Shiroko-CatCursor-..." release folders). This is read-only.
std::vector<std::wstring> findLegacyDataFile(const std::wstring& fileName,
                                             const std::wstring& currentDataPath) {
    namespace fs = std::filesystem;
    std::vector<std::wstring> found;
    auto normalized = [](const std::wstring& p) {
        std::wstring buf(32768, L'\0');
        DWORD n = GetFullPathNameW(p.c_str(), static_cast<DWORD>(buf.size()), buf.data(), nullptr);
        if (n == 0) return p;
        if (n >= buf.size()) {
            buf.resize(n);
            n = GetFullPathNameW(p.c_str(), static_cast<DWORD>(buf.size()), buf.data(), nullptr);
        }
        if (n == 0 || n >= buf.size()) return p;
        buf.resize(n);
        return buf;
    };
    const std::wstring currentNorm = normalized(currentDataPath);
    auto addCandidate = [&](const fs::path& file) {
        std::error_code ec;
        if (!fs::is_regular_file(file, ec)) return;
        auto size = fs::file_size(file, ec);
        if (ec || size == 0 || size > 16 * 1024 * 1024) return;
        std::wstring norm = normalized(file.wstring());
        if (_wcsicmp(norm.c_str(), currentNorm.c_str()) == 0) return;
        for (const auto& f : found) {
            if (_wcsicmp(f.c_str(), norm.c_str()) == 0) return;
        }
        found.push_back(norm);
    };
    auto scanVersionDirs = [&](const fs::path& parent) {
        std::error_code ec;
        if (parent.empty() || !fs::is_directory(parent, ec)) return;
        fs::directory_iterator it(parent, fs::directory_options::skip_permission_denied, ec);
        const fs::directory_iterator end;
        while (!ec && it != end) {
            std::error_code de;
            if (it->is_directory(de)) {
                std::wstring name = it->path().filename().wstring();
                if (!name.empty()) CharLowerW(name.data());
                if (name.find(L"catcursor") != std::wstring::npos) {
                    const fs::path versionDir = it->path();
                    addCandidate(versionDir / fileName);
                    // Renamed release ZIPs (Shiroko-CatCursor-...) unpack into
                    // an outer folder that contains another version folder;
                    // look one level lower for the actual data files too.
                    std::error_code sec;
                    fs::directory_iterator sub(versionDir, fs::directory_options::skip_permission_denied, sec);
                    const fs::directory_iterator subEnd;
                    while (!sec && sub != subEnd) {
                        std::error_code sde;
                        if (sub->is_directory(sde)) {
                            std::wstring subName = sub->path().filename().wstring();
                            if (!subName.empty()) CharLowerW(subName.data());
                            if (subName.find(L"catcursor") != std::wstring::npos) {
                                addCandidate(sub->path() / fileName);
                            }
                        }
                        sub.increment(sec);
                    }
                }
            }
            it.increment(ec);
        }
    };

    fs::path exeDir = fs::path(getExeDir());
    scanVersionDirs(exeDir.parent_path());
    scanVersionDirs(exeDir.parent_path().parent_path());
    wchar_t profile[MAX_PATH]{};
    DWORD plen = GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH);
    if (plen > 0 && plen < MAX_PATH) {
        fs::path p(profile);
        scanVersionDirs(p / L"Downloads");
        scanVersionDirs(p / L"Desktop");
    }
    wchar_t drives[1024]{};
    DWORD dn = GetLogicalDriveStringsW(static_cast<DWORD>(std::size(drives)), drives);
    if (dn > 0 && dn < std::size(drives)) {
        for (wchar_t* d = drives; *d; d += wcslen(d) + 1) {
            if (GetDriveTypeW(d) == DRIVE_FIXED) scanVersionDirs(fs::path(d));
        }
    }

    std::sort(found.begin(), found.end(), [](const std::wstring& a, const std::wstring& b) {
        std::error_code ea, eb;
        auto ta = fs::last_write_time(fs::path(a), ea);
        auto tb = fs::last_write_time(fs::path(b), eb);
        if (!ea && !eb) {
            if (ta != tb) return ta > tb;
        }
        return _wcsicmp(a.c_str(), b.c_str()) > 0;
    });
    return found;
}

// ---------------------------------------------------------------------------
// Independent custom taskbar text widget.
//
// It has its own enable switch, text, font, position, lock state and data file
// ("taskbar-text.txt"). Backgrounds: acrylic, frosted glass, 24 solid colours, and a
// transparent rounded outline in black or white.
// ---------------------------------------------------------------------------

enum class TaskbarTextBackground : int {
    Acrylic = 0,
    Frosted = 1,
    Solid = 2,
    Outline = 3,
    Transparent = 4
};

struct TaskbarTextState {
    bool visible = false;
    bool locked = false;
    TaskbarTextBackground background = TaskbarTextBackground::Acrylic;
    std::wstring text = L"自定义文字";
    std::wstring solidColor = L"#404040";
    bool outlineWhite = false;
    std::wstring fontFace = L"Microsoft YaHei UI";
    double fontPt = 9.0;
    bool bold = false;
    bool italic = false;
    bool hasOffsetX = false;
    bool hasOffsetY = false;
    double offsetX = 0.0;
    double offsetY = 0.0;
};

class TaskbarTextWidget {
public:
    ~TaskbarTextWidget() { destroy(); }

    bool create(HINSTANCE hInst, const std::wstring& dataPath) {
        hInst_ = hInst;
        path_ = dataPath;
        load();

        WNDCLASSW wc{};
        wc.lpfnWndProc = &TaskbarTextWidget::wndProc;
        wc.hInstance = hInst_;
        wc.lpszClassName = L"CatCursorTaskbarTextWnd";
        RegisterClassW(&wc);
        hwnd_ = CreateWindowExW(
            WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
            wc.lpszClassName, L"", WS_POPUP, -20000, -20000, 1, 1,
            nullptr, nullptr, hInst_, this);
        if (!hwnd_) return false;
        applyHitTestStyle();
        return true;
    }

    void destroy() {
        if (dragging_) {
            captureCurrentOffset();
            dragging_ = false;
            if (hwnd_) ReleaseCapture();
        }
        if (!path_.empty() && hwnd_) save(); // commit text / visibility / last position on exit
        if (hwnd_) {
            DestroyWindow(hwnd_);
            hwnd_ = nullptr;
        }
        shown_ = false;
        windowRect_ = {};
        lastKey_.clear();
    }

    // On the first launch in a freshly unzipped/renamed version folder there is
    // no local taskbar-text.txt yet. Adopt the newest older version's saved
    // state (text, visibility, background, font, lock state and taskbar offset).
    // Once this version has its own file, later restarts use it unchanged.
    bool mergeLegacyHistory(const std::vector<std::wstring>& legacyPaths) {
        if (path_.empty() || legacyPaths.empty()) return false;
        std::error_code ec;
        if (std::filesystem::exists(path_, ec)) return false;
        TaskbarTextState original = state_;
        std::wstring originalPath = path_;
        std::vector<TaskbarTextState> legacyStates;
        legacyStates.reserve(legacyPaths.size());
        for (const auto& legacyPath : legacyPaths) {
            if (legacyPath.empty() || _wcsicmp(legacyPath.c_str(), originalPath.c_str()) == 0) continue;
            std::error_code fec;
            if (!std::filesystem::is_regular_file(legacyPath, fec)) continue;
            path_ = legacyPath;
            load(); // void; the finder already checked the file exists and is non-empty
            legacyStates.push_back(state_);
        }
        path_ = originalPath;
        state_ = original;
        if (legacyStates.empty()) return false;
        state_ = legacyStates.front(); // caller orders by newest modification first
        save();
        return true;
    }

    void update(bool allowDisplay) {
        if (dragging_) return;
        if (!hwnd_ || !allowDisplay || !state_.visible) {
            hideWindow();
            return;
        }

        HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (!taskbar || !IsWindowVisible(taskbar)) {
            hideWindow();
            return;
        }
        RECT tb{};
        if (!GetWindowRect(taskbar, &tb) || tb.right - tb.left < 24 || tb.bottom - tb.top < 24) {
            hideWindow();
            return;
        }
        HMONITOR mon = MonitorFromWindow(taskbar, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (!mon || !GetMonitorInfoW(mon, &mi)) {
            hideWindow();
            return;
        }
        RECT inter{};
        inter.left = std::max(tb.left, static_cast<LONG>(mi.rcMonitor.left));
        inter.top = std::max(tb.top, static_cast<LONG>(mi.rcMonitor.top));
        inter.right = std::min(tb.right, static_cast<LONG>(mi.rcMonitor.right));
        inter.bottom = std::min(tb.bottom, static_cast<LONG>(mi.rcMonitor.bottom));
        if (inter.right <= inter.left || inter.bottom <= inter.top) {
            hideWindow();
            return;
        }
        bool horizontal = (tb.right - tb.left) >= (tb.bottom - tb.top);
        int visibleThickness = horizontal ? static_cast<int>(inter.bottom - inter.top)
                                          : static_cast<int>(inter.right - inter.left);
        if (visibleThickness < 12) {
            hideWindow();
            return;
        }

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

        std::wstring display = state_.text;
        if (display.empty()) display = L"自定义文字";
        HFONT font = makeFont(scale);
        if (!font) {
            hideWindow();
            return;
        }
        HDC measureDc = GetDC(nullptr);
        if (!measureDc) {
            DeleteObject(font);
            hideWindow();
            return;
        }
        HGDIOBJ oldFont = SelectObject(measureDc, font);
        TEXTMETRICW tm{};
        GetTextMetricsW(measureDc, &tm);
        int lineHeight = std::max(8, static_cast<int>(tm.tmHeight) + 1);

        std::vector<std::wstring> lines;
        int textW = 0;
        if (horizontal) {
            lines.push_back(display);
            SIZE sz{};
            GetTextExtentPoint32W(measureDc, display.c_str(), static_cast<int>(display.size()), &sz);
            textW = sz.cx;
        } else {
            lines = taskbarui::glyphs(display);
            for (const auto& line : lines) {
                SIZE sz{};
                GetTextExtentPoint32W(measureDc, line.c_str(), static_cast<int>(line.size()), &sz);
                textW = std::max(textW, static_cast<int>(sz.cx));
            }
        }
        SelectObject(measureDc, oldFont);
        ReleaseDC(nullptr, measureDc);

        int padX = std::max(8, static_cast<int>(std::lround(10.0 * scale)));
        int padY = std::max(3, static_cast<int>(std::lround(4.0 * scale)));
        int winW = textW + padX * 2;
        int winH = horizontal ? lineHeight + padY * 2
                              : lineHeight * static_cast<int>(lines.size()) + padY * 2;
        winW = std::max(winW, 30);
        winH = std::max(winH, 20);
        int tbW = tb.right - tb.left;
        int tbH = tb.bottom - tb.top;
        if (horizontal) {
            winH = std::min(winH, tbH);
            winW = std::min(winW, tbW);
        } else {
            winW = std::min(winW, tbW);
            winH = std::min(winH, tbH);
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
                           L"|bg" + std::to_wstring(static_cast<int>(state_.background)) +
                           L"|" + state_.solidColor + (state_.outlineWhite ? L"|ow" : L"|ob") +
                           L"|" + (horizontal ? L"h" : L"v") +
                           L"|" + std::to_wstring(winW) + L"|" + std::to_wstring(winH) +
                           L"|" + std::to_wstring(posX) + L"|" + std::to_wstring(posY) +
                           L"|" + (taskbarui::lightTaskbarTheme() ? L"L" : L"D");

        if (!shown_ || key != lastKey_) {
            if (!drawAndPresent(posX, posY, winW, winH, lines, font, lineHeight, horizontal)) {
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
    TaskbarTextBackground background() const { return state_.background; }
    const std::wstring& solidColor() const { return state_.solidColor; }
    bool outlineWhite() const { return state_.outlineWhite; }
    const std::wstring& text() const { return state_.text; }
    const std::wstring& fontFace() const { return state_.fontFace; }
    double fontPt() const { return state_.fontPt; }
    bool bold() const { return state_.bold; }
    bool italic() const { return state_.italic; }

    void toggleVisible() { state_.visible = !state_.visible; save(); }
    void toggleLocked() {
        if (!state_.locked) captureCurrentOffset();
        state_.locked = !state_.locked;
        applyHitTestStyle();
        save();
    }
    void toggleOutlineWhite() { state_.outlineWhite = !state_.outlineWhite; save(); }
    void setOutlineWhite(bool value) { state_.outlineWhite = value; save(); }
    void setBackground(TaskbarTextBackground value) { state_.background = value; save(); }
    void setSolidColor(int idx) {
        const auto& p = taskbarui::palette();
        if (idx < 0 || idx >= static_cast<int>(p.size())) return;
        state_.solidColor = p[idx].hex;
        save();
    }
    void resetPosition() {
        state_.hasOffsetX = state_.hasOffsetY = false;
        state_.offsetX = state_.offsetY = 0.0;
        lastKey_.clear();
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

    bool editText(HWND owner) {
        TextDialogContext ctx;
        ctx.initial = state_.text;
        if (!promptText(owner, ctx)) return false;
        std::wstring value = ctx.result;
        for (auto& c : value) {
            if (c == L'\r' || c == L'\n' || c == L'\t') c = L' ';
        }
        while (!value.empty() && value.back() == L' ') value.pop_back();
        while (!value.empty() && value.front() == L' ') value.erase(value.begin());
        if (value.empty()) value = TaskbarTextState{}.text;
        if (value.size() > 80) value.resize(80);
        if (value == state_.text) return false;
        state_.text = value;
        save();
        return true;
    }

private:
    struct TextDialogContext {
        std::wstring initial;
        std::wstring result;
    };

    HINSTANCE hInst_ = nullptr;
    std::wstring path_;
    TaskbarTextState state_;
    HWND hwnd_ = nullptr;
    bool shown_ = false;
    bool dragging_ = false;
    bool windowHorizontal_ = true;
    RECT windowRect_{};
    RECT taskbarRect_{};
    RECT dragStartWindow_{};
    POINT dragStartCursor_{};
    double dpiScale_ = 1.0;
    std::wstring lastKey_;

    static std::wstring cleanText(std::wstring value) {
        for (auto& c : value) {
            if (c == L'\r' || c == L'\n' || c == L'\t') c = L' ';
        }
        while (!value.empty() && value.back() == L' ') value.pop_back();
        while (!value.empty() && value.front() == L' ') value.erase(value.begin());
        if (value.size() > 80) value.resize(80);
        if (value.empty()) value = TaskbarTextState{}.text;
        return value;
    }

    static const wchar_t* styleName(TaskbarTextBackground value) {
        switch (value) {
            case TaskbarTextBackground::Acrylic: return L"acrylic";
            case TaskbarTextBackground::Frosted: return L"frosted";
            case TaskbarTextBackground::Solid:   return L"solid";
            case TaskbarTextBackground::Outline: return L"outline";
            case TaskbarTextBackground::Transparent: return L"transparent";
        }
        return L"acrylic";
    }

    void load() {
        state_ = TaskbarTextState{};
        std::ifstream in(std::filesystem::path(path_), std::ios::binary);
        if (!in) return;
        std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF &&
            static_cast<unsigned char>(raw[1]) == 0xBB && static_cast<unsigned char>(raw[2]) == 0xBF) {
            raw.erase(0, 3);
        }
        std::wstringstream ss(taskbarui::utf8ToWide(raw));
        std::wstring line;
        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == L'\r') line.pop_back();
            if (line.empty() || line[0] == L'#') continue;
            size_t eq = line.find(L'=');
            if (eq == std::wstring::npos) continue;
            std::wstring key = line.substr(0, eq);
            std::wstring value = line.substr(eq + 1);
            if (key == L"visible") state_.visible = value == L"1";
            else if (key == L"locked") state_.locked = value == L"1";
            else if (key == L"style") {
                if (value == L"acrylic") state_.background = TaskbarTextBackground::Acrylic;
                else if (value == L"frosted") state_.background = TaskbarTextBackground::Frosted;
                else if (value == L"solid") state_.background = TaskbarTextBackground::Solid;
                else if (value == L"outline") state_.background = TaskbarTextBackground::Outline;
                else if (value == L"transparent") state_.background = TaskbarTextBackground::Transparent;
            } else if (key == L"text") state_.text = value;
            else if (key == L"color" && taskbarui::isHexColor(value)) state_.solidColor = value;
            else if (key == L"outlinewhite") state_.outlineWhite = value == L"1";
            else if (key == L"font" && !value.empty()) state_.fontFace = value;
            else if (key == L"fontpt") {
                double v = wcstod(value.c_str(), nullptr);
                if (v >= 6.0 && v <= 30.0) state_.fontPt = v;
            } else if (key == L"bold") state_.bold = value == L"1";
            else if (key == L"italic") state_.italic = value == L"1";
            else if (key == L"offsetx") {
                if (!value.empty()) {
                    double v = wcstod(value.c_str(), nullptr);
                    if (std::isfinite(v)) { state_.hasOffsetX = true; state_.offsetX = v; }
                }
            } else if (key == L"offsety") {
                if (!value.empty()) {
                    double v = wcstod(value.c_str(), nullptr);
                    if (std::isfinite(v)) { state_.hasOffsetY = true; state_.offsetY = v; }
                }
            }
        }
        state_.text = cleanText(state_.text);
        if (!taskbarui::isHexColor(state_.solidColor)) state_.solidColor = L"#404040";
        if (!(state_.fontPt >= 6.0 && state_.fontPt <= 30.0)) state_.fontPt = 9.0;
        if (state_.fontFace.empty()) state_.fontFace = L"Microsoft YaHei UI";
        if (!std::isfinite(state_.offsetX)) { state_.hasOffsetX = false; state_.offsetX = 0.0; }
        if (!std::isfinite(state_.offsetY)) { state_.hasOffsetY = false; state_.offsetY = 0.0; }
    }

    void save() const {
        if (path_.empty()) return;
        std::ofstream out(std::filesystem::path(path_), std::ios::binary | std::ios::trunc);
        if (!out) return;
        auto line = [&](const char* key, const std::wstring& value) {
            out << key << '=' << taskbarui::wideToUtf8(value) << '\n';
        };
        line("visible", state_.visible ? L"1" : L"0");
        line("locked", state_.locked ? L"1" : L"0");
        line("style", styleName(state_.background));
        line("text", state_.text);
        line("color", state_.solidColor);
        line("outlinewhite", state_.outlineWhite ? L"1" : L"0");
        line("font", state_.fontFace);
        line("fontpt", std::to_wstring(state_.fontPt));
        line("bold", state_.bold ? L"1" : L"0");
        line("italic", state_.italic ? L"1" : L"0");
        line("offsetx", state_.hasOffsetX ? std::to_wstring(state_.offsetX) : L"");
        line("offsety", state_.hasOffsetY ? std::to_wstring(state_.offsetY) : L"");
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

    bool drawAndPresent(int x, int y, int w, int h, const std::vector<std::wstring>& lines,
                        HFONT font, int lineHeight, bool horizontal) {
        if (w <= 0 || h <= 0 || lines.empty()) return false;
        HDC screen = GetDC(nullptr);
        if (!screen) return false;
        HDC dc = CreateCompatibleDC(screen);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HBITMAP bmp = dc ? CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
        if (!dc || !bmp || !bits) {
            if (bmp) DeleteObject(bmp);
            if (dc) DeleteDC(dc);
            ReleaseDC(nullptr, screen);
            return false;
        }
        HGDIOBJ oldBmp = SelectObject(dc, bmp);
        const size_t n = static_cast<size_t>(w) * h;

        // Draw the glyphs into a white-on-black mask. The max RGB channel is the
        // anti-aliased coverage; the colour is applied by the compositor below.
        std::memset(bits, 0, n * sizeof(uint32_t));
        HGDIOBJ oldFont = SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        if (horizontal) {
            SIZE sz{};
            GetTextExtentPoint32W(dc, lines[0].c_str(), static_cast<int>(lines[0].size()), &sz);
            int tx = std::max(0, (w - static_cast<int>(sz.cx)) / 2);
            int ty = std::max(0, (h - lineHeight) / 2);
            TextOutW(dc, tx, ty, lines[0].c_str(), static_cast<int>(lines[0].size()));
        } else {
            int ty = std::max(0, (h - lineHeight * static_cast<int>(lines.size())) / 2);
            for (const auto& line : lines) {
                SIZE sz{};
                GetTextExtentPoint32W(dc, line.c_str(), static_cast<int>(line.size()), &sz);
                int tx = std::max(0, (w - static_cast<int>(sz.cx)) / 2);
                TextOutW(dc, tx, ty, line.c_str(), static_cast<int>(line.size()));
                ty += lineHeight;
            }
        }
        SelectObject(dc, oldFont);
        const uint32_t* mask = static_cast<const uint32_t*>(bits);
        std::vector<uint8_t> coverage(n, 0);
        for (size_t i = 0; i < n; ++i) {
            uint32_t mp = mask[i];
            coverage[i] = static_cast<uint8_t>(
                std::max({static_cast<int>(mp & 0xFF), static_cast<int>((mp >> 8) & 0xFF),
                          static_cast<int>((mp >> 16) & 0xFF)}));
        }

        const bool acrylic = state_.background == TaskbarTextBackground::Acrylic;
        const bool frosted = state_.background == TaskbarTextBackground::Frosted;
        const bool solid = state_.background == TaskbarTextBackground::Solid;
        const bool outline = state_.background == TaskbarTextBackground::Outline;
        const bool transparent = state_.background == TaskbarTextBackground::Transparent;
        std::vector<uint32_t> backdrop;
        if (acrylic || frosted) {
            // Never capture the widget itself when its glass is refreshed.
            if (shown_ && hwnd_) {
                ShowWindow(hwnd_, SW_HIDE);
                shown_ = false;
            }
            int blur = std::max(3, static_cast<int>(std::lround((acrylic ? 10.0 : 15.0) * dpiScale_)));
            backdrop = captureBlurredBackdrop(x, y, w, h, blur);
        }

        bool lightInk = false;
        int tintR = 25, tintG = 29, tintB = 39;
        int inkR = 247, inkG = 249, inkB = 252;
        double glassAlpha = 204.0, backMix = 0.44, edgeMix = 0.36, saturation = 1.0;
        int fillR = 64, fillG = 64, fillB = 64;
        int outlineR = 18, outlineG = 18, outlineB = 22;
        if (acrylic) {
            // Acrylic: a deep, saturated, dark translucent material.
            saturation = 1.30;
        } else if (frosted) {
            // Frosted glass: deliberately milky white with dark ink so it stays
            // visually distinct from the dark acrylic material on both themes.
            tintR = 248; tintG = 250; tintB = 253;
            inkR = 26; inkG = 29; inkB = 35;
            glassAlpha = 220.0; backMix = 0.28; edgeMix = 0.24;
        } else if (solid) {
            COLORREF c = taskbarui::parseHexColor(state_.solidColor);
            fillR = GetRValue(c); fillG = GetGValue(c); fillB = GetBValue(c);
            double lum = 0.2126 * fillR + 0.7152 * fillG + 0.0722 * fillB;
            lightInk = lum < 150.0;
            if (!lightInk) { inkR = 25; inkG = 28; inkB = 34; }
        } else if (outline || transparent) {
            // Border-only and fully transparent styles have no colour picker now:
            // auto-pick black ink on a light taskbar and white on a dark taskbar.
            bool whiteInk = !taskbarui::lightTaskbarTheme();
            if (whiteInk) { outlineR = outlineG = outlineB = 249; }
            else { outlineR = 18; outlineG = 18; outlineB = 22; }
            inkR = outlineR;
            inkG = outlineG;
            inkB = outlineB;
        }
        if (lightInk) { inkR = 247; inkG = 249; inkB = 252; }

        const double radius = std::min(std::min(w, h) * 0.5, 12.0 * std::max(1.0, dpiScale_));
        const double borderW = outline ? std::max(1.0, 1.35 * dpiScale_)
                                       : std::max(1.0, 1.0 * dpiScale_);
        uint32_t* dst = static_cast<uint32_t*>(bits);
        for (int yy = 0; yy < h; ++yy) {
            for (int xx = 0; xx < w; ++xx) {
                const size_t i = static_cast<size_t>(yy) * w + xx;
                const double px = xx + 0.5, py = yy + 0.5;
                const double qx = std::fabs(px - w * 0.5) - (w * 0.5 - radius);
                const double qy = std::fabs(py - h * 0.5) - (h * 0.5 - radius);
                const double outside = std::hypot(std::max(qx, 0.0), std::max(qy, 0.0));
                const double inside = std::min(std::max(qx, qy), 0.0);
                const double sd = outside + inside - radius;
                const double cov = std::clamp(0.5 - sd, 0.0, 1.0);
                uint32_t out = 0;

                if (outline) {
                    const double inner = std::clamp(0.5 - (sd + borderW), 0.0, 1.0);
                    const double ring = std::max(0.0, cov - inner);
                    if (ring > 0.0) {
                        int a = static_cast<int>(std::lround(255.0 * ring));
                        out = (static_cast<uint32_t>(a) << 24) |
                              (static_cast<uint32_t>(outlineR * a / 255) << 16) |
                              (static_cast<uint32_t>(outlineG * a / 255) << 8) |
                              static_cast<uint32_t>(outlineB * a / 255);
                    }
                } else if (solid) {
                    if (cov > 0.0) {
                        int a = static_cast<int>(std::lround(255.0 * cov));
                        out = (static_cast<uint32_t>(a) << 24) |
                              (static_cast<uint32_t>(fillR * a / 255) << 16) |
                              (static_cast<uint32_t>(fillG * a / 255) << 8) |
                              static_cast<uint32_t>(fillB * a / 255);
                    }
                } else if ((acrylic || frosted) && cov > 0.0) {
                    uint32_t bp = backdrop.empty() ? 0x00808080u : backdrop[i];
                    double br = (bp >> 16) & 0xFF, bg = (bp >> 8) & 0xFF, bb = bp & 0xFF;
                    if (saturation > 1.01) {
                        double lum = 0.2126 * br + 0.7152 * bg + 0.0722 * bb;
                        br = std::clamp(lum + (br - lum) * saturation, 0.0, 255.0);
                        bg = std::clamp(lum + (bg - lum) * saturation, 0.0, 255.0);
                        bb = std::clamp(lum + (bb - lum) * saturation, 0.0, 255.0);
                    }
                    double r = br * backMix + tintR * (1.0 - backMix);
                    double g = bg * backMix + tintG * (1.0 - backMix);
                    double b = bb * backMix + tintB * (1.0 - backMix);
                    if (sd > -borderW) {
                        double edge = std::clamp(1.0 + sd / borderW, 0.0, 1.0) * edgeMix;
                        r = r * (1.0 - edge) + 255.0 * edge;
                        g = g * (1.0 - edge) + 255.0 * edge;
                        b = b * (1.0 - edge) + 255.0 * edge;
                    }
                    int a = static_cast<int>(std::lround(glassAlpha * cov));
                    out = (static_cast<uint32_t>(a) << 24) |
                          (static_cast<uint32_t>(std::lround(r * a / 255.0)) << 16) |
                          (static_cast<uint32_t>(std::lround(g * a / 255.0)) << 8) |
                          static_cast<uint32_t>(std::lround(b * a / 255.0));
                }

                const int tc = coverage[i];
                if (tc > 0) {
                    uint32_t bgp = out;
                    int bgA = (bgp >> 24) & 0xFF, bgR = (bgp >> 16) & 0xFF;
                    int bgG = (bgp >> 8) & 0xFF, bgB = bgp & 0xFF;
                    int a = tc + bgA * (255 - tc) / 255;
                    int r = (inkR * tc + bgR * (255 - tc)) / 255;
                    int g = (inkG * tc + bgG * (255 - tc)) / 255;
                    int b = (inkB * tc + bgB * (255 - tc)) / 255;
                    out = (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(r) << 16) |
                          (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
                }
                if (out == 0) out = 1u << 24; // keep the padded widget draggable
                dst[i] = out;
            }
        }

        POINT dstPoint{x, y};
        POINT srcPoint{0, 0};
        SIZE size{w, h};
        BLENDFUNCTION bf{};
        bf.BlendOp = AC_SRC_OVER;
        bf.SourceConstantAlpha = 255;
        bf.AlphaFormat = AC_SRC_ALPHA;
        BOOL ok = UpdateLayeredWindow(hwnd_, nullptr, &dstPoint, &size, dc, &srcPoint, 0, &bf, ULW_ALPHA);
        SelectObject(dc, oldBmp);
        DeleteObject(bmp);
        DeleteDC(dc);
        ReleaseDC(nullptr, screen);
        if (!ok) return false;
        windowRect_ = {x, y, x + w, y + h};
        if (!shown_) {
            ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
            shown_ = true;
        }
        return true;
    }

    // ---- Dragging (only while unfixed; fixed state is click-through) ----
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
        captureCurrentOffset();
        save();
        lastKey_.clear();
        return 0;
    }

    void finishDrag() {
        if (!dragging_) return;
        dragging_ = false;
        captureCurrentOffset();
        save();
        lastKey_.clear();
    }

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        TaskbarTextWidget* self = reinterpret_cast<TaskbarTextWidget*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = static_cast<TaskbarTextWidget*>(cs->lpCreateParams);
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
                self->finishDrag();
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

    static INT_PTR CALLBACK textDialogProc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_INITDIALOG) {
            auto* ctx = reinterpret_cast<TextDialogContext*>(lp);
            SetWindowLongPtrW(hDlg, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(ctx));
            SetDlgItemTextW(hDlg, 102, ctx->initial.c_str());
            SendDlgItemMessageW(hDlg, 102, EM_SETLIMITTEXT, 80, 0);
            SetForegroundWindow(hDlg);
            SetFocus(GetDlgItem(hDlg, 102));
            SendDlgItemMessageW(hDlg, 102, EM_SETSEL, 0, -1);
            return FALSE;
        }
        auto* ctx = reinterpret_cast<TextDialogContext*>(GetWindowLongPtrW(hDlg, GWLP_USERDATA));
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id == IDOK) {
                wchar_t buf[256]{};
                GetDlgItemTextW(hDlg, 102, buf, 256);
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

    bool promptText(HWND owner, TextDialogContext& ctx) {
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
        put32(0);
        put16(4);
        put16(0); put16(0); put16(340); put16(96);
        put16(0); put16(0);
        putStr(L"任务栏文字设置 - 编辑自定义文字");
        put16(9);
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
            put16(0);
        };
        addItem(WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 12, 12, 316, 12, 101, 0x0082,
                L"显示在任务栏上的自定义文字（最多 80 个字符；留空恢复默认文字）：");
        addItem(WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL | ES_LEFT, 0,
                12, 28, 316, 14, 102, 0x0081, L"");
        addItem(WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 236, 68, 44, 14, IDOK, 0x0080, L"确定");
        addItem(WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, 286, 68, 44, 14, IDCANCEL, 0x0080, L"取消");

        INT_PTR result = DialogBoxIndirectParamW(hInst_, reinterpret_cast<LPCDLGTEMPLATEW>(buf.data()),
                                                 owner, textDialogProc, reinterpret_cast<LPARAM>(&ctx));
        return result > 0;
    }
};

// 1.5.4.4 kept its notification icon in the ^ overflow area. New tray entries
// are created asynchronously by Explorer, so poll briefly for this exe's entry
// in the same "Control Panel\NotifyIconSettings" registry store the old app
// used, then demote it from the visible taskbar strip.
DWORD WINAPI hideTrayIconThread(LPVOID) {
    const std::wstring exe = getExePath();
    for (int attempt = 0; attempt < 120; ++attempt) {
        HKEY root = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\NotifyIconSettings", 0,
                          KEY_READ | KEY_WRITE, &root) == ERROR_SUCCESS) {
            bool found = false;
            for (DWORD index = 0;; ++index) {
                wchar_t subName[256]{};
                DWORD nameLen = static_cast<DWORD>(std::size(subName) - 1);
                if (RegEnumKeyExW(root, index, subName, &nameLen, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS)
                    break;
                HKEY entry = nullptr;
                if (RegOpenKeyExW(root, subName, 0, KEY_READ | KEY_SET_VALUE, &entry) != ERROR_SUCCESS)
                    continue;
                wchar_t imagePath[4096]{};
                DWORD bytes = static_cast<DWORD>((std::size(imagePath) - 1) * sizeof(wchar_t));
                DWORD type = 0;
                LONG q = RegQueryValueExW(entry, L"ExecutablePath", nullptr, &type,
                                          reinterpret_cast<BYTE*>(imagePath), &bytes);
                if (q == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ)) {
                    imagePath[std::size(imagePath) - 1] = L'\0';
                    if (_wcsicmp(imagePath, exe.c_str()) == 0) {
                        DWORD promoted = 0;
                        if (RegSetValueExW(entry, L"IsPromoted", 0, REG_DWORD,
                                           reinterpret_cast<const BYTE*>(&promoted), sizeof(promoted)) == ERROR_SUCCESS) {
                            found = true;
                        }
                    }
                }
                RegCloseKey(entry);
                if (found) break;
            }
            RegCloseKey(root);
            if (found) return 0;
        }
        Sleep(250);
    }
    return 0;
}

void hideTrayIconInOverflow() {
    HANDLE thread = CreateThread(nullptr, 0, hideTrayIconThread, nullptr, 0, nullptr);
    if (thread) CloseHandle(thread);
}

// ---- Auto-start (per-user HKCU Run key, kept in sync with Task Manager's
// "Startup apps" list through the standard StartupApproved\Run state) ----
constexpr wchar_t kRunKey[]   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValue[] = L"CatCursor";
constexpr wchar_t kStartupApprovedRunKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";

std::wstring autoStartCommand() { return L"\"" + getExePath() + L"\""; }

bool readAutoStartCommand(std::wstring& command) {
    wchar_t buf[MAX_PATH * 4]{};
    DWORD cb = sizeof(buf) - sizeof(wchar_t);
    DWORD type = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ, &type, buf, &cb) != ERROR_SUCCESS)
        return false;
    command.assign(buf);
    return true;
}

// Returns false when the StartupApproved value does not exist (which Windows
// treats as enabled). A 12-byte value starting with 03 means "disabled by
// Task Manager / Settings > Startup apps"; enabled values start with 02.
bool readStartupApprovedDisabled(bool& disabled) {
    BYTE data[64]{};
    DWORD cb = sizeof(data);
    DWORD type = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kStartupApprovedRunKey, kRunValue,
                     RRF_RT_REG_BINARY, &type, data, &cb) != ERROR_SUCCESS)
        return false;
    disabled = cb >= 1 && data[0] == 3;
    return true;
}

bool writeStartupApproved(bool enabled) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kStartupApprovedRunKey, 0, nullptr, 0,
                        KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;
    BYTE data[12]{};
    data[0] = enabled ? 2 : 3;
    if (!enabled) {
        FILETIME ft{};
        GetSystemTimeAsFileTime(&ft);
        std::memcpy(data + 4, &ft, sizeof(ft));
    }
    LSTATUS st = RegSetValueExW(key, kRunValue, 0, REG_BINARY, data, sizeof(data));
    RegCloseKey(key);
    return st == ERROR_SUCCESS;
}

// Enabled only if the Run entry exists AND points at this exe (handles moved folders).
bool isAutoStartEnabled() {
    std::wstring command;
    if (!readAutoStartCommand(command) || _wcsicmp(command.c_str(), autoStartCommand().c_str()) != 0)
        return false;
    bool disabled = false;
    if (readStartupApprovedDisabled(disabled) && disabled) return false;
    return true;
}

bool setAutoStart(bool enable) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;
    LSTATUS st = ERROR_SUCCESS;
    if (enable) {
        std::wstring cmd = autoStartCommand();
        st = RegSetValueExW(key, kRunValue, 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()),
                            static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
        if (st == ERROR_SUCCESS && !writeStartupApproved(true)) {
            // Do not leave a half-enabled entry behind if the approval state
            // cannot be updated.
            RegDeleteValueW(key, kRunValue);
            st = ERROR_WRITE_FAULT;
        }
    } else {
        // Unlike the old implementation, keep the Run entry (so Task Manager's
        // Startup apps list still shows CatCursor) and mark it disabled through
        // the same StartupApproved mechanism Task Manager writes.
        if (!writeStartupApproved(false)) {
            // Safe fallback: make sure it cannot start if approval was not writable.
            LSTATUS ds = RegDeleteValueW(key, kRunValue);
            if (ds != ERROR_SUCCESS && ds != ERROR_FILE_NOT_FOUND) st = ds;
        }
    }
    RegCloseKey(key);
    return st == ERROR_SUCCESS;
}

// On startup, put this exe into Task Manager's Startup apps list with the
// current enabled/disabled state. If the user had enabled auto-start in an
// older folder, the Run command is refreshed to the current exe path and stays
// enabled. If it was disabled (or never enabled), a disabled entry is
// registered so Task Manager can toggle it later; it will not auto-run yet.
void syncAutoStartRegistration() {
    std::wstring existing;
    bool hadRun = readAutoStartCommand(existing);
    bool approvedDisabled = false;
    bool hadApproval = readStartupApprovedDisabled(approvedDisabled);
    bool enabled = hadRun && !existing.empty() && !(hadApproval && approvedDisabled);

    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0,
                        KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return;
    std::wstring cmd = autoStartCommand();
    LSTATUS st = RegSetValueExW(key, kRunValue, 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()),
                                static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    if (st == ERROR_SUCCESS) writeStartupApproved(enabled);
}

std::wstring activeEventName(DWORD pid) {
    return L"Local\\CatCursor.Active." + std::to_wstring(pid);
}

// Dynamic Per-Monitor DPI lookup without linking shcore.lib statically
double getMonitorDpiScale(HMONITOR hmon) {
    using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
    static GetDpiForMonitorFn fn = []() -> GetDpiForMonitorFn {
        HMODULE h = LoadLibraryW(L"shcore.dll");
        if (!h) return nullptr;
        return reinterpret_cast<GetDpiForMonitorFn>(GetProcAddress(h, "GetDpiForMonitor"));
    }();
    if (fn && hmon) {
        UINT dx = 96, dy = 96;
        if (SUCCEEDED(fn(hmon, 0 /* MDT_EFFECTIVE_DPI */, &dx, &dy)) && dx > 0) {
            return static_cast<double>(dx) / 96.0;
        }
    }
    HDC hdc = GetDC(nullptr);
    int dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) ReleaseDC(nullptr, hdc);
    return std::max(1.0, static_cast<double>(dpi) / 96.0);
}

int getMonitorRefreshHz(HMONITOR hmon) {
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (hmon && GetMonitorInfoW(hmon, &mi)) {
        DEVMODEW dm{};
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency >= 30) {
            return static_cast<int>(dm.dmDisplayFrequency);
        }
    }
    return 60;
}

// Minimal zero-dependency uncompressed PNG writer (for --render-samples visual verification)
bool savePremulBgraAsPng(const std::wstring& path, const uint32_t* bgra, int w, int h, bool checkerboardBg) {
    auto writeBE32 = [](std::vector<uint8_t>& out, uint32_t v) {
        out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        out.push_back(static_cast<uint8_t>(v & 0xFF));
    };
    static uint32_t crcTbl[256];
    static bool crcInit = false;
    if (!crcInit) {
        for (uint32_t n = 0; n < 256; ++n) {
            uint32_t c = n;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            crcTbl[n] = c;
        }
        crcInit = true;
    }
    auto crc32 = [&](const uint8_t* data, size_t len) {
        uint32_t c = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i) c = crcTbl[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
        return c ^ 0xFFFFFFFFu;
    };
    auto pushChunk = [&](std::vector<uint8_t>& out, const char type[4], const std::vector<uint8_t>& payload) {
        writeBE32(out, static_cast<uint32_t>(payload.size()));
        size_t typePos = out.size();
        out.insert(out.end(), type, type + 4);
        out.insert(out.end(), payload.begin(), payload.end());
        uint32_t c = crc32(out.data() + typePos, 4 + payload.size());
        writeBE32(out, c);
    };

    // Build raw filtered scanlines (filter=0, RGBA)
    std::vector<uint8_t> raw;
    raw.reserve(static_cast<size_t>(h) * (1 + static_cast<size_t>(w) * 4));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        for (int x = 0; x < w; ++x) {
            uint32_t p = bgra[static_cast<size_t>(y) * w + x];
            uint32_t pb = p & 0xFFu;
            uint32_t pg = (p >> 8) & 0xFFu;
            uint32_t pr = (p >> 16) & 0xFFu;
            uint32_t pa = (p >> 24) & 0xFFu;
            if (checkerboardBg) {
                uint32_t bg = (((x >> 4) ^ (y >> 4)) & 1) ? 210u : 235u;
                uint32_t inv = 255u - pa;
                uint32_t r = std::min(255u, pr + (bg * inv + 127u) / 255u);
                uint32_t g = std::min(255u, pg + (bg * inv + 127u) / 255u);
                uint32_t b = std::min(255u, pb + (bg * inv + 127u) / 255u);
                raw.push_back(static_cast<uint8_t>(r));
                raw.push_back(static_cast<uint8_t>(g));
                raw.push_back(static_cast<uint8_t>(b));
                raw.push_back(255);
            } else {
                uint32_t r = (pa > 0) ? std::min(255u, (pr * 255u + pa / 2) / pa) : 0u;
                uint32_t g = (pa > 0) ? std::min(255u, (pg * 255u + pa / 2) / pa) : 0u;
                uint32_t b = (pa > 0) ? std::min(255u, (pb * 255u + pa / 2) / pa) : 0u;
                raw.push_back(static_cast<uint8_t>(r));
                raw.push_back(static_cast<uint8_t>(g));
                raw.push_back(static_cast<uint8_t>(b));
                raw.push_back(static_cast<uint8_t>(pa));
            }
        }
    }

    // Wrap raw in zlib stored blocks (no compression, 100% valid PNG)
    std::vector<uint8_t> zdata;
    zdata.push_back(0x78);
    zdata.push_back(0x01);
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t blk = std::min<size_t>(65535, raw.size() - pos);
        bool finalBlk = (pos + blk == raw.size());
        zdata.push_back(finalBlk ? 0x01 : 0x00);
        uint16_t len = static_cast<uint16_t>(blk);
        uint16_t nlen = static_cast<uint16_t>(~len);
        zdata.push_back(static_cast<uint8_t>(len & 0xFF));
        zdata.push_back(static_cast<uint8_t>((len >> 8) & 0xFF));
        zdata.push_back(static_cast<uint8_t>(nlen & 0xFF));
        zdata.push_back(static_cast<uint8_t>((nlen >> 8) & 0xFF));
        zdata.insert(zdata.end(), raw.begin() + pos, raw.begin() + pos + blk);
        pos += blk;
    }
    // Adler32
    uint32_t s1 = 1, s2 = 0;
    for (uint8_t v : raw) {
        s1 = (s1 + v) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    writeBE32(zdata, (s2 << 16) | s1);

    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::vector<uint8_t> ihdr;
    writeBE32(ihdr, static_cast<uint32_t>(w));
    writeBE32(ihdr, static_cast<uint32_t>(h));
    ihdr.push_back(8); ihdr.push_back(6); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
    pushChunk(png, "IHDR", ihdr);
    pushChunk(png, "IDAT", zdata);
    pushChunk(png, "IEND", {});

    FILE* fp = nullptr;
    if (_wfopen_s(&fp, path.c_str(), L"wb") != 0 || !fp) return false;
    bool ok = (std::fwrite(png.data(), 1, png.size(), fp) == png.size());
    std::fclose(fp);
    return ok;
}

// Tiny moving click-through layered sprite window (pure CPU DIB + UpdateLayeredWindow, 0 VRAM).
class LayeredSprite {
public:
    ~LayeredSprite() { destroy(); }

    bool create(HINSTANCE hInst, const wchar_t* className) {
        DWORD ex = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
        hwnd_ = CreateWindowExW(ex, className, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, hInst, nullptr);
        return hwnd_ != nullptr;
    }

    void ensureSize(int w, int h) {
        if (w == w_ && h == h_ && bits_ != nullptr) return;
        releaseSurface();
        w_ = w;
        h_ = h;
        HDC scr = GetDC(nullptr);
        memDC_ = CreateCompatibleDC(scr);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h; // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* ptr = nullptr;
        dib_ = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, &ptr, nullptr, 0);
        ReleaseDC(nullptr, scr);
        if (memDC_ && dib_ && ptr) {
            oldBmp_ = SelectObject(memDC_, dib_);
            bits_ = static_cast<uint32_t*>(ptr);
            canvas_.resize(w, h, bits_);
        }
    }

    void releaseSurface() {
        if (memDC_ && oldBmp_) {
            SelectObject(memDC_, oldBmp_);
            oldBmp_ = nullptr;
        }
        if (dib_) { DeleteObject(dib_); dib_ = nullptr; }
        if (memDC_) { DeleteDC(memDC_); memDC_ = nullptr; }
        bits_ = nullptr;
        w_ = h_ = 0;
        canvas_.resize(0, 0, nullptr);
    }

    void destroy() {
        releaseSurface();
        if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
    }

    void show() {
        if (hwnd_ && !visible_) {
            ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
            visible_ = true;
        }
    }

    void hide(bool freeBuffers = false) {
        if (hwnd_ && visible_) {
            ShowWindow(hwnd_, SW_HIDE);
            visible_ = false;
        }
        if (freeBuffers) releaseSurface();
    }

    bool setExcludeFromCapture(bool exclude) {
        if (!hwnd_) return false;
        DWORD target = exclude ? kWdaExcludeFromCapture : kWdaNone;
        return SetWindowDisplayAffinity(hwnd_, target) != FALSE;
    }

    bool isCoveredByOtherTopmost(HWND ignoreSibling = nullptr) const {
        if (!hwnd_ || !visible_) return false;
        for (HWND prev = GetWindow(hwnd_, GW_HWNDPREV); prev; prev = GetWindow(prev, GW_HWNDPREV)) {
            if (prev == ignoreSibling || !IsWindowVisible(prev)) continue;
            if (GetWindowLongPtrW(prev, GWL_EXSTYLE) & WS_EX_TOPMOST) {
                return true;
            }
        }
        return false;
    }

    void ensureTopmost(HWND ignoreSibling = nullptr) {
        if (isCoveredByOtherTopmost(ignoreSibling)) {
            SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        }
    }

    void placeBehind(HWND frontHwnd) {
        if (hwnd_ && frontHwnd && visible_) {
            SetWindowPos(hwnd_, frontHwnd, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        }
    }

    bool present(int screenX, int screenY, uint8_t alpha = 255) {
        if (!hwnd_ || !memDC_ || !bits_) return false;
        show();
        POINT ptDst{screenX, screenY};
        POINT ptSrc{0, 0};
        SIZE sz{w_, h_};
        BLENDFUNCTION bf{};
        bf.BlendOp = AC_SRC_OVER;
        bf.SourceConstantAlpha = alpha;
        bf.AlphaFormat = AC_SRC_ALPHA;
        return UpdateLayeredWindow(hwnd_, nullptr, &ptDst, &sz, memDC_, &ptSrc, 0, &bf, ULW_ALPHA) != FALSE;
    }

    HWND hwnd() const { return hwnd_; }
    int width() const { return w_; }
    int height() const { return h_; }
    uint32_t* bits() const { return bits_; }
    cat::Canvas2D& canvas() { return canvas_; }
    bool visible() const { return visible_; }

private:
    HWND hwnd_ = nullptr;
    HDC memDC_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ oldBmp_ = nullptr;
    uint32_t* bits_ = nullptr;
    int w_ = 0, h_ = 0;
    bool visible_ = false;
    cat::Canvas2D canvas_;
};

// Lock-free SPSC ring for WH_MOUSE_LL events so the mouse hook never allocates or blocks
struct MouseEventItem {
    UINT msg;
    POINT pt;
    int delta;
};

struct MouseRing {
    static constexpr size_t CAP = 64;
    MouseEventItem items[CAP]{};
    std::atomic<size_t> head{0};
    std::atomic<size_t> tail{0};

    bool push(const MouseEventItem& it) {
        size_t h = head.load(std::memory_order_relaxed);
        size_t next = (h + 1) % CAP;
        if (next == tail.load(std::memory_order_acquire)) return false;
        items[h] = it;
        head.store(next, std::memory_order_release);
        return true;
    }

    bool pop(MouseEventItem& out) {
        size_t t = tail.load(std::memory_order_relaxed);
        if (t == head.load(std::memory_order_acquire)) return false;
        out = items[t];
        tail.store((t + 1) % CAP, std::memory_order_release);
        return true;
    }

    void clear() {
        tail.store(head.load(std::memory_order_acquire), std::memory_order_release);
    }
};

// Detects whether a window is a true fullscreen / borderless-fullscreen app (not desktop/taskbar/normal maximized window).
bool isWindowFullscreen(HWND fg) {
    if (!fg || !IsWindowVisible(fg) || IsIconic(fg)) return false;

    wchar_t cls[128]{};
    int cn = GetClassNameW(fg, cls, static_cast<int>(std::size(cls)));
    if (cn > 0) {
        if (wcscmp(cls, L"Progman") == 0 ||
            wcscmp(cls, L"WorkerW") == 0 ||
            wcscmp(cls, L"Shell_TrayWnd") == 0 ||
            wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
            wcscmp(cls, L"NotifyIconOverflowWindow") == 0 ||
            wcscmp(cls, L"TopLevelWindowForOverflowXamlIsland") == 0 ||
            wcscmp(cls, L"CatCursorMsgWnd") == 0 ||
            wcscmp(cls, L"CatCursorSpriteWnd") == 0) {
            return false;
        }
    }

    HMONITOR mon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!mon || !GetMonitorInfoW(mon, &mi)) return false;

    RECT wr{};
    if (!GetWindowRect(fg, &wr)) return false;

    const RECT& m = mi.rcMonitor;
    const RECT& w = mi.rcWork;
    bool coversMonitor = (wr.left <= m.left + 2 && wr.top <= m.top + 2 &&
                          wr.right >= m.right - 2 && wr.bottom >= m.bottom - 2);
    if (!coversMonitor) return false;

    // If taskbar is auto-hidden (rcWork == rcMonitor), exclude regular captioned maximized windows
    bool workEqualsMon = (w.left == m.left && w.top == m.top && w.right == m.right && w.bottom == m.bottom);
    if (workEqualsMon) {
        LONG style = GetWindowLongW(fg, GWL_STYLE);
        if ((style & WS_CAPTION) == WS_CAPTION) return false;
    }
    return true;
}

bool isFullscreenOrGameActive() {
    QUERY_USER_NOTIFICATION_STATE quns = QUNS_ACCEPTS_NOTIFICATIONS;
    if (SUCCEEDED(SHQueryUserNotificationState(&quns))) {
        if (quns == QUNS_RUNNING_D3D_FULL_SCREEN || quns == QUNS_NOT_PRESENT) {
            return true;
        }
    }
    return isWindowFullscreen(GetForegroundWindow());
}

// True when Windows is inside a modal window resize/move loop (zero cross-process messages!)
bool isWindowMoveSizeActive() {
    GUITHREADINFO gti{};
    gti.cbSize = sizeof(gti);
    return GetGUIThreadInfo(0, &gti) && ((gti.flags & GUI_INMOVESIZE) != 0);
}

// Fast 12ms-timeout hit-test to recognize grabbing a window resize border right at WM_LBUTTONDOWN
bool isWindowResizeBorderOrigin(POINT pt) {
    HWND hit = WindowFromPoint(pt);
    if (!hit) return false;
    HWND root = GetAncestor(hit, GA_ROOT);
    if (!root) root = hit;
    DWORD_PTR res = 0;
    if (SendMessageTimeoutW(root, WM_NCHITTEST, 0, MAKELPARAM(pt.x, pt.y),
                            SMTO_ABORTIFHUNG | SMTO_BLOCK, 12, &res) != 0) {
        if (res >= HTLEFT && res <= HTBOTTOMRIGHT) return true;
    }
    return false;
}

// True ONLY when Windows is actively performing a real OLE/Shell drag (never triggers on blank-area marquee selection).
bool isActiveFileDrag() {
    HWND h = FindWindowW(L"SysDragImage", nullptr);
    if (h != nullptr && IsWindowVisible(h)) return true;

    GUITHREADINFO gti{};
    gti.cbSize = sizeof(gti);
    if (GetGUIThreadInfo(0, &gti) && gti.hwndCapture) {
        wchar_t cls[128]{};
        if (GetClassNameW(gti.hwndCapture, cls, static_cast<int>(std::size(cls))) > 0) {
            if (wcscmp(cls, L"CLIPBRDWNDCLASS") == 0 ||
                wcscmp(cls, L"OleMainThreadWndClass") == 0) {
                return true;
            }
        }
    }
    return false;
}

// Detects whether a drag started inside Desktop / Explorer / file dialog / common file manager list areas
bool isFileDragOrigin(POINT pt) {
    HWND hit = WindowFromPoint(pt);
    if (!hit) return false;
    HWND root = GetAncestor(hit, GA_ROOT);
    wchar_t clsHit[128]{};
    wchar_t clsRoot[128]{};
    GetClassNameW(hit, clsHit, static_cast<int>(std::size(clsHit)));
    if (root) GetClassNameW(root, clsRoot, static_cast<int>(std::size(clsRoot)));

    // Desktop icon surface
    if (wcscmp(clsRoot, L"Progman") == 0 || wcscmp(clsRoot, L"WorkerW") == 0) {
        return true;
    }
    // Windows Explorer (Win10 + Win11 XAML tabs) & standard file open/save dialog file views
    bool explorerRoot = (wcscmp(clsRoot, L"CabinetWClass") == 0 ||
                         wcscmp(clsRoot, L"ExploreWClass") == 0 ||
                         wcscmp(clsRoot, L"#32770") == 0);
    if (explorerRoot) {
        if (wcscmp(clsHit, L"DirectUIHWND") == 0 ||
            wcscmp(clsHit, L"SysListView32") == 0 ||
            wcscmp(clsHit, L"SysTreeView32") == 0 ||
            wcscmp(clsHit, L"UIItemsView") == 0) {
            return true;
        }
        // Win11 Explorer XAML content host (exclude top title/tab bar so window dragging still feels normal)
        if (root && (wcscmp(clsHit, L"Microsoft.UI.Content.DesktopChildSiteBridge") == 0 ||
                     wcscmp(clsHit, L"Windows.UI.Input.InputSite.WindowClass") == 0)) {
            RECT rr{};
            if (GetWindowRect(root, &rr) && pt.y >= rr.top + 60) {
                return true;
            }
        }
    }
    // Popular third-party file managers
    if (wcscmp(clsRoot, L"TTOTAL_CMD") == 0 ||
        wcscmp(clsRoot, L"dopus.lister") == 0 ||
        wcscmp(clsRoot, L"EVERYTHING") == 0) {
        return true;
    }
    return false;
}

struct App* g_app = nullptr;

struct App {
    HINSTANCE hInst = nullptr;
    HWND msgHwnd = nullptr;
    HANDLE hookThread = nullptr;
    DWORD hookThreadId = 0;
    std::atomic<bool> hookActive{false};
    std::atomic<bool> inLowPowerTier{false};
    std::atomic<bool> wakeSignaled{false};
    HANDLE activeEvent = nullptr;
    HANDLE guardProc = nullptr;
    HANDLE guardWaitThread = nullptr;
    HANDLE waitTimer = nullptr;
    UINT taskbarCreatedMsg = 0;

    cat::RasterScratch sharedScratch;
    LayeredSprite catWin;
    LayeredSprite yarnWin;
    cat::CatRig rig;
    std::unique_ptr<cat::CatController> ctrl;
    cat::YarnBall yarn;
    TaskbarTextWidget taskbarText;
    bool taskbarTextReady = false;

    MouseRing mouseRing;

    // Settings
    cat::CatCoat coat = cat::CatCoat::Calico;
    int sizeVal = 78; // 55, 78, 116
    int cursorDistance = 0; // 0 = follow at the cursor; otherwise the cat sits below it by N DIP
    int catOpacity = 100; // 10..100 percent, applied to the cat layer only
    int fpsCap = 0;   // 0 = auto (up to 100Hz, adaptive 15Hz calm), 60, 30
    cat::CursorStyle cursorStyle = cat::CursorStyle::LegacyPack;
    YarnMode yarnMode = YarnMode::HideOnFileDrag;
    bool autoPauseFullscreen = true;
    bool hideFromCapture = false;
    bool userPaused = false;
    bool autoPaused = false;
    bool suspended = false;
    bool closing = false;
    bool drawn = false;
    bool selfTest = false;

    // Monitor state
    HMONITOR curMon = nullptr;
    RECT monRect{};
    double dpiScale = 1.0;
    double viewW = 1920.0, viewH = 1080.0;
    int monHz = 60;

    // Pointer / drag state
    bool hasOrigin = false;
    POINT dragOrigin{};
    double dragDownMs = 0.0;
    bool dragOriginIsFileArea = false;
    bool dragOriginIsResizeBorder = false;
    bool suppressYarnThisDrag = false;
    bool hasPrevPt = false;
    POINT prevPt{};
    bool dragging = false;
    bool fileDragging = false;
    bool filePushGrabbed = false;
    bool resizeDragging = false;
    bool resizeTugGrabbed = false;
    bool yarnActive = false;
    bool yarnHeld = false;
    bool yarnGrabbed = false;
    int yarnZState = 0; // 0=unsynced, 1=yarn behind cat, 2=yarn in front of cat
    double yarnReleasedMs = 0.0;
    double yarnGripTime = 0.0;

    // "固定小猫" (pinned cat): keep the cat at a fixed screen position instead of
    // following the pointer. It can still be dragged by its opaque body.
    bool pinned = false;
    bool pinDragging = false;
    bool pinWaitRelease = false;
    bool hasPinAnchor = false;
    double pinAnchorPhysX = 0.0, pinAnchorPhysY = 0.0;
    int pinDragOffsetX = 0, pinDragOffsetY = 0;
    bool hasLastCatAnchor = false;
    double lastCatAnchorPhysX = 0.0, lastCatAnchorPhysY = 0.0;
    std::atomic<bool> pinMoveWakeMuted{false};

    // "隐藏小猫": hide only the cat sprite (and play objects); the custom
    // cursor, tray menu and custom taskbar text stay active.
    bool hideCat = false;
    bool musicNodEnabled = false;
    musicnod::MusicNod musicNod;
    int sleepDelay = 5; // seconds from pointer stillness until Sleep
    bool sleepCancelled = false; // "取消小猫睡觉": stay awake at Sit
    // Long-press time bubble: disabled since 1.1.12 (kept for old data /
    // internal self-test coverage; the menu toggle and preference loading are gone).
    bool longPressTime = false;
    bool timePressCandidate = false;
    POINT timePressOrigin{};
    double timePressDownMs = 0.0;
    bool timeBubbleHeld = false;
    double timeBubbleHideAt = 0.0;
    std::wstring timeBubbleText_;
    LayeredSprite timeTipWin;
    int simulatedLeftOverride = -1; // self-test only: -1 = live GetAsyncKeyState
    bool leftButtonDown() const {
        return simulatedLeftOverride >= 0 ? simulatedLeftOverride == 1 : GetAsyncKeyState(VK_LBUTTON) < 0;
    }
    // 2D elastic wand bend spring state (sways smoothly with cursor movement!)
    bool wandInited = false;
    double wandLastDipX = 0.0, wandLastDipY = 0.0;
    double wandSmVx = 0.0, wandSmVy = 0.0;
    double wandBx = 0.0, wandBy = 0.0;
    double wandBvx = 0.0, wandBvy = 0.0;
    int wandQx = 0, wandQy = 0;
    double wandLastSwapMs = 0.0;

    // Timing & FPS stats
    double lastTickMs = 0.0;
    double lastMoveMs = 0.0;
    double fpsStartMs = 0.0;
    int fpsFrames = 0;
    double fpsWorstMs = 0.0;
    double avgRenderMs = 2.0;
    double lastTopmostMs = 0.0;
    double lastIdleTrimMs = 0.0;
    int lastTargetHz_ = 60;

    // Tray
    NOTIFYICONDATAW nid{};
    bool trayAdded = false;

    std::wstring prefsPath() const { return getExeDir() + L"\\preferences.txt"; }

    static cat::CatCoat parseCoatName(const std::string& raw) {
        std::string c = raw;
        // Strip UTF-8 BOM and surrounding whitespace/CR
        if (c.size() >= 3 && static_cast<unsigned char>(c[0]) == 0xEF &&
            static_cast<unsigned char>(c[1]) == 0xBB && static_cast<unsigned char>(c[2]) == 0xBF) {
            c.erase(0, 3);
        }
        while (!c.empty() && (c.back() == '\r' || c.back() == ' ' || c.back() == '\t')) c.pop_back();
        while (!c.empty() && (c.front() == ' ' || c.front() == '\t')) c.erase(c.begin());
        if (c == "orange")   return cat::CatCoat::Orange;
        if (c == "black")    return cat::CatCoat::Black;
        if (c == "ragdoll")  return cat::CatCoat::Ragdoll;
        if (c == "tabby")    return cat::CatCoat::Tabby;
        if (c == "siamese")  return cat::CatCoat::Siamese;
        if (c == "abyssinian") return cat::CatCoat::Abyssinian;
        if (c == "wolf")      return cat::CatCoat::Wolf;
        if (c == "luoxiaohei") return cat::CatCoat::LuoXiaohei;
        if (c == "cow")        return cat::CatCoat::Cow;
        // "jianzhou" belonged to the pre-merge native build. The merged build
        // keeps the cats from 1.5.4.4, so old selections fall back to calico.
        return cat::CatCoat::Calico;
    }

    const char* coatNameStr() const {
        switch (coat) {
            case cat::CatCoat::Orange:  return "orange";
            case cat::CatCoat::Black:   return "black";
            case cat::CatCoat::Ragdoll: return "ragdoll";
            case cat::CatCoat::Tabby:   return "tabby";
            case cat::CatCoat::Siamese: return "siamese";
            case cat::CatCoat::Abyssinian: return "abyssinian";
            case cat::CatCoat::Wolf:       return "wolf";
            case cat::CatCoat::LuoXiaohei: return "luoxiaohei";
            case cat::CatCoat::Cow:         return "cow";
            default:                    return "calico";
        }
    }

    static const wchar_t* coatNameWide(cat::CatCoat c) {
        switch (c) {
            case cat::CatCoat::Orange:  return L"orange";
            case cat::CatCoat::Black:   return L"black";
            case cat::CatCoat::Ragdoll: return L"ragdoll";
            case cat::CatCoat::Tabby:   return L"tabby";
            case cat::CatCoat::Siamese: return L"siamese";
            case cat::CatCoat::Abyssinian: return L"abyssinian";
            case cat::CatCoat::Wolf:       return L"wolf";
            case cat::CatCoat::LuoXiaohei: return L"luoxiaohei";
            case cat::CatCoat::Cow:         return L"cow";
            default:                    return L"calico";
        }
    }

    bool loadPrefsFromFile(const std::wstring& path) {
        std::ifstream f{std::filesystem::path(path)};
        if (!f) return false;
        std::string c;
        int s = 0;
        if (!std::getline(f, c) || !(f >> s)) return false;
        if (s == 55 || s == 78 || s == 116) {
            coat = parseCoatName(c);
            sizeVal = s;
        }
        int fc = 0;
        if (f >> fc && (fc == 0 || fc == 30 || fc == 60)) {
            fpsCap = fc;
        }
        int cs = 0;
        if (f >> cs && (cs >= 0 && cs <= 4)) {
            cursorStyle = static_cast<cat::CursorStyle>(cs);
        }
        int af = 1;
        if (f >> af && (af == 0 || af == 1)) {
            autoPauseFullscreen = (af != 0);
        }
        int ym = 0;
        if (f >> ym && (ym >= 0 && ym <= 2)) {
            yarnMode = static_cast<YarnMode>(ym);
        }
        int hc = 0;
        if (f >> hc && (hc == 0 || hc == 1)) {
            hideFromCapture = (hc != 0);
        }
        // 1.1.0 wrote seven lines and recorded the old green-wand pointer
        // choices. Those files get migrated once to the restored 1.5.4.4 pack.
        int cursorPackRevision = 0;
        if (!(f >> cursorPackRevision) || cursorPackRevision < 1) {
            cursorStyle = cat::CursorStyle::LegacyPack;
        }
        int pinSetting = 0;
        if (f >> pinSetting && (pinSetting == 0 || pinSetting == 1)) {
            pinned = pinSetting != 0;
        }
        // Line 10 is the old long-press time preference. The
        // feature was removed, so consume its value without enabling it.
        int legacyLongPressSetting = 0;
        f >> legacyLongPressSetting;
        int hideCatSetting = 0;
        if (f >> hideCatSetting && (hideCatSetting == 0 || hideCatSetting == 1)) {
            hideCat = hideCatSetting != 0;
        }
        int distanceSetting = 0;
        if (f >> distanceSetting && isCursorDistanceOption(distanceSetting)) {
            cursorDistance = distanceSetting;
        }
        int musicNodSetting = 0;
        if (f >> musicNodSetting && (musicNodSetting == 0 || musicNodSetting == 1)) {
            musicNodEnabled = musicNodSetting != 0;
        }
        int sleepDelaySetting = 5;
        if (f >> sleepDelaySetting && isSleepDelayOption(sleepDelaySetting)) {
            sleepDelay = sleepDelaySetting;
        }
        int sleepCancelledSetting = 0;
        if (f >> sleepCancelledSetting && (sleepCancelledSetting == 0 || sleepCancelledSetting == 1)) {
            sleepCancelled = sleepCancelledSetting != 0;
        }
        int opacitySetting = 0;
        if (f >> opacitySetting && isCatOpacityOption(opacitySetting)) {
            catOpacity = opacitySetting;
        }
        return true;
    }

    bool savePrefsToFile(const std::wstring& path) const {
        std::ofstream f(std::filesystem::path(path), std::ios::trunc);
        if (!f) return false;
        f << coatNameStr() << "\n"
          << sizeVal << "\n" << fpsCap << "\n" << static_cast<int>(cursorStyle) << "\n"
          << (autoPauseFullscreen ? 1 : 0) << "\n"
          << static_cast<int>(yarnMode) << "\n"
          << (hideFromCapture ? 1 : 0) << "\n"
          << 1 << "\n" // cursor-pack revision: 1 = 1.1.1 pointer-style choices are explicit
          << (pinned ? 1 : 0) << "\n" // 1.1.6 "固定小猫"
          << 0 << "\n" // line 10: retired long-press time switch
          << (hideCat ? 1 : 0) << "\n" // 1.1.12 "隐藏小猫"
          << cursorDistance << "\n" // 1.1.15 cat-to-cursor distance (DIP, 0 = off)
          << (musicNodEnabled ? 1 : 0) << "\n" // 1.1.16 nod to music (music apps only)
          << sleepDelay << "\n" // 1.0.4 seconds of pointer stillness before Sleep
          << (sleepCancelled ? 1 : 0) << "\n" // 1.0.4 cancel sleeping (stay awake at Sit)
          << catOpacity << "\n"; // cat layer opacity percentage
        f.flush();
        return f.good();
    }

    bool loadPrefsFromRegistry(const wchar_t* regKey = kPrefsRegKey) {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, regKey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) {
            return false;
        }
        bool anyLoaded = false;
        wchar_t coatBuf[64]{};
        DWORD cb = sizeof(coatBuf) - sizeof(wchar_t);
        DWORD type = 0;
        if (RegQueryValueExW(key, L"Coat", nullptr, &type, reinterpret_cast<BYTE*>(coatBuf), &cb) == ERROR_SUCCESS && type == REG_SZ) {
            std::string narrow;
            for (wchar_t ch : coatBuf) {
                if (ch == L'\0') break;
                if (ch < 128) narrow.push_back(static_cast<char>(ch));
            }
            coat = parseCoatName(narrow);
            anyLoaded = true;
        }
        auto readDword = [&](const wchar_t* name, DWORD& out) {
            DWORD sz = sizeof(DWORD), tp = 0;
            return RegQueryValueExW(key, name, nullptr, &tp, reinterpret_cast<BYTE*>(&out), &sz) == ERROR_SUCCESS && tp == REG_DWORD;
        };
        DWORD v = 0;
        if (readDword(L"Size", v) && (v == 55 || v == 78 || v == 116)) { sizeVal = static_cast<int>(v); anyLoaded = true; }
        if (readDword(L"FpsCap", v) && (v == 0 || v == 30 || v == 60)) { fpsCap = static_cast<int>(v); anyLoaded = true; }
        if (readDword(L"CursorStyle", v) && v <= 4) { cursorStyle = static_cast<cat::CursorStyle>(v); anyLoaded = true; }
        if (readDword(L"AutoPauseFullscreen", v) && v <= 1) { autoPauseFullscreen = (v != 0); anyLoaded = true; }
        if (readDword(L"YarnMode", v) && v <= 2) { yarnMode = static_cast<YarnMode>(v); anyLoaded = true; }
        if (readDword(L"HideFromCapture", v) && v <= 1) { hideFromCapture = (v != 0); anyLoaded = true; }
        if (readDword(L"Pinned", v) && v <= 1) { pinned = (v != 0); anyLoaded = true; }
        if (readDword(L"HideCat", v) && v <= 1) { hideCat = (v != 0); anyLoaded = true; }
        if (readDword(L"CursorDistance", v) && isCursorDistanceOption(static_cast<int>(v))) {
            cursorDistance = static_cast<int>(v);
            anyLoaded = true;
        }
        if (readDword(L"MusicNod", v) && v <= 1) {
            musicNodEnabled = (v != 0);
            anyLoaded = true;
        }
        if (readDword(L"SleepDelay", v) && isSleepDelayOption(static_cast<int>(v))) {
            sleepDelay = static_cast<int>(v);
            anyLoaded = true;
        }
        if (readDword(L"SleepCancelled", v) && v <= 1) {
            sleepCancelled = (v != 0);
            anyLoaded = true;
        }
        if (readDword(L"CatOpacity", v) && isCatOpacityOption(static_cast<int>(v))) {
            catOpacity = static_cast<int>(v);
            anyLoaded = true;
        }
        if (!readDword(L"CursorPackVersion", v) || v < 1) {
            cursorStyle = cat::CursorStyle::LegacyPack;
        }
        RegCloseKey(key);
        return anyLoaded;
    }

    bool savePrefsToRegistry(const wchar_t* regKey = kPrefsRegKey) const {
        HKEY key = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, regKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
            return false;
        }
        const wchar_t* wCoat = coatNameWide(coat);
        bool ok = (RegSetValueExW(key, L"Coat", 0, REG_SZ, reinterpret_cast<const BYTE*>(wCoat),
                                  static_cast<DWORD>((wcslen(wCoat) + 1) * sizeof(wchar_t))) == ERROR_SUCCESS);
        auto writeDword = [&](const wchar_t* name, DWORD val) {
            if (RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(DWORD)) != ERROR_SUCCESS) {
                ok = false;
            }
        };
        writeDword(L"Size", static_cast<DWORD>(sizeVal));
        writeDword(L"FpsCap", static_cast<DWORD>(fpsCap));
        writeDword(L"CursorStyle", static_cast<DWORD>(cursorStyle));
        writeDword(L"AutoPauseFullscreen", autoPauseFullscreen ? 1u : 0u);
        writeDword(L"YarnMode", static_cast<DWORD>(yarnMode));
        writeDword(L"HideFromCapture", hideFromCapture ? 1u : 0u);
        writeDword(L"Pinned", pinned ? 1u : 0u);
        writeDword(L"HideCat", hideCat ? 1u : 0u);
        writeDword(L"CursorDistance", static_cast<DWORD>(cursorDistance));
        writeDword(L"MusicNod", musicNodEnabled ? 1u : 0u);
        writeDword(L"SleepDelay", static_cast<DWORD>(sleepDelay));
        writeDword(L"SleepCancelled", sleepCancelled ? 1u : 0u);
        writeDword(L"CatOpacity", static_cast<DWORD>(catOpacity));
        writeDword(L"LongPressTime", 0u); // retired in 1.1.12
        writeDword(L"CursorPackVersion", 1u);
        RegCloseKey(key);
        return ok;
    }

    // Portable preferences.txt beside the exe always wins; HKCU\Software\CatCursor acts as a zero-file
    // backup so read-only folders, Defender Controlled Folder Access, or running from a zip never loses settings.
    void loadPrefs() {
        longPressTime = false; // the long-press time-bubble feature was removed in 1.1.12
        if (!loadPrefsFromFile(prefsPath())) {
            loadPrefsFromRegistry();
        }
    }

    void savePrefs() const {
        if (selfTest) return;
        savePrefsToFile(prefsPath());
        savePrefsToRegistry();
    }

    void applyCaptureVisibility() {
        catWin.setExcludeFromCapture(hideFromCapture);
        yarnWin.setExcludeFromCapture(hideFromCapture);
        timeTipWin.setExcludeFromCapture(hideFromCapture);
    }

    void syncYarnZOrder(bool wantYarnInFront, bool force = false) {
        if (!yarnActive || !yarnWin.visible() || !catWin.visible()) return;
        int wantState = wantYarnInFront ? 2 : 1;
        if (!force && wantState == yarnZState) return;
        yarnZState = wantState;
        if (wantState == 1) {
            // Cat in front, yarn behind cat (keep both inside HWND_TOPMOST band)
            yarnWin.placeBehind(catWin.hwnd());
        } else {
            // Yarn in front, cat behind yarn
            catWin.placeBehind(yarnWin.hwnd());
        }
    }

    void restoreCursor() {
        if (activeEvent && WaitForSingleObject(activeEvent, 0) == WAIT_OBJECT_0) {
            if (cat::LaserCursor::restore()) {
                ResetEvent(activeEvent);
            }
        }
    }

    bool applyCursor(bool hidden, bool fullSync = true) {
        if (selfTest) return true;
        if (cursorStyle == cat::CursorStyle::SystemNative) {
            restoreCursor();
            return true;
        }
        if (!guardProc || WaitForSingleObject(guardProc, 0) == WAIT_OBJECT_0) return false;
        SetEvent(activeEvent);
        return cat::LaserCursor::apply(hidden, cursorStyle, wandQx, wandQy, fullSync);
    }

    bool isWandSettling() const {
        return cursorStyle == cat::CursorStyle::CatnipWand && !dragging &&
               (wandQx != 0 || wandQy != 0 ||
                std::fabs(wandBx) > 0.03 || std::fabs(wandBy) > 0.03 ||
                std::fabs(wandBvx) > 0.08 || std::fabs(wandBvy) > 0.08);
    }

    void updateWandBend(double dipX, double dipY, double dt, double now) {
        if (selfTest || suspended || dragging || cursorStyle != cat::CursorStyle::CatnipWand) {
            wandInited = false;
            return;
        }
        if (!wandInited) {
            wandInited = true;
            wandLastDipX = dipX;
            wandLastDipY = dipY;
            wandSmVx = wandSmVy = 0.0;
            return;
        }
        double invDt = 1.0 / std::max(dt, 0.004);
        double rawVx = std::clamp((dipX - wandLastDipX) * invDt, -4000.0, 4000.0);
        double rawVy = std::clamp((dipY - wandLastDipY) * invDt, -4000.0, 4000.0);
        wandLastDipX = dipX;
        wandLastDipY = dipY;

        // Smooth velocity slightly to prevent micro-jitter while preserving snappy response
        double vf = 1.0 - std::exp(-dt / 0.035);
        wandSmVx += (rawVx - wandSmVx) * vf;
        wandSmVy += (rawVy - wandSmVy) * vf;

        double targetBx = std::tanh(wandSmVx / 620.0);
        double targetBy = std::tanh(wandSmVy / 620.0);
        // Tiny deadzone so steady precision clicking stays completely still
        if (std::fabs(wandSmVx) < 30.0) targetBx = 0.0;
        if (std::fabs(wandSmVy) < 30.0) targetBy = 0.0;

        // Underdamped spring-damper for realistic flexible steel-wire sway + gentle elastic rebound
        constexpr double omega = 24.0;
        constexpr double zeta  = 0.46;
        int sub = std::max(1, static_cast<int>(std::ceil(dt / 0.008)));
        double sdt = dt / sub;
        for (int s = 0; s < sub; ++s) {
            double ax = omega * omega * (targetBx - wandBx) - 2.0 * zeta * omega * wandBvx;
            double ay = omega * omega * (targetBy - wandBy) - 2.0 * zeta * omega * wandBvy;
            wandBvx += ax * sdt;
            wandBvy += ay * sdt;
            wandBx = std::clamp(wandBx + wandBvx * sdt, -1.0, 1.0);
            wandBy = std::clamp(wandBy + wandBvy * sdt, -1.0, 1.0);
        }

        // Snap tiny tail oscillation cleanly to rest so idle CPU & cursor swaps drop to 0
        if (targetBx == 0.0 && std::fabs(wandBx) < 0.025 && std::fabs(wandBvx) < 0.08) {
            wandBx = 0.0; wandBvx = 0.0;
        }
        if (targetBy == 0.0 && std::fabs(wandBy) < 0.025 && std::fabs(wandBvy) < 0.08) {
            wandBy = 0.0; wandBvy = 0.0;
        }

        int nqx = std::clamp(static_cast<int>(std::lround(wandBx * cat::LaserCursor::QX_HALF)),
                             -cat::LaserCursor::QX_HALF, cat::LaserCursor::QX_HALF);
        int nqy = std::clamp(static_cast<int>(std::lround(wandBy * cat::LaserCursor::QY_HALF)),
                             -cat::LaserCursor::QY_HALF, cat::LaserCursor::QY_HALF);
        bool returningToRest = (nqx == 0 && nqy == 0 && (wandQx != 0 || wandQy != 0));
        if ((nqx != wandQx || nqy != wandQy) && (returningToRest || (now - wandLastSwapMs >= 36.0))) {
            wandQx = nqx;
            wandQy = nqy;
            wandLastSwapMs = now;
            if (drawn) applyCursor(false, false);
        }
    }

    void updateTrayTip(const wchar_t* tip) {
        if (!trayAdded) return;
        wcsncpy_s(nid.szTip, tip, _TRUNCATE);
        nid.uFlags = NIF_TIP;
        Shell_NotifyIconW(NIM_MODIFY, &nid);
    }

    void addTrayIcon() {
        nid = {};
        nid.cbSize = sizeof(nid);
        nid.hWnd = msgHwnd;
        nid.uID = 1;
        nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        nid.uCallbackMessage = WM_APP_TRAY;
        nid.hIcon = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                                  GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
        if (!nid.hIcon) nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        wcsncpy_s(nid.szTip, L"猫猫光标", _TRUNCATE);
        trayAdded = (Shell_NotifyIconW(NIM_ADD, &nid) != FALSE);
    }

    void removeTrayIcon() {
        if (trayAdded) {
            Shell_NotifyIconW(NIM_DELETE, &nid);
            trayAdded = false;
        }
        if (nid.hIcon) {
            DestroyIcon(nid.hIcon);
            nid.hIcon = nullptr;
        }
    }

    void showTrayMenu() {
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        auto addChoice = [&](UINT id, const wchar_t* label, bool checked) {
            AppendMenuW(menu, MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED), id, label);
        };
        auto addChoiceTo = [](HMENU target, UINT id, const wchar_t* label, bool checked) {
            AppendMenuW(target, MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED), id, label);
        };
        HMENU coatMenu = CreatePopupMenu();
        if (coatMenu) {
            addChoiceTo(coatMenu, IDM_COAT_BLACK,  L"黑猫", coat == cat::CatCoat::Black);
            addChoiceTo(coatMenu, IDM_COAT_ORANGE, L"橘猫", coat == cat::CatCoat::Orange);
            addChoiceTo(coatMenu, IDM_COAT_CALICO, L"三花猫", coat == cat::CatCoat::Calico);
            addChoiceTo(coatMenu, IDM_COAT_RAGDOLL, L"布偶猫", coat == cat::CatCoat::Ragdoll);
            addChoiceTo(coatMenu, IDM_COAT_TABBY, L"狸花猫", coat == cat::CatCoat::Tabby);
            addChoiceTo(coatMenu, IDM_COAT_SIAMESE, L"暹罗猫", coat == cat::CatCoat::Siamese);
            addChoiceTo(coatMenu, IDM_COAT_ABYSSINIAN, L"阿比西尼亚猫", coat == cat::CatCoat::Abyssinian);
            addChoiceTo(coatMenu, IDM_COAT_WOLF, L"小蓝咪", coat == cat::CatCoat::Wolf);
            addChoiceTo(coatMenu, IDM_COAT_LUOXIAOHEI, L"罗小黑", coat == cat::CatCoat::LuoXiaohei);
            addChoiceTo(coatMenu, IDM_COAT_COW, L"奶牛猫", coat == cat::CatCoat::Cow);
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(coatMenu), L"小猫种类");
        }
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        addChoice(IDM_SIZE_SMALL,  L"小", sizeVal == 55);
        addChoice(IDM_SIZE_MEDIUM, L"中", sizeVal == 78);
        addChoice(IDM_SIZE_LARGE,  L"大", sizeVal == 116);
        HMENU opacityMenu = CreatePopupMenu();
        if (opacityMenu) {
            for (size_t i = 0; i < std::size(kCatOpacityValues); ++i) {
                int value = kCatOpacityValues[i];
                std::wstring label = std::to_wstring(value) + L"%";
                addChoiceTo(opacityMenu, IDM_CAT_OPACITY_BASE + static_cast<UINT>(i),
                            label.c_str(), catOpacity == value);
            }
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(opacityMenu), L"小猫透明度");
        }
        HMENU distanceMenu = CreatePopupMenu();
        if (distanceMenu) {
            for (size_t i = 0; i < std::size(kCursorDistanceValues); ++i) {
                int value = kCursorDistanceValues[i];
                std::wstring label = (value == 0) ? L"关闭（紧贴光标）"
                                                  : std::to_wstring(value) + L" px";
                addChoiceTo(distanceMenu, IDM_CAT_DISTANCE_BASE + static_cast<UINT>(i),
                            label.c_str(), cursorDistance == value);
            }
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(distanceMenu), L"小猫距离光标");
        }
        AppendMenuW(menu, MF_STRING | (sleepCancelled ? MF_CHECKED : MF_UNCHECKED),
                    IDM_SLEEP_CANCELLED, L"取消小猫睡觉");
        HMENU sleepDelayMenu = CreatePopupMenu();
        if (sleepDelayMenu) {
            for (size_t i = 0; i < std::size(kSleepDelayValues); ++i) {
                int value = kSleepDelayValues[i];
                std::wstring label = (value < 60) ? (std::to_wstring(value) + L" 秒")
                                                   : (std::to_wstring(value / 60) + L" 分钟");
                addChoiceTo(sleepDelayMenu, IDM_SLEEP_DELAY_BASE + static_cast<UINT>(i),
                            label.c_str(), sleepDelay == value);
            }
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(sleepDelayMenu), L"小猫睡觉时间");
        }
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        addChoice(IDM_PIN_CAT, L"固定小猫", pinned);
        addChoice(IDM_HIDE_CAT, L"隐藏小猫", hideCat);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        HMENU curMenu = CreatePopupMenu();
        if (curMenu) {
            AppendMenuW(curMenu, MF_STRING | (cursorStyle == cat::CursorStyle::LegacyPack      ? MF_CHECKED : MF_UNCHECKED), IDM_CUR_LEGACY,        L"原来的红点指针 (1.5.4.4)");
            AppendMenuW(curMenu, MF_STRING | (cursorStyle == cat::CursorStyle::CatnipWand       ? MF_CHECKED : MF_UNCHECKED), IDM_CUR_CATNIP,        L"绿色逗猫棒 (弹性弯曲)");
            AppendMenuW(curMenu, MF_STRING | (cursorStyle == cat::CursorStyle::CatnipWandStatic ? MF_CHECKED : MF_UNCHECKED), IDM_CUR_CATNIP_STATIC, L"绿色逗猫棒 (静态省资源)");
            AppendMenuW(curMenu, MF_STRING | (cursorStyle == cat::CursorStyle::LaserDot         ? MF_CHECKED : MF_UNCHECKED), IDM_CUR_LASER_DOT,     L"小红点激光笔");
            AppendMenuW(curMenu, MF_STRING | (cursorStyle == cat::CursorStyle::SystemNative     ? MF_CHECKED : MF_UNCHECKED), IDM_CUR_NATIVE,        L"保留系统指针");
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(curMenu), L"指针样式");
        }
        HMENU yarnMenu = CreatePopupMenu();
        if (yarnMenu) {
            AppendMenuW(yarnMenu, MF_STRING | (yarnMode == YarnMode::HideOnFileDrag ? MF_CHECKED : MF_UNCHECKED), IDM_YARN_HIDE_FILE, L"拖动文件时隐藏 (推荐)");
            AppendMenuW(yarnMenu, MF_STRING | (yarnMode == YarnMode::Always         ? MF_CHECKED : MF_UNCHECKED), IDM_YARN_ALWAYS,    L"始终显示");
            AppendMenuW(yarnMenu, MF_STRING | (yarnMode == YarnMode::Disabled       ? MF_CHECKED : MF_UNCHECKED), IDM_YARN_OFF,       L"关闭毛线球 (仅伸爪推动)");
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(yarnMenu), L"拖动毛线球");
        }
        HMENU fpsMenu = CreatePopupMenu();
        if (fpsMenu) {
            AppendMenuW(fpsMenu, MF_STRING | (fpsCap == 0  ? MF_CHECKED : MF_UNCHECKED), IDM_FPS_AUTO, L"自动高刷 (推荐)");
            AppendMenuW(fpsMenu, MF_STRING | (fpsCap == 60 ? MF_CHECKED : MF_UNCHECKED), IDM_FPS_60,   L"60 FPS (低占用)");
            AppendMenuW(fpsMenu, MF_STRING | (fpsCap == 30 ? MF_CHECKED : MF_UNCHECKED), IDM_FPS_30,   L"30 FPS (极省电)");
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(fpsMenu), L"帧率上限");
        }
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        HMENU taskbarTextMenu = CreatePopupMenu();
        if (taskbarTextMenu) {
            auto addTextChoice = [&](UINT id, const wchar_t* label, bool checked) {
                AppendMenuW(taskbarTextMenu, MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED), id, label);
            };
            addTextChoice(IDM_TASKBAR_TEXT_VISIBLE, L"显示自定义文字", taskbarText.visiblePref());
            AppendMenuW(taskbarTextMenu, MF_STRING, IDM_TASKBAR_TEXT_EDIT, L"编辑自定义文字…");
            AppendMenuW(taskbarTextMenu, MF_STRING, IDM_TASKBAR_TEXT_FONT, L"选择字体…");
            AppendMenuW(taskbarTextMenu, MF_SEPARATOR, 0, nullptr);

            HMENU backgroundMenu = CreatePopupMenu();
            if (backgroundMenu) {
                auto bg = taskbarText.background();
                AppendMenuW(backgroundMenu, MF_STRING | (bg == TaskbarTextBackground::Acrylic ? MF_CHECKED : MF_UNCHECKED),
                            IDM_TASKBAR_TEXT_BG_ACRYLIC, L"亚克力");
                AppendMenuW(backgroundMenu, MF_STRING | (bg == TaskbarTextBackground::Frosted ? MF_CHECKED : MF_UNCHECKED),
                            IDM_TASKBAR_TEXT_BG_FROSTED, L"毛玻璃");
                AppendMenuW(backgroundMenu, MF_STRING | (bg == TaskbarTextBackground::Solid ? MF_CHECKED : MF_UNCHECKED),
                            IDM_TASKBAR_TEXT_BG_SOLID, L"纯色");
                AppendMenuW(backgroundMenu, MF_STRING | (bg == TaskbarTextBackground::Outline ? MF_CHECKED : MF_UNCHECKED),
                            IDM_TASKBAR_TEXT_BG_OUTLINE, L"透明圆框");
                AppendMenuW(backgroundMenu, MF_STRING | (bg == TaskbarTextBackground::Transparent ? MF_CHECKED : MF_UNCHECKED),
                            IDM_TASKBAR_TEXT_BG_TRANSPARENT, L"纯透明");
                AppendMenuW(taskbarTextMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(backgroundMenu), L"背景");
            }
            HMENU solidColorMenu = CreatePopupMenu();
            if (solidColorMenu) {
                const auto& colors = taskbarui::palette();
                const std::wstring currentSolid = taskbarText.solidColor();
                for (int i = 0; i < static_cast<int>(colors.size()); ++i) {
                    std::wstring label = std::wstring(colors[i].name) + L"  " + colors[i].hex;
                    AppendMenuW(solidColorMenu,
                                MF_STRING | (_wcsicmp(currentSolid.c_str(), colors[i].hex) == 0 ? MF_CHECKED : MF_UNCHECKED),
                                IDM_TASKBAR_TEXT_COLOR_BASE + static_cast<UINT>(i), label.c_str());
                }
                AppendMenuW(taskbarTextMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(solidColorMenu),
                            L"纯色背景颜色（24色）");
            }
            AppendMenuW(taskbarTextMenu, MF_SEPARATOR, 0, nullptr);
            addTextChoice(IDM_TASKBAR_TEXT_LOCKED, L"固定文字位置", taskbarText.locked());
            AppendMenuW(taskbarTextMenu, MF_STRING, IDM_TASKBAR_TEXT_RESET_POS, L"恢复默认位置");
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(taskbarTextMenu), L"任务栏文字设置");
        }
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING | (autoPauseFullscreen ? MF_CHECKED : MF_UNCHECKED), IDM_AUTO_FS, L"全屏/游戏自动静默");
        AppendMenuW(menu, MF_STRING | (hideFromCapture ? MF_CHECKED : MF_UNCHECKED), IDM_HIDE_CAPTURE, L"截图/录屏时隐藏");
        AppendMenuW(menu, MF_STRING | (musicNodEnabled ? MF_CHECKED : MF_UNCHECKED), IDM_MUSIC_NOD, L"跟着音乐点头（仅音乐软件）");
        AppendMenuW(menu, MF_STRING | (isAutoStartEnabled() ? MF_CHECKED : MF_UNCHECKED), IDM_AUTOSTART, L"开机自启动");
        AppendMenuW(menu, MF_STRING, IDM_TRAY_SETTINGS, L"托盘图标设置…");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, IDM_TOGGLE, userPaused ? L"恢复猫猫光标" : L"暂停并恢复系统指针");
        AppendMenuW(menu, MF_STRING, IDM_EXIT, L"退出");

        POINT pt{};
        GetCursorPos(&pt);
        SetForegroundWindow(msgHwnd);
        TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, msgHwnd, nullptr);
        PostMessageW(msgHwnd, WM_NULL, 0, 0);
        DestroyMenu(menu);
    }

    void updateSpriteSizes() {
        SpriteBox box = spriteBoxForSize(sizeVal);
        int physCat = std::max(64, static_cast<int>(std::lround(box.dipSize * dpiScale)));
        catWin.canvas().setScratch(&sharedScratch);
        yarnWin.canvas().setScratch(&sharedScratch);
        catWin.ensureSize(physCat, physCat);
        if (yarnWin.visible()) {
            int physYarn = std::max(64, static_cast<int>(std::lround(box.yarnDip * dpiScale)));
            yarnWin.ensureSize(physYarn, physYarn);
        }
        sharedScratch.shrinkTo(physCat, physCat);
    }

    void updateMonitorFor(POINT pt) {
        HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
        if (mon == curMon && curMon != nullptr) return;
        bool hadPrevMon = (curMon != nullptr);
        RECT oldRect = monRect;
        double oldDpi = dpiScale;

        curMon = mon;
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(mon, &mi)) {
            monRect = mi.rcMonitor;
        } else {
            monRect = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        }
        dpiScale = getMonitorDpiScale(mon);
        monHz = getMonitorRefreshHz(mon);
        viewW = static_cast<double>(monRect.right - monRect.left) / dpiScale;
        viewH = static_cast<double>(monRect.bottom - monRect.top) / dpiScale;
        updateSpriteSizes();
        if (ctrl) {
            if (hadPrevMon) {
                ctrl->remapMonitor(static_cast<double>(oldRect.left), static_cast<double>(oldRect.top), oldDpi,
                                   static_cast<double>(monRect.left), static_cast<double>(monRect.top), dpiScale,
                                   viewW, viewH);
            } else {
                ctrl->setBounds(viewW, viewH);
            }
        }
        if (yarnActive) {
            if (hadPrevMon && oldDpi > 0.0 && dpiScale > 0.0) {
                double nyDipX = (yarn.x * oldDpi + static_cast<double>(oldRect.left - monRect.left)) / dpiScale;
                double nyDipY = (yarn.z * cat::YarnBall::SE * oldDpi + static_cast<double>(oldRect.top - monRect.top)) / dpiScale;
                yarn.x = nyDipX;
                yarn.z = nyDipY / cat::YarnBall::SE;
            }
            yarn.setBounds(0.0, viewW, 0.0, viewH, sizeVal / 100.0, false);
        }
        wandInited = false;
    }

    // "小猫距离光标": keep the cat below the pointer so the pointer / text
    // immediately around it stays readable. Pinned mode uses its own anchor
    // and must never receive this offset.
    double cursorTargetY(double dipY) const {
        return dipY + ((!pinned && cursorDistance > 0) ? static_cast<double>(cursorDistance) : 0.0);
    }

    void controllerPointerMove(double dipX, double dipY, double now) {
        if (ctrl) ctrl->pointerMove(dipX, cursorTargetY(dipY), now);
    }

    void controllerPress(cat::PawSide side, double dipX, double dipY, double now) {
        if (ctrl) ctrl->press(side, dipX, cursorTargetY(dipY), now);
    }

    void setCursorDistance(int distance) {
        if (!isCursorDistanceOption(distance)) return;
        cursorDistance = distance;
        savePrefs();
        if (!pinned && !hideCat && !suspended) {
            POINT pt{};
            if (GetCursorPos(&pt)) {
                hasPrevPt = false; // force re-feeding the pointer with the new offset
                pollPointer(pt, nowMs());
            }
        }
    }

    void ensureController(double dipX, double dipY, double now) {
        if (!ctrl) {
            ctrl = std::make_unique<cat::CatController>(dipX, cursorTargetY(dipY), sizeVal / 100.0, false);
            ctrl->setBounds(viewW, viewH);
            ctrl->setSleepDelaySeconds(sleepDelay);
            ctrl->setSleepCancelled(sleepCancelled);
            lastTickMs = now - 16.0;
        }
    }

    void beginYarn(double dipX, double dipY) {
        dipY = cursorTargetY(dipY);
        double scale = sizeVal / 100.0;
        yarn.beginAt(dipX, dipY, viewW, viewH, scale);
        yarnActive = true;
        yarnHeld = true;
        yarnZState = 0;
        yarnGripTime = 0.0;
        yarnGrabbed = ctrl ? ctrl->grab(yarn.r * 1.45 / scale, yarn.r * cat::YarnBall::CE) : false;
        SpriteBox box = spriteBoxForSize(sizeVal);
        int physYarn = std::max(64, static_cast<int>(std::lround(box.yarnDip * dpiScale)));
        yarnWin.canvas().setScratch(&sharedScratch);
        yarnWin.ensureSize(physYarn, physYarn);
    }

    void releaseYarn(double now) {
        if (!yarnHeld) return;
        if (ctrl) ctrl->drop();
        yarnHeld = false;
        yarnReleasedMs = now;
        yarn.releaseVelocity();
    }

    void beginFilePush() {
        fileDragging = true;
        filePushGrabbed = ctrl ? ctrl->grab(0.0, 0.0) : false;
    }

    void beginResizeTug() {
        resizeDragging = true;
        resizeTugGrabbed = ctrl ? ctrl->setResizeTug(true) : false;
    }

    // Smoothly hide yarn & restore cursor when an OS file drag image appears mid-drag,
    // while keeping the cat's cute front-paw push pose (matching the original web demo!).
    void switchYarnToFilePush() {
        if (dragging) {
            dragging = false;
            if (drawn) applyCursor(false, true);
        }
        yarnHeld = false;
        yarnActive = false;
        yarnGrabbed = false;
        yarnZState = 0;
        yarnWin.hide(true);
        beginFilePush();
    }

    // Smoothly switch from yarn to the playful window-resize helper animation (keeps resize arrow visible!)
    void switchYarnToResizeTug() {
        if (dragging) {
            dragging = false;
            if (drawn) applyCursor(false, true);
        }
        yarnHeld = false;
        yarnActive = false;
        yarnGrabbed = false;
        yarnZState = 0;
        yarnWin.hide(true);
        beginResizeTug();
    }

    void cancelYarnImmediately() {
        if (dragging) {
            dragging = false;
            if (drawn) applyCursor(false, true);
        }
        if ((yarnHeld || fileDragging || resizeDragging) && ctrl) ctrl->drop();
        fileDragging = false;
        filePushGrabbed = false;
        resizeDragging = false;
        resizeTugGrabbed = false;
        yarnHeld = false;
        yarnActive = false;
        yarnGrabbed = false;
        yarnZState = 0;
        yarnWin.hide(true);
    }

    void releaseBallFromInput(POINT pt, double now) {
        if (timePressCandidate || timeBubbleHeld) finishTimePress(now);
        hasOrigin = false;
        dragOriginIsFileArea = false;
        dragOriginIsResizeBorder = false;
        suppressYarnThisDrag = false;
        if (resizeDragging) {
            resizeDragging = false;
            resizeTugGrabbed = false;
            if (ctrl) ctrl->setResizeTug(false);
        }
        if (fileDragging) {
            fileDragging = false;
            filePushGrabbed = false;
            if (ctrl) ctrl->drop();
        }
        if (!dragging) return;
        dragging = false;
        applyCursor(false, true);
        updateMonitorFor(pt);
        double dipX = (pt.x - monRect.left) / dpiScale;
        double dipY = (pt.y - monRect.top) / dpiScale;
        ensureController(dipX, dipY, now);
        controllerPointerMove(dipX, dipY, now);
        releaseYarn(now);
    }

    void handleMouseEvents(double now) {
        if (hideCat) {
            mouseRing.clear();
            return;
        }
        MouseEventItem ev{};
        bool woke = false;
        while (mouseRing.pop(ev)) {
            if (closing) continue;
            if (suspended) continue;
            if (pinned && hasPinAnchor) {
                if (ev.msg == WM_LBUTTONDOWN) {
                    if (!pinWaitRelease && !pinDragging && leftButtonDown() && pointOnCat(ev.pt)) {
                        beginTimePressCandidate(ev.pt, now);
                        woke = true;
                    }
                } else if (ev.msg == WM_LBUTTONUP) {
                    if (pinDragging) {
                        endPinDrag(ev.pt, now);
                        woke = true;
                    } else if (timePressCandidate || timeBubbleHeld) {
                        finishTimePress(now);
                        woke = true;
                    }
                }
                continue;
            }
            woke = true;
            updateMonitorFor(ev.pt);
            double dipX = (ev.pt.x - monRect.left) / dpiScale;
            double dipY = (ev.pt.y - monRect.top) / dpiScale;
            ensureController(dipX, dipY, now);
            lastMoveMs = now;
            switch (ev.msg) {
                case WM_LBUTTONDOWN: {
                    bool onCat = pointOnCat(ev.pt);
                    hasOrigin = true;
                    dragOrigin = ev.pt;
                    dragDownMs = now;
                    dragOriginIsResizeBorder = isWindowResizeBorderOrigin(ev.pt);
                    dragOriginIsFileArea = (!dragOriginIsResizeBorder && yarnMode == YarnMode::HideOnFileDrag)
                                               ? isFileDragOrigin(ev.pt) : false;
                    suppressYarnThisDrag = false;
                    if (longPressTime && onCat) beginTimePressCandidate(ev.pt, now);
                    controllerPress(cat::PawSide::Left, dipX, dipY, now);
                    break;
                }
                case WM_LBUTTONUP:
                    releaseBallFromInput(ev.pt, now);
                    break;
                case WM_RBUTTONDOWN:
                    controllerPress(cat::PawSide::Right, dipX, dipY, now);
                    break;
                case WM_MBUTTONDOWN:
                    controllerPress(cat::PawSide::Both, dipX, dipY, now);
                    break;
                case WM_MOUSEWHEEL:
                    ctrl->scroll(0.0, static_cast<double>(-ev.delta), now);
                    break;
                case WM_MOUSEHWHEEL:
                    ctrl->scroll(static_cast<double>(ev.delta), 0.0, now);
                    break;
            }
        }
        if (woke && inLowPowerTier.load(std::memory_order_relaxed)) {
            inLowPowerTier.store(false, std::memory_order_relaxed);
            wakeSignaled.store(false, std::memory_order_relaxed);
            armNextTimer(now);
        }
    }

    bool shouldSuppressYarnDrag(bool activeFileDrag) const {
        if (yarnMode == YarnMode::Disabled) return true;
        if (yarnMode == YarnMode::HideOnFileDrag) {
            return activeFileDrag;
        }
        return false;
    }

    bool pointOnCat(POINT pt) const {
        if (!catWin.visible() || !catWin.bits() || catWin.width() <= 0 || catWin.height() <= 0) return false;
        RECT wr{};
        if (!GetWindowRect(catWin.hwnd(), &wr)) return false;
        int x = pt.x - wr.left;
        int y = pt.y - wr.top;
        if (x < 0 || y < 0 || x >= catWin.width() || y >= catWin.height()) return false;
        // A tiny 3x3 tolerance makes the sticker outline easy to grab while still
        // rejecting clicks on the transparent corners of the layered window.
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= catWin.width() || yy >= catWin.height()) continue;
                if ((catWin.bits()[static_cast<size_t>(yy) * catWin.width() + xx] >> 24) > 96) return true;
            }
        }
        return false;
    }

    void beginPinDrag(POINT pt, double now) {
        if (!pinned || !hasPinAnchor || pinDragging) return;
        if (!leftButtonDown()) return;
        // `pt` is the original press point that passed the opaque-pixel test when
        // the candidate was created; no need to re-hit-test a possibly animating pose.
        pinDragging = true;
        pinDragOffsetX = static_cast<int>(std::llround(pinAnchorPhysX - pt.x));
        pinDragOffsetY = static_cast<int>(std::llround(pinAnchorPhysY - pt.y));
        lastMoveMs = now;
        inLowPowerTier.store(false, std::memory_order_relaxed);
        wakeSignaled.store(false, std::memory_order_relaxed);
        armNextTimer(now);
    }

    void movePinDrag(POINT pt, double now) {
        if (!pinDragging) return;
        updateMonitorFor(pt);
        pinAnchorPhysX = std::clamp(static_cast<double>(pt.x) + pinDragOffsetX,
                                   static_cast<double>(monRect.left), static_cast<double>(monRect.right));
        pinAnchorPhysY = std::clamp(static_cast<double>(pt.y) + pinDragOffsetY,
                                   static_cast<double>(monRect.top), static_cast<double>(monRect.bottom));
        double dipX = (pinAnchorPhysX - monRect.left) / dpiScale;
        double dipY = (pinAnchorPhysY - monRect.top) / dpiScale;
        if (ctrl) controllerPointerMove(dipX, dipY, now);
        lastMoveMs = now;
        inLowPowerTier.store(false, std::memory_order_relaxed);
        wakeSignaled.store(false, std::memory_order_relaxed);
    }

    void endPinDrag(POINT pt, double now) {
        if (!pinDragging) return;
        movePinDrag(pt, now);
        pinDragging = false;
        if (ctrl) {
            double dipX = (pinAnchorPhysX - monRect.left) / dpiScale;
            double dipY = (pinAnchorPhysY - monRect.top) / dpiScale;
            controllerPointerMove(dipX, dipY, now);
        }
        lastMoveMs = now;
    }

    void togglePin(double now) {
        if (!pinned) {
            pinned = true;
            pinMoveWakeMuted.store(true, std::memory_order_relaxed);
            pinDragging = false;
            pinWaitRelease = leftButtonDown();
            cancelYarnImmediately();
            hasOrigin = false;
            dragOriginIsFileArea = dragOriginIsResizeBorder = suppressYarnThisDrag = false;
            if (hasLastCatAnchor) {
                pinAnchorPhysX = lastCatAnchorPhysX;
                pinAnchorPhysY = lastCatAnchorPhysY;
                hasPinAnchor = true;
            } else {
                hasPinAnchor = false;
            }
            if (!suspended && ctrl && hasPinAnchor) {
                double dipX = (pinAnchorPhysX - monRect.left) / dpiScale;
                double dipY = (pinAnchorPhysY - monRect.top) / dpiScale;
                controllerPointerMove(dipX, dipY, now);
                lastMoveMs = now;
            }
            mouseRing.clear();
            inLowPowerTier.store(false, std::memory_order_relaxed);
            wakeSignaled.store(false, std::memory_order_relaxed);
        } else {
            pinned = false;
            pinMoveWakeMuted.store(false, std::memory_order_relaxed);
            pinDragging = false;
            pinWaitRelease = false;
            hasPinAnchor = false;
            hasOrigin = false;
            dragOriginIsFileArea = dragOriginIsResizeBorder = suppressYarnThisDrag = false;
            mouseRing.clear();
            if (!suspended) {
                POINT pt{};
                GetCursorPos(&pt);
                hasPrevPt = false;
                lastMoveMs = now;
                pollPointer(pt, now);
                inLowPowerTier.store(false, std::memory_order_relaxed);
                wakeSignaled.store(false, std::memory_order_relaxed);
            }
        }
        savePrefs();
    }

    void hideTimeBubble() {
        if (timeTipWin.hwnd()) timeTipWin.hide(false);
        timeBubbleHeld = false;
        timeBubbleHideAt = 0.0;
        timeBubbleText_.clear();
    }

    void finishTimePress(double now) {
        timePressCandidate = false;
        if (timeBubbleHeld) {
            timeBubbleHeld = false;
            timeBubbleHideAt = now + kTimeBubbleLingerMs;
        }
    }

    void beginTimePressCandidate(POINT pt, double now) {
        if (timeTipWin.visible()) hideTimeBubble();
        timePressCandidate = true;
        timePressOrigin = pt;
        timePressDownMs = now;
    }

    void updateTimeBubbleExpiry(double now) {
        if (timeTipWin.visible() && !timeBubbleHeld && timeBubbleHideAt > 0.0 && now >= timeBubbleHideAt)
            hideTimeBubble();
    }

    bool drawTimeBubble(const std::wstring& text) {
        if (!timeTipWin.hwnd() || !catWin.visible() || text.empty()) return false;
        const double s = std::max(0.5, dpiScale);
        int fontPx = std::max(12, static_cast<int>(std::lround(15.0 * s)));
        HFONT font = CreateFontW(-fontPx, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        if (!font) return false;
        HDC screen = GetDC(nullptr);
        if (!screen) { DeleteObject(font); return false; }
        HDC measure = CreateCompatibleDC(screen);
        if (!measure) { ReleaseDC(nullptr, screen); DeleteObject(font); return false; }
        HGDIOBJ oldMeasureFont = SelectObject(measure, font);
        SIZE sz{};
        GetTextExtentPoint32W(measure, text.c_str(), static_cast<int>(text.size()), &sz);
        TEXTMETRICW tm{};
        GetTextMetricsW(measure, &tm);

        int padX = std::max(10, static_cast<int>(std::lround(14.0 * s)));
        int padY = std::max(5, static_cast<int>(std::lround(6.0 * s)));
        int W = std::max(54, static_cast<int>(sz.cx) + padX * 2);
        int H = std::max(26, std::max(static_cast<int>(tm.tmHeight), static_cast<int>(sz.cy)) + padY * 2);

        // Float the pill over the empty space above the cat's highest opaque pixel.
        RECT wr{};
        if (!GetWindowRect(catWin.hwnd(), &wr)) {
            SelectObject(measure, oldMeasureFont);
            DeleteDC(measure);
            ReleaseDC(nullptr, screen);
            DeleteObject(font);
            return false;
        }
        int topRow = 0;
        const int ww = catWin.width(), hh = catWin.height();
        const uint32_t* cp = catWin.bits();
        bool any = false;
        if (cp) {
            for (; topRow < hh && !any; ++topRow) {
                for (int x = 0; x < ww; ++x) {
                    if ((cp[static_cast<size_t>(topRow) * ww + x] >> 24) > 96) { any = true; break; }
                }
            }
            if (any) --topRow;
            else topRow = hh / 5;
        }
        int gap = std::max(2, static_cast<int>(std::lround(5.0 * s)));
        int x = (wr.left + wr.right) / 2 - W / 2;
        int y = wr.top + topRow - gap - H;
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        HMONITOR mon = MonitorFromWindow(catWin.hwnd(), MONITOR_DEFAULTTONEAREST);
        if (mon && GetMonitorInfoW(mon, &mi)) {
            int minLeft = static_cast<int>(mi.rcMonitor.left) + 2;
            int maxLeft = static_cast<int>(mi.rcMonitor.right) - 2 - W;
            x = std::clamp(x, minLeft, std::max(minLeft, maxLeft));
            int topMin = static_cast<int>(mi.rcMonitor.top) + 2;
            if (y < topMin) y = topMin;
            int topMax = static_cast<int>(mi.rcMonitor.bottom) - 2 - H;
            if (y + H > static_cast<int>(mi.rcMonitor.bottom) - 2)
                y = std::max(topMin, topMax);
        }

        timeTipWin.hide(false); // never capture our own previous tooltip
        std::vector<uint32_t> blurred = captureBlurredBackdrop(
            x, y, W, H, std::max(4, static_cast<int>(std::lround(9.0 * s))));
        if (blurred.empty()) blurred.assign(static_cast<size_t>(W) * H, 0x00808080u);

        double lumSum = 0.0;
        for (uint32_t p : blurred) {
            int b = p & 0xFF, g = (p >> 8) & 0xFF, r = (p >> 16) & 0xFF;
            lumSum += 0.2126 * r + 0.7152 * g + 0.0722 * b;
        }
        bool lightGlass = (lumSum / std::max<size_t>(1, blurred.size())) > 142.0;

        timeTipWin.ensureSize(W, H);
        uint32_t* dst = timeTipWin.bits();
        if (!dst || timeTipWin.width() != W || timeTipWin.height() != H) {
            SelectObject(measure, oldMeasureFont);
            DeleteDC(measure);
            ReleaseDC(nullptr, screen);
            DeleteObject(font);
            return false;
        }

        const double tintR = lightGlass ? 246.0 : 26.0;
        const double tintG = lightGlass ? 249.0 : 30.0;
        const double tintB = lightGlass ? 253.0 : 40.0;
        const int textR = lightGlass ? 25 : 247;
        const int textG = lightGlass ? 29 : 249;
        const int textB = lightGlass ? 37 : 253;
        const double glassAlpha = lightGlass ? 214.0 : 202.0;
        const double radius = std::min(H * 0.5 - 0.5, std::max(4.0, 12.0 * s));
        const double borderW = std::max(1.0, 1.2 * s);

        for (int yy = 0; yy < H; ++yy) {
            for (int xx = 0; xx < W; ++xx) {
                const double px = xx + 0.5, py = yy + 0.5;
                const double qx = std::fabs(px - W * 0.5) - (W * 0.5 - radius);
                const double qy = std::fabs(py - H * 0.5) - (H * 0.5 - radius);
                const double outside = std::hypot(std::max(qx, 0.0), std::max(qy, 0.0));
                const double inside = std::min(std::max(qx, qy), 0.0);
                const double d = outside + inside - radius;
                const double cov = std::clamp(0.5 - d, 0.0, 1.0);
                if (cov <= 0.0) { dst[static_cast<size_t>(yy) * W + xx] = 0; continue; }
                uint32_t blur = blurred[static_cast<size_t>(yy) * W + xx];
                double r = (blur >> 16 & 0xFF) * 0.38 + tintR * 0.62;
                double g = (blur >> 8 & 0xFF) * 0.38 + tintG * 0.62;
                double b = (blur & 0xFF) * 0.38 + tintB * 0.62;
                if (d > -borderW) {
                    double edge = std::clamp(1.0 - (-d) / borderW, 0.0, 1.0) * 0.42;
                    r = r * (1.0 - edge) + 255.0 * edge;
                    g = g * (1.0 - edge) + 255.0 * edge;
                    b = b * (1.0 - edge) + 255.0 * edge;
                }
                int a = static_cast<int>(std::lround(glassAlpha * cov));
                dst[static_cast<size_t>(yy) * W + xx] =
                    (static_cast<uint32_t>(a) << 24) |
                    (static_cast<uint32_t>(std::lround(r * a / 255.0)) << 16) |
                    (static_cast<uint32_t>(std::lround(g * a / 255.0)) << 8) |
                    static_cast<uint32_t>(std::lround(b * a / 255.0));
            }
        }

        // Draw the time string as a coverage mask, then alpha-composite it over
        // the rounded glass (source-over, premultiplied BGRA).
        HDC textDc = CreateCompatibleDC(screen);
        BITMAPINFO tbi{};
        tbi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        tbi.bmiHeader.biWidth = W;
        tbi.bmiHeader.biHeight = -H;
        tbi.bmiHeader.biPlanes = 1;
        tbi.bmiHeader.biBitCount = 32;
        tbi.bmiHeader.biCompression = BI_RGB;
        void* textBits = nullptr;
        HBITMAP textBmp = textDc ? CreateDIBSection(screen, &tbi, DIB_RGB_COLORS, &textBits, nullptr, 0) : nullptr;
        if (textDc && textBmp && textBits) {
            HGDIOBJ oldBmp = SelectObject(textDc, textBmp);
            HGDIOBJ oldFont = SelectObject(textDc, font);
            std::memset(textBits, 0, static_cast<size_t>(W) * H * 4);
            SetBkMode(textDc, TRANSPARENT);
            SetTextColor(textDc, RGB(255, 255, 255));
            RECT tr{0, 0, W, H};
            DrawTextW(textDc, text.c_str(), static_cast<int>(text.size()), &tr,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            const uint32_t* mask = static_cast<const uint32_t*>(textBits);
            for (int i = 0; i < W * H; ++i) {
                uint32_t mp = mask[i];
                int cov = std::max({static_cast<int>(mp & 0xFF), static_cast<int>((mp >> 8) & 0xFF),
                                    static_cast<int>((mp >> 16) & 0xFF)});
                if (cov <= 0) continue;
                uint32_t bg = dst[i];
                int bgA = (bg >> 24) & 0xFF, bgR = (bg >> 16) & 0xFF, bgG = (bg >> 8) & 0xFF, bgB = bg & 0xFF;
                int a = cov + bgA * (255 - cov) / 255;
                int r = (textR * cov + bgR * (255 - cov)) / 255;
                int g = (textG * cov + bgG * (255 - cov)) / 255;
                int b = (textB * cov + bgB * (255 - cov)) / 255;
                dst[i] = (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(r) << 16) |
                         (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
            }
            SelectObject(textDc, oldFont);
            SelectObject(textDc, oldBmp);
        }
        if (textBmp) DeleteObject(textBmp);
        if (textDc) DeleteDC(textDc);
        SelectObject(measure, oldMeasureFont);
        DeleteDC(measure);
        ReleaseDC(nullptr, screen);
        DeleteObject(font);

        bool ok = timeTipWin.present(x, y, 255);
        if (!ok) timeTipWin.hide(false);
        return ok;
    }

    bool showTimeBubble(double now, const std::wstring* overrideText = nullptr) {
        std::wstring text = overrideText ? *overrideText : L"0H0Min";
        if (!drawTimeBubble(text)) return false;
        timeBubbleText_ = text;
        timeBubbleHeld = true;
        timeBubbleHideAt = 0.0;
        (void)now;
        return true;
    }

    void pollPointer(POINT pt, double now) {
        updateTimeBubbleExpiry(now);
        if (hideCat) {
            // Keep the custom cursor responsive while the cat itself is hidden,
            // but do not start any cat, yarn or pin interaction.
            timePressCandidate = false;
            hasOrigin = false;
            dragOriginIsFileArea = dragOriginIsResizeBorder = suppressYarnThisDrag = false;
            bool moved = !hasPrevPt || prevPt.x != pt.x || prevPt.y != pt.y;
            if (moved) {
                hasPrevPt = true;
                prevPt = pt;
                lastMoveMs = now;
                if (!(pinned && hasPinAnchor)) updateMonitorFor(pt);
            }
            double dipX = (pt.x - monRect.left) / dpiScale;
            double dipY = (pt.y - monRect.top) / dpiScale;
            if (pinned && hasPinAnchor) {
                dipX = (pinAnchorPhysX - monRect.left) / dpiScale;
                dipY = (pinAnchorPhysY - monRect.top) / dpiScale;
            }
            ensureController(dipX, dipY, now);
            if (ctrl) {
                ctrl->setScale(sizeVal / 100.0);
                controllerPointerMove(dipX, dipY, now);
            }
            return;
        }
        if (pinned && hasPinAnchor) {
            if (!ctrl) {
                double dipX = (pinAnchorPhysX - monRect.left) / dpiScale;
                double dipY = (pinAnchorPhysY - monRect.top) / dpiScale;
                ensureController(dipX, dipY, now);
                if (ctrl) {
                    ctrl->setScale(sizeVal / 100.0);
                    controllerPointerMove(dipX, dipY, now);
                }
            }
            bool leftDown = leftButtonDown();
            if (pinWaitRelease) {
                if (!leftDown) pinWaitRelease = false;
            } else if (!pinDragging) {
                if (timeBubbleHeld) {
                    if (!leftDown) finishTimePress(now);
                } else if (timePressCandidate) {
                    long long dx = pt.x - timePressOrigin.x;
                    long long dy = pt.y - timePressOrigin.y;
                    if (dx * dx + dy * dy >= 9) {
                        // Moved before the long-press threshold: this is the
                        // usual drag-to-reposition gesture.
                        timePressCandidate = false;
                        beginPinDrag(timePressOrigin, now);
                        if (pinDragging) movePinDrag(pt, now);
                    } else if (longPressTime && now - timePressDownMs >= kLongPressMs) {
                        timePressCandidate = false;
                        timeBubbleHeld = false;
                        if (showTimeBubble(now)) {
                            hasOrigin = false;
                            dragOriginIsFileArea = dragOriginIsResizeBorder = suppressYarnThisDrag = false;
                        }
                    }
                } else if (leftDown && pointOnCat(pt)) {
                    // Polling fallback if the hook message was unavailable.
                    beginTimePressCandidate(pt, now);
                }
            }
            if (pinDragging) {
                if (!leftDown) endPinDrag(pt, now);
                else movePinDrag(pt, now);
            }
            return;
        }
        if (timeBubbleHeld) {
            if (!leftButtonDown()) finishTimePress(now);
            return;
        }
        if (timePressCandidate) {
            if (!leftButtonDown()) {
                finishTimePress(now);
            } else {
                long long dx = pt.x - timePressOrigin.x;
                long long dy = pt.y - timePressOrigin.y;
                if (dx * dx + dy * dy >= 9) {
                    // Moved before the long-press threshold: let the normal yarn /
                    // desktop interaction logic below handle the gesture.
                    timePressCandidate = false;
                } else if (longPressTime && now - timePressDownMs >= kLongPressMs) {
                    timePressCandidate = false;
                    if (showTimeBubble(now)) {
                        hasOrigin = false;
                        dragOriginIsFileArea = dragOriginIsResizeBorder = suppressYarnThisDrag = false;
                        return;
                    }
                }
            }
        }
        if (hasOrigin) {
            if (!leftButtonDown()) {
                releaseBallFromInput(pt, now);
            } else if (dragging) {
                if (isWindowMoveSizeActive()) {
                    // Window resize/move started: hide yarn, keep directional cursor visible & brace paws onto border!
                    suppressYarnThisDrag = true;
                    switchYarnToResizeTug();
                } else if (yarnMode == YarnMode::HideOnFileDrag && isActiveFileDrag()) {
                    // If an OS file drag starts slightly after yarn appeared, seamlessly switch to cursor-visible file push
                    suppressYarnThisDrag = true;
                    switchYarnToFilePush();
                }
            } else if (!fileDragging && !resizeDragging && !suppressYarnThisDrag) {
                long long dx = pt.x - dragOrigin.x;
                long long dy = pt.y - dragOrigin.y;
                long long distSq = dx * dx + dy * dy;
                bool activeResize = dragOriginIsResizeBorder || isWindowMoveSizeActive();
                bool activeDrag = (!activeResize && yarnMode == YarnMode::HideOnFileDrag) ? isActiveFileDrag() : false;
                if (activeResize && distSq >= 4) {
                    // Grabbing a window border/titlebar: never show yarn, never hide resize arrows, play tug animation!
                    suppressYarnThisDrag = true;
                    updateMonitorFor(pt);
                    double dipX = (pt.x - monRect.left) / dpiScale;
                    double dipY = (pt.y - monRect.top) / dpiScale;
                    ensureController(dipX, dipY, now);
                    controllerPointerMove(dipX, dipY, now);
                    beginResizeTug();
                } else if (activeDrag) {
                    // Real OS file drag confirmed: hide yarn with zero flash & enter Stretch push pose
                    suppressYarnThisDrag = true;
                    updateMonitorFor(pt);
                    double dipX = (pt.x - monRect.left) / dpiScale;
                    double dipY = (pt.y - monRect.top) / dpiScale;
                    ensureController(dipX, dipY, now);
                    controllerPointerMove(dipX, dipY, now);
                    beginFilePush();
                } else if (distSq >= 9) {
                    if (shouldSuppressYarnDrag(false)) {
                        // Disabled mode: any drag (sliders/windows/files) plays Stretch push pose without yarn
                        suppressYarnThisDrag = true;
                        updateMonitorFor(pt);
                        double dipX = (pt.x - monRect.left) / dpiScale;
                        double dipY = (pt.y - monRect.top) / dpiScale;
                        ensureController(dipX, dipY, now);
                        controllerPointerMove(dipX, dipY, now);
                        beginFilePush();
                    } else {
                        // Inside Desktop/Explorer, wait briefly past the OS drag threshold (~10px or 90ms)
                        // so real icon drags trigger SysDragImage/OLE before showing yarn, while blank-area drags show yarn!
                        int waitPx = std::max({GetSystemMetrics(SM_CXDRAG), GetSystemMetrics(SM_CYDRAG), 4}) + 6;
                        bool pastFileAreaGrace = !dragOriginIsFileArea ||
                                                 distSq >= static_cast<long long>(waitPx) * waitPx ||
                                                 (now - dragDownMs >= 90.0);
                        if (pastFileAreaGrace) {
                            dragging = true;
                            if (drawn) applyCursor(true, true);
                            updateMonitorFor(pt);
                            double dipX = (pt.x - monRect.left) / dpiScale;
                            double dipY = (pt.y - monRect.top) / dpiScale;
                            ensureController(dipX, dipY, now);
                            controllerPointerMove(dipX, dipY, now);
                            beginYarn(dipX, dipY);
                        }
                    }
                }
            }
        }
        if (!hasPrevPt || prevPt.x != pt.x || prevPt.y != pt.y) {
            hasPrevPt = true;
            prevPt = pt;
            lastMoveMs = now;
            updateMonitorFor(pt);
            double dipX = (pt.x - monRect.left) / dpiScale;
            double dipY = (pt.y - monRect.top) / dpiScale;
            ensureController(dipX, dipY, now);
            ctrl->setScale(sizeVal / 100.0);
            controllerPointerMove(dipX, dipY, now);
        }
    }

    void renderFrame(double now) {
        updateTimeBubbleExpiry(now);
        if (suspended || closing || !ctrl) return;
        if (fpsStartMs == 0.0) fpsStartMs = now;
        if (now > fpsStartMs + 500.0) {
            fpsFrames++;
            fpsWorstMs = std::max(fpsWorstMs, now - lastTickMs);
            if (now > fpsStartMs + 3500.0) {
                double fps = 1000.0 * fpsFrames / (now - fpsStartMs - 500.0);
                wchar_t tip[128];
                swprintf_s(tip, L"猫猫光标 · fps %.1f worstMs %.1f", fps, fpsWorstMs);
                updateTrayTip(tip);
                fpsStartMs = now;
                fpsFrames = 0;
                fpsWorstMs = 0.0;
            }
        }

        double frameStartMs = nowMs();

        double dt = std::clamp((now - lastTickMs) / 1000.0, 0.001, 0.05);
        lastTickMs = now;

        ctrl->setScale(sizeVal / 100.0);
        const auto& p = ctrl->update(dt, now);
        if (pinned) {
            POINT pt{};
            if (GetCursorPos(&pt)) {
                updateWandBend((pt.x - monRect.left) / dpiScale,
                               (pt.y - monRect.top) / dpiScale, dt, now);
            }
        } else {
            updateWandBend(p.hotX, p.hotY, dt, now);
        }

        if (hideCat) {
            // Keep the custom cursor and controller alive, but show no cat or
            // play-object windows and skip all drawing while hidden.
            catWin.hide(true);
            yarnWin.hide(true);
            sharedScratch.release();
            yarnActive = false;
            yarnHeld = false;
            yarnZState = 0;
            if (!drawn) {
                drawn = true;
                if (!selfTest && !suspended && activeEvent &&
                    WaitForSingleObject(activeEvent, 0) != WAIT_OBJECT_0) {
                    applyCursor(false, true);
                }
            }
            double renderElapsed = nowMs() - frameStartMs;
            if (renderElapsed >= 0.0 && renderElapsed < 100.0) {
                avgRenderMs = avgRenderMs * 0.9 + renderElapsed * 0.1;
            }
            return;
        }

        if (musicNodEnabled) musicNod.update(now);

        // In fixed-cat mode the cat is painted at the stored screen anchor while
        // its controller still animates rest poses. Unpinned uses the normal
        // cursor-following position from the controller.
        double drawX = p.x, drawY = p.y;
        if (pinned) {
            if (!hasPinAnchor) {
                pinAnchorPhysX = static_cast<double>(monRect.left) + p.x * dpiScale;
                pinAnchorPhysY = static_cast<double>(monRect.top) + p.y * dpiScale;
                hasPinAnchor = true;
            }
            drawX = (pinAnchorPhysX - monRect.left) / dpiScale;
            drawY = (pinAnchorPhysY - monRect.top) / dpiScale;
        }
        // Compute subpixel-exact physical top-left of the size-adaptive DIP cat window
        SpriteBox box = spriteBoxForSize(sizeVal);
        double idealX = std::round(drawX) - box.anchorX;
        double idealY = std::round(drawY) - box.anchorY;
        int physX = monRect.left + static_cast<int>(std::lround(idealX * dpiScale));
        int physY = monRect.top + static_cast<int>(std::lround(idealY * dpiScale));
        double winDipX = (physX - monRect.left) / dpiScale;
        double winDipY = (physY - monRect.top) / dpiScale;

        auto& ctx = catWin.canvas();
        ctx.resetState();
        ctx.clear();
        ctx.save();
        ctx.scale(dpiScale, dpiScale);
        ctx.translate(-winDipX, -winDipY);
        cat::CatRig::DrawOpts opts;
        opts.x = drawX;
        opts.y = drawY;
        opts.scale = p.scale;
        opts.coat = coat;
        opts.hasView = true;
        opts.view[0] = 0.0; opts.view[1] = 0.0; opts.view[2] = viewW; opts.view[3] = viewH;
        cat::CatPose drawPose = p.pose;
        double nodAmount = (musicNodEnabled ? musicNod.nodAmount() : 0.0);
        if (nodAmount > 0.0001) {
            // A quick, springy forward bow; the existing animation stays in
            // place underneath and this only overlays the head.
            drawPose.head.pitch += 0.29 * nodAmount;
            drawPose.head.y -= 1.8 * nodAmount;
            drawPose.head.x += 0.6 * nodAmount;
            drawPose.earL.pitch += 0.05 * nodAmount;
            drawPose.earR.pitch += 0.05 * nodAmount;
        }
        rig.draw(ctx, drawPose, opts);
        ctx.restore();

        int layerAlpha = static_cast<int>(std::lround(std::clamp(catOpacity, 10, 100) * 2.55));
        catWin.present(physX, physY, static_cast<uint8_t>(layerAlpha));
        lastCatAnchorPhysX = static_cast<double>(monRect.left) + drawX * dpiScale;
        lastCatAnchorPhysY = static_cast<double>(monRect.top) + drawY * dpiScale;
        hasLastCatAnchor = true;

        if (fileDragging && !filePushGrabbed) {
            filePushGrabbed = ctrl->grab(0.0, 0.0);
        }
        if (resizeDragging && !resizeTugGrabbed) {
            resizeTugGrabbed = ctrl->setResizeTug(true);
        }

        // Yarn ball window (only allocated & shown while dragging or fading out)
        if (yarnActive) {
            if (yarnHeld) {
                if (!yarnGrabbed) yarnGrabbed = ctrl->grab(yarn.r * 1.45 / p.scale, yarn.r * cat::YarnBall::CE);
                yarnGripTime += dt;
                double g = p.grip.valid ? p.grip.g : 0.0;
                double angle = p.pose.root.yaw;
                double hx = p.hotX, hy = p.hotY + yarn.r * cat::YarnBall::CE;
                double gx = p.grip.valid ? p.grip.x : 0.0;
                double gy = p.grip.valid ? p.grip.y : 0.0;
                double tx = hx + g * (gx + std::sin(angle) * yarn.r * 0.85 - hx);
                double ty = hy + g * (gy + std::cos(angle) * yarn.r * 0.85 * cat::YarnBall::SE - hy);
                double blend = std::max(1.0 - std::exp(-dt / 0.035), std::min(1.0, yarnGripTime / 0.3));
                yarn.carry(yarn.x + (tx - yarn.x) * blend,
                           yarn.z + (ty / cat::YarnBall::SE - yarn.z) * blend, dt);
            } else if (now - yarnReleasedMs >= 900.0) {
                yarnActive = false;
                yarnZState = 0;
                yarnWin.hide(true); // free DIB & scratch buffers to save RAM when not dragging!
            }
            if (yarnActive) {
                yarn.step(dt, yarnHeld);
                double yarnGroundY = yarn.z * cat::YarnBall::SE;
                double halfY = box.yarnDip * 0.5;
                double yIdealX = std::round(yarn.x) - halfY;
                double yIdealY = std::round(yarnGroundY) - halfY;
                int yPhysX = monRect.left + static_cast<int>(std::lround(yIdealX * dpiScale));
                int yPhysY = monRect.top + static_cast<int>(std::lround(yIdealY * dpiScale));
                double yDipX = (yPhysX - monRect.left) / dpiScale;
                double yDipY = (yPhysY - monRect.top) / dpiScale;

                auto& yctx = yarnWin.canvas();
                yctx.resetState();
                yctx.clear();
                yctx.save();
                yctx.scale(dpiScale, dpiScale);
                yctx.translate(-yDipX, -yDipY);
                yarn.draw(yctx);
                yctx.restore();

                bool wasVisible = yarnWin.visible();
                double op = yarnHeld ? 1.0 : std::clamp((900.0 - (now - yarnReleasedMs)) / 500.0, 0.0, 1.0);
                yarnWin.present(yPhysX, yPhysY, static_cast<uint8_t>(std::lround(op * 255.0)));

                // 3D depth-sorted Z-order between cat and yarn ball (with +/-2.5 DIP hysteresis):
                // Cat stays in front when pushing upward/sideways; yarn moves in front only when truly below/ahead of cat.
                double splitY = p.y + yarn.r * 0.35;
                bool wantYarnInFront = (yarnZState == 2) ? (yarnGroundY > splitY - 2.5)
                                                         : (yarnGroundY > splitY + 2.5);
                syncYarnZOrder(wantYarnInFront, !wasVisible);
            }
        }

        // Periodically reaffirm topmost Z-order only if another topmost window actually covers us
        if (now - lastTopmostMs > 2500.0 && !timeTipWin.visible()) {
            lastTopmostMs = now;
            if (yarnActive && yarnWin.visible()) {
                LayeredSprite& frontWin = (yarnZState == 2) ? yarnWin : catWin;
                LayeredSprite& backWin  = (yarnZState == 2) ? catWin  : yarnWin;
                if (frontWin.isCoveredByOtherTopmost(backWin.hwnd())) {
                    SetWindowPos(frontWin.hwnd(), HWND_TOPMOST, 0, 0, 0, 0,
                                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
                    backWin.placeBehind(frontWin.hwnd());
                }
            } else {
                catWin.ensureTopmost(nullptr);
            }
        }

        if (!drawn) {
            drawn = true;
            if (!selfTest && !suspended && activeEvent && WaitForSingleObject(activeEvent, 0) != WAIT_OBJECT_0) {
                applyCursor(false, true);
            }
        }

        double renderElapsed = nowMs() - frameStartMs;
        if (renderElapsed >= 0.0 && renderElapsed < 100.0) {
            avgRenderMs = avgRenderMs * 0.9 + renderElapsed * 0.1;
        }
        // A desktop pet can stay in a calm pose for hours. Periodically return
        // its idle pages to Windows instead of holding peak animation buffers
        // in the working set forever.
        if (!selfTest && ctrl && ctrl->motionTier() == 2 && now - lastMoveMs > 3000.0) {
            if (lastIdleTrimMs == 0.0) lastIdleTrimMs = now;
            else if (now - lastIdleTrimMs > 30000.0) {
                lastIdleTrimMs = now;
                SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
            }
        } else {
            lastIdleTrimMs = 0.0;
        }
    }

    bool installMouseHook();
    void uninstallMouseHook();

    void syncActiveState() {
        if (selfTest || closing) return;
        bool wantSuspend = userPaused || (autoPauseFullscreen && autoPaused);
        if (wantSuspend == suspended) {
            if (suspended) {
                updateTrayTip(userPaused ? L"猫猫光标 · 已暂停" : L"猫猫光标 · 全屏自动静默中");
            }
            return;
        }
        suspended = wantSuspend;
        dragging = false;
        fileDragging = false;
        filePushGrabbed = false;
        resizeDragging = false;
        resizeTugGrabbed = false;
        hasOrigin = hasPrevPt = false;
        dragOriginIsFileArea = dragOriginIsResizeBorder = suppressYarnThisDrag = false;
        pinDragging = false;
        pinWaitRelease = false;
        timePressCandidate = false;
        hideTimeBubble();
        inLowPowerTier.store(false, std::memory_order_relaxed);
        wakeSignaled.store(false, std::memory_order_relaxed);
        yarnHeld = false;
        yarnActive = false;
        yarnZState = 0;
        yarnWin.hide(true);
        wandBx = wandBy = wandBvx = wandBvy = wandSmVx = wandSmVy = 0.0;
        wandQx = wandQy = 0;
        wandInited = false;
        if (suspended) {
            if (waitTimer) CancelWaitableTimer(waitTimer);
            uninstallMouseHook();
            restoreCursor();
            musicNod.suspend();
            ctrl.reset();
            catWin.hide(true);
            sharedScratch.release();
            updateTrayTip(userPaused ? L"猫猫光标 · 已暂停" : L"猫猫光标 · 全屏自动静默中");
        } else {
            installMouseHook();
            updateSpriteSizes();
            POINT pt{};
            GetCursorPos(&pt);
            double now = nowMs();
            pollPointer(pt, now);
            renderFrame(now);
            if (drawn && (!activeEvent || WaitForSingleObject(activeEvent, 0) != WAIT_OBJECT_0)) {
                applyCursor(false, true);
            }
            updateTrayTip(L"猫猫光标");
            armNextTimer(now);
        }
    }

    void togglePause() {
        if (selfTest) return;
        userPaused = !userPaused;
        syncActiveState();
    }

    // Hide/show only the cat sprite. Unlike "pause and restore system pointer",
    // this leaves the custom cursor, tray UI, taskbar text and records running.
    void toggleHideCat() {
        if (selfTest) return;
        hideCat = !hideCat;
        if (hideCat) {
            timePressCandidate = false;
            hideTimeBubble();
            hasOrigin = false;
            dragOriginIsFileArea = dragOriginIsResizeBorder = suppressYarnThisDrag = false;
            pinDragging = false;
            pinWaitRelease = false;
            cancelYarnImmediately();
            mouseRing.clear();
            musicNod.suspend();
            catWin.hide(true);
            yarnWin.hide(true);
            sharedScratch.release();
        } else {
            updateSpriteSizes();
        }
        savePrefs();
    }

    void refreshTaskbarText() {
        if (taskbarTextReady) taskbarText.update(!autoPaused);
    }

    void changeCoat(cat::CatCoat next) {
        if (next == coat) return;
        coat = next;
        savePrefs();
        refreshTaskbarText();
    }

    void checkFullscreen() {
        if (selfTest || closing) return;
        bool fs = autoPauseFullscreen ? isFullscreenOrGameActive() : false;
        if (fs != autoPaused) {
            autoPaused = fs;
            syncActiveState();
        }
    }

    void armNextTimer(double now) {
        if (!waitTimer || suspended || closing) return;
        if (hideCat) {
            // Nothing is drawn while the cat is hidden. Stop periodic animation
            // ticks; the low-level mouse hook wakes us only when the custom
            // cursor needs a position refresh.
            lastTargetHz_ = 0;
            inLowPowerTier.store(true, std::memory_order_relaxed);
            wakeSignaled.store(false, std::memory_order_relaxed);
            CancelWaitableTimer(waitTimer);
            return;
        }
        bool musicBoost = musicNodEnabled && musicNod.isReacting();
        int tier = (ctrl && !yarnActive && !isWandSettling() && !musicBoost &&
                    (now - lastMoveMs > 350.0)) ? ctrl->motionTier() : 0;
        int monitorCap = std::clamp(monHz, 60, 120);
        // Keep CPU headroom on slower laptops/iGPUs so rendering never saturates
        // a core. In auto mode a high-refresh display is capped at 100 Hz.
        int autoCap = std::min(monitorCap, 100);
        int budgetHz = std::clamp(static_cast<int>(260.0 / std::max(avgRenderMs, 1.0)), 15, autoCap);
        int activeHz = (fpsCap > 0) ? fpsCap : budgetHz;
        int targetHz = (tier == 2) ? std::min(15, activeHz)
                     : (tier == 1) ? std::min(30, activeHz)
                                   : activeHz;
        lastTargetHz_ = targetHz;
        bool lowPower = (targetHz < activeHz);
        inLowPowerTier.store(lowPower, std::memory_order_relaxed);
        if (!lowPower) wakeSignaled.store(false, std::memory_order_relaxed);
        LARGE_INTEGER due{};
        due.QuadPart = -static_cast<LONGLONG>(10000000.0 / targetHz);
        SetWaitableTimer(waitTimer, &due, 0, nullptr, nullptr, FALSE);
    }
};

// Dedicated lightweight WH_MOUSE_LL thread: never shares the render thread, so mouse input never stutters.
struct HookThreadInit {
    App* app = nullptr;
    HANDLE readyEvent = nullptr;
    bool ok = false;
};

LRESULT CALLBACK mouseHookProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code >= 0 && g_app && g_app->hookActive.load(std::memory_order_acquire)) {
        if (wParam == WM_MOUSEMOVE) {
            if (!g_app->pinMoveWakeMuted.load(std::memory_order_relaxed) &&
                g_app->inLowPowerTier.load(std::memory_order_relaxed)) {
                if (!g_app->wakeSignaled.exchange(true, std::memory_order_acq_rel)) {
                    PostMessageW(g_app->msgHwnd, WM_APP_WAKE, 0, 0);
                }
            }
        } else {
            const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
            int delta = static_cast<short>(HIWORD(ms->mouseData));
            g_app->mouseRing.push({static_cast<UINT>(wParam), ms->pt, delta});
            PostMessageW(g_app->msgHwnd, WM_APP_MOUSE, 0, 0);
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

DWORD WINAPI mouseHookThreadProc(LPVOID param) {
    auto* init = static_cast<HookThreadInit*>(param);
    App* app = init->app;
    HANDLE readyEv = init->readyEvent;

    // Ensure message queue exists before signaling ready
    MSG msg{};
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

    HHOOK hk = SetWindowsHookExW(WH_MOUSE_LL, mouseHookProc, app->hInst, 0);
    init->ok = (hk != nullptr);
    SetEvent(readyEv);
    if (!hk) return 1;

    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        // Message pump only services WH_MOUSE_LL and WM_QUIT
    }
    UnhookWindowsHookEx(hk);
    return 0;
}

bool App::installMouseHook() {
    if (hookThread) return true;
    HANDLE readyEv = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!readyEv) return false;

    HookThreadInit init{this, readyEv, false};
    hookActive.store(true, std::memory_order_release);
    hookThread = CreateThread(nullptr, 0, mouseHookThreadProc, &init, 0, &hookThreadId);
    if (!hookThread) {
        hookActive.store(false, std::memory_order_release);
        CloseHandle(readyEv);
        return false;
    }
    DWORD waitRes = WaitForSingleObject(readyEv, 3000);
    CloseHandle(readyEv);
    if (waitRes != WAIT_OBJECT_0 || !init.ok) {
        uninstallMouseHook();
        return false;
    }
    return true;
}

void App::uninstallMouseHook() {
    hookActive.store(false, std::memory_order_release);
    if (hookThread) {
        if (hookThreadId != 0) {
            PostThreadMessageW(hookThreadId, WM_QUIT, 0, 0);
        }
        WaitForSingleObject(hookThread, 2000);
        CloseHandle(hookThread);
        hookThread = nullptr;
        hookThreadId = 0;
    }
}

DWORD WINAPI guardWatcherProc(LPVOID param) {
    auto* app = static_cast<App*>(param);
    if (app && app->guardProc) {
        WaitForSingleObject(app->guardProc, INFINITE);
        if (!app->closing && app->msgHwnd) {
            PostMessageW(app->msgHwnd, WM_APP_GUARD_DEAD, 0, 0);
        }
    }
    return 0;
}

LRESULT CALLBACK spriteWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK msgWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (g_app && msg == g_app->taskbarCreatedMsg && msg != 0) {
        g_app->addTrayIcon();
        return 0;
    }
    switch (msg) {
        case WM_APP_TRAY:
            if (g_app) {
                if (lp == WM_LBUTTONDBLCLK) g_app->togglePause();
                else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) g_app->showTrayMenu();
            }
            return 0;
        case WM_APP_MOUSE:
            if (g_app) g_app->handleMouseEvents(nowMs());
            return 0;
        case WM_APP_WAKE:
            if (g_app && !g_app->suspended && !g_app->closing) {
                g_app->inLowPowerTier.store(false, std::memory_order_relaxed);
                g_app->wakeSignaled.store(false, std::memory_order_relaxed);
                double now = nowMs();
                POINT pt{};
                GetCursorPos(&pt);
                g_app->pollPointer(pt, now);
                g_app->renderFrame(now);
                g_app->armNextTimer(now);
            }
            return 0;
        case WM_APP_GUARD_DEAD:
            if (g_app && !g_app->closing) {
                g_app->restoreCursor();
                DestroyWindow(hwnd);
            }
            return 0;
        case WM_TIMER:
            if (g_app && wp == IDT_FULLSCREEN_CHECK) {
                g_app->checkFullscreen();
                g_app->refreshTaskbarText();
            }
            return 0;
        case WM_COMMAND:
            if (g_app) {
                bool redrawNow = false;
                switch (LOWORD(wp)) {
                    case IDM_COAT_BLACK:  g_app->changeCoat(cat::CatCoat::Black);  redrawNow = true; break;
                    case IDM_COAT_ORANGE: g_app->changeCoat(cat::CatCoat::Orange); redrawNow = true; break;
                    case IDM_COAT_CALICO: g_app->changeCoat(cat::CatCoat::Calico); redrawNow = true; break;
                    case IDM_COAT_RAGDOLL: g_app->changeCoat(cat::CatCoat::Ragdoll); redrawNow = true; break;
                    case IDM_COAT_TABBY:   g_app->changeCoat(cat::CatCoat::Tabby);   redrawNow = true; break;
                    case IDM_COAT_SIAMESE: g_app->changeCoat(cat::CatCoat::Siamese); redrawNow = true; break;
                    case IDM_COAT_ABYSSINIAN: g_app->changeCoat(cat::CatCoat::Abyssinian); redrawNow = true; break;
                    case IDM_COAT_WOLF:   g_app->changeCoat(cat::CatCoat::Wolf);   redrawNow = true; break;
                    case IDM_COAT_LUOXIAOHEI: g_app->changeCoat(cat::CatCoat::LuoXiaohei); redrawNow = true; break;
                    case IDM_COAT_COW:         g_app->changeCoat(cat::CatCoat::Cow);         redrawNow = true; break;
                    case IDM_SIZE_SMALL:  g_app->sizeVal = 55;  g_app->updateSpriteSizes(); g_app->savePrefs(); redrawNow = true; break;
                    case IDM_SIZE_MEDIUM: g_app->sizeVal = 78;  g_app->updateSpriteSizes(); g_app->savePrefs(); redrawNow = true; break;
                    case IDM_SIZE_LARGE:  g_app->sizeVal = 116; g_app->updateSpriteSizes(); g_app->savePrefs(); redrawNow = true; break;
                    case IDM_PIN_CAT:     g_app->togglePin(nowMs()); redrawNow = true; break;
                    case IDM_HIDE_CAT:    g_app->toggleHideCat(); redrawNow = true; break;
                    case IDM_FPS_AUTO:    g_app->fpsCap = 0;    g_app->savePrefs(); break;
                    case IDM_FPS_60:      g_app->fpsCap = 60;   g_app->savePrefs(); break;
                    case IDM_FPS_30:      g_app->fpsCap = 30;   g_app->savePrefs(); break;
                    case IDM_CUR_LEGACY:
                        g_app->cursorStyle = cat::CursorStyle::LegacyPack;
                        g_app->wandBx = g_app->wandBy = g_app->wandBvx = g_app->wandBvy = 0.0;
                        g_app->wandQx = g_app->wandQy = 0;
                        g_app->wandInited = false;
                        g_app->savePrefs();
                        if (!g_app->suspended && g_app->drawn) g_app->applyCursor(g_app->dragging, true);
                        break;
                    case IDM_CUR_CATNIP:
                        g_app->cursorStyle = cat::CursorStyle::CatnipWand;
                        g_app->wandQx = g_app->wandQy = 0;
                        g_app->wandInited = false;
                        g_app->savePrefs();
                        if (!g_app->suspended && g_app->drawn) g_app->applyCursor(g_app->dragging, true);
                        break;
                    case IDM_CUR_CATNIP_STATIC:
                        g_app->cursorStyle = cat::CursorStyle::CatnipWandStatic;
                        g_app->wandBx = g_app->wandBy = g_app->wandBvx = g_app->wandBvy = 0.0;
                        g_app->wandQx = g_app->wandQy = 0;
                        g_app->wandInited = false;
                        g_app->savePrefs();
                        if (!g_app->suspended && g_app->drawn) g_app->applyCursor(g_app->dragging, true);
                        break;
                    case IDM_CUR_LASER_DOT:
                        g_app->cursorStyle = cat::CursorStyle::LaserDot;
                        g_app->wandBx = g_app->wandBy = g_app->wandBvx = g_app->wandBvy = 0.0;
                        g_app->wandQx = g_app->wandQy = 0;
                        g_app->wandInited = false;
                        g_app->savePrefs();
                        if (!g_app->suspended && g_app->drawn) g_app->applyCursor(g_app->dragging, true);
                        break;
                    case IDM_CUR_NATIVE:
                        g_app->cursorStyle = cat::CursorStyle::SystemNative;
                        g_app->savePrefs();
                        g_app->restoreCursor();
                        break;
                    case IDM_YARN_ALWAYS:
                        g_app->yarnMode = YarnMode::Always;
                        g_app->savePrefs();
                        break;
                    case IDM_YARN_HIDE_FILE:
                        g_app->yarnMode = YarnMode::HideOnFileDrag;
                        g_app->savePrefs();
                        break;
                    case IDM_YARN_OFF:
                        g_app->yarnMode = YarnMode::Disabled;
                        g_app->cancelYarnImmediately();
                        g_app->savePrefs();
                        break;
                    case IDM_TASKBAR_TEXT_VISIBLE:
                        if (g_app->taskbarTextReady) {
                            g_app->taskbarText.toggleVisible();
                            g_app->refreshTaskbarText();
                        }
                        break;
                    case IDM_TASKBAR_TEXT_LOCKED:
                        if (g_app->taskbarTextReady) {
                            g_app->taskbarText.toggleLocked();
                            g_app->refreshTaskbarText();
                        }
                        break;
                    case IDM_TASKBAR_TEXT_EDIT:
                        if (g_app->taskbarTextReady) {
                            g_app->taskbarText.editText(hwnd);
                            g_app->refreshTaskbarText();
                        }
                        break;
                    case IDM_TASKBAR_TEXT_FONT:
                        if (g_app->taskbarTextReady) {
                            g_app->taskbarText.chooseFont(hwnd);
                            g_app->refreshTaskbarText();
                        }
                        break;
                    case IDM_TASKBAR_TEXT_BG_ACRYLIC:
                        if (g_app->taskbarTextReady) {
                            g_app->taskbarText.setBackground(TaskbarTextBackground::Acrylic);
                            g_app->refreshTaskbarText();
                        }
                        break;
                    case IDM_TASKBAR_TEXT_BG_FROSTED:
                        if (g_app->taskbarTextReady) {
                            g_app->taskbarText.setBackground(TaskbarTextBackground::Frosted);
                            g_app->refreshTaskbarText();
                        }
                        break;
                    case IDM_TASKBAR_TEXT_BG_SOLID:
                        if (g_app->taskbarTextReady) {
                            g_app->taskbarText.setBackground(TaskbarTextBackground::Solid);
                            g_app->refreshTaskbarText();
                        }
                        break;
                    case IDM_TASKBAR_TEXT_BG_OUTLINE:
                        if (g_app->taskbarTextReady) {
                            g_app->taskbarText.setBackground(TaskbarTextBackground::Outline);
                            g_app->refreshTaskbarText();
                        }
                        break;
                    case IDM_TASKBAR_TEXT_BG_TRANSPARENT:
                        if (g_app->taskbarTextReady) {
                            g_app->taskbarText.setBackground(TaskbarTextBackground::Transparent);
                            g_app->refreshTaskbarText();
                        }
                        break;
                    case IDM_TASKBAR_TEXT_RESET_POS:
                        if (g_app->taskbarTextReady) {
                            g_app->taskbarText.resetPosition();
                            g_app->refreshTaskbarText();
                        }
                        break;
                    case IDM_AUTO_FS:
                        g_app->autoPauseFullscreen = !g_app->autoPauseFullscreen;
                        g_app->savePrefs();
                        g_app->checkFullscreen();
                        g_app->refreshTaskbarText();
                        break;
                    case IDM_HIDE_CAPTURE:
                        g_app->hideFromCapture = !g_app->hideFromCapture;
                        g_app->applyCaptureVisibility();
                        g_app->savePrefs();
                        break;
                    case IDM_MUSIC_NOD:
                        g_app->musicNodEnabled = !g_app->musicNodEnabled;
                        g_app->musicNod.setEnabled(g_app->musicNodEnabled);
                        g_app->savePrefs();
                        redrawNow = true;
                        break;
                    case IDM_SLEEP_CANCELLED:
                        g_app->sleepCancelled = !g_app->sleepCancelled;
                        if (g_app->ctrl) g_app->ctrl->setSleepCancelled(g_app->sleepCancelled);
                        g_app->savePrefs();
                        redrawNow = true;
                        break;
                    case IDM_AUTOSTART:
                        if (!setAutoStart(!isAutoStartEnabled()))
                            MessageBoxW(hwnd, L"设置开机自启动失败（注册表写入被拒绝）。", L"CatCursor", MB_OK | MB_ICONWARNING);
                        break;
                    case IDM_TRAY_SETTINGS:
                        ShellExecuteW(hwnd, L"open", L"ms-settings:taskbar", nullptr, nullptr, SW_SHOWNORMAL);
                        break;
                    case IDM_TOGGLE:      g_app->togglePause(); break;
                    case IDM_EXIT:        DestroyWindow(hwnd); break;
                    default: {
                        UINT code = LOWORD(wp);
                        if (code >= IDM_CAT_OPACITY_BASE &&
                            code < IDM_CAT_OPACITY_BASE + static_cast<UINT>(std::size(kCatOpacityValues))) {
                            g_app->catOpacity = kCatOpacityValues[code - IDM_CAT_OPACITY_BASE];
                            g_app->savePrefs();
                            redrawNow = true;
                        } else if (code >= IDM_CAT_DISTANCE_BASE &&
                            code < IDM_CAT_DISTANCE_BASE + static_cast<UINT>(std::size(kCursorDistanceValues))) {
                            g_app->setCursorDistance(kCursorDistanceValues[code - IDM_CAT_DISTANCE_BASE]);
                            redrawNow = true;
                        } else if (code >= IDM_SLEEP_DELAY_BASE &&
                                   code < IDM_SLEEP_DELAY_BASE + static_cast<UINT>(std::size(kSleepDelayValues))) {
                            g_app->sleepDelay = kSleepDelayValues[code - IDM_SLEEP_DELAY_BASE];
                            if (g_app->ctrl) g_app->ctrl->setSleepDelaySeconds(g_app->sleepDelay);
                            g_app->savePrefs();
                            redrawNow = true;
                        } else if (g_app->taskbarTextReady && code >= IDM_TASKBAR_TEXT_COLOR_BASE &&
                                   code < IDM_TASKBAR_TEXT_COLOR_BASE + 24) {
                            g_app->taskbarText.setSolidColor(static_cast<int>(code - IDM_TASKBAR_TEXT_COLOR_BASE));
                            g_app->refreshTaskbarText();
                        }
                        break;
                    }
                }
                if (redrawNow && !g_app->suspended) {
                    double now = nowMs();
                    g_app->renderFrame(now);
                    g_app->armNextTimer(now);
                }
            }
            return 0;
        case WM_QUERYENDSESSION:
        case WM_ENDSESSION:
            if (g_app) g_app->restoreCursor();
            return TRUE;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int runGuard(DWORD parentPid) {
    std::wstring evName = activeEventName(parentPid);
    std::wstring readyName = evName + L".Ready";
    HANDLE hActive = OpenEventW(SYNCHRONIZE, FALSE, evName.c_str());
    HANDLE hParent = OpenProcess(SYNCHRONIZE, FALSE, parentPid);
    HANDLE hReady  = OpenEventW(EVENT_MODIFY_STATE, FALSE, readyName.c_str());
    if (!hActive || !hParent || !hReady) {
        if (hActive) CloseHandle(hActive);
        if (hParent) CloseHandle(hParent);
        if (hReady) CloseHandle(hReady);
        return 1;
    }
    cat::LaserCursor::rememberOriginalCursors();
    SetEvent(hReady);
    CloseHandle(hReady);

    // Aggressively trim working set while idle waiting (~0.5 MB RAM!)
    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));

    WaitForSingleObject(hParent, INFINITE);
    if (WaitForSingleObject(hActive, 0) == WAIT_OBJECT_0) {
        cat::LaserCursor::restore();
    }
    CloseHandle(hActive);
    CloseHandle(hParent);
    return 0;
}

int runRenderSamples(const std::wstring& outDir) {
    CreateDirectoryW(outDir.c_str(), nullptr);
    cat::CatRig rig;
    const auto& clips = cat::CatClips::instance();
    cat::Canvas2D canvas;
    constexpr int W = 450, H = 450;
    constexpr double DPI = 1.5;
    canvas.resize(W, H, nullptr);

    struct Sample {
        const wchar_t* filename;
        cat::CatCoat coat;
        cat::ClipId clip;
        double t;
        double yaw;
        bool withYarn;
    };
    const Sample samples[] = {
        {L"01_black_idle.png",    cat::CatCoat::Black,  cat::ClipId::Idle,     0.0,  -45 * cat::DEG, false},
        {L"02_black_run.png",     cat::CatCoat::Black,  cat::ClipId::Run,      0.25, -45 * cat::DEG, false},
        {L"03_black_paw.png",     cat::CatCoat::Black,  cat::ClipId::PawLeft,  0.42, -45 * cat::DEG, false},
        {L"04_black_sleep.png",   cat::CatCoat::Black,  cat::ClipId::Sleep,    0.35, -45 * cat::DEG, false},
        {L"05_black_spin.png",    cat::CatCoat::Black,  cat::ClipId::SpinFall, 0.70, -45 * cat::DEG, false},
        {L"06_black_purr.png",    cat::CatCoat::Black,  cat::ClipId::Purr360,  0.45, -45 * cat::DEG, false},
        {L"07_black_meow.png",    cat::CatCoat::Black,  cat::ClipId::Meow,     0.35, -30 * cat::DEG, false},
        {L"08_orange_idle.png",   cat::CatCoat::Orange, cat::ClipId::Idle,     0.15, -45 * cat::DEG, false},
        {L"09_orange_yarn.png",   cat::CatCoat::Orange, cat::ClipId::Stretch,  0.25, -45 * cat::DEG, true},
        {L"10_calico_frontL.png", cat::CatCoat::Calico, cat::ClipId::Idle,     0.0,  -45 * cat::DEG, false},
        {L"11_calico_frontR.png", cat::CatCoat::Calico, cat::ClipId::Idle,     0.15,  45 * cat::DEG, false},
        {L"12_calico_back.png",   cat::CatCoat::Calico, cat::ClipId::Walk,     0.30, 145 * cat::DEG, false},
        {L"13_calico_sleep.png",  cat::CatCoat::Calico, cat::ClipId::Sleep,    0.35, -45 * cat::DEG, false},
        {L"14_calico_meow.png",   cat::CatCoat::Calico, cat::ClipId::Meow,     0.35, -20 * cat::DEG, false},
        {L"15_calico_yarn.png",   cat::CatCoat::Calico, cat::ClipId::Stretch,  0.25, -45 * cat::DEG, true},
        {L"22_ragdoll_frontL.png", cat::CatCoat::Ragdoll, cat::ClipId::Idle,    0.00, -45 * cat::DEG, false},
        {L"23_ragdoll_frontR.png", cat::CatCoat::Ragdoll, cat::ClipId::Idle,    0.15,  45 * cat::DEG, false},
        {L"24_ragdoll_back.png",   cat::CatCoat::Ragdoll, cat::ClipId::Walk,    0.30, 145 * cat::DEG, false},
        {L"25_ragdoll_meow.png",   cat::CatCoat::Ragdoll, cat::ClipId::Meow,    0.35, -20 * cat::DEG, false},
        {L"26_tabby_frontL.png",   cat::CatCoat::Tabby, cat::ClipId::Idle,      0.00, -45 * cat::DEG, false},
        {L"27_tabby_frontR.png",   cat::CatCoat::Tabby, cat::ClipId::Idle,      0.15,  45 * cat::DEG, false},
        {L"28_tabby_back.png",     cat::CatCoat::Tabby, cat::ClipId::Walk,      0.30, 145 * cat::DEG, false},
        {L"29_tabby_meow.png",     cat::CatCoat::Tabby, cat::ClipId::Meow,      0.35, -20 * cat::DEG, false},
        {L"30_siamese_frontL.png", cat::CatCoat::Siamese, cat::ClipId::Idle,    0.00, -45 * cat::DEG, false},
        {L"31_siamese_frontR.png", cat::CatCoat::Siamese, cat::ClipId::Idle,    0.15,  45 * cat::DEG, false},
        {L"32_siamese_back.png",   cat::CatCoat::Siamese, cat::ClipId::Walk,    0.30, 145 * cat::DEG, false},
        {L"33_siamese_meow.png",   cat::CatCoat::Siamese, cat::ClipId::Meow,    0.35, -20 * cat::DEG, false},
        {L"34_abyssinian_frontL.png", cat::CatCoat::Abyssinian, cat::ClipId::Idle,  0.00, -45 * cat::DEG, false},
        {L"35_abyssinian_frontR.png", cat::CatCoat::Abyssinian, cat::ClipId::Idle,  0.15,  45 * cat::DEG, false},
        {L"36_abyssinian_back.png",   cat::CatCoat::Abyssinian, cat::ClipId::Walk,  0.30, 145 * cat::DEG, false},
        {L"37_abyssinian_meow.png",   cat::CatCoat::Abyssinian, cat::ClipId::Meow,  0.35, -20 * cat::DEG, false},
        {L"38_wolf_frontL.png",       cat::CatCoat::Wolf, cat::ClipId::Idle,  0.00, -45 * cat::DEG, false},
        {L"39_wolf_frontR.png",       cat::CatCoat::Wolf, cat::ClipId::Idle,  0.15,  45 * cat::DEG, false},
        {L"40_wolf_back.png",         cat::CatCoat::Wolf, cat::ClipId::Walk,  0.30, 145 * cat::DEG, false},
        {L"41_wolf_meow.png",         cat::CatCoat::Wolf, cat::ClipId::Meow,  0.35, -20 * cat::DEG, false},
        {L"42_luoxiaohei_frontL.png", cat::CatCoat::LuoXiaohei, cat::ClipId::Idle, 0.00, -45 * cat::DEG, false},
        {L"43_luoxiaohei_frontR.png", cat::CatCoat::LuoXiaohei, cat::ClipId::Idle, 0.15,  45 * cat::DEG, false},
        {L"44_luoxiaohei_back.png",   cat::CatCoat::LuoXiaohei, cat::ClipId::Walk, 0.30, 145 * cat::DEG, false},
        {L"45_luoxiaohei_meow.png",   cat::CatCoat::LuoXiaohei, cat::ClipId::Meow, 0.35, -20 * cat::DEG, false},
        {L"46_luoxiaohei_idle.png",   cat::CatCoat::LuoXiaohei, cat::ClipId::Idle, 0.00, -10 * cat::DEG, false},
        {L"47_luoxiaohei_sleep.png",  cat::CatCoat::LuoXiaohei, cat::ClipId::Sleep, 0.35, -45 * cat::DEG, false},
        {L"48_cow_frontL.png",        cat::CatCoat::Cow, cat::ClipId::Idle,    0.00, -45 * cat::DEG, false},
        {L"49_cow_frontR.png",        cat::CatCoat::Cow, cat::ClipId::Idle,    0.15,  45 * cat::DEG, false},
        {L"50_cow_back.png",          cat::CatCoat::Cow, cat::ClipId::Walk,    0.30, 145 * cat::DEG, false},
        {L"51_cow_meow.png",          cat::CatCoat::Cow, cat::ClipId::Meow,    0.35, -20 * cat::DEG, false},
        {L"52_cow_idle.png",          cat::CatCoat::Cow, cat::ClipId::Idle,    0.00, -10 * cat::DEG, false},
        {L"53_cow_sleep.png",         cat::CatCoat::Cow, cat::ClipId::Sleep,   0.35, -45 * cat::DEG, false},
        {L"54_cow_stretch.png",       cat::CatCoat::Cow, cat::ClipId::Stretch, 0.25, -45 * cat::DEG, false},
        {L"56_cow_sleep_back.png",    cat::CatCoat::Cow, cat::ClipId::SleepPancake, 0.35, -45 * cat::DEG, false},
        {L"60_calico_sleep_back.png", cat::CatCoat::Calico, cat::ClipId::SleepPancake, 0.35, -45 * cat::DEG, false},
        {L"62_calico_sleep_loaf.png", cat::CatCoat::Calico, cat::ClipId::SleepLoaf, 0.35, -45 * cat::DEG, false},
        {L"63_calico_sleep_sphinx.png", cat::CatCoat::Calico, cat::ClipId::SleepSphinx, 0.35, -45 * cat::DEG, false},
        {L"65_cow_sleep_loaf.png", cat::CatCoat::Cow, cat::ClipId::SleepLoaf, 0.35, -45 * cat::DEG, false},
        {L"66_cow_sleep_sphinx.png", cat::CatCoat::Cow, cat::ClipId::SleepSphinx, 0.35, -45 * cat::DEG, false},
    };

    for (const auto& s : samples) {
        cat::CatPose pose = clips.eval(s.clip, s.t, s.yaw);
        pose.root.yaw += s.yaw;
        canvas.resetState();
        canvas.clear();
        canvas.save();
        canvas.scale(DPI, DPI);

        cat::CatRig::DrawOpts opts;
        opts.x = 150.0;
        opts.y = 190.0;
        opts.scale = 1.0;
        opts.coat = s.coat;
        opts.hasView = true;
        opts.view[0] = 0; opts.view[1] = 0; opts.view[2] = 300; opts.view[3] = 300;
        rig.draw(canvas, pose, opts);

        if (s.withYarn) {
            cat::YarnBall yb;
            yb.beginAt(120.0, 200.0, 300.0, 300.0, 1.0);
            yb.carry(110.0, yb.z + 5.0, 0.016);
            yb.step(0.016, true);
            yb.draw(canvas);
        }
        canvas.restore();
        savePremulBgraAsPng(outDir + L"\\" + s.filename, canvas.pixels(), W, H, true);
    }
    return 0;
}

int runRenderCursors(const std::wstring& outPath) {
    // 3x3 directional bend matrix (Left/Center/Right x Up/Center/Down) inside 32x32 logical box (4x zoom = 128x128 cell)
    constexpr int CELL = 128;
    constexpr int W = CELL * 3, H = CELL * 3;
    cat::Canvas2D c;
    c.resize(W, H, nullptr);
    c.clear();

    const double bVals[3] = {-1.0, 0.0, 1.0};
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            double x0 = col * CELL, y0 = row * CELL;
            bool dark = ((row + col) & 1) == 1;
            c.setFillStyle(dark ? cat::RGBA::fromHex(0x2B2D30) : cat::RGBA::fromHex(0xF3F4F6));
            c.beginPath();
            c.moveTo(x0, y0); c.lineTo(x0 + CELL, y0); c.lineTo(x0 + CELL, y0 + CELL); c.lineTo(x0, y0 + CELL);
            c.closePath(); c.fill();

            // Subtle crosshair at the fixed click hotspot so we can visually confirm 0-px hotspot drift!
            double sc = 4.0;
            double hx = x0 + cat::LaserCursor::HOT_X * sc;
            double hy = y0 + cat::LaserCursor::HOT_Y * sc;
            c.setStrokeStyle(dark ? cat::RGBA{220, 225, 235, 110} : cat::RGBA{70, 75, 85, 110});
            c.setLineWidth(1.5);
            c.beginPath();
            c.moveTo(hx - 8, hy - 8); c.lineTo(hx + 8, hy + 8);
            c.moveTo(hx + 8, hy - 8); c.lineTo(hx - 8, hy + 8);
            c.stroke();

            cat::LaserCursor::drawCatnipWand(c, x0, y0, sc, bVals[col], bVals[row]);
        }
    }

    // Verify 48x48 bounding box at neutral AND extreme bend states (confirm zero clipping inside 48x48!)
    std::ofstream f(std::filesystem::path(getExeDir() + L"\\build\\wand_bbox.txt"), std::ios::trunc);
    for (double by : {-1.0, 0.0, 1.0}) {
        for (double bx : {-1.0, 0.0, 1.0}) {
            cat::Canvas2D c48;
            c48.resize(48, 48, nullptr);
            c48.clear();
            cat::LaserCursor::drawCatnipWand(c48, 0.0, 0.0, 48.0 / 32.0, bx, by);
            int minX = 48, minY = 48, maxX = -1, maxY = -1;
            for (int y = 0; y < 48; ++y) {
                for (int x = 0; x < 48; ++x) {
                    if ((c48.pixels()[y * 48 + x] >> 24) > 20) {
                        minX = std::min(minX, x); minY = std::min(minY, y);
                        maxX = std::max(maxX, x); maxY = std::max(maxY, y);
                    }
                }
            }
            bool clipped = (minX == 0 || minY == 0 || maxX == 47 || maxY == 47);
            f << "b=(" << bx << "," << by << ") bbox=(" << minX << "," << minY << ")..(" << maxX << "," << maxY
              << ") W=" << (maxX - minX + 1) << " H=" << (maxY - minY + 1)
              << (clipped ? " CLIPPED!" : " ok") << "\n";
        }
    }
    // Also render extra cursor sheet (LaserDot + 5 green resize arrows + 5 red resize arrows) alongside outPath
    {
        constexpr int COLS = 6, ROWS = 2;
        cat::Canvas2D ex;
        ex.resize(CELL * COLS, CELL * ROWS, nullptr);
        ex.clear();
        for (int row = 0; row < ROWS; ++row) {
            for (int col = 0; col < COLS; ++col) {
                double x0 = col * CELL, y0 = row * CELL;
                bool dark = ((row + col) & 1) == 1;
                ex.setFillStyle(dark ? cat::RGBA::fromHex(0x2B2D30) : cat::RGBA::fromHex(0xF3F4F6));
                ex.beginPath();
                ex.moveTo(x0, y0); ex.lineTo(x0 + CELL, y0); ex.lineTo(x0 + CELL, y0 + CELL); ex.lineTo(x0, y0 + CELL);
                ex.closePath(); ex.fill();
                double sc = 4.0;
                if (col == 0) {
                    if (row == 0) cat::LaserCursor::drawCatnipWand(ex, x0, y0, sc, 0.0, 0.0);
                    else cat::LaserCursor::drawLaserDot(ex, x0, y0, sc);
                } else {
                    cat::LaserCursor::drawResizeArrow(ex, x0, y0, sc, col - 1, row == 1);
                }
            }
        }
        savePremulBgraAsPng(getExeDir() + L"\\build\\cursors_extra.png", ex.pixels(), CELL * COLS, CELL * ROWS, false);
    }
    return savePremulBgraAsPng(outPath, c.pixels(), W, H, false) ? 0 : 1;
}

int runSelfTest(HINSTANCE hInst) {
    int loadedBundledFonts = loadBundledFonts();
    bool fontsOk = loadedBundledFonts >= 100;
    App app;
    app.hInst = hInst;
    app.selfTest = true;

    WNDCLASSW sc{};
    sc.lpfnWndProc = spriteWndProc;
    sc.hInstance = hInst;
    sc.lpszClassName = L"CatCursorSpriteTest";
    RegisterClassW(&sc);

    if (!app.catWin.create(hInst, sc.lpszClassName) || !app.yarnWin.create(hInst, sc.lpszClassName) ||
        !app.timeTipWin.create(hInst, sc.lpszClassName)) {
        return 1;
    }

    POINT center{GetSystemMetrics(SM_CXSCREEN) / 2, GetSystemMetrics(SM_CYSCREEN) / 2};
    app.updateMonitorFor(center);
    double t = nowMs();

    auto stepAt = [&](POINT p, const char* act, int dx = 0, int dy = 0) {
        app.updateMonitorFor(p);
        double dipX = (p.x - app.monRect.left) / app.dpiScale;
        double dipY = (p.y - app.monRect.top) / app.dpiScale;
        app.ensureController(dipX, dipY, t);
        app.controllerPointerMove(dipX, dipY, t);
        if (std::strcmp(act, "left") == 0) app.controllerPress(cat::PawSide::Left, dipX, dipY, t);
        else if (std::strcmp(act, "right") == 0) app.controllerPress(cat::PawSide::Right, dipX, dipY, t);
        else if (std::strcmp(act, "both") == 0) app.controllerPress(cat::PawSide::Both, dipX, dipY, t);
        else if (std::strcmp(act, "scroll") == 0) app.ctrl->scroll(dx, dy, t);
        else if (std::strcmp(act, "drag") == 0) app.beginYarn(dipX, dipY);
        else if (std::strcmp(act, "drop") == 0) app.releaseYarn(t);
        else if (std::strcmp(act, "meow") == 0) app.ctrl->meow(1.0);

        for (int f = 0; f < 10; ++f) {
            t += 16.0;
            app.renderFrame(t);
        }
    };

    POINT p = center;
    const char* actions[] = {"", "left", "right", "both", "scroll", "drag", "", "drop", "meow"};
    for (const char* act : actions) {
        p.x += 12; p.y += 6;
        stepAt(p, act, 0, 120);
        if (std::strcmp(act, "drag") == 0 && !(app.yarnHeld && app.yarnActive)) return 2;
    }
    // Exercise every coat, including the three coats ported from 1.5.4.4
    // and the new Abyssinian coat.
    app.coat = cat::CatCoat::Orange;
    stepAt(p, "");
    app.coat = cat::CatCoat::Calico;
    stepAt(p, "");
    app.coat = cat::CatCoat::Ragdoll;
    stepAt(p, "");
    app.coat = cat::CatCoat::Tabby;
    stepAt(p, "");
    app.coat = cat::CatCoat::Siamese;
    stepAt(p, "");
    app.coat = cat::CatCoat::Abyssinian;
    stepAt(p, "");
    app.coat = cat::CatCoat::Wolf;
    stepAt(p, "");
    app.coat = cat::CatCoat::LuoXiaohei;
    stepAt(p, "");
    app.coat = cat::CatCoat::Cow;
    stepAt(p, "");

    // Also verify calm/sleep state progression and motionTier() == 2
    for (int f = 0; f < 260; ++f) {
        t += 20.0;
        app.renderFrame(t);
    }
    int sleepTier = app.ctrl ? app.ctrl->motionTier() : -1;

    // Verify visible alpha pixels in layered cat buffer
    int visible = 0;
    const uint32_t* px = app.catWin.bits();
    int total = app.catWin.width() * app.catWin.height();
    for (int i = 0; i < total; ++i) {
        if ((px[i] >> 24) > 0) ++visible;
    }
    LONG_PTR ex = GetWindowLongPtrW(app.catWin.hwnd(), GWL_EXSTYLE);
    bool clickThrough = ((ex & (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE)) ==
                         (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE));

    // Verify 2D bend cursor template bank builds cleanly with zero handle leaks (without touching user's desktop cursor)
    DWORD gdiBefore = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    DWORD usrBefore = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    {
        cat::Canvas2D c48;
        c48.resize(48, 48, nullptr);
        for (int qy = -cat::LaserCursor::QY_HALF; qy <= cat::LaserCursor::QY_HALF; ++qy) {
            for (int qx = -cat::LaserCursor::QX_HALF; qx <= cat::LaserCursor::QX_HALF; ++qx) {
                c48.clear();
                cat::LaserCursor::drawCatnipWand(c48, 0.0, 0.0, 48.0 / 32.0,
                    static_cast<double>(qx) / cat::LaserCursor::QX_HALF,
                    static_cast<double>(qy) / cat::LaserCursor::QY_HALF);
            }
        }
    }
    DWORD gdiAfter = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    DWORD usrAfter = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);

    // Verify fullscreen detection (borderless fullscreen -> true, normal window & sprite window -> false)
    bool fsTestOk = !isWindowFullscreen(app.catWin.hwnd());
    {
        WNDCLASSW fc{};
        fc.lpfnWndProc = DefWindowProcW;
        fc.hInstance = hInst;
        fc.lpszClassName = L"CatCursorFsTestWnd";
        RegisterClassW(&fc);
        const RECT& m = app.monRect;
        HWND hSmall = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, fc.lpszClassName, L"",
            WS_OVERLAPPEDWINDOW, m.left + 100, m.top + 100, 400, 300, nullptr, nullptr, hInst, nullptr);
        if (hSmall) {
            ShowWindow(hSmall, SW_SHOWNOACTIVATE);
            if (isWindowFullscreen(hSmall)) fsTestOk = false;
            DestroyWindow(hSmall);
        }
        HWND hFull = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_LAYERED, fc.lpszClassName, L"",
            WS_POPUP, m.left, m.top, m.right - m.left, m.bottom - m.top, nullptr, nullptr, hInst, nullptr);
        if (hFull) {
            SetLayeredWindowAttributes(hFull, 0, 0, LWA_ALPHA); // invisible during self-test so user sees no flash!
            ShowWindow(hFull, SW_SHOWNOACTIVATE);
            if (!isWindowFullscreen(hFull)) fsTestOk = false;
            DestroyWindow(hFull);
        }
    }

    // Verify sharp 180-deg turn & large flick has ZERO single-frame teleport and catches up smoothly
    bool noTeleportOk = true;
    double maxStepDip = 0.0;
    {
        cat::CatController tc(600.0, 400.0, 0.78, false);
        tc.setBounds(2560.0, 1440.0);
        double st = 1000.0;
        // Move right steadily first
        for (int i = 0; i < 15; ++i) {
            st += 16.0;
            tc.pointerMove(600.0 + i * 16.0, 400.0, st);
            tc.update(0.016, st);
        }
        // Sudden 180-degree reversal & large flick 520 DIP to the left
        auto prevOut = tc.update(0.016, st + 16.0);
        st += 16.0;
        tc.pointerMove(320.0, 400.0, st);
        for (int i = 0; i < 45; ++i) {
            st += 16.0;
            auto cur = tc.update(0.016, st);
            double stepD = std::hypot(cur.x - prevOut.x, cur.y - prevOut.y);
            maxStepDip = std::max(maxStepDip, stepD);
            prevOut = cur;
        }
        // Must never teleport (> 60 DIP in one 16ms frame) and must smoothly catch up close to pointer
        if (maxStepDip > 60.0 || prevOut.away > 25.0) noTeleportOk = false;
    }

    // Verify cross-monitor coordinate remapping preserves exact physical desktop coordinates (zero monitor-switch jump)
    bool remapOk = true;
    {
        cat::CatController mc(2500.0, 500.0, 0.78, false);
        mc.setBounds(2560.0, 1440.0);
        auto before = mc.update(0.016, 100.0);
        double oldPhysX = 0.0 + before.x * 1.5;
        double oldPhysY = 0.0 + before.y * 1.5;
        mc.remapMonitor(0.0, 0.0, 1.5, 3840.0, 0.0, 1.0, 1920.0, 1080.0);
        auto after = mc.update(0.0002, 100.2);
        double newPhysX = 3840.0 + after.x * 1.0;
        double newPhysY = 0.0 + after.y * 1.0;
        if (std::hypot(newPhysX - oldPhysX, newPhysY - oldPhysY) > 1.0) remapOk = false;
    }

    // Verify YarnMode suppression + Stretch front-paw push animation for both HideOnFileDrag & Disabled (Issues #5, #6)
    bool yarnModeOk = true;
    {
        if (app.yarnMode != YarnMode::HideOnFileDrag) yarnModeOk = false; // default must be HideOnFileDrag

        auto verifyPushOnly = [&](bool simActiveDrag) {
            if (!app.shouldSuppressYarnDrag(simActiveDrag)) { yarnModeOk = false; return; }
            app.beginFilePush();
            t += 16.0;
            app.renderFrame(t);
            if (app.yarnActive || !app.fileDragging || !app.filePushGrabbed) yarnModeOk = false;
            if (std::strcmp(app.ctrl->update(0.016, t + 16.0).state, "stretch") != 0) yarnModeOk = false;
            app.releaseBallFromInput(center, t + 32.0);
            if (app.fileDragging) yarnModeOk = false;
        };

        // 1) Disabled mode: any drag (sliders/windows/files) suppresses yarn and plays Stretch push pose
        app.yarnMode = YarnMode::Disabled;
        verifyPushOnly(false);

        // 2) HideOnFileDrag mode: real file drag suppresses yarn & plays Stretch; blank desktop drag does NOT suppress yarn!
        app.yarnMode = YarnMode::HideOnFileDrag;
        if (app.shouldSuppressYarnDrag(false)) yarnModeOk = false;
        verifyPushOnly(true);

        // 3) Always mode: does not suppress yarn even during file drag
        app.yarnMode = YarnMode::Always;
        if (app.shouldSuppressYarnDrag(true)) yarnModeOk = false;
    }

    // Verify 3D depth Z-order between catWin and yarnWin (Issue #4)
    bool yarnZOk = true;
    {
        auto isAbove = [](HWND topW, HWND botW) {
            for (HWND cur = GetWindow(topW, GW_HWNDNEXT); cur; cur = GetWindow(cur, GW_HWNDNEXT)) {
                if (cur == botW) return true;
            }
            return false;
        };
        double baseDipX = (center.x - app.monRect.left) / app.dpiScale;
        double baseDipY = (center.y - app.monRect.top) / app.dpiScale;
        app.beginYarn(baseDipX, baseDipY - 80.0);
        app.yarn.x = baseDipX;
        app.yarn.z = (baseDipY - 80.0) / cat::YarnBall::SE;
        app.yarnHeld = false;
        app.yarnReleasedMs = t + 5000.0;
        t += 16.0;
        app.renderFrame(t);
        if (app.yarnZState != 1 || !isAbove(app.catWin.hwnd(), app.yarnWin.hwnd())) yarnZOk = false;

        // Now place yarn clearly below/in front of cat and verify yarn moves above cat
        app.yarn.z = (baseDipY + 120.0) / cat::YarnBall::SE;
        t += 16.0;
        app.renderFrame(t);
        if (app.yarnZState != 2 || !isAbove(app.yarnWin.hwnd(), app.catWin.hwnd())) yarnZOk = false;
        app.cancelYarnImmediately();
    }

    // Verify capture exclusion (WDA_EXCLUDEFROMCAPTURE toggle on both catWin & yarnWin)
    bool captureHideOk = true;
    {
        app.hideFromCapture = true;
        app.applyCaptureVisibility();
        DWORD affCat = 0, affYarn = 0;
        if (!GetWindowDisplayAffinity(app.catWin.hwnd(), &affCat) || affCat != kWdaExcludeFromCapture) captureHideOk = false;
        if (!GetWindowDisplayAffinity(app.yarnWin.hwnd(), &affYarn) || affYarn != kWdaExcludeFromCapture) captureHideOk = false;
        app.hideFromCapture = false;
        app.applyCaptureVisibility();
        if (!GetWindowDisplayAffinity(app.catWin.hwnd(), &affCat) || affCat != kWdaNone) captureHideOk = false;
        if (!GetWindowDisplayAffinity(app.yarnWin.hwnd(), &affYarn) || affYarn != kWdaNone) captureHideOk = false;
    }

    // Verify preferences file (with BOM) + HKCU registry backup persistence (Issue #3) without touching real user prefs
    bool prefsOk = true;
    {
        constexpr wchar_t kTestReg[] = L"Software\\CatCursorSelfTestTmp";
        auto wApp = std::make_unique<App>();
        wApp->coat = cat::CatCoat::LuoXiaohei;
        wApp->sizeVal = 116;
        wApp->cursorDistance = 60;
        wApp->fpsCap = 60;
        wApp->cursorStyle = cat::CursorStyle::CatnipWandStatic;
        wApp->autoPauseFullscreen = false;
        wApp->yarnMode = YarnMode::HideOnFileDrag;
        wApp->hideFromCapture = true;
        wApp->pinned = true;
        wApp->hideCat = true;
        wApp->musicNodEnabled = true;
        wApp->sleepDelay = 60;
        wApp->sleepCancelled = true;
        wApp->catOpacity = 60;
        wApp->longPressTime = false;

        std::wstring tmpPref = getExeDir() + L"\\build\\selftest_prefs.txt";
        CreateDirectoryW((getExeDir() + L"\\build").c_str(), nullptr);
        if (!wApp->savePrefsToFile(tmpPref)) prefsOk = false;
        auto rFile = std::make_unique<App>();
        if (!rFile->loadPrefsFromFile(tmpPref) ||
            rFile->coat != wApp->coat || rFile->sizeVal != wApp->sizeVal || rFile->fpsCap != wApp->fpsCap ||
            rFile->cursorStyle != wApp->cursorStyle || rFile->autoPauseFullscreen != wApp->autoPauseFullscreen ||
            rFile->yarnMode != wApp->yarnMode || rFile->hideFromCapture != wApp->hideFromCapture ||
            rFile->pinned != wApp->pinned || rFile->hideCat != wApp->hideCat ||
            rFile->longPressTime != wApp->longPressTime ||
            rFile->cursorDistance != wApp->cursorDistance ||
            rFile->musicNodEnabled != wApp->musicNodEnabled ||
            rFile->sleepDelay != wApp->sleepDelay ||
            rFile->sleepCancelled != wApp->sleepCancelled ||
            rFile->catOpacity != wApp->catOpacity) {
            prefsOk = false;
        }
        DeleteFileW(tmpPref.c_str());

        if (!wApp->savePrefsToRegistry(kTestReg)) prefsOk = false;
        auto rReg = std::make_unique<App>();
        if (!rReg->loadPrefsFromRegistry(kTestReg) ||
            rReg->coat != wApp->coat || rReg->sizeVal != wApp->sizeVal || rReg->fpsCap != wApp->fpsCap ||
            rReg->cursorStyle != wApp->cursorStyle || rReg->autoPauseFullscreen != wApp->autoPauseFullscreen ||
            rReg->yarnMode != wApp->yarnMode || rReg->hideFromCapture != wApp->hideFromCapture ||
            rReg->pinned != wApp->pinned || rReg->hideCat != wApp->hideCat ||
            rReg->longPressTime != wApp->longPressTime ||
            rReg->cursorDistance != wApp->cursorDistance ||
            rReg->musicNodEnabled != wApp->musicNodEnabled ||
            rReg->sleepDelay != wApp->sleepDelay ||
            rReg->sleepCancelled != wApp->sleepCancelled ||
            rReg->catOpacity != wApp->catOpacity) {
            prefsOk = false;
        }
        RegDeleteKeyW(HKEY_CURRENT_USER, kTestReg);
    }

    // Verify the sleep delay presets and the one-click "取消小猫睡觉" switch.
    bool sleepControlOk = true;
    {
        cat::CatController sc(500.0, 400.0, 0.78, false);
        sc.setBounds(2560.0, 1440.0);
        sc.setSleepDelaySeconds(30.0);
        double st = 2000.0;
        int sleepAt = -1;
        bool sawSleep = false;
        for (int i = 1; i <= 2000; ++i) {
            st += 16.0;
            const auto& out = sc.update(0.016, st);
            if (std::strncmp(out.state, "sleep", 5) == 0) {
                sleepAt = i * 16;
                sawSleep = true;
                break;
            }
        }
        if (sleepAt < 29800 || sleepAt > 30200 || !sawSleep) sleepControlOk = false;

        sc.setSleepCancelled(true);
        bool sawWake = false, stayedAwake = true, sawSit = false;
        for (int i = 1; i <= 3000; ++i) {
            st += 16.0;
            const auto& out = sc.update(0.016, st);
            if (i < 40 && std::strcmp(out.state, "wake") == 0) sawWake = true;
            if (i > 5 && (std::strncmp(out.state, "sleep", 5) == 0 ||
                          std::strcmp(out.state, "lieDown") == 0)) {
                stayedAwake = false;
            }
            if (std::strcmp(out.state, "sit") == 0) sawSit = true;
        }
        if (!sawWake || !stayedAwake || !sawSit) sleepControlOk = false;

        sc.setSleepDelaySeconds(5.0);
        sc.setSleepCancelled(false);
        int resumedSleepAt = -1;
        for (int i = 1; i <= 500; ++i) {
            st += 16.0;
            const auto& out = sc.update(0.016, st);
            if (std::strncmp(out.state, "sleep", 5) == 0) { resumedSleepAt = i * 16; break; }
        }
        if (resumedSleepAt < 4800 || resumedSleepAt > 5200) sleepControlOk = false;
    }

    // Verify the nap poses are distinct, closed-eyed and snoring.
    bool newMotionOk = true;
    {
        const auto& clips = cat::CatClips::instance();
        cat::CatPose a = clips.eval(cat::ClipId::Sleep, 0.2);
        cat::CatPose b = clips.eval(cat::ClipId::SleepPancake, 0.2);
        if (std::fabs(a.legFL.z - b.legFL.z) < 10.0 || b.fx.zzz < 0.5) newMotionOk = false;
        cat::CatPose loaf = clips.eval(cat::ClipId::SleepLoaf, 0.2);
        cat::CatPose sphinx = clips.eval(cat::ClipId::SleepSphinx, 0.2);
        if (loaf.fx.zzz < 0.5 || sphinx.fx.zzz < 0.5) newMotionOk = false;
        if (loaf.eyes.open > 0.05 || sphinx.eyes.open > 0.05) newMotionOk = false;
        if (std::fabs(loaf.head.z - a.head.z) < 4.0 || std::fabs(sphinx.head.y - a.head.y) < 5.0) newMotionOk = false;

        // Every nap picks one random pose and keeps it for the whole nap.
        // Repeated naps must be able to reach all four poses, and none of
        // them may switch into another sleeping pose on its own.
        const char* poseNames[] = {"sleepPancake", "sleepLoaf", "sleepSphinx", "sleep"};
        int seenMask = 0;
        for (int trial = 0; trial < 32 && newMotionOk; ++trial) {
            cat::CatController tc(500.0, 400.0, 0.78, false);
            tc.setBounds(2560.0, 1440.0);
            tc.setSleepDelaySeconds(5.0);
            tc.seedSleepRandom(0x9E3779B9u + static_cast<uint32_t>(trial) * 0x85EBCA6Bu);
            double tt = 2000.0;
            std::string chosen;
            for (int i = 0; i < 450; ++i) {
                tt += 16.0;
                const auto& out = tc.update(0.016, tt);
                if (std::strncmp(out.state, "sleep", 5) == 0) { chosen = out.state; break; }
            }
            int idx = tc.chosenSleepPoseIndex();
            if (chosen.empty() || chosen != poseNames[idx]) { newMotionOk = false; break; }
            seenMask |= 1 << idx;
            for (int i = 0; i < 260; ++i) {
                tt += 16.0;
                const auto& out = tc.update(0.016, tt);
                if (chosen != out.state) { newMotionOk = false; break; }
            }
        }
        if (seenMask != 15) newMotionOk = false;
    }

    // Verify responsive dizzy triggers (both fast circle swirl & relaxed back-and-forth flick) + resize tug (Issue #8)
    bool dizzyOk = true;
    {
        // 1) Fast circular swirl (~2.2 tight circles in 650ms) must trigger SpinFall
        cat::CatController cc(500.0, 400.0, 0.78, false);
        cc.setBounds(2560.0, 1440.0);
        double ct = 2000.0;
        bool gotSpinCircle = false;
        for (int i = 0; i < 42; ++i) {
            ct += 16.0;
            double ang = i * 0.36;
            cc.pointerMove(500.0 + std::cos(ang) * 75.0, 400.0 + std::sin(ang) * 75.0, ct);
            auto out = cc.update(0.016, ct);
            if (std::strcmp(out.state, "spinFall") == 0) { gotSpinCircle = true; break; }
        }
        if (!gotSpinCircle) dizzyOk = false;

        // 2) Fast slightly-curved back-and-forth shake (3.5 cycles in 600ms) must trigger SpinFall
        cat::CatController sc2(500.0, 400.0, 0.78, false);
        sc2.setBounds(2560.0, 1440.0);
        double st2 = 2000.0;
        bool gotSpinShake = false;
        for (int i = 0; i < 40; ++i) {
            st2 += 16.0;
            double ph = i * 0.55;
            sc2.pointerMove(500.0 + std::sin(ph) * 90.0, 400.0 + std::cos(ph * 2.0) * 18.0, st2);
            auto out = sc2.update(0.016, st2);
            if (std::strcmp(out.state, "spinFall") == 0) { gotSpinShake = true; break; }
        }
        if (!gotSpinShake) dizzyOk = false;

        // 3) Window-resize helper tug pose engages and drops cleanly
        if (!sc2.setResizeTug(false)) dizzyOk = false;
        cat::CatController rc(500.0, 400.0, 0.78, false);
        rc.setBounds(2560.0, 1440.0);
        if (!rc.setResizeTug(true)) dizzyOk = false;
        auto rout = rc.update(0.016, 2016.0);
        if (std::strcmp(rout.state, "stretch") != 0) dizzyOk = false;
        rc.setResizeTug(false);
    }

    // Verify the fixed-cat mode without real mouse input: anchor capture, opaque hit
    // testing, drag relocation, and clean unpin all use the same code as live mode.
    bool pinOk = true;
    {
        const double beforeX = app.lastCatAnchorPhysX;
        const double beforeY = app.lastCatAnchorPhysY;
        app.togglePin(t + 16.0);
        t += 16.0;
        if (!app.pinned || !app.hasPinAnchor ||
            std::fabs(app.pinAnchorPhysX - beforeX) > 0.01 ||
            std::fabs(app.pinAnchorPhysY - beforeY) > 0.01) pinOk = false;

        RECT wr{};
        POINT hitPt{};
        bool foundOpaque = false;
        if (GetWindowRect(app.catWin.hwnd(), &wr)) {
            int ww = app.catWin.width(), hh = app.catWin.height();
            for (int yy = hh / 4; yy < hh * 3 / 4 && !foundOpaque; ++yy) {
                for (int xx = ww / 4; xx < ww * 3 / 4; ++xx) {
                    if ((app.catWin.bits()[static_cast<size_t>(yy) * ww + xx] >> 24) > 128) {
                        hitPt = {wr.left + xx, wr.top + yy};
                        foundOpaque = true;
                        break;
                    }
                }
            }
        }
        if (!foundOpaque || !app.pointOnCat(hitPt)) pinOk = false;
        POINT outside{wr.left - 5, wr.top - 5};
        if (app.pointOnCat(outside)) pinOk = false;

        POINT to{hitPt.x + 90, hitPt.y + 60};
        app.pinDragging = true;
        app.pinDragOffsetX = static_cast<int>(std::llround(app.pinAnchorPhysX - hitPt.x));
        app.pinDragOffsetY = static_cast<int>(std::llround(app.pinAnchorPhysY - hitPt.y));
        double targetX = app.pinAnchorPhysX + (to.x - hitPt.x);
        double targetY = app.pinAnchorPhysY + (to.y - hitPt.y);
        app.movePinDrag(to, t + 16.0);
        t += 16.0;
        if (std::fabs(app.pinAnchorPhysX - targetX) > 1.0 ||
            std::fabs(app.pinAnchorPhysY - targetY) > 1.0) pinOk = false;
        app.endPinDrag(to, t + 16.0);
        t += 16.0;
        if (app.pinDragging) pinOk = false;

        app.renderFrame(t);
        if (std::fabs(app.lastCatAnchorPhysX - app.pinAnchorPhysX) > 1.0 ||
            std::fabs(app.lastCatAnchorPhysY - app.pinAnchorPhysY) > 1.0) pinOk = false;
        app.togglePin(t + 16.0);
        t += 16.0;
        if (app.pinned || app.hasPinAnchor) pinOk = false;
    }

    bool cursorDistanceOk = true;
    {
        App gapCheck;
        gapCheck.cursorDistance = 60;
        if (std::fabs(gapCheck.cursorTargetY(100.0) - 160.0) > 0.001) cursorDistanceOk = false;
        gapCheck.pinned = true;
        if (std::fabs(gapCheck.cursorTargetY(100.0) - 100.0) > 0.001) cursorDistanceOk = false;

        // Live path: the controller's pointer anchor moves down by exactly the
        // chosen distance, and returns to the real cursor when switched off.
        if (!app.pinned && !app.hideCat && app.ctrl) {
            POINT gapPt{center.x, center.y - 80};
            app.cursorDistance = 0;
            app.hasPrevPt = false;
            app.pollPointer(gapPt, t);
            t += 16.0;
            app.renderFrame(t);
            double baseHotY = app.ctrl->update(0.0, t).hotY;
            app.cursorDistance = 60;
            app.hasPrevPt = false;
            app.pollPointer(gapPt, t);
            t += 16.0;
            app.renderFrame(t);
            double shiftedHotY = app.ctrl->update(0.0, t).hotY;
            if (std::fabs((shiftedHotY - baseHotY) - 60.0) > 0.01) cursorDistanceOk = false;
            app.cursorDistance = 0;
            app.hasPrevPt = false;
            app.pollPointer(gapPt, t);
            t += 16.0;
            app.renderFrame(t);
            if (std::fabs(app.ctrl->update(0.0, t).hotY - baseHotY) > 0.01) cursorDistanceOk = false;
        } else {
            cursorDistanceOk = false;
        }
    }

    bool musicNodOk = true;
    {
        // 120 BPM synthetic kick pattern (500 ms period, 80 ms bass pulse).
        // The first block only seeds the baseline, so the rest of the 5.28 s
        // clip should yield one clear nod per beat after that.
        musicnod::BeatTracker tracker;
        double mt = 0.0;
        int audibleBeats = 0;
        double firstNod = 0.0;
        for (int i = 0; i < 330; ++i) {
            double phase = std::fmod(mt, 500.0);
            bool pulse = phase < 80.0;
            bool hit = tracker.feed(mt, pulse ? 0.32 : 0.035, 0.050 + (pulse ? 0.12 : 0.0));
            if (hit) {
                ++audibleBeats;
                if (firstNod == 0.0) firstNod = tracker.amount(mt + 80.0);
            }
            mt += 16.0;
        }
        if (audibleBeats < 7 || audibleBeats > 12) musicNodOk = false;
        if (firstNod < 0.20) musicNodOk = false;
        if (tracker.amount(mt + 1000.0) > 0.0001) musicNodOk = false;

        // A quiet steady bed must not make the cat nod on its own.
        musicnod::BeatTracker quiet;
        for (int i = 0; i < 120; ++i) quiet.feed(i * 16.0, 0.0002, 0.0004);
        if (quiet.beats() != 0) musicNodOk = false;

        // Only music-player executables are eligible; browsers and video
        // players must never trigger the feature even while they play audio.
        using musicnod::MusicNod;
        if (!MusicNod::isMusicExecutablePath(L"D:\\QQMusic\\QQMusic.exe") ||
            !MusicNod::isMusicExecutablePath(L"D:\\QQMusic\\QQMusicAgent.exe") ||
            !MusicNod::isMusicExecutablePath(L"C:\\Apps\\cloudmusic.exe") ||
            !MusicNod::isMusicExecutablePath(L"C:\\Apps\\KuGou.exe") ||
            !MusicNod::isMusicExecutablePath(L"C:\\Apps\\KwMusic.exe") ||
            !MusicNod::isMusicExecutablePath(L"C:\\Apps\\Spotify.exe") ||
            !MusicNod::isMusicExecutablePath(L"C:\\Apps\\foobar2000.exe") ||
            !MusicNod::isMusicExecutablePath(L"C:\\Apps\\AppleMusic.exe")) {
            musicNodOk = false;
        }
        if (MusicNod::isMusicExecutablePath(L"C:\\Apps\\chrome.exe") ||
            MusicNod::isMusicExecutablePath(L"C:\\Apps\\msedge.exe") ||
            MusicNod::isMusicExecutablePath(L"C:\\Apps\\vlc.exe") ||
            MusicNod::isMusicExecutablePath(L"C:\\Apps\\PotPlayerMini64.exe") ||
            MusicNod::isMusicExecutablePath(L"C:\\Apps\\wmplayer.exe") ||
            MusicNod::isMusicExecutablePath(L"C:\\Apps\\bilibili.exe") ||
            MusicNod::isMusicExecutablePath(L"C:\\Music\\random_app.exe")) {
            musicNodOk = false;
        }
    }

    bool timeOk = true;
    {
        // The long-press bubble was removed from the product UI in 1.1.12.
        // Keep its internal regression coverage enabled only for this test;
        app.longPressTime = true;

        std::wstring sampleText = L"12H34Min";
        app.timeBubbleHeld = false;
        if (!app.showTimeBubble(t, &sampleText) || !app.timeTipWin.visible()) {
            timeOk = false;
        } else {
            int opaque = 0;
            const uint32_t* tp = app.timeTipWin.bits();
            size_t tn = static_cast<size_t>(app.timeTipWin.width()) * app.timeTipWin.height();
            for (size_t i = 0; i < tn; ++i) if ((tp[i] >> 24) > 0) ++opaque;
            if (opaque < 200) timeOk = false;
            savePremulBgraAsPng(getExeDir() + L"\\build\\time-tip-selftest.png", tp,
                               app.timeTipWin.width(), app.timeTipWin.height(), true);
            app.hideTimeBubble();
        }

        // Exercise the complete long-press path with a simulated held left button.
        app.renderFrame(t);
        t += 16.0;
        RECT cw{};
        POINT hot{};
        bool hotFound = false;
        if (GetWindowRect(app.catWin.hwnd(), &cw)) {
            int ww = app.catWin.width(), hh = app.catWin.height();
            for (int yy = hh / 4; yy < hh * 3 / 4 && !hotFound; ++yy) {
                for (int xx = ww / 4; xx < ww * 3 / 4; ++xx) {
                    if ((app.catWin.bits()[static_cast<size_t>(yy) * ww + xx] >> 24) > 128) {
                        hot = {cw.left + xx, cw.top + yy};
                        hotFound = true;
                        break;
                    }
                }
            }
        }
        if (!hotFound) {
            timeOk = false;
        } else {
            app.simulatedLeftOverride = 1;
            app.mouseRing.push({WM_LBUTTONDOWN, hot, 0});
            double pressNow = t;
            app.handleMouseEvents(pressNow);
            if (!app.timePressCandidate) timeOk = false;
            app.pollPointer(hot, pressNow + kLongPressMs + 40.0);
            if (!app.timeTipWin.visible() || !app.timeBubbleHeld || app.timeBubbleText_ != L"0H0Min") timeOk = false;
            app.simulatedLeftOverride = 0;
            app.pollPointer(hot, pressNow + kLongPressMs + 80.0);
            if (app.timeBubbleHeld) timeOk = false;
            if (!app.timeTipWin.visible()) timeOk = false; // lingers after release
            app.updateTimeBubbleExpiry(pressNow + kLongPressMs + 80.0 + kTimeBubbleLingerMs + 10.0);
            if (app.timeTipWin.visible()) timeOk = false;
            app.simulatedLeftOverride = -1;

            // In fixed-cat mode, a long-press candidate must delay drag until
            // real movement; otherwise the time bubble could never appear.
            app.togglePin(pressNow + kLongPressMs + 100.0);
            double pinPressNow = pressNow + kLongPressMs + 200.0;
            if (!app.pinned || !app.hasPinAnchor) timeOk = false;
            app.simulatedLeftOverride = 1;
            app.mouseRing.push({WM_LBUTTONDOWN, hot, 0});
            app.handleMouseEvents(pinPressNow);
            if (!app.timePressCandidate || app.pinDragging) timeOk = false;
            double pinAnchorBefore = app.pinAnchorPhysX;
            POINT moved{hot.x + 20, hot.y};
            app.pollPointer(moved, pinPressNow + 30.0);
            if (!app.pinDragging || app.timePressCandidate || !(app.pinAnchorPhysX > pinAnchorBefore + 5.0))
                timeOk = false;
            app.simulatedLeftOverride = 0;
            app.pollPointer(moved, pinPressNow + 60.0);
            if (app.pinDragging) timeOk = false;
            app.togglePin(pinPressNow + 80.0);
            if (app.pinned) timeOk = false;
            app.simulatedLeftOverride = -1;
        }
        app.longPressTime = false;
    }

    bool taskbarTextOk = true;
    {
        std::wstring tempPath = getExeDir() + L"\\build\\selftest_taskbar_text.txt";
        DeleteFileW(tempPath.c_str());
        TaskbarTextWidget tw;
        if (!tw.create(hInst, tempPath)) {
            taskbarTextOk = false;
        } else {
            if (tw.visiblePref()) taskbarTextOk = false; // new custom text starts switched off
            tw.toggleVisible();
            tw.setBackground(TaskbarTextBackground::Acrylic);
            tw.update(true);
            tw.setBackground(TaskbarTextBackground::Frosted);
            tw.update(true);
            tw.setBackground(TaskbarTextBackground::Solid);
            tw.setSolidColor(4);
            tw.update(true);
            if (tw.solidColor() != L"#FFFFFF") taskbarTextOk = false;
            tw.setBackground(TaskbarTextBackground::Outline);
            tw.setOutlineWhite(true);
            tw.update(true);
            if (!tw.outlineWhite() || tw.background() != TaskbarTextBackground::Outline) taskbarTextOk = false;
            tw.setBackground(TaskbarTextBackground::Transparent);
            tw.update(true);
            if (tw.background() != TaskbarTextBackground::Transparent) taskbarTextOk = false;
            tw.setBackground(TaskbarTextBackground::Outline);
            tw.update(true);
            tw.toggleLocked();
            if (!tw.locked()) taskbarTextOk = false;

            TaskbarTextWidget reloaded;
            if (!reloaded.create(hInst, tempPath)) {
                taskbarTextOk = false;
            } else {
                if (!reloaded.visiblePref() || reloaded.background() != TaskbarTextBackground::Outline ||
                    !reloaded.outlineWhite() || reloaded.solidColor() != L"#FFFFFF" || !reloaded.locked())
                    taskbarTextOk = false;
                reloaded.destroy();
            }
            tw.destroy();
        }
        DeleteFileW(tempPath.c_str());

        // A fresh/unzipped version imports the previous taskbar-text state:
        // visibility, text, background and the saved taskbar offset.
        std::wstring legacyTextPath = getExeDir() + L"\\build\\selftest_taskbar_legacy.txt";
        std::wstring freshTextPath = getExeDir() + L"\\build\\selftest_taskbar_fresh.txt";
        DeleteFileW(legacyTextPath.c_str());
        DeleteFileW(freshTextPath.c_str());
        {
            std::ofstream f(std::filesystem::path(legacyTextPath), std::ios::binary | std::ios::trunc);
            f << "visible=1\nlocked=0\nstyle=outline\ntext=" << taskbarui::wideToUtf8(L"保存的旧文字")
              << "\ncolor=#FFD700\noutlinewhite=0\nfont=Microsoft YaHei UI\nfontpt=9.000000\n"
                 "bold=0\nitalic=0\noffsetx=321.500000\noffsety=\n";
        }
        TaskbarTextWidget imported;
        if (!imported.create(hInst, freshTextPath)) {
            taskbarTextOk = false;
        } else {
            if (!imported.mergeLegacyHistory({legacyTextPath}) || !imported.visiblePref() ||
                imported.background() != TaskbarTextBackground::Outline ||
                imported.text() != L"保存的旧文字" || imported.solidColor() != L"#FFD700" ||
                imported.locked()) {
                taskbarTextOk = false;
            }
            imported.destroy();
        }
        DeleteFileW(legacyTextPath.c_str());
        DeleteFileW(freshTextPath.c_str());
    }

    bool hideCatOk = true;
    {
        app.renderFrame(t);
        t += 16.0;
        if (!app.catWin.visible()) hideCatOk = false;
        app.hideCat = true;
        app.renderFrame(t);
        t += 16.0;
        if (app.catWin.visible() || app.yarnWin.visible()) hideCatOk = false;
        app.hideCat = false;
        app.updateSpriteSizes();
        app.renderFrame(t);
        t += 16.0;
        if (!app.catWin.visible()) hideCatOk = false;
    }

    PROCESS_MEMORY_COUNTERS_EX pmc{};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc));

    std::ofstream log(std::filesystem::path(getExeDir() + L"\\test.log"), std::ios::trunc);
    log << "status=ok"
        << " sprite=" << app.catWin.width() << "x" << app.catWin.height()
        << " dpi=" << app.dpiScale
        << " visible_pixels=" << visible
        << " click_through=" << (clickThrough ? "true" : "false")
        << " sleep_tier=" << sleepTier
        << " fs_detect=" << (fsTestOk ? "true" : "false")
        << " no_teleport=" << (noTeleportOk ? "true" : "false")
        << " max_step_dip=" << maxStepDip
        << " remap_ok=" << (remapOk ? "true" : "false")
        << " yarn_mode_ok=" << (yarnModeOk ? "true" : "false")
        << " yarn_z_ok=" << (yarnZOk ? "true" : "false")
        << " capture_hide_ok=" << (captureHideOk ? "true" : "false")
        << " prefs_ok=" << (prefsOk ? "true" : "false")
        << " pin_ok=" << (pinOk ? "true" : "false")
        << " cursor_distance_ok=" << (cursorDistanceOk ? "true" : "false")
        << " music_nod_ok=" << (musicNodOk ? "true" : "false")
        << " sleep_control_ok=" << (sleepControlOk ? "true" : "false")
        << " new_motion_ok=" << (newMotionOk ? "true" : "false")
        << " time_ok=" << (timeOk ? "true" : "false")
        << " fonts_ok=" << (fontsOk ? "true" : "false")
        << " fonts_loaded=" << loadedBundledFonts
        << " taskbar_text_ok=" << (taskbarTextOk ? "true" : "false")
        << " hide_cat_ok=" << (hideCatOk ? "true" : "false")
        << " dizzy_ok=" << (dizzyOk ? "true" : "false")
        << " gdi_delta=" << static_cast<long>(gdiAfter - gdiBefore)
        << " user_delta=" << static_cast<long>(usrAfter - usrBefore)
        << " private_kb=" << (pmc.PrivateUsage / 1024)
        << " working_set_kb=" << (pmc.WorkingSetSize / 1024)
        << "\n";

    if (!app.drawn || visible < 100 || !clickThrough || sleepTier != 2 || !fsTestOk ||
        !noTeleportOk || !remapOk || !yarnModeOk || !yarnZOk || !captureHideOk || !prefsOk || !pinOk || !timeOk ||
        !fontsOk || !taskbarTextOk || !hideCatOk || !dizzyOk || !cursorDistanceOk ||
        !musicNodOk || !sleepControlOk || !newMotionOk) return 3;
    return 0;
}

int runBench(HINSTANCE hInst, int seconds) {
    App app;
    app.hInst = hInst;
    app.selfTest = true;

    WNDCLASSW sc{};
    sc.lpfnWndProc = spriteWndProc;
    sc.hInstance = hInst;
    sc.lpszClassName = L"CatCursorSpriteBench";
    RegisterClassW(&sc);

    if (!app.catWin.create(hInst, sc.lpszClassName) || !app.yarnWin.create(hInst, sc.lpszClassName)) return 1;

    POINT center{GetSystemMetrics(SM_CXSCREEN) / 2, GetSystemMetrics(SM_CYSCREEN) / 2};
    app.updateMonitorFor(center);

    // Trim once after init
    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));

    double start = nowMs();
    double end = start + seconds * 1000.0;
    std::vector<double> renderTimes;
    renderTimes.reserve(static_cast<size_t>(seconds) * 140);
    int frames = 0;
    double cur = start;

    app.coat = cat::CatCoat::Orange; // worst-case coat (with tabby stripes + clip!)
    while ((cur = nowMs()) < end) {
        double phase = (cur - start) / 1000.0;
        POINT p{
            center.x + static_cast<LONG>(std::cos(phase * 2.5) * 360.0),
            center.y + static_cast<LONG>(std::sin(phase * 1.9) * 220.0)
        };
        double t0 = nowMs();
        app.pollPointer(p, t0);
        if (frames == 60) {
            app.beginYarn((p.x - app.monRect.left) / app.dpiScale, (p.y - app.monRect.top) / app.dpiScale);
        } else if (frames == 180) {
            app.releaseYarn(t0);
        }
        app.renderFrame(t0);
        double dtRender = nowMs() - t0;
        renderTimes.push_back(dtRender);
        frames++;

        // Pace to 120 Hz
        Sleep(7);
    }

    std::sort(renderTimes.begin(), renderTimes.end());
    double sum = 0;
    for (double v : renderTimes) sum += v;
    double avg = renderTimes.empty() ? 0 : sum / renderTimes.size();
    double p50 = renderTimes.empty() ? 0 : renderTimes[renderTimes.size() / 2];
    double p95 = renderTimes.empty() ? 0 : renderTimes[static_cast<size_t>(renderTimes.size() * 0.95)];
    double mx  = renderTimes.empty() ? 0 : renderTimes.back();

    PROCESS_MEMORY_COUNTERS_EX pmc{};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc));

    std::ofstream log(std::filesystem::path(getExeDir() + L"\\bench.log"), std::ios::trunc);
    log << "frames=" << frames
        << " avg_ms=" << avg
        << " p50_ms=" << p50
        << " p95_ms=" << p95
        << " max_ms=" << mx
        << " private_kb=" << (pmc.PrivateUsage / 1024)
        << " working_set_kb=" << (pmc.WorkingSetSize / 1024)
        << " peak_ws_kb=" << (pmc.PeakWorkingSetSize / 1024)
        << "\n";
    return 0;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    using SetDpiAwarenessFn = BOOL (WINAPI *)(HANDLE);
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll"))
    {
        auto setDpiAwareness = reinterpret_cast<SetDpiAwarenessFn>(
            GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        if (setDpiAwareness) setDpiAwareness(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-4)));
        else SetProcessDPIAware();
    }

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    auto freeArgs = [&]() { if (argv) LocalFree(argv); };

    if (argc >= 2 && wcscmp(argv[1], L"--restore") == 0) {
        freeArgs();
        return cat::LaserCursor::restore() ? 0 : 1;
    }
    if (argc >= 3 && wcscmp(argv[1], L"--guard") == 0) {
        DWORD pid = static_cast<DWORD>(_wtoi(argv[2]));
        freeArgs();
        return runGuard(pid);
    }
    if (argc >= 2 && wcscmp(argv[1], L"--self-test") == 0) {
        freeArgs();
        return runSelfTest(hInst);
    }
    if (argc >= 3 && wcscmp(argv[1], L"--render-samples") == 0) {
        std::wstring dir = argv[2];
        freeArgs();
        return runRenderSamples(dir);
    }
    if (argc >= 3 && wcscmp(argv[1], L"--render-cursors") == 0) {
        std::wstring outPath = argv[2];
        freeArgs();
        return runRenderCursors(outPath);
    }
    if (argc >= 2 && wcscmp(argv[1], L"--bench") == 0) {
        int sec = (argc >= 3) ? std::max(1, _wtoi(argv[2])) : 4;
        freeArgs();
        return runBench(hInst, sec);
    }
    freeArgs();

    // Single-instance mutex
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\CatCursor.Windows");
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (mutex) CloseHandle(mutex);
        return 2;
    }

    HRESULT comInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    loadBundledFonts();
    App app;
    g_app = &app;
    app.hInst = hInst;
    app.loadPrefs();
    app.musicNod.setEnabled(app.musicNodEnabled);
    syncAutoStartRegistration(); // visible in Task Manager > Startup apps, state mirrored
    app.pinMoveWakeMuted.store(app.pinned, std::memory_order_relaxed);
    app.taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");

    DWORD selfPid = GetCurrentProcessId();
    std::wstring evName = activeEventName(selfPid);
    std::wstring readyName = evName + L".Ready";
    app.activeEvent = CreateEventW(nullptr, TRUE, FALSE, evName.c_str());
    HANDLE hReady = CreateEventW(nullptr, TRUE, FALSE, readyName.c_str());

    // Register window classes
    WNDCLASSW mc{};
    mc.lpfnWndProc = msgWndProc;
    mc.hInstance = hInst;
    mc.lpszClassName = L"CatCursorMsgWnd";
    RegisterClassW(&mc);

    WNDCLASSW sc{};
    sc.lpfnWndProc = spriteWndProc;
    sc.hInstance = hInst;
    sc.lpszClassName = L"CatCursorSpriteWnd";
    RegisterClassW(&sc);

    app.msgHwnd = CreateWindowExW(0, mc.lpszClassName, L"CatCursor", 0, 0, 0, 0, 0, nullptr, nullptr, hInst, nullptr);
    if (!app.msgHwnd || !app.catWin.create(hInst, sc.lpszClassName) || !app.yarnWin.create(hInst, sc.lpszClassName) ||
        !app.timeTipWin.create(hInst, sc.lpszClassName)) {
        CloseHandle(hReady);
        CloseHandle(app.activeEvent);
        CloseHandle(mutex);
        return 1;
    }
    app.applyCaptureVisibility();

    // Custom taskbar text widget (own switch, text, style and file).
    std::wstring taskbarTextDataPath = getExeDir() + L"\\taskbar-text.txt";
    app.taskbarTextReady = app.taskbarText.create(hInst, taskbarTextDataPath);
    if (app.taskbarTextReady) {
        // A newly unzipped/renamed version starts without its own taskbar text.
        // Restore the last saved text, background and taskbar position from an
        // older version folder automatically.
        std::vector<std::wstring> legacyTaskbarTexts =
            findLegacyDataFile(L"taskbar-text.txt", taskbarTextDataPath);
        if (!legacyTaskbarTexts.empty()) app.taskbarText.mergeLegacyHistory(legacyTaskbarTexts);
    }

    // Spawn lightweight crash-recovery guard process
    {
        std::wstring cmd = L"\"" + getExePath() + L"\" --guard " + std::to_wstring(selfPid);
        std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
        cmdBuf.push_back(L'\0');
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            CloseHandle(hReady);
            CloseHandle(app.activeEvent);
            CloseHandle(mutex);
            return 1;
        }
        CloseHandle(pi.hThread);
        app.guardProc = pi.hProcess;
        if (WaitForSingleObject(hReady, 5000) != WAIT_OBJECT_0) {
            TerminateProcess(app.guardProc, 1);
            CloseHandle(app.guardProc);
            CloseHandle(hReady);
            CloseHandle(app.activeEvent);
            CloseHandle(mutex);
            return 1;
        }
        CloseHandle(hReady);
        app.guardWaitThread = CreateThread(nullptr, 0, guardWatcherProc, &app, 0, nullptr);
    }

    app.addTrayIcon();
    hideTrayIconInOverflow();
    SetTimer(app.msgHwnd, IDT_FULLSCREEN_CHECK, 500, nullptr);

    // High-resolution waitable timer (Windows 10 1803+ / Windows 11)
    app.waitTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!app.waitTimer) {
        app.waitTimer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }

    // Check if already in fullscreen/game at startup before hooking/replacing cursor
    app.autoPaused = app.autoPauseFullscreen ? isFullscreenOrGameActive() : false;
    if (app.autoPaused) {
        app.suspended = true;
        app.updateTrayTip(L"猫猫光标 · 全屏自动静默中");
    } else {
        if (!app.installMouseHook()) {
            app.closing = true;
            KillTimer(app.msgHwnd, IDT_FULLSCREEN_CHECK);
            app.removeTrayIcon();
            TerminateProcess(app.guardProc, 0);
            CloseHandle(app.guardProc);
            CloseHandle(app.activeEvent);
            CloseHandle(mutex);
            return 1;
        }
        POINT pt{};
        GetCursorPos(&pt);
        double tNow = nowMs();
        app.pollPointer(pt, tNow);
        app.renderFrame(tNow);
        app.armNextTimer(tNow);
    }
    app.refreshTaskbarText();

    // Shed one-time initialization pages
    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));

    // Event-driven high-res message + animation loop
    MSG msg{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        if (app.suspended) {
            if (GetMessageW(&msg, nullptr, 0, 0) <= 0) break;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }

        DWORD waitRes = MsgWaitForMultipleObjects(1, &app.waitTimer, FALSE, INFINITE, QS_ALLINPUT);
        if (waitRes == WAIT_OBJECT_0) {
            double now = nowMs();
            app.handleMouseEvents(now);
            POINT curPt{};
            GetCursorPos(&curPt);
            app.pollPointer(curPt, now);
            app.renderFrame(now);
            app.armNextTimer(now);
        }
    }

    // Clean teardown & restore cursor
    app.closing = true;
    KillTimer(app.msgHwnd, IDT_FULLSCREEN_CHECK);
    if (app.taskbarTextReady) {
        app.taskbarText.update(false);
        app.taskbarText.destroy();
        app.taskbarTextReady = false;
    }
    if (app.waitTimer) { CancelWaitableTimer(app.waitTimer); CloseHandle(app.waitTimer); }
    app.uninstallMouseHook();
    app.restoreCursor();
    cat::LaserCursor::cleanupCache();
    app.removeTrayIcon();
    app.timeTipWin.destroy();
    app.yarnWin.destroy();
    app.catWin.destroy();
    if (app.guardWaitThread) { CloseHandle(app.guardWaitThread); }
    if (app.guardProc) { CloseHandle(app.guardProc); }
    if (app.activeEvent) { CloseHandle(app.activeEvent); }
    app.musicNod.shutdown();
    if (SUCCEEDED(comInit)) CoUninitialize();
    CloseHandle(mutex);
    g_app = nullptr;
    return 0;
}
