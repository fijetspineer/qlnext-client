// A match without a server, to see and measure what only happens now and then in a real one: power-ups, marks on walls,
// projectiles, lifts, pickups, dying, races and the vote for the next map.
//   test_extras [pictures|-]
#include "game/cgame.h"
#include "game/bytedirs.h"
#include "render/light_atlas.h"
#include "render/pacer.h"
#include <windows.h>
#include <filesystem>
#include <map>

static int fails = 0;
static void check(bool ok, const char* what) { logf("%s %s", ok ? "ok  " : "FAIL", what); fails += !ok; }

static int byteOf(Vec3 n) {
    int b = 0;
    for (int i = 1; i < 162; i++) if (dot(kByteDirs[i], n) > dot(kByteDirs[b], n)) b = i;
    return b;
}

struct Theatre {
    Renderer& r;
    Audio& au;
    Console& con;
    ClientGame& game;
    const Vfs& fs;
    std::string pictures;
    Gamestate gs;
    Map map;
    int time = 10000, num = 0, seq = 0;

    void open(const std::string& name, int gametype, const std::string& more = "") {
        gs = {};
        gs.cs[0] = "\\mapname\\" + name + strf("\\g_gametype\\%d\\sv_hostname\\Check", gametype) + more;
        static const char* models[] = {"keel", "sarge", "visor", "doom", "major", "slash", "xaero", "tankjr", "ranger", "bones"};
        for (int i = 0; i < 10; i++)
            gs.cs[size_t(529 + i)] = strf("n\\player %d\\t\\%d\\model\\%s\\hmodel\\%s\\c1\\4\\c2\\5", i, gametype >= 3 ? 1 + i % 2 : 0, models[i], models[i]);
        map = {};
        map.load(fs, "maps/" + name + ".bsp");
        game.setGamestate(gs);
        time += 1000;
    }

    void picture(const std::string& name) {
        if (pictures.empty()) return;
        r.captureNext(pictures + name + ".png");   // the way the screenshot key does it
        r.endFrame();
        r.finishCapture();
    }
};

// Somewhere with 500 units of open floor ahead, and a wall behind that.
static bool findRoom(const Map& m, Vec3& at, float& yaw) {
    Lexer lx(m.entities);
    std::string k, v;
    std::map<std::string, std::string> e;
    const Vec3 mn{-15, -15, -24}, mx{15, 15, 32};
    float best = -1;
    while (lx.next(k)) {
        if (k == "{") { e.clear(); continue; }
        if (k != "}") { if (lx.next(v)) e[lower(k)] = v; continue; }
        Vec3 o;
        if (!e["classname"].starts_with("info_player") || sscanf(e["origin"].c_str(), "%f %f %f", &o.x, &o.y, &o.z) != 3) continue;
        o.z += 9;
        for (int i = 0; i < 24; i++) {
            const Vec3 f = anglesToAxis({0, float(i) * 15, 0}).f, l = anglesToAxis({0, float(i) * 15, 0}).l;
            Trace a, b, c, d;
            m.trace(a, o, o + f * 900, mn, mx, MASK_PLAYERSOLID);
            const Vec3 mid = o + f * 260;
            m.trace(b, mid, mid + l * 260, mn, mx, MASK_PLAYERSOLID);
            m.trace(c, mid, mid - l * 260, mn, mx, MASK_PLAYERSOLID);
            m.trace(d, mid, mid - Vec3{0, 0, 60}, mn, mx, MASK_PLAYERSOLID);
            if (a.startsolid || a.fraction < 0.35f || a.fraction >= 1 || d.fraction >= 1) continue;
            const float score = std::min(b.fraction, c.fraction) - std::fabs(a.fraction - 0.5f) * 0.4f;
            if (score > best) { best = score; at = o; yaw = float(i) * 15; }
        }
    }
    return best > 0;
}

static Snapshot blank(Theatre& s, Vec3 at, float yaw) {
    Snapshot n;
    n.valid = true;
    n.serverTime = s.time;
    n.messageNum = ++s.num;
    n.ps.commandTime = s.time;
    n.ps.origin = at;
    n.ps.viewangles = {0, yaw, 0};
    n.ps.viewheight = 26;
    n.ps.stats[STAT_HEALTH] = 100;
    n.ps.stats[STAT_MAX_HEALTH] = 100;
    n.ps.stats[STAT_WEAPONS] = 1 << WP_ROCKET | 1 << WP_GAUNTLET;
    n.ps.weapon = WP_ROCKET;
    n.ps.ammo[WP_ROCKET] = 3;
    n.ps.ammo[WP_GAUNTLET] = -1;
    n.ps.speed = 320;
    n.ps.gravity = 800;
    n.ps.groundEntityNum = kEntWorld;
    n.ps.torsoAnim = 11;
    n.ps.legsAnim = 22;
    n.ps.persistant[PERS_ATTACKER] = 3;
    memset(n.areamask, 0, sizeof n.areamask);
    return n;
}

static void scene(Theatre& s) {
    s.open("campgrounds", 0);
    Vec3 at;
    float yaw = 0;
    if (!findRoom(s.map, at, yaw)) { check(false, "a room to stand in"); return; }
    const Axis ax = anglesToAxis({0, yaw, 0});
    Trace wall;
    s.map.trace(wall, at, at + ax.f * 2000, {}, {}, CONTENTS_SOLID);
    static constexpr struct { u32 worn, flags; int generic; } who[9] = {{0, 0, 0}, {PW_INVIS, 0, 0}, {PW_QUAD, 0x1000, 0}, {PW_SUIT | PW_REDFLAG, 0, 0},
        {PW_FROZEN, 0, 2}, {PW_HASTE | PW_BLUEFLAG, 0x8000, 0}, {PW_SPAWN, 0x2000, 0}, {PW_REGEN | PW_NEUTRALFLAG, 0x800, 0}, {PW_INVIS | PW_QUAD, 8, 0}};
    auto fill = [&](Snapshot& n) {
        for (int i = 0; i < 9; i++) {
            EntityState e{};
            e.number = e.clientNum = i + 1;
            e.eType = ET_PLAYER;
            const Vec3 to = at + ax.f * (i < 5 ? 230.0f : 330.0f) + ax.l * (i < 5 ? 150 - float(i) * 75 : 120 - float(i - 5) * 80);
            Trace d;
            s.map.trace(d, to, to - Vec3{0, 0, 200}, {-15, -15, -24}, {15, 15, 32}, MASK_PLAYERSOLID);
            e.pos.trBase = d.startsolid ? to : d.endpos;
            e.apos.trBase = {0, yaw + 180, 0};
            e.pos.trType = e.apos.trType = TR_INTERPOLATE;
            e.weapon = WP_LIGHTNING;
            e.torsoAnim = 11;
            e.legsAnim = i == 5 ? 15 : 22;
            e.powerups = i32(who[i].worn);
            e.eFlags = i32(who[i].flags);
            e.generic1 = who[i].generic;
            e.groundEntityNum = kEntWorld;
            n.entities.push_back(e);
        }
        static constexpr int shots[] = {WP_NAILGUN, WP_PROX, WP_BFG, WP_GRENADE, WP_ROCKET};
        for (int i = 0; i < 6; i++) {
            EntityState e{};
            e.number = 100 + i;
            e.eType = i < 5 ? ET_MISSILE : ET_GRAPPLE;
            e.weapon = i < 5 ? shots[i] : WP_GRAPPLE;
            e.otherEntityNum = 1;
            e.pos.trType = TR_STATIONARY;
            e.pos.trBase = at + ax.f * 120 + ax.l * (50 - float(i) * 20) + Vec3{0, 0, 34};
            e.pos.trDelta = ax.l * 300;
            n.entities.push_back(e);
        }
    };
    for (int i = 0; i < 12; i++) {
        Snapshot n = blank(s, at, yaw);
        fill(n);
        if (i == 6) {   // what hits the floor: rocket, bullets, rail, plasma, and the beam
            int k = 0;
            for (int w : {WP_ROCKET, WP_MACHINEGUN, WP_RAILGUN, WP_PLASMA, WP_LIGHTNING}) {
                EntityState e{};
                e.number = 200 + k;
                e.eType = ET_EVENTS + (w == WP_MACHINEGUN ? 46 : 48);
                e.weapon = w == WP_LIGHTNING ? WP_NONE : w;
                Trace t;
                const Vec3 from = at + ax.f * 170 + ax.l * (30 - float(k) * 45);
                s.map.trace(t, from, from - Vec3{0, 0, 200}, {}, {}, CONTENTS_SOLID);
                e.pos.trBase = t.endpos;
                e.eventParm = byteOf(t.plane.n);
                n.entities.push_back(e);
                k++;
            }
        }
        s.game.addSnapshot(n);
        s.game.render(s.time, 25);
        s.r.endFrame();
        s.time += 25;
    }
    // everything has blown over
    for (int i = 0; i < 60; i++) {
        Snapshot n = blank(s, at, yaw);
        fill(n);
        s.game.addSnapshot(n);
        s.game.render(s.time, 25);
        s.r.endFrame();
        if (i % 8 == 0) Sleep(30);   // textures come in the background
        s.time += 25;
    }
    logf("     %zu marks on the floor", s.game.marks());
    check(s.game.marks() == 4, "every weapon but the lightning gun leaves a mark");
    s.game.render(s.time, 1);
    s.picture("scene");
    // dying
    for (int i = 0; i < 20; i++) {
        Snapshot n = blank(s, at, yaw);
        fill(n);
        n.ps.stats[STAT_HEALTH] = -5;
        n.ps.pm_type = PM_DEAD;
        n.ps.viewheight = -16;
        n.ps.legsAnim = n.ps.torsoAnim = 0;
        s.game.addSnapshot(n);
        s.game.render(s.time, 25);
        s.r.endFrame();
        s.time += 25;
    }
    const float back = dot(at - s.game.view().origin, ax.f), up = s.game.view().origin.z - at.z;
    logf("     seen from %.0f units behind and %.0f up", double(back), double(up));
    check(back > 20 && back < 85 && up > -20 && up < 40, "the dead are seen from behind");
    s.game.render(s.time, 1);
    s.picture("dead");
    // the end of a match
    s.game.serverCommand("cs 705 \"\\map_0\\campgrounds\\title_0\\Campgrounds\\gt_0\\Free For All\\map_1\\bloodrun\\title_1\\Blood Run\\gt_1\\Duel\\map_2\\toxicity\\title_2\\Toxicity\\gt_2\\Clan Arena\"");
    s.game.serverCommand("cs 706 \"\\0\\2\\1\\5\\2\\0\"");
    for (int i = 0; i < 10; i++) {
        Snapshot n = blank(s, at, yaw);
        n.ps.pm_type = PM_INTERMISSION;
        s.game.addSnapshot(n);
        s.game.render(s.time, 25);
        s.r.endFrame();
        Sleep(20);
        s.time += 25;
    }
    check(s.game.mapVoteOpen(), "the vote for the next map is open");
    s.game.mapPick = 2;
    s.game.render(s.time, 1);
    s.picture("vote");
    s.game.serverCommand("cs 707 \"1\"");
    check(!s.game.mapVoteOpen(), "and closes");
}

// A lift goes up and a player stands on it. The server moves both once per update and runs the player's commands in between
// with the lift where it was; what is drawn has to stay on the drawn lift, and nothing may need correcting.
static void lift(Theatre& s) {
    std::string name;
    for (auto n : {"reflux", "theedge", "terminus", "leftbehind", "newcerberon"})
        if (s.fs.exists(std::string("maps/") + n + ".bsp")) { name = n; break; }
    if (name.empty()) { logf("note no map with a lift is installed"); return; }
    s.open(name, 0);
    int model = 0;
    Vec3 top;
    for (size_t i = 0; (i = s.map.entities.find("\"func_plat\"", i)) != std::string::npos && !model; i++) {
        const size_t a = s.map.entities.rfind('{', i), k = s.map.entities.find("\"*", a), e = s.map.entities.find('}', i);
        if (k > e) continue;
        const int m = atoi(s.map.entities.c_str() + k + 2);
        const MapModel& mm = s.map.models[size_t(m)];
        Trace t;
        const Vec3 mid = (mm.mins + mm.maxs) * 0.5f, from{mid.x, mid.y, mm.maxs.z + 60};
        s.map.trace(t, from, from - Vec3{0, 0, 80}, {-15, -15, -24}, {15, 15, 32}, MASK_PLAYERSOLID, m);
        Trace free;
        s.map.trace(free, t.endpos, t.endpos, {-15, -15, -24}, {15, 15, 120}, MASK_PLAYERSOLID);
        if (t.fraction < 1 && !t.startsolid && !free.startsolid) { model = m; top = t.endpos; }
    }
    if (!model) { logf("note %s has no lift to stand on", name.c_str()); return; }
    EntityState plat{};
    plat.number = 300;
    plat.eType = ET_MOVER;
    plat.solid = 0xffffff;
    plat.modelindex = model;
    plat.pos.trType = TR_LINEAR_STOP;
    plat.pos.trTime = s.time + 200;
    plat.pos.trDuration = 1000;
    plat.pos.trDelta = {0, 0, 90};
    PmoveSettings rules;
    PlayerState ps = blank(s, top, 0).ps;
    ps.groundEntityNum = plat.number;
    // the server's side
    auto platZ = [&](double t) { return evalTrajectory(plat.pos, t).z; };
    auto think = [&](const Usercmd& c, double liftAt) {
        Pmove pm;
        pm.ps = &ps;
        pm.cmd = c;
        pm.base = &rules;
        pm.contents = [&](Vec3 p) { return s.map.pointContents(p); };
        pm.trace = [&](Trace& tr, Vec3 a, Vec3 b, Vec3 mn, Vec3 mx, int, u32 mask) {
            s.map.trace(tr, a, b, mn, mx, mask);
            Trace k;
            const Vec3 o{0, 0, platZ(liftAt)};
            s.map.trace(k, a - o, b - o, mn, mx, mask, model);
            if (k.fraction < tr.fraction || k.allsolid) { k.endpos += o; k.entityNum = plat.number; tr = k; }
        };
        pm.run();
    };
    s.game.input = {};
    s.game.input.predict = true;
    std::vector<Usercmd> sent;
    const int start = s.time;
    ps.commandTime = start;
    double worst = 0, moved = 0;
    int corrections = 0, frame = start;
    const float stand = top.z;
    for (int now = start; now < start + 1500; now += 5) {   // five ms a step: a command every 10, an update every 25, 20 ms each way
        if ((now - start) % 10 == 0) {
            Usercmd c;
            c.serverTime = now;
            c.weapon = WP_ROCKET;
            sent.push_back(c);
            s.game.input.cmds.push_back(c);
        }
        for (auto& c : sent) if (c.serverTime <= now - 20 && c.serverTime > ps.commandTime) think(c, frame);
        if ((now - start) % 25 == 0) {
            const float up = platZ(now) - platZ(frame);
            ps.origin.z += up;   // pushed by the lift
            frame = now;
            Snapshot n = blank(s, ps.origin, 0);
            const auto keep = n.ps;
            n.ps = ps;
            n.ps.stats[STAT_HEALTH] = keep.stats[STAT_HEALTH];
            n.serverTime = now;
            n.entities.push_back(plat);
            s.game.addSnapshot(n);
        }
        if (now < start + 60) continue;
        const int before = s.game.stepErrors;
        const double shown = now - 20;   // drawn a little behind the newest update
        s.game.render(shown, 5);
        s.r.endFrame();
        if (now > start + 100) {
            corrections += s.game.stepErrors - before;
            const double off = double(s.game.playerState()->origin.z - stand) - double(platZ(shown));
            worst = std::max(worst, std::fabs(off));
            moved = std::max(moved, double(platZ(shown)));
        }
    }
    logf("     lift of %s: rode %.0f units up, at most %.2f units off it, %d corrections", name.c_str(), moved, worst, corrections);
    check(moved > 60 && worst < 0.6 && corrections < 3, "you stand still on a moving lift");
    s.time = start + 2000;
    s.game.input = {};
}

// Ammunition lies in the way. It has to be gone and heard at once, exactly once, and stay gone when the server agrees.
static void pickup(Theatre& s) {
    s.open("campgrounds", 0);
    Vec3 at;
    float yaw = 0;
    findRoom(s.map, at, yaw);
    std::map<int, int> heard;
    s.au.heard = &heard;
    s.game.input = {};
    s.game.input.predict = true;
    const int start = s.time, shell = s.au.load("sound/misc/am_pkup");
    int first = 0;
    for (int now = start; now < start + 1200; now += 5) {
        const bool gone = now >= start + 200, told = now >= start + 200;
        if ((now - start) % 10 == 0) {
            Usercmd c;
            c.serverTime = now + 50;
            c.weapon = WP_ROCKET;
            s.game.input.cmds.push_back(c);
        }
        if ((now - start) % 25 == 0) {
            Snapshot n = blank(s, at, yaw);
            n.serverTime = now;
            n.ps.commandTime = now - 25;
            EntityState e{};
            e.number = 400;
            e.eType = ET_ITEM;
            e.modelindex = 24;   // rockets
            e.pos.trBase = at;
            if (gone) e.eFlags |= i32(EF_NODRAW);
            n.entities.push_back(e);
            for (int i : {8, 2}) {   // mega health and armour: only the server gives those
                e.number++;
                e.eFlags = 0;
                e.modelindex = i;
                n.entities.push_back(e);
            }
            if (told) {
                n.ps.eventSequence = 1;
                n.ps.events[0] = 15 | 0x100;
                n.ps.eventParms[0] = 24;
            }
            s.game.net.ping = 60;
            s.game.addSnapshot(n);
        }
        s.game.render(now - 20, 5);
        s.r.endFrame();
        if (!first && heard[shell]) first = now - start;
    }
    s.au.heard = nullptr;
    logf("     heard after %d ms, %d times; mega health %d times, armour %d times", first, heard[shell], heard[s.au.load("sound/items/m_health")],
        heard[s.au.load("sound/misc/ar2_pkup")]);
    check(first > 0 && first < 100 && heard[shell] == 1, "ammunition is taken at once and heard once");
    check(!heard[s.au.load("sound/items/m_health")] && !heard[s.au.load("sound/misc/ar2_pkup")], "what people fight over waits for the server");
    s.time = start + 2000;
    s.game.input = {};
}

static void race(Theatre& s) {
    s.open("campgrounds", 2);
    Vec3 at;
    float yaw = 0;
    findRoom(s.map, at, yaw);
    for (int i = 0; i < 30; i++) {
        Snapshot n = blank(s, at, yaw);
        n.ps.ammo[WP_ROCKET] = 0;
        n.ps.damageEvent = i > 26;
        n.ps.damageCount = 20;
        if (i > 26) n.ps.stats[STAT_HEALTH] = 60;
        if (i == 4 || i == 20) {
            EntityState e{};
            e.number = 500 + i;
            e.eType = ET_EVENTS + (i == 4 ? 93 : 94);
            e.clientNum = 0;
            e.time = i == 4 ? s.time : -340;
            e.generic1 = 1;
            n.entities.push_back(e);
        }
        s.game.addSnapshot(n);
        s.game.render(s.time, 25);
        s.r.endFrame();
        s.time += 25;
    }
    s.game.serverCommand("race_info 1 " + std::to_string(s.time - 12345) + " 45678");
    s.con.set("cg_screenDamage", "0x700000C8");
    s.con.set("cg_crosshairHealth", "1");
    s.game.render(s.time, 1);
    s.picture("race");
    s.con.set("cg_screenDamage", "0");
    s.con.set("cg_crosshairHealth", "0");
}

// A map that comes in while the program runs, like one from the Workshop: unknown at first, then there with its own art.
static void latecomer(const std::string& ql) {
    std::error_code ec;
    const std::string shop = ql.substr(0, ql.find("common")) + "workshop/content/282440";
    Vfs fs;
    if (ql.empty() || !fs.mountMore(ql + "/baseq3")) { logf("note the game's own files were not found"); return; }
    std::set<std::string> before;
    for (auto& f : fs.list("maps/", ".bsp")) before.insert(f);
    MaterialLib lib;
    lib.loadScripts(fs);
    Renderer r;
    Console con;
    Audio au;
    au.init(&fs, true);
    if (!r.init(nullptr, 320, 180, &fs, &lib)) return;
    ClientGame game(r, au, con, fs, lib);
    for (auto& e : std::filesystem::directory_iterator(shop, ec)) {
        if (!fs.mountMore(e.path().string())) continue;
        std::string found;
        for (auto& f : fs.list("maps/", ".bsp")) if (!before.count(f)) found = f;
        if (found.empty()) continue;
        lib.loadScripts(fs);
        r.forgetMissing();
        au.forgetMissing();
        const std::string map = found.substr(5, found.size() - 9);
        Gamestate gs;
        gs.cs[0] = "\\mapname\\" + map + "\\g_gametype\\0";
        game.setGamestate(gs);
        logf("     %s came with item %s", map.c_str(), e.path().filename().string().c_str());
        check(game.hasMap() && game.mapError.empty(), "a map that comes in later can be played at once");
        return;
    }
    logf("note no map from the Workshop is installed");
}

// A card that needs `card` ms for a picture and a driver that lets one finished picture wait, as measured on a real one. After a
// picture is done nothing new gets through for 0.08 ms. How old is what your hand did when it is on the screen, and how many a second?
static void pace(double card, bool paced, double& age, double& fps) {
    Pacer p;
    std::vector<double> begins{0, 0}, ends{0, 0}, sents{0, 0};   // of every picture on the card
    double now = 1, sum = 0;
    const int n = 6000;
    size_t told = 1;
    u32 noise = 1;
    for (int k = 2; k < n; k++) {
        noise = noise * 1664525u + 1013904223u;
        const double takes = card * (0.92 + 0.16 * double(noise >> 16) / 65536);
        for (; told + 1 < size_t(k) && ends[told + 1] <= now; told++) p.finished(u32(told + 1), begins[told + 1], ends[told + 1], sents[told + 1], paced);
        if (paced) if (const double t = p.start(u32(k), now - 0.05); t > now) now = t;
        const double read = now, sent = now + 0.006, last = ends[size_t(k) - 1];
        const double begin = sent < last - 0.03 ? last + 0.014 : std::max(last + 0.08, sent + 0.02);
        begins.push_back(begin + (k % 9 ? 0 : 0.05));   // now and then the screen is in the way
        sents.push_back(sent);
        ends.push_back(begins.back() + takes);
        sum += ends.back() - read;
        now = std::max(read + 0.05, begin);   // showing it returns when the card has started
    }
    age = sum / (n - 2);
    fps = 1000 * n / now;
}

static void timing() {
    for (double card : {0.3, 1.0, 4.0}) {
        double a0, f0, a1, f1;
        pace(card, false, a0, f0);
        pace(card, true, a1, f1);
        logf("     %.1f ms a picture: %.2f ms old at %.0f fps, before %.2f ms at %.0f fps", card, a1, f1, a0, f0);
        check(a1 < a0 * 0.8 && f1 > f0 * 0.97, "your hand is read just in time, and the card is never idle for it");
    }
    double a0, f0, a1, f1;
    pace(0.09, false, a0, f0);
    pace(0.09, true, a1, f1);
    check(std::fabs(f1 - f0) < f0 * 0.01, "very short pictures are left alone");
}

static void pages(const Vfs& fs) {   // where the light of a map is kept: every corner on a page, and none for what is not asked for
    for (auto name : {"campgrounds", "thunderstruck"}) {
        Map m;
        if (!m.load(fs, std::string("maps/") + name + ".bsp")) continue;
        std::vector<u32> tris(m.indexes.begin(), m.indexes.end());
        const FacingCorners c = splitByFacing(m, tris);
        std::vector<u8> use(m.surfaces.size(), 0);
        for (size_t i = 0; i < use.size(); i++) use[i] = m.surfaces[i].lightmap >= 0;
        LightAtlas a;
        bool ok = a.build(m, tris, c, use) && a.pages > 0 && a.first.size() == size_t(a.pages) + 1 && a.first.back() == a.corners.size() && a.corners.size() % 3 == 0;
        for (size_t s = 0; s < use.size(); s++)
            for (u32 k = 0; use[s] && k < m.surfaces[s].numIndexes; k++) {
                const u32 v = tris[m.surfaces[s].firstIndex + k], t = tris[m.surfaces[s].firstIndex + k / 3 * 3];
                const auto& p = a.places[v];
                ok &= c.facing[v] == c.facing[t] && p.x > 0 && p.y > 0 && p.x < 1 && p.y < 1 && int(p.page) < a.pages && a.places[t].page == p.page;
            }
        for (auto& q : a.corners) ok &= q.x > -0.01f && q.y > -0.01f && q.x < LightAtlas::kSide + 0.01f && q.y < LightAtlas::kSide + 0.01f && q.facing < 10;
        logf("     %s: %d pieces on %d pages", name, a.pieces, a.pages);
        check(ok, "every piece of the map has a place for its light");
    }
}

int main(int argc, char** argv) {
    huffmanInit();
    timing();
    Vfs fs;
    fs.mountGame(findQuakeLive());
    MaterialLib lib;
    lib.loadScripts(fs);
    Renderer r;
    Console con;
    Audio au;
    au.init(&fs, true);
    au.startOffline(48000);   // no device, but sounds count
    if (!r.init(nullptr, 1280, 720, &fs, &lib)) return 1;
    ClientGame game(r, au, con, fs, lib);
    applyLook(con, r.set);
    Theatre s{r, au, con, game, fs, argc > 1 && std::string(argv[1]) != "-" ? argv[1] : "", {}, {}};
    pages(fs);
    pickup(s);
    lift(s);
    scene(s);
    race(s);
    latecomer(findQuakeLive());
    logf(fails ? "EXTRAS: %d failed" : "EXTRAS: all passed", fails);
    return fails != 0;
}
