#pragma once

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
#include <objbase.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cwctype>
#include <iterator>
#include <string>

namespace musicnod {

// MinGW's audio headers declare these interfaces but its uuid library does not
// export their GUIDs.  Keep the standard Windows values locally instead.
static const GUID kCLSID_MMDeviceEnumerator =
    {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
static const GUID kIID_IMMDeviceEnumerator =
    {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
static const GUID kIID_IAudioClient =
    {0x1cb9ad4c, 0xdbfa, 0x4c32, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}};
static const GUID kIID_IAudioCaptureClient =
    {0xc8adbd64, 0xe71e, 0x48a0, {0xa4, 0xde, 0x18, 0x5c, 0x39, 0x5c, 0xd3, 0x17}};
static const GUID kIID_IAudioSessionManager2 =
    {0x77aa99a0, 0x1bd6, 0x484f, {0x8b, 0xc7, 0x2c, 0x65, 0x4c, 0x9a, 0x9b, 0x6f}};
static const GUID kIID_IAudioSessionControl2 =
    {0xbfb7ff88, 0x7239, 0x4fc9, {0x8f, 0xa2, 0x07, 0xc9, 0x50, 0xbe, 0x9c, 0x6d}};

// ---------------------------------------------------------------------------
// BeatTracker
//
// Takes short analysis blocks (RMS of the low-passed "bass" band and of the
// full-band mono mix) and turns them into short head-nod impulses.  It works
// relative to a slowly moving loudness baseline, so it adapts to quiet and
// loud tracks without a fixed volume threshold.  No heap, no COM: this part
// is deterministic and covered by --self-test.
// ---------------------------------------------------------------------------
class BeatTracker {
public:
    static constexpr double kNodDurationMs = 330.0;

    void reset() {
        initialized_ = false;
        bassSlow_ = fullSlow_ = 0.0;
        bassPrev_ = fullPrev_ = 0.0;
        bassFast_ = fullFast_ = 0.0;
        lastMs_ = -1.0;
        lastBeatMs_ = -1e9;
        pulseStartMs_ = -1e9;
        pulseStrength_ = 0.0;
        beats_ = 0;
    }

    unsigned beats() const { return beats_; }

    bool feed(double nowMs, double bassRms, double fullRms) {
        if (!(nowMs >= 0.0)) return false;
        if (!(bassRms >= 0.0)) bassRms = 0.0;
        if (!(fullRms >= 0.0)) fullRms = 0.0;
        if (!initialized_) {
            bassSlow_ = bassPrev_ = bassFast_ = bassRms;
            fullSlow_ = fullPrev_ = fullFast_ = fullRms;
            lastMs_ = nowMs;
            initialized_ = true;
            return false;
        }
        double dt = std::clamp((nowMs - lastMs_) / 1000.0, 0.004, 0.20);
        lastMs_ = nowMs;

        // Old baseline is used for this block's comparison, then updated
        // slowly.  Fast followers are used for the "sound just jumped" part.
        double oldBassSlow = bassSlow_;
        double oldFullSlow = fullSlow_;
        double aSlow = 1.0 - std::exp(-dt / 0.85);
        double aFast = 1.0 - std::exp(-dt / 0.075);
        bassSlow_ += (bassRms - bassSlow_) * aSlow;
        fullSlow_ += (fullRms - fullSlow_) * aSlow;
        bassFast_ += (bassRms - bassFast_) * aFast;
        fullFast_ += (fullRms - fullFast_) * aFast;

        // A kick drum raises bass-band RMS sharply.  Snare/strum-heavy
        // tracks usually raise the broadband RMS instead.  Requiring both a
        // baseline exceedance and an edge over the previous block rejects
        // steady loud passages and silence bed noise.
        double bassGate = oldBassSlow * 1.30 + 0.006;
        double fullGate = oldFullSlow * 1.20 + 0.008;
        bool bassOnset = bassRms > bassGate && bassRms > bassPrev_ * 1.10 + 0.0015;
        bool fullOnset = fullRms > fullGate && fullRms > fullPrev_ * 1.08 + 0.0015;
        bool candidate = bassOnset || fullOnset;

        bassPrev_ = bassRms;
        fullPrev_ = fullRms;

        bool hit = false;
        if (candidate && nowMs - lastBeatMs_ >= 210.0) {
            double bScore = (bassRms - oldBassSlow) / std::max(0.045, oldBassSlow);
            double fScore = (fullRms - oldFullSlow) / std::max(0.045, oldFullSlow);
            double score = std::max(bScore, fScore);
            pulseStrength_ = std::clamp(0.58 + 0.42 * score, 0.58, 1.0);
            pulseStartMs_ = nowMs;
            lastBeatMs_ = nowMs;
            ++beats_;
            hit = true;
        }
        return hit;
    }

    // 0 = still, 1 = deepest point of the nod.  A single beat makes a short
    // down-and-up pulse; the energetic "down" part lands well before the top.
    double amount(double nowMs) const {
        double age = nowMs - pulseStartMs_;
        if (!(age >= 0.0) || age >= kNodDurationMs) return 0.0;
        double p = age / kNodDurationMs;
        double env = std::sin(3.14159265358979323846 * p);
        // Slightly skew the curve for a quick, readable nod and a softer rise.
        env *= env;
        return pulseStrength_ * std::clamp(env, 0.0, 1.0);
    }

    double lastBeatMs() const { return lastBeatMs_; }
    double pulseStrength() const { return pulseStrength_; }

private:
    bool initialized_ = false;
    double bassSlow_ = 0.0, fullSlow_ = 0.0;
    double bassPrev_ = 0.0, fullPrev_ = 0.0;
    double bassFast_ = 0.0, fullFast_ = 0.0;
    double lastMs_ = -1.0;
    double lastBeatMs_ = -1e9;
    double pulseStartMs_ = -1e9;
    double pulseStrength_ = 0.0;
    unsigned beats_ = 0;
};

// ---------------------------------------------------------------------------
// MusicNod
//
// Reads the Windows render-loopback stream while a whitelisted *music player*
// owns an active playback session.  Browsers, video players and any other
// audio app are deliberately not in the whitelist.  The captured samples are
// reduced to bass/full-band RMS before BeatTracker sees them.
// ---------------------------------------------------------------------------
class MusicNod {
public:
    MusicNod() = default;
    MusicNod(const MusicNod&) = delete;
    MusicNod& operator=(const MusicNod&) = delete;
    ~MusicNod() { shutdown(); }

    bool enabled() const { return enabled_; }

    void setEnabled(bool on) {
        if (on == enabled_) return;
        enabled_ = on;
        resetRuntime();
        if (!on) releaseEnumerator();
    }

    // Release the audio stream but remember the user's on/off choice.  Called
    // while the cat is hidden or the whole pointer is paused.
    void suspend() {
        resetRuntime();
        releaseEnumerator();
    }

    void shutdown() {
        enabled_ = false;
        resetRuntime();
        releaseEnumerator();
    }

    // Call once per rendered frame while enabled and the cat is visible.
    void update(double nowMs) {
        if (!enabled_) {
            nodAmount_ = 0.0;
            return;
        }
        if (!enumerator_) ensureEnumerator();
        if (nowMs >= nextScanMs_) {
            scanSessions(nowMs);
            nextScanMs_ = nowMs + (musicActive_ && !capture_ ? 900.0 : 320.0);
        }
        if (musicActive_ && capture_) drainCapture(nowMs);
        nodAmount_ = tracker_.amount(nowMs);
    }

    double nodAmount() const { return nodAmount_; }
    bool musicActive() const { return musicActive_ && capture_ != nullptr; }
    bool isReacting() const { return enabled_ && (musicActive() || nodAmount_ > 0.001); }
    unsigned beatsDetected() const { return tracker_.beats(); }

    // The ONLY source filter for the nod feature: executable names of known
    // music players (and their helper processes).  Video players, browsers,
    // games and recording apps are not listed.  Matches only the basename so
    // a folder called "Music" never makes an arbitrary app eligible.
    static bool isMusicExecutablePath(const std::wstring& path) {
        size_t slash = path.find_last_of(L"\\/");
        std::wstring name = (slash == std::wstring::npos) ? path : path.substr(slash + 1);
        for (wchar_t& ch : name) ch = static_cast<wchar_t>(std::towlower(ch));
        if (name.empty()) return false;

        // These are music-player families whose process name may not contain
        // "music".  "music"/"音乐" covers QQ音乐, 网易云音乐 (cloudmusic),
        // 酷我 (kwmusic), 酷狗 (kgmusic), Apple Music, YouTube Music, ...
        static const wchar_t* const kPlayers[] = {
            L"music", L"音乐",
            L"kugou", L"kgmusic", L"kuwo",
            L"spotify",
            L"foobar2000", L"aimp", L"winamp",
            L"mediamonkey", L"dopamine", L"tidal", L"deezer",
            L"itunes", L"ttplayer", L"listen1",
            L"audacious", L"clementine", L"strawberry.exe", L"deadbeef",
            L"roon.exe", L"moosync", L"netease"
        };
        for (const wchar_t* needle : kPlayers) {
            if (name.find(needle) != std::wstring::npos) return true;
        }
        return false;
    }

private:
    static void safeRelease(IUnknown*& p) {
        if (p) {
            p->Release();
            p = nullptr;
        }
    }

    static bool isMusicProcess(DWORD pid) {
        if (pid == 0) return false;
        HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!proc) return false;
        wchar_t exe[MAX_PATH * 4]{};
        DWORD n = static_cast<DWORD>(std::size(exe));
        bool music = false;
        if (QueryFullProcessImageNameW(proc, 0, exe, &n)) {
            music = isMusicExecutablePath(std::wstring(exe, n));
        }
        CloseHandle(proc);
        return music;
    }

    bool ensureEnumerator() {
        if (enumerator_) return true;
        IMMDeviceEnumerator* en = nullptr;
        HRESULT hr = CoCreateInstance(kCLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL,
                                      kIID_IMMDeviceEnumerator,
                                      reinterpret_cast<void**>(&en));
        if (FAILED(hr) || !en) return false;
        enumerator_ = en;
        return true;
    }

    void releaseEnumerator() {
        if (enumerator_) {
            enumerator_->Release();
            enumerator_ = nullptr;
        }
    }

    void resetRuntime() {
        stopCapture();
        musicActive_ = false;
        nextScanMs_ = 0.0;
        nodAmount_ = 0.0;
        tracker_.reset();
    }

    void stopCapture() {
        if (client_) client_->Stop();
        if (capture_) { capture_->Release(); capture_ = nullptr; }
        if (client_) { client_->Release(); client_ = nullptr; }
        channels_ = 0;
        rate_ = 0;
        float32_ = false;
        low1_ = low2_ = 0.0;
        analysisFrames_ = 0;
        analysisBassSq_ = 0.0;
        analysisFullSq_ = 0.0;
    }

    void scanSessions(double nowMs);
    bool startCapture();
    bool drainCapture(double nowMs);

    bool enabled_ = false;
    IMMDeviceEnumerator* enumerator_ = nullptr;
    IAudioClient* client_ = nullptr;
    IAudioCaptureClient* capture_ = nullptr;
    bool musicActive_ = false;
    bool float32_ = false;
    int channels_ = 0;
    int rate_ = 0;
    double nextScanMs_ = 0.0;
    double nodAmount_ = 0.0;
    double low1_ = 0.0, low2_ = 0.0;
    std::uint64_t analysisFrames_ = 0;
    double analysisBassSq_ = 0.0;
    double analysisFullSq_ = 0.0;
    BeatTracker tracker_;
};

inline void MusicNod::scanSessions(double nowMs) {
    (void)nowMs;
    bool active = false;
    IMMDevice* device = nullptr;
    if (enumerator_) {
        enumerator_->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    }
    if (device) {
        IAudioSessionManager2* manager = nullptr;
        HRESULT hr = device->Activate(kIID_IAudioSessionManager2, CLSCTX_ALL, nullptr,
                                      reinterpret_cast<void**>(&manager));
        if (SUCCEEDED(hr) && manager) {
            IAudioSessionEnumerator* sessions = nullptr;
            hr = manager->GetSessionEnumerator(&sessions);
            if (SUCCEEDED(hr) && sessions) {
                int count = 0;
                if (SUCCEEDED(sessions->GetCount(&count))) {
                    for (int i = 0; i < count; ++i) {
                        IAudioSessionControl* control = nullptr;
                        if (FAILED(sessions->GetSession(i, &control)) || !control) continue;
                        AudioSessionState state = AudioSessionStateInactive;
                        control->GetState(&state);
                        if (state == AudioSessionStateActive) {
                            IAudioSessionControl2* control2 = nullptr;
                            if (SUCCEEDED(control->QueryInterface(kIID_IAudioSessionControl2,
                                                                  reinterpret_cast<void**>(&control2))) &&
                                control2) {
                                DWORD pid = 0;
                                if (SUCCEEDED(control2->GetProcessId(&pid)) && isMusicProcess(pid)) {
                                    active = true;
                                }
                                control2->Release();
                            }
                        }
                        control->Release();
                        if (active) break;
                    }
                }
                sessions->Release();
            }
            manager->Release();
        }
        device->Release();
    }

    musicActive_ = active;
    if (musicActive_) {
        if (!capture_) {
            if (!startCapture()) musicActive_ = false;
        }
    } else if (capture_) {
        stopCapture();
        tracker_.reset();
    }
}

inline bool MusicNod::startCapture() {
    if (!enumerator_) return false;
    IMMDevice* device = nullptr;
    if (FAILED(enumerator_->GetDefaultAudioEndpoint(eRender, eConsole, &device)) || !device) return false;
    IAudioClient* client = nullptr;
    HRESULT hr = device->Activate(kIID_IAudioClient, CLSCTX_ALL, nullptr,
                                  reinterpret_cast<void**>(&client));
    device->Release();
    if (FAILED(hr) || !client) return false;

    WAVEFORMATEX* fmt = nullptr;
    hr = client->GetMixFormat(&fmt);
    if (FAILED(hr) || !fmt) {
        client->Release();
        return false;
    }
    int channels = fmt->nChannels;
    int rate = fmt->nSamplesPerSec;
    bool float32 = false;
    if (fmt->wBitsPerSample == 32) {
        if (fmt->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
            float32 = true;
        } else if (fmt->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
            auto* ext = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(fmt);
            float32 = ext->SubFormat.Data1 == WAVE_FORMAT_IEEE_FLOAT;
        }
    }
    bool pcm16 = !float32 && fmt->wBitsPerSample == 16 &&
                 (fmt->wFormatTag == WAVE_FORMAT_PCM ||
                  fmt->wFormatTag == WAVE_FORMAT_EXTENSIBLE);
    if (channels <= 0 || channels > 32 || rate < 8000 || (!float32 && !pcm16)) {
        CoTaskMemFree(fmt);
        client->Release();
        return false;
    }

    const REFERENCE_TIME bufferDuration = 1000000; // 100 ms, drained every rendered frame
    hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK,
                            bufferDuration, 0, fmt, nullptr);
    CoTaskMemFree(fmt);
    if (FAILED(hr)) {
        client->Release();
        return false;
    }

    IAudioCaptureClient* cap = nullptr;
    hr = client->GetService(kIID_IAudioCaptureClient, reinterpret_cast<void**>(&cap));
    if (FAILED(hr) || !cap) {
        client->Release();
        return false;
    }
    hr = client->Start();
    if (FAILED(hr)) {
        cap->Release();
        client->Release();
        return false;
    }

    client_ = client;
    capture_ = cap;
    channels_ = channels;
    rate_ = rate;
    float32_ = float32;
    low1_ = low2_ = 0.0;
    analysisFrames_ = 0;
    analysisBassSq_ = 0.0;
    analysisFullSq_ = 0.0;
    tracker_.reset();
    nodAmount_ = 0.0;
    return true;
}

inline bool MusicNod::drainCapture(double nowMs) {
    if (!capture_) return false;
    // Two cascaded one-pole sections around 140 Hz: gentle, cheap bass
    // extraction that still keeps kick-drum attacks quick enough to follow.
    const double a = 1.0 - std::exp(-2.0 * 3.14159265358979323846 * 140.0 /
                                     static_cast<double>(std::max(1, rate_)));
    const int channels = std::max(1, channels_);
    for (int guard = 0; guard < 128; ++guard) {
        UINT32 packetFrames = 0;
        HRESULT hr = capture_->GetNextPacketSize(&packetFrames);
        if (FAILED(hr)) {
            stopCapture();
            musicActive_ = false;
            nextScanMs_ = nowMs + 400.0;
            return false;
        }
        if (packetFrames == 0) break;

        BYTE* data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        hr = capture_->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
        if (hr == AUDCLNT_S_BUFFER_EMPTY) break;
        if (FAILED(hr)) {
            stopCapture();
            musicActive_ = false;
            nextScanMs_ = nowMs + 400.0;
            return false;
        }
        if (frames > 0) {
            analysisFrames_ += frames;
            if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && data) {
                for (UINT32 f = 0; f < frames; ++f) {
                    double mono = 0.0;
                    if (float32_) {
                        const float* s = reinterpret_cast<const float*>(data + static_cast<size_t>(f) * channels * sizeof(float));
                        for (int c = 0; c < channels; ++c) mono += static_cast<double>(s[c]);
                    } else {
                        const std::int16_t* s = reinterpret_cast<const std::int16_t*>(data + static_cast<size_t>(f) * channels * sizeof(std::int16_t));
                        for (int c = 0; c < channels; ++c) mono += static_cast<double>(s[c]) / 32768.0;
                    }
                    mono /= channels;
                    if (!(mono >= -1.0)) mono = 0.0; // discard NaN from a broken endpoint
                    else if (mono > 1.0) mono = 1.0;
                    else if (mono < -1.0) mono = -1.0;
                    low1_ += (mono - low1_) * a;
                    low2_ += (low1_ - low2_) * a;
                    analysisBassSq_ += low2_ * low2_;
                    analysisFullSq_ += mono * mono;
                }
            }
        }
        capture_->ReleaseBuffer(frames);
    }

    if (analysisFrames_ > 0) {
        double inv = 1.0 / static_cast<double>(analysisFrames_);
        double bassRms = std::sqrt(std::max(0.0, analysisBassSq_ * inv));
        double fullRms = std::sqrt(std::max(0.0, analysisFullSq_ * inv));
        tracker_.feed(nowMs, bassRms, fullRms);
        analysisFrames_ = 0;
        analysisBassSq_ = 0.0;
        analysisFullSq_ = 0.0;
    }
    return true;
}

} // namespace musicnod
