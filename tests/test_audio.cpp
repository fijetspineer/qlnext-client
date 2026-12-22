// Decodes every sound in the install and sanity-checks the result. Makes no noise.
#include "audio/audio.h"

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
    logf(fails ? "AUDIO: %d FAILED" : "AUDIO: all passed", fails);
    return fails != 0;
}
