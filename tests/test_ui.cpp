// Interface tests without a window or a network: config import, fight statistics, and every menu page rendered
// offscreen and clicked through.   test_ui <workdir> [outPrefix] [WxH] [pages|clicks|styles|pickers|presets|export]
// "pages" and "clicks" are the two halves, to run side by side in different folders; without a word both run.
#include "ui/menu.h"
#include "game/looks.h"
#include "audio/audio.h"
#include <windows.h>
#include <filesystem>
#include <fstream>
namespace stdfs = std::filesystem;

static int fails = 0;
static void check(bool ok, const char* what) { logf("%s %s", ok ? "ok  " : "FAIL", what); fails += !ok; }

static void testConfigs(const std::string& dir, Console& con) {
    const std::string p = dir + "/sample.cfg";
    {
        std::ofstream f(p);
        f
            << "// a comment\nunbindall\nbind w \"+forward\"\nbind MOUSE4 \"weapon 6; say_team \"\"\nbind x " "\"exec other\"\nseta sensitivity \"1.75\"\nseta r_fullbright \"1\"\nset r_mapOverBrightCap " "190\nseta cg_enemyHeadColor \"0x00ff00ff\"\nseta com_maxfps \"250\"\nseta cg_playerLean " "\"1\"\nseta cg_speedometer \"1\"\nseta password \"secret\"\nseta rconPassword \"secret\"\nseta " "cg_noSuchThing \"5\"\nseta s_volume \"0.3\"\nseta r_enableBloom \"1\"\nseta r_enablePostProcess " "\"0\"\ncg_fov 110\nquit\nconnect 1.2.3.4\n";
    }
    ConfigFile c;
    check(loadConfig(p, con, c), "config file is read");
    check(c.data.binds.size() == 3 && c.data.binds["W"] == "+forward", "binds are found");
    check(c.get("cg_fov") == "110", "settings without set are found");
    con.set("com_maxfps", "0");
    con.set("password", "");
    con.set("cg_fov", "100");
    con.set("sensitivity", "3");
    con.set("s_volume", "0.5");
    con.set("cg_playerLean", "0");
    con.binds.clear();
    con.bind("f", "+zoom");
    importConfig(c, PART_VIDEO | PART_GAME, con);   // Quake Live file
    check(con.find("cg_fov")->i == 110 && con.find("r_fullbright")->i == 1 && con.find("r_mapOverBrightCap")->i == 190,
        "chosen parts are imported");
    check(con.find("sensitivity")->f == 3 && con.find("s_volume")->f == 0.5f && con.binding("w").empty(),
        "other parts are left alone");
    check(con.find("r_bloom")->i == 0, "bloom follows the post-processing switch");
    const auto before = con.state();
    importConfig(c, PART_ALL, con);
    check(con.find("sensitivity")->f == 1.75f && con.binding("w") == "+forward" && !con.binding("ESCAPE").empty(),
        "full import");
    check(con.find("com_maxfps")->i == 0 && con.find("password")->value.empty() && con.find("cg_playerLean")->i == 0
        && con.find("cg_speedometer")->i == 0, "machine settings, passwords and the speed display are never imported");
    con.restore(before);
    check(con.find("sensitivity")->f == 3 && con.binding("f") == "+zoom" && con.binding("w").empty(),
        "undo restores settings and binds");
    check(!loadConfig(dir + "/missing.cfg", con, c), "a missing file is refused");
}

static void testCrosshairUpgrade() {
    // {what a file of 0.18 had, the shape, its size}
    static const struct { std::map<std::string, std::string> v; const char *shape, *size; } was[] = {
        {{{"cg_crosshairtype", "0"}, {"cg_drawcrosshair", "7"}, {"cg_crosshairsize", "28"}}, "7", "28"},
        {{{"cg_crosshairtype", "1"}, {"cg_chlength", "0"}, {"cg_chgap", "0"}, {"cg_chdot", "7"}, {"cg_chsquare", "2"}}, "31", "35"},
        {{{"cg_crosshairtype", "1"}, {"cg_chlength", "0"}, {"cg_chdot", "4"}}, "30", "20"},
        {{{"cg_crosshairtype", "1"}, {"cg_chlength", "8"}, {"cg_chgap", "4"}, {"cg_chdot", "0"}}, "32", "32"},
        {{{"cg_crosshairtype", "1"}, {"cg_chtop", "0"}}, "33", "32"},
        {{{"cg_crosshairtype", "1"}, {"cg_chrotate", "45"}}, "34", "32"},
        {{{"cg_crosshairtype", "1"}, {"cg_chlength", "0"}, {"cg_chcircle", "14"}}, "35", "33"},
        {{{"cg_crosshairtype", "1"}, {"cg_chlength", "0"}, {"cg_chsquare", "12"}, {"cg_chsquareopen", "0.6"}, {"cg_chdot", "2"}}, "37", "35"},
        {{{"cg_crosshairtype", "1"}, {"cg_chlength", "0"}, {"cg_chsquare", "9"}, {"cg_chrotate", "45"}, {"cg_chdot", "2"}}, "38", "47"}
    };
    int wrong = 0;
    for (auto& w : was) {
        ConfigFile c;
        c.version = 8;
        c.data.vars = w.v;
        c.data.vars["cg_chatbeep"] = "1";
        c.data.vars["w_lg_crosshair"] = "QX1 L0 G4 T2 O1 D4 C0 R0 U1 A100 #00FF66";
        c.data.vars["w_rg_crosshair"] = "QX1 I9 S30 A100 #00FF66";
        c.data.own["cg_crosshairhitstyle"] = "4";
        upgradeConfig(c, 0.5625f);
        const bool ok = c.get("cg_drawcrosshair") == w.shape && c.get("cg_crosshairsize") == w.size && c.get("w_lg_crosshair") == "30"
            && c.get("w_rg_crosshair") == "9" && c.get("cg_chatbeep") == "1" && !c.data.vars.count("cg_chlength")
            && c.data.own["cg_crosshairhitstyle"] == "1";
        if (!ok) logf("     shape %s size %s instead of %s %s", c.get("cg_drawcrosshair").c_str(), c.get("cg_crosshairsize").c_str(), w.shape, w.size);
        wrong += !ok;
    }
    check(!wrong, "crosshairs of older versions keep their shape and size");
}

// A match without a server: people with and without a Steam profile, and somebody standing in two jump pads at once.
static Gamestate sampleMatch(const std::string& map, int players) {
    Gamestate g;
    g.cs[0] = "\\mapname\\" + map + "\\g_gametype\\0\\g_startingHealth\\200\\sv_hostname\\^3Vampiric LG^7 arena";
    static const char* models[] = {"keel", "sarge", "visor", "doom", "major", "slash", "xaero", "tankjr"};
    for (int i = 0; i < players; i++) {   // the first has a handicap of 80, the third one of 57, the fifth is a bot with less health
        const bool bot = i % 5 == 4;
        g.cs[size_t(529 + i)] = strf("n\\^%dplayer %d^7\\t\\%d\\model\\%s\\hmodel\\%s\\c1\\4\\c2\\5\\hc\\%d%s\\st\\%s", 1 + i % 7, i,
            i > players - 4 ? 3 : 0, models[i % 8], models[i % 8], i == 0 ? 160 : i == 2 ? int(57 / 100.0 * 200) : bot ? 180 : 200, bot ? "\\skill\\3" : "",
            bot ? "0" : std::to_string(76561197960265729ull + u64(i)).c_str());
    }
    return g;
}

static void testPads(ClientGame& game, const Vfs& fs) {
    if (!fs.exists("maps/longestyard.bsp")) { logf("note longestyard is not installed, overlapping jump pads were not tested"); return; }
    game.setGamestate(sampleMatch("longestyard", 2));
    Map m;
    m.load(fs, "maps/longestyard.bsp");
    std::vector<int> pads;
    for (size_t i = 0; (i = m.entities.find("\"trigger_push\"", i)) != std::string::npos; i++) {
        const size_t a = m.entities.rfind('{', i), e = m.entities.find('}', i), k = m.entities.find("\"*", a);
        if (k < e) pads.push_back(atoi(m.entities.c_str() + k + 2));
    }
    Vec3 at;
    int a = 0, b = 0;
    for (int x : pads)
        for (int y : pads) {
            const auto &p = m.models[size_t(x)], &q = m.models[size_t(y)];
            Vec3 lo, hi;
            bool both = x < y;
            for (int j = 0; j < 3; j++) {
                lo[j] = std::max(p.mins[j], q.mins[j]);
                hi[j] = std::min(p.maxs[j], q.maxs[j]);
                both &= lo[j] - (j == 2 ? 24.0f : 12.0f) < hi[j] + 12;
            }
            for (int k = 0; both && !a && k < 1000; k++) {   // their brushes need not fill the boxes: try places until both are touched
                const Vec3 o = (lo + hi) * 0.5f + Vec3{float(k % 10) * 10 - 45, float(k / 10 % 10) * 10 - 45, float(k / 100) * 8 - 10};
                Trace p1, p2;
                m.trace(p1, o, o, {-15, -15, -24}, {15, 15, 32}, ~0u, x);
                m.trace(p2, o, o, {-15, -15, -24}, {15, 15, 32}, ~0u, y);
                if (p1.startsolid && p2.startsolid) { a = x; b = y; at = o; }
            }
        }
    auto snap = [&](int time) {
        Snapshot s;
        s.serverTime = time;
        s.messageNum = time;
        s.ps.commandTime = time;
        s.ps.origin = at;
        s.ps.stats[STAT_HEALTH] = 100;
        s.ps.viewheight = 26;
        for (int k : {a, b}) {
            EntityState e;
            e.number = 100 + k;
            e.eType = 8;
            e.solid = 0xffffff;
            e.modelindex = k;
            e.origin2 = {0, 0, 1};   // too weak to leave it again
            s.entities.push_back(e);
        }
        return s;
    };
    if (!a) logf("     no overlapping pads among %zu", pads.size());
    const auto was = game.predictStats;
    for (int time = 1000; time < 1800; time += 8) {   // the server is always as far as we are and forgets the contact
        game.addSnapshot(snap(time));
        game.input.predict = true;
        Usercmd c;
        c.serverTime = time + 4;
        game.input.cmds.push_back(c);
        game.render(time, 8);
    }
    logf("     two pads touched for 0.8 s: %d contacts, heard %d times", game.predictStats.padUsed - was.padUsed, game.predictStats.padHeard - was.padHeard);
    check(a && game.predictStats.padHeard - was.padHeard == 1, "a jump pad is heard once");
    game.input = {};
    game.leaveGame();
}

static void testVitals() {
    Vital v;
    double t = 1000;
    auto run = [&](int value, double ms) { for (double e = t + ms; t < e; t += 4) v.step(value, t); };
    run(200, 100);
    check(v.then == 200 && v.hit == 0, "a new life starts without red or green");
    run(194, 50);
    const float small = v.hit;
    for (int i = 1; i < 10; i++) run(194 - i * 6, 50);
    check(v.now == 140 && v.then == 200, "what a beam took is red");
    run(140, 2000);
    check(v.then == 140 && v.hit == 0, "for a second");
    run(60, 4);
    check(v.hit > small * 3, "a rocket shows more than one beam hit");
    run(60, 2000);
    run(110, 100);
    check(v.then == 60, "a pickup shows what it gave");
    run(110, 2000);
    v.step(109, t, true);
    check(v.then == 109 && v.hit == 0, "health above 100 wearing off is not a hit");
    run(100, 50);
    run(130, 50);
    check(v.then == 109 && v.now == 130, "with both, only the difference counts");
    {   // the view stays put over hundreds of lives, wherever the server's angle has wandered to
        float own = 0, worst = 0;
        int delta = 0;
        for (int life = 0; life < 600; life++) {
            delta = i16(-angleToShort(own));
            for (int k = 0; k < 40; k++) {
                const float was = std::remainder(own + shortToAngle(delta), 360.0f);
                own = limitPitch(own - 0.3f, shortToAngle(delta));
                worst = std::max(worst, std::fabs(std::remainder(own + shortToAngle(delta), 360.0f) - was));
            }
        }
        check(worst < 0.4f, "the view never jumps, however often you die");
        check(std::fabs(std::remainder(limitPitch(200, 0), 360.0f) + 87.88f) < 0.01f && std::fabs(limitPitch(95, 0) - 87.88f) < 0.01f, "and stops at the top and bottom");
    }
    check(survives(50, 200) == 150 && survives(100, 50) == 150 && usefulArmor(10, 100) == 20, "armour counts as far as it helps");
}

// The settings file while the program runs: every change ends up in it, whatever else happens to the file.
static void testStore(const std::string& dir) {
    const std::string p = dir + "/store.cfg";
    std::error_code ec;
    stdfs::remove(p, ec);
    auto fresh = [] {
        auto c = std::make_unique<Console>();
        registerGameVars(*c);
        for (auto n : {"sensitivity", "r_msaa", "name", "ui_recent", "com_maxfps"}) c->cvar(n, "3");
        c->cvar("password", "", "", false);
        return c;
    };
    auto settle = [](SettingsStore& s, Console& c) {
        bool in = false;
        for (int i = 0; i < 90; i++) { in |= s.tick(c, nowNs()); Sleep(10); }
        return in;
    };
    auto a = fresh();
    SettingsStore sa;
    sa.path = p;
    ConfigFile was;
    check(!sa.load(*a, was), "a new start has no settings file");
    a->set("sensitivity", "1.25");
    a->set("password", "secret");
    a->bind("mouse4", "+zoom");
    settle(sa, *a);
    ConfigFile f;
    {   // the hit colour used to fade for this long, now it is held: old values start over at none
        ConfigFile old;
        old.version = 9;
        old.data.vars["cg_crosshairhittime"] = old.data.own["cg_crosshairhittime"] = "90";
        upgradeConfig(old, 0.5625f);
        check(!old.data.vars.count("cg_crosshairhittime") && !old.data.own.count("cg_crosshairhittime"), "an old hit fade time is dropped");
    }
    check(readConfig(p, f) && f.get("sensitivity") == "1.25" && f.data.binds["MOUSE4"] == "+zoom" && f.version == kConfigVersion
        && !f.data.vars.count("password"), "a change is saved without closing the program, passwords are not");
    int odd = 0;
    for (auto& [k, n] : a->names()) if (k != "password" && !settingPart(k)) { odd++; logf("no section: %s", n.c_str()); }
    check(!odd && f.data.vars.size() + 1 >= a->names().size(), "every setting is in the file and has a section");
    // two programs, and an editor, at the same time
    auto b = fresh();
    SettingsStore sb;
    sb.path = p;
    check(sb.load(*b, was), "a second program reads the same file");
    for (auto& [k, v] : was.data.vars) b->set(k, v);
    b->setBinds(was.data.binds);
    b->set("cg_fov", "111");
    a->set("cg_zoomfov", "44");
    settle(sa, *a);
    settle(sb, *b);
    {
        std::ofstream o(p, std::ios::app);
        o << "seta r_msaa \"8\"\nseta newer_thing \"5\"\n";
    }
    sa.reread();
    const bool in = settle(sa, *a);
    a->set("cg_drawGun", "0");
    settle(sa, *a);
    readConfig(p, f);
    check(in && a->find(std::string("cg_fov"))->i == 111 && a->find(std::string("r_msaa"))->i == 8, "changes from outside come in");
    check(f.get("cg_fov") == "111" && f.get("cg_zoomfov") == "44" && f.get("cg_drawgun") == "0" && f.get("newer_thing") == "5"
        && f.get("sensitivity") == "1.25", "and nobody's changes are lost");
    // a saved config brings everything back, also what was at its default
    a->set("ui_recent", "1.2.3.4");
    check(saveConfig(*a, dir + "/kept.cfg") && readConfig(dir + "/kept.cfg", f) && !f.data.vars.count("ui_recent"),
        "a saved config leaves out servers you were on");
    a->set("r_bloom", "1");
    a->set("r_msaa", "2");
    a->set("sensitivity", "9");
    importConfig(f, PART_ALL, *a);
    check(a->find(std::string("r_bloom"))->i == 0 && a->find(std::string("r_msaa"))->i == 8 && a->find(std::string("sensitivity"))->f == 1.25f,
        "loading it restores all of them");
}

static void testFights(const std::string& dir) {
    FightTracker f;
    f.path = dir + "/history.csv";
    std::error_code ec;
    stdfs::remove(f.path, ec);
    f.map = "thunderstruck";
    f.nameOf = [](int c) { return c == 3 ? std::string("^2some,one") : "x"; };
    int t = 1000;
    auto step = [&](int shots, int hits, int dmg, int taken, float myV, float hisV) {
        FightTracker::Step s;
        s.time = t += 25;
        s.shots = shots;
        s.hits = hits;
        s.damage = dmg;
        s.taken = taken;
        s.target = 3;
        s.attacker = 3;
        s.pos = {0, 0, 0};
        s.vel = {0, myV, 0};
        s.targetPos = {300, 0, 0};
        s.targetVel = {0, hisV, 0};
        s.targetSeen = true;
        f.step(s, true);
    };
    step(1, 0, 0, 0, 0, 0);
    step(0, 0, 0, 0, 0, 0);
    for (int i = 0; i < 20; i++) step(1, 1, 6, 0, 300, 300);
    for (int i = 0; i < 19; i++) step(1, 0, 0, 6, 300, -300);
    f.death(3, 0, 0);
    step(0, 0, 0, 0, 0, 0);
    check(f.log().size() == 1 && !f.active(), "a kill ends the fight");
    auto& x = f.log().back();
    check(x.shots == 40 && x.hits == 20 && std::fabs(x.accuracy() - 50) < 0.01f,
        "accuracy counts the misses before the first hit");
    check(x.dealt == 120 && x.taken == 114 && x.streak == 20 && x.won == 1, "damage, streak and result");
    check(std::fabs(x.mirror - 0.5f) < 0.06f && std::fabs(x.anti - 0.47f) < 0.06f, "mirror and anti-mirror shares");
    for (int i = 0; i < 20; i++) step(1, i & 1, 0, 0, 0, 0);
    t += 4000;
    step(0, 0, 0, 0, 0, 0);
    check(f.log().size() == 2 && f.log().back().won == 0, "silence ends a fight without a winner");
    step(5, 5, 30, 0, 0, 0);
    f.death(0, 3, 0);
    step(0, 0, 0, 0, 0, 0);
    check(f.log().size() == 2, "short scraps are not recorded");
    f.saved();
    FightTracker g;
    g.path = f.path;
    g.load();
    check(g.log().size() == 2 && g.log()[0].hits == 20 && g.log()[0].map == "thunderstruck"
        && g.log()[0].opponent == "^2some one", "history survives a restart");
    auto row = [](const char* name, u64 id) { LgFight r; r.when = 1; r.opponent = name; r.steam = id; r.shots = 20; return r; };
    g.restore({row("old", 0), row("^1Old", 71), row("new", 71), row("same", 72), row("same", 73), row("same", 0), row("bot", 0)});
    FightTracker h;
    h.path = g.path;
    h.load();
    check(h.accounts() == std::vector<u64>{71, 71, 71, 72, 73, 0, 0}, "opponents are known by their account, old fights by a name only one had");
}

// Names by account: written down, found again, aliases that make one person of several accounts.
static void testNames(const std::string& dir) {
    const auto past = parseSteamNames(R"([{"newname":"an \"old\" one\/","timechanged":"22 Mar, 2023 @ 1:30pm"},)"
        R"({"newname":"\u00e4\ud83d\ude00","timechanged":"3 Feb @ 9:01am"},{"newname":"newname\":\"x","timechanged":"?"}])", 2026);
    auto year = [](i64 t) { const time_t v = time_t(t); return localtime(&v)->tm_year + 1900; };
    check(past.size() == 3 && past[0].name == "an \"old\" one/" && year(past[0].at) == 2023 && past[1].name == "\xc3\xa4\xf0\x9f\x98\x80"
        && year(past[1].at) == 2026 && past[2].name == "newname\":\"x" && !past[2].at, "Steam's list of earlier names");
    check(parseSteamNames("[]", 2026).empty() && parseSteamNames("<html>\"newname\":\"no\"", 2026).empty(), "no names where there are none");
    const u64 a = 76561197960265729ull, b = a + 1, c = a + 2, me = a + 3;
    const i64 t = 1766000000, day = 86400;
    const std::string file = dir + "/names.txt";
    std::error_code ec;
    stdfs::remove(file, ec);
    {
        Names n;
        n.self = me;
        check(!n.open(file), "there is no file of names yet");
        n.seen(a, "^1first", t);
        n.seen(a, "second  one ", t + 5 * day);
        n.seen(a, "^3first", t + 9 * day);
        n.seen(b, "somebody\telse", t);
        n.seen(b, "second  one", t);
        n.seen(0, "a bot", t);
        n.seen(me, "myself", t);
        n.setAlias(b, "  The ^2Twin ");
        n.setAlias(me, "never");
        for (int i = 0; i < 40; i++) n.seen(c, strf("name %d", i), t + i * 60);
    }   // the end of the program writes what is left
    check(!stdfs::exists(file + ".new", ec), "nothing half written is left");
    Names n;
    n.self = me;
    check(n.open(file), "the file of names is there");
    const auto* p = n.find(a);
    check(p && p->names.size() == 2 && p->names[0].text == "^3first" && p->names[1].text == "second  one" && p->names[0].last > p->names[1].last
        && p->names[0].first < p->names[1].first, "names come back, the latest first, other colours are no other name");
    check(!n.find(0) && !n.find(me) && n.find(b) && n.find(b)->names.size() == 2 && n.find(b)->names[0].text == "somebody else", "no bots, not yourself, one line each");
    check(n.find(c) && n.find(c)->names.size() == 24 && n.find(c)->names[0].text == "name 39", "a long list keeps the latest");
    check(n.called(b, "x") == "The ^2Twin" && n.called(a, "x") == "x" && n.called(me, "x") == "x", "an alias is shown, yours never");
    u32 seen = 0;
    check(n.changed(seen) && !n.changed(seen), "nothing changed twice");
    n.setAlias(a, "the twin");
    check(n.changed(seen) && n.alike(a) == std::vector<u64>{b} && n.key(a, "") == n.key(b, "") && n.key(c, "") != n.key(a, ""), "one alias, one person");
    n.setAlias(b, "");
    check(n.alike(a).empty() && n.alias(b).empty(),
        "without the alias they are two again");
    n.stop();
    std::ifstream f(file);
    std::string all((std::istreambuf_iterator<char>(f)), {});
    check(all.find("alias\tthe twin") != all.npos && all.find("Twin") == all.npos, "and the file says so");
}

// Somebody strafes with random reversals and the beam follows a fixed time late. The report has to say exactly that.
// moves: you strafe as well, every 200 ms, and your hand knows about that at once.
static AimReport followLate(int late, bool moves = false, float high = 0) {
    AimRecorder rec;
    Vec3 eye{0, 0, 26};
    float own = 0;
    std::vector<float> path;
    float y = 0, speed = 0;
    int dir = 1, turnAt = 0;
    u32 rng = 7;
    for (int t = 0; t < 40000; t += 4) {
        if (t >= turnAt || (std::fabs(y) > 220 && y * float(dir) > 0)) {
            dir = -dir;
            rng = rng * 1664525u + 1013904223u;
            turnAt = t + 200 + int((rng >> 16) % 500);
        }
        speed += std::clamp(float(dir) * 320 - speed, -13.0f, 13.0f);
        y += speed * 0.004f;
        path.push_back(y);
        if (moves) {
            own += std::clamp((t / 200 % 2 ? 320.0f : -320.0f) - own, -13.0f, 13.0f);
            eye.y += own * 0.004f;
        }
        const Vec3 real{300, y, 0}, aim = Vec3{300, path[path.size() - 1 - std::min(path.size() - 1, size_t(late / 4))],
            4 + high};
        const Vec3 beam = normalize(aim - eye);
        rec.sample(t, eye, beam, real, {0, own, 0}, {0, speed, 0});
        if (t % 48 == 0) rec.shot(ClientGame::rayPlayer(eye, beam, 768, real, 32) >= 0);
    }
    return rec.report();
}

static int hitsIn(const AimReport& r) {
    int n = 0;
    for (auto& s : r.shots) n += s.hit;
    return n;
}

static void testAim() {
    const AimReport a = followLate(0), b = followLate(128), c = followLate(128, true), d = followLate(0, false, 12), e = followLate(0, false, 44);
    logf("     on time: %d of %d hit, %.1f units behind; 128 ms late: %d hit, %.1f behind, answers after %d ms, while strafing after %d ms", hitsIn(a),
        int(a.shots.size()), double(a.behind), hitsIn(b), double(b.behind), b.answer, c.answer);
    check(a.ok && hitsIn(a) == int(a.shots.size()) && std::fabs(a.behind) < 0.5f, "aim report: a perfect hand");
    check(b.ok && hitsIn(b) < hitsIn(a) * 3 / 4 && b.behind > 4 && std::abs(b.answer - 128) <= 16,
        "aim report: a late hand is measured as late");
    check(std::abs(c.answer - 128) <= 16, "your own strafes do not make it look quicker");
    check(!d.lift && e.lift < 0 && e.better > e.now + 20, "aiming higher or lower is only mentioned when it would have hit more");
}

// The original's animation code as it was written, in whole milliseconds and 16-bit angles. Ours has to give the same
// picture for the same input.
namespace original {
    struct LerpFrame {
        int oldFrame, oldFrameTime, frame, frameTime;
        float backlerp, yawAngle;
        bool yawing;
        float pitchAngle;
        bool pitching;
        int animationNumber, animationTime;
    };
    using Anims = std::vector<std::array<int, 5>>;
    static int now, frametime;
    static float mod(float a) { return float(360.0 / 65536 * double(int(double(a) * (65536 / 360.0)) & 65535)); }

    static float subtract(float a, float b) {
        float d = a - b;
        while (d > 180) d -= 360;
        while (d < -180) d += 360;
        return d;
    }

    static void run(const Anims& an, LerpFrame& lf, int number) {
        const auto& a = an[size_t(number & 127)];
        if (number != lf.animationNumber) {
            lf.animationNumber = number;
            lf.animationTime = lf.frameTime + a[3];
        }
        if (now >= lf.frameTime) {
            lf.oldFrame = lf.frame;
            lf.oldFrameTime = lf.frameTime;
            lf.frameTime = now < lf.animationTime ? lf.animationTime : lf.oldFrameTime + a[3];
            int f = (lf.frameTime - lf.animationTime) / a[3];
            if (f >= a[1]) {
                f -= a[1];
                if (a[2]) {
                    f %= a[2];
                    f += a[1] - a[2];
                } else {
                    f = a[1] - 1;
                    lf.frameTime = now;
                }
            }
            lf.frame = a[4] ? a[0] + a[1] - 1 - f : a[0] + f;
            if (now > lf.frameTime) lf.frameTime = now;
        }
        if (lf.frameTime > now + 200) lf.frameTime = now;
        if (lf.oldFrameTime > now) lf.oldFrameTime = now;
        lf.backlerp = lf.frameTime == lf.oldFrameTime ? 0
            : 1 - float(now - lf.oldFrameTime) / float(lf.frameTime - lf.oldFrameTime);
    }

    static void swing(float destination, float tolerance, float clampTo, float speed, float& angle, bool& swinging) {
        if (!swinging) {
            const float s = subtract(angle, destination);
            if (s > tolerance || s < -tolerance) swinging = true;
        }
        if (!swinging) return;
        float s = subtract(destination, angle), scale = std::fabs(s), move;
        scale = scale < tolerance * 0.5f ? 0.5f : scale < tolerance ? 1.0f : 2.0f;
        if (s >= 0) {
            move = float(frametime) * scale * speed;
            if (move >= s) { move = s; swinging = false; }
            angle = mod(angle + move);
        } else {
            move = float(frametime) * scale * -speed;
            if (move <= s) { move = s; swinging = false; }
            angle = mod(angle + move);
        }
        s = subtract(destination, angle);
        if (s > clampTo)
            angle = mod(destination - (clampTo - 1));
        else if (s < -clampTo)
            angle = mod(destination + (clampTo - 1));
    }
}

static void testAnimations(ClientGame& game) {
    using namespace original;
    frametime = 4;   // the original runs at 250 fps at most
    Anims an;
    EntityState e{};
    e.eType = ET_PLAYER;
    e.legsAnim = 22;
    e.torsoAnim = 11;
    now = 1000;
    game.posePlayer(e, {}, now, false, &an);
    LerpFrame legs{an[22][0], now, an[22][0], now, 0, 0, false, 0, false, 22, now + an[22][3]},
        torso{an[11][0], now, an[11][0], now, 0, 0, false, 0, false, 11, now + an[11][3]};
    u32 rng = 11;
    auto rnd = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 16) % u32(n)); };
    static const int moves[] = {15, 15, 15, 16, 14, 33, 13, 32, 22, 23, 18, 19};
    float yaw = 0, pitch = 0, turn = 0, worst = 0, worstBack = 0, jump = 0;
    int frames = 0, between = 0, wrong = 0, pain = -1000, side = 0, next = 0;
    for (; now < 121000; frames++) {
        // whatever is drawn between two of its frames must stay near them and must not change what comes later
        const Vec3 before = game.posePlayer(e, {pitch < 0 ? pitch + 360 : pitch, yaw, 0}, now, false, nullptr).legs;
        for (double t = now + 0.1 + rnd(30) * 0.1; t < now + 4; t += 0.1 + rnd(30) * 0.1, between++) {
            const Vec3 l = game.posePlayer(e, {pitch < 0 ? pitch + 360 : pitch, yaw, 0}, t, false, nullptr).legs;
            jump = std::max(jump, std::fabs(subtract(l.y, before.y)));
        }
        now += frametime;
        if (now > next) {   // strafes, turns around, walks backwards, jumps, stands, gets hit
            next = now + 120 + rnd(500);
            e.legsAnim = moves[rnd(12)] | (rnd(2) << 7);
            e.torsoAnim = (rnd(4) ? 11 : 7) | (rnd(2) << 7);
            e.angles2.y = float(rnd(8));
            e.pos.trDelta = {float(rnd(640) - 320), float(rnd(640) - 320), 0};
            turn = float(rnd(300) - 150) * 0.001f;
        }
        yaw = mod(yaw + turn * float(frametime) + 360);
        pitch = std::clamp(pitch + float(rnd(100) - 50) * 0.02f, -60.0f, 60.0f);
        const bool hurt = rnd(120) == 0 && now - pain >= 500;
        if (hurt) { pain = now; side ^= 1; }
        const float up = pitch < 0 ? pitch + 360 : pitch;   // as a snapshot carries it
        const auto p = game.posePlayer(e, {up, yaw, 0}, now, hurt, nullptr);
        // CG_PlayerAngles
        const float facing = mod(yaw);
        static const int offsets[8] = {0, 22, 45, -22, 0, 22, -45, -22};
        if ((e.legsAnim & 127) != 22 || (e.torsoAnim & 127) != 11)
            torso.yawing = torso.pitching = legs.yawing = true;
        const int dir = int(e.angles2.y);
        swing(facing + 0.25f * float(offsets[dir]), 25, 90, 0.3f, torso.yawAngle, torso.yawing);
        swing(facing + float(offsets[dir]), 40, 90, 0.3f, legs.yawAngle, legs.yawing);
        swing((up > 180 ? up - 360 : up) * 0.75f, 15, 30, 0.1f, torso.pitchAngle, torso.pitching);
        Vec3 l{0, legs.yawAngle, 0}, t{torso.pitchAngle, torso.yawAngle, 0};
        const Axis ax = anglesToAxis(l);
        l.z -= 0.05f * dot(e.pos.trDelta, ax.l);
        l.x += 0.05f * dot(e.pos.trDelta, ax.f);
        if (const int q = now - pain; q < 200) t.z += (side ? 20 : -20) * (1 - float(q) / 200);
        const Vec3 h{subtract(up, t.x), subtract(facing, t.y), subtract(0, t.z)},
            b{subtract(t.x, l.x), subtract(t.y, l.y), subtract(t.z, l.z)};
        float off = 0;
        for (int i = 0; i < 3; i++)
            off = std::max({off, std::fabs(subtract(p.legs[i], l[i])), std::fabs(subtract(p.torso[i], b[i])),
                std::fabs(subtract(p.head[i], h[i]))});
        worst = std::max(worst, off);
        run(an, legs, legs.yawing && (e.legsAnim & 127) == 22 ? 24 : e.legsAnim);
        run(an, torso, e.torsoAnim);
        wrong += p.legsFrame != legs.frame || p.legsOld != legs.oldFrame || p.torsoFrame != torso.frame;
        worstBack = std::max(worstBack, std::fabs(p.legsBack - legs.backlerp));
    }
    logf("     %d frames of the original and %d of ours in between: %d with another picture, %.6f degrees apart at most",
        frames, between, wrong, double(worst));
    check(!wrong && worst < 0.0001f && worstBack < 0.0001f && jump < 2.6f, "players move exactly as in Quake Live");
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const std::string dir = argv[1], out = argc > 2 ? argv[2] : "-";
    int W = 2560, H = 1440;
    if (argc > 3) sscanf(argv[3], "%dx%d", &W, &H);
    std::error_code ec;
    stdfs::create_directories(dir + "/configs", ec);
    huffmanInit();
    Vfs fs;
    fs.mountGame(findQuakeLive());
    MaterialLib lib;
    lib.loadScripts(fs);
    Renderer r;
    Console con;
    Audio au;
    au.init(&fs, true);
    for (auto [n, d] : std::initializer_list<std::array<const char*, 2>>{
        {"sensitivity", "3"},
        {"m_yaw", "0.022"},
        {"cl_mouseAccel", "0"},
        {"cg_zoomSensitivity", "1"},
        {"s_volume", "0.5"},
        {"name", "Tester"},
        {"model", "sarge"},
        {"headmodel", "sarge"},
        {"color1", "7"},
        {"color2", "25"},
        {"ui_look", "White"},
        {"r_bump", "1"},
        {"r_renderScale", "1"},
        {"com_maxfps", "0"},
        {"ui_servers", ""},
        {"ui_practice", ""},
        {"password", ""},
        {"r_bloom", "0"},
        {"r_fullbright", "0"},
        {"r_mapOverBrightBits", "2"},
        {"r_mapOverBrightCap", "255"},
        {"r_picmip", "0"},
        {"r_vertexLight", "0"},
        {"r_msaa", "1"},
        {"r_textureQuality", "1"},
        {"r_brightness", "1"},
        {"r_fullscreen", "1"},
        {"r_vsync", "0"},
        {"ui_dpi", "800"},
        {"ui_favorites", ""},
        {"cl_cmdrate", "250"},
        {"cl_packetdup", "1"},
        {"cl_extraDelay", "0"},
        {"cl_autoRecordDemo", "0"},
        {"cl_checkUpdates", "1"},
        {"cl_viewAhead", "-1"},
        {"cg_zoomToggle", "0"},
        {"cg_switchOnEmpty", "1"},
        {"s_headphones", "0"}
    })
        con.cvar(n, d);
    if (!r.init(nullptr, W, H, &fs, &lib)) return 1;
    ClientGame game(r, au, con, fs, lib);
    testConfigs(dir, con);
    testStore(dir);
    testVitals();
    testCrosshairUpgrade();
    testPads(game, fs);
    testFights(dir);
    testNames(dir);

    // Sample data that looks like the real thing.
    std::vector<ServerInfo> sv;
    const char* maps[] = {"thunderstruck", "campgrounds", "bloodrun", "aerowalk", "toxicity", "furiousheights"};
    const char* modes[] = {"Free For All", "Duel", "Clan Arena", "Capture the Flag"};
    for (int i = 0; i < 46; i++) {
        ServerInfo s;
        s.address = strf("10.0.0.%d:27960", i + 1);
        const bool lg = i % 3 == 0;
        s.name = lg ? strf("^3Vampiric LG^7 arena %d", i)
            : strf("Sample server %d with a fairly long descriptive name", i);
        s.map = maps[i % 6];
        s.game = modes[lg ? 0 : i % 4];
        s.tags = lg ? "vampiric,lg,antilag" : "ca";
        s.players = (i * 7) % 13;
        s.maxPlayers = 16;
        s.ping = 14 + (i * 23) % 140;
        s.password = i % 11 == 5;
        s.secure = true;
        sv.push_back(s);
    }
    std::map<std::string, std::vector<ServerPlayer>> who;
    for (auto& s : sv)
        for (int k = 0; k < s.players; k++)
            who[s.address].push_back({strf("^%dplayer%d", 1 + k % 7, k), 40 - k * 3, 300});
    {
        std::ofstream f(dir + "/lg.csv");
        int hit = 0;
        for (int i = 0; i < 64; i++) {
            int shots = 80 + (i * 37) % 90, acc = 34 + (i * 13) % 17 + i / 8;
            hit = shots * acc / 100;
            f << 1766000000 + i * 90 << ",thunderstruck,^" << 1 + i % 7 << "opponent" << i % 9 << "," << shots << ","
                << hit << "," << hit * 6 << "," << 60 + (i * 31) % 130 << "," << 5 + i % 11 << ",0." << 30 + i % 30
                << ",0." << 20 + i % 25 << ",9.5," << (i % 3 == 0 ? -1 : i % 7 == 0 ? 0 : 1) << "\n";
        }
    }
    game.fights.path = dir + "/lg.csv";
    game.fights.load();
    stdfs::copy_file(dir + "/sample.cfg", dir + "/configs/sample.cfg", stdfs::copy_options::overwrite_existing, ec);

    Steam steam;
    ServerBrowser browser;
    browser.seed(sv, who);
    LiveClient live;
    Shell sh;
    std::string did;
    sh.con = &con;
    sh.game = &game;
    sh.live = &live;
    sh.browser = &browser;
    sh.steam = &steam;
    sh.fs = &fs;
    sh.ql = findQuakeLive();
    sh.home = sh.exeDir = dir;
    sh.connect = [&](auto& a) { did = "connect " + a; };
    sh.waitFor = [&](auto& a) { did = "wait " + a; sh.waiting = a; };
    sh.playDemo = [&](auto& a) { did = "demo " + a; };
    sh.exec = [&](auto& s) {
        if (s != "findservers") con.exec(s);
    };
    sh.leave = [&] { did = "leave"; };
    sh.quit = [&] { did = "quit"; };
    sh.resume = [&] { did = "resume"; };
    sh.pickFile = [] { return std::string(); };
    sh.pickPicture = [](bool) { return std::string(); };
    crosshairFolder = dir + "/crosshairs";
    r.set.skyFolder = dir + "/skies";
    sh.openUrl = [&](auto& u) { did = "url " + u; };
    sh.copy = [&](auto& t) { did = "copy " + t; };
    bool reload = true;
    auto look = [&] {
        const int q = r.set.textureQuality, p = r.set.picmip;
        applyLook(con, r.set);
        if (reload && (q != r.set.textureQuality || p != r.set.picmip)) r.reloadTextures();
    };
    sh.apply = look;
    sh.pickSound = [] { return std::string(); };
    sh.openFolder = [&](auto&) { did = "folder"; };
    sh.practice = [&](auto& m, int b, int k, bool) { did = strf("practice %s %d %d", m.c_str(), b, k); };
    sh.identity = [&] { did = "identity"; };
    sh.rebind = [] {};
    sh.delays = [] {
        DelayInfo d;
        d.mouseRate = 1000;
        d.hz = 360;
        d.path = 1;
        d.match = true;
        d.frame = 0.9f;
        d.gpu = 0.5f;
        d.draw = 0.6f;
        d.sound = 7.5f;
        d.block = 10;
        d.ping = 42;
        d.key = 0.03f;
        d.view = 19;
        d.rewind = 71;
        return d;
    };
    sh.watch = [&](auto& d, int at) { did = strf("watch %s %d", d.c_str(), at); };
    Ui ui(r);
    Menu menu(ui, sh);
    game.loadBackdrop(fs.exists("maps/thunderstruck.bsp") ? "thunderstruck" : "campgrounds");
    ui.mouse = {-50, -50};
    std::vector<double> cost;
    auto frame = [&](int n = 1) {
        for (int i = 0; i < n; i++) {
            ui.begin(8, 1);
            Rect o = menu.window();
            look();
            const i64 a = nowNs();
            if (sh.inGame && o.w <= 0) game.render(5000, 8);
            else game.renderBackdrop(8, menu.preview(), (o.x + o.w / 2) / ui.W, (o.y + o.h * 0.52f) / ui.H);
            if (const Scene* s = menu.stage(8)) r.renderScene(*s);
            menu.draw();
            ui.drawToasts();
            ui.drawTooltip();
            ui.end();
            cost.push_back(nsToMs(nowNs() - a));
            r.endFrame();
        }
    };
    auto shot = [&](const std::string& n) {
        for (i64 end = nowNs() + 700000000LL; nowNs() < end;) frame(8);
        if (out != "-") {
            const std::string p = out + n + ".png";
            if (!r.capture(p)) check(false, p.c_str());
        }
    };
    auto click = [&](float x, float y) {
        ui.mouse = {x * ui.s, y * ui.s};
        ui.pressed = ui.down = true;
        frame();
        ui.down = false;
        frame();
    };
    auto press = [&](const char* k) { ui.key = k; frame(); };
    const std::string part = argc > 4 ? argv[4] : "";
    if (part == "people") {   // everything with somebody's picture, with people who do not exist
        const u64 first = 76561197960265729ull;
        SteamPeople people;
        std::vector<SteamProfile> known;
        std::vector<SteamFriend> friends;
        for (int i = 0; i < 24; i++) {
            SteamProfile p;
            p.state = SteamProfile::Ready;
            p.id = first + u64(i);
            p.name = strf("Player %d", i);
            p.status = i % 3 == 0 ? "In-Game Quake Live" : i % 3 == 1 ? "Online" : "Offline";
            p.open = i % 4 != 3;
            p.vacBan = i == 6;
            if (p.open) {
                p.place = "Vienna, Austria";
                p.since = "March 3, 2009";
                p.realName = i % 2 ? "" : "Alex";
                p.level = 12 + i;
                p.recentHours = 21.5f;
                p.games = {{"Quake Live", 18.2f, 2140}, {"Counter-Strike 2", 3.1f, 860}, {"Diabotical", 0, 74}};
                p.past = {{"Earlier Player", 1711000000}, {"Even Earlier", 1511000000}};
            }
            known.push_back(p);
            friends.push_back({p.id, p.name, i % 3 != 2, i < 4, i == 4 || i == 5, i < 3 ? sv[size_t(i * 3)].address : ""});
        }
        people.seed(known, friends);
        std::map<u64, int> faces;
        sh.people = &people;
        sh.picture = [&](u64 id, bool) {
            if (id < first || id > first + 40) return -1;
            auto [at, fresh] = faces.try_emplace(id, -1);
            if (fresh) {
                Bytes px(64 * 64 * 4);
                const u32 h = u32(id * 2654435761u);
                for (int y = 0; y < 64; y++)
                    for (int x = 0; x < 64; x++) {
                        const bool on = h >> ((x < 32 ? x : 63 - x) / 11 + y / 13 * 3) & 1;
                        u8* p = &px[size_t(y * 64 + x) * 4];
                        p[0] = u8(on ? 90 + (h & 127) : 30);
                        p[1] = u8(on ? 90 + (h >> 8 & 127) : 32);
                        p[2] = u8(on ? 90 + (h >> 16 & 127) : 38);
                        p[3] = 255;
                    }
                at->second = r.addPicture(64, 64, px.data());
            }
            return at->second;
        };
        game.pictureOf = sh.picture;
        sh.steamPage = [&](u64, bool) { did = "steam"; };
        Names names;
        names.show = con.find("cg_aliases");
        sh.names = game.names = &names;
        const i64 today = i64(time(nullptr));
        names.seen(first + 1, "^4Before", today - 86400 * 12);
        names.seen(first + 1, "^2player 1^7", today - 86400);
        names.seen(first + 3, "Some Alt", today - 86400 * 40);
        names.seen(first + 3, "^4player 3^7", today - 86400 * 3);
        names.setAlias(first + 3, "Known One");
        auto fights = game.fights.log();
        for (int i = 0; i < 6; i++) {
            LgFight x = fights[size_t(i)];
            x.steam = first + (i & 1 ? 1 : 3);
            x.opponent = i & 1 ? "^2player 1" : "^4player 3";
            x.when += 100000;
            x.theirHits = 40;
            x.theirShots = 100;
            fights.push_back(x);
        }
        game.fights.restore(fights);
        menu.open(Menu::Profile);
        frame(3);
        press("DOWNARROW");
        press("DOWNARROW");
        shot("profile0");
        did.clear();
        click(ui.W - 400, 340);
        check(ui.editing != nullptr, "an alias can be typed");
        if (ui.editing) *ui.editing = "known one";
        press("ENTER");
        check(names.alias(first + 1) == "known one" && !ui.editing && did.empty(), "Enter gives the alias and joins nothing");
        ui.mouse = {-50, -50};
        shot("profile");
        press("ENTER");
        check(did.starts_with("connect 10.0.0."), "Enter joins the server a friend is on");
        game.setGamestate(sampleMatch("thunderstruck", 12));
        game.pictureOf = sh.picture;
        Snapshot s;
        s.serverTime = s.messageNum = 5000;
        s.ps.clientNum = 0;
        s.ps.origin = {0, 0, 200};
        s.ps.stats[STAT_HEALTH] = 142;
        s.ps.viewheight = 26;
        game.addSnapshot(s);
        std::string score = "scores_ffa 12 0 0";
        for (int i = 0; i < 12; i++) score += strf(" %d %d %d %d 0 4 0 2 %d 0 0 0 0 0 0 1 0 0", i, 30 - i * 2, 20 + i * 9, 6 + i, 38 + i % 9);
        game.serverCommand(score);
        static std::string said;
        g_logSink = [](const char* l) { said += l; said += '\n'; };
        for (const char* c : {"chat \"1 ^2player 1^7: hello player 3\"", "tchat \"3 (^4player 3^7): over here\"", "chat \"2 ^3player 2^7: hi\"",
            "print \"^2player 1^7 disconnected\n\"", "print \"^2player 10^7 connected\n\""}) game.serverCommand(c);
        g_logSink = nullptr;
        check(said.find("known one: hello player 3") != said.npos && said.find("(Known One): over here") != said.npos && said.find("player 2: hi") != said.npos
            && said.find("known one disconnected") != said.npos && said.find("player 10 connected") != said.npos, "aliases in front of what people say");
        auto shown = [&](int c) { for (auto& l : game.roster()) if (l.client == c) return l.name + "|" + l.real; return std::string(); };
        check(shown(1) == "known one|^2player 1^7" && shown(2) == "^3player 2^7|^3player 2^7", "the scoreboard has the alias and knows the name");
        con.set("cg_aliases", "0");
        game.render(5000, 8);
        r.endFrame();
        check(shown(1) == "^2player 1^7|^2player 1^7", "aliases can be switched off during a match");
        con.set("cg_aliases", "1");
        game.render(5000, 8);
        r.endFrame();
        check(shown(1) == "known one|^2player 1^7", "and on again");
        menu.open(Menu::Stats);
        frame(3);
        press("E");
        ui.mouse = {-50, -50};
        shot("rivals");
        sh.isLive = sh.inGame = true;
        menu.open(Menu::Match);
        frame(3);
        shot("match");
        menu.open(Menu::People);
        frame(3);
        press("DOWNARROW");
        press("DOWNARROW");
        shot("players");
        menu.open(Menu::Vote);
        shot("vote");
        menu.open(Menu::Settings);
        for (auto [t, n] : {std::pair{int(Menu::Mouse), "match_mouse"}, {int(Menu::Enemies), "match_enemies"}}) { menu.tab = t; shot(n); }
        if (part == "people") {   // on the way to a server
            sh.isLive = sh.inGame = false;
            menu.open(Menu::Home);
            ui.key = "UPARROW";
            frame(80);
            for (int i = 0; i < 90; i++) {
                r.beginFrame();
                ui.begin(8, 1);
                r.renderScene(menu.travel("campgrounds", 8));
                r.endFrame();
                if (out != "-" && (i == 24 || i == 44 || i == 60)) check(r.capture(out + strf("travel%d.png", i)), "through the gate");
            }
            sh.isLive = sh.inGame = true;
            if (out != "-") check(r.capture(out + "travel.png"), "the way to a server");
        }
        game.showScores = true;
        for (int i = 0; i < 60; i++) { game.render(5000, 8); r.endFrame(); }
        if (out != "-") check(r.capture(out + "board.png"), "scoreboard");
        {
            std::map<int, int> hc;
            for (auto& p : game.roster()) hc[p.client] = p.handicap;
            check(hc[0] == 80 && hc[1] == 100 && hc[2] == 57 && hc[4] == 100, "handicaps come out of the health servers send, bots have none");
        }
        game.showScores = false;
        game.net.live = true;
        game.net.ping = 24;
        for (const char* style : {"1", "0"}) {   // your own one in the corner
            con.set("cg_hudStyle", style);
            for (int i = 0; i < 40; i++) { game.render(5000, 8); r.endFrame(); }
            if (out != "-") check(r.capture(out + (style[0] == '1' ? "handicap_full.png" : "handicap_simple.png")), "handicap in the corner");
        }
        // What changes while a match is on. The server is in a warmup that never ends and has its own text where the map's title goes.
        auto cs = [&](int i, const std::string& v) { game.serverCommand(strf("cs %d \"%s\"", i, v.c_str())); };
        auto show = [&](const std::string& name) {
            for (int i = 0; i < 30; i++) { game.render(5000, 8); r.endFrame(); }
            if (out != "-") check(r.capture(out + name + ".png"), name.c_str());
        };
        auto line = [&](int c) { for (auto& l : game.roster()) if (l.client == c) return l; return RosterLine{}; };
        cs(531, game.gamestate().cs[531] + "\\cn\\^6[ab]");
        check(line(2).name == "^6[ab]^7 ^3player 2^7" && line(2).real == "^3player 2^7", "the clan stands in front of the name");
        check(line(5).score == 20, "a score belongs to whoever has the number");
        cs(534, "n\\newcomer\\t\\0\\model\\sarge\\hc\\200\\rp\\0\\st\\76561197960265999");
        check(line(5).name == "newcomer" && !line(5).score && line(5).ping < 0, "somebody new does not get it");
        cs(3, "^5Some ^7Server ^3#1");
        cs(5, "\\time\\-1");
        cs(659, "^3player 2^7");
        cs(529, game.gamestate().cs[529] + "\\rp\\1");
        game.serverCommand("chat \"2 ^3player 2^7: ^2this is as long as a line in the chat can get, with a colour that has to go on in the next row, and only "
            "at the very end stands what matters\"");
        con.set("cg_hudStyle", "1");
        show("match_full");
        con.set("cg_hudStyle", "0");
        show("match_simple");
        cs(529, game.gamestate().cs[529] + "\\c\\DE");
        cs(531, game.gamestate().cs[531] + "\\c\\se");
        game.showScores = true;
        show("board_warmup");
        cs(5, "0");
        cs(0, "\\mapname\\thunderstruck\\g_gametype\\2\\g_startingHealth\\200\\sv_hostname\\Race");
        game.serverCommand("scores_race 3 0 45230 20 5 1 -1 30 5 2 44100 25 6");
        check(line(2).score == 44100 && line(2).ping == 25 && game.roster()[0].client == 2 && game.roster()[1].client == 0, "in a race the shortest time is first");
        show("board_race");
        game.showScores = false;
        logf("%s", fails ? "UI: FAILED" : "UI: all passed");
        return fails ? 1 : 0;
    }
    if (part == "gun") {   // your own weapon in the settings, with and without its flash
        con.set("r_picmip", "10");
        con.set("cg_drawGun", "1");
        look();
        menu.open(Menu::Settings);
        menu.tab = Menu::Weapons;
        con.set("ui_advanced", "0");
        shot("easy");
        con.set("ui_advanced", "1");
        shot("lg");
        game.loadBackdrop("campgrounds");
        for (int w : {WP_LIGHTNING, WP_MACHINEGUN, WP_ROCKET, WP_RAILGUN, WP_PLASMA, WP_SHOTGUN})
            for (const char* on : {"1", "0"}) {
                con.set("cg_muzzleFlash", on);
                game.previewGun = w;
                for (int i = 0; i < 20; i++) {   // 10 ms after a shot
                    r.beginFrame();
                    game.renderBackdrop(8, w == WP_LIGHTNING ? ClientGame::Preview::Beam : ClientGame::Preview::Gun, 0.71f, 0.56f, 12010);
                    r.endFrame();
                }
                check(r.capture(out + strf("gun%d_%s.png", w, on)), "gun");
            }
        return fails;
    }
    if (part == "fog" || part == "parts" || part == "fun") {   // fog over players, body parts in their own colours, the Fun page
        con.set("r_picmip", "10");
        con.set("cg_enemyStyle", "2");
        con.set("cg_forceEnemyModel", "santa/bright");
        look();
        game.loadBackdrop("campgrounds");
        auto still = [&](const std::string& name, ClientGame::Preview p, int frames, double from) {
            for (int i = 0; i < frames; i++) {
                r.beginFrame();
                game.renderBackdrop(8, p, 0.5f, 0.5f, from + i * 8);
                r.endFrame();
            }
            check(r.capture(out + name + ".png"), "picture");
        };
        if (part == "fog") {
            con.set("cg_enemyOutline", "3");
            con.set("cg_enemyOutlineColor", "0xff2020ff");
            for (auto [d, s] : {std::pair{"0", "0"}, {"1500", "0.8"}, {"400", "1"}, {"150", "1"}}) {
                con.set("r_fade", s);
                con.set("r_fadeDistance", d);
                look();
                still(std::string("fog") + d, ClientGame::Preview::Enemy, 20, 12000);
            }
            con.set("r_fadeDistance", "400");
            con.set("r_sky", "3");
            look();
            still("fogsky", ClientGame::Preview::Sky, 60, 20000);
        }
        if (part == "parts") {
            for (auto [n, v] : {std::pair{"Head", "ffffff"}, {"Upper", "2060ff"}, {"Arms", "ff3020"}, {"Hands", "ffe020"}, {"Lower", "20c040"}, {"Feet", "ff40ff"}})
                con.set(std::string("cg_enemy") + n + "Color", std::string("0x") + v + "ff");
            for (const char* m : {"santa", "keel", "sarge", "tankjr", "anarki", "major", "sorlag", "orbb", "xaero", "doom"}) {
                con.set("cg_forceEnemyModel", std::string(m) + "/bright");
                still(std::string("parts_") + m, ClientGame::Preview::Enemy, 12, 12000);
            }
        }
        if (part == "fun") {
            con.set("model", "sarge");
            still("fun1", ClientGame::Preview::Fun, 60, 12000);
            still("fun2", ClientGame::Preview::Fun, 500, 12480);
            menu.open(Menu::Settings);
            menu.tab = Menu::Fun;
            con.set("ui_advanced", "0");
            shot("easy");
            menu.tab = Menu::Enemies;
            con.set("ui_advanced", "1");
            shot("enemies");
        }
        return fails;
    }
    if (part == "sky") {   // a sky that does not flash, its preview on the map, and the country next to a name
        game.loadBackdrop("thunderstruck");
        con.set("r_picmip", "10");
        look();
        for (int at : {1000, 2100, 2300})   // the second and third lie in the flash of this map's lightning
            for (const char* sky : {"0", "3"}) {
                con.set("r_sky", sky);
                look();
                for (int i = 0; i < 60; i++) { r.beginFrame(); game.renderBackdrop(8, ClientGame::Preview::Sky, 0.5f, 0.5f, at); r.endFrame(); }
                check(r.capture(out + strf("sky%s_%d.png", sky, at)), "sky");
            }
        con.set("r_sky", "3");
        con.set("ui_advanced", "0");
        menu.open(Menu::Settings);
        menu.tab = Menu::World;
        menu.unfold("r_sky");
        shot("preview");
        menu.tab = Menu::Sound;
        con.set("cg_hitInterval", "25");
        shot("sound");
        con.set("ui_advanced", "1");
        menu.tab = Menu::Player;
        con.set("country", "ch");
        shot("player");
        return fails;
    }
    if (part == "pickers") {   // the pictures to choose skies and materials by, open
        menu.open(Menu::Settings);
        menu.tab = Menu::World;
        con.set("ui_advanced", "0");
        for (int i = 0; i < 40; i++) frame();
        for (auto [n, v] : {std::pair{"sky", "9"}, {"sky", "3"}, {"sky", "11"}}) {
            con.set("r_sky", v);
            menu.unfold("r_sky");
            shot(std::string(n) + v);
        }
        for (auto f : {"checks.png", "light.hdr"}) {   // your own panoramas, when there are any in the folder
            if (!stdfs::exists(dir + "/skies/" + f)) continue;
            con.set("r_skyFile", f);
            con.set("r_sky", "15");
            menu.unfold("r_sky");
            shot(std::string("own_") + f);
        }
        con.set("r_sky", "0");
        menu.unfold("r_wallMaterial");
        for (auto n : {"r_wallMaterial", "r_floorMaterial", "r_ceilingMaterial"}) con.set(n, "10");
        shot("world");
        menu.tab = Menu::Enemies;
        menu.unfold("cg_enemyStyle");
        con.set("cg_enemyStyle", "10");
        shot("enemy");
        con.set("ui_advanced", "1");
        menu.tab = Menu::World;
        menu.unfold("r_floorMaterial");
        shot("advanced");
        return fails;
    }
    if (part == "styles") {   // a picture of every map style and enemy material
        menu.open(Menu::Settings);
        con.set("cg_forceEnemyModel", "keel");
        con.set("cg_forceEnemySkin", "bright");
        con.set("cg_enemyUpperColor", "0xff30c0ff");
        con.set("cg_enemyLowerColor", "0xff30c0ff");
        menu.tab = Menu::World;
        for (auto& p : kMapStyles) {
            useStyle(con, p.commands);
            con.set("ui_look", p.name);
            shot(std::string("style_") + p.name);
        }
        menu.tab = Menu::Enemies;
        for (int k = 1; k <= 22; k++) {
            con.set("cg_enemyStyle", std::to_string(k));
            con.set("cg_enemyOutline", k > 3 ? "2.5" : "0");
            con.set("cg_enemyDetail", k == 4 ? "0.6" : "0");
            con.set("cg_enemyGun", std::to_string(k % 3));
            con.set("cg_showHitbox", k == 2 ? "1" : "0");
            shot(strf("material_%d", k));
        }
        menu.tab = Menu::Crosshairs;
        for (int k : {30, 31, 32, 33, 34, 35, 36, 37, 38, 5}) {
            con.set("cg_drawCrosshair", std::to_string(k));
            con.set("cg_crosshairDot", k & 1 ? "1" : "0");
            shot(strf("crosshair_%d", k));
        }
        return 0;
    }
    if (part == "cross") {   // pictures of yours as crosshairs
        stdfs::create_directories(dir + "/in");
        stdfs::remove_all(crosshairFolder);
        // Each is made of arms with an edge around them, on nothing or on a colour.
        auto make = [&](const char* name, int side, int len, int wide, u32 in, u32 edge, u32 back, bool alpha) {
            Bytes px(size_t(side) * size_t(side) * 4);
            for (int y = 0; y < side; y++)
                for (int x = 0; x < side; x++) {
                    const int a = std::abs(x * 2 - side + 1), b = std::abs(y * 2 - side + 1), n = std::min(a, b), m = std::max(a, b);
                    const u32 c = n < wide && m < len ? in : n < wide + 2 && m < len + 2 ? edge : back;
                    u8* p = &px[(size_t(y) * size_t(side) + size_t(x)) * 4];
                    p[0] = u8(c >> 24); p[1] = u8(c >> 16); p[2] = u8(c >> 8); p[3] = u8(c);
                }
            const std::string f = dir + "/in/" + name + ".png";
            savePng(f, side, side, px.data(), alpha);
            return f;
        };
        menu.open(Menu::Settings);
        menu.tab = Menu::Crosshairs;
        auto add = [&](const std::string& f, const char* shape, const char* size) {
            con.set("cg_drawCrosshair", "2");
            menu.offerConfig(f);
            const std::string k = con.find("cg_drawCrosshair")->value, z = con.find("cg_crosshairSize")->value;
            check(k == shape && (!*size || z == size), strf("%s: shape %s, size %s", stdfs::path(f).filename().string().c_str(), k.c_str(), z.c_str()).c_str());
        };
        const auto units = [&](int px) { return std::to_string(int(std::round(float(px) * 1080 / float(H)))); };
        add(make("green on nothing", 64, 24, 4, 0x20ff60ff, 0x000000ff, 0, true), "39", units(26).c_str());
        shot("own_green");
        add(make("cyan on black", 100, 40, 2, 0x00e0ffff, 0x00e0ffff, 0x000000ff, false), "39", units(42).c_str());
        shot("own_cyan");
        con.set("cg_crosshairRGB", "0xffc020ff");
        shot("own_painted");
        add(make("large", 1024, 900, 120, 0xff3050ff, 0xffffffff, 0, true), "39", "40");
        shot("own_large");
        add(make("square", 4, 4, 4, 0xffffffff, 0xffffffff, 0xffffffff, false), "39", "4");
        add(make("nothing", 16, 0, 0, 0, 0, 0, true), "2", "");
        std::ofstream(dir + "/in/broken.png") << "this is not a picture";
        add(dir + "/in/broken.png", "2", "");
        shot("own_broken");
        con.set("cg_crosshairFile", "gone.png");
        con.set("cg_drawCrosshair", "39");
        shot("own_gone");
        con.set("cg_crosshairFile", "green on nothing.png");
        con.set("cg_crosshairSize", units(26));
        con.set("ui_advanced", "1");
        shot("own_advanced");
        menu.tab = Menu::Weapons;
        shot("own_weapons");
        return fails;
    }
    if (part == "export") {   // every preset as a settings file, for test_demo
        for (auto& p : kPresets) {
            std::ofstream f(dir + "/" + p.name + ".cfg");
            for (auto& [k, v] : presetValues(p, PRESET_ALL, con)) f << "seta " << k << " \"" << v << "\"\n";
        }
        return 0;
    }
    if (part.starts_with("hud")) {   // health and armour at four moments of the sample fight; hud0 to hud3
        const int k = atoi(part.c_str() + 3);
        con.set("ui_hud", k & 1 ? "2" : "1");
        con.set("cg_hudVitals", k & 2 ? "2" : "0");
        con.set("cg_hudStyle", "1");
        menu.open(Menu::Settings);
        menu.tab = Menu::Hud;
        for (double at : {1700.0, 2900.0, 5300.0, 7000.0}) {
            do frame(); while (std::fmod(nsToMs(nowNs()) - at + 16000, 8000.0) > 30);
            check(r.capture(out + strf("%d_%.0f.png", k, at)), "picture");
        }
        return fails ? 1 : 0;
    }
    if (part == "place") {   // dragging the parts of the HUD to other places
        auto drag = [&](float x0, float y0, float x1, float y1, const char* during) {
            ui.mouse = {x0 * ui.s, y0 * ui.s};
            frame();
            ui.pressed = ui.down = true;
            frame();
            for (int i = 1; i <= 10; i++) {
                ui.mouse = {(x0 + (x1 - x0) * float(i) / 10) * ui.s, (y0 + (y1 - y0) * float(i) / 10) * ui.s};
                frame();
            }
            if (during) shot(during);
            ui.down = false;
            frame(2);
        };
        con.set("cg_drawInputCmds", "1");
        con.set("cg_lagometer", "2");
        con.set("cg_streakCounter", "1");
        con.set("cg_speedometer", "2");
        for (const std::string style : {"1", "0"}) {
            const std::string n = style == "1" ? "full" : "simple", places = style == "1" ? "cg_hudPlaces" : "cg_hudPlacesSimple";
            con.set("cg_hudStyle", style);
            menu.open(Menu::Settings);
            menu.tab = Menu::Hud;
            ui.mouse = {-50, -50};
            frame(2);
            press("DOWNARROW");
            shot("place_" + n + "_page");
            press("ENTER");
            check(menu.window().x == 0, "the editor opens");
            shot("place_" + n);
            if (style == "1") {
                drag(500, 1020, 203, 706, nullptr);
                check(con.find(places)->value.starts_with("damage -"), con.find(places)->value.c_str());
                drag(1420, 1020, 1714, 703, "place_full_drag");   // level with the other one, as far from the middle
                const auto a = Console::split(con.find(places)->value);
                check(a.size() == 6 && std::fabs(atof(a[1].c_str()) + atof(a[4].c_str())) < 0.8 && std::fabs(atof(a[2].c_str()) - atof(a[5].c_str())) < 0.8, con.find(places)->value.c_str());
                drag(960, 1020, 2500, 1500, nullptr);   // never off the screen
                shot("place_full_moved");
                const std::string all = con.find(places)->value;
                for (auto& s : game.hudEditor(false)) check(s.at.x >= -1 && s.at.y >= -1 && s.at.x + s.at.w <= float(W) + 1 && s.at.y + s.at.h <= float(H) + 1, "inside the screen");
                press("BACKSPACE");
                check(con.find(places)->value.find("health") == std::string::npos && !con.find(places)->value.empty(), "one goes back");
                con.set(places, "health 200 -300");
                for (auto& s : game.hudEditor(true)) if (s.part == HUD_ARMOR) check(std::fabs(s.at.y - s.home.y + 300 * ui.s) < 2, "armour goes with health");
                frame();
                con.set(places, all);
            } else {
                drag(962, 900, 300, 500, nullptr);
                shot("place_simple_moved");
                check(con.find(places)->value.starts_with("health -"), con.find(places)->value.c_str());
            }
            check(menu.escape() && menu.window().x > 0, "Escape goes back to the settings");
            shot("place_" + n + "_after");
        }
        return fails ? 1 : 0;
    }
    if (part == "presets") {   // every preset on its page
        menu.open(Menu::Settings);
        menu.tab = Menu::Presets;
        frame(2);
        shot("preset_00");
        for (size_t i = 0; i < kPresets.size(); i++) {
            press("RIGHTARROW");
            check(con.find("ui_preset")->value == kPresets[i].name, kPresets[i].name);
            shot(strf("preset_%02d", int(i) + 1));
        }
        return fails ? 1 : 0;
    }
    testAnimations(game);
    testAim();
    game.lastAim = followLate(48);
    frame(5);
    useStyle(con, kMapStyles[3].commands);
    if (part == "scroll") {   // a list while it moves: every control has to keep its own state
        con.set("ui_advanced", "1");
        menu.open(Menu::Settings);
        menu.tab = Menu::Sound;
        ui.mouse = {-50, -50};
        frame(60);
        for (int i = 0; i < 4; i++) {
            ui.scrollTo(530 + Menu::Sound * 10, float(i + 1) * 260);
            frame(2);
            check(r.capture(out + strf("scroll%d.png", i)), "picture");
            frame(40);
        }
        menu.tab = Menu::Hud;   // and the next page right after it
        frame(2);
        check(r.capture(out + "scroll4.png"), "picture");
        for (const std::string who : {"keel/bright", "bones/bright"}) {   // your fighter in the skin that takes a colour
            con.set("model", who);
            menu.tab = Menu::Player;
            shot(who.substr(0, who.find('/')));
        }
        return fails ? 1 : 0;
    }
    if (part == "buttons") {   // every control in every state on one picture; the mouse is somewhere else for each of them
        menu.open(Menu::Home);
        frame(200);
        float v[2] = {0.35f, 0.7f};
        std::string text[3] = {"", "Lightning", "Lightning"};
        for (int i = 0; i < 60; i++) {
            ui.begin(8, 1);
            game.renderBackdrop(8, menu.preview(), 0.5f, 0.5f);
            if (const Scene* s = menu.stage(8)) r.renderScene(*s);
            ui.box({0, 0, ui.W, ui.H}, {13, 12, 14, 220});
            auto at = [&](float x, float y, int state) { ui.mouse = state == 1 || state == 2 ? Vec2{x * ui.s, y * ui.s} : Vec2{-900, -900}; ui.down = state == 2; };
            auto note = [&](float x, float y, const char* t) { ui.text(Font::Body, 18, x, y, t, theme::mute); };
            const float x0 = 90;
            const char* names[] = {"At rest", "Under the mouse", "Pressed", "Not possible now"};
            for (int st = 0; st < 4; st++) {
                const float x = x0 + 440 * float(st);
                note(x, 52, names[st]);
                at(x + 250, 130, st);
                ui.button({x, 88, 350, 84}, "Join", Ui::Primary, st < 3, "Enter");
                at(x + 100, 220, st);
                ui.button({x, 194, 170, 54}, "Save", Ui::Primary, st < 3);
                at(x + 300, 220, st);
                ui.button({x + 190, 194, 160, 54}, "Reset", Ui::Secondary, st < 3);
                at(x + 230, 300, st);
                ui.button({x, 268, 350, 64}, "Cancel", Ui::Secondary, st < 3, "Esc");
            }
            for (int st = 0; st < 2; st++) {
                const float x = x0 + 440 * float(st), y = 390;
                float lx = x;
                at(x + 30, y + 10, st);
                ui.link(lx, y, "Copy address");
                at(x + 200, y + 10, st);
                ui.link(lx, y, "Refresh");
                at(x + 60, y + 90, st);
                ui.words(x, y + 90, {"Off", "Colour", "Pulse", "Both"}, 2);
                at(x + 325, y + 160, st);
                ui.stepper(x + 350, y + 160, 350, "Sharpened", 2, 5);
                at(x + 170, y + 230, st);
                ui.slider({x, y + 204, 350, 52}, v[st], 0, 1, 0.01f, 4000 + st, "%.2f");
                ui.slab({x - 30, y + 280, 420, 52}, theme::red);
                ui.words(x, y + 306, {"Off", "Colour", "Pulse", "Both"}, 2, true);
                ui.slab({x - 30, y + 350, 420, 52}, theme::red);
                ui.slider({x, y + 350, 350, 52}, v[st], 0, 1, 0.01f, 4010 + st, "%.2f", true);
            }
            {
                const float x = x0 + 880, y = 390;
                for (int k = 0; k < 3; k++) {
                    at(x + 100, y + 20 + 66 * float(k), k == 1 ? 1 : 0);
                    if (k == 2) ui.editing = &text[2];
                    ui.field({x, y + 66 * float(k), 350, 52}, text[k], "Search");
                }
                ui.editing = nullptr;
                at(0, 0, 0);
                float px = x;
                for (auto k : {"Esc", "Tab", "R", "Enter"}) ui.prompt(px, y + 240, k, "Back");
                for (int k = 0; k < 3; k++) {
                    const Rect b{x, y + 290 + 48 * float(k), 350, 48};
                    at(b.x + 200, b.y + 20, k == 1);
                    const auto l = ui.row(b, k == 0);
                    ui.text(Font::Strong, 22, b.x + 16, b.y + 10, "Vampiric LG arena", l.a);
                    ui.text(Font::Strong, 22, b.x + 320, b.y + 10, "73", l.b, 2);
                }
            }
            ui.down = false;
            ui.end();
            r.endFrame();
        }
        check(r.capture(out + "states.png"), "picture");
        return fails ? 1 : 0;
    }
    if (part == "home") {   // the first page, with several arenas
        for (int i : {0, 2, 3, 6}) {
            menu.open(Menu::Home);
            frame(3);
            for (int k = 0; k < i; k++) press("DOWNARROW");
            frame(120);
            shot(strf("home%d", i));
            ui.mouse = {-50, -50};
        }
        return fails ? 1 : 0;
    }
    if (part == "gaze") {   // whoever stands on the first page follows the mouse
        menu.open(Menu::Home);
        frame(120);
        const Vec2 to[] = {{0.05f, 0.1f}, {0.05f, 0.95f}, {0.5f, 0.5f}, {0.7f, 0.3f}, {0.98f, 0.1f}, {0.98f, 0.95f}};
        for (const char* m : {"santa/bright", "tankjr", "visor", "crash"}) {   // necks differ: the far corners with others
            con.set("model", m);
            for (int i : {1, 4}) {
                ui.mouse = {to[i].x * float(r.width()), to[i].y * float(r.height())};
                shot(strf("gaze_%c%d", m[0], i));
            }
        }
        con.set("model", "sarge");
        for (int i = 0; i < 6; i++) {
            ui.mouse = {to[i].x * float(r.width()), to[i].y * float(r.height())};
            shot(strf("gaze%d", i));
        }
        return fails ? 1 : 0;
    }
    // "pages1" and "pages2" are the halves of "pages"
    if (part != "clicks" && part != "pages2") {
        menu.open(Menu::Play);
        shot("play");
        click(ui.W - 258, 1002);
        check(did.starts_with("connect 10.0.0."), "Join server joins the selected one");
        did.clear();
        press("DOWNARROW");
        press("ENTER");
        check(did.starts_with("connect 10.0.0."), "and so does Enter");
        press("W");
        check(did.starts_with("wait 10.0.0.") && !sh.waiting.empty(), "W waits for a free slot");
        press("W");
        check(sh.waiting.empty(), "and again stops waiting");
        did.clear();
        press("HOME");
        for (int i = 0; i < 12; i++) {   // a locked one asks for its password
            press("DOWNARROW");
            click(ui.W - 258, 1002);
            if (did.empty()) break;
            did.clear();
        }
        ui.mouse = {-50, -50};
        shot("question");
        menu.escape();
        while (menu.page != Menu::Play) menu.open(Menu::Play);
        menu.open(Menu::Practice);
        shot("practice");
        menu.escape();
        menu.open(Menu::Stats);
        shot("stats");
        {
            const size_t n = game.fights.log().size();
            press("DEL");
            FightTracker g;
            g.path = game.fights.path;
            g.load();
            check(game.fights.log().size() == n - 1 && g.log().size() == n - 1, "Delete removes one fight");
            auto all = game.fights.log();
            game.fights.clear();
            g.load();
            check(g.log().empty(), "the whole history can be deleted");
            shot("stats_empty");
            game.fights.restore(all);
            g.load();
            check(g.log().size() == n - 1, "and brought back");
        }
        press("E");
        shot("rivals");
        press("Q");
        menu.open(Menu::Demos);
        shot("demos");
    }
    if (part == "pages1") { logf("%s", fails ? "UI: FAILED" : "UI: all passed"); return fails ? 1 : 0; }
    if (part != "clicks") {
        menu.offerConfig(dir + "/sample.cfg");
        ui.mouse = {-50, -50};
        static const char* tn[] = {"presets", "player", "mouse", "video", "map", "enemies", "weapons", "crosshair", "hud", "sound",
            "network", "keys", "configs"};
        for (int i : {0, 4, 5, 6, 7, 8, 9, 2, 3, 11}) {
            menu.open(Menu::Settings);
            menu.tab = i;
            shot(std::string("easy_") + tn[i]);
        }
        con.set("ui_advanced", "1");
        for (int i = 0; i < Menu::TabCount; i++) {
            menu.open(Menu::Settings);
            menu.tab = i;
            shot(std::string("set_") + tn[i]);
        }
        press("PGDN");
        shot("set_modified");
        {   // presets take over a look and give the old one back
            menu.open(Menu::Settings);
            menu.tab = Menu::Presets;
            con.set("ui_preset", "");
            con.set("ui_presetParts", "15");
            con.set("cg_enemyUpperColor", "0x123456ff");
            con.set("r_wallTint", "0.35");
            con.set("cg_beamWidth", "9");
            con.set("cg_forceEnemyModel", "santa");
            const std::string sens = con.find("sensitivity")->value, fov = con.find("cg_fov")->value;
            frame(2);
            press("RIGHTARROW");
            press("RIGHTARROW");
            int wrong = 0;
            for (auto& [k, v] : presetValues(kPresets[1], PRESET_ALL, con)) wrong += con.find(k)->value != v;
            check(!wrong && con.find("ui_preset")->value == "Ink", "a preset sets everything it stands for");
            check(con.find("cg_forceEnemyModel")->value == "santa", "but keeps the enemy model you picked");
            check(con.find("sensitivity")->value == sens && con.find("cg_fov")->value == fov,
                "and leaves mouse and view alone");
            Menu later(ui, sh);   // as after a restart
            later.open(Menu::Settings);
            later.tab = Menu::Presets;
            ui.key = "HOME";
            ui.begin(8, 1);
            later.draw();
            ui.end();
            check(con.find("cg_enemyUpperColor")->value == "0x123456ff" && con.find("r_wallTint")->value == "0.35"
                && con.find("cg_beamWidth")->value == "9" && con.find("ui_preset")->value.empty(),
                "your own look comes back, even after a restart");
            r.endFrame();
            con.set("ui_preset", "Wine");   // left over from an older version
            con.set("cg_enemyUpperColor", "0x8a0038ff");
            frame(2);
            press("RIGHTARROW");
            press("HOME");
            check(con.find("cg_enemyUpperColor")->value == "0x123456ff" && con.find("ui_preset")->value.empty(),
                "a preset that is gone does not cost you your own look");
        }
        {   // every installed model can be forced
            menu.open(Menu::Settings);
            menu.tab = Menu::Enemies;
            con.set("cg_forceEnemyModel", "sarge/bright");
            frame(2);
            press("DOWNARROW");
            press("LEFTARROW");
            check(con.find("cg_forceEnemyModel")->value == "santa/bright", "the model before Sarge is Santa");
            con.set("cg_forceEnemySkin", "bright");
            con.set("cg_enemyStyle", "2");
            press("ENTER");
            shot("models");
            menu.escape();
        }
        {   // the keyboard alone
            menu.open(Menu::Settings);
            menu.tab = Menu::Mouse;
            con.set("sensitivity", "3");
            frame(2);
            press("RIGHTARROW");
            check(std::fabs(con.find("sensitivity")->f - 3.05f) < 0.001f, "right arrow raises the setting in focus");
            press("BACKSPACE");
            check(con.find("sensitivity")->value == con.find("sensitivity")->def, "Backspace resets it");
            press("PGDN");
            check(menu.tab == Menu::Video, "Page Down opens the next section");
            menu.tab = Menu::Weapons;
            frame(2);
            press("RIGHTARROW");
            check(con.find("w_lg_sens")->f == 101, "a weapon has its own sensitivity");
            con.set("w_lg_sens", "100");
        }
    }
    if (part.starts_with("pages")) { logf("%s", fails ? "UI: FAILED" : "UI: all passed"); return fails ? 1 : 0; }

    // Click a grid over every page: nothing may crash, and settings must stay inside their limits.
    menu.tab = 0;
    reload = false;   // the clicks change texture settings hundreds of times; loading once at the end is enough
    int clicks = 0;
    for (int pg : {int(Menu::Play), int(Menu::Stats), int(Menu::Demos), int(Menu::Practice), int(Menu::Home)}) {
        menu.open(Menu::Page(pg));
        for (float y = 80; y < 1060; y += 61)
            for (float x = 60; x < ui.W - 20; x += 97) {
                menu.open(Menu::Page(pg));
                click(x, y);
                while (menu.escape()) {}
                clicks++;
            }
    }
    for (int tb = 0; tb < Menu::TabCount * 2; tb++)
        for (float y = 176; y < 1060; y += 27)
            for (float x = 290; x < ui.W - 20; x += 119) {
                menu.open(Menu::Settings);
                con.set("ui_advanced", tb < Menu::TabCount ? "0" : "1");
                menu.tab = tb % Menu::TabCount;
                click(x, y);
                if (menu.wantsKey()) menu.giveKey("ESCAPE");
                while (menu.escape()) {}
                clicks++;
            }
    logf("ok   %d clicks across every page", clicks);
    reload = true;
    r.reloadTextures();
    const float fov = con.find("cg_fov")->f, vol = con.find("s_volume")->f;
    check(fov >= 60 && fov <= 130 && vol >= 0 && vol <= 1, "sliders keep settings in range");
    {   // every tone works and a user's sound file is decoded
        int silent = 0;
        std::vector<std::string> all{"ui_tick", "ui_press", "ui_go", "ui_back"};
        for (auto& [k, l] : toneNames()) all.push_back(k);
        for (auto& k : all) {
            Pcm p;
            float m = 0;
            if (makeTone(k, p)) for (float v : p.data) m = std::max(m, std::fabs(v));
            silent += m < 0.2f || m > 1.0f;
        }
        check(!silent, "built-in hit sounds");
        const std::string w = dir + "/s.wav";
        {
            std::vector<i16> d(9600);
            for (size_t i = 0; i < d.size(); i++) d[i] = i < 4800 ? 0 : i16(12000 * std::sin(double(i) * 0.1));
            u32 n = u32(d.size() * 2), rate = 48000, bps = 96000, f16 = 16, all = 36 + n;
            u16 one = 1, two = 2, bits = 16;
            std::ofstream f(w, std::ios::binary);
            auto W = [&](const void* p, size_t k) { f.write(static_cast<const char*>(p), long(k)); };
            W("RIFF", 4);
            W(&all, 4);
            W("WAVEfmt ", 8);
            W(&f16, 4);
            W(&one, 2);
            W(&one, 2);
            W(&rate, 4);
            W(&bps, 4);
            W(&two, 2);
            W(&bits, 2);
            W("data", 4);
            W(&n, 4);
            W(d.data(), n);
        }
        Pcm p;
        check(decodeAnyFile(w, p) && p.data.size() > 4700 && p.data.size() < 4810,
            "own sound files load, with leading silence cut");
    }
    con.set("cg_drawInputCmds", "0");
    menu.open(Menu::Settings);
    menu.tab = Menu::Enemies;
    frame(30);
    std::sort(cost.begin(), cost.end());
    logf("ok   menu frame CPU p50 %.2f ms, p99 %.2f ms", cost[cost.size() / 2], cost[cost.size() * 99 / 100]);
    logf("%s", fails ? "UI: FAILED" : "UI: all passed");
    fflush(stdout);
    return fails ? 1 : 0;
}
