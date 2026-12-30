// Plays a demo offscreen through the full client. Writes PNGs at chosen times and measures frame cost.
//   test_demo <demo> <outPrefix|-> <seconds,seconds,...> [cvar=value ...] [bench=1]
// Skips quickly to two seconds before each time; bench=1 renders every frame for reliable percentiles.
#include "game/cgame.h"
#include "net/demo.h"
#include "game/eyes.h"
#include "game/health_log.h"
#include "core/settings.h"
#include "sampler.h"
#include <filesystem>
#include <utility>

struct Feed : MessageSink {
    ClientGame* g;
    ServerMessageParser* p;
    void onGamestate() override { g->setGamestate(p->gs); }
    void onServerCommand(int, const std::string& c) override { g->serverCommand(c); }
    Eyes* eyes = nullptr;
    std::map<int, PlayerState> own;   // the player of every update, by its time
    void onSnapshot(const Snapshot& s0) override {
        const Snapshot s = eyes ? eyes->through(s0) : s0;
        g->addSnapshot(s);
        if (eyes) { g->eyesSeen = eyes->seen(); g->eyesHealth = eyes->hurtKnown(); }
        if (truth) own[s.serverTime] = s.ps;
        for (auto& e : s.entities) if (e.eType == ET_SPEAKER) speakers[e.number] = e;
    }
    std::map<int, EntityState> speakers;
    bool truth = false;
};

static double g_pee = 1e9;

int main(int argc, char** argv) {
    if (argc < 4) return 2;
    huffmanInit();
    std::string ql = findQuakeLive();
    Vfs fs;
    fs.mountGame(ql);
    std::string profile, cfg;
    int W = 2560, H = 1440;
    bool styled = false, bench = false, list = false, board = false;
    MaterialLib lib;
    lib.loadScripts(fs);
    Renderer r;
    Console con;
    Audio au;
    std::string prefix = argv[2];
    std::vector<std::pair<std::string, std::string>> over;
    bool listen = false, tally = false, truth = false, theirs = false;
    std::map<int, int> counts;
    int padCount = 0;
    double heard = 0, each = 8;
    std::vector<std::string> times, cmds;
    {
        std::string s = argv[3];
        size_t i = 0;
        while (i <= s.size()) {
            size_t e = s.find(',', i);
            if (e == s.npos) e = s.size();
            times.push_back(s.substr(i, e - i));
            i = e + 1;
        }
    }
    for (int i = 4; i < argc; i++) {
        std::string s = argv[i];
        size_t e = s.find('=');
        if (e == s.npos) continue;
        std::string k = s.substr(0, e), v = s.substr(e + 1);
        if (k == "bench")
            bench = true;
        else if (k == "profile")
            profile = v;
        else if (k == "pee")   // the key is held from this second on
            g_pee = atof(v.c_str());
        else if (k == "each")   // ms from one frame to the next
            each = std::max(atof(v.c_str()), 0.1);
        else if (k == "cfg")
            cfg = v;
        else if (k == "size")
            sscanf(v.c_str(), "%dx%d", &W, &H);
        else if (k == "fights")
            list = true;
        else if (k == "scores")
            board = true;
        else if (k == "quality")
            r.set.textureQuality = atoi(v.c_str());
        else if (k == "picmip")
            r.set.picmip = atoi(v.c_str());
        else if (k == "vertexlight")
            r.set.vertexLight = atoi(v.c_str());
        else if (k == "white")
            r.set.whiteWalls = atoi(v.c_str());
        else if (k == "gamma")
            r.set.gamma = float(atof(v.c_str()));
        else if (k == "lightmul")
            r.set.lightScale = float(atof(v.c_str()));
        else if (k == "lightcap")
            r.set.lightCap = float(atof(v.c_str()));
        else if (k == "lightpost")
            r.set.lightPost = float(atof(v.c_str()));
        else if (k == "sound")   // how loud everybody else was, without your own weapon and hits
            listen = true;
        else if (k == "count")   // which sounds start and how often, with everything turned on
            tally = true;
        else if (k == "truth")   // does the picture agree with the hits? truth=2: as the opponent saw it
            truth = true, theirs = v == "2", bench = true;
        else if (k == "cmd")   // a server command half a second before the first picture; @+n is the time then plus n ms
            cmds.push_back(v);
        else if (k == "msaa") {
            const int aa = atoi(v.c_str());
            r.set.cmaa = aa == 0;
            r.set.msaa = aa == 0 ? 1 : aa;
        } else if (k == "megaatlas")
            r.set.megaAtlas = atoi(v.c_str()) != 0;
        else if (k == "lowlatency")
            r.set.lowLatency = atoi(v.c_str());
        else if (k == "bloom")
            r.set.bloom = atoi(v.c_str());
        else {
            con.set(k, v);
            over.push_back({k, v});
            styled |= k.starts_with("r_");
        }
    }
    if (!r.init(nullptr, W, H, &fs, &lib)) return 1;
    Audio quiet;
    quiet.init(&fs, true);
    if (listen) {
        quiet.startOffline(48000);
        for (auto n : {"s_weapons", "cg_hitVolume", "s_ambient", "s_items", "cg_hitBeep", "cg_announcer"}) over.push_back({n, "0"});
    }
    if (tally) { quiet.startOffline(48000); quiet.heard = &counts; }
    (void)au;
    DemoReader d;
    if (!d.open(argv[1])) { puts("FAIL cannot read demo"); return 1; }
    i64 t0 = nowNs();
    ClientGame g(r, quiet, con, fs, lib);
    logf("client created in %.0f ms", nsToMs(nowNs() - t0));
    g.showScores = board;
    Feed f;
    f.g = &g;
    f.p = &d.parser;
    double t = 0;
    int shot = 0;
    Eyes eyes;
    f.truth = truth;
    if (theirs) {
        struct Scan : MessageSink {
            ServerMessageParser* p;
            LateFinder l;
            std::shared_ptr<HealthLog> h = std::make_shared<HealthLog>();
            std::vector<std::array<int, 3>> own;   // the one who recorded: counted like everybody else, but here the truth is known
            void onGamestate() override { h->gamestate(p->gs); }
            void onServerCommand(int, const std::string& c) override { h->command(c); }
            void onSnapshot(const Snapshot& s) override {
                l.add(s);
                h->add(s);
                if (s.ps.pm_type == PM_NORMAL && s.ps.stats[STAT_HEALTH] > 0) own.push_back({s.serverTime, s.ps.clientNum, s.ps.stats[STAT_HEALTH]});
            }
        } scan;
        DemoReader e;
        scan.p = &e.parser;
        const i64 a = nowNs();
        if (e.open(argv[1])) while (e.next(scan)) {}
        const auto late = scan.l.find();
        scan.h->finish();
        size_t same = 0;
        for (auto& [at, who, hp] : scan.own) same += scan.h->at(who, at).health == hp;
        logf("%s counted health is right in %zu of %zu updates", same * 100 >= scan.own.size() * 95 ? "ok  " : "FAIL", same, scan.own.size());
        logf("whole recording read in %.0f ms", nsToMs(nowNs() - a));
        for (auto& [who, ms] : late) logf("ok   player %d saw the recording player %d ms late", who, ms);
        if (late.empty()) { logf("FAIL nobody hit often enough"); return 1; }
        eyes.watch(late.begin()->first, late.begin()->second);
        eyes.health = scan.h;
        f.eyes = &eyes;
        g.eyes = true;
        g.lateMost = 200;
    }
    int touched[2] = {}, shots[2] = {};   // by whether the server counted a hit
    double lastHit = -1e9;
    if (!cfg.empty()) {
        ConfigFile file;
        readConfig(cfg, file);
        upgradeConfig(file, 0.5625f);
        for (auto& [k, v] : file.data.vars) con.set(k, v);
        for (auto& [k, v] : over) con.set(k, v);
        const int aa = con.find("r_msaa") ? con.find("r_msaa")->i : 4;
        r.set.cmaa = aa == 0;
        r.set.msaa = aa == 0 ? 1 : std::max(aa, 1);
        if (con.find("r_megaAtlas")) r.set.megaAtlas = con.find("r_megaAtlas")->i != 0;
        r.set.textureQuality = con.find("r_textureQuality") ? con.find("r_textureQuality")->i : 2;
        r.set.bloom = con.find("r_bloom") ? con.find("r_bloom")->i : 1;
        applyLook(con, r.set);   // before the map loads, or its textures would come in with other settings
        r.applySettings();
        styled = true;
    }
    r.stats.passes = true;
    i64 draws = 0;
    Sampler smp;
    if (!profile.empty()) smp.start();
    std::vector<double> cpu, wait, game, late;
    std::vector<float> pass[7];
    std::vector<float> gpu;
    i64 loops = 0;
    const double cmdAt = d.first + atof(times.front().c_str()) * 1000 - 500;
    for (auto& ts : times) {
        double target = d.first + atof(ts.c_str()) * 1000;
        if (t == 0) t = d.first;
        while (t < target) {
            t += !bench && target - t > 2200 ? 100 : each;
            if (t >= cmdAt)
                for (auto& c : std::exchange(cmds, {})) {
                    if (const size_t p = c.find("@+"); p != c.npos) {
                        size_t e = p + 2;
                        while (e < c.size() && isdigit(u8(c[e]))) e++;
                        c = c.substr(0, p) + std::to_string(int(t) + atoi(c.c_str() + p + 2)) + c.substr(e);
                    }
                    g.serverCommand(c);
                }
            while (g.newestTime() < t + 50 && d.next(f)) {}
            r.waitForFrame();
            wait.push_back(r.stats.presentMs);
            smp.on = true;
            i64 a = nowNs();
            if (styled) applyLook(con, r.set);
            g.peeing = t - d.first > g_pee * 1000;
            g.render(t, each);
            if (static int seen = -1000000; list && g.fights.lastEnd != seen && g.fights.last.shots) {
                seen = g.fights.lastEnd;
                auto& x = g.fights.last;
                logf("ok   %6.1fs  %-20s %3d/%3d %4.0f%%  dealt %3d taken %3d streak %2d mirror %.2f anti %.2f  "
                    "%4.1fs  %s", (seen - d.first) / 1000.0, stripColors(x.opponent).c_str(), x.hits, x.shots,
                    double(x.accuracy()), x.dealt, x.taken, x.streak, double(x.mirror), double(x.anti),
                    double(x.seconds), x.won > 0 ? "won" : x.won < 0 ? "lost" : "-");
                logf("ok           theirs %d/%.0f %.0f%%, %d turns, every %d ms, evenness %.2f, answering %.2f", x.theirHits, double(x.theirShots),
                    double(x.theirAccuracy()), x.turns, x.strafe, double(x.evenness), double(x.follow));
                for (auto& s : dodgeAdvice(x)) logf("ok           %s", s.c_str());
                if (g.lastAim.ok) for (auto& s : aimAdvice(g.lastAim)) logf("ok           %s", s.c_str());
            }
            r.endFrame();
            if (auto i = f.own.find(int(t)); truth && i != f.own.end() && i != f.own.begin()) {
                const PlayerState &p = i->second, &q = std::prev(i)->second;
                const int hits = p.persistant[PERS_HITS] - q.persistant[PERS_HITS];
                bool fired = false;
                for (int k = std::max(q.eventSequence, p.eventSequence - 2); k < p.eventSequence; k++) fired |= (p.events[k & 1] & 255) == 20;
                if (hits > 0) lastHit = t;
                // the opponent's single shots are not in the recording: a miss is a longer silence while they fire
                const bool quiet = theirs && (p.eFlags & i32(EF_FIRING)) && t - lastHit > 70;
                if (p.clientNum == q.clientNum && p.weapon == WP_LIGHTNING && p.pm_type == PM_NORMAL && (hits > 0 || (theirs ? quiet : fired))) {
                    shots[hits > 0]++;
                    touched[hits > 0] += g.underBeam() >= 0;
                }
            }
            if (tally) {
                float s[384 * 2];
                quiet.render(s, 384);
                const int pad = quiet.load("sound/world/jumppad");
                if (const int n = counts[pad]; n != padCount) { logf("  %7.2fs jump pad heard, %d in all", (t - d.first) / 1000.0, n); padCount = n; }
            }
            if (listen) {
                std::vector<float> s(384 * 2);
                quiet.render(s.data(), 384);
                for (float v : s) heard += double(v) * double(v);
            }
            smp.on = false;
            cpu.push_back(nsToMs(nowNs() - a));
            game.push_back(r.stats.gameMs);
            late.push_back(r.stats.delayMs);
            draws += r.stats.draws;
            for (int i = 0; i < 7; i++) pass[i].push_back(r.stats.part[i]);
            gpu.push_back(float(r.stats.gpuMs));
            loops++;
            if (t > d.last) break;
        }
        if (prefix != "-") {
            std::string n = prefix + std::to_string(shot++) + ".png";
            logf("%s %s at %ss", r.capture(n) ? "ok  " : "FAIL", n.c_str(), ts.c_str());
        }
    }
    if (truth) {
        const double yes = 100.0 * touched[1] / std::max(shots[1], 1), no = 100.0 * touched[0] / std::max(shots[0], 1);
        logf("%s beam on the target in %.1f%% of %d hits and %.1f%% of %d misses", yes > 90 && no < (theirs ? 25 : 10) ? "ok  " : "FAIL", yes, shots[1], no, shots[0]);
    }
    if (tally) {
        for (auto& [n, e] : f.speakers)
            logf("  speaker %d at %.0f %.0f %.0f: loop %d '%s', once %d '%s', frame %d, random %d", n, double(e.origin.x), double(e.origin.y), double(e.origin.z),
                e.loopSound, d.parser.gs.cs[size_t(CS_SOUNDS + e.loopSound)].c_str(), e.eventParm, d.parser.gs.cs[size_t(CS_SOUNDS + (e.eventParm & 255))].c_str(), e.frame, e.clientNum);
        logf("%s the jump pad is only heard when somebody uses it", counts.count(-1 - quiet.load("sound/world/jumppad")) ? "FAIL" : "ok  ");
        for (auto& [s, n] : counts) logf("  %6d %s %s", n, s < 0 ? "frames of loop" : "x", quiet.nameOf(s < 0 ? -1 - s : s).c_str());
    }
    if (listen) logf("ok   others: %.1f", heard);
    if (!profile.empty()) smp.stop(profile);
    if (cpu.size() > 100) {
        auto med = [](std::vector<double> v) {
            std::nth_element(v.begin(), v.begin() + long(v.size() / 2), v.end());
            return v[v.size() / 2];
        };
        double all = 0;
        for (size_t i = 60; i < cpu.size(); i++) all += cpu[i] + wait[i];
        logf("ok   %.0f fps: our code %.3f ms (game %.3f), waiting for the card %.3f ms",
            1000 * double(cpu.size() - 60) / all, med(cpu), med(game), med(wait));
        {
            std::vector<double> q(late.begin() + 60, late.end());
            std::sort(q.begin(), q.end());
            logf("ok   mouse read to finished picture: %.3f ms, 99%% under %.3f ms", q[q.size() / 2],
                q[q.size() * 99 / 100]);
        }
        auto mf = [](std::vector<float>& v) {
            std::nth_element(v.begin(), v.begin() + long(v.size() / 2), v.end());
            return double(v[v.size() / 2]);
        };
        logf("ok   %lld draws a frame; on the card: depth %.3f, map %.3f, players %.3f, silhouettes %.3f, glow %.3f, "
            "final picture %.3f, interface %.3f ms", static_cast<long long>(draws / i64(cpu.size())), mf(pass[0]),
            mf(pass[1]), mf(pass[2]), mf(pass[3]), mf(pass[4]), mf(pass[5]), mf(pass[6]));
        std::vector<double> c(cpu.begin() + 60, cpu.end());
        std::sort(c.begin(), c.end());
        std::sort(gpu.begin(), gpu.end());
        auto q = [&](double p) { return c[size_t(double(c.size() - 1) * p)]; };
        logf("ok   %lld frames: CPU p50 %.3f p99 %.3f p99.9 %.3f max %.2f ms, GPU p50 %.3f p99 %.3f ms",
            (long long)loops, q(0.5), q(0.99), q(0.999), c.back(), double(gpu[gpu.size() / 2]),
            double(gpu[gpu.size() * 99 / 100]));
    }
    return 0;
}
