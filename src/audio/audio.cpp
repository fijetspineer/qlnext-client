#include "audio/audio.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <functiondiscoverykeys_devpkey.h>
#include <condition_variable>
#include <deque>

// Tells when another device becomes the default.
struct DeviceWatch : IMMNotificationClient {
    std::atomic<bool> changed{false};
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** o) override {
        if (id != __uuidof(IUnknown) && id != __uuidof(IMMNotificationClient)) { *o = nullptr; return E_NOINTERFACE; }
        *o = this;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow f, ERole r, LPCWSTR) override {
        if (f == eRender && r == eConsole) changed = true;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
};

bool decodeWav(const Bytes& f, Pcm& o) {
    if (f.size() < 44 || memcmp(&f[0], "RIFF", 4) || memcmp(&f[8], "WAVE", 4)) return false;
    int fmt = 0, bits = 0;
    size_t p = 12;
    while (p + 8 <= f.size()) {
        u32 n;
        memcpy(&n, &f[p + 4], 4);
        size_t b = p + 8;
        size_t len = std::min(size_t(n), f.size() - b);
        if (!memcmp(&f[p], "fmt ", 4) && len >= 16) {
            u16 a, c, w;
            u32 r;
            memcpy(&a, &f[b], 2);
            memcpy(&c, &f[b + 2], 2);
            memcpy(&r, &f[b + 4], 4);
            memcpy(&w, &f[b + 14], 2);
            fmt = a;
            o.channels = c;
            o.rate = int(r);
            bits = w;
        } else if (!memcmp(&f[p], "data", 4)) {
            if (fmt != 1 || (o.channels != 1 && o.channels != 2) || (bits != 8 && bits != 16) || o.rate < 1000) return false;
            size_t c = len / size_t(bits / 8);
            o.data.resize(c);
            for (size_t i = 0; i < c; i++)
                if (bits == 8)
                    o.data[i] = float(int(f[b + i]) - 128) / 128;
                else {
                    i16 s;
                    memcpy(&s, &f[b + i * 2], 2);
                    o.data[i] = float(s) / 32768;
                }
            return c > 0;
        }
        p = b + n + (n & 1);
    }
    return false;
}

struct Audio::Impl {
    struct Sample { std::vector<float> l, r; };
    static constexpr size_t kMaxSamples = 4096;
    struct Voice {
        int sound = -1;
        double pos = 0;
        Vec3 at;
        int ent = -1, chan = 0, group = 0;
        float pitch = 1, vol = 1, gl = 0, gr = 0;
        bool local = false, loop = false, alive = false;
        i64 born = 0, seenNs = 0;
        u32 seen = 0;
        // headphones: what was played last (for the later ear and the outer ear's echoes) and each ear's filter
        std::array<float, 128> past{};
        u32 at0 = 0;
        struct Ear { float delay = 0, bright = 1, x = 0, y = 0; } ear[2];
        float dull = 0, dullY = 0, echo[5] = {};
        bool placed = false;
    };
    struct Cmd {
        enum Kind : u8 { Play, PlayLocal, Loop, Move, StopAll } kind = Play;
        int sound = -1, ent = -1, chan = 0, group = 0;
        Vec3 pos{};
        float vol = 1, pitch = 1;
        i64 now = 0;
        u32 frameNo = 0;
    };
    struct Listener {
        Vec3 ear{};
        Axis ax{};
        int self = -1;
        u32 frameNo = 0;
        float volume = 0.5f;
        float groups[SND_GROUPS] = {1, 1, 1, 1, 1, 1, 1, 1, 1};
        bool headphones = false;
    };
    // Where a sound is, in the terms an ear knows.
    struct Place { float gain = 0, delay[2] = {}, bright[2] = {1, 1}, dull = 0, echo[5] = {}; };
    const Vfs* fs = nullptr;
    std::array<std::unique_ptr<Sample>, kMaxSamples> samples;
    int sampleCount = 0;
    std::unordered_map<std::string, int> index;
    std::mutex loadM;   // guards index & samples allocation; NEVER locked by mix()
    std::array<Voice, 128> v;   // owned exclusively by mix() thread
    std::mutex cmdM;   // held by mix() only for ~200ns to swap pendingCmds & copy listener
    Listener staged;
    std::vector<Cmd> pendingCmds, localCmds;
    // Render-thread-only coalescing caches to avoid spamming cmdM at 7,000+ FPS.
    struct MoveStamp { Vec3 pos{}; i64 at = 0; };
    std::array<MoveStamp, 1024> moveCache{};
    struct LoopStamp { int ent = -1, sound = -1; Vec3 pos{}; float vol = 0; i64 at = 0; };
    std::array<LoopStamp, 32> loopCache{};
    i64 lastFramePush = 0;
    u32 renderFrameNo = 0;
    Vec3 ear;
    Axis ax;
    int self = -1;
    u32 frameNo = 0;
    float volume = 0.5f, groups[SND_GROUPS] = {1, 1, 1, 1, 1, 1, 1, 1, 1};
    bool headphones = false, offline = false;
    // The held tone. The game thread writes `asked` under cmdM, the mixer keeps its own copy.
    struct Held { i64 until = 0; float hz = 520, vol = 0; bool bright = false; } asked, held;
    float heldGain = 0, heldHz = 520, heldVol = 0;
    double heldPhase = 0;
    std::atomic<i64> rendered{0};   // without a device this is the clock
    // The repeated sound, handed over in the same way. A beep makes room for the next one, or they would pile up and get louder.
    struct Beat { i64 until = 0; int sound = -1; float vol = 0, pitch = 1; double every = 50; } askedBeat, beat;
    struct Blip { int sound = -1; double pos = 0; float vol = 0, pitch = 1, gain = 0; } blip[2];
    int blipNow = 0;
    double beatNext = 0;   // in samples, 0: with the next hit
    i64 clock() const { return offline ? rendered * 1000000000LL / std::max(int(rate), 1) : nowNs(); }

    void mixHeld(float* out, UINT32 n) {
        const i64 now = clock();
        if (heldGain <= 0 && now >= held.until) return;
        const double step = 1e9 / double(rate);
        const float up = 1 / (0.0012f * float(rate)), down = 1 / (0.005f * float(rate));   // no clicks at either end
        for (UINT32 i = 0; i < n; i++) {
            const bool on = double(now) + i * step < double(held.until);
            if (on && heldGain <= 0) { heldPhase = 0; heldHz = held.hz; heldVol = held.vol; }
            heldGain = std::clamp(heldGain + (on ? up : -down), 0.0f, 1.0f);
            if (heldGain <= 0) continue;
            heldHz += (held.hz - heldHz) * 0.0012f;   // glides, so a rising streak does not click
            heldVol += (held.vol - heldVol) * 0.0012f;
            heldPhase += double(heldHz) / double(rate);
            heldPhase -= std::floor(heldPhase);
            const float a = float(heldPhase) * 6.2831853f;
            const float s = held.bright ? (std::sin(a) + 0.5f * std::sin(2 * a) + 0.34f * std::sin(3 * a) + 0.2f * std::sin(4 * a)) * 0.15f
                : (std::sin(a) + 0.16f * std::sin(2 * a) + 0.05f * std::sin(3 * a)) * 0.24f;
            for (int c = 0; c < std::min(channels, 2); c++) out[i * UINT32(channels) + UINT32(c)] += s * heldGain * heldVol;
        }
    }

    void mixBeat(float* out, UINT32 n) {
        if (beat.sound < 0) { blip[0].sound = blip[1].sound = -1; beatNext = 0; return; }
        const i64 now = clock();
        if (now >= beat.until) beatNext = 0;
        if (!beatNext && now >= beat.until && blip[0].sound < 0 && blip[1].sound < 0) return;
        const double step = 1e9 / double(rate);
        const float down = 1 / (0.003f * float(rate));
        const double from = double(rendered);
        for (UINT32 i = 0; i < n; i++) {
            const double at = from + i;
            if (double(now) + i * step >= double(beat.until))
                beatNext = 0;
            else if (at >= beatNext) {
                beatNext = (beatNext > 0 ? beatNext : at) + beat.every * double(rate) / 1000;
                blipNow ^= 1;
                blip[blipNow] = {beat.sound, 0, beat.vol, beat.pitch, 1};
            }
            for (int k = 0; k < 2; k++) {
                Blip& b = blip[k];
                if (b.sound < 0) continue;
                if (k != blipNow) b.gain -= down;
                const Sample* p = size_t(b.sound) < kMaxSamples ? samples[size_t(b.sound)].get() : nullptr;
                const size_t q = size_t(b.pos);
                if (!p || q >= p->l.size() || b.gain <= 0) { b.sound = -1; continue; }
                const size_t e = std::min(q + 1, p->l.size() - 1);
                const float f = float(b.pos - double(q)), g = b.vol * b.gain;
                out[i * UINT32(channels)] += (p->l[q] + (p->l[e] - p->l[q]) * f) * g;
                if (channels > 1) out[i * UINT32(channels) + 1] += (p->r[q] + (p->r[e] - p->r[q]) * f) * g;
                b.pos += double(b.pitch);
            }
        }
    }
    std::atomic<int> active{0}, blocks{0}, misses{0};
    std::atomic<double> margin{1.0};   // mixing takes 0.03 ms, at worst half of one
    IMMDevice* dev = nullptr;
    IAudioClient* client = nullptr;
    IAudioRenderClient* render = nullptr;
    HANDLE ev = nullptr;
    IMMDeviceEnumerator* devices = nullptr;
    DeviceWatch watch;
    bool rated = false;   // the rate all sounds are kept in is settled
    std::thread th, loader;
    struct Order { std::string name; bool play = false; float vol = 1; int group = 0; i64 at = 0; };
    std::deque<Order> orders;
    std::mutex om;
    std::condition_variable oc;
    bool stopLoader = false;
    std::atomic<bool> run{false};
    int rate = 48000, channels = 2;
    UINT32 bufFrames = 0, period = 0;
    std::string name;
    float limiter = 1;

    void gains(const Voice& s, float& l, float& r) const {
        float g = s.vol * groups[s.group];
        if (atEar(s)) { l = r = g; return; }
        // the original's falloff and direction (0x4d9ef0): silent from 1250 units on, left and right in proportion
        Vec3 d = s.at - ear;
        float dist = normalizeInPlace(d), a = std::max(0.0f, 1 - dist * 0.0008f),
            pan = dot(d, -ax.l) * std::min(dist / 60, 1.0f);
        r = g * a * 0.5f * (1 + pan) * 1.5f;
        l = g * a * 0.5f * (1 - pan) * 1.5f;
    }

    bool atEar(const Voice& s) const { return s.local || (s.ent >= 0 && s.ent == self && !s.loop); }

    // A ball for a head (Brown and Duda, 1998): the far ear hears a sound later and duller. The outer ear adds five
    // faint echoes whose timing depends on height, and takes some treble from what is behind.
    Place place(const Voice& s) const {
        Place p;
        Vec3 d = s.at - ear;
        const float dist = normalizeInPlace(d), a = std::max(0.0f, 1 - dist * 0.0008f),
            near0 = std::min(dist / 60, 1.0f), side = dot(d, -ax.l) * near0, front = dot(d, ax.f) * near0,
            up = dot(d, ax.u) * near0, w = float(rate) * 0.0875f / 343;   // head radius in samples of travel
        p.gain = s.vol * groups[s.group] * a * 0.85f;
        for (int i = 0; i < 2; i++) {
            const float c = std::clamp(i ? side : -side, -1.0f, 1.0f), g = std::acos(c);
            p.delay[i] = w * (g < kPi / 2 ? 1 - c : 1 + g - kPi / 2);
            p.bright[i] = 1.05f + 0.95f * std::cos(std::min(g / deg2rad(150), 1.0f) * kPi);
        }
        p.dull = std::max(-front, 0.0f) * 0.55f;
        const float el = std::asin(std::clamp(up, -1.0f, 1.0f)), az = std::acos(std::clamp(front, -1.0f, 1.0f)),
            k = float(rate) / 44100;
        static const float A[5] = {1, 5, 5, 5, 5}, B[5] = {2, 4, 7, 11, 13}, D[5] = {1, 0.5f, 0.5f, 0.5f, 0.5f};
        for (int i = 0; i < 5; i++)
            p.echo[i] = std::max((A[i] * std::cos(az / 2) * std::sin(D[i] * (kPi / 2 - el)) + B[i]) * k, 1.0f);
        return p;
    }

    void mixPlaced(Voice& s, const Sample& p, float* out, UINT32 n, bool stop) {
        Place t = place(s);
        if (stop) t.gain = 0;
        if (!s.placed) {   // starts where it is
            s.placed = true;
            for (int i = 0; i < 2; i++) { s.ear[i].delay = t.delay[i]; s.ear[i].bright = t.bright[i]; }
            for (int i = 0; i < 5; i++) s.echo[i] = t.echo[i];
            s.dull = t.dull;
            if (!s.loop) s.gl = t.gain;
        }
        const float in = 1 / float(n), k = 343 / 0.0875f / float(rate), k1 = 1 / (1 + k), pole = (1 - k) * k1;
        static const float R[5] = {0.3f, -0.6f, 0.3f, -0.15f, 0.15f};
        float dg = (t.gain - s.gl) * in, dd = (t.dull - s.dull) * in, de[5], dt[2], db[2];
        for (int i = 0; i < 5; i++) de[i] = (t.echo[i] - s.echo[i]) * in;
        for (int i = 0; i < 2; i++) {
            dt[i] = (t.delay[i] - s.ear[i].delay) * in;
            db[i] = (t.bright[i] - s.ear[i].bright) * in;
        }
        auto tap = [&](float back) {
            const u32 b = u32(back);
            const float f = back - float(b), x = s.past[(s.at0 - b) & 127], y = s.past[(s.at0 - b - 1) & 127];
            return x + (y - x) * f;
        };
        const size_t len = p.l.size();
        // the echoes and the later ear still sound after the last sample
        for (UINT32 i = 0; i < n; i++) {
            size_t q = size_t(s.pos);
            if (q >= len && s.loop) { s.pos = 0; q = 0; }
            if (q >= len + 128) { s.alive = false; break; }
            const float a = q < len ? 0.5f * (p.l[q] + p.r[q]) : 0;
            s.gl += dg;
            s.dull += dd;
            s.dullY += (a - s.dullY) * 0.35f;
            s.past[++s.at0 & 127] = (a + (s.dullY - a) * s.dull) * s.gl;
            for (int e = 0; e < 5; e++) s.echo[e] += de[e];
            for (int c = 0; c < std::min(channels, 2); c++) {
                auto& h = s.ear[c];
                h.delay += dt[c];
                h.bright += db[c];
                float x = tap(h.delay);
                for (int e = 0; e < 5; e++) x += R[e] * tap(std::min(h.delay + s.echo[e], 126.0f));
                const float y = ((h.bright + k) * x + (k - h.bright) * h.x) * k1 + pole * h.y;
                h.x = x;
                h.y = y;
                out[i * UINT32(channels) + UINT32(c)] += y;
            }
            s.pos += double(s.pitch);
        }
        s.gr = s.gl;
    }

    void applyCmds() {
        localCmds.clear();
        {
            std::lock_guard k(cmdM);
            ear = staged.ear;
            ax = staged.ax;
            self = staged.self;
            volume = staged.volume;
            headphones = staged.headphones;
            for (int i = 0; i < SND_GROUPS; i++) groups[i] = staged.groups[i];
            frameNo = staged.frameNo;
            held = asked;
            beat = askedBeat;
            localCmds.swap(pendingCmds);
        }
        for (const Cmd& c : localCmds) {
            switch (c.kind) {
            case Cmd::StopAll:
                for (auto& s : v) s.alive = false;
                break;
            case Cmd::Move:
                for (auto& s : v) if (s.alive && s.ent == c.ent && !s.loop && !s.local) s.at = c.pos;
                break;
            case Cmd::Play: {
                Voice *best = nullptr, *oldest = nullptr, *quiet = nullptr;
                bool dup = false;
                for (auto& s : v) {
                    if (!s.alive) { if (!best) best = &s; continue; }
                    if (s.loop || s.local) continue;
                    if (c.ent >= 0 && s.ent == c.ent && s.sound == c.sound && c.now - s.born < 1000000) { dup = true; break; }
                    if (c.ent >= 0 && s.ent == c.ent && (!oldest || s.born < oldest->born)) oldest = &s;
                    if (!quiet || s.gl + s.gr < quiet->gl + quiet->gr) quiet = &s;
                }
                if (dup) break;
                if (!best) best = oldest ? oldest : quiet;
                if (!best) break;
                *best = {};
                best->sound = c.sound;
                best->at = c.pos;
                best->ent = c.ent;
                best->chan = c.chan;
                best->vol = c.vol;
                best->group = c.group;
                best->alive = true;
                best->born = c.now;
                gains(*best, best->gl, best->gr);
                break;
            }
            case Cmd::PlayLocal: {
                Voice* to = nullptr;
                for (auto& s : v) {   // when all are taken the quietest one in the world makes room: this may be your hit sound
                    if (!s.alive) { to = &s; break; }
                    if (!s.local && (!to || s.gl + s.gr < to->gl + to->gr)) to = &s;
                }
                if (!to) break;
                *to = {};
                to->sound = c.sound;
                to->vol = c.vol;
                to->group = c.group;
                to->pitch = c.pitch;
                to->local = to->alive = true;
                to->gl = to->gr = c.vol * groups[c.group];
                break;
            }
            case Cmd::Loop: {
                Voice* f = nullptr;
                bool found = false;
                for (auto& s : v) {
                    if (s.alive && s.loop && s.ent == c.ent && s.sound == c.sound) {
                        s.at = c.pos;
                        s.vol = c.vol;
                        s.seen = c.frameNo;
                        s.seenNs = c.now;
                        found = true;
                        break;
                    }
                    if (!s.alive && !f) f = &s;
                }
                if (!found && f) {
                    *f = {};
                    f->sound = c.sound;
                    f->at = c.pos;
                    f->ent = c.ent;
                    f->vol = c.vol;
                    f->group = c.group;
                    f->loop = f->alive = true;
                    f->seen = c.frameNo;
                    f->seenNs = c.now;
                }
                break;
            }
            }
        }
    }

    void mix(float* out, UINT32 n) {
        memset(out, 0, size_t(n) * size_t(channels) * 4);
        applyCmds();
        const i64 mixNow = nowNs();
        int act = 0;
        for (auto& s : v) {
            if (!s.alive) continue;
            if (s.sound < 0 || size_t(s.sound) >= kMaxSamples || !samples[size_t(s.sound)]) { s.alive = false; continue; }
            auto& p = *samples[size_t(s.sound)];
            size_t len = p.l.size();
            const bool loopExpired = s.loop && (offline ? (s.seen + 3 < frameNo) : (mixNow - s.seenNs > 80000000LL));
            if (headphones && !atEar(s)) {
                act++;
                mixPlaced(s, p, out, n, loopExpired);
                if (loopExpired) s.alive = false;
                continue;
            }
            float tl, tr;
            if (loopExpired)
                tl = tr = 0;
            else
                gains(s, tl, tr);
            // ramp gains across the block: no zipper noise when turning
            float dl = (tl - s.gl) / float(n), dr = (tr - s.gr) / float(n);
            act++;
            for (UINT32 i = 0; i < n; i++) {
                size_t q = size_t(s.pos);
                if (q >= len) {
                    if (!s.loop) { s.alive = false; break; }
                    s.pos = 0;
                    q = 0;
                }
                s.gl += dl;
                s.gr += dr;
                float a = p.l[q], b = p.r[q];
                if (s.pitch != 1) {
                    const float f = float(s.pos - double(q));
                    const size_t e = std::min(q + 1, len - 1);
                    a += (p.l[e] - a) * f;
                    b += (p.r[e] - b) * f;
                }
                out[i * UINT32(channels)] += a * s.gl;
                if (channels > 1) out[i * UINT32(channels) + 1] += b * s.gr;
                s.pos += double(s.pitch);
            }
            if (loopExpired) s.alive = false;
        }
        mixHeld(out, n);
        mixBeat(out, n);
        rendered += n;
        for (UINT32 i = 0; i < n; i++) {
            float a = 0;
            for (int c = 0; c < std::min(channels, 2); c++)
                a = std::max(a, std::fabs(out[i * UINT32(channels) + UINT32(c)]) * volume);
            limiter = a * limiter > 0.95f ? 0.95f / a : std::min(1.0f, limiter + 0.00002f);
            for (int c = 0; c < std::min(channels, 2); c++) out[i * UINT32(channels) + UINT32(c)] *= volume * limiter;
        }
        active = act;
    }

    void close() {
        if (client) client->Stop();
        if (render) { render->Release(); render = nullptr; }
        if (client) { client->Release(); client = nullptr; }
        if (dev) { dev->Release(); dev = nullptr; }
    }

    bool open() {
        close();
        if (!devices || FAILED(devices->GetDefaultAudioEndpoint(eRender, eConsole, &dev))) return false;
        IPropertyStore* ps = nullptr;
        if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, &ps))) {
            PROPVARIANT pv;
            PropVariantInit(&pv);
            if (SUCCEEDED(ps->GetValue(PKEY_Device_FriendlyName, &pv)) && pv.vt == VT_LPWSTR) {
                char n[128];
                WideCharToMultiByte(CP_UTF8, 0, pv.pwszVal, -1, n, 128, nullptr, nullptr);
                name = n;
            }
            PropVariantClear(&pv);
            ps->Release();
        }
        if (FAILED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client)))) return false;
        WAVEFORMATEX* wf = nullptr;
        if (FAILED(client->GetMixFormat(&wf)) || wf->wBitsPerSample != 32) { if (wf) CoTaskMemFree(wf); return false; }
        // every sound is kept in the first device's rate; Windows converts for a later one that differs
        const bool same = !rated || int(wf->nSamplesPerSec) == rate;
        DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK;
        if (!same) {
            flags |= AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
            wf->nSamplesPerSec = DWORD(rate);
            wf->nAvgBytesPerSec = DWORD(rate) * wf->nBlockAlign;
        }
        rate = int(wf->nSamplesPerSec);
        channels = wf->nChannels;
        rated = true;
        bool ok = false;
        IAudioClient3* c3 = nullptr;
        if (same && SUCCEEDED(client->QueryInterface(IID_PPV_ARGS(&c3)))) {
            UINT32 def, fund, mn, mx;
            if (SUCCEEDED(c3->GetSharedModeEnginePeriod(wf, &def, &fund, &mn, &mx))
                && SUCCEEDED(c3->InitializeSharedAudioStream(flags, mn, wf, nullptr))) {
                period = mn;
                ok = true;
            }
            c3->Release();
        }
        if (!ok) {
            ok = SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 0, 0, wf, nullptr));
            period = UINT32(rate / 100);
        }
        CoTaskMemFree(wf);
        return ok && SUCCEEDED(client->GetBufferSize(&bufFrames)) && SUCCEEDED(client->SetEventHandle(ev))
            && SUCCEEDED(client->GetService(IID_PPV_ARGS(&render))) && SUCCEEDED(client->Start());
    }

    void loop(bool opened) {
        DWORD t = 0;
        HANDLE h = AvSetMmThreadCharacteristicsW(L"Pro Audio", &t);
        // Windows takes sound in blocks (often 10 ms). Filling a block right away would lock in 10-20 ms of old sound,
        // so the mix waits until shortly before the block is due. If that ever turns out too late, it permanently
        // starts earlier.
        int silent = 0;
        while (run) {
            if (!opened || watch.changed.exchange(false)) {   // unplugged, or another one was picked
                opened = open();
                if (!opened) { for (int i = 0; i < 10 && run; i++) Sleep(100); continue; }
                logf("sound goes to %s", name.c_str());
                for (auto& s : v) if (!s.loop) s.alive = false;   // nothing from a while ago
                silent = 0;
            }
            const double block = period * 1000.0 / rate;
            const bool late = block > 4;
            if (WaitForSingleObject(ev, 200) != WAIT_OBJECT_0) {
                UINT32 pad = 0;
                if (++silent > 5 || FAILED(client->GetCurrentPadding(&pad))) opened = false;
                continue;
            }
            silent = 0;
            for (;;) {
                const i64 at = nowNs();
                if (late) sleepUntilNs(at + i64(std::max(block - margin, 0.0) * 1e6));
                UINT32 pad = 0;
                if (!run) break;
                if (FAILED(client->GetCurrentPadding(&pad))) { opened = false; break; }
                const UINT32 want = std::min(bufFrames, late ? period : period * 2), n = want > pad ? want - pad : 0;
                BYTE* b;
                if (n) {
                    if (FAILED(render->GetBuffer(n, &b))) { opened = false; break; }
                    mix(reinterpret_cast<float*>(b), n);
                    render->ReleaseBuffer(n, 0);
                }
                blocks++;
                if (!late || WaitForSingleObject(ev, 0) != WAIT_OBJECT_0) break;
                misses++;
                margin = std::min(margin.load() + 0.7, block - 0.3);
            }
        }
        close();
        if (h) AvRevertMmThreadCharacteristics(h);
    }

    std::unique_ptr<Sample> convert(const Pcm& p) const {
        auto s = std::make_unique<Sample>();
        size_t n = p.data.size() / size_t(p.channels), o = size_t(double(n) * rate / p.rate);
        s->l.resize(o);
        s->r.resize(o);
        double st = double(p.rate) / rate;
        auto at = [&](i64 i, int c) {
            return i < 0 || i >= i64(n) ? 0.0f
                : p.data[size_t(i) * size_t(p.channels) + size_t(std::min(c, p.channels - 1))];
        };
        for (size_t i = 0; i < o; i++) {
            double x = double(i) * st;
            i64 k = i64(x);
            float f = float(x - double(k));
            for (int c = 0; c < 2; c++) {
                float a = at(k - 1, c), b = at(k, c), d = at(k + 1, c), e = at(k + 2, c);
                (c ? s->r : s->l)[i] = b + 0.5f * f
                    * (d - a + f * (2 * a - 5 * b + 4 * d - e + f * (3 * (b - d) + e - a)));
            }
        }
        return s;
    }

    std::unique_ptr<Sample> read(std::string n) const {
        // scripts say .wav, the files are mostly .ogg
        n = lower(n);
        size_t dot = n.rfind('.');
        std::string stem = dot != n.npos ? n.substr(0, dot) : n;
        Bytes b;
        Pcm p;
        for (const char* e : {".ogg", ".wav"})
            if (fs->read(stem + e, b) && (e[1] == 'o' ? decodeVorbis(b, p) : decodeWav(b, p))) return convert(p);
        return nullptr;
    }
};

Audio::Audio() : d(std::make_unique<Impl>()) {}
Audio::~Audio() { shutdown(); }

bool Audio::init(const Vfs* fs, bool silent) {
    d->fs = fs;
    if (silent) return true;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&d->devices)))) return false;
    d->devices->RegisterEndpointNotificationCallback(&d->watch);
    d->ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    const bool ok = d->open();   // without a device the thread keeps looking for one
    d->run = true;
    d->th = std::thread([this, ok] { CoInitializeEx(nullptr, COINIT_MULTITHREADED); d->loop(ok); });
    return true;
}

void Audio::startOffline(int rate) {
    d->offline = true;
    d->rate = rate;
    d->channels = 2;
    d->period = UINT32(rate / 100);
}

void Audio::render(float* o, int n) { d->mix(o, UINT32(n)); }

void Audio::shutdown() {
    if (d->loader.joinable()) {
        { std::lock_guard k(d->om); d->stopLoader = true; }
        d->oc.notify_all();
        d->loader.join();
    }
    if (d->run) {
        d->run = false;
        SetEvent(d->ev);
        d->th.join();
    }
    if (d->devices) {
        d->devices->UnregisterEndpointNotificationCallback(&d->watch);
        d->devices->Release();
        d->devices = nullptr;
    }
}

void Audio::preloadLater(const std::vector<std::string>& names) {
    if (!d->fs) return;
    {
        std::lock_guard k(d->om);
        for (auto& n : names) if (!n.empty()) d->orders.push_back({n});
        if (!d->loader.joinable())
            d->loader = std::thread([this] {
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
                for (;;) {
                    Impl::Order o;
                    {
                        std::unique_lock k(d->om);
                        d->oc.wait(k, [&] { return d->stopLoader || !d->orders.empty(); });
                        if (d->stopLoader) return;
                        o = std::move(d->orders.front());
                        d->orders.pop_front();
                    }
                    const int id = load(o.name);
                    if (o.play && nowNs() - o.at < 1000000000LL) playLocal(id, o.vol, o.group);
                }
            });
    }
    d->oc.notify_one();
}

void Audio::playLater(const std::string& n, float vol, int group) {
    {
        std::unique_lock k(d->loadM);
        if (auto it = d->index.find(n); it != d->index.end()) {
            const int id = it->second;
            k.unlock();
            playLocal(id, vol, group);
            return;
        }
    }
    { std::lock_guard k(d->om); d->orders.push_front({n, true, vol, group, nowNs()}); }
    preloadLater({});
}

void Audio::move(int ent, Vec3 pos) {
    if (ent < 0 || !(d->run || d->offline)) return;
    const i64 now = nowNs();
    if (!d->offline && ent < int(d->moveCache.size())) {
        auto& mc = d->moveCache[size_t(ent)];
        if (now - mc.at < 3000000LL) return;
        mc.pos = pos;
        mc.at = now;
    }
    std::lock_guard k(d->cmdM);
    if (d->pendingCmds.size() > 4096) d->pendingCmds.clear();   // no sound device takes them right now
    d->pendingCmds.push_back({Impl::Cmd::Move, -1, ent, 0, 0, pos, 1, 1, now, d->renderFrameNo});
}

int Audio::load(const std::string& n) {
    if (n.empty()) return -1;
    {
        std::lock_guard k(d->loadM);
        auto it = d->index.find(n);
        if (it != d->index.end()) return it->second;
    }
    if (!d->fs) return -1;
    auto s = d->read(n);
    std::lock_guard k(d->loadM);
    if (auto it = d->index.find(n); it != d->index.end()) return it->second;
    int id = -1;
    if (s && d->sampleCount < int(Impl::kMaxSamples)) {
        id = d->sampleCount++;
        d->samples[size_t(id)] = std::move(s);
    }
    d->index[n] = id;
    return id;
}

void Audio::forgetMissing() {
    std::lock_guard k(d->loadM);
    std::erase_if(d->index, [](auto& x) { return x.second < 0; });
}

void Audio::preload(const std::vector<std::string>& names) {
    std::vector<std::string> todo;
    {
        std::lock_guard k(d->loadM);
        for (auto& n : names) if (!n.empty() && !d->index.count(n)) { d->index[n] = -1; todo.push_back(n); }
    }
    std::vector<std::unique_ptr<Impl::Sample>> r(todo.size());
    jobs().parallelFor(int(todo.size()), [&](int i) { r[size_t(i)] = d->read(todo[size_t(i)]); });
    std::lock_guard k(d->loadM);
    for (size_t i = 0; i < todo.size(); i++)
        if (r[i] && d->sampleCount < int(Impl::kMaxSamples)) {
            const int id = d->sampleCount++;
            d->samples[size_t(id)] = std::move(r[i]);
            d->index[todo[i]] = id;
        }
}

int Audio::loadExtra(const std::string& key, const Pcm& p) {
    if (p.data.empty() || p.channels < 1 || p.rate < 1000) return -1;
    auto s = d->convert(p);
    std::lock_guard k(d->loadM);
    if (d->sampleCount >= int(Impl::kMaxSamples)) return -1;
    const int id = d->sampleCount++;
    d->samples[size_t(id)] = std::move(s);
    d->index[key] = id;
    return id;
}

void Audio::play(int s, Vec3 pos, int ent, int ch, float vol, int group) {
    if (s < 0 || !(d->run || d->offline) || groups[group] <= 0) return;
    if (heard) ++(*heard)[s];
    const i64 now = nowNs();
    std::lock_guard k(d->cmdM);
    if (d->pendingCmds.size() > 4096) d->pendingCmds.clear();   // no sound device takes them right now
    d->pendingCmds.push_back({Impl::Cmd::Play, s, ent, ch, group, pos, vol, 1, now, d->renderFrameNo});
}

void Audio::playLocal(int s, float vol, int group, float pitch) {
    if (s < 0 || !(d->run || d->offline) || groups[group] <= 0) return;
    if (heard) ++(*heard)[s];
    std::lock_guard k(d->cmdM);
    if (d->pendingCmds.size() > 4096) d->pendingCmds.clear();   // no sound device takes them right now
    d->pendingCmds.push_back({Impl::Cmd::PlayLocal, s, -1, 0, group, {}, vol, std::clamp(pitch, 0.25f, 4.0f), nowNs(), d->renderFrameNo});
}

void Audio::hold(float hz, float vol, double ms, bool bright) {
    if (!(d->run || d->offline)) return;
    if (heard) ++(*heard)[-1000000];
    std::lock_guard k(d->cmdM);
    d->asked = {d->clock() + i64(ms * 1e6), std::clamp(hz, 60.0f, 6000.0f), std::max(vol * groups[SND_FEEDBACK], 0.0f), bright};
}

void Audio::beat(int s, float vol, int group, float pitch, double every, double ms) {
    if (s < 0 || !(d->run || d->offline)) return;
    if (heard) ++(*heard)[s];
    std::lock_guard k(d->cmdM);
    d->askedBeat = {d->clock() + i64(ms * 1e6), s, std::max(vol * groups[group], 0.0f), std::clamp(pitch, 0.25f, 4.0f), std::max(every, 5.0)};
}

void Audio::release() {
    std::lock_guard k(d->cmdM);
    d->askedBeat.until = std::min(d->askedBeat.until, d->clock());
    d->asked.until = std::min(d->asked.until, d->clock());
}

void Audio::loop(int s, Vec3 pos, int ent, float vol, int group) {
    // a muted loop is not started, and a running one fades out
    if (s < 0 || !(d->run || d->offline) || groups[group] <= 0 || vol <= 0) return;
    if (heard) ++(*heard)[-1 - s];
    const i64 now = nowNs();
    if (!d->offline) {
        Impl::LoopStamp* slot = nullptr;
        for (auto& lc : d->loopCache) {
            if (lc.ent == ent && lc.sound == s) {
                const Vec3 dp = pos - lc.pos;
                if (now - lc.at < 4000000LL && dot(dp, dp) < 4.0f && std::fabs(vol - lc.vol) < 0.01f) return;
                slot = &lc;
                break;
            }
            if (!slot || lc.at < slot->at) slot = &lc;
        }
        if (slot) *slot = {ent, s, pos, vol, now};
    }
    std::lock_guard k(d->cmdM);
    if (d->pendingCmds.size() > 4096) d->pendingCmds.clear();   // no sound device takes them right now
    d->pendingCmds.push_back({Impl::Cmd::Loop, s, ent, 0, group, pos, vol, 1, now, d->renderFrameNo});
}

void Audio::frame(Vec3 e, const Axis& a, int self) {
    d->renderFrameNo++;
    const i64 now = nowNs();
    if (!d->offline && now - d->lastFramePush < 1000000LL) return;
    d->lastFramePush = now;
    std::lock_guard k(d->cmdM);
    d->staged.ear = e;
    d->staged.ax = a;
    d->staged.self = self;
    d->staged.volume = volume;
    d->staged.headphones = headphones;
    for (int i = 0; i < SND_GROUPS; i++) d->staged.groups[i] = groups[i];
    d->staged.frameNo = d->renderFrameNo;
}

void Audio::stopAll() {
    for (auto& lc : d->loopCache) lc.at = 0;
    std::lock_guard k(d->cmdM);
    if (d->pendingCmds.size() > 4096) d->pendingCmds.clear();   // no sound device takes them right now
    d->asked.until = 0;
    d->askedBeat = {};
    d->pendingCmds.push_back({Impl::Cmd::StopAll});
}

std::string Audio::nameOf(int s) const {
    std::lock_guard k(d->loadM);
    for (auto& [n, id] : d->index) if (id == s) return n;
    return "?";
}

double Audio::blockMs() const { return d->period * 1000.0 / std::max(int(d->rate), 1); }

// average time from play() to the device taking the sound
double Audio::latencyMs() const {
    const double b = d->period * 1000.0 / d->rate;
    return b > 4 ? d->margin + b / 2 : b * 2;
}

std::string Audio::timing() const {
    return strf("block %.1f ms, mixed %.1f ms before it is due, %d of %d blocks late", d->period * 1000.0 / d->rate,
        d->margin.load(), d->misses.load(), d->blocks.load());
}

void Audio::trimStart(int s) {
    if (s < 0 || size_t(s) >= Impl::kMaxSamples) return;
    std::lock_guard k(d->loadM);
    if (!d->samples[size_t(s)]) return;
    auto& p = *d->samples[size_t(s)];
    size_t n = 0;
    while (n < p.l.size() && std::fabs(p.l[n]) < 0.004f && std::fabs(p.r[n]) < 0.004f) n++;
    if (n && n < p.l.size()) {
        p.l.erase(p.l.begin(), p.l.begin() + long(n));
        p.r.erase(p.r.begin(), p.r.begin() + long(n));
    }
}

int Audio::activeVoices() const { return d->active; }
const std::string& Audio::deviceName() const { return d->name; }
