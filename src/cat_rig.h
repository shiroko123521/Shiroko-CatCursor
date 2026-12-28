#pragma once

#include "canvas2d.h"
#include "cat_pose.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace cat {

enum class CatCoat {
    Black = 0,
    Orange = 1,
    Calico = 2,
    Jianzhou = 3,
    Ragdoll = 4,
    Tabby = 5,
    Siamese = 6,
    Abyssinian = 7,
    Wolf = 8,
    LuoXiaohei = 9,
    Cow = 10
};

// Exact port of CatRig from Resources/cat.js (3D IK + metaball SDF + marching squares
// + shadow + orange tabby stripes + face decals + rim highlights + all FX).
// Uses persistent scratch buffers so steady-state frame rendering does ZERO heap allocations.
class CatRig {
public:
    static constexpr double ELEV = 22.0 * DEG;
    static constexpr double SE = 0.3746065934159120; // sin(22 deg)
    static constexpr double CE = 0.9271838545667874; // cos(22 deg)

    struct DrawOpts {
        double x = 0;
        double y = 0;
        double scale = 1.0;
        CatCoat coat = CatCoat::Black;
        bool customColors = false;
        RGBA customFur{244, 162, 75, 255};
        RGBA customPattern{196, 94, 26, 255};
        RGBA customEye{74, 31, 6, 255};
        RGBA customPupil{43, 22, 8, 255};
        RGBA customAccent{88, 52, 39, 255};
        double customPupilScale = 0.55;
        int customPatternStyle = 1; // 0 solid, 1 tabby stripes, 2 cow patches, 3 calico patches
        bool hasView = false;
        double view[4] = {0, 0, 0, 0};
        bool shadow = true;
        bool outline = true;
        bool rim = true;
        bool fx = true;
    };

    CatRig() {
        for (int i = 0; i < L_ANG; ++i) {
            cosTbl_[i] = std::cos(static_cast<double>(i) / L_ANG * TAU);
            sinTbl_[i] = std::sin(static_cast<double>(i) / L_ANG * TAU);
            cosTblF_[i] = static_cast<float>(cosTbl_[i]);
            sinTblF_[i] = static_cast<float>(sinTbl_[i]);
        }
    }

    void draw(Canvas2D& ctx, const CatPose& Q, const DrawOpts& opts) {
        const CoatPalette& basePal = (opts.coat == CatCoat::Orange) ? ORANGE_PAL
                               : (opts.coat == CatCoat::Calico) ? CALICO_PAL
                               : (opts.coat == CatCoat::Jianzhou) ? JIANZHOU_PAL
                               : (opts.coat == CatCoat::Ragdoll) ? RAGDOLL_PAL
                               : (opts.coat == CatCoat::Tabby) ? TABBY_PAL
                               : (opts.coat == CatCoat::Siamese) ? SIAMESE_PAL
                               : (opts.coat == CatCoat::Abyssinian) ? ABYSSINIAN_PAL
                               : (opts.coat == CatCoat::Wolf) ? WOLF_PAL
                               : (opts.coat == CatCoat::LuoXiaohei) ? LUOXIAOHEI_PAL
                               : (opts.coat == CatCoat::Cow) ? COW_PAL
                                                                : BLACK_PAL;
        CoatPalette customPal{};
        if (opts.customColors) {
            // Recolor a procedural template while keeping its full original
            // animated geometry, shading, face and outlines intact.
            customPal = ORANGE_PAL;
            customPal.fur = opts.customFur;
            customPal.rim = opts.customPattern;
            customPal.stripe = opts.customPattern;
            customPal.eye = opts.customEye;
            customPal.pupil = opts.customPupil;
            customPal.hasPupil = true;
            customPal.lid = opts.customPattern;
            customPal.custom = true;
            customPal.customAccent = opts.customAccent;
            customPal.customPupilScale = opts.customPupilScale;
            customPal.hasStripe = opts.customPatternStyle == 1;
        }
        const CoatPalette& pal = opts.customColors ? customPal : basePal;
        double J = opts.scale;
        double G = J * std::max(1.0, ctx.getTransformScale());
        bool hi = (G > 3.0);
        int angStep = hi ? 1 : 2;

        SolvedRig rig = solvePose(Q, opts.coat);
        buildEllipsoids(rig, Q, false);

        ctx.save();
        ctx.translate(opts.x, opts.y);
        ctx.scale(J, J);

        if (opts.shadow) drawShadow(ctx, Q, hi);
        if (opts.fx) drawFx(ctx, Q, rig, -1, false, nullptr);

        if (hi) buildEllipsoids(rig, Q, true);
        precomputeSupport(angStep);
        buildSDF(G, angStep, rig, Q);

        if (opts.outline) {
            ctx.setFillStyle(COL_STICKER);
            marchingSquares(xA_.data(), OUTLINE_ISO, 6, nullptr);
            traceContours(ctx);
            ctx.fill();
        }

        ctx.setFillStyle(pal.fur);
        marchingSquares(xA_.data(), 0.0, 1, nullptr);
        traceContours(ctx);
        ctx.fill();

        if (pal.hasStripe && opts.coat != CatCoat::Abyssinian) {
            ctx.save();
            ctx.clip();
            drawStripes(ctx, rig, Q, pal, hi);
            ctx.restore();
        } else if (opts.coat == CatCoat::Calico || opts.coat == CatCoat::Jianzhou) {
            ctx.save();
            ctx.clip();
            drawPatchedCoat(ctx, rig, pal, hi);
            ctx.restore();
        } else if (opts.coat == CatCoat::Ragdoll) {
            ctx.save();
            ctx.clip();
            drawRagdollCoat(ctx, rig, pal, hi);
            ctx.restore();
        } else if (opts.coat == CatCoat::Siamese) {
            ctx.save();
            ctx.clip();
            drawSiameseCoat(ctx, rig, pal, hi);
            ctx.restore();
        } else if (opts.coat == CatCoat::Abyssinian) {
            ctx.save();
            ctx.clip();
            drawAbyssinianCoat(ctx, rig, Q, pal, hi);
            ctx.restore();
        } else if (opts.coat == CatCoat::Wolf) {
            ctx.save();
            ctx.clip();
            drawWolfCoat(ctx, rig, pal, hi);
            ctx.restore();
        } else if (opts.coat == CatCoat::Cow) {
            ctx.save();
            ctx.clip();
            drawCowCoat(ctx, rig, pal, hi);
            ctx.restore();
        }

        drawFace(ctx, rig, Q, pal, G, hi);
        if (opts.rim) drawRim(ctx, G, rig, pal);

        if (opts.fx) {
            double localView[4];
            if (opts.hasView) {
                localView[0] = (opts.view[0] - opts.x) / J;
                localView[1] = (opts.view[1] - opts.y) / J;
                localView[2] = (opts.view[2] - opts.x) / J;
                localView[3] = (opts.view[3] - opts.y) / J;
            }
            drawFx(ctx, Q, rig, +1, opts.hasView, opts.hasView ? localView : nullptr);
        }

        ctx.restore();
    }

private:
    struct Vec3 {
        double x = 0, y = 0, z = 0;
    };

    struct Proj2 {
        double x = 0, y = 0, depth = 0;
    };

    struct CoatPalette {
        RGBA fur, rim, eye, lid, mouth, stripe;
        bool hasPupil;
        RGBA pupil;
        bool hasStripe;
        uint8_t spin0[3], spin1[3];
        RGBA nose;
        RGBA mouthLine;
        RGBA earInner;
        RGBA cheek;
        bool hasNose;
        bool hasInnerEar;
        bool hasCheek;
        bool luoStyle; // 罗小黑: huge round white-ring eyes, big lime inner ears
        bool cowStyle; // 奶牛猫: lime-green iris with slit pupils, feathered black-and-white coat
        bool custom;
        RGBA customAccent;
        double customPupilScale;
    };

    static constexpr RGBA COL_INK     = RGBA::fromHex(0x050505);
    static constexpr RGBA COL_STICKER = RGBA::fromHex(0xF6F6F3);
    static constexpr RGBA COL_RIM_BLK = RGBA::fromHex(0x414141);
    static constexpr RGBA COL_AMBER   = RGBA::fromHex(0xEAB73C);
    static constexpr RGBA COL_GREY    = RGBA::fromHex(0x8D8D8D);

    static constexpr CoatPalette BLACK_PAL = {
        RGBA::fromHex(0x050505), RGBA::fromHex(0x414141),
        RGBA::fromHex(0xEAB73C), RGBA::fromHex(0xEAB73C),
        RGBA::fromHex(0xA32A38), RGBA::fromHex(0x000000),
        false, RGBA::fromHex(0x000000), false,
        {255, 255, 255}, {62, 62, 62}
    };
    static constexpr CoatPalette ORANGE_PAL = {
        RGBA::fromHex(0xEE8E35), RGBA::fromHex(0xB4520F),
        RGBA::fromHex(0xFFF3D6), RGBA::fromHex(0x4A1F06),
        RGBA::fromHex(0x6B1420), RGBA::fromHex(0xC55F14),
        true, RGBA::fromHex(0x1D0D04), true,
        {255, 255, 255}, {190, 92, 20}
    };
    static constexpr CoatPalette CALICO_PAL = {
        RGBA::fromHex(0xEBE5D9), RGBA::fromHex(0xABA193),
        RGBA::fromHex(0xEAB73C), RGBA::fromHex(0x3B281C),
        RGBA::fromHex(0x7A1E2A), RGBA::fromHex(0xEE8E35),
        true, RGBA::fromHex(0x1D0D04), false,
        {255, 255, 255}, {140, 102, 68}
    };

    static constexpr CoatPalette JIANZHOU_PAL = {
        RGBA::fromHex(0xEBE5D9), RGBA::fromHex(0x9B8D7E),
        RGBA::fromHex(0xC9D97A), RGBA::fromHex(0x382A21),
        RGBA::fromHex(0x7A1E2A), RGBA::fromHex(0x4C3A2E),
        true, RGBA::fromHex(0x1D1612), false,
        {255, 255, 255}, {122, 100, 82}
    };
    static constexpr RGBA JIANZHOU_TABBY = RGBA::fromHex(0xA38B73);

    static constexpr CoatPalette RAGDOLL_PAL = {
        RGBA::fromHex(0xF6F2EB), RGBA::fromHex(0xCBBFB3),
        RGBA::fromHex(0x5DA5E2), RGBA::fromHex(0x2C2523),
        RGBA::fromHex(0xC9818D), RGBA::fromHex(0x000000),
        true, RGBA::fromHex(0x17191E), false,
        {255, 255, 255}, {96, 151, 194},
        RGBA::fromHex(0xF2A7B4), RGBA::fromHex(0x8B6E70),
        RGBA::fromHex(0xE8B1AC), RGBA::fromHex(0xF3B0B0),
        true, true, false
    };
    static constexpr CoatPalette TABBY_PAL = {
        RGBA::fromHex(0x8D7B6C), RGBA::fromHex(0x5E4E41),
        RGBA::fromHex(0xC5D05A), RGBA::fromHex(0x2B211B),
        RGBA::fromHex(0x4A3330), RGBA::fromHex(0x3A2D25),
        true, RGBA::fromHex(0x1D1714), true,
        {255, 255, 255}, {122, 106, 92},
        RGBA::fromHex(0xEDA6A6), RGBA::fromHex(0x3E2C25),
        RGBA::fromHex(0xF0AEA6), RGBA::fromHex(0xF3B0B0),
        true, true, false
    };
    static constexpr CoatPalette SIAMESE_PAL = {
        RGBA::fromHex(0xD9D2C9), RGBA::fromHex(0x746155),
        RGBA::fromHex(0x7CB8DE), RGBA::fromHex(0x2D211B),
        RGBA::fromHex(0x5A3D39), RGBA::fromHex(0x000000),
        true, RGBA::fromHex(0x120F0C), false,
        {255, 255, 255}, {86, 136, 173},
        RGBA::fromHex(0xF2A6B0), RGBA::fromHex(0x4A332D),
        RGBA::fromHex(0xE4B3A8), RGBA::fromHex(0xF3B0B0),
        true, true, true
    };

    static constexpr CoatPalette ABYSSINIAN_PAL = {
        RGBA::fromHex(0xC96F42), RGBA::fromHex(0x995A36),
        RGBA::fromHex(0xA7C956), RGBA::fromHex(0x38291D),
        RGBA::fromHex(0x6C2F2B), RGBA::fromHex(0x8B4A2D),
        true, RGBA::fromHex(0x1A1410), false,
        {255, 255, 255}, {176, 112, 67},
        RGBA::fromHex(0xE39B9F), RGBA::fromHex(0x5C392F),
        RGBA::fromHex(0xF2B1AA), RGBA::fromHex(0xE79B9B),
        true, true, true
    };
    static constexpr RGBA ABYSSINIAN_CREAM = RGBA::fromHex(0xF3D3A8);

    static constexpr CoatPalette WOLF_PAL = {
        RGBA::fromHex(0xB3B6B9), RGBA::fromHex(0x878C92),
        RGBA::fromHex(0x94CEF3), RGBA::fromHex(0x20272E),
        RGBA::fromHex(0x7C4547), RGBA::fromHex(0x000000),
        true, RGBA::fromHex(0x13171C), false,
        {255, 255, 255}, {116, 123, 130},
        RGBA::fromHex(0x1D2024), RGBA::fromHex(0x3F3B3C),
        RGBA::fromHex(0xF2ADB0), RGBA::fromHex(0xF2AFB4),
        true, true, true
    };
    static constexpr RGBA WOLF_WHITE = RGBA::fromHex(0xF5F2ED);
    static constexpr RGBA WOLF_SHADE = RGBA::fromHex(0x969BA0);

    // 罗小黑: solid black coat, oversized white-ringed eyes with black pupils,
    // lime-green inner ears and the signature cyan triangular mouth.
    static constexpr CoatPalette LUOXIAOHEI_PAL = {
        RGBA::fromHex(0x080808), RGBA::fromHex(0x383838),
        RGBA::fromHex(0xFFFFFF), RGBA::fromHex(0x050505),
        RGBA::fromHex(0x381A22), RGBA::fromHex(0x000000),
        true, RGBA::fromHex(0x050505), false,
        {255, 255, 255}, {48, 48, 48},
        RGBA::fromHex(0x4BBAC1), RGBA::fromHex(0x050505), // accent = cyan mouth
        RGBA::fromHex(0x9FD04B), RGBA::fromHex(0xF3A0AB),
        false, true, false, true
    };

    // 奶牛猫: milk-white tuxedo coat, charcoal cap + ears + saddle + tail,
    // lime-green iris with dark slit pupils, pink nose and pink inner ears.
    static constexpr CoatPalette COW_PAL = {
        RGBA::fromHex(0xF8F5EF), RGBA::fromHex(0xCFCAC2),
        RGBA::fromHex(0xC7DB4F), RGBA::fromHex(0x24241D),
        RGBA::fromHex(0x7A1E2A), RGBA::fromHex(0x1D1C1A),
        true, RGBA::fromHex(0x0C0D0B), false,
        {255, 255, 255}, {153, 170, 72},
        RGBA::fromHex(0xF2A1AA), RGBA::fromHex(0x1E1B1A),
        RGBA::fromHex(0xF3AEB5), RGBA::fromHex(0x000000),
        true, true, false, false, true
    };

    static constexpr RGBA RAGDOLL_POINT = RGBA::fromHex(0xBDB2A9);
    static constexpr RGBA RAGDOLL_POINT_DARK = RGBA::fromHex(0xAEA197);
    static constexpr RGBA SIAMESE_POINT = RGBA::fromHex(0x4A342C);
    static constexpr RGBA SIAMESE_POINT_DARK = RGBA::fromHex(0x392720);
    static constexpr RGBA SIAMESE_MASK = RGBA::fromHex(0x5A4037);
    static constexpr RGBA SIAMESE_BODY_SHADE = RGBA::fromHex(0xBFB4A8);
    static constexpr RGBA SIAMESE_LEG_MID = RGBA::fromHex(0x907D70);

    static constexpr double HEAD_SCALE = 0.8;
    static constexpr double HEAD_PULL = 0.85;
    static constexpr double SKULL[3] = {26.0, 20.0, 21.5};
    static constexpr double THIGH = 11.5, SHIN = 11.0, UPPER = 10.5, FORE = 10.5;
    static constexpr int TAIL_N = 12;
    static constexpr double TAIL_LEN = 52.0, TAIL_R0 = 4.5, TAIL_R1 = 1.7;
    static constexpr double OUTLINE_ISO = 3.1;
    static constexpr double EYE_AZ = 0.485, EYE_EL = 0.12, EYE_R = 5.6, EYE_W = 1.5;
    static constexpr double SPIN_EL = 0.99, SPIN_R = 7.4, SPOKE_L = 5.4, SPOKE_W = 3.5;
    static constexpr double EAR_MELT = 2.0;

    static constexpr int PART_BODY = 0;
    // 1..4 = legs FL, FR, BL, BR
    static constexpr int PART_TAIL = 5;
    static constexpr int PART_SKULL = 6;
    static constexpr int PART_EARL = 7;
    static constexpr int PART_EARR = 8;

    static constexpr int MAX_ELL = 150;
    static constexpr int L_ANG = 48;
    static constexpr double SDF_PAD = 7.0;
    static constexpr float SDF_INF = 30.0f;

    static inline double clamp(double o, double lo, double hi) { return o < lo ? lo : (o > hi ? hi : o); }
    static inline double smooth(double o, double lo, double hi) {
        double t = clamp((o - lo) / (hi - lo), 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
    }
    static inline double mix(double a, double b, double t) { return a + (b - a) * t; }
    static inline Vec3 add(Vec3 a, Vec3 b, double s = 1.0) { return {a.x + b.x * s, a.y + b.y * s, a.z + b.z * s}; }
    static inline Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    static inline double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    static inline double vlen(Vec3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
    static inline Vec3 nrm(Vec3 a, Vec3 fallback = {0, 0, 1}) {
        double l = vlen(a);
        return l > 1e-6 ? Vec3{a.x / l, a.y / l, a.z / l} : fallback;
    }
    static inline Vec3 lerpV(Vec3 a, Vec3 b, double t) { return {mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t)}; }
    static inline Vec3 cross(Vec3 a, Vec3 b) {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }
    static inline Vec3 bez(Vec3 a, Vec3 b, Vec3 c, double t) {
        double u = 1.0 - t, u2 = u * u, uv = 2.0 * u * t, t2 = t * t;
        return {a.x * u2 + b.x * uv + c.x * t2, a.y * u2 + b.y * uv + c.y * t2, a.z * u2 + b.z * uv + c.z * t2};
    }
    static inline Vec3 rotAxis(Vec3 v, Vec3 axis, double ang) {
        double c = std::cos(ang), s = std::sin(ang);
        double d = dot(v, axis) * (1.0 - c);
        Vec3 k = cross(axis, v);
        return {v.x * c + k.x * s + axis.x * d, v.y * c + k.y * s + axis.y * d, v.z * c + k.z * s + axis.z * d};
    }
    static inline Proj2 project(Vec3 o) {
        return {o.x, o.z * SE - o.y * CE, o.z * CE + o.y * SE};
    }

    struct RootFrame {
        double lift = 0, kx = 1, sq = 1, pivotY = 0;
        double ox = 0, oy = 0, oz = 0;
        double cy = 1, sy = 0, cp = 1, sp = 0, cr = 1, sr = 0;

        Vec3 rot(double p, double T, double R) const {
            double iA = p * cr - T * sr;
            double W = p * sr + T * cr;
            double b = W * cp - R * sp;
            double qA = W * sp + R * cp;
            return {iA * cy + qA * sy, b, -iA * sy + qA * cy};
        }
        Vec3 dir(Vec3 p) const { return rot(p.x, p.y, p.z); }
        Vec3 vec(Vec3 p) const { return rot(p.x * kx, p.y * sq, p.z * kx); }
        Vec3 pt(Vec3 p) const {
            Vec3 T = rot(p.x * kx, p.y * sq - pivotY, p.z * kx);
            return {T.x + ox, T.y + pivotY + oy + lift, T.z + oz};
        }
    };

    struct SolvedLeg {
        Vec3 hip, knee, paw, foot, toe, dir;
        double side = 1.0;
        bool front = false;
    };

    struct SolvedRig {
        bool jianzhou = false;
        RootFrame F;
        Vec3 root, pelvis, spine, chest, neck, head, mid, neckCtl, back;
        Vec3 hx, hy, hz;
        Vec3 earLTip, earRTip;
        SolvedLeg legs[4]; // FL, FR, BL, BR
        Vec3 tail[TAIL_N + 1];
        double up = 0, sl = 0;
        int chestAt = 0;

        Vec3 hp(double x, double y, double z) const {
            return {head.x + hx.x * x + hy.x * y + hz.x * z,
                    head.y + hx.y * x + hy.y * y + hz.y * z,
                    head.z + hx.z * x + hy.z * y + hz.z * z};
        }
        static double tailR(double i) {
            return mix(TAIL_R0, TAIL_R1, std::pow(i / TAIL_N, 0.9));
        }
    };

    struct EarSlice {
        double x, y, z, hw, th, a, b;
    };

    static EarSlice earSample(double side, const CatPose::Ear& ear, double y) {
        auto curve = [](double o, double Q, double p) {
            return Q * std::pow(1.0 - std::pow(1.0 - std::min(o / 34.0, 1.0), p), 0.86);
        };
        double fo = 1.0 + curve(y, 10.4, 1.9);
        double fi = 1.0 + curve(y, 12.5, 1.6);
        double th = 1.0 + curve(y, 9.5, 1.5);
        double J = smooth(-y, -34.0, -10.0);
        double G = 15.5 + (fo - fi) * 0.5;
        double X = 41.0 - y;
        double A = -2.5 + 0.06 * y;
        const double e = 15.0, a = 13.0, c = -2.0;
        double h = -ear.pitch * J;
        double p = -ear.splay * J;
        double T = G - e, R = X - a, iA = A - c;
        double W = R * std::cos(h) - iA * std::sin(h);
        iA = R * std::sin(h) + iA * std::cos(h);
        R = W;
        W = T * std::cos(p) - R * std::sin(p);
        R = T * std::sin(p) + R * std::cos(p);
        T = W;
        return {side * (e + T), a + R, c + iA, (fo + fi) * 0.5, th, h, side * p};
    }

    static std::pair<Vec3, Vec3> solveTwoBoneIK(Vec3 hip, Vec3 target, double l1, double l2, Vec3 bend) {
        Vec3 G = sub(target, hip);
        double X = vlen(G);
        double A = (l1 + l2) * 0.985;
        Vec3 paw = target;
        if (X > A) {
            double R = std::min(X / A, 1.7);
            l1 *= R; l2 *= R;
            if (X > A * 1.7) {
                paw = add(hip, G, A * 1.7 / X);
                G = sub(paw, hip);
                X = A * 1.7;
            }
        }
        Vec3 a = nrm(G, {0, -1, 0});
        double c = std::max(X, std::fabs(l1 - l2) + 0.5);
        Vec3 h = add(bend, a, -dot(bend, a));
        if (vlen(h) < 0.05) h = add({0, 1, 0}, a, -a.y);
        h = nrm(h, {0, 1, 0});
        double p = clamp((l1 * l1 - l2 * l2 + c * c) / (2.0 * c), -l1, l1);
        double T = std::sqrt(std::max(0.0, l1 * l1 - p * p));
        return {add(add(hip, a, p), h, T), paw};
    }

    SolvedRig solvePose(const CatPose& Q, CatCoat coat) const {
        SolvedRig res;
        res.jianzhou = (coat == CatCoat::Jianzhou);
        RootFrame y;
        y.sq = clamp(Q.root.squash, 0.4, 2.0);
        y.kx = 1.0 / std::sqrt(y.sq);
        y.pivotY = Q.root.pivotY;
        y.ox = Q.root.x; y.oy = Q.root.y; y.oz = Q.root.z;
        y.cy = std::cos(Q.root.yaw); y.sy = std::sin(Q.root.yaw);
        y.cp = std::cos(Q.root.pitch); y.sp = std::sin(Q.root.pitch);
        y.cr = std::cos(Q.root.roll); y.sr = std::sin(Q.root.roll);

        Vec3 F{Q.pelvis.x, Q.pelvis.y, Q.pelvis.z};
        Vec3 J{Q.chest.x, Q.chest.y, Q.chest.z};
        Vec3 G = sub(J, F);
        Vec3 X = nrm(G);
        double A = vlen(G);
        double e = smooth(X.y, 0.05, 0.85);
        Vec3 a = nrm({G.x, 0.0, std::max(G.z, -6.0) + 9.0 + 6.0 * e});
        Vec3 c{a.z, 0.0, -a.x};

        auto hipOff = [&](Vec3 base, double side, double sq, double Vq, double Mq, double roll) {
            double cs = std::cos(roll), sn = std::sin(roll);
            double cV = side * sq, UV = -Vq;
            double dV = cV * cs - UV * sn;
            double GV = cV * sn + UV * cs;
            return add(add({base.x, base.y + GV, base.z}, c, dV), a, Mq);
        };

        Vec3 p{-a.x * e, 1.0 - e, -a.z * e};
        p = nrm(add(p, X, -dot(p, X)), {0, 1, 0});
        double T = clamp(1.5 + (28.0 - A) * 0.35, -2.0, 7.0);
        Vec3 R = add(lerpV(F, J, 0.5), p, T);
        double iA = 8.0 - std::min(y.pt(F).y - Q.root.y, y.pt(J).y - Q.root.y);
        y.lift = std::max(0.0, iA);

        const auto& W = Q.head;
        double hb = std::cos(W.yaw), hqA = std::sin(W.yaw);
        double hi = std::cos(W.pitch), hI = std::sin(W.pitch);
        double hE = std::cos(W.roll), hS = std::sin(W.roll);
        auto headRot = [&](double x, double yy, double z) -> Vec3 {
            double Vq = x * hE - yy * hS;
            double Mq = x * hS + yy * hE;
            double Jq = Mq * hi - z * hI;
            double sV = Mq * hI + z * hi;
            return {Vq * hb + sV * hqA, Jq, -Vq * hqA + sV * hb};
        };
        Vec3 D = y.vec(headRot(HEAD_SCALE, 0, 0));
        Vec3 u = y.vec(headRot(0, HEAD_SCALE, 0));
        Vec3 k = y.vec(headRot(0, 0, HEAD_SCALE));
        Vec3 f = y.pt(lerpV(J, {W.x, W.y, W.z}, HEAD_PULL));
        double BA = std::sqrt((D.y * SKULL[0]) * (D.y * SKULL[0]) +
                              (u.y * SKULL[1]) * (u.y * SKULL[1]) +
                              (k.y * SKULL[2]) * (k.y * SKULL[2]));
        f.y += std::max(0.0, BA - (f.y - Q.root.y));

        res.F = y;
        res.root = {Q.root.x, Q.root.y, Q.root.z};
        res.pelvis = y.pt(F);
        res.chest = y.pt(J);
        res.spine = y.pt(lerpV(lerpV(F, J, 0.5), R, 0.5));
        res.mid = y.pt(R);
        Vec3 Dq = add(J, X, 6.0);
        res.neckCtl = y.pt(Dq);
        res.neck = lerpV(res.neckCtl, f, 0.45);
        res.head = f;
        res.hx = D; res.hy = u; res.hz = k;
        res.back = y.dir(p);
        res.up = e;
        res.sl = A;

        // Legs
        for (int idx = 0; idx < 4; ++idx) {
            bool isFront = idx < 2;
            double side = (idx % 2 == 0) ? 1.0 : -1.0;
            const auto& Vq = Q.leg(idx);
            Vec3 Mq = isFront
                ? hipOff(J, side, 8.6, 5.0 + 1.0 * e, 1.0 + 9.5 * e, Q.chest.roll)
                : hipOff(F, side, 9.2 + 2.0 * e, 5.0 - 4.0 * e, 2.5 * e, Q.pelvis.roll);
            double Jq = smooth(Vq.y, 4.0, 16.0);
            double sV = clamp(Vq.curl, 0.0, 1.0);
            Vec3 CV = nrm(add({0.1 * side, 0.0, 1.0}, a, 0.6));
            Vec3 cV{Vq.x, Vq.y + 4.6, Vq.z};
            Vec3 UV = nrm(sub(cV, Mq), {0, -1, 0});
            Vec3 dV = cross(UV, c);
            double GV = isFront ? -1.0 : 1.0;
            double uc = dot(UV, c);
            Vec3 FV = add(add({dV.x * GV, dV.y * GV, dV.z * GV},
                              isFront ? Vec3{0, 1, 0} : a, 0.7 * GV * uc * uc),
                          c, 0.28 * side);
            auto [knee, paw] = isFront
                ? solveTwoBoneIK(Mq, cV, UPPER, FORE, FV)
                : solveTwoBoneIK(Mq, cV, THIGH, SHIN, FV);
            Vec3 LV = nrm(add(nrm(sub(paw, knee), {0, -1, 0}), a, isFront ? 0.9 : 0.0));
            Vec3 fV = nrm(lerpV(CV, LV, Jq * 0.85), CV);
            fV = nrm(lerpV(fV, {0, -1, -0.25}, sV * 0.8), CV);
            Vec3 TV = add(paw, fV, 1.8);
            TV.y -= 0.2;
            res.legs[idx] = {y.pt(Mq), y.pt(knee), y.pt(paw), y.pt(TV), y.pt(add(TV, fV, 6.5)), fV, side, isFront};
        }

        // Tail (12 segments + ground collision)
        const auto& O = Q.tail;
        double aA = TAIL_LEN / TAIL_N;
        Vec3 MA{-a.x * std::cos(O.lift), std::sin(O.lift), -a.z * std::cos(O.lift)};
        Vec3 tx{a.x * std::sin(O.lift), std::cos(O.lift), a.z * std::sin(O.lift)};
        MA = rotAxis(MA, {0, 1, 0}, -O.side);
        tx = rotAxis(tx, {0, 1, 0}, -O.side);
        Vec3 gA = add(add(add(F, X, -9.0 - 1.0 * e), a, -3.0 - 7.0 * e), p, 3.0 * (1.0 - e));
        MA = y.dir(MA);
        tx = y.dir(tx);
        res.tail[0] = y.pt(gA);
        double NA = Q.root.y;
        double Cq = clamp(O.ground, 0.0, 1.0);
        if (Cq > 0.0) {
            res.tail[0].y = std::max(res.tail[0].y, mix(res.tail[0].y, NA + SolvedRig::tailR(0), Cq));
        }
        double sA = 0.0;
        double dAx = 0.0, dAz = 1.0;
        {
            Vec3 Yq = y.dir(rotAxis({-a.x, 0.0, -a.z}, {0, 1, 0}, -O.side));
            double CA = std::hypot(Yq.x, Yq.z);
            if (CA > 0.05) { dAx = Yq.x / CA; dAz = Yq.z / CA; }
        }
        for (int i = 1; i <= TAIL_N; ++i) {
            Vec3 CA = cross(tx, MA);
            double sq = static_cast<double>(i) / TAIL_N;
            double Vq = O.wave * std::sin(O.phase - 3.6 * sq) * (0.15 + 0.85 * sq);
            double Mq = O.curlSide / TAIL_N + (Vq - sA);
            double Jq = O.curlUp / TAIL_N;
            sA = Vq;
            Vec3 sV = nrm(add(MA, CA, -std::tan(clamp(Mq, -1.2, 1.2))));
            Vec3 CV = add({sV.x * std::cos(Jq), sV.y * std::cos(Jq), sV.z * std::cos(Jq)}, tx, std::sin(Jq));
            tx = nrm(add(tx, sV, -std::sin(Jq) / std::max(0.2, std::cos(Jq))));
            MA = nrm(CV);
            tx = nrm(add(tx, MA, -dot(tx, MA)));
            Vec3 cV = res.tail[i - 1];
            Vec3 UV = add(cV, MA, aA);
            double dV = NA + SolvedRig::tailR(i);
            if (Cq > 0.0 && UV.y < dV) {
                Vec3 GV = UV, FV = tx;
                double KV = std::min(1.0, (dV - UV.y) / aA);
                double LV = mix(UV.y, dV, Cq);
                double fV = clamp(LV - cV.y, -aA, aA);
                double TV = std::sqrt(std::max(0.05, aA * aA - fV * fV));
                double ZV = std::max(0.0, 0.45 - (MA.x * dAx + MA.z * dAz));
                double zV = MA.x + dAx * ZV, WV = MA.z + dAz * ZV;
                double jV = std::hypot(zV, WV);
                if (jV > 1e-9) { zV /= jV; WV /= jV; }
                UV = {cV.x + zV * TV, LV, cV.z + WV * TV};
                MA = nrm(sub(UV, cV));
                tx = add(tx, {0, 1, 0}, 3.0 * KV * Cq);
                tx = nrm(add(tx, MA, -dot(tx, MA)), {0, 1, 0});
                if (Cq < 1.0) {
                    UV = lerpV(GV, UV, Cq);
                    MA = nrm(sub(UV, cV));
                    tx = lerpV(FV, tx, Cq);
                    tx = nrm(add(tx, MA, -dot(tx, MA)), FV);
                }
            }
            double GV = std::hypot(MA.x, MA.z);
            double FV = dAx * (1.0 - GV) + MA.x;
            double KV = dAz * (1.0 - GV) + MA.z;
            double LV = std::hypot(FV, KV);
            if (LV < 1e-9) LV = 1.0;
            dAx = FV / LV; dAz = KV / LV;
            res.tail[i] = UV;
        }

        EarSlice elTip = earSample(1.0, Q.earL, 0.0);
        EarSlice erTip = earSample(-1.0, Q.earR, 0.0);
        res.earLTip = res.hp(elTip.x, elTip.y, elTip.z);
        res.earRTip = res.hp(erTip.x, erTip.y, erTip.z);
        return res;
    }

    struct PartRange {
        int part, a, b, rim;
    };

    int pushEllipsoid(int part, Vec3 Q, double xx, double xy, double xz, double yy, double yz, double zz, bool hasFloor, double floorY) {
        int a = ellCount_++;
        if (hasFloor) {
            double E = std::sqrt(yy);
            double S = Q.y - floorY;
            if (S < E) {
                double U = std::max(0.3, S / E);
                double m = std::pow(U, -0.22);
                xy *= U * m; yz *= U * m; yy *= U * U;
                xx *= m * m; xz *= m * m; zz *= m * m;
            }
        }
        part_[a] = static_cast<uint8_t>(part);
        py3_[a] = Q.y;
        ex_[a] = Q.x;
        ey_[a] = Q.z * SE - Q.y * CE;
        ez_[a] = Q.z * CE + Q.y * SE;

        double c = xx;
        double h = xz * SE - xy * CE;
        double p = zz * SE * SE - 2.0 * yz * SE * CE + yy * CE * CE;
        double T = xz * CE + xy * SE;
        double R = zz * SE * CE + yz * (SE * SE - CE * CE) - yy * SE * CE;
        double iA = zz * CE * CE + 2.0 * yz * SE * CE + yy * SE * SE;

        cXX_[a] = c; cXY_[a] = h; cYY_[a] = p;
        double det = std::max(c * p - h * h, 1e-6);
        invXX_[a] = p / det; invXY_[a] = -h / det; invYY_[a] = c / det;
        dzX_[a] = invXX_[a] * T + invXY_[a] * R;
        dzY_[a] = invXY_[a] * T + invYY_[a] * R;
        dzVar_[a] = std::max(0.0, iA - (dzX_[a] * T + dzY_[a] * R));
        rSqSum_[a] = c + p;
        rAvg_[a] = std::sqrt((c + p) * 0.5);

        constexpr double L = 0.34, P = 0.13, EA = 34.0;
        double b = std::exp(-std::max(0.0, Q.y) / EA);
        double qA = L * b, i = P * b, I = EA * (1.0 - b);
        shX_[a] = Q.x + L * I;
        shZ_[a] = Q.z + P * I;
        shXX_[a] = xx + 2.0 * qA * xy + qA * qA * yy;
        shXZ_[a] = xz + qA * yz + i * xy + qA * i * yy;
        shZZ_[a] = zz + 2.0 * i * yz + i * i * yy;
        double mid = (shXX_[a] + shZZ_[a]) * 0.5;
        double rad = std::hypot((shXX_[a] - shZZ_[a]) * 0.5, shXZ_[a]);
        shMinR_[a] = std::sqrt(std::max(0.0, part >= PART_EARL ? mid + rad : mid - rad));
        return a;
    }

    void buildEllipsoids(SolvedRig& rig, const CatPose& Q, bool hi) {
        ellCount_ = 0;
        parts_.clear();
        const auto& J = rig.F;
        double G = rig.up;
        double X = Q.root.y;

        Vec3 A = J.vec({1, 0, 0}), e = J.vec({0, 1, 0}), a = J.vec({0, 0, 1});
        double p[6] = {
            A.x * A.x + e.x * e.x + a.x * a.x,
            A.x * A.y + e.x * e.y + a.x * a.y,
            A.x * A.z + e.x * e.z + a.x * a.z,
            A.y * A.y + e.y * e.y + a.y * a.y,
            A.y * A.z + e.y * e.z + a.y * a.z,
            A.z * A.z + e.z * e.z + a.z * a.z
        };
        auto pushSphere = [&](int part, Vec3 pos, double rad, bool hasFloor, double floorY) {
            double r2 = rad * rad;
            return pushEllipsoid(part, pos, p[0] * r2, p[1] * r2, p[2] * r2, p[3] * r2, p[4] * r2, p[5] * r2, hasFloor, floorY);
        };
        auto pushAxisEll = [&](int part, Vec3 pos, Vec3 ax, Vec3 ay, Vec3 az, double rx, double ry, double rz) {
            double nx = rx * rx, ny = ry * ry, nz = rz * rz;
            return pushEllipsoid(part, pos,
                ax.x * ax.x * nx + ay.x * ay.x * ny + az.x * az.x * nz,
                ax.x * ax.y * nx + ay.x * ay.y * ny + az.x * az.y * nz,
                ax.x * ax.z * nx + ay.x * ay.z * ny + az.x * az.z * nz,
                ax.y * ax.y * nx + ay.y * ay.y * ny + az.y * az.y * nz,
                ax.y * ax.z * nx + ay.y * ay.z * ny + az.y * az.z * nz,
                ax.z * ax.z * nx + ay.z * ay.z * ny + az.z * az.z * nz,
                false, 0.0);
        };

        // Torso & neck
        int b = ellCount_;
        double qA = clamp(std::pow(28.0 / std::max(rig.sl, 8.0), 0.25), 0.93, 1.13);
        double I = mix(14.8, 19.0, G) * qA;
        double E = mix(14.4, 19.0, G) * qA;
        double S = mix(14.6, 16.4, G) * qA;
        double U = mix(10.6, 12.6, G);
        int m = hi ? 10 : 5, D = hi ? 8 : 3;
        for (int N = 0; N <= m; ++N) {
            double O = static_cast<double>(N) / m;
            double H = (1 - O) * (1 - O) * I + 2 * O * (1 - O) * E + O * O * S;
            pushSphere(PART_BODY, bez(rig.pelvis, rig.mid, rig.chest, O), H, true, X);
        }
        for (int N = 1; N <= D; ++N) {
            double O = static_cast<double>(N) / D;
            pushSphere(PART_BODY, bez(rig.chest, rig.neckCtl, rig.head, O), mix(S, U, std::sqrt(O)), true, X);
        }
        parts_.push_back({PART_BODY, b, ellCount_ - 1, 0});
        rig.chestAt = b + m;

        // 4 Legs + feet
        for (int idx = 0; idx < 4; ++idx) {
            const auto& H = rig.legs[idx];
            Vec3 aA = lerpV(H.hip, H.front ? rig.chest : rig.pelvis, 0.22);
            b = ellCount_;
            Vec3 MA{H.knee.x * 1.7 - (H.hip.x + H.paw.x) * 0.35,
                    H.knee.y * 1.7 - (H.hip.y + H.paw.y) * 0.35,
                    H.knee.z * 1.7 - (H.hip.z + H.paw.z) * 0.35};
            double x = H.front ? 7.4 : mix(8.6, 12.0, G);
            double gA = H.front ? 6.4 : mix(7.2, 9.5, G);
            double TA = 5.1;
            int NA = hi ? 8 : 4;
            for (int Dq = 0; Dq <= NA; ++Dq) {
                double bq = static_cast<double>(Dq) / NA;
                pushSphere(1 + idx, bez(aA, MA, H.paw, bq), (1 - bq) * (1 - bq) * x + 2 * bq * (1 - bq) * gA + bq * bq * TA, true, X);
            }
            Vec3 Cq = J.vec(H.dir);
            double K = 4.5 * 4.5, sA = 7.0 * 7.0 - K;
            Vec3 dA = nrm(cross({0, 1, 0}, H.dir), {1, 0, 0});
            Vec3 sd = J.vec(dA);
            double KA = 5.2 * 5.2 - K;
            pushEllipsoid(1 + idx, H.foot,
                p[0] * K + Cq.x * Cq.x * sA + sd.x * sd.x * KA,
                p[1] * K + Cq.x * Cq.y * sA + sd.x * sd.y * KA,
                p[2] * K + Cq.x * Cq.z * sA + sd.x * sd.z * KA,
                p[3] * K + Cq.y * Cq.y * sA + sd.y * sd.y * KA,
                p[4] * K + Cq.y * Cq.z * sA + sd.y * sd.z * KA,
                p[5] * K + Cq.z * Cq.z * sA + sd.z * sd.z * KA,
                true, X);
            parts_.push_back({1 + idx, b, ellCount_ - 1, 1});
        }

        // Tail
        b = ellCount_;
        for (int N = 0; N <= TAIL_N; ++N) {
            pushSphere(PART_TAIL, rig.tail[N], SolvedRig::tailR(N), false, 0.0);
            if (hi && N < TAIL_N) {
                Vec3 O = rig.tail[std::max(0, N - 1)];
                Vec3 H = rig.tail[N];
                Vec3 aA = rig.tail[N + 1];
                Vec3 MA = rig.tail[std::min(TAIL_N, N + 2)];
                pushSphere(PART_TAIL, {(9 * (H.x + aA.x) - O.x - MA.x) / 16.0,
                                       (9 * (H.y + aA.y) - O.y - MA.y) / 16.0,
                                       (9 * (H.z + aA.z) - O.z - MA.z) / 16.0},
                           SolvedRig::tailR(N + 0.5), false, 0.0);
            }
        }
        parts_.push_back({PART_TAIL, b, ellCount_ - 1, 1});

        // Skull
        b = ellCount_;
        pushAxisEll(PART_SKULL, rig.head, rig.hx, rig.hy, rig.hz, SKULL[0], SKULL[1], SKULL[2]);
        parts_.push_back({PART_SKULL, b, ellCount_ - 1, 2});

        // Ears (left & right)
        for (int ei = 0; ei < 2; ++ei) {
            int partId = ei == 0 ? PART_EARL : PART_EARR;
            double side = ei == 0 ? 1.0 : -1.0;
            const auto& ear = ei == 0 ? Q.earL : Q.earR;
            b = ellCount_;
            int MA = hi ? 12 : 6;
            for (int x = 0; x < MA; ++x) {
                double gA = static_cast<double>(x) / (MA - 1);
                double TA = 25.0 * (0.4 * gA + 0.6 * gA * gA);
                EarSlice es = earSample(side, ear, TA);
                double ca = std::cos(es.a), sa = std::sin(es.a);
                double cb = std::cos(es.b), sb = std::sin(es.b);
                auto rotE = [&](double ex, double ey, double ez) -> Vec3 {
                    double QV = ey * ca - ez * sa;
                    double hV = ey * sa + ez * ca;
                    double Yq = ex * cb - QV * sb;
                    double CA = ex * sb + QV * cb;
                    return {rig.hx.x * Yq + rig.hy.x * CA + rig.hz.x * hV,
                            rig.hx.y * Yq + rig.hy.y * CA + rig.hz.y * hV,
                            rig.hx.z * Yq + rig.hy.z * CA + rig.hz.z * hV};
                };
                pushAxisEll(partId, rig.hp(es.x, es.y, es.z),
                            rotE(1, 0, 0), rotE(0, 1, 0), rotE(0, 0, 1),
                            es.hw, 1.0 + 0.03 * TA, es.th);
            }
            parts_.push_back({partId, b, ellCount_ - 1, 3});
            b = ellCount_ - 1;
            pushAxisEll(PART_SKULL, rig.head, rig.hx, rig.hy, rig.hz, SKULL[0] * 0.995, SKULL[1] * 0.995, SKULL[2] * 0.995);
            parts_.push_back({partId, b, ellCount_ - 1, 0});
        }
    }

    void precomputeSupport(int step) {
        for (int Q = 0; Q < ellCount_; ++Q) {
            double y = cXX_[Q], F = cXY_[Q], J = cYY_[Q], G = ex_[Q], X = ey_[Q];
            int A = Q * L_ANG;
            for (int e = 0; e < L_ANG; e += step) {
                double a = cosTbl_[e], c = sinTbl_[e];
                double h = y * a + F * c, p = F * a + J * c;
                double T = std::sqrt(h * a + p * c);
                supX_[A + e] = G + h / T;
                supY_[A + e] = X + p / T;
                supD_[A + e] = G * a + X * c + T;
            }
        }
    }

    double depthAt(double x, double y, int skipMask) const {
        double best = -1e9;
        for (int J = 0; J < ellCount_; ++J) {
            if ((skipMask >> part_[J]) & 1) continue;
            double G = x - ex_[J], X = y - ey_[J];
            if (G * G + X * X > rSqSum_[J]) continue;
            double A = 1.0 - (G * G * invXX_[J] + 2.0 * G * X * invXY_[J] + X * X * invYY_[J]);
            if (A <= 0.0) continue;
            double e = ez_[J] + dzX_[J] * G + dzY_[J] * X + std::sqrt(A * dzVar_[J]);
            if (e > best) best = e;
        }
        return best;
    }

    void drawShadow(Canvas2D& ctx, const CatPose& Q, bool hi) {
        double F = clamp(Q.shadow.alpha, 0.0, 1.0) * 0.16;
        if (F <= 0.002) return;
        double J = Q.shadow.scale;
        int G = hi ? 11 : 8;
        double X = Q.root.x, A = Q.root.z;
        constexpr int step = 4;

        ctx.save();
        ctx.transform(1.0, 0.0, 0.0, SE, 0.0, 0.0);
        for (int a = 0; a < ellCount_; ++a) {
            int c = a * L_ANG;
            double h = X + (shX_[a] - X) * J;
            double p = A + (shZ_[a] - A) * J;
            double T = shXX_[a] * J * J, R = shXZ_[a] * J * J, iA = shZZ_[a] * J * J;
            for (int W = 0; W < L_ANG; W += step) {
                double b = cosTbl_[W], qA = sinTbl_[W];
                double i = T * b + R * qA, I = R * b + iA * qA;
                double E = std::sqrt(i * b + I * qA);
                supX_[c + W] = h + i / E;
                supY_[c + W] = p + I / E;
                supD_[c + W] = h * b + p * qA + E;
                shCap_[c + W] = E * 0.95;
            }
        }
        double layerAlpha = 1.0 - std::pow(1.0 - F, 1.0 / G);
        ctx.setFillStyle(RGBA::fromFloatAlpha(0, 0, 0, layerAlpha));
        for (int a = 0; a < G; ++a) {
            double c = mix(-4.5, 4.5, static_cast<double>(a) / (G - 1));
            ctx.beginPath();
            for (const auto& h : parts_) {
                int p = (h.part >= PART_EARL && h.b > h.a) ? (h.b - h.a)
                      : (h.a == h.b ? 1 : (h.part == PART_TAIL ? 2 : 1));
                int T = std::max(h.b, h.a + 1);
                for (int R = h.a; R < T; R += p) {
                    int iA = std::min(R + p, h.b);
                    int W = R * L_ANG, b = iA * L_ANG;
                    double qA = c * (0.55 + std::max(0.0, py3_[R]) / 38.0);
                    double i = c * (0.55 + std::max(0.0, py3_[iA]) / 38.0);
                    if (qA < -shMinR_[R] && i < -shMinR_[iA]) continue;
                    for (int I = 0; I < L_ANG; I += step) {
                        double E = cosTbl_[I], S = sinTbl_[I];
                        double U = supD_[W + I], m = supD_[b + I];
                        double D = std::max(qA, -shCap_[W + I]);
                        double u = std::max(i, -shCap_[b + I]);
                        bool k = (U + D >= m + u);
                        int f = (k ? W : b) + I;
                        double v = k ? D : u;
                        double px = supX_[f] + E * v, py = supY_[f] + S * v;
                        if (I == 0) ctx.moveTo(px, py);
                        else ctx.lineTo(px, py);
                    }
                    ctx.closePath();
                }
            }
            ctx.fill();
        }
        ctx.restore();
    }

    void ensureSDFGrid(double scale) {
        double minX = 1e9, minY = 1e9, maxX = -1e9, maxY = -1e9;
        for (int i = 0; i < ellCount_; ++i) {
            double rx = std::sqrt(cXX_[i]), ry = std::sqrt(cYY_[i]);
            minX = std::min(minX, ex_[i] - rx);
            maxX = std::max(maxX, ex_[i] + rx);
            minY = std::min(minY, ey_[i] - ry);
            maxY = std::max(maxY, ey_[i] + ry);
        }
        uq_ = (scale > 3.0) ? 0.55 : clamp(3.2 / scale, 1.0, 1.25);
        mq_ = std::floor((minX - SDF_PAD) / uq_) * uq_;
        qV_ = std::floor((minY - SDF_PAD) / uq_) * uq_;
        FA_ = static_cast<int>(std::ceil((maxX + SDF_PAD - mq_) / uq_)) + 1;
        pA_ = static_cast<int>(std::ceil((maxY + SDF_PAD - qV_) / uq_)) + 1;
        int G = FA_ * pA_;
        if (G > sdfCap_) {
            sdfCap_ = static_cast<int>(std::ceil(G * 1.3));
            for (int p = 0; p < 9; ++p) partSDF_[p].resize(sdfCap_);
            xA_.resize(sdfCap_);
            eA_.resize(sdfCap_);
            yA_.resize(sdfCap_);
            msNext_.resize(sdfCap_ * 2);
        }
    }

    void stampCapsuleSDF(float* o, int Q, int y, int step, double sminK, double shrink = 0.0) {
        int X = Q * L_ANG, A = y * L_ANG;
        constexpr int a = L_ANG / 8;
        float env[L_ANG];
        for (int D = 0; D < L_ANG; D += step) {
            env[D] = static_cast<float>(std::max(supD_[X + D], supD_[A + D]) - shrink);
        }
        int c = std::max(0, static_cast<int>(std::floor((-env[L_ANG / 2] - SDF_PAD - mq_) / uq_)));
        int h = std::min(FA_ - 1, static_cast<int>(std::ceil((env[0] + SDF_PAD - mq_) / uq_)));
        int p = std::max(0, static_cast<int>(std::floor((-env[L_ANG * 3 / 4] - SDF_PAD - qV_) / uq_)));
        int T = std::min(pA_ - 1, static_cast<int>(std::ceil((env[L_ANG / 4] + SDF_PAD - qV_) / uq_)));

        const float R = env[0], iA = env[a], W = env[2 * a], b = env[3 * a];
        const float qA = env[4 * a], i = env[5 * a], I = env[6 * a], E = env[7 * a];
        const float S = static_cast<float>((ex_[Q] + ex_[y]) * 0.5);
        const float U = static_cast<float>((ey_[Q] + ey_[y]) * 0.5);
        const float m = static_cast<float>(
            std::max(std::sqrt(std::max(cXX_[Q], cYY_[Q]) + std::fabs(cXY_[Q])),
                     std::sqrt(std::max(cXX_[y], cYY_[y]) + std::fabs(cXY_[y]))) +
            std::hypot(ex_[Q] - ex_[y], ey_[Q] - ey_[y]) * 0.5 - shrink);
        constexpr float INV_SQRT2 = 0.70710678f;
        const float fPad = static_cast<float>(SDF_PAD);
        const float fK = static_cast<float>(sminK);
        const float fMq = static_cast<float>(mq_), fQv = static_cast<float>(qV_), fUq = static_cast<float>(uq_);

        for (int D = p; D <= T; ++D) {
            float u = fQv + D * fUq;
            float k = (u - U) * (u - U);
            int rowBase = D * FA_;
            for (int f = c; f <= h; ++f) {
                float v = fMq + f * fUq;
                int BA = rowBase + f;
                float uA = o[BA];
                if (uA < -7.0f) continue;
                float AA = m + (uA + fK < fPad ? uA + fK : fPad);
                if (AA < 0.0f || (v - S) * (v - S) + k > AA * AA) continue;

                float N = (v + u) * INV_SQRT2;
                float O = (u - v) * INV_SQRT2;
                float H = v - R; int aA = 0;
                float MA;
                if ((MA = N - iA) > H) { H = MA; aA = a; }
                if ((MA = u - W) > H) { H = MA; aA = 2 * a; }
                if ((MA = O - b) > H) { H = MA; aA = 3 * a; }
                if ((MA = -v - qA) > H) { H = MA; aA = 4 * a; }
                if ((MA = -N - i) > H) { H = MA; aA = 5 * a; }
                if ((MA = -u - I) > H) { H = MA; aA = 6 * a; }
                if ((MA = -O - E) > H) { H = MA; aA = 7 * a; }
                if (H > uA + fK || H > fPad) continue;

                int x = aA + step; if (x == L_ANG) x = 0;
                float gA = v * cosTblF_[x] + u * sinTblF_[x] - env[x];
                x = aA ? (aA - step) : (L_ANG - step);
                float TA = v * cosTblF_[x] + u * sinTblF_[x] - env[x];
                if (gA > H) {
                    do {
                        TA = H; H = gA;
                        aA = (aA + step == L_ANG) ? 0 : (aA + step);
                        x = (aA + step == L_ANG) ? 0 : (aA + step);
                        gA = v * cosTblF_[x] + u * sinTblF_[x] - env[x];
                    } while (gA > H);
                } else {
                    while (TA > H) {
                        gA = H; H = TA;
                        aA = aA ? (aA - step) : (L_ANG - step);
                        x = aA ? (aA - step) : (L_ANG - step);
                        TA = v * cosTblF_[x] + u * sinTblF_[x] - env[x];
                    }
                }
                float NA = 2.0f * H - TA - gA;
                if (NA > 1e-6f) H += (gA - TA) * (gA - TA) / (8.0f * NA);
                if (fK > 0.0f) {
                    float Cq = std::max(fK - std::fabs(H - uA), 0.0f) / fK;
                    o[BA] = std::min(H, uA) - Cq * Cq * fK * 0.25f;
                } else if (H < uA) {
                    o[BA] = H;
                }
            }
        }
    }

    void blurSDF(float* o, int iters, const int* box) {
        int x0 = box ? box[0] : 0;
        int y0 = box ? box[1] : 0;
        int x1 = box ? box[2] : (FA_ - 1);
        int y1 = box ? box[3] : (pA_ - 1);
        for (; iters > 0; --iters) {
            for (int A = y0; A <= y1; ++A) {
                int e = A * FA_ + x0, a = A * FA_ + x1;
                yA_[e] = o[e];
                yA_[a] = o[a];
                for (int c = e + 1; c < a; ++c) {
                    yA_[c] = (o[c - 1] + 2.0f * o[c] + o[c + 1]) * 0.25f;
                }
            }
            for (int A = y0 + 1; A < y1; ++A) {
                for (int e = A * FA_ + x0, a = A * FA_ + x1; e <= a; ++e) {
                    o[e] = (yA_[e - FA_] + 2.0f * yA_[e] + yA_[e + FA_]) * 0.25f;
                }
            }
        }
    }

    void partBox(int partId, int box[4]) const {
        double minX = 1e9, minY = 1e9, maxX = -1e9, maxY = -1e9;
        for (int G = 0; G < ellCount_; ++G) {
            if (part_[G] == partId || (partId >= PART_EARL && part_[G] == PART_SKULL)) {
                double X = rAvg_[G] * 1.5 + 4.0;
                minX = std::min(minX, ex_[G] - X);
                maxX = std::max(maxX, ex_[G] + X);
                minY = std::min(minY, ey_[G] - X);
                maxY = std::max(maxY, ey_[G] + X);
            }
        }
        box[0] = std::max(0, static_cast<int>(std::floor((minX - mq_) / uq_)));
        box[1] = std::max(0, static_cast<int>(std::floor((minY - qV_) / uq_)));
        box[2] = std::min(FA_ - 1, static_cast<int>(std::ceil((maxX - mq_) / uq_)));
        box[3] = std::min(pA_ - 1, static_cast<int>(std::ceil((maxY - qV_) / uq_)));
    }

    void buildSDF(double scale, int angStep, const SolvedRig& rig, const CatPose& F) {
        ensureSDFGrid(scale);
        int J = FA_ * pA_;
        bool seen[9] = {};
        for (const auto& i : parts_) {
            float* I = partSDF_[i.part].data();
            if (!seen[i.part]) {
                seen[i.part] = true;
                std::fill(I, I + J, SDF_INF);
            }
            int E = std::max(i.b, i.a + 1);
            bool S = (i.rim == 1 && i.part != PART_TAIL);
            for (int U = i.a; U < E; ++U) {
                stampCapsuleSDF(I, U, std::min(U + 1, i.b), angStep, (S && U == E - 1) ? 2.5 : 0.0);
            }
        }

        double X = F.root.y;
        double A = rig.up;
        double e = (1.0 - smooth(rig.pelvis.y - X, 17.0, 24.0)) * (1.0 - smooth(std::fabs(F.root.roll), 0.2, 0.6));
        if (e > 0.02) {
            struct LegEnd { int idx; double up; };
            LegEnd legs[4];
            int cnt = 0;
            for (const auto& I : parts_) {
                if (I.rim == 1 && I.part != PART_TAIL && cnt < 4) {
                    legs[cnt++] = {I.b, std::max(0.0, py3_[I.b] - X - 5.0)};
                }
            }
            for (int I = 0; I < cnt; ++I) {
                for (int E = I + 1; E < cnt; ++E) {
                    stampCapsuleSDF(partSDF_[PART_BODY].data(), legs[I].idx, legs[E].idx, angStep, 0.0,
                                    14.0 * (1.0 - e) + 1.2 * std::max(legs[I].up, legs[E].up));
                }
                if (I < 2 && A > 0.05) {
                    stampCapsuleSDF(partSDF_[PART_BODY].data(), rig.chestAt, legs[I].idx, angStep, 0.0,
                                    14.0 * (1.0 - e * A) + 1.2 * legs[I].up);
                }
            }
        }

        float a = static_cast<float>(0.5 + 4.5 * (1.0 - e));
        auto smin = [](float i, float I, float E) -> float {
            float S = E - std::fabs(i - I);
            return (i < I ? i : I) - (S > 0.0f ? S * S / E * 0.25f : 0.0f);
        };
        auto blurSteps = [&](double r) { return static_cast<int>(std::lround(2.0 * r * r / (uq_ * uq_))); };

        for (int i = 1; i <= 4; ++i) {
            if (seen[i]) {
                int box[4];
                partBox(i, box);
                blurSDF(partSDF_[i].data(), blurSteps(1.1), box);
            }
        }
        const float* c = partSDF_[PART_BODY].data();
        const float* T = partSDF_[PART_SKULL].data();
        const float* R = partSDF_[PART_EARL].data();
        const float* iA = partSDF_[PART_EARR].data();
        const float* W = partSDF_[PART_TAIL].data();
        for (int i = 0; i < J; ++i) {
            float I = c[i];
            float E = smin(I, T[i], 4.0f);
            for (int S = 1; S <= 4; ++S) {
                float U = smin(I, partSDF_[S][i], a);
                if (U < E) E = U;
            }
            xA_[i] = std::min(E, smin(T[i], std::min(R[i], iA[i]), static_cast<float>(EAR_MELT)));
        }
        std::memcpy(eA_.data(), xA_.data(), static_cast<size_t>(J) * sizeof(float));
        blurSDF(xA_.data(), blurSteps(1.7), nullptr);

        Proj2 bTip = project(rig.earLTip);
        Proj2 qATip = project(rig.earRTip);
        for (int i = 0, I = 0; i < pA_; ++i) {
            double U = qV_ + i * uq_;
            for (int E = 0; E < FA_; ++E, ++I) {
                double S = mq_ + E * uq_;
                double m = (S - bTip.x) * (S - bTip.x) + (U - bTip.y) * (U - bTip.y);
                double D = (S - qATip.x) * (S - qATip.x) + (U - qATip.y) * (U - qATip.y);
                double u = m < D ? m : D;
                if (u < 144.0) {
                    xA_[I] = static_cast<float>(mix(eA_[I], xA_[I], smooth(std::sqrt(u), 4.0, 12.0)));
                }
                xA_[I] = smin(xA_[I], W[I], 5.0f);
            }
        }
        blurSDF(xA_.data(), 1, nullptr);
    }

    void marchingSquares(const float* o, double iso, int smoothIters, const int* box) {
        int J = FA_ * pA_;
        std::fill(msNext_.begin(), msNext_.begin() + J * 2, -1);
        int x0 = box ? box[0] : 0;
        int y0 = box ? box[1] : 0;
        int x1 = box ? box[2] : (FA_ - 1);
        int y1 = box ? box[3] : (pA_ - 1);

        for (int c = y0; c < y1; ++c) {
            for (int h = c * FA_ + x0, p = c * FA_ + x1; h < p; ++h) {
                int T = (o[h] < iso ? 1 : 0) | (o[h + 1] < iso ? 2 : 0) |
                        (o[h + FA_ + 1] < iso ? 4 : 0) | (o[h + FA_] < iso ? 8 : 0);
                if (T == 0 || T == 15) continue;
                int R = h * 2, iA = (h + 1) * 2 + 1, W = (h + FA_) * 2, b = h * 2 + 1;
                switch (T) {
                    case 1:  msNext_[b] = R; break;
                    case 2:  msNext_[R] = iA; break;
                    case 3:  msNext_[b] = iA; break;
                    case 4:  msNext_[iA] = W; break;
                    case 6:  msNext_[R] = W; break;
                    case 7:  msNext_[b] = W; break;
                    case 8:  msNext_[W] = b; break;
                    case 9:  msNext_[W] = R; break;
                    case 11: msNext_[W] = iA; break;
                    case 12: msNext_[iA] = b; break;
                    case 13: msNext_[iA] = R; break;
                    case 14: msNext_[R] = b; break;
                    case 5:  msNext_[b] = R; msNext_[iA] = W; break;
                    case 10: msNext_[R] = iA; msNext_[W] = b; break;
                }
            }
        }

        msContourCount_ = 0;
        int endEdge = std::min(J, (y1 + 1) * FA_) * 2;
        for (int c = y0 * FA_ * 2; c < endEdge; ++c) {
            if (msNext_[c] < 0) continue;
            if (msContourCount_ >= msContours_.size()) msContours_.emplace_back();
            auto& p = msContours_[msContourCount_];
            p.clear();
            for (int T = c; T >= 0 && msNext_[T] >= 0;) {
                int R = T >> 1, iA = T & 1;
                double W = o[R], b = o[iA ? R + FA_ : R + 1];
                double denom = b - W;
                double qA = (std::fabs(denom) > 1e-9) ? clamp((iso - W) / denom, 0.0, 1.0) : 0.5;
                int i = R % FA_, I = (R - i) / FA_;
                p.push_back(mq_ + (i + (iA ? 0.0 : qA)) * uq_);
                p.push_back(qV_ + (I + (iA ? qA : 0.0)) * uq_);
                int E = msNext_[T];
                msNext_[T] = -1;
                T = E;
            }
            if (p.size() < 12) continue;
            for (int T = 0; T < smoothIters; ++T) {
                size_t R = p.size();
                msSmoothTmp_.resize(R);
                for (size_t W = 0; W < R; ++W) {
                    msSmoothTmp_[W] = (p[(W + R - 2) % R] + 2.0 * p[W] + p[(W + 2) % R]) * 0.25;
                }
                p.swap(msSmoothTmp_);
            }
            ++msContourCount_;
        }
    }

    void traceContours(Canvas2D& ctx) const {
        ctx.beginPath();
        for (size_t ci = 0; ci < msContourCount_; ++ci) {
            const auto& y = msContours_[ci];
            size_t F = y.size();
            ctx.moveTo((y[F - 2] + y[0]) * 0.5, (y[F - 1] + y[1]) * 0.5);
            for (size_t J = 0; J < F; J += 2) {
                size_t G = (J + 2) % F;
                ctx.quadraticCurveTo(y[J], y[J + 1], (y[J] + y[G]) * 0.5, (y[J + 1] + y[G + 1]) * 0.5);
            }
            ctx.closePath();
        }
    }

    void drawRim(Canvas2D& ctx, double Q, const SolvedRig& rig, const CoatPalette& pal) {
        double F = std::max(0.85, 1.0 / Q);
        ctx.setFillStyle(pal.rim);
        ctx.beginPath();

        for (const auto& J : parts_) {
            if (!J.rim) continue;
            int G = J.rim;
            int X = 1 << J.part;
            int A = (G == 1) ? X : (G == 2 ? (X | (1 << PART_EARL) | (1 << PART_EARR)) : (X | (1 << PART_SKULL)));
            double e = (G == 3) ? 5.0 : (G == 2 ? 0.8 : 0.6);
            double a = (G == 3) ? 14.0 : (G == 2 ? 5.0 : 3.6);
            bool hasEarTip = (G == 3);
            Proj2 cTip = hasEarTip ? project(J.part == PART_EARL ? rig.earLTip : rig.earRTip) : Proj2{};

            int box[4];
            partBox(J.part, box);
            marchingSquares(partSDF_[J.part].data(), 0.0, 3, box);
            for (size_t ci = 0; ci < msContourCount_; ++ci) {
                const auto& h = msContours_[ci];
                int p = static_cast<int>(h.size() / 2);
                rimT_.assign(p, 0.0f);
                rimR_.assign(p, 0.0f);
                rimI_.assign(p, 0.0f);
                auto& T = rimT_; auto& R = rimR_; auto& iA = rimI_;
                bool any = false;
                for (int I = 0; I < p; ++I) {
                    int E = (I - 2 + p) % p, S = (I + 2) % p;
                    double U = h[S * 2] - h[E * 2], m = h[S * 2 + 1] - h[E * 2 + 1];
                    double D = std::hypot(U, m); if (D < 1e-9) D = 1.0;
                    R[I] = static_cast<float>(m / D);
                    iA[I] = static_cast<float>(-U / D);
                    double u = h[I * 2], k = h[I * 2 + 1];
                    double f = 0.0, v = 0.0;
                    for (int AA = J.a; AA <= J.b; ++AA) {
                        double N = u - ex_[AA], O = k - ey_[AA];
                        double H = std::sqrt(N * N + O * O) - rAvg_[AA];
                        if (H > 12.0) continue;
                        double aA = (H > 0.0) ? std::exp(-H / 1.5) : 1.0;
                        f += aA * (ez_[AA] + dzX_[AA] * N + dzY_[AA] * O);
                        v += aA;
                    }
                    if (v < 1e-9) continue;
                    f /= v;
                    double BA = depthAt(u + R[I] * 0.6, k + iA[I] * 0.6, A);
                    int gy = std::clamp(static_cast<int>(std::lround((k - qV_) / uq_)), 0, pA_ - 1);
                    int gx = std::clamp(static_cast<int>(std::lround((u - mq_) / uq_)), 0, FA_ - 1);
                    double uA = -xA_[gy * FA_ + gx];
                    if (BA > -1e8 && BA < f + 0.4) {
                        double val = smooth(f - BA, e, a) * smooth(uA, 0.8, 2.6) *
                                     (hasEarTip ? (1.0 - smooth(std::hypot(u - cTip.x, k - cTip.y), 7.0, 15.0)) : 1.0);
                        T[I] = static_cast<float>(val);
                        if (val > 0.0) any = true;
                    }
                }
                if (!any) continue;
                int b = std::max(1, static_cast<int>(std::lround(2.6 / uq_)));
                auto morph = [&](bool takeMax) {
                    rimTmp_.resize(p);
                    for (int S = 0; S < p; ++S) {
                        float U = T[S];
                        for (int m = -b; m <= b; ++m) {
                            float val = T[(S + m + p) % p];
                            U = takeMax ? std::max(U, val) : std::min(U, val);
                        }
                        rimTmp_[S] = U;
                    }
                    T.swap(rimTmp_);
                };
                morph(true); morph(false); morph(false); morph(true);
                for (int I = 0; I < 2; ++I) {
                    rimTmp_.resize(p);
                    for (int S = 0; S < p; ++S) {
                        float U = 0.0f;
                        for (int m = -b; m <= b; ++m) U += T[(S + m + p) % p];
                        rimTmp_[S] = U / (2 * b + 1);
                    }
                    T.swap(rimTmp_);
                }
                int i = 0;
                while (i < p && T[i] > 0.04f) ++i;
                if (i == p) i = 0;
                for (int I = 0; I < p;) {
                    if (T[(i + I) % p] <= 0.04f) { ++I; continue; }
                    int E = I;
                    double S = 0.0, U = 0.0;
                    while (E < p && T[(i + E) % p] > 0.04f) {
                        int m = (i + E) % p, D = (m + 1) % p;
                        S += std::hypot(h[D * 2] - h[m * 2], h[D * 2 + 1] - h[m * 2 + 1]);
                        U = std::max(U, static_cast<double>(T[m]));
                        ++E;
                    }
                    if (S > 9.0 && U > 0.45) {
                        for (int m = I; m < E; ++m) {
                            int D = (i + m) % p;
                            if (m == I) ctx.moveTo(h[D * 2], h[D * 2 + 1]);
                            else ctx.lineTo(h[D * 2], h[D * 2 + 1]);
                        }
                        for (int m = E - 1; m >= I; --m) {
                            int D = (i + m) % p;
                            double u = T[D] * F;
                            ctx.lineTo(h[D * 2] - R[D] * u, h[D * 2 + 1] - iA[D] * u);
                        }
                        ctx.closePath();
                    }
                    I = E;
                }
            }
        }
        ctx.fill();
    }

    struct BandPt {
        Vec3 p, n, t;
    };

    template <typename Fn>
    void drawStripeBand(Canvas2D& ctx, Fn&& sampleFn, double halfW, int steps, double depthBias, bool taper = true) const {
        struct Node { double k; BandPt s; Proj2 q; int no; };
        auto evalNode = [&](double k) -> Node {
            BandPt T = sampleFn(k);
            Proj2 R = project(T.p);
            int no = (T.n.y * SE + T.n.z * CE < -0.12) ? 1 : (depthAt(R.x, R.y, 0) > R.depth + depthBias ? 2 : 0);
            return {k, T, R, no};
        };
        auto bisect = [&](Node p, Node T) -> std::pair<Node, bool> {
            Node R = p, iA = T;
            for (int W = 0; W < 4; ++W) {
                Node b = evalNode(0.5 * (R.k + iA.k));
                if (b.no) iA = b; else R = b;
            }
            return {R, iA.no == 2};
        };

        std::vector<Node> seg;
        bool startCut = false;
        auto flush = [&](bool endCut) {
            size_t T = seg.size();
            if (T < 2) { seg.clear(); return; }
            std::vector<double> R(T, 0.0);
            for (size_t qA = 1; qA < T; ++qA) {
                R[qA] = R[qA - 1] + std::hypot(seg[qA].q.x - seg[qA - 1].q.x, seg[qA].q.y - seg[qA - 1].q.y);
            }
            double iA = R[T - 1];
            double W = smooth(iA, halfW * 1.4, halfW * 4.0);
            double b = halfW * 4.0;
            if (W > 0.05) {
                std::vector<Proj2> leftSide, rightSide;
                leftSide.reserve(T); rightSide.reserve(T);
                for (size_t S = 0; S < T; ++S) {
                    const auto& E = seg[S];
                    double U = halfW * W * (taper ? std::pow(std::max(0.0, 1.0 - E.k * E.k), 0.6) : 1.0);
                    if (taper && startCut) U *= std::sqrt(std::min(1.0, R[S] / b));
                    if (taper && endCut) U *= std::sqrt(std::min(1.0, (iA - R[S]) / b));
                    leftSide.push_back(project(add(E.s.p, E.s.t, U)));
                    rightSide.push_back(project(add(E.s.p, E.s.t, -U)));
                }
                auto traceSide = [&](const std::vector<Proj2>& pts) {
                    for (size_t S = 1; S < T; ++S) {
                        ctx.quadraticCurveTo(pts[S - 1].x, pts[S - 1].y,
                                             0.5 * (pts[S - 1].x + pts[S].x), 0.5 * (pts[S - 1].y + pts[S].y));
                    }
                    ctx.lineTo(pts[T - 1].x, pts[T - 1].y);
                };
                ctx.moveTo(leftSide[0].x, leftSide[0].y);
                traceSide(leftSide);
                std::reverse(rightSide.begin(), rightSide.end());
                ctx.lineTo(rightSide[0].x, rightSide[0].y);
                traceSide(rightSide);
                ctx.closePath();
            }
            seg.clear();
        };

        bool hasPrev = false;
        Node prev{};
        for (int p = 0; p <= steps; ++p) {
            Node T = evalNode(static_cast<double>(p) / steps * 2.0 - 1.0);
            if (T.no) {
                if (hasPrev && !prev.no) {
                    auto [edge, cut] = bisect(prev, T);
                    if (edge.k != prev.k) seg.push_back(edge);
                    flush(cut);
                }
            } else {
                if (hasPrev && prev.no) {
                    auto [edge, cut] = bisect(T, prev);
                    startCut = cut;
                    if (edge.k != T.k) seg.push_back(edge);
                } else if (!hasPrev) {
                    startCut = false;
                }
                seg.push_back(T);
            }
            prev = T;
            hasPrev = true;
        }
        flush(false);
    }

    void drawStripes(Canvas2D& ctx, const SolvedRig& rig, const CatPose& y, const CoatPalette& pal, bool hi) const {
        int X = hi ? 28 : 16;
        ctx.setFillStyle(pal.stripe);
        ctx.beginPath();

        auto ringFn = [](Vec3 m, Vec3 D, Vec3 u, double k, double f) {
            Vec3 v = nrm(add(u, D, -dot(u, D)), {0, 1, 0});
            Vec3 BA = cross(D, v);
            return [=](double uA) -> BandPt {
                double AA = uA * f;
                Vec3 N = add({v.x * std::cos(AA), v.y * std::cos(AA), v.z * std::cos(AA)}, BA, std::sin(AA));
                return {add(m, N, k), N, D};
            };
        };
        auto bezTan = [](Vec3 m, Vec3 D, Vec3 u, double k) {
            return nrm(sub(bez(m, D, u, std::min(1.0, k + 0.05)), bez(m, D, u, std::max(0.0, k - 0.05))), {0, 0, 1});
        };

        double a = rig.up;
        double c = clamp(std::pow(28.0 / std::max(rig.sl, 8.0), 0.25), 0.93, 1.13);
        double h = mix(14.8, 19.0, a) * c;
        double p = mix(14.4, 19.0, a) * c;
        double T = mix(14.6, 16.4, a) * c;

        static constexpr double spineBands[5][3] = {
            {-0.02, 1.5, 1.9}, {0.24, 1.95, 2.1}, {0.49, 1.5, 2.1}, {0.74, 1.95, 2.1}, {0.98, 1.45, 1.9}
        };
        for (const auto& sb : spineBands) {
            double m = sb[0], D = sb[1], u = sb[2];
            Vec3 k = bez(rig.pelvis, rig.mid, rig.chest, m);
            double f = (1 - m) * (1 - m) * h + 2 * m * (1 - m) * p + m * m * T;
            drawStripeBand(ctx, ringFn(k, bezTan(rig.pelvis, rig.mid, rig.chest, clamp(m, 0.0, 1.0)), rig.back, f, D), u, X, 4.0);
        }

        for (int idx = 0; idx < 4; ++idx) {
            const auto& D = rig.legs[idx];
            Vec3 u = lerpV(D.hip, D.front ? rig.chest : rig.pelvis, 0.22);
            Vec3 k = rig.F.dir({D.side, 0.0, 0.35});
            Vec3 f{D.knee.x * 1.7 - (D.hip.x + D.paw.x) * 0.35,
                   D.knee.y * 1.7 - (D.hip.y + D.paw.y) * 0.35,
                   D.knee.z * 1.7 - (D.hip.z + D.paw.z) * 0.35};
            double v = D.front ? 7.4 : mix(8.6, 12.0, a);
            double BA = D.front ? 6.4 : mix(7.2, 9.5, a);
            for (double uA : {0.56, 0.86}) {
                double rad = (1 - uA) * (1 - uA) * v + 2 * uA * (1 - uA) * BA + uA * uA * 5.1;
                drawStripeBand(ctx, ringFn(bez(u, f, D.paw, uA), bezTan(u, f, D.paw, uA), k, rad, 1.35), 1.35, 10, 2.5);
            }
        }

        for (double m : {2.5, 4.7, 6.9, 9.1}) {
            int D = static_cast<int>(std::floor(m));
            Vec3 u = lerpV(rig.tail[D], rig.tail[D + 1], m - D);
            Vec3 k = nrm(sub(rig.tail[D + 1], rig.tail[D]), {0, 1, 0});
            drawStripeBand(ctx, ringFn(u, k, {0, SE, CE}, SolvedRig::tailR(m), 1.75), 1.25, 10, 2.0, false);
        }
        ctx.fill();

        // Tail tip stripe cap
        Proj2 tipP = project(rig.tail[TAIL_N]);
        if (depthAt(tipP.x, tipP.y, 1 << PART_TAIL) < tipP.depth + 1.0) {
            ctx.beginPath();
            for (double u : {10.9, 11.4, 12.0}) {
                int k = std::min(TAIL_N - 1, static_cast<int>(std::floor(u)));
                Proj2 f = project(lerpV(rig.tail[k], rig.tail[k + 1], u - k));
                ctx.moveTo(f.x + 3.2, f.y);
                ctx.arc(f.x, f.y, SolvedRig::tailR(u) + 0.9, 0.0, TAU);
            }
            ctx.fill();
        }

        // Head & forehead M-stripes
        Vec3 ax0 = nrm(rig.hx), ax1 = nrm(rig.hy), ax2 = nrm(rig.hz);
        auto skullPt = [&](double az, double el) -> std::pair<Vec3, Vec3> {
            double u = SKULL[0] * std::sin(az);
            double k = SKULL[1] * std::cos(az) * std::sin(el);
            double f = SKULL[2] * std::cos(az) * std::cos(el);
            double v = u / (SKULL[0] * SKULL[0]);
            double BA = k / (SKULL[1] * SKULL[1]);
            double uA = f / (SKULL[2] * SKULL[2]);
            Vec3 n = nrm(add(add({ax0.x * v, ax0.y * v, ax0.z * v}, ax1, BA), ax2, uA));
            return {rig.hp(u, k, f), n};
        };
        auto headStripe = [&](double az0, double el0, double az1, double el1, double w, int steps) {
            drawStripeBand(ctx, [&](double BA) -> BandPt {
                double uA = (BA + 1.0) * 0.5;
                auto [p0, n0] = skullPt(mix(az0, az1, uA), mix(el0, el1, uA));
                auto [p1, n1] = skullPt(mix(az0, az1, uA + 0.03), mix(el0, el1, uA + 0.03));
                return {p0, n0, nrm(cross(sub(p1, p0), n0))};
            }, w, steps, 1.2);
        };

        double S = 1.0 - clamp(y.spinner.alpha, 0.0, 1.0);
        double U = ctx.globalAlpha();
        ctx.beginPath();
        for (double m : {1.0, -1.0}) {
            headStripe(m * 0.98, 0.02, m * 1.5, -0.25, 1.25, 8);
            headStripe(m * 0.94, -0.42, m * 1.42, -0.95, 1.2, 8);
            headStripe(m * 0.36, 1.85, m * 0.42, 2.75, 1.5, 10);
        }
        headStripe(0.0, 1.75, 0.0, 2.95, 1.7, 12);
        ctx.fill();

        if (S > 0.01) {
            ctx.setGlobalAlpha(U * S);
            ctx.beginPath();
            headStripe(0.0, 0.62, 0.0, 1.6, 1.7, 12);
            for (double m : {1.0, -1.0}) {
                headStripe(m * 0.27, 0.68, m * 0.3, 1.5, 1.5, 12);
            }
            ctx.fill();
            ctx.setGlobalAlpha(U);
        }
    }

    // 3D spherical-cap patch projected onto an arbitrary 3D ellipsoid (same math as cat.js LA()/tA()).
    // Ensures calico markings wrap smoothly around the 3D body & skull from every camera angle.
    struct EllipsoidFrame {
        Vec3 q, e1, e2;
        Proj2 center;
        Proj2 ax[3];
        double depth;

        std::pair<double, double> at(double x, double y, double z) const {
            return {center.x + ax[0].x * x + ax[1].x * y + ax[2].x * z,
                    center.y + ax[0].y * x + ax[1].y * y + ax[2].y * z};
        }
        std::pair<double, double> rim(double ang) const {
            double cs = std::cos(ang), sn = std::sin(ang);
            return at(e1.x * cs + e2.x * sn, e1.y * cs + e2.y * sn, e1.z * cs + e2.z * sn);
        }
    };

    static EllipsoidFrame makeEllipsoidFrame(Vec3 center, Vec3 a0, Vec3 a1, Vec3 a2) {
        Vec3 viewDir{0.0, SE, CE};
        double d0 = dot(a0, viewDir) / std::max(1e-9, dot(a0, a0));
        double d1 = dot(a1, viewDir) / std::max(1e-9, dot(a1, a1));
        double d2 = dot(a2, viewDir) / std::max(1e-9, dot(a2, a2));
        Vec3 q = nrm({d0, d1, d2});
        Vec3 upRef = (std::fabs(q.y) < 0.9) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        Vec3 e1 = nrm(cross(upRef, q));
        Vec3 e2 = cross(q, e1);
        Proj2 cp = project(center);
        return {q, e1, e2, cp, {project(a0), project(a1), project(a2)}, cp.depth};
    }

    static void fillEllipsoidOutline(Canvas2D& ctx, const EllipsoidFrame& ef, RGBA col, int segs = 32) {
        ctx.setFillStyle(col);
        ctx.beginPath();
        for (int i = 0; i < segs; ++i) {
            auto pt = ef.rim(static_cast<double>(i) / segs * TAU);
            if (i == 0) ctx.moveTo(pt.first, pt.second);
            else ctx.lineTo(pt.first, pt.second);
        }
        ctx.closePath();
        ctx.fill();
    }

    // Draws a 3D circular patch (spherical cap) centered at local unit direction `dir` with cosine threshold `cosRad`.
    static void fillEllipsoidCap(Canvas2D& ctx, const EllipsoidFrame& ef, Vec3 dir, double cosRad, RGBA col, int steps = 28) {
        dir = nrm(dir);
        const Vec3& s = ef.q;
        double t = dot(dir, s);
        double sinR = std::sqrt(std::max(0.0, 1.0 - cosRad * cosRad));
        Vec3 q = sub(s, {dir.x * t, dir.y * t, dir.z * t});
        double V = vlen(q);
        Vec3 r = nrm(q, (std::fabs(dir.y) < 0.9) ? nrm({dir.z, 0.0, -dir.x}) : Vec3{1, 0, 0});
        Vec3 g = cross(dir, r);
        double C = (V < 1e-5) ? (t > 0 ? -2.0 : 2.0) : (-cosRad * t / (sinR * V));
        if (C >= 1.0 && t < cosRad) return;

        ctx.setFillStyle(col);
        ctx.beginPath();
        if (C >= 1.0) {
            for (int i = 0; i < 36; ++i) {
                auto pt = ef.rim(static_cast<double>(i) / 36.0 * TAU);
                if (i == 0) ctx.moveTo(pt.first, pt.second);
                else ctx.lineTo(pt.first, pt.second);
            }
            ctx.closePath();
            ctx.fill();
            return;
        }
        double L = (C <= -1.0) ? PI : std::acos(C);
        auto capPt = [&](double ang) -> Vec3 {
            double cs = sinR * std::cos(ang), sn = sinR * std::sin(ang);
            return {dir.x * cosRad + r.x * cs + g.x * sn,
                    dir.y * cosRad + r.y * cs + g.y * sn,
                    dir.z * cosRad + r.z * cs + g.z * sn};
        };
        std::vector<std::pair<double, double>> poly;
        int nArc = std::max(8, static_cast<int>(std::ceil(steps * L / PI)));
        poly.reserve(static_cast<size_t>(nArc) + 24);
        for (int i = 0; i <= nArc; ++i) {
            Vec3 p = capPt(L * (2.0 * i / nArc - 1.0));
            poly.push_back(ef.at(p.x, p.y, p.z));
        }
        if (L < PI) {
            Vec3 endP = capPt(L);
            double aStart = std::atan2(dot(endP, ef.e2), dot(endP, ef.e1));
            double aDir = std::atan2(dot(dir, ef.e2), dot(dir, ef.e1)) - aStart;
            double da = std::atan2(std::sin(aDir), std::cos(aDir));
            int nRim = std::max(2, static_cast<int>(std::ceil(std::fabs(da) * 6.0)));
            for (int i = 1; i < 2 * nRim; ++i) {
                poly.push_back(ef.rim(aStart + da * static_cast<double>(i) / nRim));
            }
        }
        if (poly.size() >= 3) {
            size_t n = poly.size();
            ctx.moveTo(0.5 * (poly[n - 1].first + poly[0].first), 0.5 * (poly[n - 1].second + poly[0].second));
            for (size_t i = 0; i < n; ++i) {
                const auto& cur = poly[i];
                const auto& nxt = poly[(i + 1) % n];
                ctx.quadraticCurveTo(cur.first, cur.second, 0.5 * (cur.first + nxt.first), 0.5 * (cur.second + nxt.second));
            }
            ctx.closePath();
            ctx.fill();
        }
    }

    void drawJianzhouBands(Canvas2D& ctx, const SolvedRig& rig, RGBA color, bool hi) const {
        ctx.setFillStyle(color);
        ctx.beginPath();
        auto spine = [&](double t) { return bez(rig.pelvis, rig.mid, rig.chest, t); };
        for (double t : {0.04, 0.27, 0.52, 0.72}) {
            Vec3 center = spine(t);
            Vec3 along = nrm(sub(spine(t + 0.01), spine(t - 0.01)));
            Vec3 normal = nrm(add(rig.back, along, -dot(rig.back, along)));
            Vec3 across = cross(along, normal);
            double radius = mix(14.6, 19.0 - 2.0 * t, rig.up);
            drawStripeBand(ctx, [&](double k) -> BandPt {
                double a = k * (t > 0.6 ? 0.84 : 1.21);
                Vec3 n = add(add({}, normal, std::cos(a)), across, std::sin(a));
                return {add(center, n, radius), n, along};
            }, 2.3, hi ? 24 : 14, 4.0);
        }
        ctx.fill();
    }

    static void drawJianzhouHead(Canvas2D& ctx, const EllipsoidFrame& head, const CoatPalette& pal) {
        fillEllipsoidOutline(ctx, head, pal.fur);
        // Classic white-blaze tabby cap on the unit sphere (matches the unified original head geometry)
        constexpr int slices = 48, rows = 7;
        auto sphere = [](double lon, double lat) -> Vec3 {
            return {std::sin(lon) * std::cos(lat), std::sin(lat), std::cos(lon) * std::cos(lat)};
        };
        static const auto cap = [sphere]() {
            std::array<std::array<Vec3, rows + 1>, slices + 1> mesh{};
            for (int i = 0; i <= slices; ++i) {
                double lon = TAU * i / slices - PI, a = std::abs(lon);
                double edge = -0.17 + 1.17 * std::exp(-a * a / (0.37 * 0.37)) + 0.15 * std::cos(a * 4.6)
                            - 0.28 * smooth(a, 1.5, 2.6) + 0.03 * std::sin(6.0 * lon);
                for (int j = 0; j <= rows; ++j)
                    mesh[i][j] = sphere(lon, mix(edge, PI / 2, static_cast<double>(j) / rows));
            }
            return mesh;
        }();
        ctx.setFillStyle(JIANZHOU_TABBY);
        ctx.beginPath();
        for (int i = 0; i < slices; ++i) {
            int first = rows, last = 0;
            for (int j = 0; j < rows; ++j) {
                Vec3 mid = add(add(cap[i][j], cap[i+1][j]), add(cap[i][j+1], cap[i+1][j+1]));
                if (dot(mid, head.q) <= 0.0) continue;
                first = std::min(first, j);
                last = j + 1;
            }
            if (first >= last) continue;
            for (int j = first; j <= last; ++j) {
                Vec3 v = cap[i][j];
                double sc = (j > 0) ? 1.045 : 1.0;
                auto [x, y] = head.at(v.x * sc, v.y * sc, v.z * sc);
                if (j == first) ctx.moveTo(x, y);
                else ctx.lineTo(x, y);
            }
            for (int j = last; j >= first; --j) {
                Vec3 v = cap[i+1][j];
                double sc = (j > 0) ? 1.045 : 1.0;
                auto [x, y] = head.at(v.x * sc, v.y * sc, v.z * sc);
                ctx.lineTo(x, y);
            }
            ctx.closePath();
        }
        ctx.fill();

        // Tapered tabby stripes on the forehead, cheeks, and back of the head (scaled cleanly for HEAD_SCALE = 0.8)
        static constexpr double marks[][5] = {
            {0.29,0.57,0.36,1.25,1.25}, {0.55,0.63,0.79,1.14,1.18},
            {0.88,0.18,1.55,-0.05,1.08}, {1.04,-0.06,1.53,-0.29,0.85},
            {2.45,0.14,2.68,1.26,1.55}, {2.96,0.06,3.03,1.37,1.65}
        };
        ctx.setFillStyle(pal.stripe);
        ctx.beginPath();
        for (double side : {-1.0, 1.0}) {
            for (const auto& [a,b,c,e,w] : marks) {
                Vec3 m = sphere(side * (a+c) * 0.5, (b+e) * 0.5);
                double vis = smooth(dot(m, head.q), 0.0, 0.42);
                if (vis <= 0.0) continue;
                Vec3 p = sphere(side*a, b), r = sphere(side*c, e);
                auto [x0,y0] = head.at(p.x,p.y,p.z);
                auto [x1,y1] = head.at(m.x,m.y,m.z);
                auto [x2,y2] = head.at(r.x,r.y,r.z);
                double width = w * vis / std::max(0.1, std::hypot(x2-x0, y2-y0));
                double dx = (y2-y0) * width, dy = (x0-x2) * width;
                ctx.moveTo(x0,y0);
                ctx.quadraticCurveTo(x1+2*dx,y1+2*dy,x2,y2);
                ctx.quadraticCurveTo(x1-2*dx,y1-2*dy,x0,y0);
                ctx.closePath();
            }
        }
        ctx.fill();
    }

    // Calico and Jianzhou share the same depth ordering and white socks.
    void drawPatchedCoat(Canvas2D& ctx, const SolvedRig& rig, const CoatPalette& pal, bool hi) {
        const RGBA colOrange = pal.custom ? pal.stripe : RGBA::fromHex(0xEE8E35); // Exact ginger orange matching ORANGE_PAL
        const RGBA colBlack  = pal.custom ? pal.customAccent : RGBA::fromHex(0x231F1E); // Rich warm ink-charcoal matching BLACK_PAL
        const RGBA colWhite  = pal.fur;                 // Warm milk-white (#EBE5D9)

        // Build 3D torso ellipsoid frame anchored to pelvis -> chest spine
        Vec3 spineVec = sub(rig.chest, rig.pelvis);
        double halfLen = vlen(spineVec) * 0.5;
        Vec3 fwd = nrm(spineVec, {0, 0, 1});
        Vec3 up = nrm(add(rig.back, fwd, -dot(rig.back, fwd)), {0, 1, 0});
        Vec3 right = cross(up, fwd); // +1 = cat's left side (matching rig convention)
        double gUp = rig.up;
        double slScale = clamp(std::pow(28.0 / std::max(rig.sl, 8.0), 0.25), 0.93, 1.13);
        double bodyR = mix(15.2, 19.2, gUp) * slScale;
        Vec3 bodyCenter = lerpV(rig.pelvis, rig.chest, 0.48);
        EllipsoidFrame bodyEF = makeEllipsoidFrame(
            bodyCenter,
            {right.x * (bodyR + 1.4), right.y * (bodyR + 1.4), right.z * (bodyR + 1.4)},
            {up.x * (bodyR + 1.2),    up.y * (bodyR + 1.2),    up.z * (bodyR + 1.2)},
            {fwd.x * (halfLen + bodyR + 1.5), fwd.y * (halfLen + bodyR + 1.5), fwd.z * (halfLen + bodyR + 1.5)}
        );

        // Build 3D skull ellipsoid frame (1.08x so it cleanly covers ear-melt skull base with zero chin fringe)
        EllipsoidFrame headEF = makeEllipsoidFrame(
            rig.head,
            {rig.hx.x * (SKULL[0] * 1.08), rig.hx.y * (SKULL[0] * 1.08), rig.hx.z * (SKULL[0] * 1.08)},
            {rig.hy.x * (SKULL[1] * 1.08), rig.hy.y * (SKULL[1] * 1.08), rig.hy.z * (SKULL[1] * 1.08)},
            {rig.hz.x * (SKULL[2] * 1.08), rig.hz.y * (SKULL[2] * 1.08), rig.hz.z * (SKULL[2] * 1.08)}
        );

        // Paint each ear cleanly using its smooth capsule-hull SDF contour (zero slice gaps!)
        auto paintEarPatch = [&](int earPart, RGBA col) {
            int box[4];
            partBox(earPart, box);
            marchingSquares(partSDF_[earPart].data(), 0.3, 2, box);
            ctx.setFillStyle(col);
            traceContours(ctx);
            ctx.fill();
        };

        // Depth-tested tail bands.
        auto paintTailPatches = [&]() {
            auto paintTailSpan = [&](int iStart, int iEnd, RGBA col) {
                ctx.setFillStyle(col);
                ctx.beginPath();
                for (int i = iStart; i <= iEnd; ++i) {
                    Proj2 p0 = project(rig.tail[i]);
                    if (depthAt(p0.x, p0.y, 1 << PART_TAIL) <= p0.depth + 3.5) {
                        double r0 = SolvedRig::tailR(i) + 1.4;
                        ctx.moveTo(p0.x + r0, p0.y);
                        ctx.arc(p0.x, p0.y, r0, 0.0, TAU);
                    }
                    if (i < iEnd) {
                        Proj2 pm = project(lerpV(rig.tail[i], rig.tail[i + 1], 0.5));
                        if (depthAt(pm.x, pm.y, 1 << PART_TAIL) <= pm.depth + 3.5) {
                            double rm = SolvedRig::tailR(i + 0.5) + 1.4;
                            ctx.moveTo(pm.x + rm, pm.y);
                            ctx.arc(pm.x, pm.y, rm, 0.0, TAU);
                        }
                    }
                }
                ctx.fill();
            };
            if (rig.jianzhou) {
                paintTailSpan(0, TAIL_N, JIANZHOU_TABBY);
                // Flat-ended rings don't bleed into each other as the tail bends.
                ctx.setFillStyle(pal.stripe);
                ctx.beginPath();
                for (int i = 1; i < TAIL_N - 1; i += 2) {
                    Proj2 a = project(rig.tail[i-1]), b = project(rig.tail[i]);
                    double r = SolvedRig::tailR(i) + 1.1;
                    if (depthAt(b.x, b.y, 1 << PART_TAIL) > b.depth + r) continue;
                    double w = r / std::max(0.1, std::hypot(b.x-a.x, b.y-a.y));
                    double x = (b.y-a.y)*w, y = (a.x-b.x)*w;
                    ctx.moveTo(a.x+x, a.y+y);
                    ctx.lineTo(b.x+x, b.y+y);
                    ctx.lineTo(b.x-x, b.y-y);
                    ctx.lineTo(a.x-x, a.y-y);
                    ctx.closePath();
                }
                ctx.fill();
                paintTailSpan(TAIL_N-1, TAIL_N, pal.stripe);
                return;
            }
            paintTailSpan(3, 6, colOrange);
            paintTailSpan(7, TAIL_N, colBlack);
        };

        // Keep saddle markings on the back, leaving the chest and belly white.
        auto paintBodyPatches = [&]() {
            if (rig.jianzhou) {
                fillEllipsoidCap(ctx, bodyEF, {0, 1, -0.24}, 0.42, JIANZHOU_TABBY);
                drawJianzhouBands(ctx, rig, pal.stripe, hi);
                return;
            }
            // Warm orange patch on upper-right back & shoulder (kept high enough so chest/neck stays white)
            fillEllipsoidCap(ctx, bodyEF, {-0.58, 0.72, 0.24}, 0.55, colOrange);
            // Charcoal-black saddle patch across upper-left back & rump
            fillEllipsoidCap(ctx, bodyEF, {0.58, 0.68, -0.34}, 0.52, colBlack);
            // Cute orange haunch/hip spot on left rear (balances left 3/4 view!)
            fillEllipsoidCap(ctx, bodyEF, {0.84, 0.26, -0.48}, 0.72, colOrange);
            // Cute charcoal-black flank spot on right rear (balances right 3/4 view!)
            fillEllipsoidCap(ctx, bodyEF, {-0.80, 0.38, -0.46}, 0.74, colBlack);
        };

        // Re-paint white lower socks & paws using per-point depth testing so rear legs never cut ugly holes
        // into the torso's calico/tabby rump patches or flicker in depth during walk/run/back views (Issue #8).
        auto paintCloserWhiteLegs = [&](double refDepth, bool foreground = false) {
            for (int idx = 0; idx < 4; ++idx) {
                const auto& lg = rig.legs[idx];
                Proj2 pawP = project(lg.paw);
                Proj2 kneeP = project(lg.knee);
                if (std::max(pawP.depth, kneeP.depth) <= refDepth + 1.5) continue;
                int legMask = (1 << (idx + 1));
                Vec3 aA = lerpV(lg.hip, lg.front ? rig.chest : rig.pelvis, 0.22);
                Vec3 midK{lg.knee.x * 1.7 - (lg.hip.x + lg.paw.x) * 0.35,
                          lg.knee.y * 1.7 - (lg.hip.y + lg.paw.y) * 0.35,
                          lg.knee.z * 1.7 - (lg.hip.z + lg.paw.z) * 0.35};
                // Front legs keep crisp lower-forearm socks; rear legs stay neatly on lower ankle & paw
                // so hip/rump orange & black saddle markings remain smooth and continuous from 360 deg.
                int sStart = lg.front ? 3 : 4;
                double r0 = lg.front ? 6.2 : 6.0;
                double r1 = lg.front ? 5.6 : 5.4;
                auto buildSock = [&]() {
                    ctx.beginPath();
                    for (int s = sStart; s <= 6; ++s) {
                        double t = static_cast<double>(s) / 6.0;
                        Proj2 pt = project(bez(aA, midK, lg.paw, t));
                        if (depthAt(pt.x, pt.y, legMask) > pt.depth + 2.2) continue;
                        double rad = (1 - t) * (1 - t) * r0 + 2 * t * (1 - t) * r1 + t * t * 5.0;
                        ctx.moveTo(pt.x + rad, pt.y);
                        ctx.arc(pt.x, pt.y, rad, 0.0, TAU);
                    }
                    Proj2 fp = project(lg.foot);
                    if (depthAt(fp.x, fp.y, legMask) <= fp.depth + 2.2) {
                        ctx.moveTo(fp.x + 5.5, fp.y);
                        ctx.arc(fp.x, fp.y, 5.5, 0.0, TAU);
                    }
                };
                if (foreground) {
                    // Paws that pass in front of the head get a soft contact
                    // shadow + brighter glove so the overlap reads as real
                    // depth, not as a flat patch on white chest fur.
                    ctx.save();
                    ctx.translate(0.85, 1.15);
                    ctx.setFillStyle(RGBA::fromHex(0xD8CFC1, 170));
                    buildSock();
                    ctx.fill();
                    ctx.restore();
                    ctx.setFillStyle(RGBA::fromHex(0xF8F5EF));
                } else {
                    ctx.setFillStyle(colWhite);
                }
                buildSock();
                ctx.fill();
            }
        };

        // Paint head + classic asymmetric "八字开脸" calico bangs + smooth solid colored ears.
        // Note: partSDF_[PART_EARL/R] includes the skull base for smooth ear-melt, so we paint
        // both ears FIRST and then paint the creamy-white skull + forehead patches on top —
        // leaving silky-smooth colored ear silhouettes seamlessly joined to the matching bangs!
        auto paintHeadAndEars = [&]() {
            if (rig.jianzhou) {
                paintEarPatch(PART_EARL, JIANZHOU_TABBY);
                paintEarPatch(PART_EARR, JIANZHOU_TABBY);
                drawJianzhouHead(ctx, headEF, pal);
                return;
            }
            double earLDepth = project(rig.earLTip).depth;
            double earRDepth = project(rig.earRTip).depth;
            bool leftCloser = (earLDepth >= earRDepth);
            // Far ear then closer ear (smooth SDF contours)
            paintEarPatch(leftCloser ? PART_EARR : PART_EARL, leftCloser ? colBlack : colOrange);
            paintEarPatch(leftCloser ? PART_EARL : PART_EARR, leftCloser ? colOrange : colBlack);
            // Clean creamy-white skull base ("开脸" white muzzle, cheeks, chin & center blaze)
            fillEllipsoidOutline(ctx, headEF, colWhite, 36);
            // Slightly expanded cap frame (1.035x) eliminates the 0.5px alpha seam at the ear-skull junction
            EllipsoidFrame headCapEF = makeEllipsoidFrame(
                rig.head,
                {rig.hx.x * (SKULL[0] * 1.115), rig.hx.y * (SKULL[0] * 1.115), rig.hx.z * (SKULL[0] * 1.115)},
                {rig.hy.x * (SKULL[1] * 1.115), rig.hy.y * (SKULL[1] * 1.115), rig.hy.z * (SKULL[1] * 1.115)},
                {rig.hz.x * (SKULL[2] * 1.115), rig.hz.y * (SKULL[2] * 1.115), rig.hz.z * (SKULL[2] * 1.115)}
            );
            // Left upper forehead / temple patch in warm orange (#EE8E35), joining orange left ear
            fillEllipsoidCap(ctx, headCapEF, {0.72, 0.72, 0.24}, 0.56, colOrange);
            // Right upper crown / temple patch in warm charcoal-black (#231F1E), joining black right ear
            fillEllipsoidCap(ctx, headCapEF, {-0.72, 0.70, 0.18}, 0.58, colBlack);
            // Warm orange accent on back-left of skull (keeps rear view cute & balanced!)
            fillEllipsoidCap(ctx, headCapEF, {0.38, 0.44, -0.82}, 0.70, colOrange);
        };

        // Depth-ordered painter's pass (clean 3D layering from all 360 deg!)
        double tailDepth = project(rig.tail[TAIL_N / 2]).depth;
        bool tailInFrontOfBody = (tailDepth > bodyEF.depth);
        bool headInFrontOfBody = (headEF.depth >= bodyEF.depth - 2.0);
        bool tailInFrontOfHead = (tailDepth > headEF.depth + 4.0);

        if (!tailInFrontOfBody) paintTailPatches();
        if (!headInFrontOfBody) paintHeadAndEars();

        paintBodyPatches();
        paintCloserWhiteLegs(bodyEF.depth);

        if (tailInFrontOfBody && !tailInFrontOfHead) paintTailPatches();
        if (headInFrontOfBody) paintHeadAndEars();
        if (tailInFrontOfBody && tailInFrontOfHead) paintTailPatches();

        paintCloserWhiteLegs(headEF.depth + 4.0, true);
    }

    struct DecalPt { double u, v, f; bool ok; };

    struct DecalProjector {
        const CatRig* rig;
        const SolvedRig* solved;
        double h, p, T, F;
        Vec3 iA, W;

        DecalPt eval(double b, double qA) const {
            double i = h + iA.x * b + W.x * qA;
            double I = p + iA.y * b + W.y * qA;
            double E = T + iA.z * b + W.z * qA;
            double S = 1.0 / std::sqrt((i / SKULL[0]) * (i / SKULL[0]) +
                                       (I / SKULL[1]) * (I / SKULL[1]) +
                                       (E / SKULL[2]) * (E / SKULL[2]));
            i *= S; I *= S; E *= S;
            double U = i / (SKULL[0] * SKULL[0]);
            double m = I / (SKULL[1] * SKULL[1]);
            double D = E / (SKULL[2] * SKULL[2]);
            double u = std::sqrt(U * U + m * m + D * D);
            double k = solved->hx.y * U + solved->hy.y * m + solved->hz.y * D;
            double f = solved->hx.z * U + solved->hy.z * m + solved->hz.z * D;
            Vec3 v = solved->hp(i, I, E);
            double BA = (k * SE + f * CE) / u / HEAD_SCALE;
            double uA = v.x;
            double AA = v.z * SE - v.y * CE;
            double N = v.z * CE + v.y * SE;
            return {uA, AA, BA, BA > 0.06 && rig->depthAt(uA, AA, 1 << PART_SKULL) < N + F};
        }
    };

    DecalProjector makeDecal(const SolvedRig& solved, double az, double el, double bias = 0.3) const {
        double A = std::sin(az) * std::cos(el);
        double e = std::sin(el);
        double a = std::cos(az) * std::cos(el);
        double c = 1.0 / std::sqrt((A / SKULL[0]) * (A / SKULL[0]) +
                                   (e / SKULL[1]) * (e / SKULL[1]) +
                                   (a / SKULL[2]) * (a / SKULL[2]));
        double h = A * c, p = e * c, T = a * c;
        Vec3 R = nrm({h / (SKULL[0] * SKULL[0]), p / (SKULL[1] * SKULL[1]), T / (SKULL[2] * SKULL[2])});
        Vec3 iA = nrm({R.z, 0.0, -R.x}, {1, 0, 0});
        Vec3 W = cross(R, iA);
        return {this, &solved, h, p, T, bias, iA, W};
    }

    static RGBA mixColor(RGBA a, RGBA b, double t) {
        return RGBA{
            static_cast<uint8_t>(std::lround(mix(a.r, b.r, t))),
            static_cast<uint8_t>(std::lround(mix(a.g, b.g, t))),
            static_cast<uint8_t>(std::lround(mix(a.b, b.b, t))),
            a.a
        };
    }

    static RGBA rampColor(const std::pair<double, RGBA>* stops, size_t count, double t) {
        if (count == 0) return RGBA{0, 0, 0, 255};
        if (t <= stops[0].first) return stops[0].second;
        for (size_t i = 1; i < count; ++i) {
            if (t <= stops[i].first) {
                double span = stops[i].first - stops[i - 1].first;
                double u = span > 1e-9 ? (t - stops[i - 1].first) / span : 1.0;
                return mixColor(stops[i - 1].second, stops[i].second, clamp(u, 0.0, 1.0));
            }
        }
        return stops[count - 1].second;
    }

    // Filled ellipse in the same face-decal space used by Resources/blobs.js.
    void drawFaceEllipse(Canvas2D& ctx, const SolvedRig& rig, double az, double el,
                         double rx, double ry, double rot, RGBA color,
                         double alphaMul = 1.0, double scale = 1.0,
                         double falloff = 0.4) const {
        DecalProjector f = makeDecal(rig, az, el, falloff);
        const int n = 64;
        const double cs = std::cos(rot), sn = std::sin(rot);
        std::vector<DecalPt> pts;
        pts.reserve(n);
        for (int i = 0; i < n; ++i) {
            double a = static_cast<double>(i) / n * TAU;
            double x = std::cos(a) * rx * scale;
            double yv = std::sin(a) * ry * scale;
            DecalPt p = f.eval(x * cs - yv * sn, x * sn + yv * cs);
            if (p.ok) pts.push_back(p);
        }
        if (pts.size() < static_cast<size_t>(std::max(6.0, n * 0.35))) return;

        double oldAlpha = ctx.globalAlpha();
        ctx.save();
        ctx.setGlobalAlpha(oldAlpha * clamp(alphaMul, 0.0, 1.0));
        ctx.setFillStyle(color);
        ctx.beginPath();
        ctx.moveTo((pts.back().u + pts[0].u) * 0.5, (pts.back().v + pts[0].v) * 0.5);
        for (size_t i = 0; i < pts.size(); ++i) {
            const DecalPt& p = pts[i];
            const DecalPt& next = pts[(i + 1) % pts.size()];
            ctx.quadraticCurveTo(p.u, p.v, (p.u + next.u) * 0.5, (p.v + next.v) * 0.5);
        }
        ctx.closePath();
        ctx.fill();
        ctx.restore();
    }

    // Soft radial-edge version of the face masks (CatBlobs.softFace), approximated
    // with concentric alpha shells because the native canvas has no gradients.
    void drawSoftFaceBlob(Canvas2D& ctx, const SolvedRig& rig, double az, double el,
                          double rx, double ry, double rot, RGBA color,
                          double falloff = 0.38) const {
        double ratio = std::min(std::fabs(rx), std::fabs(ry)) /
                       std::max(0.001, std::max(std::fabs(rx), std::fabs(ry)));
        double core = 0.68;
        double edge = std::max(core + 0.02, std::min(0.98, ratio * 0.98));
        const int layers = 5;
        for (int i = layers - 1; i >= 0; --i) {
            double s = core + (edge - core) * (static_cast<double>(i + 1) / layers);
            drawFaceEllipse(ctx, rig, az, el, rx, ry, rot, color, 0.24, s, falloff);
        }
        drawFaceEllipse(ctx, rig, az, el, rx, ry, rot, color, 1.0, core, falloff);
    }

    void paintEarSolid(Canvas2D& ctx, int earPart, RGBA color) {
        int box[4];
        partBox(earPart, box);
        marchingSquares(partSDF_[earPart].data(), 0.3, 2, box);
        ctx.setFillStyle(color);
        traceContours(ctx);
        ctx.fill();
    }

    void paintTailGradient(Canvas2D& ctx, const SolvedRig& rig,
                           const std::pair<double, RGBA>* stops, size_t count) const {
        const int steps = TAIL_N * 4;
        for (int s = 0; s < steps; ++s) {
            double u = static_cast<double>(s) / steps * TAIL_N;
            int i = std::min(TAIL_N - 1, static_cast<int>(u));
            double f = u - i;
            Proj2 p = project(lerpV(rig.tail[i], rig.tail[i + 1], f));
            if (depthAt(p.x, p.y, 1 << PART_TAIL) > p.depth + 3.5) continue;
            double r = SolvedRig::tailR(u) + 1.4;
            ctx.setFillStyle(rampColor(stops, count, static_cast<double>(s) / steps));
            ctx.beginPath();
            ctx.moveTo(p.x + r, p.y);
            ctx.arc(p.x, p.y, r, 0.0, TAU);
            ctx.fill();
        }
    }

    void paintSiameseLegs(Canvas2D& ctx, const SolvedRig& rig,
                          const std::pair<double, RGBA>* stops, size_t count) const {
        for (int idx = 0; idx < 4; ++idx) {
            const auto& lg = rig.legs[idx];
            int legMask = (1 << (idx + 1));
            Vec3 aA = lerpV(lg.hip, lg.front ? rig.chest : rig.pelvis, 0.22);
            Vec3 midK{lg.knee.x * 1.7 - (lg.hip.x + lg.paw.x) * 0.35,
                      lg.knee.y * 1.7 - (lg.hip.y + lg.paw.y) * 0.35,
                      lg.knee.z * 1.7 - (lg.hip.z + lg.paw.z) * 0.35};
            double r0 = lg.front ? 6.2 : 6.0;
            double r1 = lg.front ? 5.6 : 5.4;
            const int steps = 20;
            for (int s = 0; s <= steps; ++s) {
                double t = static_cast<double>(s) / steps;
                Proj2 p = project(bez(aA, midK, lg.paw, t));
                if (depthAt(p.x, p.y, legMask) > p.depth + 2.2) continue;
                double rad = (1 - t) * (1 - t) * r0 + 2 * t * (1 - t) * r1 + t * t * 5.0;
                ctx.setFillStyle(rampColor(stops, count, t));
                ctx.beginPath();
                ctx.moveTo(p.x + rad, p.y);
                ctx.arc(p.x, p.y, rad, 0.0, TAU);
                ctx.fill();
            }
            Proj2 fp = project(lg.foot);
            if (depthAt(fp.x, fp.y, legMask) <= fp.depth + 2.2) {
                ctx.setFillStyle(stops[count - 1].second);
                ctx.beginPath();
                ctx.moveTo(fp.x + 5.5, fp.y);
                ctx.arc(fp.x, fp.y, 5.5, 0.0, TAU);
                ctx.fill();
            }
        }
    }

    // 奶牛猫: a milk-white tuxedo cat with charcoal ears, cap, back saddle,
    // rump spot and tail. Patches have feathered edges for natural transitions.
    // The lime-green eyes get their own iris + vertical slit-pupil pass below.
    void drawCowCoat(Canvas2D& ctx, const SolvedRig& rig, const CoatPalette& pal, bool hi) {
        const RGBA ink = RGBA::fromHex(0x1D1C1A);
        const RGBA milk = RGBA::fromHex(0xF8F5EF);

        Vec3 spineVec = sub(rig.chest, rig.pelvis);
        double halfLen = vlen(spineVec) * 0.5;
        Vec3 fwd = nrm(spineVec, {0, 0, 1});
        Vec3 up = nrm(add(rig.back, fwd, -dot(rig.back, fwd)), {0, 1, 0});
        Vec3 right = cross(up, fwd); // +1 = cat's left side (viewer's right from the front)
        double gUp = rig.up;
        double slScale = clamp(std::pow(28.0 / std::max(rig.sl, 8.0), 0.25), 0.93, 1.13);
        double bodyR = mix(15.2, 19.2, gUp) * slScale;
        Vec3 bodyCenter = lerpV(rig.pelvis, rig.chest, 0.48);
        EllipsoidFrame bodyEF = makeEllipsoidFrame(
            bodyCenter,
            {right.x * (bodyR + 1.4), right.y * (bodyR + 1.4), right.z * (bodyR + 1.4)},
            {up.x * (bodyR + 1.2),    up.y * (bodyR + 1.2),    up.z * (bodyR + 1.2)},
            {fwd.x * (halfLen + bodyR + 1.5), fwd.y * (halfLen + bodyR + 1.5), fwd.z * (halfLen + bodyR + 1.5)}
        );
        EllipsoidFrame headEF = makeEllipsoidFrame(
            rig.head,
            {rig.hx.x * (SKULL[0] * 1.08), rig.hx.y * (SKULL[0] * 1.08), rig.hx.z * (SKULL[0] * 1.08)},
            {rig.hy.x * (SKULL[1] * 1.08), rig.hy.y * (SKULL[1] * 1.08), rig.hy.z * (SKULL[1] * 1.08)},
            {rig.hz.x * (SKULL[2] * 1.08), rig.hz.y * (SKULL[2] * 1.08), rig.hz.z * (SKULL[2] * 1.08)}
        );
        EllipsoidFrame headCapEF = makeEllipsoidFrame(
            rig.head,
            {rig.hx.x * (SKULL[0] * 1.115), rig.hx.y * (SKULL[0] * 1.115), rig.hx.z * (SKULL[0] * 1.115)},
            {rig.hy.x * (SKULL[1] * 1.115), rig.hy.y * (SKULL[1] * 1.115), rig.hy.z * (SKULL[1] * 1.115)},
            {rig.hz.x * (SKULL[2] * 1.115), rig.hz.y * (SKULL[2] * 1.115), rig.hz.z * (SKULL[2] * 1.115)}
        );

        // Soft fur transitions: a few feathered rings take the place of a hard
        // vector edge, so charcoal markings melt naturally into the milk coat.
        auto softCap = [&](const EllipsoidFrame& ef, Vec3 dir, double cosRad, RGBA col) {
            const double savedAlpha = ctx.globalAlpha();
            constexpr double spread[6] = {0.110, 0.088, 0.066, 0.044, 0.022, 0.0};
            constexpr double opacity[6] = {0.08, 0.11, 0.16, 0.22, 0.32, 1.0};
            for (int layer = 0; layer < 6; ++layer) {
                ctx.setGlobalAlpha(savedAlpha * opacity[layer]);
                fillEllipsoidCap(ctx, ef, dir, std::max(0.05, cosRad - spread[layer]), col);
            }
            ctx.setGlobalAlpha(savedAlpha);
        };
        auto softFace = [&](double az, double el, double rx, double ry, double rot) {
            const double savedAlpha = ctx.globalAlpha();
            constexpr double size[6] = {1.20, 1.16, 1.12, 1.08, 1.04, 1.0};
            constexpr double opacity[6] = {0.08, 0.11, 0.16, 0.22, 0.32, 1.0};
            for (int layer = 0; layer < 6; ++layer) {
                ctx.setGlobalAlpha(savedAlpha * opacity[layer]);
                drawFaceEllipse(ctx, rig, az, el, rx * size[layer], ry * size[layer],
                                rot, milk, 1.0, 1.0, 0.30);
            }
            ctx.setGlobalAlpha(savedAlpha);
        };

        auto paintBodyPatches = [&]() {
            // Broad Holstein saddle over the top of the back, biased toward the
            // cat's left flank (viewer's right when facing the cat).
            softCap(bodyEF, {0.10, 0.96, 0.18}, 0.67, ink);
            softCap(bodyEF, {0.26, 0.93, -0.18}, 0.67, ink);
            softCap(bodyEF, {0.38, 0.78, -0.52}, 0.70, ink);
            // Separate round cow spot on the left rump.
            softCap(bodyEF, {0.88, 0.16, -0.46}, 0.86, ink);
        };

        auto paintHead = [&]() {
            // Solid charcoal ears first; the pale muzzle and blaze go on the cap.
            paintEarSolid(ctx, PART_EARL, ink);
            paintEarSolid(ctx, PART_EARR, ink);
            fillEllipsoidOutline(ctx, headEF, ink, 36);
            // Tuxedo lower face: white muzzle, chin, cheeks and chest is already white.
            softCap(headCapEF, {0.0, -0.58, 0.81}, 0.90, milk);
            softCap(headCapEF, {0.0, -0.78, 0.62}, 0.86, milk);
            // The classic upside-down white blaze between the eyes: wide at
            // the nose bridge, narrowing to a point on the forehead.
            softFace(0.0, 0.02, 4.8, 4.8, 0.0);
            softFace(0.0, 0.34, 4.0, 7.5, 0.0);
            softFace(0.0, 0.74, 1.35, 3.0, 0.0);
        };

        // Restore snowy white legs/lower paws after the dark saddle is painted.
        auto paintCloserWhiteLegs = [&](double refDepth, bool foreground = false) {
            for (int idx = 0; idx < 4; ++idx) {
                const auto& lg = rig.legs[idx];
                Proj2 pawP = project(lg.paw);
                Proj2 kneeP = project(lg.knee);
                if (std::max(pawP.depth, kneeP.depth) <= refDepth + 1.5) continue;
                int legMask = (1 << (idx + 1));
                Vec3 aA = lerpV(lg.hip, lg.front ? rig.chest : rig.pelvis, 0.22);
                Vec3 midK{lg.knee.x * 1.7 - (lg.hip.x + lg.paw.x) * 0.35,
                          lg.knee.y * 1.7 - (lg.hip.y + lg.paw.y) * 0.35,
                          lg.knee.z * 1.7 - (lg.hip.z + lg.paw.z) * 0.35};
                int sStart = lg.front ? 3 : 4;
                double r0 = lg.front ? 6.2 : 6.0;
                double r1 = lg.front ? 5.6 : 5.4;
                auto buildSock = [&]() {
                    ctx.beginPath();
                    for (int s = sStart; s <= 6; ++s) {
                        double t = static_cast<double>(s) / 6.0;
                        Proj2 pt = project(bez(aA, midK, lg.paw, t));
                        if (depthAt(pt.x, pt.y, legMask) > pt.depth + 2.2) continue;
                        double rad = (1 - t) * (1 - t) * r0 + 2 * t * (1 - t) * r1 + t * t * 5.0;
                        ctx.moveTo(pt.x + rad, pt.y);
                        ctx.arc(pt.x, pt.y, rad, 0.0, TAU);
                    }
                    Proj2 fp = project(lg.foot);
                    if (depthAt(fp.x, fp.y, legMask) <= fp.depth + 2.2) {
                        ctx.moveTo(fp.x + 5.5, fp.y);
                        ctx.arc(fp.x, fp.y, 5.5, 0.0, TAU);
                    }
                };
                if (foreground) {
                    ctx.save();
                    ctx.translate(0.85, 1.15);
                    ctx.setFillStyle(RGBA::fromHex(0xC8C0B3, 150));
                    buildSock();
                    ctx.fill();
                    ctx.restore();
                    ctx.setFillStyle(RGBA::fromHex(0xFFFFFF));
                } else {
                    ctx.setFillStyle(milk);
                }
                buildSock();
                ctx.fill();
            }
        };

        bool headInFront = (headEF.depth >= bodyEF.depth - 2.0);
        if (!headInFront) paintHead();
        paintBodyPatches();
        paintCloserWhiteLegs(bodyEF.depth);
        if (headInFront) paintHead();
        paintCloserWhiteLegs(headEF.depth + 4.0, true);

        // The whole tail is charcoal black, like the reference tuxedo cat.
        static const std::pair<double, RGBA> tailStops[] = {
            {0.0, RGBA::fromHex(0x1D1C1A)},
            {1.0, RGBA::fromHex(0x1D1C1A)}
        };
        paintTailGradient(ctx, rig, tailStops, 2);
    }

    void drawRagdollCoat(Canvas2D& ctx, const SolvedRig& rig, const CoatPalette& pal, bool hi) {
        static const std::pair<double, RGBA> tailStops[] = {
            {0.00, RGBA::fromHex(0xF6F2EB)},
            {0.12, RGBA::fromHex(0xF6F2EB)},
            {0.30, RAGDOLL_POINT},
            {0.65, RAGDOLL_POINT_DARK},
            {1.00, RAGDOLL_POINT_DARK}
        };
        paintEarSolid(ctx, PART_EARL, RAGDOLL_POINT_DARK);
        paintEarSolid(ctx, PART_EARR, RAGDOLL_POINT_DARK);

        EllipsoidFrame headEF = makeEllipsoidFrame(
            rig.head,
            {rig.hx.x * (SKULL[0] * 1.08), rig.hx.y * (SKULL[0] * 1.08), rig.hx.z * (SKULL[0] * 1.08)},
            {rig.hy.x * (SKULL[1] * 1.08), rig.hy.y * (SKULL[1] * 1.08), rig.hy.z * (SKULL[1] * 1.08)},
            {rig.hz.x * (SKULL[2] * 1.08), rig.hz.y * (SKULL[2] * 1.08), rig.hz.z * (SKULL[2] * 1.08)}
        );
        fillEllipsoidOutline(ctx, headEF, pal.fur, 36);

        struct Blob { double az, el, rx, ry, rot; };
        static const Blob mask[] = {
            {-0.56,  0.32, 8.4, 7.8,  0.10},
            {-0.65, -0.12, 6.5, 5.8,  0.26},
            { 0.56,  0.32, 8.4, 7.8, -0.10},
            { 0.65, -0.12, 6.5, 5.8, -0.26}
        };
        for (const auto& b : mask)
            drawSoftFaceBlob(ctx, rig, b.az, b.el, b.rx, b.ry, b.rot, RAGDOLL_POINT);
        // Tail goes last: its depth-tested gradient must be able to cover the
        // head when an upward run curls the tail in front of it, while parts
        // that remain behind the head are still skipped by depthAt().
        paintTailGradient(ctx, rig, tailStops, 5);
    }

    void drawSiameseCoat(Canvas2D& ctx, const SolvedRig& rig, const CoatPalette& pal, bool hi) {
        static const std::pair<double, RGBA> tailStops[] = {
            {0.00, RGBA::fromHex(0xD9D2C9)},
            {0.12, SIAMESE_BODY_SHADE},
            {0.24, SIAMESE_LEG_MID},
            {0.38, SIAMESE_POINT},
            {0.56, SIAMESE_POINT_DARK},
            {1.00, SIAMESE_POINT_DARK}
        };
        static const std::pair<double, RGBA> legStops[] = {
            {0.00, RGBA::fromHex(0xD9D2C9)},
            {0.18, SIAMESE_BODY_SHADE},
            {0.45, SIAMESE_LEG_MID},
            {0.72, SIAMESE_POINT},
            {1.00, SIAMESE_POINT_DARK}
        };
        paintSiameseLegs(ctx, rig, legStops, 5);

        paintEarSolid(ctx, PART_EARL, SIAMESE_POINT_DARK);
        paintEarSolid(ctx, PART_EARR, SIAMESE_POINT_DARK);

        EllipsoidFrame headEF = makeEllipsoidFrame(
            rig.head,
            {rig.hx.x * (SKULL[0] * 1.08), rig.hx.y * (SKULL[0] * 1.08), rig.hx.z * (SKULL[0] * 1.08)},
            {rig.hy.x * (SKULL[1] * 1.08), rig.hy.y * (SKULL[1] * 1.08), rig.hy.z * (SKULL[1] * 1.08)},
            {rig.hz.x * (SKULL[2] * 1.08), rig.hz.y * (SKULL[2] * 1.08), rig.hz.z * (SKULL[2] * 1.08)}
        );
        fillEllipsoidOutline(ctx, headEF, pal.fur, 36);

        struct Blob { double az, el, rx, ry, rot, falloff; };
        static const Blob mask[] = {
            { 0.00,  0.80, 9.0,  8.5,  0.00, 0.4},
            { 0.00,  0.56, 7.5,  8.5,  0.00, 0.4},
            { 0.00,  0.32, 9.0, 10.0,  0.00, 0.4},
            {-0.58,  0.28, 8.6,  8.2,  0.10, 0.4},
            { 0.58,  0.28, 8.6,  8.2, -0.10, 0.4},
            {-0.32, -0.20, 5.4,  4.8,  0.15, 0.4},
            { 0.32, -0.20, 5.4,  4.8, -0.15, 0.4}
        };
        for (const auto& b : mask)
            drawFaceEllipse(ctx, rig, b.az, b.el, b.rx, b.ry, b.rot, SIAMESE_MASK, 1.0, 1.0, b.falloff);

        static const Blob cheeks[] = {
            {-0.80, -0.18, 3.2, 2.6,  0.10, 0.4},
            { 0.80, -0.18, 3.2, 2.6, -0.10, 0.4}
        };
        for (const auto& b : cheeks)
            drawFaceEllipse(ctx, rig, b.az, b.el, b.rx, b.ry, b.rot, pal.cheek, 0.90, 1.0, b.falloff);
        // Tail is painted after the head overlays so its depth-tested gradient
        // stays opaque when it swings in front of the head during upward runs.
        paintTailGradient(ctx, rig, tailStops, 6);
    }

    // Ruddy Abyssinian: warm red-orange ticked coat, cream muzzle/chest/underside,
    // green eyes, darker forehead strokes and tail rings.  The base shape, eyes,
    // nose and pink inner ears are shared with the other native coats.
    void drawAbyssinianCoat(Canvas2D& ctx, const SolvedRig& rig, const CatPose& Q,
                            const CoatPalette& pal, bool hi) {
        // Ticked rufus coat: draw the native stripe engine very faintly so the
        // body reads as softly banded rather than as a bold mackerel tabby.
        CoatPalette faint = pal;
        faint.stripe = RGBA{0x8B, 0x4A, 0x2D, 92};
        drawStripes(ctx, rig, Q, faint, hi);

        Vec3 spineVec = sub(rig.chest, rig.pelvis);
        double halfLen = vlen(spineVec) * 0.5;
        Vec3 fwd = nrm(spineVec, {0, 0, 1});
        Vec3 up = nrm(add(rig.back, fwd, -dot(rig.back, fwd)), {0, 1, 0});
        Vec3 right = cross(up, fwd);
        double gUp = rig.up;
        double slScale = clamp(std::pow(28.0 / std::max(rig.sl, 8.0), 0.25), 0.93, 1.13);
        double bodyR = mix(15.2, 19.2, gUp) * slScale;
        Vec3 bodyCenter = lerpV(rig.pelvis, rig.chest, 0.48);
        EllipsoidFrame bodyEF = makeEllipsoidFrame(
            bodyCenter,
            {right.x * (bodyR + 1.4), right.y * (bodyR + 1.4), right.z * (bodyR + 1.4)},
            {up.x * (bodyR + 1.2),    up.y * (bodyR + 1.2),    up.z * (bodyR + 1.2)},
            {fwd.x * (halfLen + bodyR + 1.5), fwd.y * (halfLen + bodyR + 1.5), fwd.z * (halfLen + bodyR + 1.5)}
        );
        EllipsoidFrame headEF = makeEllipsoidFrame(
            rig.head,
            {rig.hx.x * (SKULL[0] * 1.08), rig.hx.y * (SKULL[0] * 1.08), rig.hx.z * (SKULL[0] * 1.08)},
            {rig.hy.x * (SKULL[1] * 1.08), rig.hy.y * (SKULL[1] * 1.08), rig.hy.z * (SKULL[1] * 1.08)},
            {rig.hz.x * (SKULL[2] * 1.08), rig.hz.y * (SKULL[2] * 1.08), rig.hz.z * (SKULL[2] * 1.08)}
        );

        // Pale muzzle and chin (lower-front spherical cap on the skull).
        fillEllipsoidCap(ctx, headEF, {0.0, -0.36, 0.93}, 0.68, ABYSSINIAN_CREAM);
        fillEllipsoidCap(ctx, headEF, {0.0, -0.68, 0.73}, 0.80, ABYSSINIAN_CREAM);

        // Pale throat/chest bib and lower belly.
        fillEllipsoidCap(ctx, bodyEF, {0.0, -0.55, 0.83}, 0.68, ABYSSINIAN_CREAM);
        fillEllipsoidCap(ctx, bodyEF, {0.0, -0.93, -0.05}, 0.84, ABYSSINIAN_CREAM);

        // Dark tail rings and tip, depth-tested against the body.
        auto tailBand = [&](double startU, double endU, RGBA color) {
            int steps = std::max(2, static_cast<int>(std::ceil((endU - startU) * 5.0)));
            for (int i = 0; i < steps; ++i) {
                double u = startU + (endU - startU) * i / (steps - 1);
                int k = std::min(TAIL_N - 1, static_cast<int>(u));
                Proj2 p = project(lerpV(rig.tail[k], rig.tail[k + 1], u - k));
                if (depthAt(p.x, p.y, 1 << PART_TAIL) > p.depth + 3.5) continue;
                double r = SolvedRig::tailR(u) + 1.4;
                ctx.setFillStyle(color);
                ctx.beginPath();
                ctx.moveTo(p.x + r, p.y);
                ctx.arc(p.x, p.y, r, 0.0, TAU);
                ctx.fill();
            }
        };
        tailBand(3.0, 3.5, pal.stripe);
        tailBand(5.6, 6.35, pal.stripe);
        tailBand(8.3, 9.15, pal.stripe);
        tailBand(11.0, 12.0, pal.stripe);

        // Pale muzzle and chin; forehead markings and pink cheeks sit over it.
        drawSoftFaceBlob(ctx, rig, 0.0, -0.24, 10.0, 5.5, 0.0, ABYSSINIAN_CREAM, 0.4);
        drawFaceEllipse(ctx, rig, -0.30, -0.34, 4.2, 3.0, 0.15, ABYSSINIAN_CREAM, 0.85, 1.0, 0.4);
        drawFaceEllipse(ctx, rig, 0.30, -0.34, 4.2, 3.0, -0.15, ABYSSINIAN_CREAM, 0.85, 1.0, 0.4);

        drawFaceEllipse(ctx, rig, 0.0, 0.62, 1.2, 4.2, 0.0, pal.stripe, 0.92, 1.0, 0.4);
        drawFaceEllipse(ctx, rig, -0.30, 0.56, 0.95, 3.1, 0.25, pal.stripe, 0.88, 1.0, 0.4);
        drawFaceEllipse(ctx, rig, 0.30, 0.56, 0.95, 3.1, -0.25, pal.stripe, 0.88, 1.0, 0.4);
        drawFaceEllipse(ctx, rig, -0.53, 0.30, 1.35, 0.85, 0.35, pal.stripe, 0.70, 1.0, 0.4);
        drawFaceEllipse(ctx, rig, 0.53, 0.30, 1.35, 0.85, -0.35, pal.stripe, 0.70, 1.0, 0.4);

        drawFaceEllipse(ctx, rig, -0.78, -0.14, 3.2, 2.5, 0.10, pal.cheek, 0.80, 1.0, 0.4);
        drawFaceEllipse(ctx, rig, 0.78, -0.14, 3.2, 2.5, -0.10, pal.cheek, 0.80, 1.0, 0.4);
    }

    // Small gray wolf: cool gray coat, white muzzle/throat/belly, white-tipped
    // fluffy tail, bright blue eyes and pink inner ears/cheeks.
    void drawWolfCoat(Canvas2D& ctx, const SolvedRig& rig, const CoatPalette& pal, bool hi) {
        const std::pair<double, RGBA> tailStops[] = {
            {0.00, RGBA::fromHex(0xB3B6B9)},
            {0.50, RGBA::fromHex(0xB3B6B9)},
            {0.62, WOLF_WHITE},
            {1.00, WOLF_WHITE}
        };
        paintTailGradient(ctx, rig, tailStops, 4);

        Vec3 spineVec = sub(rig.chest, rig.pelvis);
        double halfLen = vlen(spineVec) * 0.5;
        Vec3 fwd = nrm(spineVec, {0, 0, 1});
        Vec3 up = nrm(add(rig.back, fwd, -dot(rig.back, fwd)), {0, 1, 0});
        Vec3 right = cross(up, fwd);
        double gUp = rig.up;
        double slScale = clamp(std::pow(28.0 / std::max(rig.sl, 8.0), 0.25), 0.93, 1.13);
        double bodyR = mix(15.2, 19.2, gUp) * slScale;
        Vec3 bodyCenter = lerpV(rig.pelvis, rig.chest, 0.48);
        EllipsoidFrame bodyEF = makeEllipsoidFrame(
            bodyCenter,
            {right.x * (bodyR + 1.4), right.y * (bodyR + 1.4), right.z * (bodyR + 1.4)},
            {up.x * (bodyR + 1.2),    up.y * (bodyR + 1.2),    up.z * (bodyR + 1.2)},
            {fwd.x * (halfLen + bodyR + 1.5), fwd.y * (halfLen + bodyR + 1.5), fwd.z * (halfLen + bodyR + 1.5)}
        );
        EllipsoidFrame headEF = makeEllipsoidFrame(
            rig.head,
            {rig.hx.x * (SKULL[0] * 1.08), rig.hx.y * (SKULL[0] * 1.08), rig.hx.z * (SKULL[0] * 1.08)},
            {rig.hy.x * (SKULL[1] * 1.08), rig.hy.y * (SKULL[1] * 1.08), rig.hy.z * (SKULL[1] * 1.08)},
            {rig.hz.x * (SKULL[2] * 1.08), rig.hz.y * (SKULL[2] * 1.08), rig.hz.z * (SKULL[2] * 1.08)}
        );

        // Broad white muzzle and lower cheeks.
        fillEllipsoidCap(ctx, headEF, {0.0, -0.30, 0.95}, 0.64, WOLF_WHITE);
        fillEllipsoidCap(ctx, headEF, {0.0, -0.64, 0.77}, 0.80, WOLF_WHITE);
        drawSoftFaceBlob(ctx, rig, -0.55, -0.16, 6.0, 4.5, 0.08, WOLF_WHITE, 0.4);
        drawSoftFaceBlob(ctx, rig, 0.55, -0.16, 6.0, 4.5, -0.08, WOLF_WHITE, 0.4);

        // White bib / chest and belly.
        fillEllipsoidCap(ctx, bodyEF, {0.0, -0.50, 0.86}, 0.59, WOLF_WHITE);
        fillEllipsoidCap(ctx, bodyEF, {0.0, -0.93, -0.03}, 0.80, WOLF_WHITE);

        // Soft gray brow marks above the bright blue eyes.
        drawFaceEllipse(ctx, rig, -0.34, 0.43, 2.3, 0.72, 0.15, WOLF_SHADE, 0.55, 1.0, 0.4);
        drawFaceEllipse(ctx, rig, 0.34, 0.43, 2.3, 0.72, -0.15, WOLF_SHADE, 0.55, 1.0, 0.4);

        drawFaceEllipse(ctx, rig, -0.79, -0.14, 3.2, 2.5, 0.10, pal.cheek, 0.85, 1.0, 0.4);
        drawFaceEllipse(ctx, rig, 0.79, -0.14, 3.2, 2.5, -0.10, pal.cheek, 0.85, 1.0, 0.4);
    }

    // Pink inner ears and the nose/mouth line shared by the three coats ported from 1.5.4.4.
    void drawInnerEars(Canvas2D& ctx, const SolvedRig& rig, const CatPose& y,
                       const CoatPalette& pal, double baseAlpha) const {
        double facing = rig.hz.y * SE + rig.hz.z * CE;
        double show = smooth(facing, 0.0, 0.26);
        if (show <= 0.01) return;
        const double ys[] = {6.0, 10.0, 14.0, 18.0, 22.0, 26.0, 29.0, 31.0};
        for (double side : {1.0, -1.0}) {
            const auto& ear = (side > 0) ? y.earL : y.earR;
            std::vector<std::pair<double, double>> centers;
            std::vector<double> widths;
            for (double yy : ys) {
                EarSlice es = earSample(side, ear, yy);
                Vec3 wp = rig.hp(es.x, es.y, es.z);
                Proj2 p = project(wp);
                centers.push_back({p.x, p.y});
                widths.push_back(es.hw);
            }
            std::vector<std::pair<double, double>> left, right;
            for (size_t i = 0; i < centers.size(); ++i) {
                size_t a = (i == 0) ? 0 : i - 1;
                size_t b = (i + 1 < centers.size()) ? i + 1 : i;
                double dx = centers[b].first - centers[a].first;
                double dy = centers[b].second - centers[a].second;
                double len = std::max(1e-6, std::hypot(dx, dy));
                double nx = -dy / len, ny = dx / len;
                double taper = smooth(ys[i], 5.0, 11.0) * (1.0 - smooth(ys[i], 25.0, 32.0));
                double w = widths[i] * (pal.luoStyle ? 0.56 : 0.30) * taper;
                left.push_back({centers[i].first + nx * w, centers[i].second + ny * w});
                right.push_back({centers[i].first - nx * w, centers[i].second - ny * w});
            }
            ctx.save();
            ctx.setGlobalAlpha(baseAlpha * show);
            ctx.setFillStyle(pal.earInner);
            ctx.beginPath();
            if (!left.empty()) {
                ctx.moveTo(left[0].first, left[0].second);
                for (size_t i = 1; i < left.size(); ++i) ctx.lineTo(left[i].first, left[i].second);
                for (size_t i = right.size(); i-- > 0;) ctx.lineTo(right[i].first, right[i].second);
            }
            ctx.closePath();
            ctx.fill();
            ctx.restore();
        }
    }

    void drawNoseMouth(Canvas2D& ctx, const SolvedRig& rig, const CatPose& y,
                       const CoatPalette& pal, double baseAlpha) const {
        DecalProjector face = makeDecal(rig, 0.0, -0.18, 0.4);
        DecalPt fc = face.eval(0, 0);
        double fade = smooth(fc.f, 0.05, 0.22);
        if (fade > 0.02) {
            std::vector<DecalPt> nose;
            for (int k = 0; k < 24; ++k) {
                double a = static_cast<double>(k) / 24.0 * TAU;
                double up = std::sin(a);
                double x = std::cos(a) * (2.7 + 0.25 * up) * (up < 0 ? 1.0 + 0.25 * up : 1.0);
                double yy = 0.5 * up + up * (up > 0 ? 2.0 : 1.25);
                DecalPt p = face.eval(x, yy);
                if (p.ok) nose.push_back(p);
            }
            if (nose.size() >= 6) {
                ctx.save();
                ctx.setGlobalAlpha(baseAlpha * fade);
                ctx.setFillStyle(pal.nose);
                ctx.beginPath();
                for (size_t i = 0; i < nose.size(); ++i) {
                    if (i == 0) ctx.moveTo(nose[i].u, nose[i].v);
                    else ctx.lineTo(nose[i].u, nose[i].v);
                }
                ctx.closePath();
                ctx.fill();
                ctx.setLineWidth(0.35);
                ctx.setStrokeStyle(pal.mouthLine);
                ctx.stroke();
                ctx.restore();
            }
        }

        DecalProjector mouth = makeDecal(rig, 0.0, -0.32, 0.4);
        ctx.save();
        ctx.setGlobalAlpha(baseAlpha);
        ctx.setStrokeStyle(pal.mouthLine);
        ctx.setLineWidth(0.65);
        for (double side : {-1.0, 1.0}) {
            ctx.beginPath();
            bool started = false;
            const double curve[5][2] = {{0.0, -0.35}, {0.0, 0.05}, {0.45, 0.38}, {1.15, 0.42}, {1.75, 0.15}};
            for (const auto& pt : curve) {
                DecalPt p = mouth.eval(pt[0] * side, pt[1]);
                if (!p.ok) continue;
                if (started) ctx.lineTo(p.u, p.v);
                else { ctx.moveTo(p.u, p.v); started = true; }
            }
            ctx.stroke();
        }
        ctx.restore();
    }

    // 罗小黑's small cyan down-pointing triangle is his MOUTH, not a nose.
    // Keep it visible while the mouth is closed; the regular open-mouth path
    // takes over for a meow.
    void drawLuoMouth(Canvas2D& ctx, const SolvedRig& rig, const CatPose& y,
                      const CoatPalette& pal, double baseAlpha) const {
        if (clamp(y.mouth.open, 0.0, 1.0) > 0.03) return;
        DecalProjector face = makeDecal(rig, 0.0, -0.18, 0.4);
        DecalPt fc = face.eval(0, 0);
        double fade = smooth(fc.f, 0.05, 0.22);
        if (fade <= 0.02) return;
        std::vector<DecalPt> mouth;
        // Small rounded downward-pointing triangle (flat top, tip below).
        static constexpr double kMouth[][2] = {
            {-3.05, 0.95}, {-2.75, 1.12}, {-2.20, 1.20}, {2.20, 1.20}, {2.75, 1.12}, {3.05, 0.95},
            {2.80, 0.35}, {2.25, -0.35}, {1.60, -1.30}, {0.90, -2.20}, {0.30, -3.00}, {0.0, -3.35},
            {-0.30, -3.00}, {-0.90, -2.20}, {-1.60, -1.30}, {-2.25, -0.35}, {-2.80, 0.35}
        };
        mouth.reserve(std::size(kMouth));
        for (const auto& pt : kMouth) {
            DecalPt p = face.eval(pt[0], pt[1]);
            if (p.ok) mouth.push_back(p);
        }
        if (mouth.size() < 6) return;
        ctx.save();
        ctx.setGlobalAlpha(baseAlpha * fade);
        // While asleep (the Zzz effect is showing), the cyan mouth closes and
        // turns black like the fur; it returns when the cat wakes up.
        double asleep = smooth(y.fx.zzz, 0.05, 0.9);
        ctx.setFillStyle(mixColor(pal.nose, pal.mouthLine, asleep));
        ctx.beginPath();
        for (size_t i = 0; i < mouth.size(); ++i) {
            if (i == 0) ctx.moveTo(mouth[i].u, mouth[i].v);
            else ctx.lineTo(mouth[i].u, mouth[i].v);
        }
        ctx.closePath();
        ctx.fill();
        ctx.restore();
    }

    static void strokeDecal(Canvas2D& ctx, const std::vector<DecalPt>& Q, bool closed, double F, double minW) {
        size_t G = Q.size();
        double X = 0.0;
        size_t A = 0;
        for (const auto& e : Q) if (e.ok) { X += e.f; ++A; }
        if (A < 2) return;
        ctx.setLineWidth(std::max(minW, F * (0.45 + 0.55 * clamp(X / A * 1.15, 0.0, 1.0))));
        ctx.beginPath();
        if (closed && A == G) {
            for (size_t a = 0; a < G; ++a) {
                if (a == 0) ctx.moveTo(Q[a].u, Q[a].v);
                else ctx.lineTo(Q[a].u, Q[a].v);
            }
            ctx.closePath();
        } else {
            size_t e = 0;
            if (closed) while (e < G && Q[e].ok) ++e;
            bool pen = false;
            for (size_t c = 0; c < G; ++c) {
                const auto& h = Q[(e + c) % G];
                if (h.ok) {
                    if (pen) ctx.lineTo(h.u, h.v);
                    else ctx.moveTo(h.u, h.v);
                    pen = true;
                } else {
                    pen = false;
                }
            }
        }
        ctx.stroke();
    }

    void drawFace(Canvas2D& ctx, const SolvedRig& rig, const CatPose& y, const CoatPalette& pal, double scale, bool hi) const {
        const auto& G = y.eyes;
        double minW = 0.95 / scale;
        double baseAlpha = ctx.globalAlpha();
        double a = clamp(G.open, 0.0, 1.25);
        double c = clamp(G.happy, 0.0, 1.0);
        double h = clamp(G.dizzy, 0.0, 1.0);
        // 罗小黑's iconic oversized round eyes; the same decal/blink path is
        // used with a larger radius and a much thicker white ring.
        const double eyeAz = pal.luoStyle ? 0.52 : EYE_AZ;
        const double eyeR = pal.luoStyle ? 8.6 : EYE_R;
        const double eyeW = pal.luoStyle ? 2.2 : EYE_W;
        const double eyeEl = pal.luoStyle ? 0.10 : EYE_EL;

        for (double side : {1.0, -1.0}) {
            auto W = makeDecal(rig, side * eyeAz + clamp(G.lookX, -1.0, 1.0) * 0.09,
                               eyeEl + clamp(G.lookY, -1.0, 1.0) * 0.09);
            auto eyeCenter = W.eval(0, 0);
            double b = smooth(eyeCenter.f, 0.08, 0.26);
            if (b <= 0.0) continue;
            // A closed-eyelid line is a single small sleep glyph: when a nearer
            // paw covers its center, the whole glyph is behind that paw. Do not
            // leak leftover fragments around the paw's edge.
            if (a < 0.05 && !eyeCenter.ok) continue;
            ctx.setGlobalAlpha(baseAlpha * b);
            std::vector<DecalPt> qA;
            double i = std::max(c, 1.0 - smooth(a, 0.3, 0.55));
            ctx.setStrokeStyle((h > 0.5 || i > 0.5) ? pal.lid : pal.eye);

            if (h > 0.5) {
                int k = hi ? 44 : 30;
                double f = G.phase * side;
                double v = eyeR + 0.5;
                qA.reserve(k + 1);
                for (int BA = 0; BA <= k; ++BA) {
                    double uA = static_cast<double>(BA) / k;
                    double AA = uA * TAU * 2.15 + f;
                    double N = v * (0.06 + 0.94 * uA);
                    qA.push_back(W.eval(std::cos(AA) * N * side, std::sin(AA) * N));
                }
                strokeDecal(ctx, qA, false, eyeW * 0.92, minW);
                continue;
            }

            double I = eyeR * mix(1.0, 0.75, h * 2.0);
            int E = hi ? 40 : 26;
            double S = std::min(a, 1.0);
            double U = (S > 0.12) ? mix(0.3, 1.0, (S - 0.12) / 0.88) : mix(-0.5, 0.3, S / 0.12);
            double m = mix(-0.5, -1.0, std::min(1.0, S / 0.3));
            double D = 0.16 * smooth(S, 0.0, 0.3) * (1.0 - smooth(S, 0.45, 0.95)) * (1.0 - c) * side;
            if (a > 1.0) { U = a; m = -a; }
            U = mix(U, 0.62, c);
            m = mix(m, 0.62, c);
            double u = mix(mix(1.2, 0.0, S), -2.0, c);
            qA.reserve(E);
            double stretchX = mix(1.0, 1.04, std::max(c, 1.0 - S));
            // 奶牛猫's reference face has a flatter, slightly slanted upper
            // eyelid: widen the iris and lower the outer brow for a sultry look.
            const double cowWide = pal.cowStyle ? 1.16 : 1.0;
            const double cowTop = pal.cowStyle ? 0.70 : 1.0;
            const double cowSlant = pal.cowStyle ? 0.18 : 0.0;
            for (int k = 0; k < E; ++k) {
                double f = static_cast<double>(k) / E * TAU;
                double v = std::sin(f);
                qA.push_back(W.eval(std::cos(f) * I * stretchX * cowWide,
                                    u + I * ((v > 0 ? U * v * cowTop : -m * v) -
                                             (v > 0 ? D * std::cos(f) * v : 0.0)) +
                                    side * std::cos(f) * I * cowSlant));
            }
            if (pal.cowStyle && i <= 0.5) {
                int okCnt = 0;
                for (const auto& pt : qA) if (pt.ok) ++okCnt;
                if (okCnt > 5) {
                    // 奶牛猫: lime-green iris, a dark vertical slit pupil and
                    // a soft dark outline; the pupil follows the eye's look.
                    ctx.setFillStyle(pal.eye);
                    ctx.beginPath();
                    bool first = true;
                    for (const auto& pt : qA) {
                        if (!pt.ok) continue;
                        if (first) { ctx.moveTo(pt.u, pt.v); first = false; }
                        else ctx.lineTo(pt.u, pt.v);
                    }
                    ctx.closePath();
                    ctx.fill();
                    ctx.setFillStyle(pal.pupil);
                    ctx.beginPath();
                    first = true;
                    for (int k = 0; k < 24; ++k) {
                        double a = static_cast<double>(k) / 24.0 * TAU;
                        DecalPt pt = W.eval(std::cos(a) * eyeR * 0.25,
                                            u + std::sin(a) * std::min(eyeR * 0.62, I * U * 0.70 * 0.88));
                        if (!pt.ok) continue;
                        if (first) { ctx.moveTo(pt.u, pt.v); first = false; }
                        else ctx.lineTo(pt.u, pt.v);
                    }
                    ctx.closePath();
                    ctx.fill();
                }
                ctx.setStrokeStyle(pal.lid);
            } else if (pal.hasPupil && i <= 0.5) {
                int okCnt = 0;
                for (const auto& pt : qA) if (pt.ok) ++okCnt;
                if (okCnt > 5) {
                    // Eyeball / iris base (user-defined eye-white or iris color).
                    ctx.setFillStyle(pal.custom ? pal.eye : pal.pupil);
                    ctx.beginPath();
                    bool first = true;
                    for (const auto& pt : qA) {
                        if (!pt.ok) continue;
                        if (first) { ctx.moveTo(pt.u, pt.v); first = false; }
                        else ctx.lineTo(pt.u, pt.v);
                    }
                    ctx.closePath();
                    ctx.fill();
                    if (pal.custom) {
                        // Independent pupil color and size, centered in the eye
                        // and following the original gaze/blink transform.
                        double ps = clamp(pal.customPupilScale, 0.15, 1.0);
                        ctx.setFillStyle(pal.pupil);
                        ctx.beginPath();
                        first = true;
                        for (int k = 0; k < 24; ++k) {
                            double ang = static_cast<double>(k) / 24.0 * TAU;
                            DecalPt pt = W.eval(std::cos(ang) * eyeR * ps * 0.92,
                                                u + std::sin(ang) * eyeR * ps * 0.92);
                            if (!pt.ok) continue;
                            if (first) { ctx.moveTo(pt.u, pt.v); first = false; }
                            else ctx.lineTo(pt.u, pt.v);
                        }
                        ctx.closePath();
                        ctx.fill();
                    }
                }
            }
            strokeDecal(ctx, qA, true, eyeW * mix(1.0, 1.12, c), minW);
        }
        ctx.setGlobalAlpha(baseAlpha);

        if (pal.hasInnerEar) drawInnerEars(ctx, rig, y, pal, baseAlpha);
        if (pal.hasNose) drawNoseMouth(ctx, rig, y, pal, baseAlpha);
        if (pal.luoStyle) drawLuoMouth(ctx, rig, y, pal, baseAlpha);

        // Mouth (open during meow)
        double p = clamp(y.mouth.open, 0.0, 1.15);
        if (p > 0.03) {
            auto iA = makeDecal(rig, 0.0, -0.3, 0.6);
            double W = smooth(iA.eval(0, 0).f, 0.06, 0.24);
            if (W > 0.0) {
                double b = mix(2.8, 8.0, std::sqrt(std::min(1.0, p)));
                double qA = 12.5 * p;
                double I = 3.2;
                int S = hi ? 36 : 22;
                auto fillPoly = [&](const std::vector<std::pair<double, double>>& pts, RGBA col) {
                    std::vector<DecalPt> okPts;
                    for (const auto& pt : pts) {
                        auto dp = iA.eval(pt.first, pt.second);
                        if (dp.ok) okPts.push_back(dp);
                    }
                    if (okPts.size() < 3) return;
                    ctx.setFillStyle(col);
                    ctx.beginPath();
                    for (size_t idx = 0; idx < okPts.size(); ++idx) {
                        if (idx == 0) ctx.moveTo(okPts[idx].u, okPts[idx].v);
                        else ctx.lineTo(okPts[idx].u, okPts[idx].v);
                    }
                    ctx.closePath();
                    ctx.fill();
                };
                ctx.setGlobalAlpha(baseAlpha * W);
                std::vector<std::pair<double, double>> outer, tongue;
                outer.reserve(S); tongue.reserve(S);
                for (int d = 0; d < S; ++d) {
                    double ang = static_cast<double>(d) / S * TAU;
                    double sn = std::sin(ang);
                    outer.push_back({std::cos(ang) * b * (sn < 0 ? 1.0 - 0.1 * sn * sn : 1.0),
                                     I - 1.6 * p + sn * (sn > 0 ? 2.2 * p : qA)});
                    tongue.push_back({std::cos(ang) * b * 0.62,
                                      I - 1.6 * p - qA * 0.72 + sn * qA * (sn > 0 ? 0.26 : 0.2)});
                }
                fillPoly(outer, pal.mouth);
                fillPoly(tongue, RGBA::fromHex(0xF2878C));
                if (p > 0.35) {
                    for (double m : {1.0, -1.0}) {
                        fillPoly({{m * b * 0.74, I - 0.5 * p}, {m * b * 0.34, I + 0.3 * p}, {m * b * 0.52, I - 4.2 * p}},
                                 RGBA::fromHex(0xFFFFFF));
                    }
                }
                ctx.setGlobalAlpha(baseAlpha);
            }
        }

        // Loading spinner on top of head
        double R = clamp(y.spinner.alpha, 0.0, 1.0) * smooth(rig.hz.y * SE + rig.hz.z * CE, -0.5, -0.15);
        if (R > 0.01) {
            auto iA = makeDecal(rig, 0.0, SPIN_EL, 5.0);
            double W = SPIN_R;
            double b = (SPOKE_L - SPOKE_W) * 0.5;
            double qA = SPOKE_W * 0.5;
            double ph = y.spinner.phase - std::floor(y.spinner.phase);
            for (int I = 0; I < 8; ++I) {
                double E = static_cast<double>(I) / 8.0 * TAU;
                double S = std::sin(E), U = std::cos(E);
                auto m = [&](double BA, double uA) { return iA.eval(-(S * BA) - U * uA, U * BA - S * uA); };
                DecalPt D = m(W, 0.0);
                double u = D.ok ? smooth(D.f, 0.16, 0.42) : 0.0;
                if (u < 0.02) continue;
                double k = ph - static_cast<double>(I) / 8.0;
                k -= std::floor(k);
                double f = smooth(k, 0.12, 0.98);
                uint8_t cr = static_cast<uint8_t>(std::lround(mix(pal.spin0[0], pal.spin1[0], f)));
                uint8_t cg = static_cast<uint8_t>(std::lround(mix(pal.spin0[1], pal.spin1[1], f)));
                uint8_t cb = static_cast<uint8_t>(std::lround(mix(pal.spin0[2], pal.spin1[2], f)));
                ctx.setFillStyle(RGBA::fromFloatAlpha(cr, cg, cb, R * u));
                ctx.beginPath();
                for (int BA = 0; BA < 14; ++BA) {
                    double uA = (BA < 7) ? 1.0 : -1.0;
                    double AA = static_cast<double>(BA % 7) / 6.0 * PI - PI * 0.5 + (uA < 0 ? PI : 0.0);
                    DecalPt N = m(W + uA * b + std::cos(AA) * qA, std::sin(AA) * qA);
                    if (BA == 0) ctx.moveTo(N.u, N.v);
                    else ctx.lineTo(N.u, N.v);
                }
                ctx.closePath();
                ctx.fill();
            }
        }
    }

    template <typename PathFn>
    static void drawSticker(Canvas2D& ctx, PathFn&& pathFn, bool hasFill, RGBA fillCol, bool hasStroke, RGBA strokeCol, double strokeW) {
        ctx.setStrokeStyle(COL_STICKER);
        ctx.setLineWidth((hasStroke ? strokeW : 0.0) + 2.6);
        pathFn();
        ctx.stroke();
        if (hasFill) {
            ctx.setFillStyle(fillCol);
            pathFn();
            ctx.fill();
        }
        if (hasStroke) {
            ctx.setStrokeStyle(strokeCol);
            ctx.setLineWidth(strokeW);
            pathFn();
            ctx.stroke();
        }
    }

    static double hashNoise(double o) {
        double Q = std::sin(o * 127.1 + 3.7) * 43758.5453;
        return (Q - std::floor(Q)) * 2.0 - 1.0;
    }

    template <typename WidthFn>
    static void drawInkLine(Canvas2D& ctx, const std::vector<std::pair<double, double>>& Q, WidthFn&& widthFn) {
        size_t F = Q.size();
        if (F < 2) return;
        std::vector<std::pair<double, double>> J, G;
        J.reserve(F); G.reserve(F);
        for (size_t A = 0; A < F; ++A) {
            const auto& e = Q[A > 0 ? A - 1 : 0];
            const auto& a = Q[A + 1 < F ? A + 1 : F - 1];
            double c = std::hypot(a.first - e.first, a.second - e.second);
            if (c < 1e-9) c = 1.0;
            double h = widthFn(static_cast<double>(A) / (F - 1)) * 0.5;
            double p = -(a.second - e.second) / c * h;
            double T = (a.first - e.first) / c * h;
            J.push_back({Q[A].first + p, Q[A].second + T});
            G.push_back({Q[A].first - p, Q[A].second - T});
        }
        ctx.beginPath();
        for (size_t A = 0; A < F; ++A) {
            if (A == 0) ctx.moveTo(J[A].first, J[A].second);
            else ctx.lineTo(J[A].first, J[A].second);
        }
        for (size_t A = F; A > 0; --A) {
            ctx.lineTo(G[A - 1].first, G[A - 1].second);
        }
        ctx.closePath();
        ctx.fill();
        ctx.beginPath(); ctx.arc(Q.front().first, Q.front().second, widthFn(0.0) * 0.5, 0.0, TAU); ctx.fill();
        ctx.beginPath(); ctx.arc(Q.back().first, Q.back().second, widthFn(1.0) * 0.5, 0.0, TAU); ctx.fill();
    }

    static void drawMeowBubble(Canvas2D& ctx, const SolvedRig& rig, const CatPose::Fx& fx, bool hasView, const double* view, double baseAlpha) {
        double G = clamp(fx.loud, 0.0, 1.0);
        double X = clamp(fx.meow, 0.0, 1.0);
        const char* word = (G > 0.5) ? "MEOW!" : "MEOW";
        int wordLen = (G > 0.5) ? 5 : 4;
        double e = 3.1;
        double a = fx.boil * 31.0;
        double c = mix(0.72, 1.0, G) * mix(0.35, 1.0, X);

        struct Letter {
            char ch;
            double w;
            std::vector<std::vector<std::pair<double, double>>> strokes;
        };
        static const Letter letters[5] = {
            {'M', 10.6, {{{0.2, 10.3}, {0.9, 0.1}, {4.7, 6.6}, {8.5, -0.3}, {9.5, 10.0}}}},
            {'E', 6.6,  {{{6.3, 0.2}, {0.5, 0.0}, {0.0, 9.8}, {6.6, 10.1}}, {{-0.3, 5.1}, {5.3, 4.6}}}},
            {'O', 9.4,  {{{5.4, -0.2}, {1.5, 0.9}, {-0.1, 5.2}, {1.8, 9.4}, {5.2, 10.1}, {8.8, 8.0}, {9.3, 4.0}, {7.3, 0.6}, {4.0, 0.1}}}},
            {'W', 12.0, {{{0.0, -0.2}, {2.8, 10.1}, {6.0, 2.6}, {8.9, 9.8}, {12.1, -0.6}}}},
            {'!', 1.2,  {{{0.9, -0.9}, {0.4, 6.3}}, {{0.1, 9.7}, {0.4, 10.0}}}}
        };
        static constexpr double tilts[5][2] = {{-7.0, 0.7}, {4.0, -0.8}, {-3.0, 0.5}, {6.0, -0.3}, {9.0, -0.9}};

        double h = -e;
        for (int i = 0; i < wordLen; ++i) h += letters[i].w + e;
        double p = (h * 0.5 + 10.5) * c;
        double T = 13.6 * c;
        Proj2 R = project(rig.head);
        double iA = clamp(rig.hz.x / HEAD_SCALE * 1.5, -1.0, 1.0);
        double W = R.x + iA * 24.0;
        double b = R.y - 53.5 - 4.0 * G;
        if (hasView && view) {
            W = clamp(W, view[0] + p + 5.0, view[2] - p - 5.0);
            b = clamp(b, view[1] + T + 4.5, view[3]);
        }

        auto blobPt = [&](double D, double u, double k, double f, double v, double BA, double uA) -> std::pair<double, double> {
            double AA = std::cos(v), N = std::sin(v);
            double O = 1.0 + uA * (std::sin(2 * v + BA) * 0.5 + std::sin(3 * v + BA * 1.7) * 0.35 + std::sin(5 * v + BA * 2.3) * 0.18);
            double H = (k > 9.0 * c) ? 0.86 : 1.0;
            double sx = (AA >= 0 ? 1.0 : -1.0) * std::pow(std::fabs(AA), H);
            double sy = (N >= 0 ? 1.0 : -1.0) * std::pow(std::fabs(N), H);
            return {D + sx * k * O, u + sy * f * O};
        };
        auto drawBubbleShape = [&](double D, double u, double k, double f, double v, double BA, double uA, double AA) {
            int O = (k > 9.0 * c) ? 64 : 24;
            double H = -2.2;
            ctx.setFillStyle(RGBA::fromHex(0xFFFFFF));
            ctx.beginPath();
            for (int MA = 0; MA < O; ++MA) {
                auto pt = blobPt(D, u, k, f, H + static_cast<double>(MA) / O * TAU, v, BA);
                if (MA == 0) ctx.moveTo(pt.first, pt.second);
                else ctx.lineTo(pt.first, pt.second);
            }
            ctx.closePath();
            ctx.fill();
            std::vector<std::pair<double, double>> ring;
            ring.reserve(O + 1);
            for (int MA = 0; MA <= O; ++MA) {
                double x = static_cast<double>(MA) / O;
                double gA = H + x * (TAU + uA);
                auto TA = blobPt(D, u, k, f, gA, v, BA);
                double NA = 1.0 + BA * 1.5 * (smooth(x, 0.8, 1.0) - smooth(1.0 - x, 0.86, 1.0) * 0.5);
                ring.push_back({D + (TA.first - D) * NA, u + (TA.second - u) * NA});
            }
            if (k < 9.0 * c) {
                ctx.setStrokeStyle(RGBA::fromHex(0xFFFFFF));
                ctx.setLineWidth(AA + 3.0 * c);
                ctx.stroke();
            }
            ctx.setFillStyle(COL_INK);
            drawInkLine(ctx, ring, [&](double MA) {
                return AA * (0.8 + 0.3 * std::sin(MA * 9.0 + v) * std::sin(MA * 4.0 + 1.0)) *
                       (0.45 + 0.55 * smooth(std::min(MA, 1.0 - MA), 0.0, 0.09));
            });
        };

        ctx.setGlobalAlpha(baseAlpha * smooth(X, 0.05, 0.4));
        double I = R.x + iA * 5.0;
        double E = W + clamp((I - W) * 0.55, -p * 0.62, p * 0.62);
        double S = T * std::sqrt(std::max(0.0, 1.0 - std::pow((E - W) / p, 2.0))) + 1.2 * c;
        double U = clamp(I - E, -8.0, 8.0) * c;
        drawBubbleShape(E + U * 0.35, b + S + 4.6 * c, 3.9 * c, 3.0 * c, 1.3 + a, 0.1, 0.4, 1.7 * c);
        drawBubbleShape(E + U, b + S + 11.2 * c, 2.2 * c, 1.8 * c, 4.1 + a, 0.1, 0.4, 1.4 * c);
        drawBubbleShape(W, b, p, T, 0.6 + a * 0.4, 0.045, 0.3, 3.0 * c);

        ctx.setStrokeStyle(COL_INK);
        double m = W - h * 0.5 * c;
        for (int u = 0; u < wordLen; ++u) {
            const auto& L = letters[u];
            double BA = (tilts[u][0] + 1.6 * hashNoise(u + a)) * DEG;
            double uA = std::cos(BA), AA = std::sin(BA);
            for (size_t O = 0; O < L.strokes.size(); ++O) {
                const auto& N = L.strokes[O];
                std::vector<std::pair<double, double>> H;
                H.reserve(N.size());
                for (size_t x = 0; x < N.size(); ++x) {
                    double gA = u * 40.0 + static_cast<double>(O) * 9.0 + static_cast<double>(x) + a;
                    double TA = (N[x].first - L.w * 0.5 + hashNoise(gA) * 0.32) * c;
                    double NA = (N[x].second - 5.0 + hashNoise(gA + 0.5) * 0.32) * c;
                    H.push_back({m + L.w * 0.5 * c + TA * uA - NA * AA, b + tilts[u][1] * c + TA * AA + NA * uA});
                }
                ctx.setLineWidth((2.45 + 0.35 * hashNoise(u * 3.0 + static_cast<double>(O))) * c);
                ctx.beginPath();
                ctx.moveTo(H[0].first, H[0].second);
                for (size_t aA = 1; aA < H.size(); ++aA) {
                    const auto& MA = H[aA - 1];
                    const auto& x = H[aA];
                    if (L.ch == 'O') {
                        if (aA + 1 < H.size()) {
                            ctx.quadraticCurveTo(x.first, x.second, 0.5 * (x.first + H[aA + 1].first), 0.5 * (x.second + H[aA + 1].second));
                        } else {
                            ctx.lineTo(x.first, x.second);
                        }
                    } else {
                        double gA = 0.045 * hashNoise(u * 7.0 + static_cast<double>(O) * 3.0 + static_cast<double>(aA));
                        ctx.quadraticCurveTo(0.5 * (MA.first + x.first) - (x.second - MA.second) * gA,
                                             0.5 * (MA.second + x.second) + (x.first - MA.first) * gA,
                                             x.first, x.second);
                    }
                }
                ctx.stroke();
            }
            m += (L.w + e) * c;
        }
        (void)word;
    }

    // layer: -1 = back, +1 = front
    void drawFx(Canvas2D& ctx, const CatPose& Q, const SolvedRig& A, int layer, bool hasView, const double* view) const {
        const auto& G = Q.fx;
        if (!(G.zzz > 0.01 || G.hearts > 0.01 || G.stars > 0.01 || G.impactL > 0.01 ||
              G.impactR > 0.01 || G.purr > 0.01 || G.meow > 0.01)) return;
        double e = G.phase - std::floor(G.phase);
        bool drawFront = (layer != -1);
        bool drawBack = (layer != 1);

        ctx.save();
        Proj2 h = project(A.head);
        double p = ctx.globalAlpha();

        // Orbiting dizzy stars
        if (G.stars > 0.01) {
            double qA = 24.0 * (0.7 + 0.3 * G.stars);
            double i = A.head.y + 40.0;
            std::array<Vec3, 5> stars;
            for (int E = 0; E < 5; ++E) {
                double S = (static_cast<double>(E) / 5.0 + e) * TAU;
                stars[E] = {A.head.x + std::cos(S) * qA, i + 1.5 * std::sin(S * 2.0), A.head.z + std::sin(S) * qA};
            }
            std::sort(stars.begin(), stars.end(), [](const Vec3& a, const Vec3& b) { return a.z < b.z; });
            for (const auto& E : stars) {
                if (E.z < A.head.z ? !drawBack : !drawFront) continue;
                Proj2 U = project(E);
                double m = 4.1 * (0.85 + 0.15 * (E.z - A.head.z) / qA) * mix(0.4, 1.0, G.stars);
                ctx.setGlobalAlpha(p * clamp(G.stars * 1.5, 0.0, 1.0));
                drawSticker(ctx, [&]() {
                    ctx.beginPath();
                    for (int D = 0; D < 10; ++D) {
                        double u = -PI * 0.5 + D * PI / 5.0;
                        double k = (D & 1) ? m * 0.52 : m;
                        if (D == 0) ctx.moveTo(U.x + std::cos(u) * k, U.y + std::sin(u) * k);
                        else ctx.lineTo(U.x + std::cos(u) * k, U.y + std::sin(u) * k);
                    }
                    ctx.closePath();
                }, true, COL_AMBER, false, {}, 0.0);
            }
        }

        // Sleep Zzz
        if (drawFront && G.zzz > 0.01) {
            for (int b = 0; b < 3; ++b) {
                double qA = std::fmod(e + static_cast<double>(b) / 3.0, 1.0);
                double i = smooth(qA, 0.0, 0.18) * (1.0 - smooth(qA, 0.72, 1.0)) * G.zzz;
                if (i < 0.02) continue;
                double I = mix(2.4, 5.4, qA);
                double E = h.x + 17.0 + qA * 17.0 + std::sin(qA * 7.0) * 2.2;
                double S = h.y - 20.0 - qA * 30.0;
                double U = -0.14 + 0.1 * std::sin(qA * 6.0);
                ctx.setGlobalAlpha(p * i);
                ctx.save();
                ctx.translate(E, S);
                ctx.rotate(U);
                drawSticker(ctx, [&]() {
                    ctx.beginPath();
                    ctx.moveTo(-I * 0.8, -I);
                    ctx.lineTo(I * 0.8, -I);
                    ctx.lineTo(-I * 0.8, I);
                    ctx.lineTo(I * 0.8, I);
                }, false, {}, true, RGBA::fromHex(0x3A3A3A), mix(1.5, 2.2, qA));
                ctx.restore();
            }
        }

        // Petting hearts
        if (drawFront && G.hearts > 0.01) {
            for (int b = 0; b < 3; ++b) {
                double qA = std::fmod(e + static_cast<double>(b) / 3.0, 1.0);
                double i = smooth(qA, 0.0, 0.15) * (1.0 - smooth(qA, 0.7, 1.0)) * G.hearts;
                if (i < 0.02) continue;
                double I = (b == 1) ? -1.0 : 1.0;
                double E = mix(2.6, 4.8, smooth(qA, 0.0, 0.5));
                double S = h.x + I * (22.0 + 9.0 * qA + 2.5 * std::sin(qA * 9.0 + b));
                double U = h.y - 14.0 - qA * 32.0;
                ctx.setGlobalAlpha(p * i);
                ctx.save();
                ctx.translate(S, U);
                ctx.rotate(0.16 * std::sin(qA * 8.0 + b));
                ctx.scale(E, E);
                auto heartPath = [&]() {
                    ctx.beginPath();
                    ctx.moveTo(0, 1);
                    ctx.bezierCurveTo(-1.5, -0.05, -1.15, -1.15, -0.5, -1.05);
                    ctx.bezierCurveTo(-0.2, -1.0, 0.0, -0.75, 0.0, -0.5);
                    ctx.bezierCurveTo(0.0, -0.75, 0.2, -1.0, 0.5, -1.05);
                    ctx.bezierCurveTo(1.15, -1.15, 1.5, -0.05, 0.0, 1.0);
                    ctx.closePath();
                };
                ctx.setStrokeStyle(COL_STICKER);
                ctx.setLineWidth(2.6 / E);
                heartPath(); ctx.stroke();
                ctx.setFillStyle(COL_AMBER);
                heartPath(); ctx.fill();
                ctx.restore();
            }
        }

        // MEOW! bubble
        if (drawFront && G.meow > 0.01) {
            drawMeowBubble(ctx, A, G, hasView, view, p);
        }

        // Purr ripples
        if (drawBack && G.purr > 0.01) {
            Proj2 b = project(lerpV(A.chest, A.head, 0.15));
            double qA = A.pelvis.x, i = A.chest.x;
            double I = std::min({qA - 17.0, i - 18.0, h.x - 24.0});
            double E = std::max({qA + 17.0, i + 18.0, h.x + 24.0});
            for (double S : {-1.0, 1.0}) {
                for (int U = 0; U < 3; ++U) {
                    double m = std::fmod(e * 2.0 + static_cast<double>(U) / 3.0, 1.0);
                    double D = 29.0 + m * 11.0;
                    double u = smooth(m, 0.0, 0.25) * (1.0 - smooth(m, 0.55, 1.0)) * G.purr;
                    if (u < 0.02) continue;
                    ctx.setGlobalAlpha(p * u);
                    ctx.setStrokeStyle(COL_GREY);
                    ctx.setLineWidth(1.5);
                    double k = 0.3;
                    ctx.beginPath();
                    ctx.arc(S > 0 ? E - 24.0 : I + 24.0, b.y, D, S > 0 ? -k : PI - k, S > 0 ? k : PI + k);
                    ctx.stroke();
                }
            }
        }

        // Paw impact lines
        Vec3 T = A.F.dir({0, 0, 1});
        double R = G.impactL, iA = G.impactR;
        bool W = (R > 0.01 && iA > 0.01);
        if ((T.z > 0.1) ? drawFront : drawBack) {
            std::pair<double, Vec3> impacts[2];
            int impCount = 0;
            if (W) {
                impacts[0] = {std::max(R, iA), lerpV(A.legs[0].foot, A.legs[1].foot, 0.5)};
                impCount = 1;
            } else {
                impacts[0] = {R, A.legs[0].foot};
                impacts[1] = {iA, A.legs[1].foot};
                impCount = 2;
            }
            for (int ii = 0; ii < impCount; ++ii) {
                double b = impacts[ii].first;
                if (b < 0.01) continue;
                Vec3 i = impacts[ii].second;
                double I = Q.root.y;
                double E = (W ? 17.0 : 11.0) + (1.0 - b) * 7.0;
                double S = (3.0 + 5.0 * b) * (W ? 1.15 : 1.0);
                double U = std::atan2(T.x, T.z);
                ctx.setGlobalAlpha(p * clamp(b * 1.8, 0.0, 1.0));
                for (int m = 0; m < 2; ++m) {
                    ctx.beginPath();
                    for (int D = -2; D <= 2; ++D) {
                        double u = U + D * 0.62;
                        double k = (D & 1) ? 0.6 : 1.0;
                        double f = std::sin(u), v = std::cos(u);
                        ctx.moveTo(i.x + f * E, (i.z + v * E) * SE - I * CE);
                        ctx.lineTo(i.x + f * (E + S * k), (i.z + v * (E + S * k)) * SE - I * CE);
                    }
                    ctx.setStrokeStyle(m ? RGBA::fromHex(0x2B2B2B) : COL_STICKER);
                    ctx.setLineWidth(m ? 2.0 : 4.4);
                    ctx.stroke();
                }
            }
        }
        ctx.restore();
    }

    // Ellipsoid AoS/SoA scratch buffers (fixed size, zero heap allocations per frame)
    int ellCount_ = 0;
    std::vector<PartRange> parts_;
    double ex_[MAX_ELL]{}, ey_[MAX_ELL]{}, ez_[MAX_ELL]{}, py3_[MAX_ELL]{};
    double cXX_[MAX_ELL]{}, cXY_[MAX_ELL]{}, cYY_[MAX_ELL]{};
    double invXX_[MAX_ELL]{}, invXY_[MAX_ELL]{}, invYY_[MAX_ELL]{};
    double dzX_[MAX_ELL]{}, dzY_[MAX_ELL]{}, dzVar_[MAX_ELL]{};
    double rSqSum_[MAX_ELL]{}, rAvg_[MAX_ELL]{};
    double shX_[MAX_ELL]{}, shZ_[MAX_ELL]{}, shXX_[MAX_ELL]{}, shXZ_[MAX_ELL]{}, shZZ_[MAX_ELL]{}, shMinR_[MAX_ELL]{};
    uint8_t part_[MAX_ELL]{};

    double cosTbl_[L_ANG]{}, sinTbl_[L_ANG]{};
    float cosTblF_[L_ANG]{}, sinTblF_[L_ANG]{};
    double supX_[MAX_ELL * L_ANG]{}, supY_[MAX_ELL * L_ANG]{}, supD_[MAX_ELL * L_ANG]{}, shCap_[MAX_ELL * L_ANG]{};

    // SDF grid & reusable contour/rim buffers (reused across frames, zero per-frame allocs)
    int FA_ = 0, pA_ = 0, sdfCap_ = 0;
    double mq_ = 0, qV_ = 0, uq_ = 1.0;
    std::vector<float> partSDF_[9], xA_, eA_, yA_;
    std::vector<int32_t> msNext_;
    std::vector<std::vector<double>> msContours_;
    size_t msContourCount_ = 0;
    std::vector<double> msSmoothTmp_;
    std::vector<float> rimT_, rimR_, rimI_, rimTmp_;
};

} // namespace cat
