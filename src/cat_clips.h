#pragma once

#include "cat_pose.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace cat {

enum class ClipId {
    Idle = 0,
    Walk,
    Run,
    Sit,
    Loading,
    LieDown,
    Sleep,
    Wake,
    PawLeft,
    PawRight,
    PawBoth,
    SpinFall,
    Purr360,
    Stretch,
    Meow,
    Roll,
    SleepPancake,
    SleepLoaf,
    SleepSphinx,
    Count
};

struct ClipMeta {
    ClipId id;
    const char* name;
    double duration;
    bool loop;
    double strideLength; // >0 for walk/run
    double hit;          // >0 for paw clips
    double reachX;
    double reachZ;
};

// Exact port of CatClips from Resources/cat.js (all 16 cat animation clips).
class CatClips {
public:
    static constexpr double PAW_HIT = 0.4;
    static constexpr double REACH_X = 5.0;
    static constexpr double REACH_Z = 40.0;
    static constexpr double WALK_STRIDE = 40.0;
    static constexpr double WALK_DUTY = 0.62;
    static constexpr double RUN_STRIDE = 100.0;
    static constexpr double RUN_DUTY = 0.27;
    static constexpr double MEOW_UP = 0.17;
    static constexpr double MEOW_DOWN = 0.72;
    static constexpr double MEOW_END = 0.95;

    static const CatClips& instance() {
        static const CatClips inst;
        return inst;
    }

    const ClipMeta& meta(ClipId id) const {
        return metas_[static_cast<size_t>(id)];
    }

    CatPose eval(ClipId id, double t, double yaw = -45.0 * DEG) const {
        switch (id) {
            case ClipId::Idle:     return evalIdle(t);
            case ClipId::Walk:     return evalWalk(t);
            case ClipId::Run:      return evalRun(t);
            case ClipId::Sit:      return evalSit(t);
            case ClipId::Loading:  return evalLoading(t);
            case ClipId::LieDown:  return evalLieDown(t);
            case ClipId::Sleep:    return evalSleep(t);
            case ClipId::Wake:     return evalWake(t);
            case ClipId::PawLeft:  return evalPawLeft(t, yaw);
            case ClipId::PawRight: return evalPawRight(t, yaw);
            case ClipId::PawBoth:  return evalPawBoth(t, yaw);
            case ClipId::SpinFall: return evalSpinFall(t);
            case ClipId::Purr360:  return evalPurr360(t);
            case ClipId::Stretch:  return evalStretchAt(t, 0.0);
            case ClipId::Meow:     return evalMeowClip(t);
            case ClipId::Roll:     return evalRoll(t);
            case ClipId::SleepPancake: return evalSleepPancake(t);
            case ClipId::SleepLoaf: return evalSleepLoaf(t);
            case ClipId::SleepSphinx: return evalSleepSphinx(t);
            default:               return evalIdle(t);
        }
    }

    // Sleep-pose order used by CatController: 0=pancake, 1=loaf, 2=sphinx,
    // 3=classic curl. Each nap picks one of these four at random.
    static constexpr int SLEEP_POSE_COUNT = 4;

    // Awake -> randomly chosen nap pose. The shared lie-down motion is kept;
    // after the cat is prone it settles into this nap's own final pose, so
    // there is no jump from the classic curl into another pose.
    CatPose evalSleepEnter(int idx, double q) const {
        if (idx == 3) return evalLieDown(q);
        constexpr double kAwakeLie = 0.58;
        if (q <= kAwakeLie) return evalLieDown(q);
        CatPose target;
        switch (idx) {
            case 0: target = evalSleepPancake(0.0); break;
            case 1: target = evalSleepLoaf(0.0); break;
            default: target = evalSleepSphinx(0.0); break;
        }
        double u = clamp01((q - kAwakeLie) / (1.0 - kAwakeLie));
        double e = u * u * (3.0 - 2.0 * u);
        double h = std::sin(PI * u);
        CatPose V = CatPose::lerp(evalLieDown(kAwakeLie), target, e);
        V.root.squash += 0.025 * h;
        V.chest.y += 0.5 * h;
        V.head.y += 0.8 * h;
        V.tail.curlSide += 5.0 * DEG * h;
        V.fx.phase = q;
        return V;
    }

    // That same nap pose -> awake. The first part blends the actual chosen
    // sleeping pose into the shared wake-up motion; the classic curl keeps
    // using the original wake sequence directly.
    CatPose evalSleepWake(int idx, double q) const {
        if (idx == 3) return evalWake(q);
        CatPose source;
        switch (idx) {
            case 0: source = evalSleepPancake(0.0); break;
            case 1: source = evalSleepLoaf(0.0); break;
            default: source = evalSleepSphinx(0.0); break;
        }
        double e = ss(0.0, 0.30, q);
        return CatPose::lerp(source, evalWake(q), e);
    }

    static double meowAt(double q) {
        return ss(0.03, MEOW_UP, q) * (1.0 - ss(MEOW_DOWN, MEOW_END, q)) - 0.16 * bump(q, 0.03, 0.05);
    }

    // Exact port of scream(pose, amt, loud, clock)
    static void scream(CatPose& q, double V, double r, double g) {
        double C = V * (0.6 + 0.4 * r);
        double w = clamp01(V);
        double L = std::max(0.0, V) * r;
        q.pelvis.y += -1.5 * C;
        q.chest.y += 3.0 * C;
        q.chest.z += 1.5 * C;
        q.head.y += 6.0 * C;
        q.head.z += 3.0 * C;
        q.head.pitch += -19.0 * DEG * C;
        q.earL.pitch += 20.0 * DEG * C;
        q.earL.splay += 16.0 * DEG * C;
        q.earR.pitch += 20.0 * DEG * C;
        q.earR.splay += 16.0 * DEG * C;
        q.tail.lift += 16.0 * DEG * C;
        q.tail.curlUp += -22.0 * DEG * C;

        q.mouth.open = std::max(q.mouth.open, w * (0.62 + 0.38 * r) * (1.0 + 0.07 * std::sin(g * 41.0)));
        q.head.x += 0.5 * L * std::sin(g * 67.0);
        q.head.roll += 1.6 * DEG * L * std::sin(g * 53.0);
        q.eyes.happy = std::max(q.eyes.happy, ss(0.3, 0.7, V));
        q.fx.meow = std::max(q.fx.meow, w);
        q.fx.loud = r;
        q.fx.boil = static_cast<double>(static_cast<int>(std::floor(g * 7.0)) % 3);
    }

    CatPose evalStretchAt(double q, double height) const {
        double r = clamp01(height / 34.0);
        double g = 0.5 - 0.5 * tcos(2.0 * q);
        double C = 0.5 - 0.5 * tcos(q);
        CatPose w = idle0_;
        w.pelvis.x = 0; w.pelvis.y = 32.0 - 2.0 * r; w.pelvis.z = -20.0 - 1.5 * C;
        w.chest.x = 0; w.chest.y = 15.5 + 8.0 * r + 0.6 * g; w.chest.z = 11.0 - C;
        w.head.x = 0; w.head.y = 32.0 + 27.0 * r + 0.8 * g; w.head.z = 21.0 - 9.0 * r - C;
        w.head.yaw = 0; w.head.roll = 3.0 * DEG * tsin(q); w.head.pitch = (4.0 - 2.0 * r) * DEG;
        w.earL.pitch = 14.0 * DEG; w.earL.splay = 8.0 * DEG;
        w.earR.pitch = 14.0 * DEG; w.earR.splay = 8.0 * DEG;
        w.tail.lift = 74.0 * DEG; w.tail.curlUp = 34.0 * DEG;
        w.tail.side = 12.0 * DEG * tsin(q); w.tail.curlSide = 34.0 * DEG * tsin(q - 0.14);
        w.legFL.x = 6.5 - r;  w.legFL.y = height; w.legFL.z = REACH_Z; w.legFL.curl = 0;
        w.legFR.x = -(6.5 - r); w.legFR.y = height; w.legFR.z = REACH_Z; w.legFR.curl = 0;
        w.legBL.z = -22.0;
        w.legBR.z = -22.0;
        w.eyes.open = 1.0 - bump(q, 0.5, 0.05);
        return w;
    }

private:
    static inline double tsin(double q) { return std::sin(q * TAU); }
    static inline double tcos(double q) { return std::cos(q * TAU); }
    static inline double clamp(double x, double lo = 0.0, double hi = 1.0) { return x < lo ? lo : (x > hi ? hi : x); }
    static inline double clamp01(double x) { return clamp(x, 0.0, 1.0); }
    static inline double mix(double a, double b, double t) { return a + (b - a) * t; }
    static inline double ss(double a, double b, double x) {
        double t = clamp01((x - a) / (b - a));
        return t * t * (3.0 - 2.0 * t);
    }
    static inline double frac(double x) { return x - std::floor(x); }
    static inline double bump(double q, double c, double r) {
        double g = std::fabs(q - c) / r;
        return g >= 1.0 ? 0.0 : 0.5 * (1.0 + std::cos(g * PI));
    }
    static inline double win(double q, double a, double b, double g) {
        return ss(a, a + g, q) * (1.0 - ss(b - g, b, q));
    }

    struct Keyframe {
        double t;
        CatPose pose;
        bool hit = false;
    };

    struct LagCfg {
        double head, earL, earR, tail;
        LagCfg() : head(0), earL(0), earR(0), tail(0) {}
        LagCfg(double h, double el, double er, double t) : head(h), earL(el), earR(er), tail(t) {}
        double forGroup(int grp) const {
            switch (grp) {
                case 1: return head;
                case 2: return earL;
                case 3: return earR;
                case 4: return tail;
                default: return 0.0;
            }
        }
    };

    // Exact Fritsch-Carlson monotonic cubic Hermite spline sequence (Iq in cat.js)
    struct ClipSeq {
        std::vector<double> ts;
        std::array<std::vector<double>, CatPose::TOTAL_FIELDS> v, mi, mo;
        LagCfg lag;

        void build(const std::vector<Keyframe>& keys, LagCfg lags = LagCfg()) {
            lag = lags;
            const size_t n = keys.size();
            ts.resize(n);
            std::vector<std::array<double, CatPose::TOTAL_FIELDS>> packed(n);
            for (size_t i = 0; i < n; ++i) {
                ts[i] = keys[i].t;
                keys[i].pose.packAll(packed[i].data());
            }
            for (int f = 0; f < CatPose::TOTAL_FIELDS; ++f) {
                v[f].resize(n);
                mi[f].assign(n, 0.0);
                mo[f].assign(n, 0.0);
                for (size_t i = 0; i < n; ++i) v[f][i] = packed[i][f];
                std::vector<double> slope(n - 1);
                for (size_t i = 0; i + 1 < n; ++i) {
                    slope[i] = (v[f][i + 1] - v[f][i]) / (ts[i + 1] - ts[i]);
                }
                for (size_t i = 1; i + 1 < n; ++i) {
                    if (keys[i].hit) {
                        mi[f][i] = 2.0 * slope[i - 1];
                        mo[f][i] = 0.0;
                        continue;
                    }
                    if (slope[i - 1] * slope[i] > 0.0) {
                        double h0 = ts[i] - ts[i - 1];
                        double h1 = ts[i + 1] - ts[i];
                        double w0 = 2.0 * h1 + h0;
                        double w1 = h1 + 2.0 * h0;
                        double m = (w0 + w1) / (w0 / slope[i - 1] + w1 / slope[i]);
                        mi[f][i] = mo[f][i] = m;
                    }
                }
            }
        }

        double evalField(int f, double t) const {
            size_t n = ts.size();
            size_t z = 0;
            while (z + 2 < n && t >= ts[z + 1]) ++z;
            double dt = ts[z + 1] - ts[z];
            double u = clamp01((t - ts[z]) / dt);
            double u2 = u * u, u3 = u2 * u;
            return (2.0 * u3 - 3.0 * u2 + 1.0) * v[f][z] +
                   (u3 - 2.0 * u2 + u) * dt * mo[f][z] +
                   (3.0 * u2 - 2.0 * u3) * v[f][z + 1] +
                   (u3 - u2) * dt * mi[f][z + 1];
        }

        CatPose eval(double p) const {
            double tp[5];
            for (int grp = 0; grp < 5; ++grp) {
                double lg = lag.forGroup(grp);
                tp[grp] = (lg > 0.0) ? clamp01(p - lg * ss(0.0, 3.0 * lg, p) * (1.0 - ss(1.0 - 3.0 * lg, 1.0, p))) : p;
            }
            double out[CatPose::TOTAL_FIELDS];
            for (int f = 0; f < CatPose::TOTAL_FIELDS; ++f) {
                out[f] = evalField(f, tp[CatPose::partGroup(f)]);
            }
            CatPose res;
            res.unpackAll(out);
            return res;
        }
    };

    static CatPose standBase() {
        CatPose p = CatPose::rest();
        p.pelvis.y = 28.0; p.pelvis.z = -16.5;
        p.chest.y = 29.5;  p.chest.z = 14.0;
        p.head.y = 53.0;   p.head.z = 23.0;
        return p;
    }

    static CatPose mirrorPose(const CatPose& q) {
        CatPose v = q;
        v.earL = q.earR; v.earR = q.earL;
        v.legFL = q.legFR; v.legFR = q.legFL;
        v.legBL = q.legBR; v.legBR = q.legBL;
        v.root.x = -v.root.x; v.root.yaw = -v.root.yaw; v.root.roll = -v.root.roll;
        v.pelvis.x = -v.pelvis.x; v.pelvis.roll = -v.pelvis.roll;
        v.chest.x = -v.chest.x; v.chest.roll = -v.chest.roll;
        v.head.x = -v.head.x; v.head.yaw = -v.head.yaw; v.head.roll = -v.head.roll;
        v.legFL.x = -v.legFL.x; v.legFR.x = -v.legFR.x;
        v.legBL.x = -v.legBL.x; v.legBR.x = -v.legBR.x;
        v.tail.side = -v.tail.side; v.tail.curlSide = -v.tail.curlSide;
        v.eyes.lookX = -v.eyes.lookX;
        std::swap(v.fx.impactL, v.fx.impactR);
        return v;
    }

    static void headShake(CatPose& q, double V, double r, double g, double C) {
        if (V <= r || V >= g) return;
        double w = (V - r) / (g - r);
        double L = std::pow(std::sin(PI * w), 1.2);
        double P = tsin(C * w);
        double EA = tsin(C * w - 0.16);
        q.head.roll += 15.0 * DEG * L * P;
        q.head.yaw += 13.0 * DEG * L * P;
        q.earL.splay += 20.0 * DEG * L * (0.6 - EA);
        q.earR.splay += 20.0 * DEG * L * (0.6 + EA);
        q.chest.roll += 4.0 * DEG * L * tsin(C * w - 0.1);
        q.tail.curlSide -= 14.0 * DEG * L * tsin(C * w - 0.3);
        q.eyes.open *= 1.0 - 0.95 * ss(0.0, 0.2, w) * (1.0 - ss(0.8, 1.0, w));
    }

    struct StepSample { double z, y, curl, swing; };
    static StepSample gaitLeg(double q, double stride, double duty, double liftH) {
        q = frac(q);
        double C = stride * duty * 0.5;
        if (q < duty) return {C - stride * q, 0.0, 0.0, 0.0};
        double w = (q - duty) / (1.0 - duty);
        double L = 1.0 - duty;
        double P = -stride * L;
        double w2 = w * w, w3 = w2 * w;
        double z = (2.0 * w3 - 3.0 * w2 + 1.0) * (-C) + (w3 - 2.0 * w2 + w) * P +
                   (3.0 * w2 - 2.0 * w3) * C + (w3 - w2) * P;
        double y = liftH * std::pow(std::sin(PI * std::pow(w, 0.85)), 1.25);
        double curl = std::pow(std::sin(PI * std::pow(w, 0.7)), 2.0);
        return {z, y, curl, std::sin(PI * w)};
    }

    static void turnSteps(CatPose& q, double V, double r, double g, double C, double w) {
        static constexpr double phases[4] = {0.0, 0.5, 0.54, 0.04}; // FL, FR, BL, BR
        for (int i = 0; i < 4; ++i) {
            double EA = frac(V / r - phases[i]);
            auto& leg = q.leg(i);
            double IA, zA = 0.0, rq = 0.0;
            if (EA < g) {
                IA = r * (g * 0.5 - EA);
            } else {
                double WA = (EA - g) / (1.0 - g);
                IA = r * g * (ss(0.0, 1.0, WA) - 0.5);
                zA = std::sin(PI * WA);
                rq = zA * zA;
            }
            IA *= w;
            double ox = leg.x, oz = leg.z;
            leg.x = ox * std::cos(IA) + oz * std::sin(IA);
            leg.z = oz * std::cos(IA) - ox * std::sin(IA);
            leg.y += C * w * zA;
            leg.curl = std::max(leg.curl, 0.9 * w * rq);
        }
    }

    static ClipSeq makePawSeq(const CatPose& base, bool wide) {
        CatPose r = base;
        if (wide) {
            r.root.yaw = 24.0 * DEG;
            r.pelvis.x = 0; r.pelvis.y = 21.0; r.pelvis.z = -13.0;
            r.chest.x = -4.0; r.chest.y = 36.0; r.chest.z = 7.0; r.chest.roll = 10.0 * DEG;
            r.head.x = -9.0; r.head.y = 57.0; r.head.z = 14.0; r.head.yaw = 2.0 * DEG; r.head.pitch = 2.0 * DEG; r.head.roll = -16.0 * DEG;
            r.legFL = {38.0, 55.0, 10.0, 0.1};
        } else {
            r.root.yaw = 0;
            r.pelvis.x = 0; r.pelvis.y = 21.0; r.pelvis.z = -15.0;
            r.chest.x = -4.0; r.chest.y = 36.0; r.chest.z = 2.0; r.chest.roll = 10.0 * DEG;
            r.head.x = -9.0; r.head.y = 57.0; r.head.z = 6.0; r.head.yaw = 4.0 * DEG; r.head.pitch = 2.0 * DEG; r.head.roll = -14.0 * DEG;
            r.legFL = {27.0, 47.0, 26.0, 0.15};
        }
        r.legFR.z = 16.0;
        r.earL.pitch = 10.0 * DEG; r.earR.pitch = 10.0 * DEG;
        r.tail.side = -10.0 * DEG; r.tail.curlSide = -24.0 * DEG;

        CatPose g = base;
        g.pelvis.x = 0; g.pelvis.y = 26.5; g.pelvis.z = -12.0;
        g.chest.x = 2.0; g.chest.y = 20.5; g.chest.z = 18.0; g.chest.roll = 7.0 * DEG;
        g.head.x = 0; g.head.y = 39.0; g.head.z = 25.0; g.head.yaw = 6.0 * DEG; g.head.pitch = 14.0 * DEG; g.head.roll = 5.0 * DEG;
        g.legFL = {REACH_X, 0.0, REACH_Z, 0.0};
        g.legFR.z = 16.0;
        g.earL.pitch = 24.0 * DEG; g.earL.splay = 6.0 * DEG;
        g.earR.pitch = 24.0 * DEG; g.earR.splay = 6.0 * DEG;
        g.tail.lift = 60.0 * DEG; g.tail.side = 4.0 * DEG; g.tail.curlSide = 4.0 * DEG;

        CatPose C = g;
        C.chest.y = 19.8; C.head.y = 38.0; C.legFL.z = REACH_Z + 0.6;

        CatPose w = base;
        w.chest.y = 28.0; w.chest.z = 14.5;
        w.head.y = 50.0; w.head.z = 23.5; w.head.pitch = 4.0 * DEG;
        w.legFL = {9.0, 7.0, 25.0, 0.5};

        ClipSeq seq;
        seq.build({{0.0, base}, {0.24, r}, {PAW_HIT, g, true}, {0.55, C}, {0.76, w}, {1.0, base}},
                  LagCfg{0.0, 0.03, 0.03, 0.07});
        return seq;
    }

    CatClips() {
        metas_ = {{
            {ClipId::Idle,     "idle",     4.0,  true,  0.0,         0.0,     0.0,      0.0},
            {ClipId::Walk,     "walk",     0.72, true,  WALK_STRIDE, 0.0,     0.0,      0.0},
            {ClipId::Run,      "run",      0.44, true,  RUN_STRIDE,  0.0,     0.0,      0.0},
            {ClipId::Sit,      "sit",      4.0,  true,  0.0,         0.0,     0.0,      0.0},
            {ClipId::Loading,  "loading",  3.2,  true,  0.0,         0.0,     0.0,      0.0},
            {ClipId::LieDown,  "lieDown",  2.1,  false, 0.0,         0.0,     0.0,      0.0},
            {ClipId::Sleep,    "sleep",    3.6,  true,  0.0,         0.0,     0.0,      0.0},
            {ClipId::Wake,     "wake",     2.8,  false, 0.0,         0.0,     0.0,      0.0},
            {ClipId::PawLeft,  "pawLeft",  0.42, false, 0.0,         PAW_HIT, REACH_X,  REACH_Z},
            {ClipId::PawRight, "pawRight", 0.42, false, 0.0,         PAW_HIT, -REACH_X, REACH_Z},
            {ClipId::PawBoth,  "pawBoth",  0.52, false, 0.0,         PAW_HIT, 0.0,      REACH_Z},
            {ClipId::SpinFall, "spinFall", 3.6,  false, 0.0,         0.0,     0.0,      0.0},
            {ClipId::Purr360,  "purr360",  2.6,  false, 0.0,         0.0,     0.0,      0.0},
            {ClipId::Stretch,  "stretch",  2.8,  true,  0.0,         0.0,     0.0,      0.0},
            {ClipId::Meow,     "meow",     1.1,  false, 0.0,         0.0,     0.0,      0.0},
            {ClipId::Roll,     "roll",     0.64, true,  0.0,         0.0,     0.0,      0.0},
            {ClipId::SleepPancake, "sleepPancake", 4.2, true, 0.0,      0.0,     0.0,      0.0},
            {ClipId::SleepLoaf,    "sleepLoaf",    4.2, true, 0.0,      0.0,     0.0,      0.0},
            {ClipId::SleepSphinx,  "sleepSphinx",  4.2, true, 0.0,      0.0,     0.0,      0.0},
        }};

        // yq (idle base)
        yq_ = standBase();
        yq_.tail.lift = 50.0 * DEG; yq_.tail.curlUp = 55.0 * DEG; yq_.tail.side = 0; yq_.tail.curlSide = 0;
        idle0_ = evalIdle(0.0);

        // LA (sit base)
        sitBase_ = CatPose::rest();
        sitBase_.pelvis.y = 14.0; sitBase_.pelvis.z = -6.0;
        sitBase_.chest.y = 33.0;  sitBase_.chest.z = 3.5;
        sitBase_.head.y = 62.5;   sitBase_.head.z = 12.0; sitBase_.head.yaw = 0.47; sitBase_.head.roll = 0.15; sitBase_.head.pitch = -0.04;
        sitBase_.legFL.x = 7.5;   sitBase_.legFL.z = 18.0;
        sitBase_.legFR.x = -7.5;  sitBase_.legFR.z = 18.0;
        sitBase_.legBL.x = 16.0;  sitBase_.legBL.z = 8.0;
        sitBase_.legBR.x = -16.0; sitBase_.legBR.z = 8.0;
        sitBase_.tail.lift = 0.0; sitBase_.tail.side = 2.35; sitBase_.tail.curlUp = 0.0; sitBase_.tail.curlSide = -2.1;

        // wA (sleep base)
        sleepBase_ = CatPose::rest();
        sleepBase_.pelvis.x = 6.0; sleepBase_.pelvis.y = 12.0; sleepBase_.pelvis.z = -15.0;
        sleepBase_.chest.x = -2.0; sleepBase_.chest.y = 12.0; sleepBase_.chest.z = 5.0;
        sleepBase_.head.x = 4.0; sleepBase_.head.y = 14.0; sleepBase_.head.z = 22.0;
        sleepBase_.head.yaw = 52.0 * DEG; sleepBase_.head.pitch = 10.0 * DEG; sleepBase_.head.roll = 14.0 * DEG;
        sleepBase_.earL = {8.0 * DEG, 6.0 * DEG};
        sleepBase_.earR = {8.0 * DEG, 4.0 * DEG};
        sleepBase_.legFL = {13.0, 0.0, 9.0, 1.0};
        sleepBase_.legFR = {-4.0, 0.0, 16.0, 1.0};
        sleepBase_.legBL = {17.0, 0.0, 1.0, 0.6};
        sleepBase_.legBR = {-9.0, 0.0, -10.0, 0.6};
        sleepBase_.tail.lift = -10.0 * DEG; sleepBase_.tail.side = 84.0 * DEG;
        sleepBase_.tail.curlUp = 0.0; sleepBase_.tail.curlSide = 140.0 * DEG;
        sleepBase_.eyes.open = 0.0;
        sleepBase_.shadow.scale = 1.05;
        sleep0_ = evalSleep(0.0);

        // Alternate sleep pose: a stretched-out "pancake" sprawl with both
        // forelegs reaching forward and hind legs trailing behind.
        sleepPancakeBase_ = sleepBase_;
        sleepPancakeBase_.pelvis.x = 2.0; sleepPancakeBase_.pelvis.y = 13.0; sleepPancakeBase_.pelvis.z = -27.0;
        sleepPancakeBase_.chest.x = 0.0; sleepPancakeBase_.chest.y = 12.0; sleepPancakeBase_.chest.z = 11.0;
        sleepPancakeBase_.head.x = 0.0; sleepPancakeBase_.head.y = 12.5; sleepPancakeBase_.head.z = 31.0;
        sleepPancakeBase_.head.yaw = 28.0 * DEG; sleepPancakeBase_.head.pitch = 10.0 * DEG; sleepPancakeBase_.head.roll = 12.0 * DEG;
        sleepPancakeBase_.earL = {18.0 * DEG, 10.0 * DEG};
        sleepPancakeBase_.earR = {18.0 * DEG, 8.0 * DEG};
        sleepPancakeBase_.legFL = {11.0, 0.8, 33.0, 0.2};
        sleepPancakeBase_.legFR = {-11.0, 0.0, 30.0, 0.2};
        sleepPancakeBase_.legBL = {14.0, 0.0, -29.0, 0.1};
        sleepPancakeBase_.legBR = {-14.0, 0.0, -29.0, 0.1};
        sleepPancakeBase_.tail.lift = -8.0 * DEG; sleepPancakeBase_.tail.side = 68.0 * DEG;
        sleepPancakeBase_.tail.curlUp = 0.0; sleepPancakeBase_.tail.curlSide = 90.0 * DEG;
        sleepPancakeBase_.eyes.open = 0.0;
        sleepPancakeBase_.shadow.scale = 1.08;

        // A tighter, rounder "loaf" nap: paws tucked in front, tail curled.
        sleepLoafBase_ = sleepBase_;
        sleepLoafBase_.pelvis.x = 0.0; sleepLoafBase_.pelvis.y = 13.0; sleepLoafBase_.pelvis.z = -10.0;
        sleepLoafBase_.chest.x = 0.0; sleepLoafBase_.chest.y = 13.0; sleepLoafBase_.chest.z = -2.0;
        sleepLoafBase_.head.x = 0.0; sleepLoafBase_.head.y = 15.0; sleepLoafBase_.head.z = 17.0;
        sleepLoafBase_.head.yaw = 18.0 * DEG; sleepLoafBase_.head.pitch = 18.0 * DEG; sleepLoafBase_.head.roll = 0.0;
        sleepLoafBase_.earL = {10.0 * DEG, 10.0 * DEG};
        sleepLoafBase_.earR = {10.0 * DEG, 8.0 * DEG};
        sleepLoafBase_.legFL = {6.0, 0.0, 28.0, 1.1};
        sleepLoafBase_.legFR = {-6.0, 0.0, 16.0, 1.1};
        sleepLoafBase_.legBL = {15.0, 0.0, -5.0, 0.8};
        sleepLoafBase_.legBR = {-15.0, 0.0, -5.0, 0.8};
        sleepLoafBase_.tail.lift = -2.0 * DEG; sleepLoafBase_.tail.side = 65.0 * DEG;
        sleepLoafBase_.tail.curlUp = 0.0; sleepLoafBase_.tail.curlSide = 185.0 * DEG;
        sleepLoafBase_.eyes.open = 0.0;
        sleepLoafBase_.shadow.scale = 1.02;

        // "Sphinx" dozing: chest up, both forelegs stretched out ahead.
        sleepSphinxBase_ = sleepBase_;
        sleepSphinxBase_.pelvis.x = 0.0; sleepSphinxBase_.pelvis.y = 13.0; sleepSphinxBase_.pelvis.z = -12.0;
        sleepSphinxBase_.chest.x = 0.0; sleepSphinxBase_.chest.y = 16.0; sleepSphinxBase_.chest.z = 4.0;
        sleepSphinxBase_.head.x = 0.0; sleepSphinxBase_.head.y = 28.0; sleepSphinxBase_.head.z = 21.0;
        sleepSphinxBase_.head.yaw = 12.0 * DEG; sleepSphinxBase_.head.pitch = 5.0 * DEG; sleepSphinxBase_.head.roll = 0.0;
        sleepSphinxBase_.earL = {8.0 * DEG, 7.0 * DEG};
        sleepSphinxBase_.earR = {8.0 * DEG, 6.0 * DEG};
        sleepSphinxBase_.legFL = {7.0, 1.8, 32.0, 0.0};
        sleepSphinxBase_.legFR = {-7.0, 0.0, 27.0, 0.0};
        sleepSphinxBase_.legBL = {15.0, 0.0, -4.0, 0.8};
        sleepSphinxBase_.legBR = {-15.0, 0.0, -4.0, 0.8};
        sleepSphinxBase_.tail.lift = -5.0 * DEG; sleepSphinxBase_.tail.side = 68.0 * DEG;
        sleepSphinxBase_.tail.curlUp = 0.0; sleepSphinxBase_.tail.curlSide = 175.0 * DEG;
        sleepSphinxBase_.eyes.open = 0.0;
        sleepSphinxBase_.shadow.scale = 1.06;

        // lieDown sequence (fq)
        {
            CatPose k1 = sitBase_; k1.eyes.open = 1.0; k1.head.pitch = 3.0 * DEG;
            CatPose k2 = k1; k2.head.y = 61.0;
            CatPose k3 = sitBase_;
            k3.pelvis.y = 11.0; k3.pelvis.z = -12.0;
            k3.chest.y = 12.0; k3.chest.z = 6.0;
            k3.head.y = 32.0; k3.head.z = 16.0; k3.head.pitch = 6.0 * DEG; k3.head.yaw = 8.0 * DEG;
            k3.legFL.x = 8.0; k3.legFL.z = 24.0; k3.legFR.x = -8.0; k3.legFR.z = 24.0;
            k3.legBL.x = 13.0; k3.legBL.z = -5.0; k3.legBR.x = -12.0; k3.legBR.z = -6.0;
            k3.tail.side = 112.0 * DEG; k3.tail.curlSide = 0.0;
            k3.eyes.open = 0.78;
            CatPose k4 = sleepBase_;
            k4.pelvis.y = 13.0; k4.chest.y = 13.0;
            k4.head.y = 22.0; k4.head.x = 5.0; k4.head.z = 21.0;
            k4.head.yaw = 36.0 * DEG; k4.head.roll = 5.0 * DEG; k4.head.pitch = 2.0 * DEG;
            k4.legFL.z = 19.0; k4.legFL.curl = 0.6; k4.legFR.z = 19.0; k4.legFR.curl = 0.6;
            k4.tail.curlSide = 100.0 * DEG; k4.eyes.open = 0.08;
            CatPose k5 = sleep0_;
            k5.root.squash = 0.95; k5.head.y = 13.2; k5.fx.zzz = 0.0;
            lieDownSeq_.build({{0.0, idle0_}, {0.26, k1}, {0.36, k2}, {0.58, k3}, {0.78, k4}, {0.9, k5}, {1.0, sleep0_}},
                              LagCfg{0.02, 0.03, 0.03, 0.05});
        }

        // wake sequence (wV)
        {
            CatPose k1 = sleepBase_;
            k1.head.y = 24.0; k1.head.x = 8.0; k1.head.yaw = 26.0 * DEG; k1.head.roll = 4.0 * DEG; k1.head.pitch = 0.0;
            k1.eyes.open = 0.55; k1.fx.zzz = 0.0;
            CatPose k2 = k1; k2.head.y = 24.6;
            CatPose k3 = idle0_;
            k3.pelvis.y = 21.0; k3.pelvis.z = -14.0;
            k3.chest.y = 19.0; k3.chest.z = 7.0;
            k3.head.y = 40.0; k3.head.z = 18.0; k3.head.pitch = 4.0 * DEG;
            k3.legFL.z = 20.0; k3.legFR.z = 20.0;
            k3.tail.lift = 30.0 * DEG; k3.tail.side = 20.0 * DEG; k3.tail.curlSide = 30.0 * DEG;
            k3.eyes.open = 0.6;
            CatPose k4 = idle0_;
            k4.pelvis.y = 32.0; k4.pelvis.z = -18.0;
            k4.chest.y = 13.0; k4.chest.z = 7.0;
            k4.head.y = 27.0; k4.head.z = 21.0; k4.head.pitch = -8.0 * DEG;
            k4.legFL.x = 11.0; k4.legFL.z = 38.0; k4.legFR.x = -11.0; k4.legFR.z = 38.0;
            k4.legBL.x = 11.0; k4.legBL.z = -18.0; k4.legBR.x = -11.0; k4.legBR.z = -18.0;
            k4.earL = {13.0 * DEG, 10.0 * DEG}; k4.earR = {13.0 * DEG, 10.0 * DEG};
            k4.tail.lift = 88.0 * DEG; k4.tail.curlUp = 55.0 * DEG; k4.eyes.open = 0.0;
            CatPose k5 = k4;
            k5.pelvis.y = 33.5; k5.pelvis.z = -19.0; k5.chest.y = 11.5;
            k5.head.y = 25.0; k5.head.pitch = -14.0 * DEG;
            k5.legFL.z = 40.0; k5.legFR.z = 40.0;
            k5.tail.lift = 96.0 * DEG; k5.tail.curlUp = 40.0 * DEG;
            CatPose k6 = idle0_;
            k6.pelvis.y = 27.0; k6.chest.y = 31.0; k6.chest.z = 15.0;
            k6.head.y = 55.0; k6.head.z = 24.0; k6.head.pitch = -3.0 * DEG; k6.eyes.open = 0.35;
            wakeSeq_.build({{0.0, sleep0_}, {0.13, k1}, {0.2, k2}, {0.34, k3}, {0.46, k4}, {0.6, k5}, {0.74, k6}, {0.9, idle0_}, {1.0, idle0_}},
                           LagCfg{0.0, 0.025, 0.025, 0.035});
        }

        // pawLeft / pawRight sequences
        pawLWide_ = makePawSeq(idle0_, true);
        pawLNarrow_ = makePawSeq(idle0_, false);
        CatPose mirIdle = mirrorPose(idle0_);
        pawRWide_ = makePawSeq(mirIdle, true);
        pawRNarrow_ = makePawSeq(mirIdle, false);

        // pawBoth sequence (Uq)
        {
            auto makeBoth = [&](CatPose base, CatPose::Leg lf) {
                base.legFL = lf;
                base.legFR = lf;
                base.legFR.x = -lf.x;
                return base;
            };
            CatPose k1 = idle0_;
            k1.pelvis.y = 22.0; k1.pelvis.z = -15.0; k1.chest.y = 25.0; k1.chest.z = 9.0;
            k1.head.x = 0; k1.head.y = 46.0; k1.head.z = 19.0; k1.head.pitch = 6.0 * DEG;
            k1.earL.pitch = 8.0 * DEG; k1.earR.pitch = 8.0 * DEG;
            k1 = makeBoth(k1, {11.0, 4.0, 19.0, 0.5});

            CatPose k2 = idle0_;
            k2.pelvis.x = 0; k2.pelvis.y = 21.0; k2.pelvis.z = -13.0;
            k2.chest.x = 0; k2.chest.y = 43.0; k2.chest.z = 0.0;
            k2.head.x = 0; k2.head.y = 65.0; k2.head.z = 6.0; k2.head.yaw = 0; k2.head.pitch = -4.0 * DEG; k2.head.roll = 0;
            k2.earL = {10.0 * DEG, 8.0 * DEG}; k2.earR = {10.0 * DEG, 8.0 * DEG};
            k2.tail.lift = 25.0 * DEG; k2.tail.curlUp = 50.0 * DEG; k2.tail.side = 0; k2.tail.curlSide = 0;
            k2.eyes.open = 1.12;
            k2 = makeBoth(k2, {39.0, 58.0, 9.0, 0.1});

            CatPose k3 = idle0_;
            k3.pelvis.x = 0; k3.pelvis.y = 28.0; k3.pelvis.z = -11.0;
            k3.chest.x = 0; k3.chest.y = 19.5; k3.chest.z = 18.0;
            k3.head.x = 0; k3.head.y = 37.0; k3.head.z = 26.0; k3.head.yaw = 0; k3.head.pitch = 16.0 * DEG; k3.head.roll = 0;
            k3.earL = {28.0 * DEG, 10.0 * DEG}; k3.earR = {28.0 * DEG, 10.0 * DEG};
            k3.tail.lift = 72.0 * DEG; k3.tail.side = 0; k3.tail.curlSide = 0;
            k3 = makeBoth(k3, {7.5, 0.0, REACH_Z, 0.0});

            CatPose k4 = k3; k4.chest.y = 18.6; k4.head.y = 35.5;

            CatPose k5 = idle0_;
            k5.chest.y = 28.0; k5.chest.z = 14.5;
            k5.head.x = 0; k5.head.y = 50.0; k5.head.z = 23.5; k5.head.pitch = 4.0 * DEG;
            k5 = makeBoth(k5, {9.5, 6.0, 25.0, 0.5});

            pawBothSeq_.build({{0.0, idle0_}, {0.07, k1}, {0.27, k2}, {PAW_HIT, k3, true}, {0.56, k4}, {0.78, k5}, {1.0, idle0_}},
                              LagCfg{0.0, 0.03, 0.03, 0.07});
        }

        // purr360 sequence (Bq)
        {
            CatPose k1 = idle0_;
            k1.chest.y = 27.0; k1.head.y = 49.0; k1.head.pitch = 6.0 * DEG; k1.pelvis.y = 26.0; k1.tail.lift = 60.0 * DEG;
            CatPose k2 = idle0_;
            k2.chest.y = 32.0; k2.chest.z = 14.0; k2.pelvis.y = 29.5;
            k2.head.y = 57.0; k2.head.z = 22.0; k2.head.pitch = -7.0 * DEG;
            k2.tail.lift = 90.0 * DEG; k2.tail.curlUp = 6.0 * DEG;
            CatPose k3 = idle0_;
            k3.chest.y = 28.5; k3.head.y = 51.0;
            purrSeq_.build({{0.0, idle0_}, {0.07, k1}, {0.17, k2}, {0.84, k2}, {0.93, k3}, {1.0, idle0_}},
                           LagCfg{0.0, 0.02, 0.02, 0.03});
        }

        // spinFall integral table (RA) & sequence (rV)
        {
            spinTable_[0] = 0.0;
            for (int i = 0; i < 200; ++i) {
                double g = (i + 0.5) / 200.0;
                double v = std::min(1.0, g / 0.14) * std::pow(1.0 - g, 0.75);
                spinTable_[i + 1] = spinTable_[i] + v;
            }
            auto wideLegs = [&](CatPose p) {
                p.legFL.x = 14.0; p.legFL.z = 19.0;
                p.legFR.x = -14.0; p.legFR.z = 19.0;
                p.legBL.x = 14.0; p.legBL.z = -19.0;
                p.legBR.x = -14.0; p.legBR.z = -19.0;
                return p;
            };
            CatPose V = idle0_;
            V.root.yaw = -26.0 * DEG; V.chest.y = 22.0; V.pelvis.y = 21.0;
            V.head.y = 42.0; V.head.yaw = -14.0 * DEG;
            V.tail.side = 20.0 * DEG; V.tail.curlSide = 40.0 * DEG;
            V.earL.pitch = 8.0 * DEG; V.earR.pitch = 8.0 * DEG;

            CatPose r = wideLegs(idle0_);
            r.chest.y = 26.0; r.pelvis.y = 24.0; r.head.y = 48.0; r.head.pitch = -2.0 * DEG;
            r.earL = {8.0 * DEG, 14.0 * DEG}; r.earR = {8.0 * DEG, 14.0 * DEG};
            r.tail.lift = 30.0 * DEG; r.tail.curlUp = 10.0 * DEG; r.tail.side = -25.0 * DEG; r.tail.curlSide = -95.0 * DEG;
            r.eyes.dizzy = 0.7;

            CatPose g = wideLegs(idle0_);
            g.root.roll = -10.0 * DEG; g.chest.x = 6.0; g.chest.y = 24.0; g.pelvis.x = 3.0; g.pelvis.y = 22.0;
            g.head.x = 12.0; g.head.y = 44.0; g.head.roll = -18.0 * DEG; g.head.pitch = 4.0 * DEG;
            g.tail.lift = 45.0 * DEG; g.tail.side = 25.0 * DEG; g.tail.curlSide = 60.0 * DEG;
            g.eyes.dizzy = 1.0;
            g.legFR = {-14.0, 9.0, 21.0, 0.3}; g.legBR.y = 4.0;

            CatPose C = wideLegs(idle0_);
            C.root.roll = 13.0 * DEG; C.root.yaw = -10.0 * DEG;
            C.chest.x = -6.0; C.chest.y = 25.0; C.pelvis.x = -4.0; C.pelvis.y = 22.0;
            C.head.x = -14.0; C.head.y = 45.0; C.head.roll = 20.0 * DEG; C.head.pitch = -6.0 * DEG;
            C.tail.lift = 60.0 * DEG; C.tail.side = -20.0 * DEG; C.tail.curlSide = -50.0 * DEG;
            C.eyes.dizzy = 1.0;
            C.legFL = {18.0, 17.0, 22.0, 0.2}; C.legBL.y = 9.0; C.legBL.x = 17.0;

            CatPose w = idle0_;
            w.root.roll = 90.0 * DEG; w.root.yaw = -30.0 * DEG; w.root.x = 24.0; w.root.z = 6.0; w.root.y = 7.0;
            w.chest.y = 25.0; w.chest.z = 11.0; w.pelvis.y = 25.0;
            w.head.x = -2.0; w.head.y = 38.0; w.head.z = 27.0; w.head.yaw = 8.0 * DEG; w.head.pitch = 40.0 * DEG;
            w.legFL = {12.0, -6.0, 18.0, 0.0}; w.legFR = {-6.0, -8.0, 23.0, 0.0};
            w.legBL = {12.0, -6.0, -18.0, 0.0}; w.legBR = {-6.0, -8.0, -23.0, 0.0};
            w.tail.lift = 25.0 * DEG; w.tail.side = -10.0 * DEG; w.tail.curlUp = 25.0 * DEG; w.tail.curlSide = 0.0;
            w.eyes.dizzy = 1.0;

            CatPose L = w;
            L.root.roll = 150.0 * DEG; L.root.yaw = -35.0 * DEG; L.root.x = 12.0; L.root.z = 9.0; L.root.y = 9.0;
            L.head.y = 34.0; L.head.yaw = -25.0 * DEG; L.head.pitch = 62.0 * DEG;
            L.legFL = {24.0, -13.0, 13.0, 0.0}; L.legFR = {-24.0, -9.0, 12.0, 0.0};
            L.legBL = {26.0, -8.0, -22.0, 0.0}; L.legBR = {-18.0, -13.0, -22.0, 0.0};
            L.tail.side = 0.0; L.tail.curlUp = -20.0 * DEG; L.tail.curlSide = -55.0 * DEG;

            CatPose P = L;
            P.root.roll = 162.0 * DEG; P.root.y = 13.0; P.head.pitch = 50.0 * DEG;
            P.legFL = {28.0, -14.0, 18.0, 0.0}; P.legBL = {30.0, -8.0, -28.0, 0.0};
            P.legFR.x = -23.0; P.legFR.y = -10.0; P.legBR.x = -21.0; P.legBR.y = -14.0;
            P.tail.curlUp = 20.0 * DEG;

            CatPose EA = idle0_;
            EA.root.roll = 34.0 * DEG; EA.root.yaw = -14.0 * DEG; EA.root.x = 8.0; EA.root.y = 3.0;
            EA.chest.y = 18.0; EA.pelvis.y = 17.0;
            EA.head.x = 5.0; EA.head.y = 37.0; EA.head.z = 21.0; EA.head.pitch = 14.0 * DEG; EA.head.roll = -16.0 * DEG;
            EA.eyes.dizzy = 0.5;
            EA.legFL.x = 15.0; EA.legFL.z = 20.0; EA.legFR.x = -6.0; EA.legFR.z = 17.0;
            EA.legBL.x = 14.0; EA.legBR.x = -7.0;

            CatPose Z = wideLegs(idle0_);
            Z.chest.y = 25.0; Z.pelvis.y = 23.5; Z.head.y = 46.0; Z.head.pitch = 5.0 * DEG;

            spinSeq_.build({
                {0.0, idle0_}, {0.05, V}, {0.13, r}, {0.34, r}, {0.43, g}, {0.51, C},
                {0.57, w, true}, {0.61, P}, {0.65, L}, {0.82, L}, {0.885, EA}, {0.925, Z}, {1.0, idle0_}
            }, LagCfg{0.0, 0.012, 0.012, 0.02});
        }

        // roll base (n)
        rollBase_ = CatPose::rest();
        rollBase_.root.pivotY = 22.0;
        rollBase_.pelvis.y = 18.0; rollBase_.pelvis.z = -10.0;
        rollBase_.chest.y = 26.0;  rollBase_.chest.z = 0.0;
        rollBase_.head.y = 21.0;   rollBase_.head.z = 14.0; rollBase_.head.pitch = 32.0 * DEG;
        rollBase_.legFL = {7.0, 3.0, 6.0, 1.0};
        rollBase_.legFR = {-7.0, 3.0, 6.0, 1.0};
        rollBase_.legBL = {9.0, 2.0, -2.0, 1.0};
        rollBase_.legBR = {-9.0, 2.0, -2.0, 1.0};
        rollBase_.tail.lift = -115.0 * DEG; rollBase_.tail.curlUp = -120.0 * DEG; rollBase_.tail.ground = 0.0;
    }

    CatPose evalIdle(double q) const {
        CatPose V = yq_;
        double r = 0.5 - 0.5 * tcos(2.0 * q);
        V.chest.y += 0.9 * r;
        V.pelvis.y += 0.5 * r;
        V.head.y += 1.4 * (0.5 - 0.5 * tcos(2.0 * q - 0.08));
        V.head.x += 0.9 * tsin(q);
        V.head.yaw += 6.0 * DEG * bump(q, 0.62, 0.2);
        V.head.roll += 4.0 * DEG * bump(q, 0.62, 0.22);
        V.pelvis.x += 0.7 * tsin(q);
        V.chest.x += 0.7 * tsin(q);
        V.tail.side += 14.0 * DEG * tsin(q);
        V.tail.curlSide += 30.0 * DEG * tsin(q - 0.14);
        V.tail.curlUp += 8.0 * DEG * tsin(2.0 * q - 0.2);
        V.eyes.open = 1.0 - bump(q, 0.3, 0.035);
        double g = bump(q, 0.545, 0.022) + 0.7 * bump(q, 0.6, 0.022);
        V.earL.splay += 24.0 * DEG * g;
        V.earL.pitch += 14.0 * DEG * g;
        return V;
    }

    CatPose evalWalk(double q) const {
        CatPose V = standBase();
        static constexpr double phases[4] = {0.25, 0.75, 0.0, 0.5}; // FL, FR, BL, BR
        for (int i = 0; i < 4; ++i) {
            bool isFront = i < 2;
            double side = (i % 2 == 0) ? 1.0 : -1.0;
            StepSample g = gaitLeg(q - phases[i], WALK_STRIDE, WALK_DUTY, isFront ? 10.5 : 9.0);
            auto& w = V.leg(i);
            w.z += g.z;
            w.y = g.y;
            w.curl = 0.8 * g.curl;
            w.x = side * (8.6 - 1.4 * g.swing);
        }
        V.pelvis.y = 27.4 + 1.3 * tcos(2.0 * q - 0.62);
        V.chest.y = 29.0 + 1.3 * tcos(2.0 * q - 0.62 - 0.5);
        V.pelvis.x = 1.6 * tcos(q - 0.31);
        V.chest.x = 1.4 * tcos(q - 0.56);
        V.pelvis.roll = 6.0 * DEG * tcos(q - 0.31);
        V.chest.roll = 5.0 * DEG * tcos(q - 0.56);
        V.head.y = 52.0 + 1.2 * tcos(2.0 * q - 1.28);
        V.head.z = 24.5 + 0.8 * tcos(2.0 * q - 0.3);
        V.head.x = 1.0 * tcos(q - 0.62);
        V.head.pitch = 3.0 * DEG + 2.2 * DEG * tcos(2.0 * q - 0.2);
        V.head.roll = -2.0 * DEG * tcos(q - 0.6);
        V.earL.pitch = V.earR.pitch = 5.0 * DEG + 3.0 * DEG * tcos(2.0 * q - 0.45);
        V.tail.lift = 48.0 * DEG + 4.0 * DEG * tcos(2.0 * q - 0.8);
        V.tail.curlUp = 62.0 * DEG + 9.0 * DEG * tcos(2.0 * q - 1.05);
        V.tail.side = 12.0 * DEG * tcos(q - 0.45);
        V.tail.curlSide = 30.0 * DEG * tcos(q - 0.68);
        return V;
    }

    CatPose evalRun(double q) const {
        CatPose V = standBase();
        double r = tcos(q - 0.36);
        double g = 0.5 + 0.5 * tcos(2.0 * q - 0.74);
        static constexpr double phases[4] = {0.51, 0.43, 0.0, 0.07}; // FL, FR, BL, BR
        for (int i = 0; i < 4; ++i) {
            bool isFront = i < 2;
            double side = (i % 2 == 0) ? 1.0 : -1.0;
            StepSample P = gaitLeg(q - phases[i], RUN_STRIDE, RUN_DUTY, isFront ? 13.0 : 12.0);
            auto& EA = V.leg(i);
            EA.z = (isFront ? 22.0 : -16.0) + P.z;
            EA.y = P.y;
            EA.curl = 0.9 * P.curl;
            EA.x = side * (isFront ? 7.5 : 9.0);
        }
        V.pelvis.y = 26.0 + 4.0 * g + 4.5 * tcos(q - 0.86);
        V.chest.y = 27.0 + 4.0 * g + 4.5 * tcos(q - 0.3);
        V.pelvis.z = -16.0 - 4.5 * r;
        V.chest.z = 14.0 + 5.0 * r;
        V.head.y = 47.0 + 4.0 * g + 2.6 * tcos(q - 0.36);
        V.head.z = 27.0 + 5.0 * r;
        V.head.pitch = 7.0 * DEG - 6.0 * DEG * tcos(q - 0.42);
        V.earL.pitch = V.earR.pitch = 18.0 * DEG + 7.0 * DEG * tcos(q - 0.62);
        V.earL.splay = V.earR.splay = 6.0 * DEG;
        V.tail.lift = 20.0 * DEG + 13.0 * DEG * tcos(q - 0.16);
        V.tail.curlUp = 12.0 * DEG + 28.0 * DEG * tcos(q - 0.42);
        V.tail.side = 5.0 * DEG * tsin(q);
        V.tail.curlSide = 10.0 * DEG * tsin(q - 0.15);
        V.tail.wave = 0.1;
        V.tail.phase = -TAU * q;
        V.shadow.scale = 1.0 - 0.1 * g;
        V.shadow.alpha = 1.0 - 0.15 * g;
        return V;
    }

    CatPose evalSit(double q) const {
        CatPose V = sitBase_;
        double r = 0.5 - 0.5 * tcos(2.0 * q);
        V.chest.y += 0.9 * r;
        V.head.y += 1.3 * (0.5 - 0.5 * tcos(2.0 * q - 0.08));
        V.head.x += 0.5 * tsin(q);
        V.head.roll += 3.0 * DEG * tsin(q);
        V.tail.curlSide += 16.0 * DEG * tsin(q - 0.1);
        V.tail.side += 4.0 * DEG * tsin(q);
        V.tail.curlUp += 14.0 * DEG * bump(q, 0.55, 0.13);
        V.eyes.open = 1.0 - bump(q, 0.4, 0.035);
        double g = bump(q, 0.7, 0.025);
        V.earR.splay += 22.0 * DEG * g;
        V.earR.pitch += 12.0 * DEG * g;
        return V;
    }

    CatPose evalLoading(double q) const {
        CatPose V = sitBase_;
        double r = 0.5 - 0.5 * tcos(2.0 * q);
        V.chest.y += 0.8 * r;
        V.head.y += 1.3 * (0.5 - 0.5 * tcos(2.0 * q - 0.08));
        double g = win(q, 0.12, 0.46, 0.09);
        double C = win(q, 0.58, 0.92, 0.09);
        V.head.roll += 9.0 * DEG * g - 8.0 * DEG * C;
        V.head.x += 1.6 * g - 1.4 * C;
        V.earL.splay += 5.0 * DEG * g;
        V.earR.splay += 5.0 * DEG * C;
        V.eyes.lookX = 0.0;
        V.eyes.open = 1.0 - bump(q, 0.53, 0.03);
        V.tail.curlSide += 16.0 * DEG * tsin(q - 0.1);
        V.tail.side += 4.0 * DEG * tsin(q);
        V.spinner.alpha = 1.0;
        V.spinner.phase = frac(0.75 + 4.0 * q);
        return V;
    }

    CatPose evalSleep(double q) const {
        CatPose V = sleepBase_;
        double r = 0.5 - 0.5 * tcos(q);
        V.root.squash = 1.0 + 0.035 * r;
        V.chest.y += 1.3 * r;
        V.pelvis.y += 1.0 * r;
        V.head.y += 0.7 * (0.5 - 0.5 * tcos(q - 0.08));
        V.tail.curlSide += 5.0 * DEG * r;
        double g = bump(q, 0.72, 0.03) + 0.6 * bump(q, 0.79, 0.03);
        V.earL.splay += 14.0 * DEG * g;
        V.fx.zzz = 1.0;
        V.fx.phase = q;
        return V;
    }

    // Alternate sleeping pose: the cat sprawls out flat like a pancake,
    // forelegs stretched ahead and hind legs trailing behind. It still
    // breathes slowly and twitches a paw or ear while the Zzz marks drift up.
    CatPose evalSleepPancake(double q) const {
        CatPose V = sleepPancakeBase_;
        double r = 0.5 - 0.5 * tcos(q);
        V.root.squash = 1.0 + 0.032 * r;
        V.chest.y += 1.0 * r;
        V.pelvis.y += 0.8 * r;
        V.head.y += 0.55 * (0.5 - 0.5 * tcos(q - 0.08));
        V.tail.curlSide += 5.0 * DEG * r;
        double g = bump(q, 0.30, 0.035) + 0.6 * bump(q, 0.72, 0.035);
        V.earL.splay += 13.0 * DEG * g;
        V.earR.pitch += 9.0 * DEG * bump(q, 0.68, 0.035);
        // A lazy sleeping paw flex: one forepaw opens and closes once per loop.
        double f = bump(q, 0.52, 0.08);
        V.legFL.y += 1.6 * f;
        V.legFL.curl += 0.18 * f;
        V.legFR.y += 0.8 * bump(q, 0.58, 0.07);
        V.fx.zzz = 1.0;
        V.fx.phase = q;
        return V;
    }

    // Round "loaf" sleep: paws tucked in, tail wrapped close.
    CatPose evalSleepLoaf(double q) const {
        CatPose V = sleepLoafBase_;
        double r = 0.5 - 0.5 * tcos(q);
        V.root.squash = 1.0 + 0.040 * r;
        V.chest.y += 0.9 * r;
        V.pelvis.y += 0.7 * r;
        V.head.y += 0.5 * (0.5 - 0.5 * tcos(q - 0.08));
        V.tail.curlSide += 4.0 * DEG * r;
        double g = bump(q, 0.34, 0.035) + 0.6 * bump(q, 0.77, 0.035);
        V.earL.splay += 12.0 * DEG * g;
        V.earR.pitch += 8.0 * DEG * bump(q, 0.7, 0.035);
        V.fx.zzz = 1.0;
        V.fx.phase = q;
        return V;
    }

    // Sphinx sleep: forepaws stretched out, chin dipping gently as it dozes.
    CatPose evalSleepSphinx(double q) const {
        CatPose V = sleepSphinxBase_;
        double r = 0.5 - 0.5 * tcos(q);
        V.root.squash = 1.0 + 0.025 * r;
        V.chest.y += 0.9 * r;
        V.head.y += 0.6 * (0.5 - 0.5 * tcos(q - 0.08));
        V.head.pitch += 0.022 * r;
        V.tail.curlSide += 4.0 * DEG * r;
        double f = bump(q, 0.55, 0.07);
        V.legFL.z += 1.4 * f;
        V.legFR.z += 1.0 * bump(q, 0.61, 0.07);
        V.earL.pitch += 7.0 * DEG * bump(q, 0.36, 0.035);
        V.earR.pitch += 6.0 * DEG * bump(q, 0.75, 0.035);
        V.fx.zzz = 1.0;
        V.fx.phase = q;
        return V;
    }

    CatPose evalLieDown(double q) const {
        CatPose V = lieDownSeq_.eval(q);
        V.eyes.open *= 1.0 - bump(q, 0.33, 0.045);
        V.legBL.y += 3.5 * bump(q, 0.12, 0.07);
        V.legBR.y += 3.5 * bump(q, 0.19, 0.07);
        V.legFL.y += 3.0 * bump(q, 0.43, 0.05);
        V.legFR.y += 3.0 * bump(q, 0.5, 0.05);
        V.fx.zzz = ss(0.92, 1.0, q);
        V.fx.phase = 0.0;
        return V;
    }

    CatPose evalWake(double q) const {
        CatPose V = wakeSeq_.eval(q);
        V.fx.zzz = 1.0 - ss(0.0, 0.09, q);
        V.fx.phase = 0.0;
        V.legFL.y += 4.0 * bump(q, 0.27, 0.05) + 3.0 * bump(q, 0.4, 0.05) + 5.0 * bump(q, 0.66, 0.05);
        V.legFR.y += 4.0 * bump(q, 0.31, 0.05) + 3.0 * bump(q, 0.43, 0.05) + 5.0 * bump(q, 0.7, 0.05);
        double r = win(q, 0.44, 0.62, 0.05) * std::sin(q * 230.0);
        V.tail.curlSide += 8.0 * DEG * r;
        headShake(V, q, 0.76, 0.93, 3.5);
        V.eyes.open *= 1.0 - bump(q, 0.17, 0.03);
        return V;
    }

    CatPose evalPawSide(double q, double blend, int side) const {
        CatPose g = (side > 0)
            ? CatPose::lerp(pawLNarrow_.eval(q), pawLWide_.eval(q), blend)
            : CatPose::lerp(pawRNarrow_.eval(q), pawRWide_.eval(q), blend);
        double C = std::cos(g.root.yaw), w = std::sin(g.root.yaw);
        for (int idx : {1, 2, 3}) { // legFR, legBL, legBR
            auto& P = g.leg(idx);
            double ox = P.x, oz = P.z;
            P.x = ox * C - oz * w;
            P.z = oz * C + ox * w;
        }
        g.fx.impactL = (q < PAW_HIT) ? 0.0 : std::pow(clamp01(1.0 - (q - PAW_HIT) / 0.36), 1.4);
        if (q >= PAW_HIT) g.fx.phase = (q < 1.0) ? clamp01((q - PAW_HIT) / 0.36) : 0.0;
        return (side > 0) ? g : mirrorPose(g);
    }

    CatPose evalPawLeft(double q, double yaw) const {
        double blend = std::max(ss(-0.6, 0.6, -std::sin(yaw)), ss(-0.1, 0.6, -std::cos(yaw)));
        return evalPawSide(q, blend, 1);
    }

    CatPose evalPawRight(double q, double yaw) const {
        double blend = std::max(ss(-0.6, 0.6, std::sin(yaw)), ss(-0.1, 0.6, -std::cos(yaw)));
        return evalPawSide(q, blend, -1);
    }

    CatPose evalPawBoth(double q, double yaw) const {
        CatPose r = pawBothSeq_.eval(q);
        double g = -38.0 * DEG * std::sin(yaw) * ss(0.04, 0.24, q) * (1.0 - ss(0.28, PAW_HIT, q));
        r.root.yaw += g;
        double cs = std::cos(g), sn = std::sin(g);
        for (int idx : {2, 3}) { // legBL, legBR
            auto& w = r.leg(idx);
            double ox = w.x, oz = w.z;
            w.x = ox * cs - oz * sn;
            w.z = oz * cs + ox * sn;
        }
        r.fx.impactL = r.fx.impactR = (q < PAW_HIT) ? 0.0 : std::pow(clamp01(1.0 - (q - PAW_HIT) / 0.36), 1.4);
        if (q >= PAW_HIT) r.fx.phase = (q < 1.0) ? clamp01((q - PAW_HIT) / 0.36) : 0.0;
        return r;
    }

    CatPose evalPurr360(double q) const {
        CatPose V = purrSeq_.eval(q);
        double r = win(q, 0.07, 0.95, 0.1);
        double g = clamp01((q - 0.09) / 0.8);
        double C = 0.16;
        double w = TAU * (g < C ? g * g / (2.0 * C)
                        : g > 1.0 - C ? 1.0 - C - (1.0 - g) * (1.0 - g) / (2.0 * C)
                        : g - C * 0.5) / (1.0 - C);
        V.root.yaw = (q >= 0.89) ? TAU : w;
        double L = 6.0, P = V.root.yaw / TAU * L;
        turnSteps(V, V.root.yaw, TAU / L, 0.56, 12.0, win(q, 0.08, 0.92, 0.07));
        double EA = 0.5 - 0.5 * tcos(2.0 * P - 0.05);
        V.chest.y += 1.9 * r * EA;
        V.pelvis.y += 1.6 * r * (0.5 - 0.5 * tcos(2.0 * P - 0.12));
        V.head.y += 2.0 * r * (0.5 - 0.5 * tcos(2.0 * P - 0.16));
        V.head.roll += 7.0 * DEG * r * tsin(P - 0.1);
        V.head.yaw += 14.0 * DEG * r;
        V.chest.roll += 4.0 * DEG * r * tsin(P);
        V.pelvis.roll -= 4.0 * DEG * r * tsin(P);
        V.tail.wave += 0.1 * r;
        V.tail.phase = -TAU * 9.0 * q;
        V.tail.curlSide += 9.0 * DEG * r * std::sin(TAU * 17.0 * q) - 10.0 * DEG * r * win(q, 0.1, 0.9, 0.15);
        V.eyes.happy = ss(0.09, 0.14, q) * (1.0 - ss(0.9, 0.95, q));
        V.fx.purr = r;
        V.fx.hearts = win(q, 0.16, 0.97, 0.1);
        V.fx.phase = (q < 1.0) ? frac(q * 2.0) : 0.0;
        return V;
    }

    double spinAngle(double g) const {
        double C = clamp01((g - 0.05) / (0.4 - 0.05)) * 200.0;
        int w = std::min(199, static_cast<int>(std::floor(C)));
        return 3.0 * TAU * mix(spinTable_[w], spinTable_[w + 1], C - w) / spinTable_[200];
    }

    CatPose evalSpinFall(double q) const {
        CatPose V = spinSeq_.eval(q);
        // lV: bake root.x/root.z into body & legs
        {
            double rx = V.root.x, rz = V.root.z;
            double cs = std::cos(V.root.roll), sn = std::sin(V.root.roll);
            V.root.x = V.root.z = 0.0;
            V.pelvis.x += rx * cs; V.pelvis.y -= rx * sn; V.pelvis.z += rz;
            V.chest.x += rx * cs;  V.chest.y -= rx * sn;  V.chest.z += rz;
            V.head.x += rx * cs;   V.head.y -= rx * sn;   V.head.z += rz;
            for (int i = 0; i < 4; ++i) {
                auto& lg = V.leg(i);
                lg.x += rx * cs; lg.y -= rx * sn; lg.z += rz;
            }
        }
        double r = clamp01((q - 0.05) / (0.4 - 0.05));
        double g = spinAngle(q);
        double C = win(q, 0.07, 0.43, 0.05);
        V.root.yaw += g;
        turnSteps(V, g, TAU * 0.42, 0.5, 12.0, C);
        V.root.x += 3.5 * C * tsin(g / TAU);
        V.root.z += 3.5 * C * tcos(g / TAU);
        V.root.roll += 6.0 * DEG * C * tsin(r * 3.0);
        V.head.roll += 9.0 * DEG * C * tsin(r * 3.0 - 0.12);
        double w = win(q, 0.64, 0.85, 0.05);
        double L = (q - 0.64) / 0.115;
        V.legFL.z += 3.5 * w * tsin(L);
        V.legBL.z += 3.0 * w * tsin(L - 0.3);
        V.legFR.z += 2.0 * w * tsin(L - 0.5);
        V.legBR.y += 2.0 * w * tsin(L - 0.2);
        V.head.roll += 7.0 * DEG * w * tsin(L * 0.5);
        V.tail.curlUp += 40.0 * DEG * bump(q, 0.745, 0.05);
        V.eyes.dizzy = ss(0.12, 0.2, q) * (1.0 - ss(0.885, 0.9, q));
        headShake(V, q, 0.885, 0.985, 3.0);
        V.eyes.phase = (q < 0.92) ? 3.0 * q * TAU : 0.0;
        V.fx.stars = ss(0.52, 0.6, q) * (1.0 - ss(0.85, 0.9, q));
        V.fx.phase = (q < 0.95) ? frac(q * 3.0) : 0.0;
        return V;
    }

    CatPose evalMeowClip(double q) const {
        CatPose p = idle0_;
        scream(p, meowAt(q), 1.0, q * 1.1);
        return p;
    }

    CatPose evalRoll(double q) const {
        CatPose V = rollBase_;
        double r = TAU * q;
        V.root.pitch = r;
        double g = std::pow(0.5 + 0.5 * std::cos(r - 130.0 * DEG), 1.5);
        V.earL.pitch = V.earR.pitch = (10.0 + 85.0 * g) * DEG;
        V.root.y = 2.0 * g;
        V.shadow.scale = 1.0 - 0.06 * g;
        return V;
    }

    std::array<ClipMeta, static_cast<size_t>(ClipId::Count)> metas_{};
    CatPose yq_, idle0_, sitBase_, sleepBase_, sleep0_, sleepPancakeBase_, sleepLoafBase_, sleepSphinxBase_, rollBase_;
    ClipSeq lieDownSeq_, wakeSeq_, pawLWide_, pawLNarrow_, pawRWide_, pawRNarrow_, pawBothSeq_, purrSeq_, spinSeq_;
    std::array<double, 201> spinTable_{};
};

} // namespace cat
