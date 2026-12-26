// Sounds that do not come from the game: built-in tones, and the player's own files.
#include "audio/audio.h"
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <filesystem>
#include <fstream>

const std::vector<std::pair<const char*, const char*>>& toneNames() {
    static const std::vector<std::pair<const char*, const char*>> n = {
        {"click", "Click"},
        {"tick", "Tick"},
        {"pop", "Pop"},
        {"blip", "Blip"},
        {"ding", "Ding"},
        {"bell", "Bell"},
        {"glass", "Glass"},
        {"wood", "Wood"},
        {"snap", "Snap"},
        {"kick", "Kick"},
        {"coin", "Coin"},
        {"drop", "Water drop"},
        {"zap", "Zap"},
        {"chord", "Chord"}
    };
    return n;
}

bool makeTone(const std::string& n, Pcm& o) {
    constexpr int R = 48000;
    o = {};
    o.rate = R;
    o.channels = 1;
    u32 seed = 12345;
    auto noise = [&] { seed = seed * 1664525u + 1013904223u; return float(seed >> 16) / 32767.5f - 1; };
    // half a millisecond of attack: instant, without a pop
    auto make = [&](double ms, auto f) {
        const int c = int(R * ms / 1000);
        o.data.resize(size_t(c));
        for (int i = 0; i < c; i++) {
            const double t = double(i) / R;
            o.data[size_t(i)] = float(f(t)) * std::min(1.0f, float(i) / 24) * std::min(1.0f, float(c - i) / 240);
        }
        float peak = 0;
        for (float v : o.data) peak = std::max(peak, std::fabs(v));
        if (peak > 0) for (float& v : o.data) v *= 0.8f / peak;
        return true;
    };
    auto S = [](double f, double t) { return std::sin(6.283185307 * f * t); };
    auto D = [](double t, double k) { return std::exp(-t * k); };
    // of the menu: hardly there, and none of them has a note
    if (n == "ui_tick") return make(16, [&](double t) { return 0.7 * S(1750, t) * D(t, 430) + 0.10 * double(noise()) * D(t, 900); });
    if (n == "ui_press")
        return make(80, [&](double t) { return 0.9 * S(150 + 170 * D(t, 90), t) * D(t, 58) + 0.22 * S(2300, t) * D(t, 420) + 0.12 * double(noise()) * D(t, 600); });
    if (n == "ui_go")   // the lightning gun wakes up
        return make(420, [&](double t) {
            const double buzz = S(100, t) > 0.35 ? 1.0 : 0.25;
            return 0.9 * S(120 + 200 * D(t, 60), t) * D(t, 30) + 0.42 * double(noise()) * buzz * D(t, 11) * (1 - D(t, 60)) + 0.25 * S(200, t) * buzz * D(t, 9);
        });
    if (n == "ui_back") return make(70, [&](double t) { return 0.9 * S(105 + 60 * D(t, 60), t) * D(t, 62) + 0.10 * double(noise()) * D(t, 500); });
    if (n == "click")
        return make(28, [&](double t) { return (0.7 * S(2600, t) + 0.35 * double(noise())) * D(t, 210); });
    if (n == "tick") return make(22, [&](double t) { return 0.75 * S(4200, t) * D(t, 260); });
    if (n == "pop") return make(70, [&](double t) { return 0.9 * S(420 + 900 * D(t, 60), t) * D(t, 55); });
    if (n == "blip") return make(55, [&](double t) { return 0.55 * (S(1320, t) > 0 ? 0.6 : -0.6) * D(t, 45); });
    if (n == "ding") return make(220, [&](double t) { return (0.6 * S(1760, t) + 0.25 * S(3520, t)) * D(t, 22); });
    if (n == "bell")
        return make(420, [&](double t) {
            return 0.42 * (S(988, t) * D(t, 9) + 0.6 * S(988 * 2.76, t) * D(t, 16) + 0.35 * S(988 * 5.4, t) * D(t, 30));
        });
    if (n == "glass")
        return make(260, [&](double t) {
            return 0.4 * (S(2793, t) * D(t, 20) + 0.7 * S(4186.5, t) * D(t, 28) + 0.5 * S(6620, t) * D(t, 45));
        });
    if (n == "wood") return make(60, [&](double t) { return 0.8 * (S(820, t) + 0.5 * S(1930, t)) * D(t, 95); });
    if (n == "snap")
        return make(60, [&](double t) { return 0.7 * double(noise()) * D(t, 95) + 0.5 * S(240, t) * D(t, 80); });
    if (n == "kick")
        return make(130, [&](double t) { return 0.95 * S(62 + 45 * D(t, 40), t + 0.012 * (1 - D(t, 50))) * D(t, 26); });
    if (n == "coin")
        return make(260, [&](double t) {
            const double f = t < 0.06 ? 988 : 1319;
            return 0.4 * (S(f, t) > 0 ? 0.8 : -0.8) * (t < 0.06 ? 1 : D(t - 0.06, 16));
        });
    if (n == "drop")
        return make(120, [&](double t) { return 0.8 * S(700 + 1500 * std::min(t * 9, 1.0), t) * D(t, 34); });
    if (n == "zap")
        return make(110, [&](double t) {
            return 0.5 * (S(1900 * D(t, 14) + 180, t) + 0.35 * double(noise())) * D(t, 28);
        });
    if (n == "chord")
        return make(520, [&](double t) {
            return 0.27 * (S(523.25, t) + S(659.25, t) + S(783.99, t) + 0.7 * S(1046.5, t)) * D(t, 7);
        });
    return false;
}

static bool wideWav(const Bytes& f, Pcm& o) {   // 24 and 32 bit files, as editors export them
    if (f.size() < 44 || memcmp(&f[0], "RIFF", 4) || memcmp(&f[8], "WAVE", 4)) return false;
    int fmt = 0, bits = 0;
    size_t p = 12;
    while (p + 8 <= f.size()) {
        u32 n;
        memcpy(&n, &f[p + 4], 4);
        const size_t b = p + 8, len = std::min(size_t(n), f.size() - b);
        if (!memcmp(&f[p], "fmt ", 4) && len >= 16) {
            u16 a, c, w;
            u32 r;
            memcpy(&a, &f[b], 2);
            memcpy(&c, &f[b + 2], 2);
            memcpy(&r, &f[b + 4], 4);
            memcpy(&w, &f[b + 14], 2);
            if (a == 0xfffe && len >= 26) memcpy(&a, &f[b + 24], 2);
            fmt = a;
            o.channels = c;
            o.rate = int(r);
            bits = w;
        } else if (!memcmp(&f[p], "data", 4)) {
            if (o.channels < 1 || o.channels > 8 || o.rate < 4000
                || !((fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && bits == 32)))
                return false;
            const size_t st = size_t(bits / 8), c = len / st;
            o.data.resize(c);
            for (size_t i = 0; i < c; i++) {
                const u8* s = &f[b + i * st];
                if (fmt == 3)
                    memcpy(&o.data[i], s, 4);
                else if (bits == 16) {
                    i16 v;
                    memcpy(&v, s, 2);
                    o.data[i] = float(v) / 32768;
                } else if (bits == 24)
                    o.data[i] = float(i32(u32(s[0]) << 8 | u32(s[1]) << 16 | u32(s[2]) << 24)) / 2147483648.0f;
                else {
                    i32 v;
                    memcpy(&v, s, 4);
                    o.data[i] = float(double(v) / 2147483648.0);
                }
            }
            return c > 0;
        }
        p = b + n + (n & 1);
    }
    return false;
}

// Everything else goes through Windows' own decoders. They are loaded on demand, so editions without them still start.
static bool windowsDecode(const std::string& path, Pcm& o) {
    HMODULE plat = LoadLibraryA("mfplat.dll"), rw = LoadLibraryA("mfreadwrite.dll");
    if (!plat || !rw) return false;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    auto start = reinterpret_cast<HRESULT(WINAPI*)(ULONG,
        DWORD)>(reinterpret_cast<void*>(GetProcAddress(plat, "MFStartup")));
    auto type = reinterpret_cast<HRESULT(WINAPI*)(IMFMediaType**)>(
        reinterpret_cast<void*>(GetProcAddress(plat, "MFCreateMediaType")));
    auto open = reinterpret_cast<HRESULT(WINAPI*)(LPCWSTR, IMFAttributes*,
        IMFSourceReader**)>(reinterpret_cast<void*>(GetProcAddress(rw, "MFCreateSourceReaderFromURL")));
    if (!start || !type || !open || FAILED(start(MF_VERSION, MFSTARTUP_LITE))) return false;
    IMFSourceReader* r = nullptr;
    IMFMediaType *want = nullptr, *got = nullptr;
    const DWORD first = DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
    bool ok = false;
    if (SUCCEEDED(open(std::filesystem::path(path).c_str(), nullptr, &r)) && SUCCEEDED(type(&want))) {
        want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
        UINT32 ch = 0, rate = 0;
        if (SUCCEEDED(r->SetCurrentMediaType(first, nullptr, want)) && SUCCEEDED(r->GetCurrentMediaType(first, &got))
            && SUCCEEDED(got->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch))
            && SUCCEEDED(got->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate))) {
            o.channels = int(ch);
            o.rate = int(rate);
            ok = true;
            while (o.data.size() < size_t(rate) * ch * 6) {
                DWORD fl = 0;
                IMFSample* s = nullptr;
                if (FAILED(r->ReadSample(first, 0, nullptr, &fl, nullptr, &s)) || (fl & MF_SOURCE_READERF_ENDOFSTREAM)) {
                    if (s) s->Release();
                    break;
                }
                if (!s) continue;
                IMFMediaBuffer* b = nullptr;
                if (SUCCEEDED(s->ConvertToContiguousBuffer(&b))) {
                    BYTE* d;
                    DWORD n;
                    if (SUCCEEDED(b->Lock(&d, nullptr, &n))) {
                        const size_t at = o.data.size();
                        o.data.resize(at + n / 4);
                        memcpy(&o.data[at], d, n / 4 * 4);
                        b->Unlock();
                    }
                    b->Release();
                }
                s->Release();
            }
        }
    }
    if (got) got->Release();
    if (want) want->Release();
    if (r) r->Release();
    return ok && !o.data.empty();
}

bool decodeAnyFile(const std::string& path, Pcm& o) {
    o = {};
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec || size > 40u << 20) return false;
    Bytes b(size);
    {
        std::ifstream f(path, std::ios::binary);
        if (!f.read(reinterpret_cast<char*>(b.data()), std::streamsize(size))) return false;
    }
    if (!((b.size() > 4 && !memcmp(b.data(), "OggS", 4) && decodeVorbis(b, o)) || decodeWav(b, o) || wideWav(b, o))) {
        o = {};
        if (!windowsDecode(path, o)) return false;
    }
    // A hit sound has to be heard at once: cut leading silence (mp3 adds up to 50 ms), keep three seconds, avoid
    // clipping.
    const size_t ch = size_t(o.channels);
    size_t from = 0;
    const size_t n = o.data.size() / ch;
    auto loud = [&](size_t i) {
        float m = 0;
        for (size_t c = 0; c < ch; c++) m = std::max(m, std::fabs(o.data[i * ch + c]));
        return m;
    };
    while (from < n && loud(from) < 0.004f) from++;
    if (from >= n) return false;
    const size_t to = std::min(n, from + size_t(o.rate) * 3);
    std::vector<float> d(o.data.begin() + long(from * ch), o.data.begin() + long(to * ch));
    float peak = 0;
    for (float v : d) peak = std::max(peak, std::fabs(v));
    if (peak > 1) for (float& v : d) v /= peak;
    if (to < n) for (size_t i = 0; i < 2400 && i < d.size(); i++) d[d.size() - 1 - i] *= float(i) / 2400;
    o.data = std::move(d);
    o.exact = false;
    return true;
}
