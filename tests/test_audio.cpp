// Decodes every sound in the install and sanity-checks the result. Makes no noise.
#include "audio/audio.h"

// The held hit tone: hits every 50 ms, a few ms early or late, heard through blocks of 10 ms like on a real device.
static bool testHeld() {
    Audio a;
    a.init(nullptr, true);
    a.startOffline(48000);
    a.volume = 1;
    a.frame({}, {}, 0);
    const std::string shots = "xxxxxxxxxxxxxxxx.xxxxxxxx..xxxxxxxx";
    std::vector<float> all;
    size_t next = 0;
    u32 r = 7;
    double at = 0;
    for (int b = 0; b < int(shots.size()) * 5 + 12; b++) {
        while (next < shots.size() && at <= b * 10.0) {
            if (shots[next] == 'x')
                a.hold(520, 1, 95, false);
            else
                a.release();
            next++;
            r = r * 1664525u + 1013904223u;
            at = double(next) * 50 + double((r >> 16) % 9) - 4;
        }
        std::vector<float> o(480 * 2);
        a.render(o.data(), 480);
        for (int i = 0; i < 480; i++) all.push_back(o[size_t(i) * 2]);
    }
    std::vector<int> gaps;   // silences in ms, before the end
    int quiet = 0;
    size_t first = 0, last = all.size();
    while (first < all.size() && std::fabs(all[first]) < 0.01f) first++;
    while (last > first && std::fabs(all[last - 1]) < 0.01f) last--;
    float jump = 0;
    for (size_t i = first + 1; i < last; i++) {
        jump = std::max(jump, std::fabs(all[i] - all[i - 1]));
        if (std::fabs(all[i]) < 0.01f) { quiet++; continue; }
        if (quiet > 96) gaps.push_back(quiet / 48);
        quiet = 0;
    }
    const bool ok = gaps.size() == 2 && gaps[0] >= 30 && gaps[1] >= 80 && jump < 0.06f;
    std::string g;
    for (int x : gaps) g += strf(" %d", x);
    logf("%s held hit tone: 33 hits with one and two misses give silences of%s ms, largest step %.3f", ok ? "ok  " : "FAIL", g.c_str(), double(jump));
    return ok;
}

// Beeps between hits: a hit every 50 ms, a few ms early or late, and one beep every 20 ms. Where does each one begin?
static bool testBeat() {
    Audio a;
    a.init(nullptr, true);
    a.startOffline(48000);
    a.volume = 1;
    a.frame({}, {}, 0);
    Pcm click;
    click.channels = 1;
    click.rate = 48000;
    click.data.assign(4800, 0.0f);
    click.data[2] = 0.5f;
    const int id = a.loadExtra("click", click);
    const std::string shots = "xxxxxx.xx";
    std::vector<float> all;
    size_t next = 0;
    u32 r = 7;
    double at = 0;
    for (int b = 0; b < 70; b++) {
        while (next < shots.size() && at <= b * 10.0) {
            if (shots[next] == 'x')
                a.beat(id, 1, SND_FEEDBACK, 1, 20, 65);
            else
                a.release();
            next++;
            r = r * 1664525u + 1013904223u;
            at = double(next) * 50 + double((r >> 16) % 9) - 4;
        }
        std::vector<float> o(480 * 2);
        a.render(o.data(), 480);
        for (int i = 0; i < 480; i++) all.push_back(o[size_t(i) * 2]);
    }
    std::vector<int> on;
    for (size_t i = 0; i < all.size(); i++) if (all[i] > 0.3f) on.push_back(int(i));
    std::string g;
    int even = 0, pause = 0;
    for (size_t i = 1; i < on.size(); i++) {
        const int d = on[i] - on[i - 1];
        g += strf(" %.1f", d / 48.0);
        if (d == 960) even++; else pause++;
    }
    const bool ok = !on.empty() && on[0] < 480 && pause == 1 && even >= 16;
    logf("%s beeps between hits: the first after %.1f ms, then%s ms apart", ok ? "ok  " : "FAIL", on.empty() ? -1.0 : on[0] / 48.0, g.c_str());
    return ok;
}

// Headphones: plays short noise from around the head without a device and measures what each ear gets.
static bool testHeadphones() {
    Audio a;
    a.init(nullptr, true);
    a.startOffline(48000);
    a.headphones = true;
    a.volume = 1;
    Pcm noise;
    noise.channels = 1;
    noise.rate = 48000;
    u32 r = 1;
    for (int i = 0; i < 9600; i++) {
        r = r * 1664525u + 1013904223u;
        noise.data.push_back((float((r >> 16) & 0x7fff) / 16384 - 1) * 0.3f);
    }
    const int id = a.loadExtra("noise", noise);
    struct Heard {
        int lag = 0;
        double level[2] = {}, high[2] = {};
        float jump = 0;
    };
    auto hear = [&](Vec3 from) {
        a.stopAll();
        a.frame({0, 0, 0}, {}, 99);
        a.play(id, from, 5, CHAN_AUTO);
        std::vector<float> o(9600 * 2 + 1024);
        a.render(o.data(), int(o.size() / 2));
        Heard h;
        double best = 0;
        for (int lag = -48; lag <= 48; lag++) {
            double s = 0;
            for (int i = 100; i < 9000; i++) s += double(o[size_t(i * 2)]) * double(o[size_t((i + lag) * 2 + 1)]);
            if (s > best) { best = s; h.lag = lag; }
        }
        for (int c = 0; c < 2; c++)
            for (int i = 100; i < 9000; i++) {
                const double v = double(o[size_t(i * 2 + c)]), d = v - double(o[size_t(i * 2 - 2 + c)]);
                h.level[c] += v * v;
                h.high[c] += d * d;
            }
        return h;
    };
    auto db = [](double x, double y) { return 10 * std::log10(x / y); };
    // the listener looks along +x with +y to the left
    const Heard front = hear({300, 0, 0}), right = hear({0, -300, 0}), left = hear({0, 300, 0}),
        back = hear({-300, 0, 0});
    const double side = db(right.high[1], right.high[0]), behind = db(front.high[0], back.high[0]);
    const bool ok = front.lag == 0 && std::fabs(db(front.level[0], front.level[1])) < 0.1 && right.lag < -20
        && right.lag > -40 && left.lag == -right.lag && side > 10 && behind > 1.5;
    logf("%s headphones: from the right the left ear hears it %.2f ms later and %.0f dB duller, from "
        "behind %.1f dB duller", ok ? "ok  " : "FAIL", double(-right.lag) / 48, side, behind);
    // turning around a steady sound must not click
    a.stopAll();
    float worst = 0, last = 0;
    Pcm hum;
    hum.channels = 1;
    hum.rate = 48000;
    for (int i = 0; i < 48000; i++) hum.data.push_back(0.5f * std::sin(float(i) * 2 * kPi * 200 / 48000));
    const int h = a.loadExtra("hum", hum);
    for (int b = 0; b < 200; b++) {
        const float g = float(b) * 0.12f;
        a.frame({0, 0, 0}, {}, 99);
        a.loop(h, {std::cos(g) * 200, std::sin(g) * 200, 0}, 6);
        float o[480 * 2] = {};
        a.render(o, 480);
        for (int i = 0; i < 480; i++) {
            if (b > 2) worst = std::max(worst, std::fabs(o[i * 2] - last));
            last = o[i * 2];
        }
    }
    const bool smooth = worst < 0.03f;   // a 200 Hz tone of this strength moves 0.013 a sample
    logf("%s turning around a sound stays smooth (largest step %.4f)", smooth ? "ok  " : "FAIL", double(worst));
    return ok && smooth;
}

int main() {
    float e = vorbisSelfTest();
    int fails = e > 0.002f;
    logf("%s inverse transform matches the definition (worst error %.6f)", fails ? "FAIL" : "ok  ", double(e));
    Vfs fs;
    fs.mountDir(findQuakeLive() + "/baseq3");
    std::vector<std::string> n = fs.list("sound/", ".ogg"), w = fs.list("sound/", ".wav"),
        mu = fs.list("music/", ".ogg");
    size_t ogg = n.size();
    n.insert(n.end(), w.begin(), w.end());
    (void)mu;
    std::atomic<int> bad{0}, inexact{0}, loud{0}, silent{0}, rough{0};
    std::atomic<i64> samples{0};
    i64 t = nowNs();
    jobs().parallelFor(int(n.size()), [&](int i) {
        Bytes b;
        Pcm p;
        auto& f = n[size_t(i)];
        bool isOgg = size_t(i) < ogg;
        if (!fs.read(f, b) || !(isOgg ? decodeVorbis(b, p) : decodeWav(b, p))) {
            if (bad++ < 6) logf("  cannot decode %s", f.c_str());
            return;
        }
        samples += i64(p.data.size());
        if (isOgg && !p.exact) {
            if (inexact++ < 4) logf("  length mismatch %s", f.c_str());
        }
        double sum = 0, diff = 0;
        float pk = 0;
        size_t c = size_t(p.channels);
        for (size_t k = 0; k < p.data.size(); k++) {
            float v = p.data[k];
            if (!(std::fabs(v) < 100)) { pk = 999; break; }
            pk = std::max(pk, std::fabs(v));
            sum += double(v) * v;
            if (k >= c) { double q = double(v) - p.data[k - c]; diff += q * q; }
        }
        if (pk > 1.6f) {
            if (loud++ < 4) logf("  implausible peak %.1f in %s", double(pk), f.c_str());
        }
        if (pk < 0.001f) silent++;
        // broken decoding turns everything into hiss; a few real sounds (beeps, sparks) are legitimately this bright
        if (isOgg && sum > 0 && diff / sum > 1.2) rough++;
    });
    logf(
        "%s %zu sounds (%zu ogg) decoded in %.0f ms, %.1f M samples: %d failed, %d wrong length, %d " "implausible peaks, %d very bright (up to 5%% expected), %d silent", bad || inexact || loud || rough > int(ogg / 20) ? "FAIL" : "ok  ", n.size(), ogg, nsToMs(nowNs() - t), double(samples) / 1e6, bad.load(), inexact.load(), loud.load(), rough.load(), silent.load());
    fails += bad != 0 || inexact != 0 || loud != 0 || rough > int(ogg / 20);
    Audio a;
    a.volume = 0;
    bool ok = a.init(&fs);
    logf("%s output device: %s, %.1f ms buffered", ok ? "ok  " : "note", ok ? a.deviceName().c_str() : "none available",
        ok ? a.latencyMs() : 0.0);
    {
        i64 end = nowNs() + 6000000000LL;
        while (nowNs() < end) sleepUntilNs(nowNs() + 50000000);
        logf("ok   %s", a.timing().c_str());
    }
    fails += !testHeadphones();
    fails += !testHeld();
    fails += !testBeat();
    logf(fails ? "AUDIO: %d FAILED" : "AUDIO: all passed", fails);
    return fails != 0;
}
