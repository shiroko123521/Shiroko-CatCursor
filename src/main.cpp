#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>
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
#include "updater.h"
#include "control_bridge.h"
#if defined(_MSC_VER)
#pragma comment(lib, "gdiplus.lib")
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

// The Windows SDK's rpcndr.h defines small as char.
#ifdef small
#undef small
#endif

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "ws2_32.lib")

namespace {

constexpr UINT IDI_APPICON = 101;
constexpr UINT WM_APP_TRAY  = WM_APP + 1;
constexpr UINT WM_APP_MOUSE = WM_APP + 2;
constexpr UINT WM_APP_GUARD_DEAD = WM_APP + 3;
constexpr UINT WM_APP_WAKE  = WM_APP + 4;
constexpr UINT WM_APP_UPDATE = WM_APP + 5;
constexpr UINT WM_APP_BRIDGE = WM_APP + 6;
constexpr UINT_PTR IDT_HOTKEY_RELEASE = 3;
constexpr UINT kHotkeyIdBase = 0x5100;
constexpr int kHotkeyCount = 5;
enum class HotkeyAction : int { HideCat = 0, Pause = 1, Pin = 2, Raising = 3, OpenPanel = 4 };
constexpr const char* kHotkeyActionIds[kHotkeyCount] = {"hideCat", "pause", "pin", "raising", "panel"};
constexpr const wchar_t* kHotkeyRegistryNames[kHotkeyCount] = {
    L"HotkeyHideCat", L"HotkeyPause", L"HotkeyPin", L"HotkeyRaising", L"HotkeyOpenPanel",
};
#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif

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
constexpr UINT IDM_CREATIVE_WORKSHOP = 1065;
constexpr UINT IDM_AUTO_HIDE_TEXT_INPUT = 1066;
constexpr UINT IDM_TEXT_INPUT_TRANSLUCENT = 1067;
constexpr UINT IDM_TEXT_INPUT_FULL_HIDE = 1068;
constexpr UINT IDM_UPDATE_OFFICIAL = 1070;
constexpr UINT IDM_UPDATE_MIRROR = 1071;
constexpr UINT IDM_AUTO_UPDATE = 1072;
constexpr UINT IDM_OPEN_PANEL          = 1069;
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
constexpr UINT IDM_CAT_DIRECTION_BASE         = 1310; // cat placement relative to travel direction
constexpr UINT IDM_CAT_OFFSET_X_BASE          = 1480; // manual horizontal offset presets
constexpr UINT IDM_CAT_OFFSET_Y_BASE          = 1500; // manual vertical offset presets
constexpr int kCursorDistanceValues[]         = {0, 20, 40, 60, 80, 100, 120, 140};
constexpr int kCursorOffsetValues[]           = {-140, -120, -100, -80, -60, -40, -20, 0, 20, 40, 60, 80, 100, 120, 140};
constexpr UINT IDM_SLEEP_CANCELLED            = 1061;
constexpr UINT IDM_SLEEP_DELAY_BASE           = 1320;
constexpr int kSleepDelayValues[]             = {5, 15, 30, 60, 120, 300, 600}; // seconds
constexpr UINT IDM_CAT_OPACITY_BASE           = 1340;
constexpr int kCatOpacityValues[]             = {100, 90, 80, 70, 60, 50, 40, 30, 20, 10};
constexpr int kRaiseMaxLevel                  = 80;
constexpr int kRaiseBaseNeed                  = 50;
constexpr int kRaiseLevelNeedStep             = 6;
constexpr UINT IDM_RAISE_TOGGLE               = 1350;
constexpr UINT IDM_RAISE_FEED_BASE            = 1360;
constexpr UINT IDM_RAISE_PANEL_OPACITY_BASE   = 1380;
constexpr UINT IDM_RAISE_ACHIEVEMENT_BASE     = 1400;
constexpr UINT IDM_RAISE_DAILY_BASE           = 1420;
constexpr UINT IDM_RAISE_BACKUP               = 1430;
constexpr UINT IDM_RAISE_RESTORE              = 1431;
constexpr UINT IDM_RAISE_PIN_BASE             = 1440; // 1440 = none, +1.. = kRaiseDailyTasks index
constexpr int kRaisePanelOpacityValues[]      = {100, 80, 60, 40, 20}; // 100 = opaque, default 80
bool isRaisePanelOpacityOption(int value) {
    for (int option : kRaisePanelOpacityValues) {
        if (option == value) return true;
    }
    return false;
}

struct RaiseProgress {
    int level = 1;
    unsigned long long exp = 0;
    unsigned long long need = 50;
};

unsigned long long raiseNeedForLevel(int level) {
    if (level < 1) level = 1;
    if (level > kRaiseMaxLevel) level = kRaiseMaxLevel;
    // Gentle linear growth: Lv.80 costs 524 XP and reaching Lv.80 takes 22,436
    // total XP. At the intended daily pace (~375 XP/day) that is about 60 days.
    return static_cast<unsigned long long>(kRaiseBaseNeed) +
           static_cast<unsigned long long>(kRaiseLevelNeedStep) *
               static_cast<unsigned long long>(level - 1);
}

RaiseProgress raiseProgressFor(unsigned long long totalXp) {
    RaiseProgress p;
    while (p.level < kRaiseMaxLevel) {
        p.need = raiseNeedForLevel(p.level);
        if (totalXp < p.need) break;
        totalXp -= p.need;
        ++p.level;
    }
    p.need = raiseNeedForLevel(p.level);
    p.exp = (p.level >= kRaiseMaxLevel) ? p.need : std::min(totalXp, p.need);
    return p;
}

unsigned long long raiseTotalXpForMaxLevel() {
    unsigned long long total = 0;
    for (int lv = 1; lv < kRaiseMaxLevel; ++lv) total += raiseNeedForLevel(lv);
    return total;
}

struct RaiseFood {
    const wchar_t* name;
    unsigned long long exp;
    unsigned long long price;
};
constexpr RaiseFood kRaiseFoods[] = {
    {L"小鱼干", 5, 5},
    {L"猫条", 10, 8},
    {L"猫粮", 15, 10},
    {L"鸡肉冻干", 25, 15},
    {L"猫罐头", 40, 22},
    {L"三文鱼", 60, 30},
    {L"豪华猫饭", 100, 45},
    {L"帝王蟹腿", 240, 90},
};

struct RaiseTitle { int level; const wchar_t* name; };
constexpr RaiseTitle kRaiseTitles[] = {
    {1, L"初来乍到"}, {3, L"见习铲屎官"}, {5, L"毛线球学徒"}, {10, L"猫语初学者"},
    {20, L"资深猫奴"}, {30, L"小鱼干鉴赏家"}, {40, L"午睡研究员"},
    {50, L"猫毛收藏家"}, {60, L"御用铲屎官"}, {70, L"猫语十级学者"}, {80, L"传说级猫友"},
};
inline const wchar_t* raiseTitleFor(int level) {
    const wchar_t* name = kRaiseTitles[0].name;
    for (const auto& t : kRaiseTitles) if (level >= t.level) name = t.name;
    return name;
}

struct RaiseAchievementDef { const wchar_t* name; int kind; unsigned long long target; unsigned reward; };
constexpr RaiseAchievementDef kRaiseAchievements[] = {
    {L"第一口美味", 0, 1, 10},
    {L"小小美食家", 0, 10, 30},
    {L"投喂达人", 0, 50, 120},
    {L"一小时陪伴", 1, 3600000ULL, 20},
    {L"长情陪伴", 1, 36000000ULL, 120},
    {L"亲密伙伴", 2, 5, 50},
    {L"默契搭档", 2, 20, 150},
    {L"传说挚友", 2, 80, 500},
};

struct RaiseDailyDef { const wchar_t* name; int kind; unsigned long long target; unsigned reward; };
constexpr RaiseDailyDef kRaiseDailyTasks[] = {
    {L"今日投喂 1 次", 0, 1, 5},
    {L"今日投喂 3 次", 0, 3, 15},
    {L"今日陪伴 30 分钟", 1, 1800000ULL, 20},
    {L"今日投喂 5 次", 0, 5, 30},
    {L"今日陪伴 60 分钟", 1, 3600000ULL, 40},
};

// 16x16 hand-drawn pixel-art food icons. Fully transparent pixels use a zero ARGB quad;
// edges stay hard so the icons keep their pixel-art look at menu size.
static HBITMAP makeRaiseFoodIconBitmap(int kind) {
    static const char* const icons[8][16] = {
        {
            "................",
            "................",
            "................",
            "...KKKKKKKKKK...",
            "..KBBBBBBBBBBK..",
            ".KBBbBBBBbBBBK..",
            ".KBbBBBBBBbBBK..",
            ".KBBBBBBBBBBBBK.",
            ".KOOOOOOOOOOOOK.",
            "..KOOOOOOOOOOK..",
            "..KRRRRRRRRRRK..",
            "..KRRWWWWWWRRK..",
            "...KRRRRRRRRK...",
            "....KKKKKKKK....",
            "................",
            "................",
        },
        {
            "................",
            ".....KKKKKK.....",
            "....KYYYYYYK....",
            "....KOOOOPOK....",
            "....KOOPOOOK....",
            "....KOOOPOOK....",
            "....KOOOOPOK....",
            "....KPOOOOOK....",
            "....KOOOPOOK....",
            "....KOOOOPOK....",
            "....KRRRRRRK....",
            "....KRWWWRRK....",
            "....KRRRRRRK....",
            ".....KKKKKK.....",
            "................",
            "................",
        },
        {
            "................",
            "................",
            "......KKKKKK....",
            "....KKYYyYYyKK..",
            "..KKYYyYYyYYYyK.",
            "..KYYWKKYYYyYYK.",
            "KYYYYKKYKKYYYyYK",
            "KYYyYYKYYKyyYYYK",
            "KyyYYYYYyYYYYyK.",
            "..KyyYYyYYYyyK..",
            "...KKyYYYYyKK...",
            ".....KKyyKK.....",
            ".......KK.......",
            "................",
            "................",
            "................",
        },
        {
            "................",
            "................",
            "....KKKK........",
            "...KWWWWK..KKK..",
            "..KWWyyWWKKWWWK.",
            "..KWyyyyWKWWyyK.",
            "..KWyyyyWKWyyyK.",
            "..KWWyyWWKWWyWK.",
            "...KWWWWK.KWWWK.",
            "....KKKK...KKK..",
            "..KKK.KKKKK.....",
            "..KWWKKWWyyWK...",
            "..KWyyWWyyyyK...",
            "..KWWyyWWyyWK...",
            "...KWWWWWWWWK...",
            "....KKKKKKKK....",
        },
        {
            "................",
            ".....KKKKKK.....",
            "...KKGGGGGGKK...",
            "..KGGggggggGGK..",
            "..KgrrrrrrrrrK..",
            "..KGRRRRRRRRRK..",
            "..KGRROOORRRRK..",
            "..KGRROOOORRRK..",
            "..KGRROOORRRRK..",
            "..KGRRRRRRRRRK..",
            "..KggggggggggK..",
            "...KGGGGGGGGK...",
            "....KKKKKKKK....",
            "................",
            "................",
            "................",
        },
        {
            "................",
            "................",
            "....KKKKKKKK....",
            "...KNNNNNNNNK...",
            "..KNNnNNnNNnNK..",
            "..KNNNnNNnNNNK..",
            "..KNNnNNnNNnNK..",
            "..KNNNNNNNNNNK..",
            "...KNNnNNnNNK...",
            "...KNNNnNNnNK...",
            "....KNNNnNNK....",
            ".....KNNNNK.....",
            "......KKKK......",
            "................",
            "................",
            "................",
        },
        {
            "................",
            "................",
            "....KKKKKKKK....",
            "..KKYYYYYYYYKK..",
            "..KYYVVVBBBBYK..",
            "..KYYVVVBBBBYK..",
            "..KYYVVVOOBBYK..",
            "..KYYVVVOOBBYK..",
            "..KYYPPVVVVBBYK.",
            "..KYYPPPPVVBBYK.",
            "..KYYPPVVVVBBYK.",
            "..KYYYYYYYYYYK..",
            "...KGGGGGGGGK...",
            "....KKKKKKKK....",
            "................",
            "................",
        },
        {
            "................",
            "................",
            "..KK.....KK.....",
            "..KRRK..KRRK....",
            "..KRRRK.KRRRK...",
            "...KRRRKKRRRK...",
            "....KRRRRRRK....",
            ".....KRRRRRK....",
            "....KRRRRRRK....",
            "...KRRRRRRRRK...",
            "...KRRWWWWWRK...",
            "...KRWRRRRRRK...",
            "....KRRRRRRK....",
            ".....KKRRKK.....",
            ".......KK.......",
            "................",
        },
    };
    if (kind < 0 || kind >= 8) return nullptr;
    // kRaiseFoods is ordered from cheapest to most expensive; the drawings above
    // keep the original three-food order first (bowl, tube, fish).
    static const int artOrder[8] = {2, 1, 0, 3, 4, 5, 6, 7};
    kind = artOrder[kind];
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = 16; bi.bmiHeader.biHeight = -16;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp || !bits) { if (bmp) DeleteObject(bmp); return nullptr; }
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            uint32_t c = 0;
            switch (icons[kind][y][x]) {
                case 'K': c = 0xFF38271Fu; break;
                case 'B': c = 0xFFA46E42u; break;
                case 'b': c = 0xFF69432Au; break;
                case 'O': c = 0xFFEF9A3Fu; break;
                case 'o': c = 0xFFFFCD6Eu; break;
                case 'R': c = 0xFFD95753u; break;
                case 'r': c = 0xFFA43939u; break;
                case 'Y': c = 0xFFFCCF68u; break;
                case 'y': c = 0xFFDFA541u; break;
                case 'W': c = 0xFFFFF8E6u; break;
                case 'G': c = 0xFFAFC2CEu; break;
                case 'g': c = 0xFFE3EDF2u; break;
                case 'P': c = 0xFFF993ACu; break;
                case 'V': c = 0xFF77B168u; break;
                case 'N': c = 0xFFF8826Cu; break;
                case 'n': c = 0xFFFFBC9Fu; break;
                default: break;
            }
            static_cast<uint32_t*>(bits)[y * 16 + x] = c;
        }
    }
    return bmp;
}


static HBITMAP makeRaiseAchievementIconBitmap(int kind) {
    if (kind == 0) return makeRaiseFoodIconBitmap(0); // 小鱼干：第一口美味
    if (kind == 1) return makeRaiseFoodIconBitmap(2); // 猫碗：小小美食家
    static const char* const trophy[16] = {
        "................",
        "....KKKKKKKK....",
        "...KYYYYYYYYK...",
        "..KYYWYYYYYYyK..",
        "..KYYWYYYYYYyK..",
        "..KYYYYYYYYyyK..",
        "...KYYYYYYYYK...",
        "....KYYYYYYK....",
        ".....KYYYYK.....",
        "......KYYK......",
        ".......KK.......",
        "......KYYK......",
        ".....KRRRRK.....",
        "....KRRRRRRK....",
        "....KKKKKKKK....",
        "................",
    };
    static const char* const clock[16] = {
        "................",
        ".....KKKKKK.....",
        "...KKggggggKK...",
        "..KggWWggggggK..",
        "..KgWggggggggK..",
        ".KgggKKggggggK..",
        ".KgggKggggggggK.",
        ".KgggKgggggKKgK.",
        ".KgggKggggggggK.",
        ".KgggKKKKKggggK.",
        "..KggggggggggK..",
        "..KgggggggggK...",
        "...KKggggggKK...",
        ".....KKKKKK.....",
        "................",
        "................",
    };
    static const char* const hourglass[16] = {
        "................",
        "...KKKKKKKKKK...",
        "...KWWWWWWWWK...",
        "...KggggggggK...",
        "...KgYyYYyygK...",
        "....KgYyYYgK....",
        ".....KgYYgK.....",
        "......KYYK......",
        "......KYYK......",
        ".....KgYYgK.....",
        "....KgYyyYgK....",
        "...KggYyyYggK...",
        "...KggggggggK...",
        "...KWWWWWWWWK...",
        "...KKKKKKKKKK...",
        "................",
    };
    static const char* const heart[16] = {
        "................",
        "................",
        "...KKKK..KKKK...",
        "..KPPPPKKPPPPK..",
        "..KPPWPPPPPPPK..",
        "..KPPPPPPPPPPK..",
        "...KPPPPPPPPK...",
        "....KPPPPPPK....",
        ".....KPPPPK.....",
        "......KPPK......",
        ".......KK.......",
        "................",
        "................",
        "................",
        "................",
        "................",
    };
    static const char* const paw[16] = {
        "................",
        "................",
        "...KKK....KKK...",
        "..KNNNKKKKNNNK..",
        "..KNNNNNNNNNNK..",
        "..KNNWNNNNNNNK..",
        "...KNNNNNNNNK...",
        "....KKKKKKKK....",
        "...KKKKKKKKKK...",
        "..KNNNNNNNNNNK..",
        "..KNNNNNNNNNNK..",
        "...KNNNNNNNNK...",
        "....KKKKKKKK....",
        "................",
        "................",
        "................",
    };
    static const char* const crown[16] = {
        "................",
        "..K..K....K..K..",
        "..KK.KK..KK.KK..",
        "..KYKKYYKKYYYK..",
        "..KYYYYYYYYYYK..",
        "..KYYRYYYYRYYK..",
        "..KYYRYYYYRYYK..",
        "..KYYYYYYYYYYK..",
        "..KyYYYYYYYYyK..",
        "..KyyyyyyyyyyK..",
        "...KRRRRRRRRK...",
        "...KRRWRRRRRK...",
        "...KRRRRRRRRK...",
        "....KKKKKKKK....",
        "................",
        "................",
    };
    if (kind < 2 || kind >= 8) return nullptr;
    static const char* const* arts[6] = {trophy, clock, hourglass, heart, paw, crown};
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = 16; bi.bmiHeader.biHeight = -16;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp || !bits) { if (bmp) DeleteObject(bmp); return nullptr; }
    const char* const* art = arts[kind - 2];
    for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) {
        uint32_t c = 0;
        switch (art[y][x]) {
            case 'K': c = 0xFF38271Fu; break;
            case 'Y': c = 0xFFFCCF68u; break;
            case 'y': c = 0xFFDFA541u; break;
            case 'W': c = 0xFFFFF8E6u; break;
            case 'R': c = 0xFFD95753u; break;
            case 'P': c = 0xFFF993ACu; break;
            case 'g': c = 0xFFE3EDF2u; break;
            case 'N': c = 0xFFF8826Cu; break;
            default: break;
        }
        static_cast<uint32_t*>(bits)[y * 16 + x] = c;
    }
    return bmp;
}


bool isCursorDistanceOption(int value) {
    for (int option : kCursorDistanceValues) {
        if (option == value) return true;
    }
    return false;
}

bool isCursorOffsetOption(int value) {
    for (int option : kCursorOffsetValues) {
        if (option == value) return true;
    }
    return false;
}

int nearestCursorOffsetOption(double value) {
    int best = kCursorOffsetValues[0];
    for (int option : kCursorOffsetValues) {
        if (std::fabs(static_cast<double>(option) - value) <
            std::fabs(static_cast<double>(best) - value)) {
            best = option;
        }
    }
    return best;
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

enum class CursorDirectionMode : int {
    FollowBehind = 0, // trail the pointer motion (cat chases the mouse)
    FollowAhead  = 1, // lead the pointer motion (cat is chased by the mouse)
    FixedRight   = 2, // always to the right, independent of pointer motion
    ManualXY     = 3  // fixed four-way X/Y offset, independent of pointer motion
};

bool isCursorDirectionOption(int value) {
    return value >= static_cast<int>(CursorDirectionMode::FollowBehind) &&
           value <= static_cast<int>(CursorDirectionMode::ManualXY);
}

// Smooth direction-aware offset for "小猫距离光标".
//
// The cat starts on the right before the pointer has moved. Once the pointer is
// clearly moving, the offset heading rotates around the pointer (never through
// it) to trail or lead the motion. When the pointer stops, the heading holds its
// last direction, so a pause while selecting or copying does not make the cat
// hop to the other side. FixedRight always aims for the right-hand side.
struct CursorPlacementState {
    static constexpr double kStartSpeed   = 40.0;  // DIP/s: start following a moving pointer
    static constexpr double kStopSpeed    = 18.0;  // DIP/s: hysteresis before holding the last side
    static constexpr double kVelocityTau  = 0.060; // s: pointer-velocity smoothing
    static constexpr double kHeadingTau   = 0.045; // s: offset angular easing
    static constexpr double kMaxTurnRate  = 14.0;  // rad/s: cap so a reversal stays graceful
    static constexpr double kMaxRawSpeed  = 3000.0; // DIP/s: ignore absurd warp spikes
    static constexpr double kPi           = 3.14159265358979323846;

    bool hasSample = false;
    bool hasUpdate = false;
    double lastX = 0.0, lastY = 0.0;
    double lastSampleMs = 0.0, lastUpdateMs = 0.0;
    double velX = 0.0, velY = 0.0;       // smoothed pointer velocity, DIP/s
    bool steering = false;               // true while the pointer is clearly moving
    double headingX = 1.0, headingY = 0.0; // unit offset direction from the pointer

    void reset() {
        hasSample = false;
        hasUpdate = false;
        lastX = lastY = 0.0;
        lastSampleMs = lastUpdateMs = 0.0;
        velX = velY = 0.0;
        steering = false;
        headingX = 1.0;
        headingY = 0.0;
    }

    // Returns true when the effective offset changed enough to re-feed the controller.
    bool update(double x, double y, double nowMs, int distance, CursorDirectionMode mode) {
        if (distance <= 0) {
            reset();
            return false;
        }

        const double oldOffsetX = headingX * distance;
        const double oldOffsetY = headingY * distance;
        const double stepDt = hasUpdate
            ? std::clamp((nowMs - lastUpdateMs) / 1000.0, 0.0, 0.05)
            : 0.016;
        lastUpdateMs = nowMs;
        hasUpdate = true;

        if (!hasSample) {
            hasSample = true;
            lastX = x; lastY = y; lastSampleMs = nowMs;
            velX = velY = 0.0;
            steering = false;
        } else {
            const double sampleDt = (nowMs - lastSampleMs) / 1000.0;
            const double dx = x - lastX, dy = y - lastY;
            lastX = x; lastY = y;
            if (sampleDt > 0.12) {
                // Sleep / suspend gap: never infer motion from the stale jump.
                velX = velY = 0.0;
                steering = false;
            } else if (sampleDt > 0.0) {
                const double rawDt = std::max(sampleDt, 0.004);
                double rawVx = dx / rawDt, rawVy = dy / rawDt;
                const double rawSpeed = std::hypot(rawVx, rawVy);
                if (rawSpeed > kMaxRawSpeed) {
                    rawVx *= kMaxRawSpeed / rawSpeed;
                    rawVy *= kMaxRawSpeed / rawSpeed;
                }
                const double alpha = 1.0 - std::exp(-sampleDt / kVelocityTau);
                velX += (rawVx - velX) * alpha;
                velY += (rawVy - velY) * alpha;
            }
            lastSampleMs = nowMs;
        }

        const double speed = std::hypot(velX, velY);
        if (!steering && speed >= kStartSpeed) steering = true;
        else if (steering && speed <= kStopSpeed) steering = false;

        // Hold the current heading while still; only FixedRight keeps aiming right.
        double wantX = headingX, wantY = headingY;
        if (mode == CursorDirectionMode::FixedRight) {
            wantX = 1.0;
            wantY = 0.0;
        } else if (steering && speed > 1e-6) {
            wantX = velX / speed;
            wantY = velY / speed;
            if (mode == CursorDirectionMode::FollowBehind) {
                wantX = -wantX;
                wantY = -wantY;
            }
        }

        const double currentAngle = std::atan2(headingY, headingX);
        const double wantedAngle = std::atan2(wantY, wantX);
        const double delta = std::remainder(wantedAngle - currentAngle, 2.0 * kPi);
        double turn = delta * (1.0 - std::exp(-stepDt / kHeadingTau));
        const double maxTurn = kMaxTurnRate * stepDt;
        turn = std::clamp(turn, -maxTurn, maxTurn);
        const double nextAngle = currentAngle + turn;
        const double hx = std::cos(nextAngle), hy = std::sin(nextAngle);
        const double hlen = std::hypot(hx, hy);
        if (hlen > 1e-9) {
            headingX = hx / hlen;
            headingY = hy / hlen;
        }

        return std::hypot(headingX * distance - oldOffsetX,
                          headingY * distance - oldOffsetY) > 0.01;
    }
};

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
constexpr UINT_PTR IDT_TYPING_POLL = 2;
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
    void setVisible(bool value) {
        if (state_.visible == value) return;
        state_.visible = value;
        save();
    }
    void toggleLocked() {
        if (!state_.locked) captureCurrentOffset();
        state_.locked = !state_.locked;
        applyHitTestStyle();
        save();
    }
    void setLocked(bool value) {
        if (state_.locked == value) return;
        if (value) captureCurrentOffset();
        state_.locked = value;
        applyHitTestStyle();
        save();
    }
    void setText(const std::wstring& raw) {
        std::wstring value = raw;
        for (auto& c : value) {
            if (c == L'\r' || c == L'\n' || c == L'\t') c = L' ';
        }
        while (!value.empty() && value.back() == L' ') value.pop_back();
        while (!value.empty() && value.front() == L' ') value.erase(value.begin());
        if (value.empty()) value = TaskbarTextState{}.text;
        if (value.size() > 80) value.resize(80);
        if (value == state_.text) return;
        state_.text = value;
        save();
    }
    void setFont(const std::wstring& face, double pt, bool bold, bool italic) {
        std::wstring nextFace = face.empty() ? std::wstring(L"Microsoft YaHei UI") : face;
        double nextPt = std::clamp(pt, 6.0, 30.0);
        if (nextFace == state_.fontFace && std::fabs(nextPt - state_.fontPt) < 0.01 &&
            bold == state_.bold && italic == state_.italic) return;
        state_.fontFace = nextFace;
        state_.fontPt = nextPt;
        state_.bold = bold;
        state_.italic = italic;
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

// ---- Auto-start ------------------------------------------------------------
// This process requires elevation (requireAdministrator). A HKCU Run entry
// cannot elevate silently at sign-in, so auto-start is a per-user Task
// Scheduler logon task with HighestAvailable run level. The app is itself
// elevated and therefore can create/replace/delete that task. Legacy Run
// entries are migrated once and then removed so Windows never tries to elevate
// through Run and shows no secondary/blocked startup item.
constexpr wchar_t kRunKey[]   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValue[] = L"CatCursor";
constexpr wchar_t kStartupApprovedRunKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
constexpr wchar_t kAutoStartTaskName[] = L"CatCursor";
constexpr wchar_t kAutoStartTaskArg[] = L"--task";
std::atomic<int> g_autoStartTaskState{-1}; // -1 unknown, 0 off, 1 on
bool g_autoStartTestMode = false;          // set by hidden integration-test hook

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

bool runSchtasks(const std::wstring& arguments, DWORD& exitCode) {
    exitCode = 1;
    wchar_t systemDir[MAX_PATH]{};
    UINT n = GetSystemDirectoryW(systemDir, static_cast<UINT>(std::size(systemDir)));
    if (!n || n >= std::size(systemDir)) return false;
    const std::wstring exe = std::wstring(systemDir, n) + L"\\schtasks.exe";
    const std::wstring cmd = L"\"" + exe + L"\" " + arguments;
    std::vector<wchar_t> mutableCmd(cmd.begin(), cmd.end());
    mutableCmd.push_back(L'\0');
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), mutableCmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &si, &pi))
        return false;
    const DWORD wait = WaitForSingleObject(pi.hProcess, 15000);
    if (wait == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 2000);
    }
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    exitCode = code;
    return wait != WAIT_TIMEOUT;
}

bool autoStartTaskExists() {
    DWORD code = 1;
    const std::wstring args = L"/Query /TN \"" + std::wstring(kAutoStartTaskName) + L"\"";
    if (!runSchtasks(args, code)) return false;
    return code == 0;
}

bool deleteAutoStartTask() {
    DWORD code = 1;
    const std::wstring args = L"/Delete /TN \"" + std::wstring(kAutoStartTaskName) + L"\" /F";
    if (!runSchtasks(args, code)) return false;
    if (code == 0) return true;
    return !autoStartTaskExists();
}

std::wstring currentUserAccountName() {
    wchar_t user[256]{};
    DWORD userLen = static_cast<DWORD>(std::size(user));
    if (!GetUserNameW(user, &userLen)) return {};
    wchar_t domain[256]{};
    DWORD domainLen = GetEnvironmentVariableW(L"USERDOMAIN", domain, static_cast<DWORD>(std::size(domain)));
    if (domainLen > 0 && domainLen < std::size(domain))
        return std::wstring(domain, domainLen) + L"\\" + user;
    return user;
}

std::wstring xmlEscapeText(const std::wstring& input) {
    std::wstring out;
    out.reserve(input.size() + 16);
    for (wchar_t ch : input) {
        switch (ch) {
            case L'&': out += L"&amp;"; break;
            case L'<': out += L"&lt;"; break;
            case L'>': out += L"&gt;"; break;
            case L'"': out += L"&quot;"; break;
            case L'\'': out += L"&apos;"; break;
            default: out.push_back(ch); break;
        }
    }
    return out;
}

std::wstring buildAutoStartTaskXml(const std::wstring& exePath, const std::wstring& user) {
    const std::wstring xUser = xmlEscapeText(user);
    const std::wstring xExe = xmlEscapeText(exePath);
    std::wostringstream xml;
    xml << L"\uFEFF<?xml version=\"1.0\" encoding=\"UTF-16\"?>\n"
        << L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\n"
        << L"  <RegistrationInfo>\n"
        << L"    <Description>CatCursor cat pointer</Description>\n"
        << L"  </RegistrationInfo>\n"
        << L"  <Principals>\n"
        << L"    <Principal id=\"Author\">\n"
        << L"      <UserId>" << xUser << L"</UserId>\n"
        << L"      <LogonType>InteractiveToken</LogonType>\n"
        << L"      <RunLevel>HighestAvailable</RunLevel>\n"
        << L"    </Principal>\n"
        << L"  </Principals>\n"
        << L"  <Settings>\n"
        << L"    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>\n"
        << L"    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>\n"
        << L"    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>\n"
        << L"    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\n"
        << L"    <StartWhenAvailable>true</StartWhenAvailable>\n"
        << L"    <IdleSettings>\n"
        << L"      <StopOnIdleEnd>true</StopOnIdleEnd>\n"
        << L"      <RestartOnIdle>false</RestartOnIdle>\n"
        << L"    </IdleSettings>\n"
        << L"  </Settings>\n"
        << L"  <Triggers>\n"
        << L"    <LogonTrigger>\n"
        << L"      <UserId>" << xUser << L"</UserId>\n"
        << L"    </LogonTrigger>\n"
        << L"  </Triggers>\n"
        << L"  <Actions Context=\"Author\">\n"
        << L"    <Exec>\n"
        << L"      <Command>" << xExe << L"</Command>\n"
        << L"      <Arguments>" << kAutoStartTaskArg << L"</Arguments>\n"
        << L"    </Exec>\n"
        << L"  </Actions>\n"
        << L"</Task>\n";
    return xml.str();
}

bool installAutoStartTask() {
    const std::wstring user = currentUserAccountName();
    if (user.empty()) return false;
    wchar_t tempDir[MAX_PATH]{};
    const DWORD tempLen = GetTempPathW(static_cast<DWORD>(std::size(tempDir)), tempDir);
    if (!tempLen || tempLen >= std::size(tempDir)) return false;
    const std::wstring xmlPath = std::wstring(tempDir, tempLen) + L"CatCursor-startup-" +
        std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L".xml";
    const std::wstring xml = buildAutoStartTaskXml(getExePath(), user);
    HANDLE file = CreateFileW(xmlPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const DWORD bytes = static_cast<DWORD>(xml.size() * sizeof(wchar_t));
    DWORD written = 0;
    const BOOL wrote = WriteFile(file, xml.data(), bytes, &written, nullptr);
    CloseHandle(file);
    if (!wrote || written != bytes) {
        DeleteFileW(xmlPath.c_str());
        return false;
    }
    DWORD code = 1;
    const std::wstring args = L"/Create /TN \"" + std::wstring(kAutoStartTaskName) +
        L"\" /XML \"" + xmlPath + L"\" /F";
    const bool ran = runSchtasks(args, code);
    DeleteFileW(xmlPath.c_str());
    return ran && code == 0;
}

void removeLegacyAutoStartEntries() {
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, kRunValue);
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kStartupApprovedRunKey, kRunValue);
}

bool isAutoStartEnabled() {
    if (g_autoStartTestMode) return g_autoStartTaskState.load(std::memory_order_relaxed) == 1;
    int cached = g_autoStartTaskState.load(std::memory_order_relaxed);
    if (cached < 0) {
        cached = autoStartTaskExists() ? 1 : 0;
        g_autoStartTaskState.store(cached, std::memory_order_relaxed);
    }
    return cached == 1;
}

bool setAutoStart(bool enable) {
    if (g_autoStartTestMode) {
        g_autoStartTaskState.store(enable ? 1 : 0, std::memory_order_relaxed);
        return true;
    }
    const bool ok = enable ? installAutoStartTask() : deleteAutoStartTask();
    if (ok) {
        removeLegacyAutoStartEntries();
        g_autoStartTaskState.store(enable ? 1 : 0, std::memory_order_relaxed);
    }
    return ok;
}

// Migrate the old HKCU Run choice to a highest-privilege logon task once, then
// keep the task path in sync with this exe. A task that already exists with no
// legacy Run entry means auto-start was enabled by a previous task-based build.
void syncAutoStartRegistration() {
    if (g_autoStartTestMode) {
        if (g_autoStartTaskState.load(std::memory_order_relaxed) < 0)
            g_autoStartTaskState.store(0, std::memory_order_relaxed);
        return;
    }
    std::wstring existing;
    const bool hadRun = readAutoStartCommand(existing);
    if (hadRun) {
        bool disabled = false;
        const bool hadApproval = readStartupApprovedDisabled(disabled);
        const bool legacyEnabled = !existing.empty() && !(hadApproval && disabled);
        if (legacyEnabled) {
            if (installAutoStartTask()) {
                removeLegacyAutoStartEntries();
                g_autoStartTaskState.store(1, std::memory_order_relaxed);
            } else {
                g_autoStartTaskState.store(autoStartTaskExists() ? 1 : 0, std::memory_order_relaxed);
            }
        } else {
            const bool removed = deleteAutoStartTask();
            removeLegacyAutoStartEntries();
            g_autoStartTaskState.store(removed ? 0 : (autoStartTaskExists() ? 1 : 0),
                                       std::memory_order_relaxed);
        }
        return;
    }
    if (autoStartTaskExists()) {
        if (installAutoStartTask()) g_autoStartTaskState.store(1, std::memory_order_relaxed);
        else g_autoStartTaskState.store(0, std::memory_order_relaxed);
    } else {
        g_autoStartTaskState.store(0, std::memory_order_relaxed);
    }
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
UINT runGlassTrayPanel(App* app, HMENU root);
void runCreativeWorkshop(App* app);

struct BridgeRequest {
    std::string method, path, body, response;
    HANDLE done = nullptr;
};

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
    catbridge::Server controlBridge;
    std::string bridgeToken;
    std::string bridgeMessage;
    std::atomic<bool> bridgeStopping{false};

    MouseRing mouseRing;

    // Settings
    cat::CatCoat coat = cat::CatCoat::Calico;
    bool customCatEnabled = false;
    uint32_t customFur = 0xFFF4A24Bu, customPattern = 0xFFC45E1Au, customEye = 0xFFFFF3D6u;
    uint32_t customPupil = 0xFF2B1608u;
    int customPupilSize = 55;
    int customPatternStyle = 1; // 0 solid, 1 tabby, 2 cow patches, 3 calico patchwork
    int customTemplate = 0;
    int sizeVal = 78; // 55, 78, 116
    int cursorDistance = 0; // 0 = follow at the cursor; otherwise the cat keeps N DIP from it
    CursorDirectionMode cursorDirectionMode = CursorDirectionMode::FollowBehind;
    CursorPlacementState cursorPlacement;
    int cursorOffsetX = 0; // ManualXY: signed horizontal offset in DIP (+ = right)
    int cursorOffsetY = 0; // ManualXY: signed vertical offset in DIP (+ = down)
    int catOpacity = 100; // 10..100 percent, applied to the cat layer only
    bool raisingEnabled = false; // "养成模式": accrues time, money, feeding and affinity while on
    unsigned long long raiseActiveMs = 0;   // accumulated awake running time while enabled
    unsigned long long raiseLastWallMs = 0; // persisted system-wall timestamp for diagnostics
    unsigned long long raiseLastAwakeMs = 0; // session-only awake-time anchor (never persisted)
    unsigned long long raiseSavedWallMs = 0;
    unsigned long long raiseSpent = 0;      // yuan spent on food
    unsigned long long raiseTotalXp = 0;    // total affection experience earned
    unsigned raiseXpCoinCarry = 0;          // leftover 1 XP from 0.5 coins/XP overflow conversion
    unsigned long long raiseBonusMoney = 0; // achievement / daily task rewards
    unsigned long long raiseFeedTotal = 0;
    unsigned long long raiseFoodCounts[8]{};
    unsigned long long raiseAchievementMask = 0;
    unsigned long long raiseDailyActiveMs = 0;
    unsigned raiseDailyFeedCount = 0;
    unsigned raiseDailyMask = 0;
    unsigned raiseDailyDay = 0;
    int raisePinnedTask = -1;               // daily task pinned in the tray + desktop panel; -1 = none
    int raisePanelOpacity = 80;             // dashboard backdrop opacity %, default matches existing glass
    std::atomic<bool> raisingPanelShown{false}; // fixed-position dashboard is visible
    bool raiseHoldArmed = false;            // left button is down and waiting to become a long press
    double raiseHoldStartMs = 0.0;
    POINT raiseHoldOrigin{};
    double raisePanelRefreshMs = 0.0;
    double raisePanelFadeStartMs = 0.0;
    int raisePanelFadeAlpha = 255;
    bool raisePanelFading = false;
    bool raisePanelDismissArmed = false;    // opening hold has fully released; next click dismisses
    bool raisePanelPrevLeft = false;
    unsigned long long raisePanelLastSecond = ~0ULL, raisePanelLastBalance = ~0ULL, raisePanelLastXp = ~0ULL;
    int raisePanelLastPinned = -2;          // invalid sentinel so the first paint always includes the pinned strip
    std::atomic<bool> raisePanelDismissRequested{false};
    std::atomic<long> raisePanelClickX{-1}, raisePanelClickY{-1};
    RECT raiseFeedRects[8]{};
    bool raiseFeedLayoutValid = false;
    std::wstring raiseToastText;
    double raiseToastStartMs = 0.0, raiseToastUntilMs = 0.0;
    std::atomic<unsigned> observedMouseButtons{0}; // updated by the mouse hook; independent of window focus
    int raisePanelX = 0, raisePanelY = 0, raisePanelBaseW = 0, raisePanelBaseH = 0;
    std::vector<uint32_t> raisePanelBase;   // frosted background + pixel icons, reused without flicker
    bool raisePanelLightGlass = false;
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
    bool autoHideTextInput = true; // hide only while pointer is I-beam / focused control has text caret
    bool textInputHidden = false;
    int textInputHideMode = 0; // 0 = semi-transparent (30%), 1 = completely hidden
    bool autoUpdateEnabled = true;
    // Global shortcut bindings. "-" in a saved preference means "disabled".
    std::array<std::string, kHotkeyCount> hotkeyBindings = {
        "Ctrl+Alt+H", "Ctrl+Alt+P", "Ctrl+Alt+F", "Ctrl+Alt+R", "Ctrl+Alt+C",
    };
    std::array<bool, kHotkeyCount> hotkeyRegistered{};
    bool hotkeyCaptureActive = false;
    std::atomic<bool> updateBusy{false};
    std::atomic<int> updateLastResult{-2}; // -2 idle, 0 no update, 1 ready, 2 failed
    std::atomic<bool> updateInteractive{false};
    std::wstring updateReadyExe, updateReadyVersion;
    double textInputClearAtMs = 0.0;
    double nextTextInputProbeMs = 0.0;
    ULONGLONG lastTextKeyTickMs = 0; // Updated and read on the GUI thread.
    bool keyboardActivityRegistered = false;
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
        int raisingSetting = 0;
        if (f >> raisingSetting && (raisingSetting == 0 || raisingSetting == 1)) {
            raisingEnabled = raisingSetting != 0;
        }
        unsigned long long raisingValue = 0;
        if (f >> raisingValue) raiseActiveMs = raisingValue;
        if (f >> raisingValue) raiseLastWallMs = raisingValue;
        if (f >> raisingValue) raiseSpent = raisingValue;
        if (f >> raisingValue) raiseTotalXp = raisingValue;
        int panelOpacitySetting = 0;
        if (f >> panelOpacitySetting && isRaisePanelOpacityOption(panelOpacitySetting)) {
            raisePanelOpacity = panelOpacitySetting;
        }
        int autoHideTextSetting = 1;
        if (f >> autoHideTextSetting && (autoHideTextSetting == 0 || autoHideTextSetting == 1)) {
            autoHideTextInput = autoHideTextSetting != 0;
        }
        int textHideModeSetting = 0;
        if (f >> textHideModeSetting && (textHideModeSetting == 0 || textHideModeSetting == 1)) {
            textInputHideMode = textHideModeSetting;
        }
        int autoUpdateSetting = 1;
        if (f >> autoUpdateSetting && (autoUpdateSetting == 0 || autoUpdateSetting == 1)) autoUpdateEnabled = autoUpdateSetting != 0;
        int directionSetting = 0;
        if (f >> directionSetting && isCursorDirectionOption(directionSetting)) {
            cursorDirectionMode = static_cast<CursorDirectionMode>(directionSetting);
        }
        int offsetXSetting = 0;
        if (f >> offsetXSetting && isCursorOffsetOption(offsetXSetting)) {
            cursorOffsetX = offsetXSetting;
        }
        int offsetYSetting = 0;
        if (f >> offsetYSetting && isCursorOffsetOption(offsetYSetting)) {
            cursorOffsetY = offsetYSetting;
        }
        raiseXpCoinCarry = 0;
        unsigned long long coinCarrySetting = 0;
        if (f >> coinCarrySetting && coinCarrySetting <= 1) {
            raiseXpCoinCarry = static_cast<unsigned>(coinCarrySetting);
        }
        for (int i = 0; i < kHotkeyCount; ++i) {
            std::string token;
            if (!(f >> token)) break;
            if (token == "-") {
                hotkeyBindings[i].clear();
            } else {
                UINT mods = 0, vk = 0;
                std::string canonical;
                if (parseHotkeyBinding(token, mods, vk, &canonical)) hotkeyBindings[i] = canonical;
            }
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
          << catOpacity << "\n" // cat layer opacity percentage
          << (raisingEnabled ? 1 : 0) << "\n"
          << raiseActiveMs << "\n" << raiseLastWallMs << "\n"
          << raiseSpent << "\n" << raiseTotalXp << "\n"
          << raisePanelOpacity << "\n"
          << (autoHideTextInput ? 1 : 0) << "\n"
          << textInputHideMode << "\n"
        << (autoUpdateEnabled ? 1 : 0) << "\n"
        << static_cast<int>(cursorDirectionMode) << "\n"
        << cursorOffsetX << "\n"
        << cursorOffsetY << "\n"
        << raiseXpCoinCarry << "\n";
        for (const auto& binding : hotkeyBindings) {
            f << (binding.empty() ? std::string("-") : binding) << "\n";
        }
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
        if (readDword(L"AutoHideTextInput", v) && v <= 1) { autoHideTextInput = (v != 0); anyLoaded = true; }
        if (readDword(L"TextInputHideMode", v) && v <= 1) { textInputHideMode = static_cast<int>(v); anyLoaded = true; }
        if (readDword(L"AutoUpdateEnabled", v) && v <= 1) { autoUpdateEnabled = (v != 0); anyLoaded = true; }
        if (readDword(L"CursorDirection", v) && isCursorDirectionOption(static_cast<int>(v))) {
            cursorDirectionMode = static_cast<CursorDirectionMode>(v);
            anyLoaded = true;
        }
        if (readDword(L"CursorOffsetX", v) && isCursorOffsetOption(static_cast<int>(v))) {
            cursorOffsetX = static_cast<int>(v);
            anyLoaded = true;
        }
        if (readDword(L"CursorOffsetY", v) && isCursorOffsetOption(static_cast<int>(v))) {
            cursorOffsetY = static_cast<int>(v);
            anyLoaded = true;
        }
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
        auto readQword = [&](const wchar_t* name, unsigned long long& out) {
            DWORD64 q = 0; DWORD sz = sizeof(q), tp = 0;
            if (RegQueryValueExW(key, name, nullptr, &tp, reinterpret_cast<BYTE*>(&q), &sz) == ERROR_SUCCESS &&
                tp == REG_QWORD && sz == sizeof(q)) { out = q; return true; }
            return false;
        };
        unsigned long long q = 0;
        if (readQword(L"RaiseActiveMs", q)) { raiseActiveMs = q; anyLoaded = true; }
        if (readQword(L"RaiseLastWallMs", q)) { raiseLastWallMs = q; anyLoaded = true; }
        if (readQword(L"RaiseSpent", q)) { raiseSpent = q; anyLoaded = true; }
        if (readQword(L"RaiseTotalXp", q)) { raiseTotalXp = q; anyLoaded = true; }
        if (readDword(L"RaiseXpCoinCarry", v) && v <= 1) { raiseXpCoinCarry = v; anyLoaded = true; }
        if (readDword(L"RaisePanelOpacity", v) && isRaisePanelOpacityOption(static_cast<int>(v))) {
            raisePanelOpacity = static_cast<int>(v);
            anyLoaded = true;
        }
        if (readDword(L"RaisingEnabled", v) && v <= 1) { raisingEnabled = v != 0; anyLoaded = true; }
        if (!readDword(L"CursorPackVersion", v) || v < 1) {
            cursorStyle = cat::CursorStyle::LegacyPack;
        }
        for (int i = 0; i < kHotkeyCount; ++i) {
            DWORD sz = 0, tp = 0;
            if (RegQueryValueExW(key, kHotkeyRegistryNames[i], nullptr, &tp, nullptr, &sz) != ERROR_SUCCESS ||
                tp != REG_SZ || sz < sizeof(wchar_t) || sz > 1024) continue;
            std::wstring value(static_cast<size_t>(sz / sizeof(wchar_t)), L'\0');
            DWORD got = sz;
            if (RegQueryValueExW(key, kHotkeyRegistryNames[i], nullptr, &tp,
                                 reinterpret_cast<BYTE*>(value.data()), &got) != ERROR_SUCCESS) continue;
            while (!value.empty() && value.back() == L'\0') value.pop_back();
            const std::string utf8 = catbridge::wideToUtf8(value);
            if (utf8.empty() || utf8 == "-") {
                hotkeyBindings[i].clear();
            } else {
                UINT mods = 0, vk = 0;
                std::string canonical;
                if (parseHotkeyBinding(utf8, mods, vk, &canonical)) hotkeyBindings[i] = canonical;
            }
            anyLoaded = true;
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
        writeDword(L"AutoHideTextInput", autoHideTextInput ? 1u : 0u);
        writeDword(L"TextInputHideMode", static_cast<DWORD>(textInputHideMode));
        writeDword(L"AutoUpdateEnabled", autoUpdateEnabled ? 1u : 0u);
        writeDword(L"CursorDirection", static_cast<DWORD>(cursorDirectionMode));
        writeDword(L"CursorOffsetX", static_cast<DWORD>(cursorOffsetX));
        writeDword(L"CursorOffsetY", static_cast<DWORD>(cursorOffsetY));
        writeDword(L"CursorDistance", static_cast<DWORD>(cursorDistance));
        writeDword(L"MusicNod", musicNodEnabled ? 1u : 0u);
        writeDword(L"SleepDelay", static_cast<DWORD>(sleepDelay));
        writeDword(L"SleepCancelled", sleepCancelled ? 1u : 0u);
        writeDword(L"CatOpacity", static_cast<DWORD>(catOpacity));
        writeDword(L"RaisingEnabled", raisingEnabled ? 1u : 0u);
        auto writeQword = [&](const wchar_t* name, unsigned long long val) {
            if (RegSetValueExW(key, name, 0, REG_QWORD, reinterpret_cast<const BYTE*>(&val), sizeof(val)) != ERROR_SUCCESS)
                ok = false;
        };
        writeQword(L"RaiseActiveMs", raiseActiveMs);
        writeQword(L"RaiseLastWallMs", raiseLastWallMs);
        writeQword(L"RaiseSpent", raiseSpent);
        writeQword(L"RaiseTotalXp", raiseTotalXp);
        writeDword(L"RaiseXpCoinCarry", static_cast<DWORD>(raiseXpCoinCarry));
        writeDword(L"RaisePanelOpacity", static_cast<DWORD>(raisePanelOpacity));
        writeDword(L"LongPressTime", 0u); // retired in 1.1.12
        writeDword(L"CursorPackVersion", 1u);
        auto writeString = [&](const wchar_t* name, const std::wstring& value) {
            if (RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                               static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))) != ERROR_SUCCESS) {
                ok = false;
            }
        };
        for (int i = 0; i < kHotkeyCount; ++i) {
            std::wstring value = hotkeyBindings[i].empty() ? L"-" : catbridge::utf8ToWide(hotkeyBindings[i]);
            writeString(kHotkeyRegistryNames[i], value);
        }
        RegCloseKey(key);
        return ok;
    }

    // Raising progress is additionally kept in a per-user file outside every
    // version folder. It survives unzipping a newer version into a new folder
    // and is authoritative for progress on startup.
    std::wstring raiseProgressStorePath() const {
        wchar_t base[MAX_PATH * 4]{};
        DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, static_cast<DWORD>(std::size(base)));
        if (!n || n >= std::size(base)) n = GetEnvironmentVariableW(L"APPDATA", base, static_cast<DWORD>(std::size(base)));
        std::wstring root;
        if (n > 0 && n < std::size(base)) root.assign(base, n);
        if (root.empty()) return {};
        std::wstring dir = root + L"\\Shiroko-CatCursor";
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(dir), ec);
        return dir + L"\\raising-progress.ini";
    }

    bool saveRaiseProgressStore(const std::wstring& explicitPath = L"") const {
        std::wstring path = explicitPath.empty() ? raiseProgressStorePath() : explicitPath;
        if (path.empty()) return false;
        std::wstring tmp = path + L".tmp";
        {
            std::ofstream f(std::filesystem::path(tmp), std::ios::binary | std::ios::trunc);
            if (!f) return false;
            f << "schema=1\n"
              << "raising_enabled=" << (raisingEnabled ? 1 : 0) << "\n"
              << "active_ms=" << raiseActiveMs << "\n"
              << "last_wall_ms=" << raiseLastWallMs << "\n"
              << "spent=" << raiseSpent << "\n"
              << "total_xp=" << raiseTotalXp << "\n"
              << "xp_coin_carry=" << raiseXpCoinCarry << "\n"
              << "panel_opacity=" << raisePanelOpacity << "\n"
              << "bonus_money=" << raiseBonusMoney << "\n"
              << "feed_total=" << raiseFeedTotal << "\n"
              << "achievement_mask=" << raiseAchievementMask << "\n"
              << "daily_day=" << raiseDailyDay << "\n"
              << "daily_mask=" << raiseDailyMask << "\n"
              << "daily_active_ms=" << raiseDailyActiveMs << "\n"
              << "daily_feed_count=" << raiseDailyFeedCount << "\n"
              << "pinned_task=" << (raisePinnedTask + 1) << "\n"; // 0 = none, 1..N = task index + 1
            for (size_t i = 0; i < std::size(raiseFoodCounts); ++i)
                f << "food_count_" << i << "=" << raiseFoodCounts[i] << "\n";
            f.flush();
            if (!f.good()) { f.close(); DeleteFileW(tmp.c_str()); return false; }
        }
        if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(tmp.c_str());
            return false;
        }
        return true;
    }

    bool loadRaiseProgressStore(const std::wstring& explicitPath = L"") {
        std::wstring path = explicitPath.empty() ? raiseProgressStorePath() : explicitPath;
        if (path.empty()) return false;
        std::ifstream f(std::filesystem::path(path), std::ios::binary);
        if (!f) return false;
        auto parseU64 = [](const std::string& v, unsigned long long& out) {
            if (v.empty() || v.size() > 20) return false;
            for (char c : v) if (c < '0' || c > '9') return false;
            out = std::strtoull(v.c_str(), nullptr, 10);
            return true;
        };
        unsigned long long schema = 0, enabled = 0, active = 0, lastWall = 0, spent = 0, xp = 0, opacity = 80;
        unsigned long long bonus = 0, feedTotal = 0, achMask = 0, dailyActive = 0, foodCounts[8]{};
        unsigned long long coinCarry = 0;
        unsigned dailyDay = 0, dailyMask = 0, dailyFed = 0;
        int pinnedTask = -1; // absent (older saves) or invalid -> no pinned task
        bool haveSchema = false, haveEnabled = false, haveActive = false, haveLast = false;
        bool haveSpent = false, haveXp = false;
        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = line.substr(0, eq), val = line.substr(eq + 1);
            unsigned long long parsed = 0;
            if (!parseU64(val, parsed)) continue;
            if (key == "schema") { schema = parsed; haveSchema = true; }
            else if (key == "raising_enabled" && parsed <= 1) { enabled = parsed; haveEnabled = true; }
            else if (key == "active_ms") { active = parsed; haveActive = true; }
            else if (key == "last_wall_ms") { lastWall = parsed; haveLast = true; }
            else if (key == "spent") { spent = parsed; haveSpent = true; }
            else if (key == "total_xp") { xp = parsed; haveXp = true; }
            else if (key == "xp_coin_carry" && parsed <= 1) coinCarry = parsed;
            else if (key == "panel_opacity" && isRaisePanelOpacityOption(static_cast<int>(parsed))) opacity = parsed;
            else if (key == "bonus_money") bonus = parsed;
            else if (key == "feed_total") feedTotal = parsed;
            else if (key == "achievement_mask") achMask = parsed;
            else if (key == "daily_day") dailyDay = static_cast<unsigned>(parsed);
            else if (key == "daily_mask") dailyMask = static_cast<unsigned>(parsed);
            else if (key == "daily_active_ms") dailyActive = parsed;
            else if (key == "daily_feed_count") dailyFed = static_cast<unsigned>(parsed);
            else if (key == "pinned_task") {
                pinnedTask = (parsed >= 1 && parsed <= std::size(kRaiseDailyTasks))
                    ? static_cast<int>(parsed) - 1 : -1;
            }
            else if (key.rfind("food_count_", 0) == 0) {
                size_t index = static_cast<size_t>(std::strtoull(key.c_str() + 11, nullptr, 10));
                if (index < std::size(foodCounts)) foodCounts[index] = parsed;
            }
        }
        if (!haveSchema || schema != 1 || !haveEnabled || !haveActive || !haveLast || !haveSpent || !haveXp)
            return false;
        raisingEnabled = enabled != 0;
        raiseActiveMs = active;
        raiseLastWallMs = lastWall;
        raiseSpent = spent;
        raiseTotalXp = xp;
        raiseXpCoinCarry = static_cast<unsigned>(coinCarry);
        raisePanelOpacity = static_cast<int>(opacity);
        raiseBonusMoney = bonus;
        raiseFeedTotal = feedTotal;
        std::copy(std::begin(foodCounts), std::end(foodCounts), std::begin(raiseFoodCounts));
        raiseAchievementMask = achMask;
        raiseDailyActiveMs = dailyActive;
        raiseDailyMask = dailyMask;
        raiseDailyFeedCount = dailyFed;
        raiseDailyDay = dailyDay;
        raisePinnedTask = pinnedTask;
        raiseSavedWallMs = 0;
        return true;
    }

    // Portable preferences.txt beside the exe always wins; HKCU\\Software\\CatCursor acts as a zero-file
    // backup so read-only folders, Defender Controlled Folder Access, or running from a zip never loses settings.
    void loadPrefs() {
        longPressTime = false; // the long-press time-bubble feature was removed in 1.1.12
        if (!loadPrefsFromFile(prefsPath())) {
            loadPrefsFromRegistry();
        }
        // First run after this durable store is introduced: export whatever
        // progress the old local/registry settings already contained.
        if (!loadRaiseProgressStore()) saveRaiseProgressStore();
        loadCustomCatDesign();
    }

    std::wstring customCatStorePath() const {
        std::wstring mainPath = raiseProgressStorePath();
        if (mainPath.empty()) return {};
        size_t slash = mainPath.find_last_of(L"\\/");
        return mainPath.substr(0, slash + 1) + L"custom-cat.ini";
    }
    bool saveCustomCatDesign() const {
        std::wstring path = customCatStorePath();
        if (path.empty()) return false;
        std::ofstream f(std::filesystem::path(path), std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << "CATCOLOR2\n" << (customCatEnabled ? 1 : 0) << "\n" << customTemplate << "\n"
          << std::hex << customFur << "\n" << customPattern << "\n" << customEye << "\n"
          << customPupil << "\n" << std::dec << customPupilSize << "\n" << customPatternStyle << "\n";
        f.flush();
        return f.good();
    }
    bool loadCustomCatDesign() {
        std::ifstream f(std::filesystem::path(customCatStorePath()), std::ios::binary);
        if (!f) return false;
        std::string header; int enabled = 0;
        if (!std::getline(f, header) || (header != "CATCOLOR2" && header != "CATCOLOR1") || !(f >> enabled)) return false;
        int tmpl = 0; uint32_t fur = 0, pattern = 0, eye = 0, pupil = 0;
        int pupilSize = 55, style = 1;
        if (!(f >> tmpl >> std::hex >> fur >> pattern >> eye)) return false;
        if (header == "CATCOLOR2") {
            if (!(f >> pupil >> std::dec >> pupilSize >> style)) return false;
        }
        if (tmpl < 0 || tmpl > 5) tmpl = 0;
        if (pupilSize < 15 || pupilSize > 100) pupilSize = 55;
        if (style < 0 || style > 3) style = 1;
        customTemplate = tmpl;
        customFur = 0xFF000000u | (fur & 0xFFFFFFu);
        customPattern = 0xFF000000u | (pattern & 0xFFFFFFu);
        customEye = header == "CATCOLOR1" ? 0xFFFFF3D6u : (0xFF000000u | (eye & 0xFFFFFFu));
        customPupil = header == "CATCOLOR2" ? (0xFF000000u | (pupil & 0xFFFFFFu)) : 0xFF2B1608u;
        customPupilSize = pupilSize;
        customPatternStyle = style;
        customCatEnabled = enabled != 0;
        return true;
    }

    void savePrefs() const {
        if (selfTest) return;
        savePrefsToFile(prefsPath());
        savePrefsToRegistry();
        saveRaiseProgressStore();
        saveCustomCatDesign();
    }

    static bool parseHotkeyBinding(const std::string& text, UINT& mods, UINT& vk,
                                   std::string* canonical = nullptr) {
        if (text.empty() || text.size() > 64) return false;
        bool ctrl = false, alt = false, shift = false, haveKey = false;
        std::string key;
        size_t start = 0;
        while (true) {
            const size_t plus = text.find('+', start);
            std::string token = text.substr(start, plus == std::string::npos ? std::string::npos : plus - start);
            if (token.empty()) return false;
            for (char& ch : token) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            if (token == "CTRL" || token == "CONTROL") {
                if (ctrl) return false;
                ctrl = true;
            } else if (token == "ALT") {
                if (alt) return false;
                alt = true;
            } else if (token == "SHIFT") {
                if (shift) return false;
                shift = true;
            } else {
                if (haveKey) return false;
                if (token.size() == 1 &&
                    ((token[0] >= 'A' && token[0] <= 'Z') || (token[0] >= '0' && token[0] <= '9'))) {
                    key = token;
                    haveKey = true;
                } else if (token.size() >= 2 && token[0] == 'F') {
                    int number = 0;
                    for (size_t i = 1; i < token.size(); ++i) {
                        if (token[i] < '0' || token[i] > '9') return false;
                        number = number * 10 + (token[i] - '0');
                        if (number > 24) return false;
                    }
                    if (number < 1) return false;
                    key = token;
                    haveKey = true;
                } else {
                    return false;
                }
            }
            if (plus == std::string::npos) break;
            start = plus + 1;
        }
        if (!haveKey || (!ctrl && !alt && !shift)) return false;
        UINT m = 0;
        if (ctrl) m |= MOD_CONTROL;
        if (alt) m |= MOD_ALT;
        if (shift) m |= MOD_SHIFT;
        UINT v = 0;
        if (key[0] == 'F' && key.size() > 1) {
            const int number = std::atoi(key.c_str() + 1);
            v = static_cast<UINT>(VK_F1 + number - 1);
        } else {
            v = static_cast<UINT>(key[0]);
        }
        mods = m;
        vk = v;
        if (canonical) {
            std::string out;
            if (ctrl) out += "Ctrl";
            if (alt) {
                if (!out.empty()) out += "+";
                out += "Alt";
            }
            if (shift) {
                if (!out.empty()) out += "+";
                out += "Shift";
            }
            *canonical = out + "+" + key;
        }
        return true;
    }

    bool registerHotkeyAt(size_t index) {
        if (index >= static_cast<size_t>(kHotkeyCount)) return false;
        hotkeyRegistered[index] = false;
        if (selfTest || closing || hotkeyCaptureActive || !msgHwnd) return false;
        UINT mods = 0, vk = 0;
        if (!parseHotkeyBinding(hotkeyBindings[index], mods, vk)) return false;
        if (!RegisterHotKey(msgHwnd, kHotkeyIdBase + static_cast<UINT>(index), mods | MOD_NOREPEAT, vk)) return false;
        hotkeyRegistered[index] = true;
        return true;
    }
    void unregisterHotkeyAt(size_t index) {
        if (index >= static_cast<size_t>(kHotkeyCount)) return;
        if (msgHwnd) UnregisterHotKey(msgHwnd, kHotkeyIdBase + static_cast<UINT>(index));
        hotkeyRegistered[index] = false;
    }
    void unregisterAllHotkeys() {
        for (size_t i = 0; i < static_cast<size_t>(kHotkeyCount); ++i) unregisterHotkeyAt(i);
    }
    void registerAllHotkeys() {
        for (size_t i = 0; i < static_cast<size_t>(kHotkeyCount); ++i) registerHotkeyAt(i);
    }

    void setHotkeyCapture(bool active) {
        if (selfTest) return;
        if (active) {
            if (!hotkeyCaptureActive) {
                unregisterAllHotkeys();
                hotkeyCaptureActive = true;
            }
            if (msgHwnd) SetTimer(msgHwnd, IDT_HOTKEY_RELEASE, 60000, nullptr);
        } else if (hotkeyCaptureActive) {
            hotkeyCaptureActive = false;
            if (msgHwnd) KillTimer(msgHwnd, IDT_HOTKEY_RELEASE);
            registerAllHotkeys();
        }
    }

    void changeHotkey(size_t index, const std::string& requested) {
        if (index >= static_cast<size_t>(kHotkeyCount)) {
            bridgeMessage = "无效的快捷键";
            return;
        }
        const std::string previous = hotkeyBindings[index];
        unregisterAllHotkeys();
        if (hotkeyCaptureActive) {
            hotkeyCaptureActive = false;
            if (msgHwnd) KillTimer(msgHwnd, IDT_HOTKEY_RELEASE);
        }
        if (requested.empty()) {
            hotkeyBindings[index].clear();
            registerAllHotkeys();
            savePrefs();
            bridgeMessage = "快捷键已清除";
            return;
        }
        UINT mods = 0, vk = 0;
        std::string canonical;
        if (!parseHotkeyBinding(requested, mods, vk, &canonical)) {
            registerAllHotkeys();
            bridgeMessage = "仅支持 Ctrl、Alt、Shift 搭配 A–Z、0–9 或 F1–F24";
            return;
        }
        for (size_t i = 0; i < static_cast<size_t>(kHotkeyCount); ++i) {
            if (i != index && hotkeyBindings[i] == canonical) {
                registerAllHotkeys();
                bridgeMessage = "该快捷键已被其他功能使用";
                return;
            }
        }
        hotkeyBindings[index] = canonical;
        registerAllHotkeys();
        if (!hotkeyRegistered[index]) {
            hotkeyBindings[index] = previous;
            registerAllHotkeys();
            bridgeMessage = "快捷键已被其他程序占用";
            return;
        }
        savePrefs();
        bridgeMessage = "快捷键已保存";
    }

    void handleGlobalHotkey(WPARAM id) {
        if (selfTest || closing || hotkeyCaptureActive) return;
        const int index = static_cast<int>(id) - static_cast<int>(kHotkeyIdBase);
        if (index < 0 || index >= kHotkeyCount) return;
        static constexpr UINT commands[kHotkeyCount] = {
            IDM_HIDE_CAT, IDM_TOGGLE, IDM_PIN_CAT, IDM_RAISE_TOGGLE, IDM_OPEN_PANEL,
        };
        if (msgHwnd) PostMessageW(msgHwnd, WM_COMMAND, MAKEWPARAM(commands[index], 0), 0);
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

    std::wstring controlPanelRoot() const {
        const std::wstring exeDir = getExeDir();
        const wchar_t* relativeCandidates[] = {
            L"\\control-panel",
            L"\\control-panel-preview",
        };
        for (const wchar_t* rel : relativeCandidates) {
            std::wstring dir = exeDir + rel;
            std::wstring index = dir + L"\\index.html";
            if (GetFileAttributesW(index.c_str()) != INVALID_FILE_ATTRIBUTES) return dir;
        }
        return {};
    }

    static std::string bridgeErrorJson(const std::string& text) {
        return std::string("{\"ok\":false,\"error\":") + catbridge::jsonString(text) + "}";
    }

    bool startControlPanelBridge() {
        if (controlBridge.running()) return true;
        std::wstring root = controlPanelRoot();
        if (root.empty()) return false;
        bridgeToken = catbridge::makeToken();
        return controlBridge.start(root, bridgeToken, [this](const std::string& method, const std::string& path, const std::string& body) {
            return dispatchBridgeRequest(method, path, body);
        });
    }

    std::string dispatchBridgeRequest(const std::string& method, const std::string& path, const std::string& body) {
        if (!msgHwnd || bridgeStopping.load(std::memory_order_acquire)) return bridgeErrorJson("window unavailable");
        auto* req = new BridgeRequest{method, path, body, {}, CreateEventW(nullptr, TRUE, FALSE, nullptr)};
        if (!req->done) { delete req; return bridgeErrorJson("event unavailable"); }
        if (!PostMessageW(msgHwnd, WM_APP_BRIDGE, 0, reinterpret_cast<LPARAM>(req))) {
            CloseHandle(req->done);
            delete req;
            return bridgeErrorJson("window unavailable");
        }
        DWORD waited = WaitForSingleObject(req->done, 5000);
        std::string out = waited == WAIT_OBJECT_0 ? req->response : bridgeErrorJson("request timed out");
        if (waited == WAIT_OBJECT_0) {
            CloseHandle(req->done);
            delete req;
        }
        return out;
    }

    static bool bridgeHexColor(const std::string& raw, uint32_t& out) {
        std::string s = raw;
        if (!s.empty() && s[0] == '#') s.erase(s.begin());
        if (s.size() != 6) return false;
        unsigned value = 0;
        for (char c : s) {
            int d = catbridge::hexDigit(c);
            if (d < 0) return false;
            value = (value << 4) | static_cast<unsigned>(d);
        }
        out = 0xFF000000u | value;
        return true;
    }

    static std::string bridgeColorHex(uint32_t color) {
        char buf[8]{};
        std::snprintf(buf, sizeof(buf), "#%02X%02X%02X",
                      (color >> 16) & 0xFFu, (color >> 8) & 0xFFu, color & 0xFFu);
        return buf;
    }

    bool backupRaiseProgressQuiet() {
        if (raisingEnabled) updateRaiseClock(false);
        return saveRaiseProgressStore(raiseBackupPath());
    }

    bool restoreRaiseProgressQuiet() {
        if (!loadRaiseProgressStore(raiseBackupPath())) return false;
        anchorRaiseClockNow();
        hideTimeBubble();
        savePrefs();
        return true;
    }

    std::string stateJson() {
        if (raisingEnabled) updateRaiseClock(false);
        ensureRaiseDay();
        auto B = [](bool v) { return std::string(v ? "true" : "false"); };
        auto H = [](uint32_t c) { return bridgeColorHex(c); };
        std::ostringstream o;
        o << "{\"ok\":true";
        o << ",\"native\":true";
        o << ",\"version\":" << catbridge::jsonWide(catup::CURRENT_VERSION);
        o << ",\"coat\":" << catbridge::jsonString(coatNameStr());
        o << ",\"customCatEnabled\":" << B(customCatEnabled);
        o << ",\"customFur\":" << catbridge::jsonString(H(customFur));
        o << ",\"customPattern\":" << catbridge::jsonString(H(customPattern));
        o << ",\"customEye\":" << catbridge::jsonString(H(customEye));
        o << ",\"customPupil\":" << catbridge::jsonString(H(customPupil));
        o << ",\"customPupilSize\":" << customPupilSize;
        o << ",\"customPatternStyle\":" << customPatternStyle;
        o << ",\"customTemplate\":" << customTemplate;
        o << ",\"sizeVal\":" << sizeVal;
        o << ",\"sizeIndex\":" << (sizeVal <= 55 ? 1 : (sizeVal <= 78 ? 2 : 3));
        o << ",\"cursorDistance\":" << cursorDistance;
        o << ",\"cursorDirection\":" << static_cast<int>(cursorDirectionMode);
        o << ",\"cursorOffsetX\":" << cursorOffsetX;
        o << ",\"cursorOffsetY\":" << cursorOffsetY;
        o << ",\"catOpacity\":" << catOpacity;
        o << ",\"pinned\":" << B(pinned);
        o << ",\"hideCat\":" << B(hideCat);
        o << ",\"autoHideTextInput\":" << B(autoHideTextInput);
        o << ",\"textInputHideMode\":" << textInputHideMode;
        o << ",\"musicNodEnabled\":" << B(musicNodEnabled);
        o << ",\"yarnMode\":" << static_cast<int>(yarnMode);
        o << ",\"sleepDelay\":" << sleepDelay;
        o << ",\"sleepCancelled\":" << B(sleepCancelled);
        o << ",\"fpsCap\":" << fpsCap;
        o << ",\"fpsTarget\":" << lastTargetHz_;
        o << ",\"monHz\":" << monHz;
        o << ",\"cursorStyle\":" << static_cast<int>(cursorStyle);
        o << ",\"autoPauseFullscreen\":" << B(autoPauseFullscreen);
        o << ",\"hideFromCapture\":" << B(hideFromCapture);
        o << ",\"autoUpdateEnabled\":" << B(autoUpdateEnabled);
        o << ",\"paused\":" << B(userPaused);
        o << ",\"suspended\":" << B(suspended);
        o << ",\"raisingEnabled\":" << B(raisingEnabled);
        o << ",\"raisePinnedTask\":" << raisePinnedTask;
        o << ",\"raisePanelOpacity\":" << raisePanelOpacity;
        o << ",\"autostart\":" << B(isAutoStartEnabled());
        o << ",\"hotkeys\":{\"capturing\":" << B(hotkeyCaptureActive) << ",\"items\":[";
        for (int i = 0; i < kHotkeyCount; ++i) {
            if (i) o << ",";
            o << "{\"id\":" << catbridge::jsonString(kHotkeyActionIds[i])
              << ",\"binding\":" << catbridge::jsonString(hotkeyBindings[i])
              << ",\"registered\":" << B(hotkeyRegistered[i]) << "}";
        }
        o << "]}";

        o << ",\"taskbar\":{\"ready\":" << B(taskbarTextReady);
        if (taskbarTextReady) {
            o << ",\"visible\":" << B(taskbarText.visiblePref());
            o << ",\"locked\":" << B(taskbarText.locked());
            o << ",\"background\":" << static_cast<int>(taskbarText.background());
            o << ",\"solidColor\":" << catbridge::jsonWide(taskbarText.solidColor());
            o << ",\"colorIndex\":" << catbridge::findHexColorIndex(taskbarText.solidColor());
            o << ",\"outlineWhite\":" << B(taskbarText.outlineWhite());
            o << ",\"text\":" << catbridge::jsonWide(taskbarText.text());
            o << ",\"fontFace\":" << catbridge::jsonWide(taskbarText.fontFace());
            o << ",\"fontPt\":" << taskbarText.fontPt();
            o << ",\"bold\":" << B(taskbarText.bold());
            o << ",\"italic\":" << B(taskbarText.italic());
        }
        o << "}";

        RaiseProgress rp = raiseProgressFor(raiseTotalXp);
        o << ",\"raise\":{";
        o << "\"level\":" << rp.level << ",\"exp\":" << rp.exp << ",\"need\":" << rp.need;
        o << ",\"totalXp\":" << raiseTotalXp << ",\"title\":" << catbridge::jsonWide(raiseTitleFor(rp.level));
        o << ",\"xpCoinCarry\":" << raiseXpCoinCarry;
        o << ",\"balance\":" << raiseBalance() << ",\"earned\":" << raiseEarnedMoney();
        o << ",\"bonus\":" << raiseBonusMoney << ",\"spent\":" << raiseSpent;
        o << ",\"activeMs\":" << raiseActiveMs << ",\"feedTotal\":" << raiseFeedTotal;
        o << ",\"dailyActiveMs\":" << raiseDailyActiveMs << ",\"dailyFeedCount\":" << raiseDailyFeedCount;
        o << ",\"dailyMask\":" << raiseDailyMask << ",\"pinnedTask\":" << raisePinnedTask;
        o << ",\"panelOpacity\":" << raisePanelOpacity << ",\"maxLevel\":" << kRaiseMaxLevel;
        o << ",\"foods\":[";
        for (size_t i = 0; i < std::size(kRaiseFoods); ++i) {
            if (i) o << ",";
            o << "{\"name\":" << catbridge::jsonWide(kRaiseFoods[i].name)
              << ",\"exp\":" << kRaiseFoods[i].exp << ",\"price\":" << kRaiseFoods[i].price
              << ",\"count\":" << raiseFoodCounts[i] << "}";
        }
        o << "],\"dailyTasks\":[";
        static const wchar_t* const taskIds[] = {L"feed-1", L"feed-3", L"bond-30", L"feed-5", L"bond-60"};
        for (size_t i = 0; i < std::size(kRaiseDailyTasks); ++i) {
            if (i) o << ",";
            const auto& d = kRaiseDailyTasks[i];
            unsigned long long value = d.kind == 0 ? raiseDailyFeedCount : raiseDailyActiveMs;
            bool done = value >= d.target;
            bool claimed = (raiseDailyMask & (1u << i)) != 0;
            o << "{\"id\":" << catbridge::jsonWide(taskIds[i]) << ",\"name\":" << catbridge::jsonWide(d.name)
              << ",\"kind\":" << d.kind << ",\"target\":" << d.target << ",\"reward\":" << d.reward
              << ",\"value\":" << value << ",\"done\":" << B(done) << ",\"claimed\":" << B(claimed) << "}";
        }
        o << "],\"achievements\":[";
        for (size_t i = 0; i < std::size(kRaiseAchievements); ++i) {
            if (i) o << ",";
            const auto& a = kRaiseAchievements[i];
            unsigned long long value = raiseAchievementValue(a.kind);
            bool done = value >= a.target;
            bool claimed = (raiseAchievementMask & (1ULL << i)) != 0;
            o << "{\"name\":" << catbridge::jsonWide(a.name) << ",\"kind\":" << a.kind
              << ",\"target\":" << a.target << ",\"reward\":" << a.reward
              << ",\"value\":" << value << ",\"done\":" << B(done) << ",\"claimed\":" << B(claimed) << "}";
        }
        o << "]}";

        o << ",\"update\":{\"busy\":" << B(updateBusy.load()) << ",\"ready\":" << B(!updateReadyExe.empty())
          << ",\"readyVersion\":" << catbridge::jsonWide(updateReadyVersion)
          << ",\"result\":" << updateLastResult.load() << ",\"progress\":" << catup::gProgress.load() << "}";
        if (!bridgeMessage.empty()) {
            o << ",\"message\":" << catbridge::jsonString(bridgeMessage);
            bridgeMessage.clear();
        }
        o << "}";
        return o.str();
    }

    std::string applyBridgeSettings(const std::map<std::string, std::string>& in) {
        bool dirty = false, redraw = false, taskbarChanged = false;
        int desiredDirection = -1; // explicit direction wins over offsets in the same patch
        auto changedInt = [&](int& field, int value) {
            if (field == value) return false;
            field = value;
            dirty = true;
            return true;
        };
        for (const auto& kv : in) {
            const std::string& key = kv.first;
            const std::string& val = kv.second;
            int iv = 0;
            uint32_t color = 0;
            if (key == "coat") {
                cat::CatCoat next = parseCoatName(val);
                if ((next != coat || customCatEnabled) && (val == "black" || val == "orange" || val == "calico" ||
                    val == "ragdoll" || val == "tabby" || val == "siamese" || val == "abyssinian" ||
                    val == "wolf" || val == "luoxiaohei" || val == "cow")) {
                    coat = next;
                    customCatEnabled = false;
                    dirty = true;
                    redraw = true;
                    refreshTaskbarText();
                }
            } else if (key == "customCatEnabled") {
                bool next = catbridge::jsonBool(val);
                if (customCatEnabled != next) { customCatEnabled = next; dirty = true; redraw = true; refreshTaskbarText(); }
            } else if (key == "customFur" || key == "customPattern" || key == "customEye" || key == "customPupil") {
                if (!bridgeHexColor(val, color)) continue;
                uint32_t* dst = key == "customFur" ? &customFur : key == "customPattern" ? &customPattern :
                                key == "customEye" ? &customEye : &customPupil;
                if (*dst != color) { *dst = color; dirty = true; redraw = true; }
            } else if (key == "customPupilSize" && catbridge::jsonInt(val, iv)) {
                iv = std::clamp(iv, 15, 100);
                if (changedInt(customPupilSize, iv)) redraw = true;
            } else if (key == "customPatternStyle" && catbridge::jsonInt(val, iv)) {
                iv = std::clamp(iv, 0, 3);
                if (changedInt(customPatternStyle, iv)) redraw = true;
            } else if (key == "customTemplate" && catbridge::jsonInt(val, iv)) {
                iv = std::clamp(iv, 0, 5);
                changedInt(customTemplate, iv);
            } else if (key == "sizeVal" && catbridge::jsonInt(val, iv)) {
                if (iv == 55 || iv == 78 || iv == 116) {
                    if (sizeVal != iv) { sizeVal = iv; dirty = true; updateSpriteSizes(); redraw = true; }
                }
            } else if (key == "cursorDistance" && catbridge::jsonInt(val, iv)) {
                if (cursorDistance != iv) { setCursorDistance(iv); redraw = true; }
            } else if (key == "cursorDirection" && catbridge::jsonInt(val, iv)) {
                if (isCursorDirectionOption(iv)) { desiredDirection = iv; }
            } else if (key == "cursorOffsetX" && catbridge::jsonInt(val, iv)) {
                if (cursorOffsetX != iv) { setCursorOffsetX(iv); redraw = true; }
            } else if (key == "cursorOffsetY" && catbridge::jsonInt(val, iv)) {
                if (cursorOffsetY != iv) { setCursorOffsetY(iv); redraw = true; }
            } else if (key == "pinned") {
                bool next = catbridge::jsonBool(val);
                if (pinned != next) { togglePin(nowMs()); redraw = true; }
            } else if (key == "hideCat") {
                bool next = catbridge::jsonBool(val);
                if (hideCat != next) { toggleHideCat(); redraw = true; }
            } else if (key == "autoHideTextInput") {
                bool next = catbridge::jsonBool(val);
                if (autoHideTextInput != next) { toggleAutoHideTextInput(); redraw = true; }
            } else if (key == "textInputHideMode" && catbridge::jsonInt(val, iv)) {
                setTextInputHideMode(iv);
                redraw = true;
            } else if (key == "musicNodEnabled") {
                bool next = catbridge::jsonBool(val);
                if (musicNodEnabled != next) {
                    musicNodEnabled = next;
                    musicNod.setEnabled(next);
                    dirty = true;
                    redraw = true;
                }
            } else if (key == "yarnMode" && catbridge::jsonInt(val, iv)) {
                if (iv >= 0 && iv <= 2 && static_cast<int>(yarnMode) != iv) {
                    yarnMode = static_cast<YarnMode>(iv);
                    if (yarnMode == YarnMode::Disabled) cancelYarnImmediately();
                    dirty = true;
                }
            } else if (key == "sleepDelay" && catbridge::jsonInt(val, iv)) {
                if (isSleepDelayOption(iv) && sleepDelay != iv) {
                    sleepDelay = iv;
                    if (ctrl) ctrl->setSleepDelaySeconds(sleepDelay);
                    dirty = true;
                    redraw = true;
                }
            } else if (key == "sleepCancelled") {
                bool next = catbridge::jsonBool(val);
                if (sleepCancelled != next) {
                    sleepCancelled = next;
                    if (ctrl) ctrl->setSleepCancelled(sleepCancelled);
                    dirty = true;
                    redraw = true;
                }
            } else if (key == "fpsCap" && catbridge::jsonInt(val, iv)) {
                if (iv == 0 || iv == 30 || iv == 60) {
                    if (changedInt(fpsCap, iv)) redraw = true;
                }
            } else if (key == "cursorStyle" && catbridge::jsonInt(val, iv)) {
                if (iv >= 0 && iv <= 4) {
                    int before = static_cast<int>(cursorStyle);
                    cursorStyle = static_cast<cat::CursorStyle>(iv);
                    wandBx = wandBy = wandBvx = wandBvy = 0.0;
                    wandQx = wandQy = 0;
                    wandInited = false;
                    if (before != iv) dirty = true;
                    if (cursorStyle == cat::CursorStyle::SystemNative) restoreCursor();
                    else if (!suspended && drawn) applyCursor(dragging, true);
                }
            } else if (key == "catOpacity" && catbridge::jsonInt(val, iv)) {
                if (isCatOpacityOption(iv) && changedInt(catOpacity, iv)) redraw = true;
            } else if (key == "autoPauseFullscreen") {
                bool next = catbridge::jsonBool(val);
                if (autoPauseFullscreen != next) {
                    autoPauseFullscreen = next;
                    dirty = true;
                    checkFullscreen();
                    refreshTaskbarText();
                }
            } else if (key == "hideFromCapture") {
                bool next = catbridge::jsonBool(val);
                if (hideFromCapture != next) {
                    hideFromCapture = next;
                    applyCaptureVisibility();
                    dirty = true;
                }
            } else if (key == "autoUpdateEnabled") {
                bool next = catbridge::jsonBool(val);
                if (autoUpdateEnabled != next) { autoUpdateEnabled = next; dirty = true; }
            } else if (key == "raisingEnabled") {
                bool next = catbridge::jsonBool(val);
                if (raisingEnabled != next) { toggleRaisingMode(nowMs()); redraw = true; }
            } else if (key == "raisePinnedTask" && catbridge::jsonInt(val, iv)) {
                if (iv >= -1 && iv < static_cast<int>(std::size(kRaiseDailyTasks))) {
                    setRaisePinnedTask(iv);
                    redraw = true;
                }
            } else if (key == "raisePanelOpacity" && catbridge::jsonInt(val, iv)) {
                if (isRaisePanelOpacityOption(iv)) { setRaisePanelOpacity(iv); redraw = true; }
            } else if (key == "autostart") {
                bool next = catbridge::jsonBool(val);
                if (isAutoStartEnabled() != next) setAutoStart(next);
            } else if (key == "paused") {
                bool next = catbridge::jsonBool(val);
                if (userPaused != next) togglePause();
            } else if (key == "taskbarVisible") {
                if (taskbarTextReady) { taskbarText.setVisible(catbridge::jsonBool(val)); taskbarChanged = true; }
            } else if (key == "taskbarLocked") {
                if (taskbarTextReady) { taskbarText.setLocked(catbridge::jsonBool(val)); taskbarChanged = true; }
            } else if (key == "taskbarBackground" && catbridge::jsonInt(val, iv)) {
                if (taskbarTextReady && iv >= 0 && iv <= 4) {
                    taskbarText.setBackground(static_cast<TaskbarTextBackground>(iv));
                    taskbarChanged = true;
                }
            } else if (key == "taskbarColorIndex" && catbridge::jsonInt(val, iv)) {
                if (taskbarTextReady && iv >= 0 && iv < 24) { taskbarText.setSolidColor(iv); taskbarChanged = true; }
            } else if (key == "taskbarSolidColor") {
                int idx = catbridge::findHexColorIndex(catbridge::utf8ToWide(val));
                if (taskbarTextReady && idx >= 0) { taskbarText.setSolidColor(idx); taskbarChanged = true; }
            } else if (key == "taskbarOutlineWhite") {
                if (taskbarTextReady) { taskbarText.setOutlineWhite(catbridge::jsonBool(val)); taskbarChanged = true; }
            } else if (key == "taskbarText") {
                if (taskbarTextReady) { taskbarText.setText(catbridge::utf8ToWide(val)); taskbarChanged = true; }
            } else if (key == "taskbarFontFace") {
                if (taskbarTextReady) {
                    taskbarText.setFont(catbridge::utf8ToWide(val), taskbarText.fontPt(), taskbarText.bold(), taskbarText.italic());
                    taskbarChanged = true;
                }
            } else if (key == "taskbarFontPt") {
                if (taskbarTextReady) {
                    double pt = taskbarText.fontPt();
                    try { pt = std::stod(val); } catch (...) { continue; }
                    taskbarText.setFont(taskbarText.fontFace(), pt, taskbarText.bold(), taskbarText.italic());
                    taskbarChanged = true;
                }
            } else if (key == "taskbarBold") {
                if (taskbarTextReady) {
                    taskbarText.setFont(taskbarText.fontFace(), taskbarText.fontPt(), catbridge::jsonBool(val), taskbarText.italic());
                    taskbarChanged = true;
                }
            } else if (key == "taskbarItalic") {
                if (taskbarTextReady) {
                    taskbarText.setFont(taskbarText.fontFace(), taskbarText.fontPt(), taskbarText.bold(), catbridge::jsonBool(val));
                    taskbarChanged = true;
                }
            }
        }
        if (desiredDirection >= 0 && static_cast<int>(cursorDirectionMode) != desiredDirection) {
            setCursorDirection(desiredDirection);
            redraw = true;
        }
        if (dirty) savePrefs();
        if (taskbarChanged) refreshTaskbarText();
        if (redraw && !suspended) {
            double now = nowMs();
            renderFrame(now);
            armNextTimer(now);
        }
        return stateJson();
    }

    std::string bridgeAction(const std::map<std::string, std::string>& in) {
        auto it = in.find("name");
        std::string name = it == in.end() ? "" : it->second;
        int iv = 0;
        auto intArg = [&](int& out) {
            auto v = in.find("index");
            if (v == in.end()) v = in.find("value");
            return v != in.end() && catbridge::jsonInt(v->second, out);
        };
        bool redraw = false;
        if (name == "feed") {
            if (!intArg(iv) || iv < 0 || iv >= static_cast<int>(std::size(kRaiseFoods))) {
                bridgeMessage = "无效的投喂项";
            } else if (!raisingEnabled) {
                bridgeMessage = "请先开启养成模式";
            } else if (raiseBalance() < kRaiseFoods[iv].price) {
                bridgeMessage = "金币不足";
            } else {
                unsigned long long before = raiseFeedTotal;
                feedRaisingCat(static_cast<size_t>(iv));
                if (raiseFeedTotal > before) {
                    bridgeMessage = std::string("已投喂：") + catbridge::wideToUtf8(kRaiseFoods[iv].name);
                    redraw = true;
                }
            }
        } else if (name == "claimDaily") {
            if (intArg(iv) && iv >= 0 && iv < static_cast<int>(std::size(kRaiseDailyTasks))) {
                ensureRaiseDay();
                bool done = raiseDailyTaskDone(static_cast<size_t>(iv));
                bool claimed = (raiseDailyMask & (1u << iv)) != 0;
                if (done && !claimed) {
                    claimRaiseDailyTask(static_cast<size_t>(iv));
                    bridgeMessage = "已领取奖励";
                    redraw = true;
                } else bridgeMessage = "暂不可领取";
            }
        } else if (name == "claimAchievement") {
            if (intArg(iv) && iv >= 0 && iv < static_cast<int>(std::size(kRaiseAchievements))) {
                bool done = raiseAchievementValue(kRaiseAchievements[iv].kind) >= kRaiseAchievements[iv].target;
                bool claimed = (raiseAchievementMask & (1ULL << iv)) != 0;
                if (done && !claimed) {
                    claimRaiseAchievement(static_cast<size_t>(iv));
                    bridgeMessage = "已领取奖励";
                    redraw = true;
                } else bridgeMessage = "暂不可领取";
            }
        } else if (name == "backup") {
            if (backupRaiseProgressQuiet()) bridgeMessage = "养成进度已备份";
            else bridgeMessage = "备份失败";
        } else if (name == "restore") {
            if (restoreRaiseProgressQuiet()) { bridgeMessage = "已恢复上次备份"; redraw = true; }
            else bridgeMessage = "没有找到可用的养成进度备份";
        } else if (name == "togglePause") {
            togglePause();
            bridgeMessage = userPaused ? "已暂停小猫光标" : "已恢复小猫光标";
        } else if (name == "setHotkeyCapture") {
            auto it = in.find("active");
            setHotkeyCapture(it != in.end() && catbridge::jsonBool(it->second));
        } else if (name == "setHotkey") {
            auto binding = in.find("binding");
            if (!intArg(iv) || iv < 0 || iv >= kHotkeyCount || binding == in.end()) {
                bridgeMessage = "无效的快捷键";
            } else {
                changeHotkey(static_cast<size_t>(iv), binding->second);
            }
        } else if (name == "checkUpdate") {
            catup::Route route = catup::Auto;
            if (in.count("route")) {
                const std::string& r = in.at("route");
                route = r == "official" ? catup::Official : r == "mirror" ? catup::Mirror : catup::Auto;
            }
            if (!selfTest) startUpdate(route, false);
            bridgeMessage = "正在检查更新…";
        } else if (name == "restartUpdate") {
            if (launchReadyUpdate()) PostMessageW(msgHwnd, WM_CLOSE, 0, 0);
            else bridgeMessage = "没有已就绪的更新";
        } else if (name == "exitApp") {
            PostMessageW(msgHwnd, WM_CLOSE, 0, 0);
            bridgeMessage = "小猫光标即将退出";
        } else if (name == "taskbarSettings") {
            ShellExecuteW(msgHwnd, L"open", L"ms-settings:taskbar", nullptr, nullptr, SW_SHOWNORMAL);
        } else if (name == "resetTaskbarPosition") {
            if (taskbarTextReady) { taskbarText.resetPosition(); refreshTaskbarText(); }
            bridgeMessage = "文字位置已恢复默认";
        } else if (name == "chooseTaskbarFont") {
            if (taskbarTextReady) taskbarText.chooseFont(msgHwnd);
            refreshTaskbarText();
        }
        if (redraw && !suspended) {
            double now = nowMs();
            renderFrame(now);
            armNextTimer(now);
        }
        return stateJson();
    }

    std::string handleBridgeRequest(const BridgeRequest& req) {
        if (req.path == "/api/state") return stateJson();
        std::map<std::string, std::string> in;
        if (!catbridge::parseFlatObject(req.body, in)) return bridgeErrorJson("invalid JSON body");
        if (req.path == "/api/setting") return applyBridgeSettings(in);
        if (req.path == "/api/action") return bridgeAction(in);
        return bridgeErrorJson("unknown endpoint");
    }

    bool openControlPanelWindow() {
        const std::wstring exeDir = getExeDir();
        std::wstring panelDir = controlPanelRoot();
        if (panelDir.empty()) {
            MessageBoxW(msgHwnd, L"未找到控制面板文件（control-panel\\index.html）。\n请将压缩包完整解压后再试。", L"猫猫光标", MB_OK | MB_ICONWARNING);
            return false;
        }
        std::wstring target = panelDir + L"\\index.html";
        if (startControlPanelBridge()) {
            target = catbridge::utf8ToWide(controlBridge.url());
            const std::wstring panelExe = exeDir + L"\\CatCursorPanel.exe";
            if (GetFileAttributesW(panelExe.c_str()) != INVALID_FILE_ATTRIBUTES) {
                const std::wstring params = L"\"" + target + L"\"";
                HINSTANCE panel = ShellExecuteW(msgHwnd, L"open", panelExe.c_str(), params.c_str(), exeDir.c_str(), SW_SHOWNORMAL);
                if (reinterpret_cast<INT_PTR>(panel) > 32) return true;
            }
        }
        HINSTANCE launched = ShellExecuteW(msgHwnd, L"open", target.c_str(), nullptr, exeDir.c_str(), SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(launched) <= 32) {
            MessageBoxW(msgHwnd, L"无法打开控制面板。请检查默认浏览器是否可用。", L"猫猫光标", MB_OK | MB_ICONWARNING);
            return false;
        }
        return true;
    }

// Right-click menu: only these two commands (plus a separator) are exposed.
void appendTrayMenuItems(HMENU menu) {
    AppendMenuW(menu, MF_STRING, IDM_OPEN_PANEL, L"打开控制面板");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_EXIT, L"退出");
}

void showTrayMenu() {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    appendTrayMenuItems(menu);
    UINT chosen = runGlassTrayPanel(this, menu);
    DestroyMenu(menu);
    if (chosen) PostMessageW(msgHwnd, WM_COMMAND, MAKEWPARAM(chosen, 0), 0);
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
        cursorPlacement.reset();
    }

    // "小猫距离光标": keep the cat N DIP from the pointer. While the pointer is
    // still, the offset rests on the right; while it moves, the smoothed heading
    // swings behind (default), ahead, or stays right according to "小猫方位".
    // ManualXY replaces that radial offset with an explicit four-way X/Y offset.
    // Pinned mode uses its own anchor and must never receive this offset.
    double cursorTargetX(double dipX) const {
        if (pinned) return dipX;
        if (cursorDirectionMode == CursorDirectionMode::ManualXY) {
            return dipX + static_cast<double>(cursorOffsetX);
        }
        if (cursorDistance <= 0) return dipX;
        return dipX + cursorPlacement.headingX * static_cast<double>(cursorDistance);
    }

    double cursorTargetY(double dipY) const {
        if (pinned) return dipY;
        if (cursorDirectionMode == CursorDirectionMode::ManualXY) {
            return dipY + static_cast<double>(cursorOffsetY);
        }
        if (cursorDistance <= 0) return dipY;
        return dipY + cursorPlacement.headingY * static_cast<double>(cursorDistance);
    }

    bool updateCursorPlacement(POINT pt, double now) {
        if (pinned || cursorDirectionMode == CursorDirectionMode::ManualXY) {
            cursorPlacement.reset();
            return false;
        }
        const double dipX = (pt.x - monRect.left) / dpiScale;
        const double dipY = (pt.y - monRect.top) / dpiScale;
        return cursorPlacement.update(dipX, dipY, now, cursorDistance, cursorDirectionMode);
    }

    static unsigned long long raiseWallNowMs() {
        FILETIME ft{};
        GetSystemTimePreciseAsFileTime(&ft);
        ULARGE_INTEGER u{};
        u.LowPart = ft.dwLowDateTime;
        u.HighPart = ft.dwHighDateTime;
        return static_cast<unsigned long long>(u.QuadPart / 10000ULL);
    }
    static unsigned long long raiseAwakeNowMs() {
        // QueryUnbiasedInterruptTime advances only while Windows is awake. Wall
        // time would count a sleep/hibernate gap that happened between frames.
        using QueryUnbiasedFn = BOOL (WINAPI*)(PULONGLONG);
        static const QueryUnbiasedFn query = []() -> QueryUnbiasedFn {
            HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
            return kernel ? reinterpret_cast<QueryUnbiasedFn>(
                                GetProcAddress(kernel, "QueryUnbiasedInterruptTime"))
                          : nullptr;
        }();
        ULONGLONG ticks = 0;
        if (query && query(&ticks)) return static_cast<unsigned long long>(ticks / 10000ULL);
        return static_cast<unsigned long long>(GetTickCount64());
    }

    static unsigned raiseLocalDayKey() {
        SYSTEMTIME st{};
        GetLocalTime(&st);
        return static_cast<unsigned>(st.wYear) * 10000u + static_cast<unsigned>(st.wMonth) * 100u + st.wDay;
    }

    void ensureRaiseDay() {
        unsigned today = raiseLocalDayKey();
        if (raiseDailyDay != today) {
            raiseDailyDay = today;
            raiseDailyMask = 0;
            raiseDailyFeedCount = 0;
            raiseDailyActiveMs = 0;
        }
    }

    // Rebase the live clock when the process starts, progress is restored, or
    // raising mode is switched. Time before the anchor, while the app was closed
    // and while it was paused, must never become companionship time.
    void anchorRaiseClockNow() {
        if (raisingEnabled) {
            raiseLastWallMs = raiseWallNowMs();
            raiseLastAwakeMs = raiseAwakeNowMs();
        } else {
            raiseLastWallMs = 0;
            raiseLastAwakeMs = 0;
        }
        raiseSavedWallMs = 0;
    }

    // Accrue only awake time that elapses while the app is running and raising
    // mode is enabled. Closed, paused, fullscreen-silent and sleeping intervals
    // are deliberately excluded from both lifetime and daily companionship.
    void updateRaiseClock(bool forceSave = false) {
        if (!raisingEnabled) return;
        ensureRaiseDay();
        unsigned long long now = raiseWallNowMs();
        unsigned long long awake = raiseAwakeNowMs();
        if (suspended) {
            raiseLastWallMs = now;
            raiseLastAwakeMs = awake;
        } else {
            if (raiseLastWallMs == 0 || raiseLastAwakeMs == 0) {
                raiseLastWallMs = now;
                raiseLastAwakeMs = awake;
            } else if (awake > raiseLastAwakeMs) {
                unsigned long long delta = awake - raiseLastAwakeMs;
                raiseActiveMs += delta;
                raiseDailyActiveMs += delta;
            }
            raiseLastWallMs = now;
            raiseLastAwakeMs = awake;
        }
        if (forceSave || raiseSavedWallMs == 0 || now < raiseSavedWallMs ||
            now - raiseSavedWallMs >= 60000ULL) {
            raiseSavedWallMs = now;
            savePrefs();
        }
    }

    unsigned long long raiseEarnedMoney() const { return raiseActiveMs / 60000ULL; }
    unsigned long long raiseBalance() const {
        unsigned long long earned = raiseEarnedMoney();
        unsigned long long total = earned + raiseBonusMoney;
        return total > raiseSpent ? total - raiseSpent : 0ULL;
    }

    unsigned long long raiseAchievementValue(int kind) const {
        if (kind == 0) return raiseFeedTotal;
        if (kind == 1) return raiseActiveMs;
        return static_cast<unsigned long long>(raiseProgressFor(raiseTotalXp).level);
    }
    bool raiseDailyTaskDone(size_t i) const {
        if (i >= std::size(kRaiseDailyTasks)) return false;
        const auto& d = kRaiseDailyTasks[i];
        unsigned long long value = d.kind == 0 ? raiseDailyFeedCount : raiseDailyActiveMs;
        return value >= d.target;
    }
    void claimRaiseAchievement(size_t i) {
        if (i >= std::size(kRaiseAchievements) || (raiseAchievementMask & (1ULL << i))) return;
        const auto& a = kRaiseAchievements[i];
        if (raiseAchievementValue(a.kind) < a.target) return;
        raiseAchievementMask |= (1ULL << i);
        raiseBonusMoney += a.reward;
        savePrefs();
    }
    void claimRaiseDailyTask(size_t i) {
        ensureRaiseDay();
        if (!raiseDailyTaskDone(i) || (raiseDailyMask & (1u << i))) return;
        raiseDailyMask |= (1u << i);
        raiseBonusMoney += kRaiseDailyTasks[i].reward;
        savePrefs();
    }

    // 任务置顶（托盘「置顶任务」单选子菜单 + 桌面长按养成面板的置顶条）。
    // -1 表示不置顶；持久化写入 raising-progress.ini 的 pinned_task（0 = 不置顶）。
    void setRaisePinnedTask(int task) {
        if (task < -1 || task >= static_cast<int>(std::size(kRaiseDailyTasks))) return;
        if (task == raisePinnedTask) return;
        raisePinnedTask = task;
        savePrefs();
        if (raisingPanelShown.load(std::memory_order_acquire)) {
            raisePanelRefreshMs = 0.0; // repaint the pinned strip on the next frame, reusing the cached glass
        }
    }

    void setRaisePanelOpacity(int value) {
        if (!isRaisePanelOpacityOption(value) || value == raisePanelOpacity) return;
        raisePanelOpacity = value;
        if (raisingPanelShown.load(std::memory_order_acquire)) hideTimeBubble();
        savePrefs();
    }

    std::wstring raiseBackupPath() const {
        std::wstring mainPath = raiseProgressStorePath();
        if (mainPath.empty()) return {};
        size_t slash = mainPath.find_last_of(L"\\/");
        return mainPath.substr(0, slash + 1) + L"raising-progress.backup.ini";
    }
    void backupRaiseProgress() {
        if (raisingEnabled) updateRaiseClock(false);
        bool ok = saveRaiseProgressStore(raiseBackupPath());
        MessageBoxW(msgHwnd, ok ? L"养成进度已备份，可随时用「恢复上次备份」找回。"
                                : L"备份失败：无法写入存档目录。",
                    ok ? L"养成进度备份" : L"备份失败", MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING));
    }
    void restoreRaiseProgress() {
        if (!loadRaiseProgressStore(raiseBackupPath())) {
            MessageBoxW(msgHwnd, L"没有找到可用的养成进度备份。", L"恢复备份", MB_OK | MB_ICONINFORMATION);
            return;
        }
        // Do not count the downtime between backup and restore as newly played time.
        anchorRaiseClockNow();
        hideTimeBubble();
        savePrefs();
        MessageBoxW(msgHwnd, L"已恢复上次备份的养成进度。", L"恢复备份", MB_OK | MB_ICONINFORMATION);
    }

    void toggleRaisingMode(double now) {
        if (raisingEnabled) {
            updateRaiseClock(false);
            raisingEnabled = false;
            anchorRaiseClockNow();
            raiseHoldArmed = false;
            hideTimeBubble();
        } else {
            raisingEnabled = true;
            anchorRaiseClockNow();
            raiseSavedWallMs = raiseLastWallMs;
            hideTimeBubble();
        }
        savePrefs();
        (void)now;
    }

    void feedRaisingCat(size_t foodIndex) {
        if (!raisingEnabled || foodIndex >= std::size(kRaiseFoods)) return;
        updateRaiseClock(false);
        const RaiseFood& food = kRaiseFoods[foodIndex];
        if (raiseBalance() < food.price) return;
        ensureRaiseDay();
        raiseSpent += food.price;
        unsigned long long overflowXp = 0;
        const unsigned long long maxTotalXp = raiseTotalXpForMaxLevel();
        if (raiseTotalXp >= maxTotalXp) {
            // Normalize legacy totals above the cap without paying coins for old excess.
            raiseTotalXp = maxTotalXp;
            overflowXp = food.exp;
        } else {
            const unsigned long long nextXp = raiseTotalXp + food.exp;
            overflowXp = nextXp > maxTotalXp ? nextXp - maxTotalXp : 0ULL;
            raiseTotalXp = nextXp > maxTotalXp ? maxTotalXp : nextXp;
        }
        unsigned long long overflowCoins = 0;
        if (overflowXp > 0) {
            const unsigned long long halfUnits = overflowXp + raiseXpCoinCarry;
            overflowCoins = halfUnits / 2;
            raiseXpCoinCarry = static_cast<unsigned>(halfUnits % 2);
            raiseBonusMoney += overflowCoins;
        }
        ++raiseFeedTotal;
        ++raiseFoodCounts[foodIndex];
        ++raiseDailyFeedCount;
        double toastNow = nowMs();
        raiseToastText = std::wstring(food.name) + L"  +" + std::to_wstring(food.exp) + L" 经验  -" +
                         std::to_wstring(food.price) + L" 元";
        if (overflowXp > 0)
            raiseToastText += L"  溢出 +" + std::to_wstring(overflowCoins) + L" 金币";
        raiseToastStartMs = toastNow;
        raiseToastUntilMs = toastNow + 950.0;
        savePrefs();
        if (raisingPanelShown) {
            RaiseProgress after = raiseProgressFor(raiseTotalXp);
            drawRaisePanel(after, true, raisePanelFadeAlpha);
        }
    }

    // Global desktop gesture: hold the LEFT button still for the long-press
    // threshold. Once opened the panel is persistent and fixed in place.
    // A fresh left click anywhere dismisses it. `forcedButtons` is test-only.
    void updateRaisePanelGesture(double now, int forcedButtons = -1) {
        unsigned observed = observedMouseButtons.load(std::memory_order_acquire);
        // The hook supplies held-button state even when this process is not the
        // foreground app; GetAsyncKeyState is a fallback for unusual input stacks.
        bool liveLeft = (observed & 1u) != 0 || (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        bool leftDown = forcedButtons >= 0 ? (forcedButtons & 1) != 0 : liveLeft;
        if (!raisingEnabled) {
            raiseHoldArmed = false;
            if (raisingPanelShown.load(std::memory_order_acquire)) hideTimeBubble();
            return;
        }
        if (raisingPanelShown.load(std::memory_order_acquire)) {
            raiseHoldArmed = false;
            bool hookClick = raisePanelDismissRequested.exchange(false, std::memory_order_acq_rel);
            bool dismiss = false;
            if (hookClick) {
                long cx = raisePanelClickX.exchange(-1, std::memory_order_relaxed);
                long cy = raisePanelClickY.exchange(-1, std::memory_order_relaxed);
                POINT clickPt{static_cast<LONG>(cx), static_cast<LONG>(cy)};
                int foodHit = -1;
                if (raiseFeedLayoutValid)
                    for (int i = 0; i < 8; ++i) if (PtInRect(&raiseFeedRects[i], clickPt)) { foodHit = i; break; }
                if (foodHit >= 0) {
                    updateRaiseClock(false);
                    const RaiseFood& food = kRaiseFoods[foodHit];
                    if (raiseBalance() < food.price) {
                        double tn = nowMs();
                        raiseToastText = L"金币不足 · 陪小猫再攒一会儿";
                        raiseToastStartMs = tn; raiseToastUntilMs = tn + 950.0;
                        showRaisePanel(now, true, raisePanelFadeAlpha);
                    } else {
                        feedRaisingCat(static_cast<size_t>(foodHit));
                    }
                } else {
                    dismiss = true;
                }
            }
            // Polling fallback: ignore the left button still held from the opening
            // long press; the first fresh left press after it was released dismisses.
            if (!leftDown) raisePanelDismissArmed = true;
            else if (!hookClick && raisePanelDismissArmed && !raisePanelPrevLeft) dismiss = true;
            raisePanelPrevLeft = leftDown;
            if (dismiss) {
                hideTimeBubble();
                return;
            }
            if (raisePanelFading) {
                // Global fade-in (whole glass, icons and text together).
                double ft = std::clamp((now - raisePanelFadeStartMs) / 240.0, 0.0, 1.0);
                int alpha = ft >= 1.0 ? 255 : static_cast<int>(std::lround((1.0 - std::pow(1.0 - ft, 3.0)) * 255.0));
                if (alpha != raisePanelFadeAlpha) {
                    raisePanelFadeAlpha = alpha;
                    timeTipWin.present(raisePanelX, raisePanelY, static_cast<uint8_t>(alpha));
                }
                if (ft >= 1.0) raisePanelFading = false;
            }
            if (now >= raisePanelRefreshMs) {
                updateRaiseClock(false);
                unsigned long long shownSec = raiseActiveMs / 1000ULL;
                unsigned long long shownBalance = raiseBalance();
                bool toastAnim = now < raiseToastUntilMs + 100.0;
                if (toastAnim || shownSec != raisePanelLastSecond || shownBalance != raisePanelLastBalance ||
                    raiseTotalXp != raisePanelLastXp || raisePinnedTask != raisePanelLastPinned) {
                    if (showRaisePanel(now, true, raisePanelFadeAlpha)) {
                        raisePanelLastSecond = shownSec;
                        raisePanelLastBalance = shownBalance;
                        raisePanelLastXp = raiseTotalXp;
                        raisePanelLastPinned = raisePinnedTask;
                    }
                }
                raisePanelRefreshMs = now + (toastAnim ? std::max(1.0, 1000.0 / std::clamp(monHz, 30, 360)) : 200.0);
            }
            return;
        }

        if (!leftDown) {
            raiseHoldArmed = false;
            return;
        }
        if (!raiseHoldArmed) {
            raiseHoldArmed = true;
            raiseHoldStartMs = now;
            if (forcedButtons < 0) GetCursorPos(&raiseHoldOrigin);
        }
        if (forcedButtons < 0) {
            // A drag is not a long press: restart the hold timer after moving
            // beyond the small jitter radius from where the press began.
            POINT cur{};
            if (GetCursorPos(&cur)) {
                long long dx = static_cast<long long>(cur.x) - raiseHoldOrigin.x;
                long long dy = static_cast<long long>(cur.y) - raiseHoldOrigin.y;
                if (dx * dx + dy * dy > 100) {
                    raiseHoldOrigin = cur;
                    raiseHoldStartMs = now;
                }
            }
        }
        if (now - raiseHoldStartMs < kLongPressMs) return;
        // Opening cancel-safe: stop any hover, paw press, yarn drag, pin drag or
        // resize transition that the opening left-button hold may have started.
        timePressCandidate = false;
        hasOrigin = false;
        dragOriginIsFileArea = false;
        dragOriginIsResizeBorder = false;
        suppressYarnThisDrag = false;
        pinWaitRelease = false;
        pinDragging = false;
        if (resizeDragging && ctrl) ctrl->setResizeTug(false);
        cancelYarnImmediately();
        mouseRing.clear();
        raiseHoldArmed = false;
        raisePanelDismissRequested.store(false, std::memory_order_release);
        raisePanelFadeStartMs = now;
        raisePanelFadeAlpha = 0;
        raisePanelFading = true;
        if (showRaisePanel(now, false, 0)) {
            raisePanelDismissArmed = false;
            raisePanelPrevLeft = leftDown; // still physically held from the opening long press
            raisePanelRefreshMs = now + 200.0;
            raisePanelLastSecond = raiseActiveMs / 1000ULL;
            raisePanelLastBalance = raiseBalance();
            raisePanelLastXp = raiseTotalXp;
            raisePanelLastPinned = raisePinnedTask;
        }
    }

    void controllerPointerMove(double dipX, double dipY, double now) {
        if (ctrl) ctrl->pointerMove(cursorTargetX(dipX), cursorTargetY(dipY), now);
    }

    void controllerPress(cat::PawSide side, double dipX, double dipY, double now) {
        if (ctrl) ctrl->press(side, cursorTargetX(dipX), cursorTargetY(dipY), now);
    }

    void retargetCursorAfterPlacementChange() {
        if (!pinned && !isCatInteractionSuppressed() && !suspended) {
            POINT pt{};
            if (GetCursorPos(&pt)) {
                hasPrevPt = false; // force re-feeding the pointer with the new offset
                pollPointer(pt, nowMs());
            }
        }
    }

    void setCursorDistance(int distance) {
        if (!isCursorDistanceOption(distance)) return;
        cursorDistance = distance;
        if (cursorDirectionMode == CursorDirectionMode::ManualXY) {
            cursorDirectionMode = CursorDirectionMode::FollowBehind;
            cursorPlacement.reset();
        }
        savePrefs();
        retargetCursorAfterPlacementChange();
    }

    void setCursorDirection(int direction) {
        if (!isCursorDirectionOption(direction)) return;
        if (direction == static_cast<int>(CursorDirectionMode::ManualXY) &&
            cursorDirectionMode != CursorDirectionMode::ManualXY &&
            cursorOffsetX == 0 && cursorOffsetY == 0 && cursorDistance > 0) {
            // Entering manual mode starts at the current automatic offset where
            // possible, so switching modes does not make the cat jump to the pointer.
            cursorOffsetX = nearestCursorOffsetOption(cursorPlacement.headingX * cursorDistance);
            cursorOffsetY = nearestCursorOffsetOption(cursorPlacement.headingY * cursorDistance);
        }
        cursorDirectionMode = static_cast<CursorDirectionMode>(direction);
        savePrefs();
        retargetCursorAfterPlacementChange();
    }

    void setCursorOffsetX(int offset) {
        if (!isCursorOffsetOption(offset)) return;
        cursorOffsetX = offset;
        cursorDirectionMode = CursorDirectionMode::ManualXY;
        cursorPlacement.reset();
        savePrefs();
        retargetCursorAfterPlacementChange();
    }

    void setCursorOffsetY(int offset) {
        if (!isCursorOffsetOption(offset)) return;
        cursorOffsetY = offset;
        cursorDirectionMode = CursorDirectionMode::ManualXY;
        cursorPlacement.reset();
        savePrefs();
        retargetCursorAfterPlacementChange();
    }

    void ensureController(double dipX, double dipY, double now) {
        if (!ctrl) {
            ctrl = std::make_unique<cat::CatController>(cursorTargetX(dipX), cursorTargetY(dipY), sizeVal / 100.0, false);
            ctrl->setBounds(viewW, viewH);
            ctrl->setSleepDelaySeconds(sleepDelay);
            ctrl->setSleepCancelled(sleepCancelled);
            lastTickMs = now - 16.0;
        }
    }

    void beginYarn(double dipX, double dipY) {
        dipX = cursorTargetX(dipX);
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
        if (isCatInteractionSuppressed()) {
            mouseRing.clear();
            return;
        }
        if (raisingPanelShown.load(std::memory_order_acquire)) {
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
        raisingPanelShown.store(false, std::memory_order_release);
        raisePanelDismissArmed = false;
        raisePanelDismissRequested.store(false, std::memory_order_release);
        raisePanelRefreshMs = 0.0;
        raisePanelFading = false;
        raisePanelFadeAlpha = 255;
        raisePanelFadeStartMs = 0.0;
        raisePanelBase.clear();
        raisePanelBaseW = raisePanelBaseH = 0;
        raisePanelLastSecond = raisePanelLastBalance = raisePanelLastXp = ~0ULL;
        raisePanelLastPinned = -2;
        raiseFeedLayoutValid = false;
        raisePanelClickX.store(-1, std::memory_order_relaxed);
        raisePanelClickY.store(-1, std::memory_order_relaxed);
        raiseToastUntilMs = 0.0;
        raiseToastStartMs = 0.0;
        raiseToastText.clear();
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

    // Compact frosted-glass desktop dashboard. Its first paint captures the
    // backdrop at a fixed spot; later seconds copy a cached background and only
    // repaint the text, so it never follows the pointer and never hide/show flickers.
    bool drawRaisePanel(const RaiseProgress& prog, bool reuseBase, int layerAlpha = 255) {
        if (!timeTipWin.hwnd() || !catWin.visible()) return false;
        const double s = std::max(0.5, dpiScale);
        const auto px = [s](double dip) { return static_cast<int>(std::lround(dip * s)); };
        // 360×296：标题栏下方插入一条 40 DIP 的置顶任务条（画在缓存底图之上），
        // 原有统计、好感度条、投喂区整体下移 kPinShift；毛玻璃与透明度参数保持不变。
        constexpr double kPinShift = 48.0;
        int W = px(360.0);
        int H = px(248.0 + kPinShift);
        int x = 0, y = 0;
        uint32_t* dst = nullptr;
        bool lightGlass = false;
        if (reuseBase) {
            if (raisePanelBase.empty() || raisePanelBaseW != W || raisePanelBaseH != H) return false;
            x = raisePanelX; y = raisePanelY; lightGlass = raisePanelLightGlass;
            timeTipWin.ensureSize(W, H);
            dst = timeTipWin.bits();
            if (!dst || timeTipWin.width() != W || timeTipWin.height() != H) return false;
            std::memcpy(dst, raisePanelBase.data(), raisePanelBase.size() * sizeof(uint32_t));
        } else {
            POINT anchor{};
            if (!GetCursorPos(&anchor)) return false;
            int gap = std::max(4, static_cast<int>(std::lround(20.0 * s)));
            x = anchor.x - W / 2;
            y = anchor.y - H - gap;
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            HMONITOR mon = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
            if (mon && GetMonitorInfoW(mon, &mi)) {
                int minLeft = static_cast<int>(mi.rcMonitor.left) + 2;
                int maxLeft = static_cast<int>(mi.rcMonitor.right) - 2 - W;
                x = std::clamp(x, minLeft, std::max(minLeft, maxLeft));
                int topMin = static_cast<int>(mi.rcMonitor.top) + 2;
                int topMax = static_cast<int>(mi.rcMonitor.bottom) - 2 - H;
                if (y < topMin) y = anchor.y + gap;
                if (y + H > static_cast<int>(mi.rcMonitor.bottom) - 2) y = topMax;
                y = std::clamp(y, topMin, std::max(topMin, topMax));
            }

            timeTipWin.hide(false);
            std::vector<uint32_t> blurred = captureBlurredBackdrop(
                x, y, W, H, std::max(4, static_cast<int>(std::lround(13.0 * s))));
            if (blurred.empty()) blurred.assign(static_cast<size_t>(W) * H, 0x00808080u);
            double lumSum = 0.0;
            for (uint32_t px : blurred) lumSum += 0.2126 * (px >> 16 & 0xFF) + 0.7152 * (px >> 8 & 0xFF) + 0.0722 * (px & 0xFF);
            lightGlass = (lumSum / std::max<size_t>(1, blurred.size())) > 142.0;

            timeTipWin.ensureSize(W, H);
            dst = timeTipWin.bits();
            if (!dst || timeTipWin.width() != W || timeTipWin.height() != H) return false;
            const double tintR = lightGlass ? 246.0 : 26.0;
            const double tintG = lightGlass ? 249.0 : 30.0;
            const double tintB = lightGlass ? 253.0 : 40.0;
            const int textR = lightGlass ? 32 : 248;
            const int textG = lightGlass ? 34 : 249;
            const int textB = lightGlass ? 44 : 252;
            const double opacityFactor = std::clamp(raisePanelOpacity, 20, 100) / 80.0;
            const double glassAlpha = std::min(255.0, (lightGlass ? 216.0 : 208.0) * opacityFactor);
            const double radius = std::min(H * 0.5 - 0.5, 18.0 * s);
            const double borderW = std::max(1.0, 1.1 * s);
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
                    double rr = (blur >> 16 & 0xFF) * 0.36 + tintR * 0.64;
                    double gg = (blur >> 8 & 0xFF) * 0.36 + tintG * 0.64;
                    double bb = (blur & 0xFF) * 0.36 + tintB * 0.64;
                    if (d > -borderW) {
                        double edge = std::clamp(1.0 - (-d) / borderW, 0.0, 1.0) * 0.44;
                        rr = rr * (1.0 - edge) + 255.0 * edge;
                        gg = gg * (1.0 - edge) + 255.0 * edge;
                        bb = bb * (1.0 - edge) + 255.0 * edge;
                    }
                    int a = static_cast<int>(std::lround(glassAlpha * cov));
                    dst[static_cast<size_t>(yy) * W + xx] =
                        (static_cast<uint32_t>(a) << 24) |
                        (static_cast<uint32_t>(std::lround(rr * a / 255.0)) << 16) |
                        (static_cast<uint32_t>(std::lround(gg * a / 255.0)) << 8) |
                        static_cast<uint32_t>(std::lround(bb * a / 255.0));
                }
            }

            auto& ctx = timeTipWin.canvas();
            ctx.resetState();
            auto fillRect = [&](double rx, double ry, double rw, double rh, cat::RGBA col) {
                ctx.setFillStyle(col);
                ctx.beginPath();
                ctx.moveTo(rx, ry); ctx.lineTo(rx + rw, ry); ctx.lineTo(rx + rw, ry + rh); ctx.lineTo(rx, ry + rh);
                ctx.closePath(); ctx.fill();
            };
            const cat::RGBA hairline{static_cast<uint8_t>(textR), static_cast<uint8_t>(textG), static_cast<uint8_t>(textB), 38};
            const cat::RGBA accentBar = lightGlass ? cat::RGBA{224, 130, 58, 255} : cat::RGBA{248, 170, 96, 255};
            fillRect(std::lround(20.0 * s), std::lround(10.0 * s), std::max(1.0, 3.0 * s), std::lround(19.0 * s), accentBar);
            fillRect(std::lround(20.0 * s), std::lround(40.0 * s), std::max(1.0, static_cast<double>(W) - 40.0 * s), std::max(1.0, s), hairline);
            fillRect(std::lround(20.0 * s), std::lround((174.0 + kPinShift) * s), std::max(1.0, static_cast<double>(W) - 40.0 * s), std::max(1.0, s), hairline);
            static const char* const clockArt[16] = {
                "................",".....KKKKKK.....","...KKCCCCCCKK...","..KCCCCCCCCCCK..","..KCCCWWCCCCCCK.",
                ".KCCCCWWCCCCCCCK",".KCCCCWCCCCCCCCK",".KCCCCWWWWWCCCCK",".KCCCCCCCCCCCCK.",".KCCCCCCCCCCCCK.",
                "..KCCCCCCCCCCK..","..KCCCCCCCCCCK..","...KKCCCCCCKK...",".....KKKKKK.....","................",
                "................"
            };
            static const char* const coinArt[16] = {
                ".......KK.......","....KKKKKKKK....","...KKYYYYYYKK...","..KKWWYYYYYYKK..","..KYWWYYYYYYYK..",
                ".KKYYYYYYYYYYKK.",".KYYYYYYYYYYYYK.",".KYYYYYYYYYYYYK.",".KYYYYYYYYYYYYK.",".KYYYYYYYYYYYYK.",
                ".KKYYYYYYYYYYKK.","..KYYYYYYYYYYK..","..KKYYYYYYYYKK..","...KKYYYYYYKK...","....KKKKKKKK....",
                ".......KK......."
            };
            static const char* const heartArt[16] = {
                "................","................","..KKKK....KKKK..",".KRRRRK..KRRRRK.","KRRPPRRKKRRPPRRK",
                "KRRPPRRRRRRPPRRK","KRRRRRRRRRRRRRRK","KRRRRRRRRRRRRRRK",".KRRRRRRRRRRRRK.","..KRRRRRRRRRRK..",
                "...KRRRRRRRRK...","....KRRRRRRK....",".....KRRRRK.....","......KRRK......",".......KK.......",
                "................"
            };
            auto iconColor = [](char c) -> cat::RGBA {
                switch (c) {
                    case 'K': return {56, 39, 31, 255};
                    case 'C': return {109, 203, 233, 255};
                    case 'Y': return {252, 207, 104, 255};
                    case 'W': return {255, 250, 230, 255};
                    case 'R': return {239, 90, 131, 255};
                    case 'P': return {255, 188, 204, 255};
                    default: return {0, 0, 0, 0};
                }
            };
            auto drawArt = [&](const char* const* art, double ox, double oy, double pixel) {
                for (int yy = 0; yy < 16; ++yy) {
                    for (int xx = 0; xx < 16; ++xx) {
                        char c = art[yy][xx];
                    if (c == '.') continue;
                    ctx.setFillStyle(iconColor(c));
                    // Snap each art pixel to a whole physical pixel boundary;
                    // fractional DPI scaling then stays crisp instead of blurring.
                    long x0 = std::lround(ox + xx * pixel), x1 = std::lround(ox + (xx + 1) * pixel);
                    long y0 = std::lround(oy + yy * pixel), y1 = std::lround(oy + (yy + 1) * pixel);
                    ctx.beginPath();
                    ctx.moveTo(static_cast<double>(x0), static_cast<double>(y0));
                    ctx.lineTo(static_cast<double>(x1), static_cast<double>(y0));
                    ctx.lineTo(static_cast<double>(x1), static_cast<double>(y1));
                    ctx.lineTo(static_cast<double>(x0), static_cast<double>(y1));
                        ctx.closePath(); ctx.fill();
                    }
                }
            };
            drawArt(clockArt, 16.0 * s, (52.0 + kPinShift) * s, 1.75 * s);
            drawArt(coinArt,  16.0 * s, (90.0 + kPinShift) * s, 1.75 * s);
            drawArt(heartArt, 16.0 * s, (122.0 + kPinShift) * s, 2.0 * s);
            // Direct-feeding strip: eight clickable pixel food buttons in the
            // same frosted panel. The actual click is resolved by the gesture
            // controller from the global mouse hook.
            int slot = px(38.0), iconPx = px(30.0);
            int stripX = (W - slot * 8) / 2, stripY = px(202.0 + kPinShift);
            raiseFeedLayoutValid = false;
            for (int i = 0; i < 8; ++i) {
                int bx = stripX + i * slot, by = stripY;
                raiseFeedRects[i] = {x + bx, y + by, x + bx + slot, y + by + slot};
                HBITMAP icon = makeRaiseFoodIconBitmap(i);
                if (!icon) continue;
                uint32_t pixels[16 * 16]{};
                BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = 16; bi.bmiHeader.biHeight = -16;
                bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
                HDC sdc = GetDC(nullptr);
                int got = sdc ? GetDIBits(sdc, icon, 0, 16, pixels, &bi, DIB_RGB_COLORS) : 0;
                if (sdc) ReleaseDC(nullptr, sdc);
                DeleteObject(icon);
                if (got != 16) continue;
                int ox = bx + (slot - iconPx) / 2, oy = by + (slot - iconPx) / 2;
                for (int iy = 0; iy < iconPx; ++iy) for (int ix = 0; ix < iconPx; ++ix) {
                    int sx = ix * 16 / iconPx, sy = iy * 16 / iconPx;
                    uint32_t sp = pixels[sy * 16 + sx];
                    if ((sp >> 24) < 128) continue;
                    uint32_t& dp = dst[static_cast<size_t>(oy + iy) * W + ox + ix];
                    dp = (dp & 0xFF000000u) | (sp & 0x00FFFFFFu);
                }
                raiseFeedLayoutValid = true;
            }
            raisePanelX = x; raisePanelY = y;
            raisePanelBaseW = W; raisePanelBaseH = H; raisePanelLightGlass = lightGlass;
            raisePanelBase.assign(dst, dst + static_cast<size_t>(W) * H);
        }

        const int textR = lightGlass ? 32 : 248;
        const int textG = lightGlass ? 34 : 249;
        const int textB = lightGlass ? 44 : 252;
        HDC screen = GetDC(nullptr);
        if (!screen) return false;
        auto blendText = [&](const std::wstring& text, int tx, int ty, int tw, int th, HFONT font, UINT fmt, COLORREF col) {
            if (!font || tw <= 0 || th <= 0) return;
            HDC dc = CreateCompatibleDC(screen);
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = tw;
            bi.bmiHeader.biHeight = -th;
            bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
            void* tb = nullptr;
            HBITMAP bmp = dc ? CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &tb, nullptr, 0) : nullptr;
            if (dc && bmp && tb) {
                HGDIOBJ oldBmp = SelectObject(dc, bmp);
                HGDIOBJ oldFont = SelectObject(dc, font);
                std::memset(tb, 0, static_cast<size_t>(tw) * th * 4);
                SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
                RECT tr{0, 0, tw, th}; DrawTextW(dc, text.c_str(), -1, &tr, fmt | DT_NOPREFIX);
                const uint32_t* mask = static_cast<const uint32_t*>(tb);
                int sr = GetRValue(col), sg = GetGValue(col), sb = GetBValue(col);
                for (int yy = 0; yy < th; ++yy) {
                    for (int xx = 0; xx < tw; ++xx) {
                        uint32_t mp = mask[static_cast<size_t>(yy) * tw + xx];
                        int cov = std::max({static_cast<int>(mp & 0xFF), static_cast<int>((mp >> 8) & 0xFF),
                                            static_cast<int>((mp >> 16) & 0xFF)});
                        if (cov <= 0) continue;
                        size_t di = static_cast<size_t>(ty + yy) * W + static_cast<size_t>(tx + xx);
                        uint32_t bg = dst[di];
                        int a = (bg >> 24) & 0xFF, br = (bg >> 16) & 0xFF, bgc = (bg >> 8) & 0xFF, bb = bg & 0xFF;
                        int oa = cov + a * (255 - cov) / 255;
                        int orr = (sr * cov + br * (255 - cov)) / 255;
                        int og = (sg * cov + bgc * (255 - cov)) / 255;
                        int ob = (sb * cov + bb * (255 - cov)) / 255;
                        dst[di] = (static_cast<uint32_t>(oa) << 24) | (static_cast<uint32_t>(orr) << 16) |
                                  (static_cast<uint32_t>(og) << 8) | static_cast<uint32_t>(ob);
                    }
                }
                SelectObject(dc, oldBmp); SelectObject(dc, oldFont);
            }
            if (bmp) DeleteObject(bmp);
            if (dc) DeleteDC(dc);
        };
        const wchar_t* face = L"HarmonyOS Sans SC";
        auto makeFont = [&](double dipPx, int weight) {
            return CreateFontW(-std::max(9, static_cast<int>(std::lround(dipPx * s))), 0, 0, 0, weight,
                               FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
        };
        HFONT eyebrowFont = makeFont(13.0, FW_SEMIBOLD);
        HFONT titleFont = makeFont(15.0, FW_SEMIBOLD);
        HFONT toastFont = makeFont(12.5, FW_SEMIBOLD);
        HFONT labelFont = makeFont(14.0, FW_MEDIUM);
        HFONT valueFont = makeFont(21.0, FW_SEMIBOLD);
        HFONT detailFont = makeFont(13.0, FW_SEMIBOLD);
        HFONT levelFont = makeFont(20.0, FW_BOLD);
        HFONT sectionFont = makeFont(13.0, FW_SEMIBOLD);
        HFONT hintFont = makeFont(12.0, FW_MEDIUM);
        HFONT coinFont = makeFont(15.0, FW_SEMIBOLD);
        HFONT pinLabelFont = makeFont(10.5, FW_SEMIBOLD);
        HFONT pinNameFont = makeFont(13.5, FW_SEMIBOLD);
        HFONT pinStatusFont = makeFont(11.5, FW_SEMIBOLD);
        COLORREF ink = RGB(textR, textG, textB);
        COLORREF muted = lightGlass ? RGB(86, 95, 111) : RGB(198, 207, 221);
        COLORREF accent = lightGlass ? RGB(126, 71, 12) : RGB(255, 200, 128);

        // Dynamic affection progress bar, drawn over the cached glass so the
        // cached background (and the opacity-adjustable frosted material) stays untouched.
        auto& barCanvas = timeTipWin.canvas();
        barCanvas.resetState();
        const double barX = px(58.0), barY = px(154.0 + kPinShift);
        const double barW = std::max(1.0, static_cast<double>(W - px(58.0) - px(20.0)));
        const double barH = std::max(3.0, 4.0 * s);
        auto capsule = [&](double rx, double ry, double rw, double rh, cat::RGBA col) {
            if (rw <= 0.0 || rh <= 0.0) return;
            const double r = rh * 0.5;
            barCanvas.setFillStyle(col);
            barCanvas.beginPath();
            if (rw <= rh) {
                barCanvas.arc(rx + rw * 0.5, ry + r, rw * 0.5, 0.0, 6.283185307179586);
            } else {
                barCanvas.moveTo(rx + r, ry);
                barCanvas.lineTo(rx + rw - r, ry);
                barCanvas.arc(rx + rw - r, ry + r, r, -1.5707963267948966, 1.5707963267948966);
                barCanvas.lineTo(rx + r, ry + rh);
                barCanvas.arc(rx + r, ry + r, r, 1.5707963267948966, 4.71238898038469);
            }
            barCanvas.closePath();
            barCanvas.fill();
        };
        capsule(barX, barY, barW, barH,
                cat::RGBA{static_cast<uint8_t>(textR), static_cast<uint8_t>(textG), static_cast<uint8_t>(textB), 42});
        const double xpRatio = prog.need > 0
            ? std::clamp(static_cast<double>(prog.exp) / static_cast<double>(prog.need), 0.0, 1.0)
            : 0.0;
        if (xpRatio > 0.0) {
            const cat::RGBA fillColor = lightGlass ? cat::RGBA{214, 126, 58, 255} : cat::RGBA{250, 174, 102, 255};
            capsule(barX, barY, std::min(barW, std::max(barH, barW * xpRatio)), barH, fillColor);
        }

        constexpr UINT lineV = DT_SINGLELINE | DT_VCENTER;

        // 置顶任务条：画在缓存毛玻璃之上（底图 raisePanelBase 不含它），
        // 切换置顶或每日进度变化只重绘这一层，底图与毛玻璃参数保持不变。
        {
            const double sx = 20.0 * s, sy = 48.0 * s;
            const double sw = std::max(1.0, static_cast<double>(W) - 40.0 * s), sh = 40.0 * s;
            const bool hasPin = raisePinnedTask >= 0 && raisePinnedTask < static_cast<int>(std::size(kRaiseDailyTasks));
            auto roundRect = [&](double rx, double ry, double rw, double rh, double rad, cat::RGBA col) {
                if (rw <= 0.0 || rh <= 0.0) return;
                const double r = std::min(rad, std::min(rw, rh) * 0.5);
                const double halfPi = 1.5707963267948966;
                barCanvas.setFillStyle(col);
                barCanvas.beginPath();
                barCanvas.moveTo(rx + r, ry);
                barCanvas.lineTo(rx + rw - r, ry);
                barCanvas.arc(rx + rw - r, ry + r, r, -halfPi, 0.0);
                barCanvas.lineTo(rx + rw, ry + rh - r);
                barCanvas.arc(rx + rw - r, ry + rh - r, r, 0.0, halfPi);
                barCanvas.lineTo(rx + r, ry + rh);
                barCanvas.arc(rx + r, ry + rh - r, r, halfPi, 2.0 * halfPi);
                barCanvas.lineTo(rx, ry + r);
                barCanvas.arc(rx + r, ry + r, r, 2.0 * halfPi, 3.0 * halfPi);
                barCanvas.closePath();
                barCanvas.fill();
            };
            const cat::RGBA pinFill = hasPin
                ? (lightGlass ? cat::RGBA{255, 241, 223, 214} : cat::RGBA{248, 170, 96, 36})
                : (lightGlass ? cat::RGBA{37, 48, 79, 16} : cat::RGBA{255, 255, 255, 16});
            const cat::RGBA pinBorder = hasPin
                ? (lightGlass ? cat::RGBA{220, 143, 78, 105} : cat::RGBA{248, 170, 96, 92})
                : (lightGlass ? cat::RGBA{37, 48, 79, 42} : cat::RGBA{255, 255, 255, 38});
            roundRect(sx, sy, sw, sh, 12.0 * s, pinBorder);
            roundRect(sx + s, sy + s, sw - 2.0 * s, sh - 2.0 * s, 11.0 * s, pinFill);
            const cat::RGBA pinGlyph = hasPin
                ? (lightGlass ? cat::RGBA{203, 112, 44, 255} : cat::RGBA{255, 206, 146, 255})
                : (lightGlass ? cat::RGBA{112, 122, 146, 255} : cat::RGBA{176, 188, 210, 255});
            const double gx = sx + 13.0 * s, gy = sy + 11.0 * s, gw = 12.0 * s, gh = 18.0 * s;
            barCanvas.setFillStyle(pinGlyph);
            barCanvas.beginPath();
            barCanvas.moveTo(gx, gy);
            barCanvas.lineTo(gx + gw, gy);
            barCanvas.lineTo(gx + gw, gy + gh);
            barCanvas.lineTo(gx + gw * 0.5, gy + gh * 0.72);
            barCanvas.lineTo(gx, gy + gh);
            barCanvas.closePath();
            barCanvas.fill();

            const int pinTextX = static_cast<int>(std::lround(sx + 34.0 * s));
            const int pinRight = static_cast<int>(std::lround(sx + sw - 12.0 * s));
            const int pinTop = static_cast<int>(std::lround(sy));
            const int statusW = px(128.0);
            const int nameW = std::max(px(24.0), (pinRight - statusW - px(6.0)) - pinTextX);
            blendText(L"置顶任务", pinTextX, pinTop + px(4.0), px(150.0), px(14.0), pinLabelFont,
                      DT_LEFT | lineV, accent);
            if (hasPin) {
                const size_t ti = static_cast<size_t>(raisePinnedTask);
                const auto& task = kRaiseDailyTasks[ti];
                const bool done = raiseDailyTaskDone(ti);
                const bool claimed = (raiseDailyMask & (1u << raisePinnedTask)) != 0;
                const unsigned long long target = task.kind == 0 ? task.target : task.target / 60000ULL;
                const unsigned long long value = task.kind == 0 ? raiseDailyFeedCount : raiseDailyActiveMs / 60000ULL;
                std::wstring status;
                if (claimed) status = L"已领取 · +" + std::to_wstring(task.reward) + L" 金币";
                else if (done) status = L"已完成 · +" + std::to_wstring(task.reward) + L" 金币";
                else status = std::to_wstring(std::min(value, target)) + L" / " + std::to_wstring(target) +
                              L" · +" + std::to_wstring(task.reward) + L" 金币";
                blendText(task.name, pinTextX, pinTop + px(17.0), nameW, px(19.0), pinNameFont,
                          DT_LEFT | lineV | DT_END_ELLIPSIS, ink);
                blendText(status, pinRight - statusW, pinTop + px(17.0), statusW, px(19.0), pinStatusFont,
                          DT_RIGHT | lineV, (done && !claimed) ? accent : muted);
            } else {
                blendText(L"还没有置顶任务", pinTextX, pinTop + px(17.0), nameW, px(19.0), pinNameFont,
                          DT_LEFT | lineV, ink);
                blendText(L"在托盘菜单选择", pinRight - statusW, pinTop + px(17.0), statusW, px(19.0),
                          pinStatusFont, DT_RIGHT | lineV, muted);
            }
        }

        const int titleX = px(126.0), titleW = W - px(146.0);
        blendText(L"养成模式", px(32.0), px(8.0), px(96.0), px(24.0), eyebrowFont,
                  DT_LEFT | lineV, muted);
        double paintNow = nowMs();
        if (!raiseToastText.empty() && paintNow >= raiseToastStartMs && paintNow < raiseToastUntilMs) {
            double tt = std::clamp((paintNow - raiseToastStartMs) / 950.0, 0.0, 1.0);
            int rise = px(3.0 * tt);
            blendText(raiseToastText, titleX, px(8.0) - rise, titleW, px(24.0), toastFont,
                      DT_RIGHT | lineV, accent);
        } else {
            blendText(raiseTitleFor(prog.level), titleX, px(8.0), titleW, px(24.0), titleFont,
                      DT_RIGHT | lineV, accent);
        }

        int labelX = px(58.0), labelW = px(96.0);
        int valueX = px(140.0), valueW = W - valueX - px(20.0);
        blendText(L"养成时长", labelX, px(48.0 + kPinShift), labelW, px(38.0), labelFont, DT_LEFT | lineV, ink);
        blendText(L"金钱", labelX, px(86.0 + kPinShift), labelW, px(38.0), labelFont, DT_LEFT | lineV, ink);
        blendText(L"好感度", labelX, px(124.0 + kPinShift), labelW, px(24.0), labelFont, DT_LEFT | lineV, ink);
        unsigned long long totalSec = raiseActiveMs / 1000ULL;
        wchar_t timeText[96]{};
        swprintf_s(timeText, L"%02llu:%02llu:%02llu", totalSec / 3600ULL, (totalSec / 60ULL) % 60ULL, totalSec % 60ULL);
        blendText(timeText, valueX, px(48.0 + kPinShift), valueW, px(38.0), valueFont, DT_RIGHT | lineV, ink);
        blendText(std::to_wstring(raiseBalance()) + L" 元", valueX, px(86.0 + kPinShift), valueW, px(38.0), valueFont,
                  DT_RIGHT | lineV, ink);
        blendText(std::to_wstring(prog.exp) + L" / " + std::to_wstring(prog.need) + L" 经验",
                  valueX, px(124.0 + kPinShift), valueW, px(24.0), detailFont, DT_RIGHT | lineV, ink);
        blendText(L"¥", px(16.0), px(90.0 + kPinShift), px(28.0), px(28.0), coinFont,
                  DT_CENTER | lineV, RGB(94, 59, 24));
        blendText(std::to_wstring(prog.level), px(16.0), px(122.0 + kPinShift), px(32.0), px(32.0), levelFont,
                  DT_CENTER | lineV, RGB(255, 255, 255));
        blendText(L"快捷投喂", px(20.0), px(180.0 + kPinShift), px(120.0), px(20.0), sectionFont, DT_LEFT | lineV, ink);
        blendText(L"点击图标喂食", px(140.0), px(180.0 + kPinShift), W - px(140.0) - px(20.0), px(20.0), hintFont,
                  DT_RIGHT | lineV, muted);
        if (eyebrowFont) DeleteObject(eyebrowFont);
        if (titleFont) DeleteObject(titleFont);
        if (toastFont) DeleteObject(toastFont);
        if (labelFont) DeleteObject(labelFont);
        if (valueFont) DeleteObject(valueFont);
        if (detailFont) DeleteObject(detailFont);
        if (levelFont) DeleteObject(levelFont);
        if (sectionFont) DeleteObject(sectionFont);
        if (hintFont) DeleteObject(hintFont);
        if (coinFont) DeleteObject(coinFont);
        if (pinLabelFont) DeleteObject(pinLabelFont);
        if (pinNameFont) DeleteObject(pinNameFont);
        if (pinStatusFont) DeleteObject(pinStatusFont);
        ReleaseDC(nullptr, screen);
        bool ok = timeTipWin.present(x, y, static_cast<uint8_t>(std::clamp(layerAlpha, 0, 255)));
        if (!ok) timeTipWin.hide(false);
        return ok;
    }

    bool showRaisePanel(double now, bool reuseBase = false, int layerAlpha = 255) {
        updateRaiseClock(false);
        RaiseProgress prog = raiseProgressFor(raiseTotalXp);
        if (!drawRaisePanel(prog, reuseBase, layerAlpha)) return false;
        if (!reuseBase) {
            raisingPanelShown.store(true, std::memory_order_release);
            raisePanelDismissRequested.store(false, std::memory_order_release);
            raisePanelClickX.store(-1, std::memory_order_relaxed);
            raisePanelClickY.store(-1, std::memory_order_relaxed);
            // Do not reuse timeBubbleHeld: this panel stays open after the opening
            // buttons are released and is dismissed by a fresh left click.
            timeBubbleHeld = false;
            timeBubbleHideAt = 0.0;
        }
        (void)now;
        return true;
    }

    bool showTimeBubble(double now, const std::wstring* overrideText = nullptr) {
        raisingPanelShown = false;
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
        if (!pinned) updateMonitorFor(pt);
        const bool offsetChanged = updateCursorPlacement(pt, now);
        if (isCatInteractionSuppressed()) {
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
        const bool pointerMoved = !hasPrevPt || prevPt.x != pt.x || prevPt.y != pt.y;
        if (pointerMoved) {
            hasPrevPt = true;
            prevPt = pt;
            lastMoveMs = now;
            updateMonitorFor(pt);
            double dipX = (pt.x - monRect.left) / dpiScale;
            double dipY = (pt.y - monRect.top) / dpiScale;
            ensureController(dipX, dipY, now);
            ctrl->setScale(sizeVal / 100.0);
            controllerPointerMove(dipX, dipY, now);
        } else if (offsetChanged) {
            double dipX = (pt.x - monRect.left) / dpiScale;
            double dipY = (pt.y - monRect.top) / dpiScale;
            ensureController(dipX, dipY, now);
            if (ctrl) {
                ctrl->setScale(sizeVal / 100.0);
                controllerPointerMove(dipX, dipY, now);
            }
        }
    }

    void renderFrame(double now) {
        updateRaiseClock();
        updateTextInputAutoHide(now);
        updateRaisePanelGesture(now);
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

        if (isCatHiddenForDisplay()) {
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
        if (customCatEnabled) {
            // Workshop colors are applied to the original procedural rig:
            // every pose, animation, outline, shading and facial detail stays.
            int style = std::clamp(customPatternStyle, 0, 3);
            opts.coat = style >= 2 ? cat::CatCoat::Calico : cat::CatCoat::Orange;
            opts.customColors = true;
            opts.customFur = cat::RGBA::fromHex(customFur & 0xFFFFFFu);
            opts.customPattern = cat::RGBA::fromHex(customPattern & 0xFFFFFFu);
            opts.customEye = cat::RGBA::fromHex(customEye & 0xFFFFFFu);
            opts.customPupil = cat::RGBA::fromHex(customPupil & 0xFFFFFFu);
            opts.customPupilScale = std::clamp(customPupilSize, 15, 100) / 100.0;
            opts.customPatternStyle = style;
            uint32_t pat = customPattern & 0xFFFFFFu;
            uint32_t accent = static_cast<uint32_t>(((pat >> 16 & 255) * 55 / 100) << 16 |
                                                    ((pat >> 8 & 255) * 55 / 100) << 8 |
                                                    ((pat & 255) * 55 / 100));
            opts.customAccent = cat::RGBA::fromHex(style == 2 ? pat : accent);
        }
        rig.draw(ctx, drawPose, opts);
        ctx.restore();

        int layerAlpha = static_cast<int>(std::lround(std::clamp(catOpacity, 10, 100) * 2.55));
        if (textInputHidden && textInputHideMode == 0) {
            // Text-input semi-transparent mode: a quiet 30% ghost that leaves
            // typed text readable while keeping the cat softly visible.
            layerAlpha = std::min(layerAlpha, static_cast<int>(std::lround(255.0 * 0.30)));
        }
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
        // Capture the last active slice before suspending, and rebase when
        // resuming, so user pause and fullscreen auto-silence never accrue.
        if (raisingEnabled) updateRaiseClock(false);
        suspended = wantSuspend;
        syncKeyboardActivity();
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

    bool isCatHiddenForDisplay() const { return hideCat || (textInputHidden && textInputHideMode == 1); }
    bool isCatInteractionSuppressed() const { return isCatHiddenForDisplay(); }

    void setTextInputHidden(bool active, double now) {
        if (textInputHidden == active) return;
        const bool wasHidden = isCatHiddenForDisplay();
        textInputHidden = active;
        textInputClearAtMs = 0.0;
        applyTextVisibilityChange(wasHidden, now);
    }

    void applyTextVisibilityChange(bool wasHidden, double now) {
        // Dimming only changes layer alpha. Keep gestures and queued taps alive.
        const bool hidden = isCatHiddenForDisplay();
        if (wasHidden == hidden) return;
        if (hidden) {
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
            sharedScratch.release();
            inLowPowerTier.store(false, std::memory_order_relaxed);
            wakeSignaled.store(false, std::memory_order_relaxed);
        } else {
            hasPrevPt = false;
            updateSpriteSizes();
            lastMoveMs = now;
        }
    }

    bool textInputModeActive() const {
        // 1) Recent text-producing keyboard activity. This works even in apps
        //    (games, Electron, custom-drawn editors, remote desktops) that do
        //    not expose a Win32 caret or the standard I-beam cursor slot.
        //    Only a timestamp is kept, never the typed characters.
        if (recentKeyboardActivity(GetTickCount64())) return true;
        // 2) Foreground control owns a Win32 text caret (covers typing anywhere,
        //    including when our themed wand / laser cursor is currently drawn).
        HWND fg = GetForegroundWindow();
        if (fg) {
            DWORD tid = GetWindowThreadProcessId(fg, nullptr);
            GUITHREADINFO gti{}; gti.cbSize = sizeof(gti);
            // Some UI toolkits report a dummy 1x1 caret at (0,0) for every
            // focused window (labels included). Require a real caret rectangle
            // so we do not dim the cat in non-text windows.
            if (tid && GetGUIThreadInfo(tid, &gti) && gti.hwndCaret &&
                gti.rcCaret.right > gti.rcCaret.left && gti.rcCaret.bottom > gti.rcCaret.top &&
                (gti.rcCaret.right > 1 || gti.rcCaret.bottom > 1)) return true;
        }
        // 3) The pointer itself is over a text field and Windows selected the
        //    I-beam cursor slot (works even without keyboard focus, e.g. read-only text).
        return cat::LaserCursor::isTextCursorShown();
    }

    void updateTextInputAutoHide(double now) {
        if (selfTest) return;
        if (!autoHideTextInput) {
            if (textInputHidden) setTextInputHidden(false, now);
            return;
        }
        if (now < nextTextInputProbeMs) return;
        nextTextInputProbeMs = now + 12.0;
        bool active = textInputModeActive();
        if (active) {
            textInputClearAtMs = 0.0;
            if (!textInputHidden) setTextInputHidden(true, now);
        } else if (textInputHidden) {
            if (textInputClearAtMs == 0.0) textInputClearAtMs = now + 80.0;
            else if (now >= textInputClearAtMs) setTextInputHidden(false, now);
        }
    }

    // Probe text-field focus / caret / typing on the 10 ms timer thread instead of
    // waiting for the next animation frame. When the hide state flips, wake the
    // render loop immediately so the 30% ghost appears without extra render latency.
    void pollTextInputAutoHide() {
        if (selfTest || suspended || closing || hideCat || !autoHideTextInput) return;
        const bool wasHidden = textInputHidden;
        updateTextInputAutoHide(nowMs());
        if (wasHidden != textInputHidden) PostMessageW(msgHwnd, WM_APP_WAKE, 0, 0);
    }

    void toggleAutoHideTextInput() {
        if (selfTest) return;
        autoHideTextInput = !autoHideTextInput;
        nextTextInputProbeMs = 0.0;
        if (!autoHideTextInput) setTextInputHidden(false, nowMs());
        syncKeyboardActivity();
        savePrefs();
    }

    // Touchpad contact can update GetLastInputInfo without a matching mouse
    // event. Use keyboard notifications for the typing timer instead.
    void syncKeyboardActivity() {
        const bool enable = autoHideTextInput && !hideCat && !suspended && !closing;
        lastTextKeyTickMs = 0;
        if (selfTest || keyboardActivityRegistered == enable) return;
        RAWINPUTDEVICE device{};
        device.usUsagePage = 0x01; // Generic Desktop
        device.usUsage = 0x06; // Keyboard
        device.dwFlags = enable ? RIDEV_INPUTSINK : RIDEV_REMOVE;
        device.hwndTarget = enable ? msgHwnd : nullptr;
        // Caret and I-beam detection still work if registration fails.
        if (RegisterRawInputDevices(&device, 1, sizeof(device)))
            keyboardActivityRegistered = enable;
    }

    void noteRawInput(const RAWINPUTHEADER& header) {
        // A precision touchpad report can have a null device handle.
        // Pointer input must neither start nor extend the typing timer.
        if (header.dwType != RIM_TYPEKEYBOARD || !header.hDevice) return;
        RID_DEVICE_INFO info{};
        info.cbSize = sizeof(info);
        UINT size = sizeof(info);
        if (GetRawInputDeviceInfoW(header.hDevice, RIDI_DEVICEINFO, &info, &size) == UINT(-1) ||
            info.dwType != RIM_TYPEKEYBOARD) return;
        lastTextKeyTickMs = GetTickCount64();
        nextTextInputProbeMs = 0.0;
    }

    bool recentKeyboardActivity(ULONGLONG tick) const {
        return lastTextKeyTickMs && tick >= lastTextKeyTickMs && tick - lastTextKeyTickMs <= 1400;
    }

    void setTextInputHideMode(int mode) {
        mode = std::clamp(mode, 0, 1);
        if (textInputHideMode == mode) return;
        const bool wasHidden = isCatHiddenForDisplay();
        textInputHideMode = mode;
        nextTextInputProbeMs = 0.0;
        applyTextVisibilityChange(wasHidden, nowMs());
        if (!selfTest) savePrefs();
    }

    struct UpdateJob { App* app; catup::Route route; };
    static DWORD WINAPI updateThreadEntry(LPVOID param) {
        auto* job = static_cast<UpdateJob*>(param); App* self = job->app; catup::Route route = job->route; delete job;
        catup::Outcome oc = catup::performUpdate(route);
        if (oc.result == catup::Ready) { self->updateReadyExe = oc.exePath; self->updateReadyVersion = oc.version; }
        PostMessageW(self->msgHwnd, WM_APP_UPDATE, static_cast<WPARAM>(oc.result), 0);
        return 0;
    }
    void startUpdate(catup::Route route, bool interactive) {
        if (selfTest) return;
        if (updateBusy.exchange(true)) {
    if (interactive) MessageBoxW(msgHwnd, L"更新任务正在进行中，请稍候。", L"小猫光标 · 软件更新", MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
            return;
        }
        updateInteractive.store(interactive);
        updateReadyExe.clear(); updateReadyVersion.clear();
        auto* job = new UpdateJob{this, route};
        HANDLE th = CreateThread(nullptr, 0, updateThreadEntry, job, 0, nullptr);
    if (!th) { delete job; updateBusy.store(false); if (interactive) MessageBoxW(msgHwnd, L"无法启动更新线程。", L"小猫光标 · 软件更新", MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND); return; }
        CloseHandle(th);
        if (interactive) updateTrayTip(L"猫猫光标 · 正在检查更新…");
    }
    bool launchReadyUpdate() {
        if (updateReadyExe.empty()) return false;
        std::wstring cmd = L"\"" + updateReadyExe + L"\" --wait-pid " + std::to_wstring(GetCurrentProcessId());
        std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(0);
        STARTUPINFOW si{}; si.cb = sizeof(si); PROCESS_INFORMATION pi{};
        if (!CreateProcessW(updateReadyExe.c_str(), buf.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false;
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return true;
    }
    void toggleAutoUpdate() {
        autoUpdateEnabled = !autoUpdateEnabled; savePrefs();
    }

    // Hide/show only the cat sprite. Unlike "pause and restore system pointer",
    // this leaves the custom cursor, tray UI, taskbar text and records running.
    void toggleHideCat() {
        if (selfTest) return;
        hideCat = !hideCat;
        syncKeyboardActivity();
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
        if (next == coat && !customCatEnabled) return;
        coat = next;
        customCatEnabled = false;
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
        if (textInputHidden && textInputHideMode == 1) targetHz = std::min(targetHz, 30);
        // Panel fade-in is a short, high-priority visual animation: run its
        // ticks at the display's full refresh rate, not the low idle cadence
        // and not the user's normal animation/FPS cap. Normal cadence resumes
        // as soon as the fade has finished.
        if (raisePanelFading || now < raiseToastUntilMs) targetHz = std::clamp(monHz, 30, 360);
        lastTargetHz_ = targetHz;
        bool lowPower = (targetHz < activeHz);
        inLowPowerTier.store(lowPower, std::memory_order_relaxed);
        if (!lowPower) wakeSignaled.store(false, std::memory_order_relaxed);
        LARGE_INTEGER due{};
        due.QuadPart = -static_cast<LONGLONG>(10000000.0 / targetHz);
        SetWaitableTimer(waitTimer, &due, 0, nullptr, nullptr, FALSE);
    }
};


// Frosted, rounded, clickable total-control panel for the tray's top-level menu.
// Subsetting menus continue to use the native OS popup so all original commands,
// nested check states and pixel food icons stay intact.
struct GlassTrayPanel;
static GlassTrayPanel* g_glassTray = nullptr;

struct GlassTrayPanel {
    struct Row {
        UINT id = 0;
        std::wstring text;
        HMENU submenu = nullptr;
        HBITMAP bitmap = nullptr;
        bool separator = false, disabled = false, checked = false;
        int top = 0, height = 0;
    };
    App* app = nullptr;
    HWND hwnd = nullptr;
    HDC mem = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ oldBmp = nullptr;
    uint32_t* bits = nullptr;
    HFONT font = nullptr;
    std::vector<Row> rows;
    std::vector<uint32_t> blurred;
    int W = 0, H = 0, sx = 0, sy = 0, hover = -1;
    double s = 1.0;
    bool done = false, activated = false;
    UINT choice = 0;
    HMENU choiceSub = nullptr;
    POINT clickScreen{};
    int fadeAlpha = 255;
    ULONGLONG fadeStartTick = 0;
    bool fading = false;

    ~GlassTrayPanel() { cleanup(); }
    void cleanup() {
        if (g_glassTray == this) g_glassTray = nullptr;
        if (hwnd) { DestroyWindow(hwnd); hwnd = nullptr; }
        if (mem) { if (oldBmp) SelectObject(mem, oldBmp); oldBmp = nullptr; }
        if (dib) { DeleteObject(dib); dib = nullptr; }
        if (mem) { DeleteDC(mem); mem = nullptr; }
        if (font) { DeleteObject(font); font = nullptr; }
        bits = nullptr;
    }

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        auto* self = g_glassTray;
        switch (msg) {
            case WM_MOUSEMOVE:
                if (self) self->onMove(static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)));
                return 0;
            case WM_LBUTTONUP:
                if (self) self->onClick(static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)));
                return 0;
            case WM_RBUTTONUP:
                if (self) self->done = true;
                return 0;
            case WM_KEYDOWN:
                if (wp == VK_ESCAPE && self) self->done = true;
                return 0;
            case WM_ACTIVATE:
                if (self) {
                    if (LOWORD(wp) == WA_INACTIVE) { if (self->activated) self->done = true; }
                    else self->activated = true;
                }
                return 0;
            case WM_MOUSEACTIVATE: return MA_ACTIVATE;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    bool prepare(HMENU root, App* owner) {
        app = owner;
        s = std::max(0.75, app->dpiScale);
        HDC screen = GetDC(nullptr);
        if (!screen) return false;
        NONCLIENTMETRICSW ncm{}; ncm.cbSize = sizeof(ncm);
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
        font = CreateFontIndirectW(&ncm.lfMenuFont);
        HDC dc = CreateCompatibleDC(screen);
        HGDIOBJ old = font && dc ? SelectObject(dc, font) : nullptr;
        TEXTMETRICW tm{};
        GetTextMetricsW(dc, &tm);
        int leftPad = static_cast<int>(std::lround(14.0 * s));
        int checkSlot = static_cast<int>(std::lround(23.0 * s));
        int gap = static_cast<int>(std::lround(8.0 * s));
        int arrowSlot = static_cast<int>(std::lround(18.0 * s));
        int rightPad = static_cast<int>(std::lround(14.0 * s));
        int top = static_cast<int>(std::lround(8.0 * s));
        int maxW = 0;
        int count = GetMenuItemCount(root);
        for (int i = 0; i < count; ++i) {
            MENUITEMINFOW mi{};
            wchar_t buf[512]{};
            mi.cbSize = sizeof(mi);
            mi.fMask = MIIM_STRING | MIIM_FTYPE | MIIM_STATE | MIIM_SUBMENU | MIIM_ID | MIIM_BITMAP;
            mi.dwTypeData = buf; mi.cch = static_cast<UINT>(std::size(buf) - 1);
            if (!GetMenuItemInfoW(root, static_cast<UINT>(i), TRUE, &mi)) continue;
            Row row;
            row.separator = (mi.fType & MFT_SEPARATOR) != 0;
            row.id = mi.wID; row.submenu = mi.hSubMenu;
            row.bitmap = (mi.hbmpItem && mi.hbmpItem != HBMMENU_CALLBACK) ? mi.hbmpItem : nullptr;
            row.disabled = (mi.fState & (MF_DISABLED | MF_GRAYED)) != 0;
            row.checked = (mi.fState & MF_CHECKED) != 0;
            row.top = top;
            if (row.separator) {
                row.height = std::max(3, static_cast<int>(std::lround(9.0 * s)));
            } else {
                row.text = buf;
                row.height = std::max(static_cast<int>(std::lround(28.0 * s)), static_cast<int>(tm.tmHeight) + static_cast<int>(std::lround(10.0 * s)));
                SIZE ext{}; GetTextExtentPoint32W(dc, row.text.c_str(), static_cast<int>(row.text.size()), &ext);
                int rowW = leftPad + checkSlot + gap + static_cast<int>(ext.cx) + (row.submenu ? arrowSlot : 0) + rightPad;
                maxW = std::max(maxW, rowW);
            }
            top += row.height;
            rows.push_back(std::move(row));
        }
        if (old) SelectObject(dc, old);
        DeleteDC(dc);
        ReleaseDC(nullptr, screen);
        W = std::max(static_cast<int>(std::lround(200.0 * s)), maxW);
        H = top + static_cast<int>(std::lround(8.0 * s));
        POINT cur{}; GetCursorPos(&cur);
        int gapOut = static_cast<int>(std::lround(7.0 * s));
        sx = cur.x; sy = cur.y - H - gapOut;
        HMONITOR mon = MonitorFromPoint(cur, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{}; mi.cbSize = sizeof(mi);
        if (mon && GetMonitorInfoW(mon, &mi)) {
            sx = std::clamp(sx, static_cast<int>(mi.rcWork.left) + 4, static_cast<int>(mi.rcWork.right) - W - 4);
            if (sy < static_cast<int>(mi.rcWork.top) + 4) sy = cur.y + gapOut;
            sy = std::clamp(sy, static_cast<int>(mi.rcWork.top) + 4, static_cast<int>(mi.rcWork.bottom) - H - 4);
        }
        HDC scr2 = GetDC(nullptr);
        mem = CreateCompatibleDC(scr2);
        BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        void* ptr = nullptr;
        dib = CreateDIBSection(scr2, &bi, DIB_RGB_COLORS, &ptr, nullptr, 0);
        ReleaseDC(nullptr, scr2);
        if (!mem || !dib || !ptr || !font) return false;
        oldBmp = SelectObject(mem, dib); bits = static_cast<uint32_t*>(ptr);
        blurred = captureBlurredBackdrop(sx, sy, W, H, std::max(6, static_cast<int>(std::lround(22.0 * s))));
        if (blurred.empty()) blurred.assign(static_cast<size_t>(W) * H, 0x00708090u);
        return true;
    }

    void blendPx(size_t i, int sr, int sg, int sb, int sa) {
        uint32_t d = bits[i];
        int da = d >> 24, dr = d >> 16 & 255, dg = d >> 8 & 255, db = d & 255;
        int oa = sa + da * (255 - sa) / 255;
        int rr = (sr * sa + dr * (255 - sa)) / 255, gg = (sg * sa + dg * (255 - sa)) / 255, bb = (sb * sa + db * (255 - sa)) / 255;
        bits[i] = (static_cast<uint32_t>(oa) << 24) | (static_cast<uint32_t>(rr) << 16) | (static_cast<uint32_t>(gg) << 8) | static_cast<uint32_t>(bb);
    }

    void drawText(const std::wstring& text, int x, int y, int w, int h, HFONT f, COLORREF col, UINT fmt) {
        if (text.empty() || w <= 0 || h <= 0) return;
        HDC screen = GetDC(nullptr);
        HDC dc = CreateCompatibleDC(screen);
        BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        void* tb = nullptr; HBITMAP bmp = dc ? CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &tb, nullptr, 0) : nullptr;
        ReleaseDC(nullptr, screen);
        if (dc && bmp && tb) {
            HGDIOBJ ob = SelectObject(dc, bmp); HGDIOBJ of = SelectObject(dc, f);
            std::memset(tb, 0, static_cast<size_t>(w) * h * 4);
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
            RECT rc{0, 0, w, h}; DrawTextW(dc, text.c_str(), -1, &rc, fmt | DT_NOPREFIX);
            const uint32_t* mask = static_cast<const uint32_t*>(tb);
            int sr = GetRValue(col), sg = GetGValue(col), sb = GetBValue(col);
            for (int yy = 0; yy < h; ++yy) for (int xx = 0; xx < w; ++xx) {
                uint32_t mp = mask[static_cast<size_t>(yy) * w + xx];
                int cov = std::max({static_cast<int>(mp & 255), static_cast<int>((mp >> 8) & 255), static_cast<int>((mp >> 16) & 255)});
                if (cov <= 0) continue;
                size_t di = static_cast<size_t>(y + yy) * W + static_cast<size_t>(x + xx);
                uint32_t bg = bits[di]; int a = bg >> 24, br = bg >> 16 & 255, bgc = bg >> 8 & 255, bb = bg & 255;
                int oa = cov + a * (255 - cov) / 255;
                int rr = (sr * cov + br * (255 - cov)) / 255, gg = (sg * cov + bgc * (255 - cov)) / 255, ob2 = (sb * cov + bb * (255 - cov)) / 255;
                bits[di] = (static_cast<uint32_t>(oa) << 24) | (static_cast<uint32_t>(rr) << 16) | (static_cast<uint32_t>(gg) << 8) | static_cast<uint32_t>(ob2);
            }
            SelectObject(dc, ob); SelectObject(dc, of);
        }
        if (bmp) DeleteObject(bmp);
        if (dc) DeleteDC(dc);
    }

    void render() {
        const int leftPad = static_cast<int>(std::lround(14.0 * s));
        const int checkSlot = static_cast<int>(std::lround(23.0 * s));
        const int gap = static_cast<int>(std::lround(8.0 * s));
        const int arrowSlot = static_cast<int>(std::lround(18.0 * s));
        const int rightPad = static_cast<int>(std::lround(14.0 * s));
        const double radius = std::min(H * 0.5 - 0.5, 16.0 * s);
        const double borderW = std::max(1.0, 1.1 * s);
        for (int yy = 0; yy < H; ++yy) for (int xx = 0; xx < W; ++xx) {
            const double px = xx + 0.5, py = yy + 0.5;
            const double qx = std::fabs(px - W * 0.5) - (W * 0.5 - radius);
            const double qy = std::fabs(py - H * 0.5) - (H * 0.5 - radius);
            const double outside = std::hypot(std::max(qx, 0.0), std::max(qy, 0.0));
            const double inside = std::min(std::max(qx, qy), 0.0);
            const double d = outside + inside - radius;
            const double cov = std::clamp(0.5 - d, 0.0, 1.0);
            if (cov <= 0.0) { bits[static_cast<size_t>(yy) * W + xx] = 0; continue; }
            uint32_t blur = blurred[static_cast<size_t>(yy) * W + xx];
            double rr = (blur >> 16 & 255) * 0.22 + 24.0 * 0.78;
            double gg = (blur >> 8 & 255) * 0.22 + 28.0 * 0.78;
            double bb = (blur & 255) * 0.22 + 40.0 * 0.78;
            if (d > -borderW) {
                double e = std::clamp(1.0 - (-d) / borderW, 0.0, 1.0) * 0.42;
                rr = rr * (1 - e) + 255 * e; gg = gg * (1 - e) + 255 * e; bb = bb * (1 - e) + 255 * e;
            }
            int a = static_cast<int>(std::lround(244.0 * cov));
            bits[static_cast<size_t>(yy) * W + xx] = (static_cast<uint32_t>(a) << 24) |
                (static_cast<uint32_t>(std::lround(rr * a / 255.0)) << 16) |
                (static_cast<uint32_t>(std::lround(gg * a / 255.0)) << 8) | static_cast<uint32_t>(std::lround(bb * a / 255.0));
        }
        // soft blue rounded hover row
        if (hover >= 0 && hover < static_cast<int>(rows.size())) {
            const Row& row = rows[hover];
            double rx = 6.0 * s, ry = row.top + 2.0 * s, rw = W - 12.0 * s, rh = row.height - 4.0 * s, rr = 8.0 * s;
            for (int yy = std::max(0, row.top); yy < std::min(H, row.top + row.height); ++yy) for (int xx = 0; xx < W; ++xx) {
                double dx = std::fabs(xx + 0.5 - (rx + rw * .5)) - (rw * .5 - rr);
                double dy = std::fabs(yy + 0.5 - (ry + rh * .5)) - (rh * .5 - rr);
                double d = std::hypot(std::max(dx, 0.0), std::max(dy, 0.0)) + std::min(std::max(dx, dy), 0.0) - rr;
                double cov = std::clamp(0.5 - d, 0.0, 1.0); if (cov <= 0) continue;
                blendPx(static_cast<size_t>(yy) * W + xx, 72, 153, 255, static_cast<int>(std::lround(205.0 * cov)));
            }
        }
        for (const Row& row : rows) {
            if (row.separator) {
                int y = row.top + row.height / 2;
                for (int x = leftPad; x < W - rightPad; ++x) blendPx(static_cast<size_t>(y) * W + x, 255, 255, 255, 34);
                continue;
            }
            COLORREF ink = row.disabled ? RGB(175, 181, 192) : RGB(252, 250, 244);
            if (row.checked) drawText(L"✓", leftPad, row.top, checkSlot, row.height, font, ink, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            else if (row.bitmap) {
                // Food pixel art is stored as a 16x16 32-bit DIB. Blit it into
                // the premultiplied panel buffer so nested glass menus retain it.
                uint32_t pixels[16 * 16]{};
                BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = 16; bi.bmiHeader.biHeight = -16;
                bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
                HDC sdc = GetDC(nullptr);
                int got = sdc ? GetDIBits(sdc, row.bitmap, 0, 16, pixels, &bi, DIB_RGB_COLORS) : 0;
                if (sdc) ReleaseDC(nullptr, sdc);
                if (got == 16) {
                    int ox = leftPad + (checkSlot - 16) / 2;
                    int oy = row.top + (row.height - 16) / 2;
                    for (int iy = 0; iy < 16; ++iy) for (int ix = 0; ix < 16; ++ix) {
                        uint32_t p = pixels[iy * 16 + ix];
                        int a = p >> 24;
                        if (a <= 0) continue;
                        blendPx(static_cast<size_t>(oy + iy) * W + ox + ix, p >> 16 & 255, p >> 8 & 255, p & 255, a);
                    }
                }
            }
            int tx = leftPad + checkSlot + gap;
            int tw = W - tx - rightPad - (row.submenu ? arrowSlot : 0);
            drawText(row.text, tx, row.top, tw, row.height, font, ink, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            if (row.submenu) drawText(L"›", W - rightPad - arrowSlot, row.top, arrowSlot, row.height, font, ink, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        POINT dst{sx, sy}; SIZE sz{W, H}; POINT src{0, 0};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, static_cast<BYTE>(fadeAlpha), AC_SRC_ALPHA};
        UpdateLayeredWindow(hwnd, nullptr, &dst, &sz, mem, &src, 0, &bf, ULW_ALPHA);
    }

    void onFadeTick() {
        if (!fading) return;
        double t = std::clamp(static_cast<double>(GetTickCount64() - fadeStartTick) / 220.0, 0.0, 1.0);
        int alpha = t >= 1.0 ? 255 : static_cast<int>(std::lround((1.0 - std::pow(1.0 - t, 3.0)) * 255.0));
        if (alpha != fadeAlpha) { fadeAlpha = alpha; render(); }
        if (t >= 1.0) fading = false;
    }

    int rowAt(int x, int y) const {
        (void)x;
        for (size_t i = 0; i < rows.size(); ++i)
            if (y >= rows[i].top && y < rows[i].top + rows[i].height) return static_cast<int>(i);
        return -1;
    }
    void onMove(int x, int y) {
        int i = rowAt(x, y);
        if (i >= 0 && (rows[i].separator || rows[i].disabled)) i = -1;
        if (i != hover) { hover = i; render(); }
    }
    void onClick(int x, int y) {
        int i = rowAt(x, y);
        if (i < 0 || rows[i].separator || rows[i].disabled) return;
        choice = rows[i].id; choiceSub = rows[i].submenu;
        clickScreen = {sx + x, sy + y}; done = true;
    }
    UINT run(HMENU root) {
        static bool registered = false;
        if (!registered) {
            WNDCLASSEXW wc{}; wc.cbSize = sizeof(wc); wc.lpfnWndProc = wndProc; wc.hInstance = app->hInst;
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); wc.lpszClassName = L"CatCursorGlassTrayWnd";
            if (!RegisterClassExW(&wc)) return TrackPopupMenuEx(root, TPM_RETURNCMD | TPM_RIGHTBUTTON, sx, sy, app->msgHwnd, nullptr);
            registered = true;
        }
        hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"CatCursorGlassTrayWnd", L"",
                               WS_POPUP, sx, sy, W, H, nullptr, nullptr, app->hInst, nullptr);
        if (!hwnd) return TrackPopupMenuEx(root, TPM_RETURNCMD | TPM_RIGHTBUTTON, sx, sy, app->msgHwnd, nullptr);
        g_glassTray = this;
        fadeAlpha = 0;
        fading = true;
        fadeStartTick = GetTickCount64();
        render();
        ShowWindow(hwnd, SW_SHOW);
        SetForegroundWindow(hwnd);
        SetFocus(hwnd);
        activated = true;
        MSG msg{};
        HANDLE fadeTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!fadeTimer) fadeTimer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        int fadeHz = std::clamp(app->monHz, 30, 360);
        while (!done) {
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) { PostQuitMessage(static_cast<int>(msg.wParam)); done = true; break; }
                TranslateMessage(&msg); DispatchMessageW(&msg);
                if (done) break;
            }
            if (done) break;
            if (fading && fadeTimer) {
                // Pace the fade with a high-resolution waitable timer at the
                // monitor's full native refresh rate (SetTimer coalesces ~15ms).
                LARGE_INTEGER due{};
                due.QuadPart = -static_cast<LONGLONG>(10000000.0 / fadeHz);
                SetWaitableTimer(fadeTimer, &due, 0, nullptr, nullptr, FALSE);
                DWORD wr = MsgWaitForMultipleObjects(1, &fadeTimer, FALSE, INFINITE, QS_ALLINPUT);
                if (wr == WAIT_OBJECT_0) onFadeTick();
            } else {
                BOOL r = GetMessageW(&msg, nullptr, 0, 0);
                if (r <= 0) { if (r == 0) PostQuitMessage(static_cast<int>(msg.wParam)); break; }
                TranslateMessage(&msg); DispatchMessageW(&msg);
            }
        }
        if (fadeTimer) CloseHandle(fadeTimer);
        HMENU sub = choiceSub; UINT chosen = choice; POINT anchor = clickScreen;
        cleanup();
        if (sub) {
            SetForegroundWindow(app->msgHwnd);
            // Every nested options panel uses the same frosted-glass rounded
            // window recursively instead of falling back to a native popup.
            chosen = runGlassTrayPanel(app, sub);
        }
        return chosen;
    }
};

UINT runGlassTrayPanel(App* app, HMENU root) {
    GlassTrayPanel panel;
    if (!panel.prepare(root, app)) return 0;
    return panel.run(root);
}




// Creative color workshop: recolors the original animated CatRig model, with
// selectable pattern styles and independent sclera/pupil colors plus pupil size.
namespace creativeui {
struct ImageTheme {
    uint32_t fur = 0xFFF4A24Bu, pattern = 0xFFC45E1Au, sclera = 0xFFFFF3D6u, pupil = 0xFF2B1608u;
    int style = 0, size = 55, distinctColors = 1;
    double stripeScore = 0.0;
};

inline int colorChannel(uint32_t c, int shift) { return static_cast<int>((c >> shift) & 255u); }
inline double colorDistance(uint32_t a, uint32_t b) {
    double dr = colorChannel(a, 16) - colorChannel(b, 16);
    double dg = colorChannel(a, 8) - colorChannel(b, 8);
    double db = colorChannel(a, 0) - colorChannel(b, 0);
    return std::sqrt(dr * dr + dg * dg + db * db);
}
inline uint32_t mixRgb(uint32_t a, uint32_t b, double t) {
    t = std::clamp(t, 0.0, 1.0);
    uint32_t r = static_cast<uint32_t>(std::lround((a >> 16 & 255) * (1.0 - t) + (b >> 16 & 255) * t));
    uint32_t g = static_cast<uint32_t>(std::lround((a >> 8 & 255) * (1.0 - t) + (b >> 8 & 255) * t));
    uint32_t bl = static_cast<uint32_t>(std::lround((a & 255) * (1.0 - t) + (b & 255) * t));
    return 0xFF000000u | (r << 16) | (g << 8) | bl;
}
inline double colorLuma(uint32_t c) { return 0.2126 * (c >> 16 & 255) + 0.7152 * (c >> 8 & 255) + 0.0722 * (c & 255); }
inline std::wstring hexColor(uint32_t c) {
    wchar_t b[16]{}; std::swprintf(b, 16, L"#%06X", c & 0xFFFFFFu); return b;
}

// Palette extraction for uploaded images. ARGB pixels are sampled on a coarse
// grid, borders resembling the corner background are ignored, dominant colors
// are clustered, then spatial transitions between primary and pattern tones are
// used to suggest tabby stripes vs. larger cow/calico patches.
inline bool analyzeImageTheme(const std::vector<uint32_t>& pixels, int w, int h, ImageTheme& out) {
    if (w <= 0 || h <= 0 || pixels.size() < static_cast<size_t>(w) * h) return false;
    uint32_t corners[4] = {pixels.front(), pixels[w - 1], pixels[static_cast<size_t>(h - 1) * w], pixels.back()};
    auto foreground = [&](uint32_t c) {
        if ((c >> 24) < 128) return false;
        for (uint32_t bg : corners) if ((bg >> 24) >= 200 && colorDistance(c, bg) < 36.0) return false;
        return true;
    };
    int step = std::max(1, std::min(w, h) / 110);
    std::vector<uint32_t> samples; samples.reserve(16000);
    for (int y = 0; y < h; y += step) for (int x = 0; x < w; x += step) {
        uint32_t raw = pixels[static_cast<size_t>(y) * w + x];
        if (foreground(raw)) samples.push_back(raw | 0xFF000000u);
    }
    if (samples.size() < 12) return false;
    struct Bin { unsigned count = 0; uint32_t sr = 0, sg = 0, sb = 0; };
    std::vector<Bin> bins(32768);
    for (uint32_t c : samples) {
        int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
        size_t idx = static_cast<size_t>(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
        bins[idx].count++; bins[idx].sr += r; bins[idx].sg += g; bins[idx].sb += b;
    }
    std::vector<int> populated;
    for (int i = 0; i < static_cast<int>(bins.size()); ++i) if (bins[i].count) populated.push_back(i);
    std::sort(populated.begin(), populated.end(), [&](int a, int b) { return bins[a].count > bins[b].count; });
    std::vector<uint32_t> seeds;
    for (int id : populated) {
        auto& bn = bins[id]; uint32_t c = 0xFF000000u | ((bn.sr / bn.count) << 16) | ((bn.sg / bn.count) << 8) | (bn.sb / bn.count);
        bool isFar = true; for (uint32_t s : seeds) if (colorDistance(s, c) < 52.0) { isFar = false; break; }
        if (isFar) seeds.push_back(c);
        if (seeds.size() >= 5) break;
    }
    if (seeds.empty()) return false;
    struct Cluster { uint32_t rgb; unsigned long long count; };
    std::vector<Cluster> clusters; for (uint32_t s : seeds) clusters.push_back({s, 0});
    for (int iter = 0; iter < 4; ++iter) {
        std::vector<double> sr(clusters.size()), sg(clusters.size()), sb(clusters.size());
        std::vector<unsigned long long> count(clusters.size());
        for (uint32_t c : samples) {
            size_t best = 0; double bd = 1e30;
            for (size_t k = 0; k < clusters.size(); ++k) { double d = colorDistance(c, clusters[k].rgb); if (d < bd) { bd = d; best = k; } }
            sr[best] += c >> 16 & 255; sg[best] += c >> 8 & 255; sb[best] += c & 255; count[best]++;
        }
        for (size_t k = 0; k < clusters.size(); ++k) if (count[k]) {
            clusters[k].rgb = 0xFF000000u | (static_cast<uint32_t>(std::lround(sr[k] / count[k])) << 16) | (static_cast<uint32_t>(std::lround(sg[k] / count[k])) << 8) | static_cast<uint32_t>(std::lround(sb[k] / count[k]));
            clusters[k].count = count[k];
        }
    }
    std::vector<Cluster> live; for (auto& c : clusters) if (c.count) live.push_back(c);
    std::sort(live.begin(), live.end(), [](const Cluster& a, const Cluster& b) { return a.count > b.count; });
    std::vector<Cluster> merged;
    for (auto& c : live) {
        bool found = false;
        for (auto& m : merged) if (colorDistance(m.rgb, c.rgb) < 32.0) {
            unsigned long long total = m.count + c.count;
            m.rgb = mixRgb(m.rgb, c.rgb, static_cast<double>(c.count) / total); m.count = total; found = true; break;
        }
        if (!found) merged.push_back(c);
    }
    std::sort(merged.begin(), merged.end(), [](const Cluster& a, const Cluster& b) { return a.count > b.count; });
    if (merged.empty()) return false;
    unsigned long long total = samples.size();
    out = ImageTheme{};
    out.fur = merged[0].rgb;
    int second = -1;
    for (size_t k = 1; k < merged.size(); ++k) if (merged[k].count * 1000ULL >= total * 35ULL && colorDistance(merged[k].rgb, out.fur) >= 26.0) { second = static_cast<int>(k); break; }
    int distinct = 0;
    for (auto& c : merged) if (c.count * 100ULL >= total * 6ULL && colorDistance(c.rgb, out.fur) >= 38.0) ++distinct;
    out.distinctColors = std::max(1, distinct);
    if (second < 0) {
        out.style = 0;
        out.pattern = mixRgb(out.fur, 0xFF18151Eu, 0.30);
        out.stripeScore = 0.0;
    } else {
        out.pattern = merged[second].rgb;
        long long changed = 0, edges = 0;
        auto classify = [&](uint32_t c) { return colorDistance(c, out.pattern) < colorDistance(c, out.fur) ? 1 : 0; };
        for (int y = 0; y < h; y += step) for (int x = 0; x < w; x += step) {
            uint32_t c = pixels[static_cast<size_t>(y) * w + x];
            if (!foreground(c)) continue;
            int here = classify(c | 0xFF000000u);
            if (x + step < w) { uint32_t n = pixels[static_cast<size_t>(y) * w + x + step]; if (foreground(n)) { ++edges; if (here != classify(n | 0xFF000000u)) ++changed; } }
            if (y + step < h) { uint32_t n = pixels[static_cast<size_t>(y + step) * w + x]; if (foreground(n)) { ++edges; if (here != classify(n | 0xFF000000u)) ++changed; } }
        }
        out.stripeScore = edges ? static_cast<double>(changed) / static_cast<double>(edges) : 0.0;
        if (out.stripeScore >= 0.05) out.style = 1;
        else if (distinct >= 2) out.style = 3;
        else out.style = 2;
    }
    // Derived eyes harmonize with the sampled coat; users can fine-tune later.
    out.sclera = mixRgb(out.fur, 0xFFFFFFFFu, 0.76);
    uint32_t darkest = out.fur; double dl = colorLuma(out.fur);
    for (auto& c : merged) if (c.count * 200ULL >= total * 3ULL && colorLuma(c.rgb) < dl) { dl = colorLuma(c.rgb); darkest = c.rgb; }
    if (dl > 95.0 || colorDistance(darkest, out.fur) < 22.0) darkest = mixRgb(out.pattern, 0xFF100E16u, 0.45);
    out.pupil = darkest;
    out.size = 52;
    return true;
}

inline bool loadImageThemeFile(const std::wstring& path, ImageTheme& out) {
    Gdiplus::Bitmap source(path.c_str());
    if (source.GetLastStatus() != Gdiplus::Ok) return false;
    UINT ow = source.GetWidth(), oh = source.GetHeight();
    if (ow < 4 || oh < 4 || ow > 20000 || oh > 20000) return false;
    double scale = std::min(1.0, 180.0 / static_cast<double>(std::max(ow, oh)));
    int sw = std::max(4, static_cast<int>(std::lround(ow * scale)));
    int sh = std::max(4, static_cast<int>(std::lround(oh * scale)));
    Gdiplus::Bitmap small(sw, sh, PixelFormat32bppARGB);
    if (small.GetLastStatus() != Gdiplus::Ok) return false;
    {
        Gdiplus::Graphics g(&small);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBilinear);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));
        g.DrawImage(&source, Gdiplus::Rect(0, 0, sw, sh));
    }
    Gdiplus::Rect rc(0, 0, sw, sh); Gdiplus::BitmapData data{};
    if (small.LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok) return false;
    std::vector<uint32_t> pixels(static_cast<size_t>(sw) * sh);
    for (int y = 0; y < sh; ++y) std::memcpy(pixels.data() + static_cast<size_t>(y) * sw,
        reinterpret_cast<const unsigned char*>(data.Scan0) + static_cast<ptrdiff_t>(y) * data.Stride, static_cast<size_t>(sw) * sizeof(uint32_t));
    small.UnlockBits(&data);
    return analyzeImageTheme(pixels, sw, sh, out);
}

struct Workshop {
    App* app = nullptr;
    HWND hwnd = nullptr;
    struct ColorState {
        uint32_t fur=0xFFF4A24Bu, pattern=0xFFC45E1Au, sclera=0xFFFFF3D6u, pupil=0xFF2B1608u;
        int size=55, style=1, tmpl=0;
    };
    ColorState colors;
    std::vector<ColorState> undo;
    int slot = 0; // 0 fur, 1 pattern color, 2 eye white/iris, 3 pupil
    bool sliderDrag = false, done = false;
    double animTime = 0.0, lastTick = 0.0;
    std::wstring status = L"选模板起稿或上传图片自动取色，再为毛色、花纹和眼睛微调。";
    cat::CatRig previewRig;
    cat::Canvas2D preview;
    RECT previewRect{40, 116, 424, 500};
    RECT tmplRect[6]{}, patternRect[4]{}, regionRect[4]{}, swatchRect[14]{};
    RECT btnUpload{}, btnCustom{}, btnUndo{}, btnBlank{}, btnApply{}, btnBuiltin{}, btnClose{};
    RECT sliderHit{536, 573, 826, 608}, sliderTrack{543, 586, 820, 598};
    static constexpr int kMinPupil = 15, kMaxPupil = 100;
    uint32_t palette[14] = {
        0xFF38271F, 0xFF6C4A35, 0xFFF4A24B, 0xFFFFD58A, 0xFFFFF4E6, 0xFFD95753,
        0xFFF993AC, 0xFF77B168, 0xFF5E9BD6, 0xFF8B70C9, 0xFF6BCFC3, 0xFF8B8F9B,
        0xFFFFFFFF, 0xFF18151E
    };
    struct TemplateDef { const wchar_t* name; uint32_t fur, pattern, sclera, pupil; int size, style; };
    static const TemplateDef& tmpl(int i) {
        static const TemplateDef defs[5] = {
            {L"蜜橘", 0xFFF4A24Bu, 0xFFC45E1Au, 0xFFFFF3D6u, 0xFF2B1608u, 48, 1},
            {L"焦糖狸花", 0xFFD2A070u, 0xFF805437u, 0xFFEAD4A6u, 0xFF2D1B12u, 34, 1},
            {L"薄荷奶盖", 0xFFA3E2D0u, 0xFF4B9D8Au, 0xFFF4FFF9u, 0xFF23545Au, 58, 2},
            {L"蓝莓云朵", 0xFFACCBF5u, 0xFF6F89C8u, 0xFFEEF5FFu, 0xFF29375Cu, 62, 3},
            {L"玄墨金瞳", 0xFF3B3545u, 0xFF1D1A24u, 0xFFFFD85Bu, 0xFF18131Au, 26, 0},
        };
        return defs[i];
    }
    static uint32_t accentFor(uint32_t pat) {
        return static_cast<uint32_t>(((pat >> 16 & 255) * 55 / 100) << 16 |
                                     ((pat >> 8 & 255) * 55 / 100) << 8 |
                                     ((pat & 255) * 55 / 100));
    }
    void layout() {
        for (int i = 0; i < 6; ++i) tmplRect[i] = {450 + (i % 2) * 204, 120 + (i / 2) * 49, 640 + (i % 2) * 204, 158 + (i / 2) * 49};
        for (int i = 0; i < 4; ++i) {
            patternRect[i] = {450 + i * 106, 298, 548 + i * 106, 334};
            regionRect[i] = {450 + i * 106, 370, 548 + i * 106, 406};
        }
        for (int i = 0; i < 14; ++i) swatchRect[i] = {450 + (i % 7) * 38, 444 + (i / 7) * 36, 478 + (i % 7) * 38, 472 + (i / 7) * 36};
        btnUpload = {450, 518, 546, 552}; btnCustom = {554, 518, 680, 552}; btnUndo = {688, 519, 758, 552}; btnBlank = {766, 519, 868, 552};
        btnApply = {450, 660, 616, 702}; btnBuiltin = {626, 660, 800, 702}; btnClose = {40, 660, 180, 702};
    }
    void remember() { undo.push_back(colors); if (undo.size() > 24) undo.erase(undo.begin()); }
    void loadTemplate(int id) {
        remember();
        if (id >= 0 && id < 5) { auto& d = tmpl(id); colors = {d.fur, d.pattern, d.sclera, d.pupil, d.size, d.style, id}; }
        else colors = {0xFFFFFBF3u, 0xFFD8D0C0u, 0xFFF9FBFFu, 0xFF363844u, 55, 1, 5};
    }
    uint32_t& activeColor() { return slot == 0 ? colors.fur : slot == 1 ? colors.pattern : slot == 2 ? colors.sclera : colors.pupil; }
    uint32_t activeColor() const { return slot == 0 ? colors.fur : slot == 1 ? colors.pattern : slot == 2 ? colors.sclera : colors.pupil; }
    void setPupilFromX(int x) {
        int pct = static_cast<int>(std::lround((std::clamp(x, static_cast<int>(sliderTrack.left), static_cast<int>(sliderTrack.right)) - sliderTrack.left) * 100.0 / (sliderTrack.right - sliderTrack.left)));
        pct = std::clamp(pct, kMinPupil, kMaxPupil);
        if (pct != colors.size) { colors.size = pct; colors.tmpl = -1; }
    }
    bool in(const RECT& r, int x, int y) const { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }
    static void text(HDC dc, const std::wstring& s, RECT r, HFONT f, COLORREF c, UINT flags) {
        SelectObject(dc, f); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT);
        DrawTextW(dc, s.c_str(), static_cast<int>(s.size()), &r, flags | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    void button(HDC dc, const RECT& r, const std::wstring& label, HFONT f, COLORREF bg, COLORREF fg) {
        HBRUSH b = CreateSolidBrush(bg); HPEN p = CreatePen(PS_SOLID, 1, RGB(50, 49, 55)); HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, 10, 10); SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
        RECT tr = r; tr.left += 4; tr.right -= 4; text(dc, label, tr, f, fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    void fillRound(HDC dc, const RECT& r, COLORREF color) {
        HBRUSH b = CreateSolidBrush(color); HPEN p = CreatePen(PS_SOLID, 1, color); HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, r.bottom - r.top, r.bottom - r.top); SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
    }
    void applyColorOpts(cat::CatRig::DrawOpts& opts) const {
        opts.customColors = true;
        opts.customFur = cat::RGBA::fromHex(colors.fur & 0xFFFFFFu);
        opts.customPattern = cat::RGBA::fromHex(colors.pattern & 0xFFFFFFu);
        opts.customEye = cat::RGBA::fromHex(colors.sclera & 0xFFFFFFu);
        opts.customPupil = cat::RGBA::fromHex(colors.pupil & 0xFFFFFFu);
        opts.customPupilScale = std::clamp(colors.size, kMinPupil, kMaxPupil) / 100.0;
        opts.customPatternStyle = std::clamp(colors.style, 0, 3);
        opts.coat = opts.customPatternStyle >= 2 ? cat::CatCoat::Calico : cat::CatCoat::Orange;
        uint32_t pat = colors.pattern & 0xFFFFFFu;
        opts.customAccent = cat::RGBA::fromHex(opts.customPatternStyle == 2 ? pat : accentFor(pat));
    }
    void paintPreview(HDC mem) {
        int w = 384, h = 384;
        preview.resize(w, h, nullptr); preview.resetState(); preview.clear();
        cat::CatPose pose = cat::CatClips::instance().eval(cat::ClipId::Idle, animTime, -22.0 * cat::DEG);
        cat::CatRig::DrawOpts opts;
        opts.x = 192.0; opts.y = 208.0; opts.scale = 1.50;
        applyColorOpts(opts);
        opts.hasView = true; opts.view[0] = 0; opts.view[1] = 0; opts.view[2] = w; opts.view[3] = h;
        previewRig.draw(preview, pose, opts);
        std::vector<uint32_t> out(static_cast<size_t>(w) * h, 0xFFF4EDE0u);
        const uint32_t* src = preview.pixels();
        if (src) for (size_t i = 0; i < out.size(); ++i) {
            uint32_t p = src[i]; int a = p >> 24; if (!a) continue;
            int rr = ((p >> 16) & 255) + 244 * (255 - a) / 255;
            int gg = ((p >> 8) & 255) + 237 * (255 - a) / 255;
            int bb = (p & 255) + 224 * (255 - a) / 255;
            out[i] = 0xFF000000u | (static_cast<uint32_t>(std::min(255, rr)) << 16) | (static_cast<uint32_t>(std::min(255, gg)) << 8) | static_cast<uint32_t>(std::min(255, bb));
        }
        BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        StretchDIBits(mem, previewRect.left, previewRect.top, w, h, 0, 0, w, h, out.data(), &bi, DIB_RGB_COLORS, SRCCOPY);
        HPEN pen = CreatePen(PS_SOLID, 2, RGB(56, 53, 63)); HGDIOBJ op = SelectObject(mem, pen); HGDIOBJ ob = SelectObject(mem, GetStockObject(HOLLOW_BRUSH));
        Rectangle(mem, previewRect.left - 1, previewRect.top - 1, previewRect.right + 1, previewRect.bottom + 1); SelectObject(mem, op); SelectObject(mem, ob); DeleteObject(pen);
    }
    void paint() {
        PAINTSTRUCT ps{}; HDC dc = BeginPaint(hwnd, &ps); RECT cr{}; GetClientRect(hwnd, &cr); int w = cr.right, h = cr.bottom;
        HDC mem = CreateCompatibleDC(dc); HBITMAP bmp = CreateCompatibleBitmap(dc, w, h); HGDIOBJ old = SelectObject(mem, bmp);
        HBRUSH bg = CreateSolidBrush(RGB(249, 245, 236)); FillRect(mem, &cr, bg); DeleteObject(bg);
        HFONT title = CreateFontW(-30, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
        HFONT body = CreateFontW(-17, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
        HFONT small = CreateFontW(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
        text(mem, L"创意工坊 · 给原版小猫上色", {32, 18, w - 24, 62}, title, RGB(41, 36, 52), DT_LEFT | DT_SINGLELINE);
        text(mem, L"实时预览原版动画模型：所有动作、明暗和五官都保留，只替换你选择的颜色与花纹。", {34, 68, w - 24, 94}, small, RGB(106, 97, 103), DT_LEFT | DT_SINGLELINE);
        paintPreview(mem);
        text(mem, L"选择基础配色模板", {450, 96, 880, 120}, body, RGB(56, 48, 58), DT_LEFT | DT_SINGLELINE);
        for (int i = 0; i < 6; ++i) {
            bool sel = colors.tmpl == i;
            button(mem, tmplRect[i], L"", small, sel ? RGB(255, 225, 166) : RGB(255, 252, 245), RGB(45, 39, 48));
            int sx = tmplRect[i].left + 11, sy = tmplRect[i].top + 9;
            uint32_t c = i < 5 ? tmpl(i).fur : 0xFFFEFCF6u;
            HBRUSH b = CreateSolidBrush(RGB((c >> 16) & 255, (c >> 8) & 255, c & 255)); HPEN p = CreatePen(PS_SOLID, 1, RGB(82, 71, 74)); HGDIOBJ ob = SelectObject(mem, b), op = SelectObject(mem, p);
            Ellipse(mem, sx, sy, sx + 26, sy + 26); SelectObject(mem, ob); SelectObject(mem, op); DeleteObject(b); DeleteObject(p);
            if (i < 5) { uint32_t c2 = tmpl(i).pattern; HBRUSH b2 = CreateSolidBrush(RGB((c2 >> 16) & 255, (c2 >> 8) & 255, c2 & 255)); RECT sr{sx + 5, sy + 14, sx + 21, sy + 19}; FillRect(mem, &sr, b2); DeleteObject(b2); }
            RECT tr{tmplRect[i].left + 46, tmplRect[i].top + 4, tmplRect[i].right - 4, tmplRect[i].bottom - 3};
            text(mem, i < 5 ? tmpl(i).name : L"空白模板", tr, small, RGB(40, 34, 46), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        text(mem, L"替换花纹", {450, 271, 880, 296}, body, RGB(56, 48, 58), DT_LEFT | DT_SINGLELINE);
        const wchar_t* patternNames[4] = {L"纯色", L"虎斑", L"奶牛斑块", L"三色拼布"};
        for (int i = 0; i < 4; ++i) {
            bool sel = colors.style == i;
            button(mem, patternRect[i], patternNames[i], small, sel ? RGB(255, 225, 166) : RGB(252, 248, 240), sel ? RGB(54, 38, 25) : RGB(56, 51, 60));
        }
        text(mem, L"选择上色区域", {450, 346, 880, 368}, body, RGB(56, 48, 58), DT_LEFT | DT_SINGLELINE);
        const wchar_t* regNames[4] = {L"主毛色", L"花纹色", L"眼白", L"瞳孔"};
        uint32_t vals[4] = {colors.fur, colors.pattern, colors.sclera, colors.pupil};
        for (int i = 0; i < 4; ++i) {
            button(mem, regionRect[i], L"", small, RGB(252, 248, 240), slot == i ? RGB(232, 126, 52) : RGB(58, 51, 60));
            HBRUSH b = CreateSolidBrush(RGB((vals[i] >> 16) & 255, (vals[i] >> 8) & 255, vals[i] & 255));
            RECT sr{regionRect[i].right - 25, regionRect[i].top + 9, regionRect[i].right - 8, regionRect[i].bottom - 9}; FillRect(mem, &sr, b); DeleteObject(b);
            RECT tr{regionRect[i].left + 8, regionRect[i].top + 3, regionRect[i].right - 27, regionRect[i].bottom - 3};
            text(mem, regNames[i], tr, small, RGB(45, 39, 50), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        for (int i = 0; i < 14; ++i) {
            HBRUSH b = CreateSolidBrush(RGB((palette[i] >> 16) & 255, (palette[i] >> 8) & 255, palette[i] & 255)); FillRect(mem, &swatchRect[i], b); DeleteObject(b);
            HPEN pen = CreatePen(PS_SOLID, activeColor() == palette[i] ? 3 : 1, activeColor() == palette[i] ? RGB(232, 126, 52) : RGB(112, 102, 102)); HGDIOBJ oldPen = SelectObject(mem, pen); HGDIOBJ oldBrush = SelectObject(mem, GetStockObject(HOLLOW_BRUSH)); Rectangle(mem, swatchRect[i].left, swatchRect[i].top, swatchRect[i].right, swatchRect[i].bottom); SelectObject(mem, oldBrush); SelectObject(mem, oldPen); DeleteObject(pen);
        }
        button(mem, btnUpload, L"上传图片", small, RGB(105, 157, 217), RGB(255, 255, 255));
        button(mem, btnCustom, L"自定义颜色…", small, RGB(246, 237, 221), RGB(59, 47, 50));
        button(mem, btnUndo, L"撤销", small, RGB(239, 233, 222), RGB(56, 48, 55));
        button(mem, btnBlank, L"空白模板", small, RGB(239, 233, 222), RGB(56, 48, 55));
        text(mem, L"瞳孔大小", {450, 578, 536, 604}, small, RGB(56, 48, 58), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        fillRound(mem, sliderTrack, RGB(215, 205, 191));
        RECT filled = sliderTrack; filled.right = sliderTrack.left + (sliderTrack.right - sliderTrack.left) * (std::clamp(colors.size, kMinPupil, kMaxPupil) - kMinPupil) / (kMaxPupil - kMinPupil);
        if (filled.right > filled.left + 2) fillRound(mem, filled, RGB(232, 156, 82));
        int knobX = sliderTrack.left + (sliderTrack.right - sliderTrack.left) * (std::clamp(colors.size, kMinPupil, kMaxPupil) - kMinPupil) / (kMaxPupil - kMinPupil);
        HBRUSH kb = CreateSolidBrush(RGB(255, 250, 240)); HPEN kp = CreatePen(PS_SOLID, 2, RGB(147, 90, 44)); HGDIOBJ kob = SelectObject(mem, kb), kop = SelectObject(mem, kp);
        Ellipse(mem, knobX - 8, 583, knobX + 8, 601); SelectObject(mem, kob); SelectObject(mem, kop); DeleteObject(kb); DeleteObject(kp);
        text(mem, std::to_wstring(colors.size) + L"%", {832, 578, 884, 604}, small, RGB(56, 48, 58), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        button(mem, btnApply, L"应用到小猫并保存", body, RGB(237, 170, 89), RGB(53, 39, 28));
        button(mem, btnBuiltin, L"恢复内置毛色", body, RGB(231, 226, 217), RGB(56, 48, 55));
        button(mem, btnClose, L"关闭工坊", body, RGB(231, 226, 217), RGB(56, 48, 55));
        text(mem, status, {450, 610, 878, 650}, small, RGB(112, 82, 59), DT_LEFT | DT_WORDBREAK);
        text(mem, L"原版动态造型 · 毛色、花纹、眼白与瞳孔独立上色", {42, 510, 438, 538}, small, RGB(105, 97, 102), DT_LEFT | DT_WORDBREAK);
        BitBlt(dc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem); DeleteObject(title); DeleteObject(body); DeleteObject(small); EndPaint(hwnd, &ps);
    }
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_PAINT) { paint(); return 0; }
        if (msg == WM_TIMER && wp == 1) { double now = nowMs(); animTime += std::clamp((now - lastTick) / 1000.0, 0.0, 0.08); lastTick = now; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (msg == WM_CLOSE) { DestroyWindow(hwnd); return 0; }
        if (msg == WM_DESTROY) { done = true; return 0; }
        if (msg == WM_KEYDOWN && wp == VK_ESCAPE) { DestroyWindow(hwnd); return 0; }
        if (msg == WM_LBUTTONDOWN) {
            int x = static_cast<short>(LOWORD(lp)), y = static_cast<short>(HIWORD(lp));
            for (int i = 0; i < 6; ++i) if (in(tmplRect[i], x, y)) { loadTemplate(i); status = i == 5 ? L"空白模板已就绪，请自由选择花纹和颜色。" : std::wstring(L"已载入「") + tmpl(i).name + L"」，可继续改色。"; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            for (int i = 0; i < 4; ++i) if (in(patternRect[i], x, y)) { remember(); colors.style = i; colors.tmpl = -1; static const wchar_t* tips[4] = {L"已换成纯色，无额外花纹。", L"已换成虎斑，花纹使用花纹色。", L"已换成奶牛斑块。", L"已换成三色拼布，第三色由花纹色自动加深。"}; status = tips[i]; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            for (int i = 0; i < 4; ++i) if (in(regionRect[i], x, y)) { slot = i; static const wchar_t* tips[4] = {L"正在选主毛色。", L"正在选花纹色。", L"正在选眼白/虹膜底色。", L"正在选瞳孔颜色。"}; status = tips[i]; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            for (int i = 0; i < 14; ++i) if (in(swatchRect[i], x, y)) { remember(); activeColor() = palette[i]; colors.tmpl = -1; status = L"颜色已更新，左侧实时预览。"; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (in(btnUpload, x, y)) {
                wchar_t file[MAX_PATH * 4]{};
                OPENFILENAMEW ofn{}; ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd; ofn.lpstrFile = file; ofn.nMaxFile = static_cast<DWORD>(std::size(file));
                ofn.lpstrFilter = L"图片文件 (*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff)\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff\0所有文件 (*.*)\0*.*\0\0";
                ofn.nFilterIndex = 1; ofn.lpstrTitle = L"选择一张图片，自动提取配色与花纹";
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
                if (GetOpenFileNameW(&ofn)) {
                    ImageTheme theme;
                    if (loadImageThemeFile(file, theme)) {
                        remember();
                        colors.fur = theme.fur; colors.pattern = theme.pattern; colors.sclera = theme.sclera; colors.pupil = theme.pupil;
                        colors.size = theme.size; colors.style = theme.style; colors.tmpl = -1;
                        static const wchar_t* styleNames[4] = {L"纯色", L"虎斑", L"奶牛斑块", L"三色拼布"};
                        status = L"已识别：" + std::wstring(styleNames[std::clamp(theme.style, 0, 3)]) + L" · 主色 " + hexColor(theme.fur) +
                                 L" · 花纹 " + hexColor(theme.pattern) + L"，可微调。";
                        // Apply immediately so the real animated desktop cat updates
                        // as soon as an image is recognized. Further manual tweaks
                        // can still be saved again with the Apply button.
                        app->customFur = colors.fur; app->customPattern = colors.pattern; app->customEye = colors.sclera; app->customPupil = colors.pupil;
                        app->customPupilSize = colors.size; app->customPatternStyle = colors.style; app->customTemplate = 0; app->customCatEnabled = true;
                        app->savePrefs(); app->refreshTaskbarText();
                    } else {
                        status = L"无法读取这张图片，请换一张 PNG、JPG、BMP 或 GIF。";
                    }
                }
                InvalidateRect(hwnd, nullptr, FALSE); return 0;
            }
            if (in(btnCustom, x, y)) {
                static COLORREF cust[16]{}; uint32_t cur = activeColor();
                CHOOSECOLORW cc{}; cc.lStructSize = sizeof(cc); cc.hwndOwner = hwnd; cc.lpCustColors = cust;
                cc.rgbResult = RGB((cur >> 16) & 255, (cur >> 8) & 255, cur & 255); cc.Flags = CC_FULLOPEN | CC_RGBINIT;
                if (ChooseColorW(&cc)) { remember(); activeColor() = 0xFF000000u | (static_cast<uint32_t>(GetRValue(cc.rgbResult)) << 16) | (static_cast<uint32_t>(GetGValue(cc.rgbResult)) << 8) | GetBValue(cc.rgbResult); colors.tmpl = -1; status = L"已应用自定义颜色。"; }
                InvalidateRect(hwnd, nullptr, FALSE); return 0;
            }
            if (in(btnUndo, x, y)) { if (!undo.empty()) { colors = undo.back(); undo.pop_back(); status = L"已撤销上一步上色。"; } InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (in(btnBlank, x, y)) { loadTemplate(5); status = L"已使用空白模板重新开始（可撤销）。"; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (in(sliderHit, x, y)) { remember(); sliderDrag = true; SetCapture(hwnd); setPupilFromX(x); status = L"正在调节瞳孔大小。"; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (in(btnApply, x, y)) { app->customFur = colors.fur; app->customPattern = colors.pattern; app->customEye = colors.sclera; app->customPupil = colors.pupil; app->customPupilSize = colors.size; app->customPatternStyle = colors.style; app->customTemplate = std::max(0, colors.tmpl); app->customCatEnabled = true; app->savePrefs(); app->refreshTaskbarText(); status = L"已应用配色与花纹并保存，原版动画照常播放。"; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (in(btnBuiltin, x, y)) { app->customCatEnabled = false; app->savePrefs(); app->refreshTaskbarText(); status = L"已恢复内置毛色，工坊配色仍保留。"; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (in(btnClose, x, y)) { DestroyWindow(hwnd); return 0; }
        }
        if (msg == WM_MOUSEMOVE && sliderDrag) { setPupilFromX(static_cast<short>(LOWORD(lp))); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (msg == WM_LBUTTONUP && sliderDrag) { sliderDrag = false; ReleaseCapture(); return 0; }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        auto* self = reinterpret_cast<Workshop*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        return self ? self->handle(m, w, l) : DefWindowProcW(h, m, w, l);
    }
    int run(App* owner) {
        app = owner; layout(); colors = {owner->customFur, owner->customPattern, owner->customEye, owner->customPupil, std::clamp(owner->customPupilSize, kMinPupil, kMaxPupil), std::clamp(owner->customPatternStyle, 0, 3), owner->customTemplate};
        static bool registered = false;
        if (!registered) {
            WNDCLASSEXW wc{}; wc.cbSize = sizeof(wc); wc.lpfnWndProc = proc; wc.hInstance = owner->hInst; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hbrBackground = nullptr; wc.lpszClassName = L"CatCursorCreativeWorkshop";
            if (!RegisterClassExW(&wc)) return 0; registered = true;
        }
        RECT wa{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0); int ww = 920, wh = 755;
        hwnd = CreateWindowExW(0, L"CatCursorCreativeWorkshop", L"小猫光标 · 创意工坊（原版上色）", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                               wa.left + ((wa.right - wa.left) - ww) / 2, wa.top + ((wa.bottom - wa.top) - wh) / 2, ww, wh, nullptr, nullptr, owner->hInst, this);
        if (!hwnd) return 0;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        ShowWindow(hwnd, SW_SHOW); UpdateWindow(hwnd); SetForegroundWindow(hwnd);
        lastTick = nowMs(); SetTimer(hwnd, 1, 33, nullptr);
        MSG msg{}; while (!done) { BOOL r = GetMessageW(&msg, nullptr, 0, 0); if (r <= 0) { if (r == 0) PostQuitMessage(static_cast<int>(msg.wParam)); break; } TranslateMessage(&msg); DispatchMessageW(&msg); }
        return 0;
    }
};
} // namespace creativeui

void runCreativeWorkshop(App* app) {
    if (!app) return;
    Gdiplus::GdiplusStartupInput gdiInput{};
    ULONG_PTR gdiToken = 0;
    bool gdiReady = Gdiplus::GdiplusStartup(&gdiToken, &gdiInput, nullptr) == Gdiplus::Ok;
    auto workshop = std::make_unique<creativeui::Workshop>();
    workshop->run(app);
    if (gdiReady) Gdiplus::GdiplusShutdown(gdiToken);
}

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
            if (wParam == WM_LBUTTONDOWN) g_app->observedMouseButtons.fetch_or(1u, std::memory_order_acq_rel);
            else if (wParam == WM_LBUTTONUP) g_app->observedMouseButtons.fetch_and(~1u, std::memory_order_acq_rel);
            else if (wParam == WM_RBUTTONDOWN) g_app->observedMouseButtons.fetch_or(2u, std::memory_order_acq_rel);
            else if (wParam == WM_RBUTTONUP) g_app->observedMouseButtons.fetch_and(~2u, std::memory_order_acq_rel);
            if (wParam == WM_LBUTTONDOWN && g_app->raisingPanelShown.load(std::memory_order_acquire)) {
                // A fresh left click anywhere is the dashboard's dismiss action.
                // Never swallow button-up events: capturing them here could leave
                // Explorer/other apps holding mouse capture and freeze clicks.
                g_app->raisePanelClickX.store(ms->pt.x, std::memory_order_relaxed);
                g_app->raisePanelClickY.store(ms->pt.y, std::memory_order_relaxed);
                g_app->raisePanelDismissRequested.store(true, std::memory_order_release);
                return CallNextHookEx(nullptr, code, wParam, lParam);
            }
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
case WM_HOTKEY:
    if (g_app) g_app->handleGlobalHotkey(wp);
    return 0;
case WM_APP_TRAY:
            if (g_app) {
                if (lp == WM_LBUTTONDBLCLK) g_app->togglePause();
                else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) g_app->showTrayMenu();
            }
            return 0;
        case WM_INPUT:
            if (g_app && g_app->keyboardActivityRegistered && g_app->autoHideTextInput &&
                !g_app->hideCat && !g_app->suspended && !g_app->closing) {
                // Read only device metadata, never scan codes, key values or text.
                RAWINPUTHEADER header{};
                UINT bytes = sizeof(header);
                if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_HEADER, &header,
                                    &bytes, sizeof(header)) == sizeof(header))
                    g_app->noteRawInput(header);
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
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
        case WM_APP_UPDATE:
            if (g_app) {
                g_app->updateBusy.store(false);
                g_app->updateTrayTip(L"猫猫光标");
                auto result = static_cast<catup::Result>(wp);
                g_app->updateLastResult.store(static_cast<int>(result));
                if (result == catup::Ready) {
                    std::wstring msg = L"新版本 v" + g_app->updateReadyVersion + L" 已下载并通过完整性校验。\n\n是否立即重启并切换到新版本？\n养成的进度、金币与装扮都会保留。";
                    if (MessageBoxW(hwnd, msg.c_str(), L"小猫光标 · 更新已就绪", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST | MB_SETFOREGROUND) == IDYES) {
                        if (g_app->launchReadyUpdate()) { DestroyWindow(hwnd); return 0; }
                        MessageBoxW(hwnd, L"无法启动新版本，当前版本会继续正常运行。", L"小猫光标 · 软件更新", MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);
                    } else g_app->updateTrayTip(L"猫猫光标 · 更新待重启");
                } else if (g_app->updateInteractive.load()) {
                    if (result == catup::NoUpdate) {
                        std::wstring msg = L"当前已是最新版本 v" + std::wstring(catup::CURRENT_VERSION) + L"。";
                        MessageBoxW(hwnd, msg.c_str(), L"小猫光标 · 软件更新", MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
                    } else {
                        MessageBoxW(hwnd, L"本次更新失败：当前线路不可用，或下载校验未通过。\n\n可以切换到“官方 GitHub”或“国内镜像 GitHub”重试。", L"小猫光标 · 软件更新", MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
                    }
                }
            }
            return 0;
        case WM_APP_BRIDGE:
            if (lp) {
                auto* req = reinterpret_cast<BridgeRequest*>(lp);
                req->response = g_app ? g_app->handleBridgeRequest(*req) : "{\"ok\":false,\"error\":\"app unavailable\"}";
                if (req->done) SetEvent(req->done);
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
    } else if (g_app && wp == IDT_TYPING_POLL) {
        g_app->pollTextInputAutoHide();
    } else if (g_app && wp == IDT_HOTKEY_RELEASE) {
        g_app->setHotkeyCapture(false);
    }
    return 0;
        case WM_COMMAND:
            if (g_app) {
                bool redrawNow = false;
                switch (LOWORD(wp)) {
                    case IDM_CREATIVE_WORKSHOP: runCreativeWorkshop(g_app); redrawNow = true; break;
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
                    case IDM_AUTO_HIDE_TEXT_INPUT: g_app->toggleAutoHideTextInput(); redrawNow = true; break;
                    case IDM_TEXT_INPUT_TRANSLUCENT: g_app->setTextInputHideMode(0); redrawNow = true; break;
                    case IDM_TEXT_INPUT_FULL_HIDE: g_app->setTextInputHideMode(1); redrawNow = true; break;
                    case IDM_UPDATE_OFFICIAL: g_app->startUpdate(catup::Official, true); break;
                    case IDM_UPDATE_MIRROR: g_app->startUpdate(catup::Mirror, true); break;
                    case IDM_AUTO_UPDATE: g_app->toggleAutoUpdate(); redrawNow = true; break;
                    case IDM_RAISE_TOGGLE: g_app->toggleRaisingMode(nowMs()); break;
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
                            MessageBoxW(hwnd, L"设置开机自启动失败（无法更新计划任务，请确认程序以管理员身份运行）。", L"CatCursor", MB_OK | MB_ICONWARNING);
                        break;
                    case IDM_TRAY_SETTINGS:
                        ShellExecuteW(hwnd, L"open", L"ms-settings:taskbar", nullptr, nullptr, SW_SHOWNORMAL);
                        break;
                    case IDM_TOGGLE:      g_app->togglePause(); break;
                    case IDM_OPEN_PANEL:  g_app->openControlPanelWindow(); break;
        case IDM_EXIT:        DestroyWindow(hwnd); break;
                    default: {
                        UINT code = LOWORD(wp);
                        if (code == IDM_RAISE_BACKUP) {
                            g_app->backupRaiseProgress();
                        } else if (code == IDM_RAISE_RESTORE) {
                            g_app->restoreRaiseProgress();
                            redrawNow = true;
                        } else if (code >= IDM_RAISE_ACHIEVEMENT_BASE &&
                                   code < IDM_RAISE_ACHIEVEMENT_BASE + static_cast<UINT>(std::size(kRaiseAchievements))) {
                            g_app->claimRaiseAchievement(code - IDM_RAISE_ACHIEVEMENT_BASE);
                        } else if (code >= IDM_RAISE_DAILY_BASE &&
                                   code < IDM_RAISE_DAILY_BASE + static_cast<UINT>(std::size(kRaiseDailyTasks))) {
                            g_app->claimRaiseDailyTask(code - IDM_RAISE_DAILY_BASE);
                        } else if (code >= IDM_RAISE_PIN_BASE &&
                                   code <= IDM_RAISE_PIN_BASE + static_cast<UINT>(std::size(kRaiseDailyTasks))) {
                            g_app->setRaisePinnedTask(static_cast<int>(code - IDM_RAISE_PIN_BASE) - 1);
                            redrawNow = true;
                        } else if (code >= IDM_RAISE_PANEL_OPACITY_BASE &&
                            code < IDM_RAISE_PANEL_OPACITY_BASE + static_cast<UINT>(std::size(kRaisePanelOpacityValues))) {
                            g_app->setRaisePanelOpacity(kRaisePanelOpacityValues[code - IDM_RAISE_PANEL_OPACITY_BASE]);
                            redrawNow = true;
                        } else if (code >= IDM_RAISE_FEED_BASE &&
                            code < IDM_RAISE_FEED_BASE + static_cast<UINT>(std::size(kRaiseFoods))) {
                            g_app->feedRaisingCat(static_cast<size_t>(code - IDM_RAISE_FEED_BASE));
                        } else if (code >= IDM_CAT_OPACITY_BASE &&
                            code < IDM_CAT_OPACITY_BASE + static_cast<UINT>(std::size(kCatOpacityValues))) {
                            g_app->catOpacity = kCatOpacityValues[code - IDM_CAT_OPACITY_BASE];
                            g_app->savePrefs();
                            redrawNow = true;
                        } else if (code >= IDM_CAT_DISTANCE_BASE &&
                            code < IDM_CAT_DISTANCE_BASE + static_cast<UINT>(std::size(kCursorDistanceValues))) {
                            g_app->setCursorDistance(kCursorDistanceValues[code - IDM_CAT_DISTANCE_BASE]);
                            redrawNow = true;
                        } else if (code >= IDM_CAT_DIRECTION_BASE && code < IDM_CAT_DIRECTION_BASE + 4) {
                            g_app->setCursorDirection(static_cast<int>(code - IDM_CAT_DIRECTION_BASE));
                            redrawNow = true;
                        } else if (code >= IDM_CAT_OFFSET_X_BASE &&
                                   code < IDM_CAT_OFFSET_X_BASE + static_cast<UINT>(std::size(kCursorOffsetValues))) {
                            g_app->setCursorOffsetX(kCursorOffsetValues[code - IDM_CAT_OFFSET_X_BASE]);
                            redrawNow = true;
                        } else if (code >= IDM_CAT_OFFSET_Y_BASE &&
                                   code < IDM_CAT_OFFSET_Y_BASE + static_cast<UINT>(std::size(kCursorOffsetValues))) {
                            g_app->setCursorOffsetY(kCursorOffsetValues[code - IDM_CAT_OFFSET_Y_BASE]);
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
        wApp->cursorDirectionMode = CursorDirectionMode::FollowAhead;
        wApp->cursorOffsetX = -40;
        wApp->cursorOffsetY = 80;
        wApp->fpsCap = 60;
        wApp->cursorStyle = cat::CursorStyle::CatnipWandStatic;
        wApp->autoPauseFullscreen = false;
        wApp->yarnMode = YarnMode::HideOnFileDrag;
        wApp->hideFromCapture = true;
        wApp->pinned = true;
        wApp->hideCat = true;
        wApp->autoHideTextInput = false;
        wApp->textInputHideMode = 1;
        wApp->autoUpdateEnabled = false;
        wApp->musicNodEnabled = true;
        wApp->sleepDelay = 60;
        wApp->sleepCancelled = true;
        wApp->catOpacity = 60;
        wApp->raisingEnabled = true;
        wApp->raiseActiveMs = 125000ULL;
        wApp->raiseLastWallMs = 1798380000123ULL;
        wApp->raiseSpent = 2ULL;
        wApp->raiseTotalXp = 108ULL;
        wApp->raiseXpCoinCarry = 1;
        wApp->raisePanelOpacity = 60;
        wApp->longPressTime = false;
        wApp->hotkeyBindings = {"Ctrl+Shift+F9", "", "Alt+0", "Ctrl+Alt+Shift+R", "Ctrl+Alt+C"};

        std::wstring tmpPref = getExeDir() + L"\\build\\selftest_prefs.txt";
        CreateDirectoryW((getExeDir() + L"\\build").c_str(), nullptr);
        if (!wApp->savePrefsToFile(tmpPref)) prefsOk = false;
        auto rFile = std::make_unique<App>();
        if (!rFile->loadPrefsFromFile(tmpPref) ||
            rFile->coat != wApp->coat || rFile->sizeVal != wApp->sizeVal || rFile->fpsCap != wApp->fpsCap ||
            rFile->cursorStyle != wApp->cursorStyle || rFile->autoPauseFullscreen != wApp->autoPauseFullscreen ||
            rFile->yarnMode != wApp->yarnMode || rFile->hideFromCapture != wApp->hideFromCapture ||
            rFile->pinned != wApp->pinned || rFile->hideCat != wApp->hideCat ||
            rFile->autoHideTextInput != wApp->autoHideTextInput ||
            rFile->textInputHideMode != wApp->textInputHideMode ||
            rFile->autoUpdateEnabled != wApp->autoUpdateEnabled ||
            rFile->longPressTime != wApp->longPressTime ||
            rFile->cursorDistance != wApp->cursorDistance ||
            rFile->cursorDirectionMode != wApp->cursorDirectionMode ||
            rFile->cursorOffsetX != wApp->cursorOffsetX ||
            rFile->cursorOffsetY != wApp->cursorOffsetY ||
            rFile->musicNodEnabled != wApp->musicNodEnabled ||
            rFile->sleepDelay != wApp->sleepDelay ||
            rFile->sleepCancelled != wApp->sleepCancelled ||
            rFile->catOpacity != wApp->catOpacity ||
            rFile->raisingEnabled != wApp->raisingEnabled ||
            rFile->raiseActiveMs != wApp->raiseActiveMs ||
            rFile->raiseLastWallMs != wApp->raiseLastWallMs ||
            rFile->raiseSpent != wApp->raiseSpent ||
            rFile->raiseTotalXp != wApp->raiseTotalXp ||
            rFile->raiseXpCoinCarry != wApp->raiseXpCoinCarry ||
            rFile->raisePanelOpacity != wApp->raisePanelOpacity ||
            rFile->hotkeyBindings != wApp->hotkeyBindings) {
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
            rReg->autoHideTextInput != wApp->autoHideTextInput ||
            rReg->textInputHideMode != wApp->textInputHideMode ||
            rReg->autoUpdateEnabled != wApp->autoUpdateEnabled ||
            rReg->longPressTime != wApp->longPressTime ||
            rReg->cursorDistance != wApp->cursorDistance ||
            rReg->cursorDirectionMode != wApp->cursorDirectionMode ||
            rReg->cursorOffsetX != wApp->cursorOffsetX ||
            rReg->cursorOffsetY != wApp->cursorOffsetY ||
            rReg->musicNodEnabled != wApp->musicNodEnabled ||
            rReg->sleepDelay != wApp->sleepDelay ||
            rReg->sleepCancelled != wApp->sleepCancelled ||
            rReg->catOpacity != wApp->catOpacity ||
            rReg->raisingEnabled != wApp->raisingEnabled ||
            rReg->raiseActiveMs != wApp->raiseActiveMs ||
            rReg->raiseLastWallMs != wApp->raiseLastWallMs ||
            rReg->raiseSpent != wApp->raiseSpent ||
            rReg->raiseTotalXp != wApp->raiseTotalXp ||
            rReg->raiseXpCoinCarry != wApp->raiseXpCoinCarry ||
            rReg->raisePanelOpacity != wApp->raisePanelOpacity ||
            rReg->hotkeyBindings != wApp->hotkeyBindings) {
            prefsOk = false;
        }
        RegDeleteKeyW(HKEY_CURRENT_USER, kTestReg);
        const std::wstring autoStartXml =
            buildAutoStartTaskXml(L"C:\\Test & Tools\\CatCursor.exe", L"ROG\\Rain");
        if (autoStartXml.find(L"<LogonTrigger>") == std::wstring::npos ||
            autoStartXml.find(L"<RunLevel>HighestAvailable</RunLevel>") == std::wstring::npos ||
            autoStartXml.find(L"<Arguments>--task</Arguments>") == std::wstring::npos ||
            autoStartXml.find(L"<Command>C:\\Test &amp; Tools\\CatCursor.exe</Command>") == std::wstring::npos ||
            autoStartXml.find(L"<UserId>ROG\\Rain</UserId>") == std::wstring::npos) {
            prefsOk = false;
        }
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
        if (std::fabs(gapCheck.cursorTargetX(100.0) - 160.0) > 0.001) cursorDistanceOk = false;
        if (std::fabs(gapCheck.cursorTargetY(100.0) - 100.0) > 0.001) cursorDistanceOk = false;
        gapCheck.pinned = true;
        if (std::fabs(gapCheck.cursorTargetX(100.0) - 100.0) > 0.001) cursorDistanceOk = false;
        if (std::fabs(gapCheck.cursorTargetY(100.0) - 100.0) > 0.001) cursorDistanceOk = false;

        // Live path: with the pointer still, the controller's pointer anchor
        // moves right by exactly the chosen distance and returns when switched off.
        if (!app.isCatInteractionSuppressed() && app.ctrl) {
            app.cursorDirectionMode = CursorDirectionMode::FollowBehind;
            POINT gapPt{center.x - 80, center.y};
            app.cursorDistance = 0;
            app.hasPrevPt = false;
            app.pollPointer(gapPt, t);
            t += 16.0;
            app.renderFrame(t);
            const auto base = app.ctrl->update(0.0, t);
            app.cursorDistance = 60;
            app.hasPrevPt = false;
            app.pollPointer(gapPt, t);
            t += 16.0;
            app.renderFrame(t);
            const auto shifted = app.ctrl->update(0.0, t);
            if (std::fabs((shifted.hotX - base.hotX) - 60.0) > 0.01) cursorDistanceOk = false;
            if (std::fabs(shifted.hotY - base.hotY) > 0.01) cursorDistanceOk = false;
            app.cursorDistance = 0;
            app.hasPrevPt = false;
            app.pollPointer(gapPt, t);
            t += 16.0;
            app.renderFrame(t);
            const auto restored = app.ctrl->update(0.0, t);
            if (std::fabs(restored.hotX - base.hotX) > 0.01) cursorDistanceOk = false;
            if (std::fabs(restored.hotY - base.hotY) > 0.01) cursorDistanceOk = false;
        } else {
            cursorDistanceOk = false;
        }
    }

    // Four-way manual XY offset: both axes are independent and +X moves right,
    // +Y moves down. Pinned mode and the zero-offset default never shift the cat.
    bool cursorOffsetOk = true;
    {
        App offsetCheck;
        offsetCheck.cursorDistance = 0;
        offsetCheck.cursorDirectionMode = CursorDirectionMode::ManualXY;
        offsetCheck.cursorOffsetX = 60;
        offsetCheck.cursorOffsetY = -40;
        if (std::fabs(offsetCheck.cursorTargetX(100.0) - 160.0) > 0.001) cursorOffsetOk = false;
        if (std::fabs(offsetCheck.cursorTargetY(100.0) - 60.0) > 0.001) cursorOffsetOk = false;
        offsetCheck.cursorOffsetX = -80;
        offsetCheck.cursorOffsetY = 120;
        if (std::fabs(offsetCheck.cursorTargetX(100.0) - 20.0) > 0.001) cursorOffsetOk = false;
        if (std::fabs(offsetCheck.cursorTargetY(100.0) - 220.0) > 0.001) cursorOffsetOk = false;
        offsetCheck.cursorOffsetX = 0;
        offsetCheck.cursorOffsetY = 0;
        if (std::fabs(offsetCheck.cursorTargetX(100.0) - 100.0) > 0.001) cursorOffsetOk = false;
        if (std::fabs(offsetCheck.cursorTargetY(100.0) - 100.0) > 0.001) cursorOffsetOk = false;
        offsetCheck.cursorOffsetX = 60;
        offsetCheck.pinned = true;
        if (std::fabs(offsetCheck.cursorTargetX(100.0) - 100.0) > 0.001) cursorOffsetOk = false;
        if (std::fabs(offsetCheck.cursorTargetY(100.0) - 100.0) > 0.001) cursorOffsetOk = false;
    }

    // Verify the direction-aware placement model: moving right trails to the
    // left, moving up trails below, and stopping KEEPS the last side (a pause
    // while selecting/copying must not make the cat hop across the pointer).
    bool cursorDirectionOk = true;
    double cursorSteerRightX = 0.0, cursorSteerUpY = 0.0, cursorSteerHoldX = 0.0;
    {
        CursorPlacementState st;
        double stt = 1000.0, sx = 800.0, sy = 600.0;
        auto settle = [&](int frames) {
            for (int i = 0; i < frames; ++i) {
                stt += 16.0;
                st.update(sx, sy, stt, 60, CursorDirectionMode::FollowBehind);
            }
        };
        auto move = [&](double vx, double vy, int frames, int distance = 60,
                        CursorDirectionMode mode = CursorDirectionMode::FollowBehind) {
            for (int i = 0; i < frames; ++i) {
                stt += 16.0;
                sx += vx * 0.016;
                sy += vy * 0.016;
                st.update(sx, sy, stt, distance, mode);
            }
        };

        settle(20);
        if (std::fabs(st.headingX - 1.0) > 0.01 || std::fabs(st.headingY) > 0.01) cursorDirectionOk = false;

        // FollowBehind while moving right: cat on the left (behind).
        move(300.0, 0.0, 70);
        cursorSteerRightX = st.headingX * 60.0;
        if (std::fabs(st.headingX + 1.0) > 0.03 || std::fabs(st.headingY) > 0.05) cursorDirectionOk = false;
        // Stop: keep the left-side trailing spot instead of hopping right.
        move(0.0, 0.0, 120);
        cursorSteerHoldX = st.headingX * 60.0;
        if (std::fabs(st.headingX + 1.0) > 0.03 || std::fabs(st.headingY) > 0.05) cursorDirectionOk = false;

        // FollowBehind while moving up: cat below (behind, same column).
        move(0.0, -300.0, 70);
        cursorSteerUpY = st.headingY * 60.0;
        if (std::fabs(st.headingX) > 0.05 || std::fabs(st.headingY - 1.0) > 0.03) cursorDirectionOk = false;
        move(0.0, 0.0, 120);
        if (std::fabs(st.headingX) > 0.05 || std::fabs(st.headingY - 1.0) > 0.03) cursorDirectionOk = false;

        // FollowBehind while moving left: cat on the right.
        move(-300.0, 0.0, 70);
        if (std::fabs(st.headingX - 1.0) > 0.03 || std::fabs(st.headingY) > 0.05) cursorDirectionOk = false;

        // FollowBehind while moving down: cat above, and it holds there.
        move(0.0, 300.0, 70);
        if (std::fabs(st.headingX) > 0.05 || std::fabs(st.headingY + 1.0) > 0.03) cursorDirectionOk = false;
        move(0.0, 0.0, 120);
        if (std::fabs(st.headingX) > 0.05 || std::fabs(st.headingY + 1.0) > 0.03) cursorDirectionOk = false;

        // Diagonal down-right: cat trails up-left.
        move(300.0, 300.0, 70);
        if (std::fabs(st.headingX + 0.7071) > 0.06 || std::fabs(st.headingY + 0.7071) > 0.06) cursorDirectionOk = false;

        // FollowAhead while moving up: cat above.
        st.reset();
        move(0.0, -300.0, 70, 60, CursorDirectionMode::FollowAhead);
        if (std::fabs(st.headingX) > 0.05 || std::fabs(st.headingY + 1.0) > 0.03) cursorDirectionOk = false;

        // FixedRight while moving up: cat stays on the right.
        st.reset();
        move(0.0, -300.0, 70, 60, CursorDirectionMode::FixedRight);
        if (std::fabs(st.headingX - 1.0) > 0.03 || std::fabs(st.headingY) > 0.05) cursorDirectionOk = false;

        // "关闭（紧贴光标）" resets any active steering.
        move(300.0, 0.0, 20, 0);
        if (std::fabs(st.headingX - 1.0) > 1e-6 || std::fabs(st.headingY) > 1e-6 || st.steering) cursorDirectionOk = false;
    }

    // Verify the live App path (pollPointer -> controller target) in all four
    // cardinal directions, holding the side while paused after a right or down
    // move, plus the two alternative placement modes.
    bool cursorLiveFollowOk = true;
    double cursorLiveRightX = 0.0, cursorLiveUpY = 0.0, cursorLiveHoldX = 0.0, cursorLiveHoldY = 0.0;
    {
        if (!app.isCatInteractionSuppressed() && app.ctrl) {
            auto offsetFrom = [&](POINT p) {
                const auto& out = app.ctrl->update(0.0, t);
                return std::pair<double, double>{
                    out.hotX - (static_cast<double>(p.x - app.monRect.left) / app.dpiScale),
                    out.hotY - (static_cast<double>(p.y - app.monRect.top) / app.dpiScale)};
            };
            auto closeTo = [](const std::pair<double, double>& v, double wantX, double wantY) {
                return std::fabs(v.first - wantX) < 1.5 && std::fabs(v.second - wantY) < 1.5;
            };

            app.cursorDistance = 60;
            app.cursorDirectionMode = CursorDirectionMode::FollowBehind;
            app.cursorPlacement.reset();
            POINT walk{center.x - 160, center.y};
            app.hasPrevPt = false;
            auto tick = [&](int frames) {
                for (int i = 0; i < frames; ++i) {
                    t += 16.0;
                    app.pollPointer(walk, t);
                    app.renderFrame(t);
                }
            };
            tick(30);
            if (!closeTo(offsetFrom(walk), 60.0, 0.0)) cursorLiveFollowOk = false;

            for (int i = 0; i < 70; ++i) { walk.x += 4; t += 16.0; app.pollPointer(walk, t); app.renderFrame(t); }
            auto off = offsetFrom(walk);
            cursorLiveRightX = off.first;
            if (!closeTo(off, -60.0, 0.0)) cursorLiveFollowOk = false;

            // Pause while selecting/copying after a right move: keep the left-side spot.
            tick(150);
            off = offsetFrom(walk);
            cursorLiveHoldX = off.first;
            if (!closeTo(off, -60.0, 0.0)) cursorLiveFollowOk = false;

            for (int i = 0; i < 70; ++i) { walk.y -= 4; t += 16.0; app.pollPointer(walk, t); app.renderFrame(t); }
            off = offsetFrom(walk);
            cursorLiveUpY = off.second;
            if (!closeTo(off, 0.0, 60.0)) cursorLiveFollowOk = false;

            for (int i = 0; i < 70; ++i) { walk.x -= 4; t += 16.0; app.pollPointer(walk, t); app.renderFrame(t); }
            if (!closeTo(offsetFrom(walk), 60.0, 0.0)) cursorLiveFollowOk = false;

            for (int i = 0; i < 70; ++i) { walk.y += 4; t += 16.0; app.pollPointer(walk, t); app.renderFrame(t); }
            if (!closeTo(offsetFrom(walk), 0.0, -60.0)) cursorLiveFollowOk = false;

            // Keep the pointer still after moving down: the above position is held.
            tick(150);
            off = offsetFrom(walk);
            cursorLiveHoldY = off.second;
            if (!closeTo(off, 0.0, -60.0)) cursorLiveFollowOk = false;

            // FollowAhead moving up: cat above the pointer.
            walk = {center.x - 60, center.y + 120};
            app.cursorDirectionMode = CursorDirectionMode::FollowAhead;
            app.cursorPlacement.reset();
            app.hasPrevPt = false;
            tick(20);
            for (int i = 0; i < 70; ++i) { walk.y -= 4; t += 16.0; app.pollPointer(walk, t); app.renderFrame(t); }
            if (!closeTo(offsetFrom(walk), 0.0, -60.0)) cursorLiveFollowOk = false;

            // FixedRight moving up: stays on the right.
            app.cursorDirectionMode = CursorDirectionMode::FixedRight;
            app.cursorPlacement.reset();
            app.hasPrevPt = false;
            tick(10);
            for (int i = 0; i < 70; ++i) { walk.y -= 4; t += 16.0; app.pollPointer(walk, t); app.renderFrame(t); }
            if (!closeTo(offsetFrom(walk), 60.0, 0.0)) cursorLiveFollowOk = false;

            // Restore the normal state before the later tests.
            app.cursorDirectionMode = CursorDirectionMode::FollowBehind;
            app.cursorDistance = 0;
            app.cursorPlacement.reset();
            app.hasPrevPt = false;
            app.pollPointer(walk, t);
            app.renderFrame(t);
        } else {
            cursorLiveFollowOk = false;
        }
    }

    // Verify that settling into Sit does not rotate the cat back to the old
    // left-facing rest pose. The last travel facing must survive the sit in all
    // four directions; the rig renders Sit at any yaw.
    bool restFacingOk = true;
    double restFacingMaxDiffDeg = 0.0;
    {
        struct RestDir { double dx, dy; };
        const RestDir restDirs[] = {{6.0, 0.0}, {-6.0, 0.0}, {0.0, -6.0}, {0.0, 6.0}};
        for (const auto& d : restDirs) {
            cat::CatController rc(960.0, 540.0, 0.78, false);
            rc.setBounds(1920.0, 1080.0);
            double rt = 1000.0, rx = 960.0, ry = 540.0;
            auto ro = rc.update(0.016, rt);
            for (int i = 0; i < 60; ++i) {
                rt += 16.0;
                rx += d.dx;
                ry += d.dy;
                rc.pointerMove(rx, ry, rt);
                ro = rc.update(0.016, rt);
            }
            const double runYaw = ro.pose.root.yaw;
            bool reachedSit = false;
            for (int i = 0; i < 180; ++i) {
                rt += 16.0;
                rc.pointerMove(rx, ry, rt);
                ro = rc.update(0.016, rt);
                if (std::strcmp(ro.state, "sit") == 0) reachedSit = true;
            }
            const double diffDeg = std::fabs(std::remainder(ro.pose.root.yaw - runYaw,
                                                             2.0 * 3.14159265358979323846)) * 180.0 / 3.14159265358979323846;
            restFacingMaxDiffDeg = std::max(restFacingMaxDiffDeg, diffDeg);
            if (!reachedSit || diffDeg > 2.0) restFacingOk = false;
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

    bool raisingOk = true;
    {
        RaiseProgress p0 = raiseProgressFor(0);
        if (p0.level != 1 || p0.exp != 0 || p0.need != 50) raisingOk = false;
        for (int lv = 1; lv < kRaiseMaxLevel; ++lv) {
            unsigned long long a = raiseNeedForLevel(lv);
            unsigned long long b = raiseNeedForLevel(lv + 1);
            if (b != a + static_cast<unsigned long long>(kRaiseLevelNeedStep)) raisingOk = false;
        }
        RaiseProgress p2 = raiseProgressFor(50);
        if (p2.level != 2 || p2.exp != 0 || p2.need != raiseNeedForLevel(2)) raisingOk = false;
        if (raiseProgressFor(49).level != 1 || raiseProgressFor(49).exp != 49) raisingOk = false;
        if (raiseProgressFor(50 + p2.need).level != 3) raisingOk = false;
        if (raiseProgressFor(1000000000ULL).level != kRaiseMaxLevel) raisingOk = false;
        const unsigned long long totalToMaxLevel = raiseTotalXpForMaxLevel();
        if (totalToMaxLevel != 22436ULL ||
            raiseProgressFor(totalToMaxLevel - 1).level != kRaiseMaxLevel - 1 ||
            raiseProgressFor(totalToMaxLevel).level != kRaiseMaxLevel) raisingOk = false;
        if (std::size(kRaiseFoods) < 8) raisingOk = false;
        if (std::size(kRaiseDailyTasks) != 5) raisingOk = false;
        if (std::wstring(kRaiseDailyTasks[3].name) != L"今日投喂 5 次" || kRaiseDailyTasks[3].kind != 0 ||
            kRaiseDailyTasks[3].target != 5 || kRaiseDailyTasks[3].reward != 30) raisingOk = false;
        if (std::wstring(kRaiseDailyTasks[4].name) != L"今日陪伴 60 分钟" || kRaiseDailyTasks[4].kind != 1 ||
            kRaiseDailyTasks[4].target != 3600000ULL || kRaiseDailyTasks[4].reward != 40) raisingOk = false;
        for (size_t i = 0; i < std::size(kRaiseFoods); ++i) {
            if (i > 0 && (kRaiseFoods[i].price <= kRaiseFoods[i - 1].price ||
                          kRaiseFoods[i].exp <= kRaiseFoods[i - 1].exp)) raisingOk = false;
            HBITMAP icon = makeRaiseFoodIconBitmap(static_cast<int>(i));
            if (!icon) raisingOk = false;
            else DeleteObject(icon);
        }
        {
            // Version-independent raising progress file must round-trip every
            // persisted progress field, including the informational wall stamp.
            std::wstring storePath = getExeDir() + L"\\build\\selftest_raise_progress.ini";
            CreateDirectoryW((getExeDir() + L"\\build").c_str(), nullptr);
            DeleteFileW(storePath.c_str());
            auto s = std::make_unique<App>();
            s->raisingEnabled = true;
            s->raiseActiveMs = 9876543210ULL;
            s->raiseLastWallMs = 1798380000123ULL;
            s->raiseSpent = 17ULL;
            s->raiseTotalXp = 4321ULL;
            s->raiseXpCoinCarry = 1;
            s->raisePanelOpacity = 40;
            s->raiseBonusMoney = 123ULL;
            s->raiseFeedTotal = 77ULL;
            s->raiseFoodCounts[0] = 5ULL;
            s->raiseFoodCounts[7] = 11ULL;
            s->raiseAchievementMask = 0x55ULL;
            s->raiseDailyDay = 20261228U;
            s->raiseDailyMask = 3U;
            s->raiseDailyActiveMs = 456789ULL;
            s->raiseDailyFeedCount = 4U;
            s->raisePinnedTask = 3;
            if (!s->saveRaiseProgressStore(storePath)) raisingOk = false;
            auto r = std::make_unique<App>();
            r->raisingEnabled = false; r->raiseActiveMs = 0; r->raiseLastWallMs = 0;
            r->raiseSpent = 0; r->raiseTotalXp = 0; r->raisePanelOpacity = 80;
            if (!r->loadRaiseProgressStore(storePath) ||
                !r->raisingEnabled || r->raiseActiveMs != s->raiseActiveMs ||
                r->raiseLastWallMs != s->raiseLastWallMs || r->raiseSpent != s->raiseSpent ||
                r->raiseTotalXp != s->raiseTotalXp || r->raisePanelOpacity != 40 ||
                r->raiseXpCoinCarry != 1 ||
                r->raiseBonusMoney != 123ULL || r->raiseFeedTotal != 77ULL ||
                r->raiseFoodCounts[0] != 5ULL || r->raiseFoodCounts[7] != 11ULL ||
                r->raiseAchievementMask != 0x55ULL || r->raiseDailyDay != 20261228U ||
                r->raiseDailyMask != 3U || r->raiseDailyActiveMs != 456789ULL ||
                r->raiseDailyFeedCount != 4U || r->raisePinnedTask != 3) raisingOk = false;
            // Turning the mode off is also durable: time must not resume after restart.
            s->raisingEnabled = false;
            s->raiseLastWallMs = 0;
            if (!s->saveRaiseProgressStore(storePath)) raisingOk = false;
            auto r2 = std::make_unique<App>();
            r2->raisingEnabled = true;
            if (!r2->loadRaiseProgressStore(storePath) || r2->raisingEnabled) raisingOk = false;
            DeleteFileW(storePath.c_str());
            // Older save files have no pinned_task key: they must load as "nothing pinned".
            std::wstring legacyPath = getExeDir() + L"\\build\\selftest_raise_legacy.ini";
            {
                std::ofstream lf(std::filesystem::path(legacyPath), std::ios::binary | std::ios::trunc);
                lf << "schema=1\nraising_enabled=1\nactive_ms=120000\nlast_wall_ms=1000\nspent=0\ntotal_xp=0\n";
            }
            auto legacy = std::make_unique<App>();
            legacy->raisePinnedTask = 2;
            if (!legacy->loadRaiseProgressStore(legacyPath) || legacy->raisePinnedTask != -1 ||
                legacy->raiseActiveMs != 120000ULL) raisingOk = false;
            DeleteFileW(legacyPath.c_str());
        }

        {
            // Regression coverage for the 1.1.3 companionship-time fix. Live
            // accrual must use the session-only awake anchor, never the saved
            // wall timestamp, and paused time must not accrue on resume.
            auto c = std::make_unique<App>();
            auto prepare = [&](unsigned long long active, unsigned long long daily) {
                c->raisingEnabled = true;
                c->suspended = false;
                c->raiseActiveMs = active;
                c->raiseDailyActiveMs = daily;
                c->raiseDailyDay = App::raiseLocalDayKey();
                c->raiseLastWallMs = App::raiseWallNowMs();
                c->raiseLastAwakeMs = App::raiseAwakeNowMs();
                c->raiseSavedWallMs = App::raiseWallNowMs();
            };
            // A wall gap (closing the app) while the awake anchor is current
            // must not become companionship time. Tiny scheduling delay is fine.
            prepare(100000ULL, 50000ULL);
            c->raiseLastWallMs = App::raiseWallNowMs() - 3600000ULL;
            c->updateRaiseClock(false);
            if (c->raiseActiveMs - 100000ULL >= 5000ULL ||
                c->raiseDailyActiveMs - 50000ULL != c->raiseActiveMs - 100000ULL) raisingOk = false;
            // Updating from a legacy loaded state has no awake anchor yet. The
            // first update establishes it instead of trusting the old wall time.
            prepare(120000ULL, 60000ULL);
            c->raiseLastWallMs = App::raiseWallNowMs() - 3600000ULL;
            c->raiseLastAwakeMs = 0;
            c->updateRaiseClock(false);
            if (c->raiseActiveMs != 120000ULL || c->raiseDailyActiveMs != 60000ULL) raisingOk = false;
            // The process-start anchor discards the whole closed interval.
            prepare(130000ULL, 70000ULL);
            c->raiseLastWallMs = App::raiseWallNowMs() - 7200000ULL;
            c->anchorRaiseClockNow();
            c->raiseSavedWallMs = App::raiseWallNowMs();
            c->updateRaiseClock(false);
            if (c->raiseActiveMs - 130000ULL >= 5000ULL ||
                c->raiseDailyActiveMs - 70000ULL != c->raiseActiveMs - 130000ULL) raisingOk = false;
            // Normal awake time still accrues into both lifetime and today.
            prepare(200000ULL, 100000ULL);
            c->raiseLastAwakeMs = App::raiseAwakeNowMs() - 1500ULL;
            c->updateRaiseClock(false);
            const unsigned long long gained = c->raiseActiveMs - 200000ULL;
            if (gained < 1400ULL || c->raiseDailyActiveMs - 100000ULL != gained) raisingOk = false;
            // User pause / fullscreen auto-silence and its resume gap add zero.
            prepare(300000ULL, 150000ULL);
            c->suspended = true;
            c->raiseLastAwakeMs = App::raiseAwakeNowMs() - 3600000ULL;
            c->raiseLastWallMs = App::raiseWallNowMs() - 3600000ULL;
            c->updateRaiseClock(false);
            c->suspended = false;
            c->updateRaiseClock(false);
            if (c->raiseActiveMs != 300000ULL || c->raiseDailyActiveMs != 150000ULL) raisingOk = false;
        }

        app.raisingEnabled = true;
        app.raiseLastWallMs = 0; app.raiseLastAwakeMs = 0; app.raiseSavedWallMs = 0;
        app.raiseSpent = 0; app.raiseTotalXp = 0;
        app.raiseActiveMs = 600000ULL; // 10 yuan earned
        if (app.raiseEarnedMoney() != 10 || app.raiseBalance() != 10) raisingOk = false;
        app.feedRaisingCat(2); // 猫粮: -10元, +15 exp
        if (app.raiseSpent != 10 || app.raiseTotalXp != 15 || app.raiseBalance() != 0) raisingOk = false;
        app.feedRaisingCat(1); // insufficient money: no change
        if (app.raiseSpent != 10 || app.raiseTotalXp != 15) raisingOk = false;
        app.raiseActiveMs = 1080000ULL; // 18 yuan earned, 8 available after spending
        app.feedRaisingCat(1); // 猫条: -8元, +10 exp
        if (app.raiseSpent != 18 || app.raiseTotalXp != 25 || app.raiseBalance() != 0) raisingOk = false;
        app.raiseActiveMs = 1380000ULL; // 23 yuan earned, 5 available
        app.feedRaisingCat(0); // 小鱼干: -5元, +5 exp
        if (app.raiseSpent != 23 || app.raiseTotalXp != 30 || app.raiseBalance() != 0) raisingOk = false;
        app.raiseActiveMs = 1800000ULL; app.raiseSpent = 0; app.raiseTotalXp = 0; // 30 yuan
        app.feedRaisingCat(5); // 三文鱼: -30元, +60 exp
        if (app.raiseSpent != 30 || app.raiseTotalXp != 60 || app.raiseBalance() != 0) raisingOk = false;
        // Daily goals, achievements, bonus money and food codex counters.
        if (app.raiseFeedTotal != 4 || app.raiseFoodCounts[2] != 1 || app.raiseFoodCounts[1] != 1 ||
            app.raiseFoodCounts[0] != 1 || app.raiseFoodCounts[5] != 1 || app.raiseDailyFeedCount < 4)
            raisingOk = false;
        app.claimRaiseDailyTask(0); // +5
        app.claimRaiseDailyTask(1); // +15
        app.claimRaiseDailyTask(0); // duplicate claim must not pay again
        if (app.raiseBonusMoney != 20 || app.raiseBalance() != 20) raisingOk = false;
        app.claimRaiseAchievement(0); // first feeding: +10
        app.claimRaiseAchievement(0); // duplicate claim must not pay again
        if (app.raiseBonusMoney != 30 || (app.raiseAchievementMask & 1ULL) == 0) raisingOk = false;
        if (std::wstring(raiseTitleFor(1)) != L"初来乍到" || std::wstring(raiseTitleFor(10)) != L"猫语初学者" ||
            std::wstring(raiseTitleFor(80)) != L"传说级猫友") raisingOk = false;
        // The two extra daily tasks pay +30 / +40 and never pay twice.
        app.raiseDailyFeedCount = 5;
        app.raiseDailyActiveMs = 3600000ULL;
        unsigned long long bonusBeforeExtra = app.raiseBonusMoney;
        app.claimRaiseDailyTask(3); // 今日投喂 5 次: +30
        app.claimRaiseDailyTask(4); // 今日陪伴 60 分钟: +40
        app.claimRaiseDailyTask(3); // duplicate claim must not pay again
        if (app.raiseBonusMoney != bonusBeforeExtra + 70 || (app.raiseDailyMask & (1u << 3)) == 0 ||
            (app.raiseDailyMask & (1u << 4)) == 0) raisingOk = false;

        app.longPressTime = false;
        app.raisingEnabled = false;
        app.hideTimeBubble();
        app.updateRaisePanelGesture(t, 1); // disabled: even holding left does nothing
        if (app.raisingPanelShown || app.timeTipWin.visible()) raisingOk = false;
        app.raisingEnabled = true;
        app.raiseLastWallMs = app.raiseWallNowMs();
        app.raiseLastAwakeMs = app.raiseAwakeNowMs();
        app.raiseSavedWallMs = app.raiseLastWallMs;
        app.raiseHoldArmed = false; app.raisingPanelShown.store(false); app.raisePanelDismissRequested.store(false);
        app.setRaisePinnedTask(2); // 今日陪伴 30 分钟, drawn in the desktop panel's pinned strip
        if (app.raisePinnedTask != 2) raisingOk = false;
        app.updateRaisePanelGesture(t, 2); // right button alone is not the opening gesture
        if (app.raisingPanelShown) raisingOk = false;
        app.updateRaisePanelGesture(t, 1); // left button just went down
        if (app.raisingPanelShown) raisingOk = false;
        app.updateRaisePanelGesture(t + kLongPressMs - 1.0, 1); // below threshold
        if (app.raisingPanelShown) raisingOk = false;
        app.updateRaisePanelGesture(t + kLongPressMs, 1); // left button held long enough
        if (!app.raisingPanelShown.load() || !app.timeTipWin.visible()) raisingOk = false;
        if (app.raisePanelBase.empty() || !app.raisePanelBaseW || !app.raisePanelBaseH) raisingOk = false;
        savePremulBgraAsPng(getExeDir() + L"\\build\\raise-panel-selftest.png",
                            app.timeTipWin.bits(), app.timeTipWin.width(), app.timeTipWin.height(), false);
        if (!app.raiseFeedLayoutValid || app.raiseFeedRects[0].right <= app.raiseFeedRects[0].left ||
            app.raiseFeedRects[7].right <= app.raiseFeedRects[0].left) raisingOk = false;
        {
            // A click inside a pixel food button feeds without dismissing the panel.
            unsigned long long xpBefore = app.raiseTotalXp, fedBefore = app.raiseFeedTotal;
            long bx = (app.raiseFeedRects[0].left + app.raiseFeedRects[0].right) / 2;
            long by = (app.raiseFeedRects[0].top + app.raiseFeedRects[0].bottom) / 2;
            app.raisePanelClickX.store(bx, std::memory_order_relaxed);
            app.raisePanelClickY.store(by, std::memory_order_relaxed);
            app.raisePanelDismissRequested.store(true, std::memory_order_release);
            app.updateRaisePanelGesture(t + kLongPressMs + 30.0, 1);
            if (!app.raisingPanelShown.load() || app.raiseTotalXp <= xpBefore ||
                app.raiseFeedTotal != fedBefore + 1 || app.raiseToastText.empty()) raisingOk = false;
            savePremulBgraAsPng(getExeDir() + L"\\build\\raise-panel-toast-selftest.png",
                                app.timeTipWin.bits(), app.timeTipWin.width(), app.timeTipWin.height(), false);
            for (int icon = 0; icon < static_cast<int>(std::size(kRaiseAchievements)); ++icon) {
                HBITMAP badge = makeRaiseAchievementIconBitmap(icon);
                if (!badge) raisingOk = false; else DeleteObject(badge);
            }
        }
        {
            // Pinned-task strip: switching / clearing the pinned daily task repaints
            // only the dynamic layer. The cached glass base and feed hit boxes stay intact.
            const std::vector<uint32_t> baseBeforePin = app.raisePanelBase;
            app.setRaisePinnedTask(3); // 今日投喂 5 次
            app.updateRaisePanelGesture(t + kLongPressMs + 60.0, 1);
            if (!app.raisingPanelShown.load() || app.raisePinnedTask != 3 || app.raisePanelLastPinned != 3 ||
                app.raisePanelBase != baseBeforePin) raisingOk = false;
            savePremulBgraAsPng(getExeDir() + L"\\build\\raise-panel-pinned-selftest.png",
                                app.timeTipWin.bits(), app.timeTipWin.width(), app.timeTipWin.height(), false);
            app.setRaisePinnedTask(-1);
            app.updateRaisePanelGesture(t + kLongPressMs + 90.0, 1);
            if (app.raisePinnedTask != -1 || app.raisePanelLastPinned != -1 || app.raisePanelBase != baseBeforePin)
                raisingOk = false;
            savePremulBgraAsPng(getExeDir() + L"\\build\\raise-panel-unpinned-selftest.png",
                                app.timeTipWin.bits(), app.timeTipWin.width(), app.timeTipWin.height(), false);
            app.setRaisePinnedTask(3);
            app.updateRaisePanelGesture(t + kLongPressMs + 120.0, 1);
            if (app.raisePinnedTask != 3 || app.raisePanelLastPinned != 3) raisingOk = false;
        }
        const int fixedX = app.raisePanelX, fixedY = app.raisePanelY;
        const std::vector<uint32_t> fixedBase = app.raisePanelBase;
        app.updateRaisePanelGesture(t + kLongPressMs + 500.0, 1); // still holding: remains open, same position
        if (!app.raisingPanelShown.load() || app.raisePanelX != fixedX || app.raisePanelY != fixedY) raisingOk = false;
        app.raiseActiveMs += 5000ULL; // force a live displayed-second change
        app.updateRaisePanelGesture(t + kLongPressMs + 800.0, 0); // opening left button released: stays open
        if (!app.raisingPanelShown.load() || !app.timeTipWin.visible()) raisingOk = false;
        if (app.raisePanelX != fixedX || app.raisePanelY != fixedY) raisingOk = false;
        if (app.raisePanelBase != fixedBase) raisingOk = false; // cached background untouched by text repaint
        app.updateRaisePanelGesture(t + kLongPressMs + 1000.0, 1); // fresh left click anywhere dismisses
        if (app.raisingPanelShown.load() || app.timeTipWin.visible()) raisingOk = false;
        // Re-open and simulate the mouse-hook path: the dismissing click must not be a release-swallow mask.
        app.raiseHoldArmed = false;
        app.updateRaisePanelGesture(t + 2000.0, 1);
        app.updateRaisePanelGesture(t + 2000.0 + kLongPressMs, 1);
        if (!app.raisingPanelShown.load()) raisingOk = false;
        app.raisePanelDismissRequested.store(true);
        app.updateRaisePanelGesture(t + 3000.0, 0); // hook saw the fresh left-down; buttons are up now
        if (app.raisingPanelShown.load() || app.timeTipWin.visible()) raisingOk = false;
        {
            // Overflow XP at max level converts to coins at 0.5 coins per XP;
            // an odd leftover XP is carried to the next feed.
            const unsigned long long savedXp = app.raiseTotalXp, savedSpent = app.raiseSpent;
            const unsigned long long savedActive = app.raiseActiveMs, savedFeed = app.raiseFeedTotal;
            const unsigned long long savedLast = app.raiseLastWallMs, savedSaved = app.raiseSavedWallMs;
            const unsigned long long savedAwake = app.raiseLastAwakeMs;
            const unsigned long long savedDailyActive = app.raiseDailyActiveMs;
            const unsigned long long savedFood0 = app.raiseFoodCounts[0];
            const unsigned long long savedFood2 = app.raiseFoodCounts[2];
            const unsigned long long savedBonus = app.raiseBonusMoney;
            const unsigned savedDailyFeed = app.raiseDailyFeedCount, savedDailyMask = app.raiseDailyMask;
            const unsigned savedDailyDay = app.raiseDailyDay;
            const unsigned savedCarry = app.raiseXpCoinCarry;
            app.raiseTotalXp = totalToMaxLevel;
            app.raiseSpent = 0;
            app.raiseBonusMoney = 0;
            app.raiseXpCoinCarry = 0;
            app.raiseActiveMs = 600000ULL; // 10 coins
            app.raiseLastWallMs = app.raiseWallNowMs();
            app.raiseLastAwakeMs = app.raiseAwakeNowMs();
            app.raiseSavedWallMs = app.raiseLastWallMs;
            app.raiseDailyDay = 0;
            app.raiseDailyFeedCount = 0;
            app.feedRaisingCat(2); // 猫粮: -10 coins, +15 XP -> +7 coins, carry 1 XP
            if (app.raiseSpent != 10ULL || app.raiseTotalXp != totalToMaxLevel ||
                app.raiseBonusMoney != 7ULL || app.raiseXpCoinCarry != 1 ||
                app.raiseFeedTotal != savedFeed + 1 || app.raiseDailyFeedCount != 1 ||
                app.raiseFoodCounts[2] != savedFood2 + 1 ||
                raiseProgressFor(app.raiseTotalXp).level != kRaiseMaxLevel ||
                app.raiseToastText.find(L"溢出") == std::wstring::npos) raisingOk = false;
            app.feedRaisingCat(0); // 小鱼干: -5 coins, +5 XP + 1 carried XP -> +3 coins, carry 0
            if (app.raiseSpent != 15ULL || app.raiseTotalXp != totalToMaxLevel ||
                app.raiseBonusMoney != 10ULL || app.raiseXpCoinCarry != 0 ||
                app.raiseFeedTotal != savedFeed + 2 || app.raiseDailyFeedCount != 2 ||
                app.raiseBalance() != 5ULL) raisingOk = false;
            app.raiseTotalXp = savedXp;
            app.raiseSpent = savedSpent;
            app.raiseActiveMs = savedActive;
            app.raiseFeedTotal = savedFeed;
            app.raiseLastWallMs = savedLast;
            app.raiseLastAwakeMs = savedAwake;
            app.raiseSavedWallMs = savedSaved;
            app.raiseDailyActiveMs = savedDailyActive;
            app.raiseDailyFeedCount = savedDailyFeed;
            app.raiseDailyMask = savedDailyMask;
            app.raiseDailyDay = savedDailyDay;
            app.raiseFoodCounts[0] = savedFood0;
            app.raiseFoodCounts[2] = savedFood2;
            app.raiseBonusMoney = savedBonus;
            app.raiseXpCoinCarry = savedCarry;
        }
        app.raisingEnabled = false;
        app.hideTimeBubble();
        app.raiseHoldArmed = false;
        if (app.timeTipWin.visible() || app.raisingPanelShown.load()) raisingOk = false;
        app.raiseActiveMs = 0; app.raiseLastWallMs = 0; app.raiseLastAwakeMs = 0; app.raiseSavedWallMs = 0;
        app.raiseSpent = 0; app.raiseTotalXp = 0;
    }

    bool hotkeysOk = true;
    {
        UINT mods = 0, vk = 0;
        std::string canonical;
        if (!App::parseHotkeyBinding("shift+ctrl+h", mods, vk, &canonical) ||
            canonical != "Ctrl+Shift+H" || mods != (MOD_CONTROL | MOD_SHIFT) || vk != 'H') hotkeysOk = false;
        if (!App::parseHotkeyBinding("alt+f24", mods, vk, &canonical) ||
            canonical != "Alt+F24" || mods != MOD_ALT || vk != VK_F24) hotkeysOk = false;
        if (!App::parseHotkeyBinding("Ctrl+Alt+0", mods, vk, &canonical) ||
            canonical != "Ctrl+Alt+0" || mods != (MOD_CONTROL | MOD_ALT) || vk != '0') hotkeysOk = false;
        if (App::parseHotkeyBinding("H", mods, vk, &canonical) ||
            App::parseHotkeyBinding("Ctrl", mods, vk, &canonical) ||
            App::parseHotkeyBinding("Ctrl+Alt+Space", mods, vk, &canonical) ||
            App::parseHotkeyBinding("Ctrl+Alt+F25", mods, vk, &canonical) ||
            App::parseHotkeyBinding("Win+Alt+H", mods, vk, &canonical)) hotkeysOk = false;
        auto h = std::make_unique<App>();
        h->selfTest = true;
        if (h->hotkeyBindings[0] != "Ctrl+Alt+H" || h->hotkeyBindings[1] != "Ctrl+Alt+P" ||
            h->hotkeyBindings[2] != "Ctrl+Alt+F" || h->hotkeyBindings[3] != "Ctrl+Alt+R" ||
            h->hotkeyBindings[4] != "Ctrl+Alt+C") hotkeysOk = false;
        h->changeHotkey(0, "Ctrl+Alt+P");
        if (h->hotkeyBindings[0] != "Ctrl+Alt+H" || h->bridgeMessage != "该快捷键已被其他功能使用") hotkeysOk = false;
        h->changeHotkey(1, "");
        if (!h->hotkeyBindings[1].empty() || h->bridgeMessage != "快捷键已清除") hotkeysOk = false;
        h->changeHotkey(2, "Alt+Space");
        if (h->hotkeyBindings[2] != "Ctrl+Alt+F" ||
            h->bridgeMessage != "仅支持 Ctrl、Alt、Shift 搭配 A–Z、0–9 或 F1–F24") hotkeysOk = false;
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

    bool textAutoHideOk = true, dimTapOk = false, dimScrollOk = false;
    {
        bool savedAuto = app.autoHideTextInput;
        int savedMode = app.textInputHideMode;
        // Verify the mouse hook can be installed without requiring a keyboard hook.
        App* previousGlobalApp = g_app;
        g_app = &app;
        bool hooksInstalled = app.installMouseHook();
        if (!hooksInstalled) textAutoHideOk = false;
        if (hooksInstalled) app.uninstallMouseHook();
        g_app = previousGlobalApp;
        RAWINPUTHEADER mouse{}, pad{}, anonymous{};
        mouse.dwType = RIM_TYPEMOUSE;
        pad.dwType = RIM_TYPEHID;
        anonymous.dwType = RIM_TYPEKEYBOARD;
        for (ULONGLONG previous : {0ULL, 1000ULL}) {
            app.lastTextKeyTickMs = previous;
            app.noteRawInput(mouse);
            app.noteRawInput(pad);
            app.noteRawInput(anonymous);
            if (app.lastTextKeyTickMs != previous) textAutoHideOk = false;
        }
        if (!app.recentKeyboardActivity(2400) || app.recentKeyboardActivity(2401)) textAutoHideOk = false;
        app.lastTextKeyTickMs = GetTickCount64();
        if (!app.textInputModeActive()) textAutoHideOk = false;
        app.lastTextKeyTickMs = 0;
        app.autoHideTextInput = true;
        app.textInputHideMode = 0;
        app.setTextInputHidden(true, t);
        app.renderFrame(t); t += 16.0;
        // Semi-transparent mode stays rendered and visible, only the layer alpha drops.
        if (!app.textInputHidden || app.isCatInteractionSuppressed() || app.isCatHiddenForDisplay() || !app.catWin.visible() || app.yarnWin.visible()) textAutoHideOk = false;
        auto savedController = std::move(app.ctrl);
        // Exercise the real event queue, including a touchpad tap delivered
        // as down + up in a single frame, and two-finger scrolling.
        auto checkGesture = [&](UINT msg, const char* state) {
            app.ctrl.reset();
            app.updateMonitorFor(center);
            app.ensureController((center.x - app.monRect.left) / app.dpiScale,
                                 (center.y - app.monRect.top) / app.dpiScale, t);
            app.ctrl->update(.016, t);
            app.mouseRing.push({msg, center, WHEEL_DELTA});
            if (msg == WM_LBUTTONDOWN) app.mouseRing.push({WM_LBUTTONUP, center, 0});
            app.handleMouseEvents(t);
            t += 16;
            return std::strcmp(app.ctrl->update(.016, t).state, state) == 0;
        };
        dimTapOk = checkGesture(WM_LBUTTONDOWN, "pawLeft");
        dimScrollOk = checkGesture(WM_MOUSEWHEEL, "roll");
        if (!dimTapOk || !dimScrollOk) textAutoHideOk = false;
        // Switching to full hidden while active must hide immediately and restore on leaving.
        app.setTextInputHideMode(1);
        app.renderFrame(t); t += 16.0;
        if (!app.isCatHiddenForDisplay() || app.catWin.visible()) textAutoHideOk = false;
        if (checkGesture(WM_LBUTTONDOWN, "pawLeft")) textAutoHideOk = false;
        app.setTextInputHideMode(0);
        if (!checkGesture(WM_LBUTTONDOWN, "pawLeft")) textAutoHideOk = false;
        app.ctrl = std::move(savedController);
        app.setTextInputHidden(false, t);
        app.renderFrame(t); t += 16.0;
        if (app.textInputHidden || app.isCatInteractionSuppressed() || app.isCatHiddenForDisplay() || !app.catWin.visible()) textAutoHideOk = false;
        // Transient hide never mutates the user's manual hide preference.
        app.hideCat = false;
        app.textInputHideMode = 1;
        app.setTextInputHidden(true, t);
        if (app.hideCat || !app.isCatHiddenForDisplay()) textAutoHideOk = false;
        app.setTextInputHidden(false, t);
        app.renderFrame(t); t += 16.0;
        app.textInputHideMode = savedMode;
        app.autoHideTextInput = savedAuto;
    }

    bool workshopOk = true;
    {
        bool savedEnabled = app.customCatEnabled;
        uint32_t savedFur = app.customFur, savedPattern = app.customPattern, savedEye = app.customEye, savedPupil = app.customPupil;
        int savedSize = app.customPupilSize, savedStyle = app.customPatternStyle;
        app.customFur = 0xFF22AA66u; app.customPattern = 0xFFFF66CCu; app.customEye = 0xFF44DDFFu; app.customCatEnabled = true;
        app.customPupil = 0xFFFFAA00u; app.customPupilSize = 55; app.customPatternStyle = 1;
        app.renderFrame(t); t += 16.0;
        size_t painted = 0;
        int cw = app.catWin.width(), ch = app.catWin.height();
        if (cw > 0 && ch > 0 && app.catWin.bits()) {
            const uint32_t* bits = app.catWin.bits();
            for (int i = 0; i < cw * ch; ++i) if (bits[i] == 0xFF22AA66u) ++painted;
        }
        size_t patterned = 0;
        if (cw > 0 && ch > 0 && app.catWin.bits()) {
            const uint32_t* bits = app.catWin.bits();
            for (int i = 0; i < cw * ch; ++i) if (bits[i] == 0xFFFF66CCu) ++patterned;
        }
        if (painted < 1000 || patterned < 20) workshopOk = false;
        // Deterministic open-eyed Idle frame: verify independent sclera/pupil
        // colors and that the pupil-size slider changes the rendered coverage.
        auto eyeRig = std::make_unique<cat::CatRig>();
        cat::Canvas2D eyeCanvas; eyeCanvas.resize(240, 240, nullptr);
        cat::CatPose eyePose = cat::CatClips::instance().eval(cat::ClipId::Idle, 0.0, -22.0 * cat::DEG);
        size_t scleraSmall = 0, scleraLarge = 0, pupilSmall = 0, pupilLarge = 0;
        for (int pass = 0; pass < 2; ++pass) {
            eyeCanvas.resetState(); eyeCanvas.clear();
            cat::CatRig::DrawOpts eo; eo.x = 120; eo.y = 130; eo.scale = 1.2; eo.coat = cat::CatCoat::Orange;
            eo.customColors = true; eo.customFur = cat::RGBA::fromHex(0x22AA66u); eo.customPattern = cat::RGBA::fromHex(0xC45E1Au);
            eo.customAccent = eo.customPattern; eo.customEye = cat::RGBA::fromHex(0x44DDFFu); eo.customPupil = cat::RGBA::fromHex(0xFFAA00u);
            eo.customPupilScale = pass == 0 ? 0.15 : 0.95; eo.customPatternStyle = 0;
            eyeRig->draw(eyeCanvas, eyePose, eo);
            size_t sc = 0, pu = 0;
            for (int i = 0; i < 240 * 240; ++i) { uint32_t v = eyeCanvas.pixels()[i]; if (v == 0xFF44DDFFu) ++sc; if (v == 0xFFFFAA00u) ++pu; }
            if (pass == 0) { scleraSmall = sc; pupilSmall = pu; } else { scleraLarge = sc; pupilLarge = pu; }
        }
        if (scleraSmall == 0 || scleraLarge == 0 || pupilLarge == 0 ||
            scleraSmall <= scleraLarge || pupilSmall >= pupilLarge) workshopOk = false;
        for (int style = 0; style < 4; ++style) {
            app.customPatternStyle = style;
            app.renderFrame(t); t += 16.0;
            size_t solid = 0, patternPx = 0;
            if (cw > 0 && ch > 0 && app.catWin.bits()) {
                const uint32_t* bits = app.catWin.bits();
                for (int i = 0; i < cw * ch; ++i) { if (bits[i] == 0xFF22AA66u) ++solid; if (bits[i] == 0xFFFF66CCu) ++patternPx; }
            }
            if (solid + patternPx < 500 || (style >= 1 && patternPx < 20)) workshopOk = false;
        }
        app.customCatEnabled = false;
        app.renderFrame(t); t += 16.0;
        size_t leftover = 0;
        if (cw > 0 && ch > 0 && app.catWin.bits()) {
            const uint32_t* bits = app.catWin.bits();
            for (int i = 0; i < cw * ch; ++i) if (bits[i] == 0xFF22AA66u) ++leftover;
        }
        if (leftover > painted / 10) workshopOk = false;
        app.customFur = savedFur; app.customPattern = savedPattern; app.customEye = savedEye; app.customPupil = savedPupil;
        app.customPupilSize = savedSize; app.customPatternStyle = savedStyle; app.customCatEnabled = savedEnabled;
        app.renderFrame(t); t += 16.0;
    }

    bool imageRecogOk = true;
    {
        auto makeImg = [](int kind) {
            std::vector<uint32_t> p(96 * 96, 0);
            for (int y = 0; y < 96; ++y) for (int x = 0; x < 96; ++x) {
                double dx = (x - 48.0) / 41.0, dy = (y - 48.0) / 43.0;
                if (dx * dx + dy * dy > 1.0) continue;
                uint32_t c = 0xFF3399CCu;
                if (kind == 1) c = ((x / 8) % 2 == 0) ? 0xFFF4A24Bu : 0xFF5C3A24u;
                if (kind == 2) c = ((x - 37) * (x - 37) + (y - 48) * (y - 48) < 22 * 22 || (x - 65) * (x - 65) + (y - 26) * (y - 26) < 12 * 12) ? 0xFF35434Fu : 0xFFF5EDE0u;
                if (kind == 3) c = x < 38 ? 0xFFF5EDE0u : (y < 55 ? 0xFFF4A24Bu : 0xFF3B3440u);
                p[y * 96 + x] = c;
            }
            return p;
        };
        creativeui::ImageTheme theme;
        if (!creativeui::analyzeImageTheme(makeImg(0), 96, 96, theme) || theme.style != 0 || creativeui::colorDistance(theme.fur, 0xFF3399CCu) > 8.0) imageRecogOk = false;
        if (!creativeui::analyzeImageTheme(makeImg(1), 96, 96, theme) || theme.style != 1 || creativeui::colorDistance(theme.pattern, 0xFF5C3A24u) > 8.0) imageRecogOk = false;
        if (!creativeui::analyzeImageTheme(makeImg(2), 96, 96, theme) || theme.style != 2 || creativeui::colorDistance(theme.pattern, 0xFF35434Fu) > 8.0) imageRecogOk = false;
        if (!creativeui::analyzeImageTheme(makeImg(3), 96, 96, theme) || theme.style != 3) imageRecogOk = false;
    std::vector<uint32_t> empty(16, 0); if (creativeui::analyzeImageTheme(empty, 4, 4, theme)) imageRecogOk = false;
    }

    // The right-click panel exposes exactly one open command and one exit command.
    bool trayMenuOk = false, trayMenuCountOk = false, trayMenuSepOk = false, trayMenuOpenOk = false, trayMenuExitOk = false;
    {
        HMENU m = CreatePopupMenu();
        if (m) {
            app.appendTrayMenuItems(m);
            wchar_t label[64] = L"";
            trayMenuCountOk = GetMenuItemCount(m) == 3;
            trayMenuSepOk = (GetMenuState(m, 1, MF_BYPOSITION) & MF_SEPARATOR) != 0;
            trayMenuOpenOk = GetMenuItemID(m, 0) == IDM_OPEN_PANEL &&
                GetMenuStringW(m, 0, label, 64, MF_BYPOSITION) > 0 && std::wcscmp(label, L"打开控制面板") == 0;
            trayMenuExitOk = GetMenuItemID(m, 2) == IDM_EXIT &&
                GetMenuStringW(m, 2, label, 64, MF_BYPOSITION) > 0 && std::wcscmp(label, L"退出") == 0;
            trayMenuOk = trayMenuCountOk && trayMenuSepOk && trayMenuOpenOk && trayMenuExitOk;
            DestroyMenu(m);
        }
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
        << " cursor_offset_ok=" << (cursorOffsetOk ? "true" : "false")
        << " cursor_direction_ok=" << (cursorDirectionOk ? "true" : "false")
        << " cursor_live_follow_ok=" << (cursorLiveFollowOk ? "true" : "false")
        << " cursor_steer_right_x=" << cursorSteerRightX
        << " cursor_steer_up_y=" << cursorSteerUpY
        << " cursor_steer_hold_x=" << cursorSteerHoldX
        << " cursor_live_right_x=" << cursorLiveRightX
        << " cursor_live_up_y=" << cursorLiveUpY
        << " cursor_live_hold_x=" << cursorLiveHoldX
        << " cursor_live_hold_y=" << cursorLiveHoldY
        << " rest_facing_ok=" << (restFacingOk ? "true" : "false")
        << " rest_facing_max_diff_deg=" << restFacingMaxDiffDeg
        << " music_nod_ok=" << (musicNodOk ? "true" : "false")
        << " sleep_control_ok=" << (sleepControlOk ? "true" : "false")
        << " new_motion_ok=" << (newMotionOk ? "true" : "false")
        << " time_ok=" << (timeOk ? "true" : "false")
        << " fonts_ok=" << (fontsOk ? "true" : "false")
        << " fonts_loaded=" << loadedBundledFonts
        << " taskbar_text_ok=" << (taskbarTextOk ? "true" : "false")
        << " raising_ok=" << (raisingOk ? "true" : "false")
        << " hotkeys_ok=" << (hotkeysOk ? "true" : "false")
        << " workshop_ok=" << (workshopOk ? "true" : "false")
        << " image_recog_ok=" << (imageRecogOk ? "true" : "false")
        << " hide_cat_ok=" << (hideCatOk ? "true" : "false")
        << " text_autohide_ok=" << (textAutoHideOk ? "true" : "false")
        << " dim_tap_ok=" << (dimTapOk ? "true" : "false")
        << " dim_scroll_ok=" << (dimScrollOk ? "true" : "false")
        << " dizzy_ok=" << (dizzyOk ? "true" : "false")
        << " gdi_delta=" << static_cast<long>(gdiAfter - gdiBefore)
        << " user_delta=" << static_cast<long>(usrAfter - usrBefore)
        << " private_kb=" << (pmc.PrivateUsage / 1024)
        << " working_set_kb=" << (pmc.WorkingSetSize / 1024)
        << " tray_menu_ok=" << (trayMenuOk ? "true" : "false")
        << " tray_menu_count=" << (trayMenuCountOk ? "true" : "false")
        << " tray_menu_sep=" << (trayMenuSepOk ? "true" : "false")
        << " tray_menu_open=" << (trayMenuOpenOk ? "true" : "false")
        << " tray_menu_exit=" << (trayMenuExitOk ? "true" : "false")
        << "\n";

    if (!app.drawn || visible < 100 || !clickThrough || sleepTier != 2 || !fsTestOk ||
        !noTeleportOk || !remapOk || !yarnModeOk || !yarnZOk || !captureHideOk || !prefsOk || !pinOk || !timeOk ||
        !fontsOk || !taskbarTextOk || !raisingOk || !hotkeysOk || !hideCatOk || !dizzyOk || !cursorDistanceOk ||
        !cursorDirectionOk || !cursorLiveFollowOk || !restFacingOk || !cursorOffsetOk ||
        !musicNodOk || !sleepControlOk || !newMotionOk || !textAutoHideOk || !trayMenuOk) return 3;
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
    DWORD waitParentPid = 0;
    if (argc >= 3 && wcscmp(argv[1], L"--wait-pid") == 0) waitParentPid = static_cast<DWORD>(_wtoi(argv[2]));
    // Hidden integration-test hook: write the private loopback panel URL to a
    // file after the server is listening. It is never shown in normal use.
    std::wstring panelUrlOutput;
    if (argc >= 3 && wcscmp(argv[1], L"--panel-url-file") == 0) panelUrlOutput = argv[2];
    const bool openPanelOnStart = argc >= 2 && wcscmp(argv[1], L"--open-panel") == 0;
    const bool launchedByTask = argc >= 2 && wcscmp(argv[1], L"--task") == 0;
    freeArgs();
    g_autoStartTestMode = !panelUrlOutput.empty(); // integration tests must not touch the real task
    if (waitParentPid) {
        // A freshly downloaded version is launched from its permanent version
        // folder while the old process is still exiting. Wait for it to release
        // the single-instance mutex before continuing normal startup.
        HANDLE oldProc = OpenProcess(SYNCHRONIZE, FALSE, waitParentPid);
        if (oldProc) { WaitForSingleObject(oldProc, 20000); CloseHandle(oldProc); }
    }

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
    // A fresh launch starts a fresh companionship session: time while the app
    // was closed is not part of the lifetime or today's active totals.
    app.anchorRaiseClockNow();
    app.musicNod.setEnabled(app.musicNodEnabled);
    if (!launchedByTask) syncAutoStartRegistration();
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
    app.registerAllHotkeys();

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
    app.startControlPanelBridge();
    if (!panelUrlOutput.empty() && app.controlBridge.running()) {
        std::ofstream urlOut(std::filesystem::path(panelUrlOutput), std::ios::binary | std::ios::trunc);
        if (urlOut) { urlOut << app.controlBridge.url(); urlOut.flush(); }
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
    SetTimer(app.msgHwnd, IDT_TYPING_POLL, 10, nullptr);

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
        app.syncKeyboardActivity();
        app.pollPointer(pt, tNow);
        app.renderFrame(tNow);
        app.armNextTimer(tNow);
    }
    app.refreshTaskbarText();
    if (app.autoUpdateEnabled) app.startUpdate(catup::Auto, false);
    if (openPanelOnStart) PostMessageW(app.msgHwnd, WM_COMMAND, IDM_OPEN_PANEL, 0);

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
    app.updateRaiseClock(true);
    app.closing = true;
    app.syncKeyboardActivity();
    app.unregisterAllHotkeys();
    KillTimer(app.msgHwnd, IDT_HOTKEY_RELEASE);
    app.bridgeStopping.store(true, std::memory_order_release);
    app.controlBridge.stop();
    KillTimer(app.msgHwnd, IDT_FULLSCREEN_CHECK);
    KillTimer(app.msgHwnd, IDT_TYPING_POLL);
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
