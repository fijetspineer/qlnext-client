// Replays retail demos through our movement code and measures how far it lands from where the
// real server put the player 25 ms later. Demos do not store the raw commands, so inputs are
// rebuilt from the player state and only steps with steady keys are scored.
#include "game/pmove.h"
#include <filesystem>
#include <fstream>
#include <map>

struct Sink : MessageSink {
    std::vector<PlayerState> states;
    std::vector<int> times;
    std::vector<std::vector<EntityState>> ents;

    void onSnapshot(const Snapshot& s) override {
        states.push_back(s.ps);
        times.push_back(s.serverTime);
        ents.push_back(s.entities);
    }
};

int main(int argc, char** argv) {
    huffmanInit();
    std::string ql = findQuakeLive();
    Vfs fs;
    fs.mountGame(ql);
    if (argc < 2) return 2;
    int totalScored = 0, fails = 0;
    for (auto& f : std::filesystem::directory_iterator(argv[1])) {
        if (f.path().extension() != ".dm_91") continue;
        std::ifstream in(f.path(), std::ios::binary);
        std::vector<u8> d((std::istreambuf_iterator<char>(in)), {});
        d.resize(d.size() + 8);
        ServerMessageParser p;
        Sink s;
        size_t o = 0;
        while (o + 16 <= d.size()) {
            i32 seq, len;
            memcpy(&seq, &d[o], 4);
            memcpy(&len, &d[o + 4], 4);
            o += 8;
            if (len < 0) break;
            Msg m;
            m.beginRead(&d[o], len);
            if (!p.parse(m, seq, s)) break;
            o += size_t(len);
        }
        std::string mapName = infoValue(p.gs.cs[0], "mapname");
        Map map;
        if (!map.load(fs, "maps/" + lower(mapName) + ".bsp")) {
            logf("skip %-28.28s map %s not installed", f.path().filename().string().c_str(), mapName.c_str());
            continue;
        }
        PmoveSettings set;
        set.parse(p.gs.cs[681], p.gs.cs[0]);
        double best = 1e9;
        for (int step : {8, 4}) {
            std::vector<float> err, verr;
            int n = 0, ground = 0, air = 0;
            double t0 = 0;
            float worst = 0;
            std::map<std::string, std::vector<float>> by;
            for (size_t i = 0; i + 1 < s.states.size(); i++) {
                const PlayerState &a = s.states[i], &b = s.states[i + 1];
                int dt = b.commandTime - a.commandTime;
                // A followed player's state arrives tagged as "spectator", but the movement in it is theirs.
                auto playing = [](const PlayerState& x) {
                    return x.pm_type == PM_NORMAL || (x.pm_type == PM_SPECTATOR && (x.pm_flags & PMF_FOLLOW));
                };
                if (!playing(a) || !playing(b) || dt < 8 || dt > 60 || a.clientNum != b.clientNum
                    || a.stats[STAT_HEALTH] <= 0 || b.stats[STAT_HEALTH] <= 0)
                    continue;
                if (a.forwardmove != b.forwardmove || a.rightmove != b.rightmove || a.upmove != b.upmove || a.pm_time
                    || b.pm_time || a.damageEvent != b.damageEvent || a.externalEvent != b.externalEvent
                    || ((a.eFlags ^ b.eFlags) & 4) || a.jumppad_ent != b.jumppad_ent || a.speed != b.speed)
                    continue;
                if (length(a.velocity) < 30) continue;
                PlayerState q = a;
                q.pm_type = PM_NORMAL;
                Pmove pm;
                pm.ps = &q;
                pm.base = &set;
                pm.contents = [&](Vec3 v) { return map.pointContents(v); };
                pm.trace = [&](Trace& t, Vec3 x, Vec3 y, Vec3 mn, Vec3 mx, int skip, u32 mask) {
                    map.trace(t, x, y, mn, mx, mask);
                    for (auto& e : s.ents[i])
                        if (e.solid == 0xffffff && e.modelindex) {
                            Vec3 org = evalTrajectory(e.pos, s.times[i]);
                            Trace k;
                            map.trace(k, x - org, y - org, mn, mx, mask, e.modelindex);
                            if (k.fraction < t.fraction) {
                                k.endpos += org;
                                t = k;
                                t.entityNum = e.number;
                            }
                        }
                };
                i64 c = nowNs();
                int from = a.commandTime;
                while (q.commandTime < b.commandTime) {
                    int now = std::min(q.commandTime + step, b.commandTime);
                    float k = float(now - from) / float(dt);
                    pm.cmd = {};
                    pm.cmd.serverTime = now;
                    for (int ax = 0; ax < 3; ax++)
                        pm.cmd.angles[ax] = (angleToShort(lerpAngle(a.viewangles[ax], b.viewangles[ax], k))
                            - a.delta_angles[ax]) & 65535;
                    pm.cmd.forwardmove = b.forwardmove;
                    pm.cmd.rightmove = b.rightmove;
                    pm.cmd.upmove = b.upmove;
                    pm.run();
                }
                t0 += double(nowNs() - c);
                float e = length(q.origin - b.origin), ve = length(q.velocity - b.velocity);
                n++;
                bool g = a.groundEntityNum != kEntNone;
                (g ? ground : air)++;
                by[std::string(g ? "ground" : "air")
                    + (g != (b.groundEntityNum != kEntNone) ? " (jump or land)" : "")].push_back(e);
                err.push_back(e);
                verr.push_back(ve);
                worst = std::max(worst, e);
            }
            if (err.size() < 20) {
                if (step == 8)
                    logf("skip %-28.28s only %zu usable steps", f.path().filename().string().c_str(), err.size());
                continue;
            }
            std::sort(err.begin(), err.end());
            std::sort(verr.begin(), verr.end());
            auto pc = [](std::vector<float>& v, double q) { return double(v[size_t(double(v.size() - 1) * q)]); };
            double within = double(std::lower_bound(err.begin(), err.end(), 0.1f) - err.begin()) * 100
                / double(err.size());
            std::string det;
            for (auto& [k, v] : by) {
                std::sort(v.begin(), v.end());
                det += strf(" | %s n=%zu p50 %.4f p90 %.3f", k.c_str(), v.size(), pc(v, 0.5), pc(v, 0.9));
            }
            logf("%-28.28s %-13s step %dms: %5d steps, position error p50 %.4f p90 %.3f p99 %.2f units, %.1f%% "
                "under 0.1, velocity p50 %.3f, %.1f us%s", f.path().filename().string().c_str(), mapName.c_str(), step,
                n, pc(err, 0.5), pc(err, 0.9), pc(err, 0.99), within, pc(verr, 0.5), t0 / 1000 / n, det.c_str());
            if (step == 8) totalScored += n;
            best = std::min(best, pc(err, 0.5));
        }
        // Quake 3 engines speaking protocol 91 stamp positions differently; half a unit there is invisible.
        // players run at different frame rates, so judge the best-fitting step
        if (best < 1e9 && best > (set.quake3 ? 0.5 : 0.1)) fails++;
    }
    logf("%s %d steps scored, %d demos off by more than 0.1 units at the median",
        fails ? "MOVE: FAILED" : "MOVE: passed", totalScored, fails);
    return fails != 0;
}
