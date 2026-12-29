// Connects to a server with the full client, plays a scripted run and reports how well it went.
//   test_live <ip:port> <seconds> [pictures|-] [fps] [viewAhead] [setting=value ...]     run against a local test server
//   With pictures it looks at the nearest player and saves up to four, <pictures>0.png and on.
//   test_live practice:<folder> <seconds> ...          start the client's own practice server and check its rules
//   test_live practice-all:<folder> <seconds> ...      the same with every weapon, changing between them
//   test_live practice-watch:<folder> 0 [pictures|-]   watch the bots there: fire goes on to the next one, jump lets go
// QLNEXT_VIA=<ip:port> in the environment connects through a relay that adds delay, to see how prediction holds up.
#include "game/cgame.h"
#include "net/live.h"
#include "app/practice.h"
#include "game/looks.h"
#include "core/settings.h"
#include <filesystem>
#include <map>

struct Feed : MessageSink {
    ClientGame* g;
    Gamestate gs;
    LiveClient* c;
    int snaps = 0, shown = 0;
    void onGamestate() override { g->setGamestate(gs); c->loaded(); }

    void onServerCommand(int, const std::string& s) override {
        if (s.starts_with("scores") && shown++ < 2) logf("  %s", s.substr(0, 400).c_str());
        g->serverCommand(s);
    }

    void onSnapshot(const Snapshot& s) override { g->addSnapshot(s); snaps++; now = s; }
    Snapshot now;
};

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    std::string ql = findQuakeLive();
    Vfs fs;
    fs.mountGame(ql);
    MaterialLib lib;
    lib.loadScripts(fs);
    Renderer r;
    r.set.textureQuality = 0;
    if (!r.init(nullptr, 1280, 720, &fs, &lib)) return 1;
    auto crc = fs.packCrcs();
    int ok = 0;
    for (auto& c : crc) { u32 k = u32(pakChecksum(c)); ok += k == 0x15a37833 || k == 0x7c1d0d5e; }
    logf("%s pack checksums match the ones retail logs (%d of 2)", ok == 2 ? "ok  " : "FAIL", ok);
    Console con;
    Audio au;
    au.init(&fs, true);
    ClientGame g(r, au, con, fs, lib);
    LiveClient c;
    c.setPaks(crc);
    std::mutex im;
    Vec3 ang, look;
    const std::string pictures = argc > 3 && std::string(argv[3]) != "-" ? argv[3] : "";
    int taken = 0;
    double takenAt = 0;
    for (int i = 6; i < argc; i++) {   // cfg=<file> takes over a whole settings file
        const std::string a = argv[i], k = a.substr(0, a.find('=')), v = a.substr(std::min(a.find('=') + 1, a.size()));
        if (ConfigFile own; k == "cfg" && readConfig(v, own)) {
            upgradeConfig(own, 0.5625f);
            for (auto& [n, x] : own.data.vars) con.set(n, x);
            const int aa = atoi(own.get("r_msaa", "4").c_str());
            r.set.cmaa = aa == 0;
            r.set.msaa = std::max(aa, 1);
            r.applySettings();
        } else
            con.set(k, v);
    }
    applyLook(con, r.set);
    i64 t0 = nowNs();
    // stands in for the input thread
    auto sample = [&](i64 now) {
        double t = double(now - t0) / 1e9;
        std::lock_guard l(im);
        ang.y = float(std::fmod(t * 70, 360.0));
        ang.x = float(std::sin(t) * 10);
        InputSample s;
        s.angles = ang;
        double k = std::fmod(t, 6.0);
        s.forward = k < 5 ? 127 : 0;
        s.right = k > 2 && k < 4 ? 127 : 0;
        s.up = std::fmod(t, 1.4) < 0.25 ? 127 : 0;
        s.buttons = std::fmod(t, 3.0) < 1 ? BUTTON_ATTACK : 0;
        s.weapon = WP_MACHINEGUN;
        if (std::string(argv[1]).starts_with("practice-all:")) {
            static const u8 order[] = {WP_ROCKET, WP_PLASMA, WP_RAILGUN, WP_LIGHTNING, WP_GRENADE, WP_SHOTGUN};
            s.weapon = order[size_t(t / 1.7) % 6];
            s.buttons = std::fmod(t, 0.9) < 0.75 ? BUTTON_ATTACK : 0;
            ang.x = float(std::sin(t)) * 4 - 3;
            s.angles = ang;
        }
        if (std::string(argv[1]).starts_with("practice:")) {
            /* a held button does not fire after a respawn */
            s.weapon = WP_LIGHTNING;
            s.buttons = std::fmod(t, 2.0) < 1.8 ? BUTTON_ATTACK : 0;
            ang.x = 0;
            if (!pictures.empty()) ang = look;
            s.angles = ang;
        }
        return s;
    };
    const std::string where = argv[1];
    const bool watch = where.starts_with("practice-watch:");
    std::atomic<int> held{0};   // for practice-watch: 1 fire, 2 upwards without the button, 4 jump
    c.sampleInput = sample;
    if (watch) c.sampleInput = [&](i64) {
        InputSample s;
        const int h = held;
        s.angles = {5, 40, 0};
        s.up = h & 6 ? 127 : 0;
        s.buttons = (h & 1 ? BUTTON_ATTACK : 0) | (h & 4 ? BUTTON_JUMP : 0) | (h ? BUTTON_ANY : 0);
        return s;
    };
    if (argc > 5) c.viewAhead = float(atof(argv[5]));
    std::atomic<bool> typing{true};
    std::thread keys([&] {
        InputSample was;
        while (typing) {
            const InputSample s = sample(nowNs());
            if (s.forward != was.forward || s.right != was.right || s.up != was.up || s.buttons != was.buttons)
                c.wake();
            was = s;
            sleepUntilNs(nowNs() + 200000);
        }
    });
    AuthTicket tk;
    tk.steamId = 76561197960265729ull;
    tk.ticket.assign(64, 0);
    PracticeServer own;
    const bool all = where.starts_with("practice-all:"), practice = all || watch || where.starts_with("practice:");
    if (std::string why; practice && !own.start(ql, where.substr(where.find(':') + 1), all ? "campgrounds" : "aerowalk",
        all ? 2 : 7, all ? 1 : 3, !all, why)) {
        logf("FAIL %s", why.c_str());
        return 1;
    }
    struct Stop {
        std::atomic<bool>& a;
        std::thread& t;

        ~Stop() {
            a = false;
            if (t.joinable()) t.join();
        }
    } stopKeys{typing, keys};
    const char* via = getenv("QLNEXT_VIA");
    if (!c.connect(via ? via : practice ? PracticeServer::kAddress : where,
        "\\name\\qlnext-test\\rate\\25000\\model\\sarge\\headmodel\\sarge\\handicap\\" + std::string(watch ? "80" : "100") + "\\country\\DE\\color1\\7\\color2\\25\\snaps\\40", tk)) {
        logf("FAIL %s", c.message().c_str());
        return 1;
    }
    std::deque<std::string> trail;
    int dump = 0, dumps = 0, small = 0;
    int aimJumps = 0, turned = 0, shakes = 0, lastDelta = 0, lastFlags = 0;
    Vec3 lastF, lastO, lastMv, lastBody;
    Feed f;
    f.g = &g;
    f.c = &c;
    if (watch) {
        con.set("cg_hudStyle", "1");
        auto run = [&](double ms) {
            for (const i64 end = nowNs() + i64(ms * 1e6); nowNs() < end && c.state() != LinkState::Off; sleepUntilNs(nowNs() + 4000000)) {
                c.drain(f, f.gs);
                if (!g.ready() || c.state() != LinkState::Active) continue;
                g.net.live = g.net.ownServer = true;
                g.input.predict = true;
                g.input.rawAngles = {5, 40, 0};
                const double t = c.serverTime(nowNs());
                g.input.cmds = c.commandsAfter(g.newestTime() > 0 ? int(g.newestTime()) - 1000 : 0, &g.input.subMs);
                g.render(t, 4);
                r.endFrame();
            }
        };
        auto press = [&](int what) { held = what; c.wake(); run(120); held = 0; c.wake(); run(700); };
        auto on = [&] { return bool(f.now.ps.pm_flags & 4096); };
        for (int i = 0; i < 60 && !(g.ready() && c.state() == LinkState::Active && f.snaps > 20); i++) run(500);
        auto playing = [&] { int n = 0; for (auto& p : g.roster()) n += p.team != 3; return n; };
        for (int i = 0; i < 60 && playing() < 3; i++) run(500);   // until some bots are in
        run(1500);
        int bad = 0;
        auto check = [&](bool ok, const std::string& what) { logf("%s %s", ok ? "ok  " : "FAIL", what.c_str()); bad += !ok; };
        check(!on() && f.now.ps.pm_type == PM_SPECTATOR, "a spectator starts out flying");
        press(1);
        const int first = f.now.ps.clientNum;
        check(on(), strf("fire follows a player (%d)", first));
        if (!pictures.empty()) r.capture(pictures + "full.png");
        con.set("cg_hudStyle", "0");
        run(60);
        if (!pictures.empty()) r.capture(pictures + "simple.png");
        press(1);
        check(on() && f.now.ps.clientNum != first, strf("fire again goes on to the next one (%d)", f.now.ps.clientNum));
        press(2);
        check(on(), "going up alone does not let go, which is all this client used to send");
        const Vec3 seen = g.view().origin;
        const int own = f.gs.clientNum;
        held = 4;
        c.wake();
        run(120);
        const Vec3 after = g.view().origin;
        held = 0;
        c.wake();
        run(700);
        check(!on() && f.now.ps.pm_type == PM_SPECTATOR && f.now.ps.clientNum == own, "jump lets go");
        check(length(after - seen) < 160, strf("and the view stays where it was (%.0f units away)", double(length(after - seen))));
        press(1);
        check(on(), "fire follows somebody again");
        for (auto& p : g.roster()) if (p.client == own) check(p.handicap == 80, strf("a handicap of 80 is known by this server's numbers (%s)", infoValue(f.gs.cs[size_t(529 + own)], "hc").c_str()));
        typing = false;
        keys.join();
        c.disconnect();
        logf(bad ? "WATCH: FAILED" : "WATCH: passed");
        return bad;
    }
    double secs = atof(argv[2]), fps = argc > 4 ? atof(argv[4]) : 240;
    std::string last;
    bool joined = false;
    int frames = 0, back = 0, lateFrames = 0;
    double prev = 0;
    std::vector<float> errs;
    int lastErrs = 0;
    Vec3 p0, pv;
    double dist = 0;
    bool have = false;
    std::vector<float> stepv;
    LinkState ls = LinkState::Off;
    while (nsToMs(nowNs() - t0) < secs * 1000) {
        static i64 lastFrame = 0, thisFrame = 0;
        lastFrame = std::exchange(thisFrame, nowNs());
        const i64 fs0 = thisFrame;
        c.drain(f, f.gs);
        if (c.state() != ls) {
            ls = c.state();
            logf("  %.2fs state %d %s", nsToMs(nowNs() - t0) / 1000, int(ls), c.message().c_str());
        }
        if (ls == LinkState::Off) break;
        if (g.ready() && c.state() == LinkState::Active) {
            if (!joined) { joined = true; c.command("team f"); }
            if (frames == int(fps) * 4)
                c.command(
                    "userinfo " "\"\\name\\^2renamed\\rate\\25000\\model\\keel\\headmodel\\keel\\handicap\\100\\country\\se\\color1\\7\\color2\\25\\snaps\\40\"");
            if (frames == int(fps) * 3 || frames == int(fps) * 6)   // the flag, and after it was changed
                for (int i = 529; i < 593; i++)
                    if (infoValue(g.gamestate().cs[size_t(i)], "n").find(frames < int(fps) * 4 ? "qlnext-test" : "renamed") != std::string::npos)
                        logf("  flag: %s", infoValue(g.gamestate().cs[size_t(i)], "c").c_str());
            if (frames == int(fps) * 6 || frames == int(fps * (secs - 1.5))) c.command("score");
            i64 now = nowNs();
            double t = c.serverTime(now);
            if (t < prev) back++;
            if (t > g.newestTime()) lateFrames++;
            prev = t;
            g.input.cmds = c.commandsAfter(g.newestTime() > 0 ? int(g.newestTime()) - 1000 : 0, &g.input.subMs);
            { std::lock_guard l(im); g.input.rawAngles = ang; }
            {
                InputSample s = sample(now);
                auto& u = g.input.live;
                u.forwardmove = s.forward;
                u.rightmove = s.right;
                u.upmove = s.up;
                u.buttons = s.buttons;
                u.weapon = s.weapon;
            }
            g.input.predict = true;
            bool take = false;
            if (!pictures.empty()) {
                const auto& p = f.now.ps;
                const EntityState* best = nullptr;
                float near = 1e9f;
                for (auto& e : f.now.entities)
                    if (const float d = length(e.pos.trBase - p.origin); e.eType == ET_PLAYER && !(e.eFlags & 1) && d < near) { near = d; best = &e; }
                if (best) {
                    const Vec3 a = vecToAngles(best->pos.trBase + Vec3{0, 0, 8} - p.origin - Vec3{0, 0, 26});
                    std::lock_guard l(im);
                    for (int i = 0; i < 2; i++) look[i] = std::remainder(a[i] - shortToAngle(i16(p.delta_angles[i])), 360.0f);
                }
                take = best && near < 700 && p.pm_type == 0 && p.stats[0] > 0 && t - takenAt > 1200 && taken < 4 && frames > 300;
                if (take) takenAt = t;
            }
            auto st = c.stats();
            g.net.live = true;
            g.net.ping = st.ping;
            g.net.loss = st.loss;
            g.net.jitter = st.jitter;
            g.net.interp = st.delay;
            g.net.lead = st.rewind;
            g.render(t, 1000 / fps);
            r.endFrame();
            if (take) r.capture(pictures + std::to_string(taken++) + ".png");
            frames++;
            {
                // flicker watch: aim must only ever turn as fast as the scripted mouse, and the camera must never step
                // backwards along its path
                Vec3 f = g.view().axis.f, o = g.view().origin;
                if (frames > 2) {
                    float turn = rad2deg(std::acos(std::clamp(dot(f, lastF), -1.0f, 1.0f)));
                    const PlayerState* sp = g.playerState();
                    if (turn > 3 + 0.09f * float(nsToMs(fs0 - lastFrame))) {   // the mouse goes on turning while a frame is late
                        if (sp->delta_angles[1] != lastDelta) {
                            turned++;
                            logf("  view turned %.0f degrees by the server at t %.1f (spawn %d, health %d)",
                                double(turn), t, sp->persistant[PERS_SPAWN_COUNT], sp->stats[0]);
                        } else {
                            aimJumps++;
                            logf("  SNAP %.1f degrees at t %.1f, spawn %d, health %d, state %d", double(turn), t,
                                sp->persistant[PERS_SPAWN_COUNT], sp->stats[0], sp->pm_type);
                        }
                    }
                    Vec3 mv = o - lastO;
                    {
                        const PlayerState* q = g.playerState();
                        trail.push_back(
                            strf(
                            "    t %.2f body %.2f %.2f %.2f moved %.2f, cmd %d, sub %.2f, cmds %zu, newest %.0f, flags %x " "time %d", t, double(q->origin.x), double(q->origin.y), double(q->origin.z), double(length(q->origin - lastBody)), q->commandTime, g.input.subMs, g.input.cmds.size(), g.newestTime(), unsigned(q->pm_flags), q->pm_time));
                        if (trail.size() > 14) trail.pop_front();
                        if (dump > 0 && --dump == 0) for (auto& s : trail) logf("%s", s.c_str());
                    }
                    if (length(mv) > 0.4f && length(lastMv) > 0.4f && dot(mv, lastMv) < 0) {
                        const float big = std::max(length(mv), length(lastMv));
                        // a teleporter or a jump pad on the way moves the view, too, and is no fault
                        const PlayerState* p = g.playerState();
                        const bool sent = (p->eFlags ^ lastFlags) & 4 || std::fabs(p->velocity.z) > 320 || g.lastError > 60;
                        if (big > 2.5f && big < 200 && !sent)
                            shakes++;
                        else
                            small++;
                        if (big > 2.5f && !dump && dumps++ < 2) dump = 5;
                        if (big > 2.5f && shakes < 14) {
                            const PlayerState* q = g.playerState();
                            logf(
                                "  reversal %.2f then %.2f units (body %.2f %.2f %.2f, eye %.2f), t %.1f, sub %.2f, ground %d, " "vel %.0f %.0f %.0f, last correction %.2f, spawn %d, tele %d", double(length(lastMv)), double(length(mv)), double(q->origin.x - lastBody.x), double(q->origin.y - lastBody.y), double(q->origin.z - lastBody.z), double(mv.z), t, g.input.subMs, q->groundEntityNum, double(q->velocity.x), double(q->velocity.y), double(q->velocity.z), double(g.lastError), q->persistant[4], q->eFlags & 4);
                        }
                    }
                    lastMv = mv;
                }
                if (g.playerState()) lastFlags = g.playerState()->eFlags;
                lastF = f;
                lastO = o;
                if (g.playerState()) lastBody = g.playerState()->origin;
                if (g.playerState()) lastDelta = g.playerState()->delta_angles[1];
            }
            if (const PlayerState* ps = g.playerState()) {
                if (g.stepErrors != lastErrs) { lastErrs = g.stepErrors; errs.push_back(g.lastError); }
                if (have && ps->pm_type == PM_NORMAL) {
                    float d = length(ps->origin - pv);
                    if (d < 60) { dist += double(d); stepv.push_back(d); }
                }
                pv = ps->origin;
                have = true;
            }
        }
        sleepUntilNs(fs0 + i64(1e9 / fps));
    }
    logf(
        "flicker: %d frames with the aim snapped away, %d camera jumps, %d tiny pushes from contact, %d " "turns made by the server (spawns), in %d frames", aimJumps, shakes, small, turned, frames);
    auto rs = g.roster();
    int listed = 0;
    for (auto& p : rs) listed += p.ping >= 0;
    logf("%s scoreboard lists %d of %zu players", listed == int(rs.size()) ? "ok  " : "FAIL", listed, rs.size());
    const bool board = listed == int(rs.size());
    auto st = c.stats();
    std::sort(errs.begin(), errs.end());
    logf(
        "state %d, %d snapshots, %d frames, %d commands in %d packets, ping %d ms, loss %.1f%%, jitter " "%.2f ms, view delay %.1f ms (enemies %.1f ms earlier, server looks back %.0f ms), key to " "network %.2f ms", int(c.state()), f.snaps, frames, st.commands, st.packetsOut, st.ping, double(st.loss), double(st.jitter), double(st.delay), double(st.ahead), double(st.rewind), double(st.keyMs));
    typing = false;
    keys.join();
    const PlayerState* ps = g.playerState();
    if (ps)
        logf("player: type %d health %d weapon %d at %.0f %.0f %.0f, travelled %.0f units", ps->pm_type, ps->stats[0],
            ps->weapon, double(ps->origin.x), double(ps->origin.y), double(ps->origin.z), dist);
    logf(
        "prediction: %zu corrections over 0.1 units (median %.2f, worst %.2f); time ran backwards %d " "times, %d frames past newest data", errs.size(), errs.empty() ? 0 : double(errs[errs.size() / 2]), errs.empty() ? 0 : double(errs.back()), back, lateFrames);
    {
        auto& q = g.guessStats;
        logf("lightning shots seen by the server: %d, hits %d", g.fights.totalShots, g.fights.totalHits);
        logf(
            "instant hits: %d confirmed by the server, %d not, %d it saw but we did not; heard %.0f ms " "before the server's answer", q.right, q.wrong, q.missed, q.right ? q.lead / q.right : 0.0);
    }
    {
        // own weapon, steps and ammo are worked out here; the server's state for the same command has to match
        auto& q = g.predictStats;
        const int bad = std::max({q.weapon, q.steps, q.ammo});
        logf("%s own actions predicted: %d states compared, %d differ in weapon, %d in steps, %d in ammo",
            q.checked > 50 && bad * 20 < q.checked ? "ok  " : "FAIL", q.checked, q.weapon, q.steps, q.ammo);
    }
    if (all) {
        auto& q = g.predictStats;
        logf("%s own projectiles: %d fired, %d taken over from the server, shown %.0f ms earlier than it "
            "sends them, at most %.1f " "units apart at that moment (the rest hit a wall before the server sent them); %d rail beams at " "once; %d jump pads", q.taken >= 3 && q.off < 60 && q.rails > 0 ? "ok  " : "FAIL", q.shots, q.taken, q.taken ? double(q.ahead) / q.taken : 0.0, double(q.off), q.rails, q.padUsed);
    }
    bool good = f.snaps > secs * 20 && dist > 300 && (!pictures.empty() || (aimJumps <= 2 && shakes == 0)) && board;
    {
        bool named = false;
        for (auto& p : rs) named |= stripColors(p.name) == "renamed";
        logf("%s a new nickname reaches the server", named ? "ok  " : "FAIL");
        good &= named;
    }
    if (practice && !all && ps) {
        const int w = ps->stats[STAT_WEAPONS];
        const bool only = (w & (1 << WP_LIGHTNING)) && !(w & ~(1 << WP_LIGHTNING | 1 << WP_GAUNTLET));
        logf("%s practice gives only the lightning gun (weapons %x, ammo %d), %zu players", only ? "ok  " : "FAIL", w,
            ps->ammo[WP_LIGHTNING], rs.size());
        good &= only && rs.size() > 2;
    }
    c.disconnect();
    logf(good ? "LIVE: passed" : "LIVE: FAILED");
    return !good;
}
