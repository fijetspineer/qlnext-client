// How far off is a player drawn a little ahead of the newest server update? Measured on recorded matches.
//   test_view <demo> [demo ...] [fit]
// For every living player it predicts the next update from the two before it and compares. "fit" tries other weights.
#include "game/cgame.h"
#include "game/predict.h"
#include "net/demo.h"
#include <map>

struct Track {
    int time = -1;
    Vec3 at, vel;
    int flags = 0;
};
struct Step {
    Track a, b;
    Vec3 next;
    bool turning;
    Vec3 after;
    bool hasAfter = false;
    int who = 0;
};
struct Study : MessageSink {
    std::map<int, std::array<Track, 2>> last;
    std::map<int, size_t> open;
    std::vector<Step> steps;

    void onSnapshot(const Snapshot& s) override {
        for (auto& e : s.entities) {
            if (e.eType != ET_PLAYER || (e.eFlags & i32(EF_DEAD))) continue;
            auto& h = last[e.number];
            const Track now{s.serverTime, e.pos.trBase, e.pos.trDelta, e.eFlags};
            const Track b = h[1], a = h[0];
            if (auto o = open.find(e.number); o != open.end()) {
                if (now.time - b.time == 25 && !((now.flags ^ b.flags) & i32(EF_TELEPORT))) {
                    steps[o->second].after = now.at;
                    steps[o->second].hasAfter = true;
                }
                open.erase(o);
            }
            if (now.time - b.time == 25 && b.time - a.time == 25 && !((now.flags ^ a.flags) & i32(EF_TELEPORT))
                && std::hypot(b.vel.x, b.vel.y) > 60) {
                steps.push_back({a, b, now.at, std::hypot(b.vel.x - a.vel.x, b.vel.y - a.vel.y) > 30, {}, false,
                    e.number});
                open[e.number] = steps.size() - 1;
            }
            h[0] = h[1];
            h[1] = now;
        }
    }
};
struct Err {
    std::vector<float> v;

    double mean() {
        double s = 0;
        for (float x : v) s += double(x);
        return v.empty() ? 0 : s / double(v.size());
    }

    double q(double p) {
        if (v.empty()) return 0;
        auto it = v.begin() + long(double(v.size() - 1) * p);
        std::nth_element(v.begin(), it, v.end());
        return double(*it);
    }
};

template <class F> static Err measure(const std::vector<Step>& s, float ms, bool turningOnly, F f) {
    Err e;
    e.v.reserve(s.size());
    for (auto& x : s) {
        if (turningOnly && !x.turning) continue;
        const Vec3 p = f(x), real = lerp(x.b.at, x.next, ms / 25);
        e.v.push_back(std::hypot(p.x - real.x, p.y - real.y));
    }
    return e;
}

int main(int argc, char** argv) {
    huffmanInit();
    Study st;
    bool fit = false;
    int files = 0;
    for (int i = 1; i < argc; i++) {
        if (std::string(argv[i]) == "fit") { fit = true; continue; }
        DemoReader d;
        if (!d.open(argv[i])) { logf("FAIL cannot read %s", argv[i]); return 1; }
        files++;
        st.last.clear();
        st.open.clear();
        while (d.next(st)) {}
    }
    logf("%d player steps from %d recordings", int(st.steps.size()), files);
    if (fit)
        for (float al : {0.0f, 0.5f, 1.0f})
            for (float be : {0.0f, 0.3f, 0.5f, 0.7f, 0.9f}) {
                auto f = [&](const Step& x, float ms) {
                    return predictAhead(x.b.at, x.b.vel, x.a.at, x.a.vel, ms, 25, al, be);
                };
                auto all = measure(st.steps, 25, false, [&](auto& x) {
                    return f(x, 25);
                }), turn = measure(st.steps, 25, true, [&](auto& x) { return f(x, 25); });
                logf("  speed change %.1f, catch-up %.1f:  25 ms ahead mean %.3f p95 %.2f   while turning mean %.3f "
                    "p95 %.2f", double(al), double(be), all.mean(), all.q(0.95), turn.mean(), turn.q(0.95));
            }
    logf("ahead     straight line: mean  p95  p99     used here: mean  p95  p99     while turning: mean  p95");
    double at[26] = {};
    for (int ms = 1; ms <= 25; ms++) {
        const float k = float(ms);
        auto line = measure(st.steps, k, false, [&](auto& x) { return x.b.at + x.b.vel * (k * 0.001f); }),
            ours = measure(st.steps, k, false, [&](auto& x) {
            return predictAhead(x.b.at, x.b.vel, x.a.at, x.a.vel, k);
        }), turn = measure(st.steps, k, true, [&](auto& x) { return predictAhead(x.b.at, x.b.vel, x.a.at, x.a.vel, k);
            });
        at[ms] = ours.mean();
        if (ms < 4 || ms % 5 == 0 || ms == 7)
            logf("%2d ms %23.2f %5.2f %5.2f %14.2f %5.2f %5.2f %18.2f %5.2f", ms, line.mean(), line.q(0.95),
                line.q(0.99), ours.mean(), ours.q(0.95), ours.q(0.99), turn.mean(), turn.q(0.95));
    }
    for (int ms = 30; ms <= 50; ms += 5) {
        Err e;
        for (auto& x : st.steps)
            if (x.hasAfter) {
                const Vec3 p = predictAhead(x.b.at, x.b.vel, x.a.at, x.a.vel, float(ms)),
                    real = lerp(x.next, x.after, float(ms - 25) / 25);
                e.v.push_back(std::hypot(p.x - real.x, p.y - real.y));
            }
        logf("%2d ms ahead, over two updates: mean %.2f p95 %.2f p99 %.2f", ms, e.mean(), e.q(0.95), e.q(0.99));
    }
    // Drawing enemies k ms earlier means running ahead of the newest update for the last k ms of every 25 ms. A shot
    // aimed at the drawn body then lands beside the real one by that error; the body is 33 units wide.
    for (int k : {5, 10, 15, 20, 25}) {
        double off = 0;
        for (int e = 1; e <= k; e++) off += at[e];
        off /= 25;
        logf("enemies %2d ms earlier: %.2f units off on average, about %.2f%% of shots judged differently", k, off,
            off / 33 * 100);
    }
    const bool ok = st.steps.size() > 1000 && at[10] < 0.8;
    logf(ok ? "VIEW: passed" : "VIEW: FAILED");
    return ok ? 0 : 1;
}
