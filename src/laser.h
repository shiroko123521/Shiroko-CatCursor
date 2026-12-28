#pragma once

#include "canvas2d.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace cat {

enum class CursorStyle : int {
    CatnipWand       = 0, // 绿色逗猫棒（随鼠标移动弹性弯曲）
    SystemNative     = 1, // 保留系统原指针
    CatnipWandStatic = 2, // 绿色逗猫棒（静态零切换开销）
    LaserDot         = 3, // 小红点激光笔（发光红点）
    LegacyPack       = 4  // 1.5.4.4 原来的红点/多形状指针包（含转圈动画）
};

// Pure Win32 + software AA cat cursor bank:
// - Green wire cat teaser wand (2D elastic spring-bend or static)
// - Classic red laser pointer dot (compact, won't block tab close buttons)
// - Matching flat-sticker resize arrows (NWSE/NESW/WE/NS/ALL) so window borders stay crisp & easy to grab!
class LaserCursor {
public:
    // Regular interactive cursor slots replaced with the cat wand or laser dot
    static constexpr std::array<DWORD, 9> NORMAL_CURSOR_IDS = {
        32512, 32513, 32514, 32515, 32516,
        32648, 32649, 32650, 32651
    };

    // Window resize & move cursor slots kept as distinct directional sticker arrows (center-locked hotspot!)
    static constexpr std::array<DWORD, 5> RESIZE_CURSOR_IDS = {
        32642, // OCR_SIZENWSE (NW-SE)
        32643, // OCR_SIZENESW (NE-SW)
        32644, // OCR_SIZEWE   (W-E)
        32645, // OCR_SIZENS   (N-S)
        32646  // OCR_SIZEALL  (4-way move)
    };

    // High-frequency cursors updated during live wand bending (arrow, I-beam, hand -> cuts 78.6% SetSystemCursor calls)
    static constexpr std::array<DWORD, 3> BEND_CURSOR_IDS = {
        32512, 32513, 32649
    };

    // Quantized 2D bend grid: qx in [-3..+3] (7 levels), qy in [-1..+1] (3 levels) -> 21 states max (~190 KB)
    static constexpr int QX_HALF = 3;
    static constexpr int QY_HALF = 1;
    static constexpr int QX_CNT  = QX_HALF * 2 + 1;
    static constexpr int QY_CNT  = QY_HALF * 2 + 1;

    // Fixed anchor inside the 32x32 logical cursor canvas leaving generous sway room on all sides
    static constexpr double ANCHOR_X = 10.5;
    static constexpr double ANCHOR_Y = 6.0;
    // Fixed click hotspot at the leading upper-left edge of the fluffy pom (relative to canvas origin)
    static constexpr double HOT_X = ANCHOR_X - 1.4; // 9.1
    static constexpr double HOT_Y = ANCHOR_Y - 1.3; // 4.7

    // SPI_SETCURSORS reloads the user's cursor scheme cleanly without touching registry.
    static bool restore() {
        activeTextCursor_ = nullptr;
        if (SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0) != FALSE) return true;
        // Processes started from a low-integrity directory (for example an
        // unpacked workspace) are denied SPI_SETCURSORS by Windows. Reload the
        // user's cursor scheme slot-by-slot with SetSystemCursor instead.
        return restoreFromSavedScheme();
    }

    // The guard process runs before the main process touches any cursor, so
    // it takes its own snapshot. Then it can restore the original scheme even
    // in a Low-integrity directory where SPI_SETCURSORS is denied.
    static void rememberOriginalCursors() { captureOriginalCursors(); }

    // Which global cursor slot is currently shown? Used by the text-input
    // auto-hide feature. Our custom packs install a separate handle for the
    // I-beam slot, so comparing against the handle stored at SetSystemCursor
    // time works for themed, static and animated-wand cursor styles alike.
    static bool isTextCursorShown() {
        CURSORINFO ci{}; ci.cbSize = sizeof(ci);
        if (!GetCursorInfo(&ci) || !(ci.flags & CURSOR_SHOWING) || !ci.hCursor) return false;
        if (activeTextCursor_) return ci.hCursor == activeTextCursor_;
        HCURSOR nativeBeam = static_cast<HCURSOR>(LoadCursorW(nullptr, MAKEINTRESOURCEW(32513)));
        return nativeBeam && ci.hCursor == nativeBeam;
    }

    // Renders the green wire cat teaser wand with 2D bend (bx, by) in [-1, +1] x [-1, +1].
    // bx < 0 bends left, bx > 0 bends right; by < 0 bends up, by > 0 bends down.
    // The fluffy top-left tip stays anchored at (ox + ANCHOR_X*s, oy + ANCHOR_Y*s) so clicking never drifts.
    static void drawCatnipWand(Canvas2D& c, double ox, double oy, double unitScale,
                               double bx = 0.0, double by = 0.0) {
        bx = std::clamp(bx, -1.0, 1.0);
        by = std::clamp(by, -1.0, 1.0);

        c.save();
        c.translate(ox, oy);
        c.scale(unitScale, unitScale);

        constexpr double p0x = ANCHOR_X;
        constexpr double p0y = ANCHOR_Y;

        // Smooth constant-arc-length cantilever beam from fixed fluffy tip P0 to handle.
        // Because the handle continues at the exact ending tangent angle theta(1),
        // a kink or sharp elbow is mathematically impossible in ANY direction!
        //
        // Neutral rest: straighter sleek diagonal (~64 deg down-right) with a subtle gentle bow.
        // Moving left  (bx < 0): arches smoothly LEFT  '(' with tip/belly curving leftward.
        // Moving right (bx > 0): arches smoothly RIGHT ')' with tip/belly curving rightward.
        // Moving up    (by < 0): tilts/bows smoothly upward; moving down (by > 0): bows downward.
        constexpr double wireLen   = 9.6;
        constexpr double handleLen = 4.35;
        constexpr int    NSEG      = 24;

        // Base angle (radians, 0=+X right, PI/2=+Y down)
        const double baseTheta = 64.0 * DEG;
        // Total smooth curvature along the wire (positive = curves clockwise/leftward-belly '(',
        // negative = curves counter-clockwise/rightward-belly ')').
        // Wait: in screen coords (+X right, +Y down):
        //   increasing theta rotates from +X toward +Y toward -X (clockwise = bends LEFT/DOWN).
        //   decreasing theta rotates from +Y toward +X (counter-clockwise = bends RIGHT/UP).
        // Start angle shifts opposite to curvature so the tip aims smoothly into the bend,
        // and the wire sweeps one clean, monotonic C-arc into the trailing handle!
        const double sway = std::clamp(bx * 0.85 - by * 0.35, -1.1, 1.1);
        const double tilt = std::clamp(by * 0.28 + bx * 0.12, -0.45, 0.45);

        // When moving LEFT  (bx=-1 => sway=-0.85): starts steeply down-left (thetaStart larger),
        // curves smoothly counter-clockwise -> belly bulges LEFT '(' cleanly!
        // When moving RIGHT (bx=+1 => sway=+0.85): starts flatter right (thetaStart smaller),
        // curves smoothly clockwise -> belly bulges RIGHT ')' cleanly!
        const double thetaStart = baseTheta - sway * 0.56 + tilt * 0.35;
        const double totalBend  = 0.14 + sway * 0.88 + tilt * 0.25; // subtle +8 deg rest bow, smooth +/-50 deg flex

        double ptsX[NSEG + 1], ptsY[NSEG + 1];
        ptsX[0] = p0x;
        ptsY[0] = p0y;
        const double ds = wireLen / NSEG;
        double curTheta = thetaStart;
        for (int i = 0; i < NSEG; ++i) {
            double uMid = (static_cast<double>(i) + 0.5) / NSEG;
            // Smooth cantilever curvature profile (concentrated gracefully in the flexible wire section)
            double th = thetaStart + totalBend * std::pow(uMid, 1.15);
            ptsX[i + 1] = ptsX[i] + std::cos(th) * ds;
            ptsY[i + 1] = ptsY[i] + std::sin(th) * ds;
            curTheta = th;
        }

        // Rigid cylindrical handle continues along the exact ending wire angle (100% seamless!)
        const double endTheta = thetaStart + totalBend;
        const double ux = std::cos(endTheta);
        const double uy = std::sin(endTheta);
        const double nx = -uy, ny = ux;
        const double h0x = ptsX[NSEG], h0y = ptsY[NSEG];
        const double h1x = h0x + ux * handleLen;
        const double h1y = h0y + uy * handleLen;
        (void)curTheta;

        auto traceIdxRange = [&](int i0, int i1) {
            c.beginPath();
            for (int i = i0; i <= i1; ++i) {
                if (i == i0) c.moveTo(ptsX[i], ptsY[i]);
                else c.lineTo(ptsX[i], ptsY[i]);
            }
        };

        auto traceSleeve = [&]() { traceIdxRange(3, 8); };
        auto traceWire   = [&]() { traceIdxRange(7, NSEG); };
        auto traceHandle = [&]() {
            c.beginPath();
            c.moveTo(h0x, h0y);
            c.lineTo(h1x, h1y);
        };

        // Prominent scalloped plush pom silhouette anchored at (p0x, p0y)
        struct Puff { double dx, dy, r; };
        static constexpr std::array<Puff, 8> puffs = {{
            { 0.00,  0.00, 1.48},
            {-1.12, -1.02, 0.72}, // leading upper-left fluff tip (hotspot!)
            {-0.18, -1.32, 0.74},
            { 0.88, -0.96, 0.72},
            { 1.18,  0.02, 0.66},
            {-1.25,  0.08, 0.72},
            {-0.76,  0.98, 0.68},
            { 0.35,  0.96, 0.62},
        }};

        auto fillFluff = [&](double expand) {
            c.beginPath();
            for (const auto& pf : puffs) {
                double r = pf.r + expand;
                c.moveTo(p0x + pf.dx + r, p0y + pf.dy);
                c.arc(p0x + pf.dx, p0y + pf.dy, r, 0.0, TAU);
            }
            c.fill();
        };

        // 1. Soft subtle drop shadow
        c.save();
        c.translate(0.45, 0.65);
        c.setFillStyle(RGBA{0, 0, 0, 36});
        c.setStrokeStyle(RGBA{0, 0, 0, 36});
        fillFluff(0.95);
        c.setLineWidth(2.65); traceSleeve(); c.stroke();
        c.setLineWidth(1.90); traceWire();   c.stroke();
        c.setLineWidth(3.55); traceHandle(); c.stroke();
        c.restore();

        // 2. Warm off-white sticker outline (#F6F6F3 — matches CatRig & YarnBall!)
        const RGBA sticker = RGBA::fromHex(0xF6F6F3);
        c.setFillStyle(sticker);
        c.setStrokeStyle(sticker);
        fillFluff(0.88);
        c.setLineWidth(2.55); traceSleeve(); c.stroke();
        c.setLineWidth(1.80); traceWire();   c.stroke();
        c.setLineWidth(3.40); traceHandle(); c.stroke();

        // 3. Slender flexible green steel wire
        c.setStrokeStyle(RGBA::fromHex(0x1AA245));
        c.setLineWidth(0.72);
        traceWire();
        c.stroke();

        // 4. Short upper green sleeve
        c.setStrokeStyle(RGBA::fromHex(0x169A40));
        c.setLineWidth(1.38);
        traceSleeve();
        c.stroke();

        c.setStrokeStyle(RGBA::fromHex(0x47CE6D, 185));
        c.setLineWidth(0.36);
        c.beginPath();
        for (int i = 3; i <= 8; ++i) {
            double x = ptsX[i] + 0.22, y = ptsY[i] - 0.18;
            if (i == 3) c.moveTo(x, y);
            else c.lineTo(x, y);
        }
        c.stroke();

        // 5. Plush pale-green fluffy pom tip
        c.setFillStyle(RGBA::fromHex(0x6CC744));
        fillFluff(0.0);

        c.setFillStyle(RGBA::fromHex(0xA4E660));
        c.beginPath();
        for (const auto& pf : puffs) {
            double r = pf.r * 0.86;
            double px = p0x + pf.dx - 0.16;
            double py = p0y + pf.dy - 0.18;
            c.moveTo(px + r, py);
            c.arc(px, py, r, 0.0, TAU);
        }
        c.fill();

        c.setFillStyle(RGBA::fromHex(0xD8FA9E));
        c.beginPath();
        c.arc(p0x - 0.52, p0y - 0.58, 0.72, 0.0, TAU);
        c.moveTo(p0x + 0.45 + 0.42, p0y - 0.52);
        c.arc(p0x + 0.45, p0y - 0.52, 0.42, 0.0, TAU);
        c.fill();

        c.setStrokeStyle(RGBA::fromHex(0x4EA634, 190));
        c.setLineWidth(0.34);
        c.beginPath();
        c.moveTo(p0x + 0.35, p0y + 0.95); c.lineTo(p0x + 0.85, p0y + 0.55);
        c.moveTo(p0x - 0.45, p0y + 0.55); c.lineTo(p0x - 0.15, p0y + 0.15);
        c.moveTo(p0x + 0.20, p0y - 0.15); c.lineTo(p0x + 0.65, p0y - 0.45);
        c.stroke();

        // 6. Ribbed green cylindrical handle
        c.setStrokeStyle(RGBA::fromHex(0x189E43));
        c.setLineWidth(2.15);
        traceHandle();
        c.stroke();

        c.setStrokeStyle(RGBA::fromHex(0x0E6F2D, 195));
        c.setLineWidth(0.46);
        c.beginPath();
        c.moveTo(h0x - nx * 0.72 + ux * 0.12, h0y - ny * 0.72 + uy * 0.12);
        c.lineTo(h1x - nx * 0.72 - ux * 0.12, h1y - ny * 0.72 - uy * 0.12);
        c.stroke();

        c.setStrokeStyle(RGBA::fromHex(0x4AD16F, 195));
        c.setLineWidth(0.42);
        c.beginPath();
        c.moveTo(h0x + nx * 0.46 + ux * 0.18, h0y + ny * 0.46 + uy * 0.18);
        c.lineTo(h1x + nx * 0.46 - ux * 0.18, h1y + ny * 0.46 - uy * 0.18);
        c.stroke();

        c.setStrokeStyle(RGBA::fromHex(0x0C6228, 210));
        c.setLineWidth(0.32);
        static constexpr double ribTs[6] = {0.07, 0.18, 0.29, 0.73, 0.84, 0.95};
        c.beginPath();
        for (double rt : ribTs) {
            double rx = h0x + ux * (handleLen * rt);
            double ry = h0y + uy * (handleLen * rt);
            c.moveTo(rx - nx * 0.88, ry - ny * 0.88);
            c.lineTo(rx + nx * 0.88, ry + ny * 0.88);
        }
        c.stroke();

        c.restore();
    }

    // Compact glowing red laser dot (center hotspot at 16,16; ~9.5 DIP halo so tab close buttons stay unobstructed)
    static void drawLaserDot(Canvas2D& c, double ox, double oy, double unitScale) {
        c.save();
        c.translate(ox, oy);
        c.scale(unitScale, unitScale);
        constexpr double cx = 16.0, cy = 16.0;

        // Soft outer laser glow
        c.setFillStyle(RGBA{255, 36, 36, 42});
        c.beginPath(); c.arc(cx, cy, 6.2, 0.0, TAU); c.fill();

        c.setFillStyle(RGBA{255, 28, 28, 92});
        c.beginPath(); c.arc(cx, cy, 4.4, 0.0, TAU); c.fill();

        // Crisp subtle warm-white sticker ring so the dot pops on dark red/black backgrounds too
        c.setFillStyle(RGBA::fromHex(0xFFF5F5, 220));
        c.beginPath(); c.arc(cx, cy, 3.25, 0.0, TAU); c.fill();

        // Vivid laser core
        c.setFillStyle(RGBA::fromHex(0xFF1F2A));
        c.beginPath(); c.arc(cx, cy, 2.55, 0.0, TAU); c.fill();

        // Tiny hot specular pinpoint
        c.setFillStyle(RGBA::fromHex(0xFFD9DB));
        c.beginPath(); c.arc(cx - 0.65, cy - 0.65, 0.92, 0.0, TAU); c.fill();

        c.restore();
    }

    // Flat-sticker directional window resize / move cursor (kind: 0=NWSE, 1=NESW, 2=WE, 3=NS, 4=ALL).
    // Hotspot is pixel-locked at exact center (16, 16) so 1px window borders are effortless to grab!
    static void drawResizeArrow(Canvas2D& c, double ox, double oy, double unitScale, int kind, bool laserRed) {
        c.save();
        c.translate(ox, oy);
        c.scale(unitScale, unitScale);
        c.translate(16.0, 16.0);

        auto traceBiArrow = [&](double angleRad, double halfLen, double headLen, double headW) {
            double ca = std::cos(angleRad), sa = std::sin(angleRad);
            auto pt = [&](double lx, double ly) -> std::pair<double, double> {
                return {lx * ca - ly * sa, lx * sa + ly * ca};
            };
            // Shaft
            auto [s0x, s0y] = pt(-(halfLen - headLen * 0.65), 0.0);
            auto [s1x, s1y] = pt(+(halfLen - headLen * 0.65), 0.0);
            c.beginPath();
            c.moveTo(s0x, s0y);
            c.lineTo(s1x, s1y);
            c.stroke();

            // Both arrowheads
            for (double sgn : {-1.0, 1.0}) {
                auto [tx, ty] = pt(sgn * halfLen, 0.0);
                auto [b1x, b1y] = pt(sgn * (halfLen - headLen), -headW);
                auto [b2x, b2y] = pt(sgn * (halfLen - headLen), +headW);
                c.beginPath();
                c.moveTo(tx, ty);
                c.lineTo(b1x, b1y);
                c.lineTo(b2x, b2y);
                c.closePath();
                c.fill();
                c.stroke();
            }
        };

        auto paintShape = [&](double shaftW, double outlineExtra) {
            c.setLineWidth(shaftW);
            if (kind == 4) {
                traceBiArrow(0.0, 9.2 + outlineExtra * 0.35, 3.6, 2.7 + outlineExtra * 0.25);
                traceBiArrow(PI * 0.5, 9.2 + outlineExtra * 0.35, 3.6, 2.7 + outlineExtra * 0.25);
            } else {
                double ang = (kind == 0) ? (45.0 * DEG)
                           : (kind == 1) ? (-45.0 * DEG)
                           : (kind == 2) ? 0.0
                                         : (90.0 * DEG);
                traceBiArrow(ang, 9.4 + outlineExtra * 0.35, 4.1, 3.1 + outlineExtra * 0.25);
            }
        };

        // 1. Subtle drop shadow
        c.save();
        c.translate(0.45, 0.65);
        c.setFillStyle(RGBA{0, 0, 0, 44});
        c.setStrokeStyle(RGBA{0, 0, 0, 44});
        paintShape(3.5, 1.3);
        c.restore();

        // 2. Warm off-white sticker outline (#F6F6F3 — matches cat & wand!)
        const RGBA sticker = RGBA::fromHex(0xF6F6F3);
        c.setFillStyle(sticker);
        c.setStrokeStyle(sticker);
        paintShape(3.3, 1.15);

        // 3. Vibrant fill matching active cursor theme (green wand or red laser dot)
        const RGBA mainCol = laserRed ? RGBA::fromHex(0xE82D35) : RGBA::fromHex(0x189E43);
        const RGBA hiCol   = laserRed ? RGBA::fromHex(0xFF8C90) : RGBA::fromHex(0x63DB85);
        c.setFillStyle(mainCol);
        c.setStrokeStyle(mainCol);
        paintShape(1.55, 0.0);

        // 4. Tiny center dot highlight so the exact border-grab point is unmistakable
        c.setFillStyle(hiCol);
        c.beginPath();
        c.arc(0.0, 0.0, 1.05, 0.0, TAU);
        c.fill();

        c.restore();
    }

    // Lazily cached hardware cursor bank so repeated bend states cost ZERO re-rasterization.
    // fullSync=true updates the 9 regular slots + 5 directional sticker resize slots;
    // fullSync=false updates only the 3 active slots for smooth wand sway.
    // Window resize slots are NEVER hidden (even when hiding the normal cursor during yarn dragging).
    static bool apply(bool hidden, CursorStyle style = CursorStyle::CatnipWand, int qx = 0, int qy = 0, bool fullSync = true) {
        captureOriginalCursors();
        if (style == CursorStyle::SystemNative) {
            return restore();
        }
        if (hidden) activeTextCursor_ = nullptr;
        int size = std::max(32, GetSystemMetrics(SM_CXCURSOR));
        if (style == CursorStyle::LegacyPack) {
            if (applyLegacyPack(hidden, size)) return true;
            // Missing/corrupt cursor assets must not leave the desktop without
            // a cursor: fall back to the native green wand pack.
            style = CursorStyle::CatnipWand;
        }
        if (size != cache().size) {
            cleanupCache();
            cache().size = size;
        }

        HICON tmpl = nullptr;
        if (hidden) {
            if (!cache().hiddenTmpl) {
                cache().hiddenTmpl = createWandTemplate(size, true, 0.0, 0.0);
            }
            tmpl = cache().hiddenTmpl;
        } else if (style == CursorStyle::LaserDot) {
            if (!cache().laserTmpl) {
                cache().laserTmpl = createLaserTemplate(size);
            }
            tmpl = cache().laserTmpl;
        } else {
            if (style == CursorStyle::CatnipWandStatic) {
                qx = 0;
                qy = 0;
            }
            qx = std::clamp(qx, -QX_HALF, QX_HALF);
            qy = std::clamp(qy, -QY_HALF, QY_HALF);
            int idx = (qy + QY_HALF) * QX_CNT + (qx + QX_HALF);
            if (!cache().bendTmpl[idx]) {
                double bx = static_cast<double>(qx) / QX_HALF;
                double by = static_cast<double>(qy) / QY_HALF;
                cache().bendTmpl[idx] = createWandTemplate(size, false, bx, by);
            }
            tmpl = cache().bendTmpl[idx];
        }
        if (!tmpl) return false;

        auto replaceIds = [&](HICON icon, const DWORD* ids, size_t count) {
            bool ok = true;
            for (size_t i = 0; i < count; ++i) {
                HICON copy = CopyIcon(icon);
                if (copy && !hidden && ids[i] == 32513) activeTextCursor_ = static_cast<HCURSOR>(copy);
                if (!copy || !SetSystemCursor(static_cast<HCURSOR>(copy), ids[i])) {
                    if (copy) DestroyIcon(copy);
                    ok = false;
                    break;
                }
            }
            return ok;
        };

        bool ok = true;
        if (fullSync || hidden || style == CursorStyle::CatnipWandStatic || style == CursorStyle::LaserDot) {
            ok = replaceIds(tmpl, NORMAL_CURSOR_IDS.data(), NORMAL_CURSOR_IDS.size());
            // Sync the 5 directional resize arrows on full sync (skip while hidden so resize arrows remain visible)
            if (ok && !hidden) {
                int theme = (style == CursorStyle::LaserDot) ? 1 : 0;
                for (int k = 0; k < 5; ++k) {
                    if (!cache().resizeTmpl[theme][k]) {
                        cache().resizeTmpl[theme][k] = createResizeTemplate(size, k, theme == 1);
                    }
                    HICON rt = cache().resizeTmpl[theme][k];
                    if (rt) {
                        HICON copy = CopyIcon(rt);
                        if (!copy || !SetSystemCursor(static_cast<HCURSOR>(copy), RESIZE_CURSOR_IDS[k])) {
                            if (copy) DestroyIcon(copy);
                        }
                    }
                }
            }
        } else {
            ok = replaceIds(tmpl, BEND_CURSOR_IDS.data(), BEND_CURSOR_IDS.size());
        }
        return ok;
    }

    // The 1.5.4.4 pointer pack is produced by the original GDI+ cursor code and
    // shipped as .cur/.ani assets next to the executable. Prefer an animated
    // Wait/AppStarting cursor and fall back to the static first frame.
    static bool applyLegacyPack(bool hidden, int size) {
        struct LegacyDef { const wchar_t* name; DWORD id; bool animated; };
        static const LegacyDef defs[] = {
            {L"Default",     32512, false}, {L"IBeam",    32513, false},
            {L"Wait",        32514, true},  {L"Cross",    32515, false},
            {L"Up",          32516, false}, {L"SizeNWSE", 32642, false},
            {L"SizeNESW",    32643, false}, {L"SizeWE",   32644, false},
            {L"SizeNS",      32645, false}, {L"SizeAll",  32646, false},
            {L"No",          32648, false}, {L"Hand",     32649, false},
            {L"AppStarting", 32650, true},  {L"Help",     32651, false}
        };

        if (hidden) {
            // Old app drew a fully transparent cursor for all 14 slots during
            // yarn dragging. Creating the empty HICON here avoids depending on
            // any file for the hidden state.
            HICON blank = createBitmapCursor(size, true, 16.0, 16.0, [](Canvas2D&, double) {});
            if (!blank) return false;
            activeTextCursor_ = nullptr;
            bool ok = true;
            for (const auto& d : defs) {
                HICON copy = static_cast<HICON>(CopyIcon(blank));
                if (!copy || !SetSystemCursor(static_cast<HCURSOR>(copy), d.id)) {
                    if (copy) DestroyIcon(copy);
                    ok = false;
                    break;
                }
            }
            DestroyIcon(blank);
            return ok;
        }

        wchar_t modulePath[32768]{};
        DWORD moduleLen = GetModuleFileNameW(nullptr, modulePath, static_cast<DWORD>(std::size(modulePath)));
        if (moduleLen == 0 || moduleLen >= std::size(modulePath)) return false;
        std::wstring exePath(modulePath, moduleLen);
        size_t slash = exePath.find_last_of(L"\\/");
        if (slash == std::wstring::npos) return false;
        std::wstring dir = exePath.substr(0, slash) + L"\\cursors";

        static const int sizes[] = {32, 40, 48, 56, 64, 72, 80, 96};
        int assetSize = sizes[0];
        int bestDiff = std::abs(size - assetSize);
        for (int candidate : sizes) {
            int diff = std::abs(size - candidate);
            if (diff < bestDiff) { bestDiff = diff; assetSize = candidate; }
        }

        auto loadAndSet = [&](const std::wstring& path, DWORD id) {
            HCURSOR h = LoadCursorFromFileW(path.c_str());
            if (!h) return false;
            if (!SetSystemCursor(h, id)) {
                DestroyCursor(h);
                return false;
            }
            if (id == 32513) activeTextCursor_ = h;
            return true;
        };

        for (const auto& d : defs) {
            std::wstring tail = std::to_wstring(assetSize);
            if (d.animated) {
                std::wstring ani = dir + L"\\" +
                    (d.id == 32514 ? L"wait-" : L"working-") + tail + L".ani";
                if (loadAndSet(ani, d.id)) continue;
            }
            std::wstring cur = dir + L"\\" + d.name + L"-" + tail + L".cur";
            if (!loadAndSet(cur, d.id)) return false;
        }
        return true;
    }

    static void cleanupCache() {
        auto& ca = cache();
        if (ca.hiddenTmpl) { DestroyIcon(ca.hiddenTmpl); ca.hiddenTmpl = nullptr; }
        if (ca.laserTmpl)  { DestroyIcon(ca.laserTmpl);  ca.laserTmpl  = nullptr; }
        for (auto& h : ca.bendTmpl) {
            if (h) { DestroyIcon(h); h = nullptr; }
        }
        for (auto& row : ca.resizeTmpl) {
            for (auto& h : row) {
                if (h) { DestroyIcon(h); h = nullptr; }
            }
        }
        ca.size = 0;
    }

private:
    struct SavedCursors {
        bool captured = false;
        std::array<HICON, 14> icons{};
    };

    static inline HCURSOR activeTextCursor_ = nullptr;

    static SavedCursors& savedCursors() {
        static SavedCursors saved;
        return saved;
    }

    static void captureOriginalCursors() {
        auto& saved = savedCursors();
        if (saved.captured) return;
        static const DWORD ids[14] = {
            32512, 32513, 32514, 32515, 32516, 32642, 32643,
            32644, 32645, 32646, 32648, 32649, 32650, 32651
        };
        for (size_t i = 0; i < saved.icons.size(); ++i) {
            HCURSOR source = LoadCursorW(nullptr, MAKEINTRESOURCEW(static_cast<WORD>(ids[i])));
            if (source) saved.icons[i] = static_cast<HICON>(CopyIcon(source));
        }
        saved.captured = true;
    }

    static bool restoreFromSavedScheme() {
        struct CursorName { DWORD id; const wchar_t* name; };
        static const CursorName defs[14] = {
            {32512, L"Arrow"}, {32513, L"IBeam"}, {32514, L"Wait"}, {32515, L"Crosshair"},
            {32516, L"UpArrow"}, {32642, L"SizeNWSE"}, {32643, L"SizeNESW"}, {32644, L"SizeWE"},
            {32645, L"SizeNS"}, {32646, L"SizeAll"}, {32648, L"No"}, {32649, L"Hand"},
            {32650, L"AppStarting"}, {32651, L"Help"}
        };
        const auto& saved = savedCursors();
        HKEY key = nullptr;
        RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\Cursors", 0, KEY_QUERY_VALUE, &key);
        bool all = true;
        for (const auto& d : defs) {
            bool restored = false;
            wchar_t raw[2048]{};
            if (key) {
                DWORD bytes = static_cast<DWORD>((std::size(raw) - 2) * sizeof(wchar_t));
                DWORD type = 0;
                if (RegQueryValueExW(key, d.name, nullptr, &type,
                                     reinterpret_cast<BYTE*>(raw), &bytes) == ERROR_SUCCESS &&
                    (type == REG_SZ || type == REG_EXPAND_SZ) && raw[0] != L'\0') {
                    raw[std::size(raw) - 2] = L'\0';
                    wchar_t expanded[4096]{};
                    DWORD n = ExpandEnvironmentStringsW(raw, expanded,
                                                        static_cast<DWORD>(std::size(expanded)));
                    const wchar_t* path = (n > 0 && n < std::size(expanded)) ? expanded : raw;
                    std::wstring file(path);
                    if (file.size() >= 2 && file.front() == L'"' && file.back() == L'"')
                        file = file.substr(1, file.size() - 2);
                    HCURSOR h = LoadCursorFromFileW(file.c_str());
                    if (h) {
                        if (SetSystemCursor(h, d.id)) restored = true;
                        else DestroyCursor(h);
                    }
                }
            }
            if (!restored && saved.captured) {
                // Saved originals use the same fixed ID order as defs.
                switch (d.id) {
                    case 32512: restored = restoreSavedIndex(0, d.id); break;
                    case 32513: restored = restoreSavedIndex(1, d.id); break;
                    case 32514: restored = restoreSavedIndex(2, d.id); break;
                    case 32515: restored = restoreSavedIndex(3, d.id); break;
                    case 32516: restored = restoreSavedIndex(4, d.id); break;
                    case 32642: restored = restoreSavedIndex(5, d.id); break;
                    case 32643: restored = restoreSavedIndex(6, d.id); break;
                    case 32644: restored = restoreSavedIndex(7, d.id); break;
                    case 32645: restored = restoreSavedIndex(8, d.id); break;
                    case 32646: restored = restoreSavedIndex(9, d.id); break;
                    case 32648: restored = restoreSavedIndex(10, d.id); break;
                    case 32649: restored = restoreSavedIndex(11, d.id); break;
                    case 32650: restored = restoreSavedIndex(12, d.id); break;
                    case 32651: restored = restoreSavedIndex(13, d.id); break;
                    default: break;
                }
            }
            if (!restored) all = false;
        }
        if (key) RegCloseKey(key);
        return all;
    }

    static bool restoreSavedIndex(size_t index, DWORD id) {
        auto& saved = savedCursors();
        if (index >= saved.icons.size() || !saved.icons[index]) return false;
        HICON copy = static_cast<HICON>(CopyIcon(saved.icons[index]));
        if (!copy) return false;
        if (SetSystemCursor(static_cast<HCURSOR>(copy), id)) return true;
        DestroyIcon(copy);
        return false;
    }

    struct CursorBank {
        int size = 0;
        HICON hiddenTmpl = nullptr;
        HICON laserTmpl = nullptr;
        std::array<HICON, QX_CNT * QY_CNT> bendTmpl{};
        std::array<std::array<HICON, 5>, 2> resizeTmpl{}; // [0=green wand, 1=red laser][NWSE,NESW,WE,NS,ALL]
    };

    static CursorBank& cache() {
        static CursorBank bank;
        return bank;
    }

    template <typename DrawFn>
    static HICON createBitmapCursor(int size, bool hidden, double hotXNorm, double hotYNorm, DrawFn&& drawFn) {
        double unitScale = static_cast<double>(size) / 32.0;

        BITMAPV5HEADER bi{};
        bi.bV5Size = sizeof(BITMAPV5HEADER);
        bi.bV5Width = size;
        bi.bV5Height = -size;
        bi.bV5Planes = 1;
        bi.bV5BitCount = 32;
        bi.bV5Compression = BI_BITFIELDS;
        bi.bV5RedMask   = 0x00FF0000;
        bi.bV5GreenMask = 0x0000FF00;
        bi.bV5BlueMask  = 0x000000FF;
        bi.bV5AlphaMask = 0xFF000000;

        void* bits = nullptr;
        HDC hdc = GetDC(nullptr);
        HBITMAP hColor = CreateDIBSection(hdc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
        ReleaseDC(nullptr, hdc);
        if (!hColor || !bits) {
            if (hColor) DeleteObject(hColor);
            return nullptr;
        }

        std::memset(bits, 0, static_cast<size_t>(size) * size * 4);
        if (!hidden) {
            Canvas2D canvas;
            canvas.resize(size, size, static_cast<uint32_t*>(bits));
            drawFn(canvas, unitScale);

            // Convert premultiplied BGRA to straight BGRA expected by Windows cursor alpha channel
            auto* px = static_cast<uint32_t*>(bits);
            for (int i = 0; i < size * size; ++i) {
                uint32_t p = px[i];
                uint32_t a = (p >> 24) & 0xFFu;
                if (a > 0 && a < 255) {
                    uint32_t r = std::min(255u, (((p >> 16) & 0xFFu) * 255u + a / 2) / a);
                    uint32_t g = std::min(255u, (((p >> 8) & 0xFFu) * 255u + a / 2) / a);
                    uint32_t b = std::min(255u, ((p & 0xFFu) * 255u + a / 2) / a);
                    px[i] = (a << 24) | (r << 16) | (g << 8) | b;
                }
            }
        }

        int maskStride = ((size + 15) / 16) * 2;
        std::vector<uint8_t> maskBits(static_cast<size_t>(maskStride) * size, hidden ? 0xFF : 0x00);
        HBITMAP hMask = CreateBitmap(size, size, 1, 1, maskBits.data());
        if (!hMask) {
            DeleteObject(hColor);
            return nullptr;
        }

        DWORD hotX = static_cast<DWORD>(std::clamp(static_cast<int>(std::lround(hotXNorm * unitScale)), 0, size - 1));
        DWORD hotY = static_cast<DWORD>(std::clamp(static_cast<int>(std::lround(hotYNorm * unitScale)), 0, size - 1));
        ICONINFO info{};
        info.fIcon = FALSE;
        info.xHotspot = hotX;
        info.yHotspot = hotY;
        info.hbmMask = hMask;
        info.hbmColor = hColor;

        HICON tmpl = CreateIconIndirect(&info);
        DeleteObject(hMask);
        DeleteObject(hColor);
        return tmpl;
    }

    static HICON createWandTemplate(int size, bool hidden, double bx, double by) {
        return createBitmapCursor(size, hidden, HOT_X, HOT_Y, [&](Canvas2D& c, double sc) {
            drawCatnipWand(c, 0.0, 0.0, sc, bx, by);
        });
    }

    static HICON createLaserTemplate(int size) {
        return createBitmapCursor(size, false, 16.0, 16.0, [&](Canvas2D& c, double sc) {
            drawLaserDot(c, 0.0, 0.0, sc);
        });
    }

    static HICON createResizeTemplate(int size, int kind, bool laserRed) {
        return createBitmapCursor(size, false, 16.0, 16.0, [&](Canvas2D& c, double sc) {
            drawResizeArrow(c, 0.0, 0.0, sc, kind, laserRed);
        });
    }
};

} // namespace cat
