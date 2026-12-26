// Everything drawn over the game. Two layouts: Lightning keeps only what helps while tracking (health, armour,
// accuracy,
// damage), Classic adds weapons and ammo. Panels are flat and dark because many players use plain white walls, and the
// values that matter mid-fight are thick bars that can be read without looking away from the target.
#include "game/cgame.h"
#include <ctime>
#include <utility>
using namespace theme;

static Color fade(Color c, double k) { c.a = u8(std::clamp(double(c.a) * k, 0.0, 255.0)); return c; }

static std::string clockText(int s) {
    bool n = s < 0;
    s = std::abs(s);
    return strf("%s%d:%02d", n ? "-" : "", s / 60, s % 60);
}

static constexpr Color kRed{246, 88, 78, 255}, kBlue{96, 150, 255, 255};
static Color kPanel{17, 18, 19, 214};   // its strength is a setting
static Color kText = theme::hi, kAccent = theme::accent;   // both can be chosen

// From c over yellow to red, by how much damage you can still take. Armour counts.
static Color healthColor(int hp, int ar, Color c) {
    const float left = float(survives(hp, ar));
    return left > 45 ? mix(warn, c, (left - 60) / 10) : mix(bad, warn, (left - 25) / 10);
}

bool ClientGame::project(Vec3 p, float& x, float& y, float& depth) const {
    Vec3 d = p - view_.origin;
    depth = dot(d, view_.axis.f);
    if (depth < 1) return false;
    x = float(r_.width()) * (0.5f - dot(d, view_.axis.l) / (depth * std::tan(deg2rad(view_.fovX) / 2)) * 0.5f);
    y = float(r_.height()) * (0.5f - dot(d, view_.axis.u) / (depth * std::tan(deg2rad(view_.fovY) / 2)) * 0.5f);
    return true;
}

void ClientGame::hudCrosshair(double t) {
    if (pred_.stats[STAT_HEALTH] <= 0) return;
    auto& u = u_;
    const float cx = u.W / 2, cy = u.H / 2;
    const CrosshairState st{t, hitTime_, killAt_, true};
    static u64 chRev = ~0ull;
    static int chWeap = -1;
    static Crosshair chCached{};
    const int curWeap = weaponInHand();
    if (chRev != con_.revision || chWeap != curWeap) {
        chRev = con_.revision;
        chWeap = curWeap;
        chCached = crosshairFromSettings(con_);
        if (const std::string own = tune().crosshair; !own.empty()) chCached.shape = std::clamp(atoi(own.c_str()), 0, CROSS_END - 1);
    }
    drawCrosshairAt(r_, chCached, st, float(r_.width()) / 2, float(r_.height()) / 2);
    if (con_.find("cg_streakCounter")->i && fights.streak >= 3 && t - streakAt_ >= 0 && t - streakAt_ < 500) {
        const float k = std::min(float(fights.streak) / 18, 1.0f), sz = std::round((20 + 16 * k) * 0.5f) * 2.0f;
        const std::string n = std::to_string(fights.streak);
        u.text(Font::Number, sz, cx + 41.5f, cy - sz * 0.6f + 1.5f, n, {0, 0, 0, 210});
        u.text(Font::Number, sz, cx + 40, cy - sz * 0.6f, n, mix(kText, kAccent, k));
    }
    if (const double q = t - hurtDirAt_; con_.find("cg_damageDirection")->i && q >= 0 && q < 900) {
        float turn = -angleNormalize180(hurtYaw_ + 180 - pred_.viewangles.y) / 360 - 0.045f;
        turn -= std::floor(turn);
        u.ring(cx, cy, 132, 13, turn, turn + 0.09f, fade({0, 0, 0, 120}, 1 - q / 900));
        u.ring(cx, cy, 132, 8, turn, turn + 0.09f, fade(bad, 1 - q / 900));
    }
}

// ---- health, armour, weapon -------------------------------------------------------------------------------
// A strip from the middle outwards, cut into pieces of 25. 200 always fills it, so a length always means the same
// amount; only when a server gives more than that does the scale grow.
struct Strip {
    const Vital& v;
    Color low, high;   // up to 100, and above
    Color lost, won;   // during the last second
    int useful;   // beyond this it is drawn dark: armour you will not live to use
    template <class Draw> void pieces(float gap, Draw draw) const {   // draw(from, to, top colour, bottom colour), 0-1
        const float now = float(v.now), most = std::max(200.0f, std::ceil(std::max(now, v.then) / 25) * 25),
            steady = std::min(now, v.then), used = float(useful);
        for (float from = 0; from < most; from += 25) {
            const float to = from + 25, end = to / most - (to >= most ? 0 : to == 100 ? gap * 2.4f : gap);
            auto part = [&](float x, float y, Color top, Color bottom) {
                x = std::max(x, from) / most;
                y = std::min(std::min(y, to) / most, end);
                if (y > x) draw(x, y, top, bottom);
            };
            const Color c = from >= 100 ? high : low, faint = a(kText, from >= 100 ? 16 : 30), unused = a(c, 90);
            part(from, to, faint, faint);
            part(0, std::min(steady, used), mix(c, {255, 255, 255, c.a}, 0.08f), mix(c, {0, 0, 0, c.a}, 0.08f));
            part(used, steady, unused, unused);
            part(v.then, now, won, won);
            part(now, v.then, lost, lost);
        }
    }
};

void ClientGame::hudVitals(double t) {
    auto& u = u_;
    const auto& p = pred_;
    const int hp = p.stats[STAT_HEALTH], ar = std::max(p.stats[STAT_ARMOR], 0);
    if (hp <= 0) { health_.reset(); armor_.reset(); return; }
    if (vitalsOf_ != p.clientNum) { vitalsOf_ = p.clientNum; health_.reset(); armor_.reset(); }
    // Above 100 both lose a point a second. A hit never takes just one of each.
    const int lostHp = health_.now - hp, lostAr = armor_.now - ar;
    health_.step(hp, t, lostHp == 1 && lostAr <= 1 && hp >= 100);
    armor_.step(ar, t, lostAr == 1 && lostHp <= 1 && ar >= 100);
    armorSeen_ |= ar > 0;
    // Lightning servers have no armour. Health gets the whole width there.
    const bool alone = lgHud_ && !armorSeen_;
    const float cx = u.W / 2, w = 344, h = 62, y = u.H - 30 - h - rise_, hurt = std::min(health_.hit + armor_.hit, 1.0f);
    const Color own = col("cg_hudHealthColor", clear), plate = col("cg_hudArmorColor", clear);
    const Color white{255, 255, 255, 255}, base = own.a ? own : kText;
    const int left = survives(hp, ar);
    Color hc = healthColor(hp, ar, base);
    if (left <= 30) hc = mix(hc, white, 0.2f - 0.2f * float(std::cos(t * 0.0126)));   // a slow pulse, twice a second
    const Strip life{health_, hc, own.a ? mix(own, white, 0.45f) : blue, mix(bad, white, std::clamp((35 - float(left)) / 10, 0.0f, 1.0f) * 0.7f),
        own.a ? mix(own, white, 0.7f) : good, hp};
    const Color ac = plate.a ? plate : good;
    const Strip armour{armor_, ac, mix(ac, white, 0.4f), bad, mix(ac, white, 0.7f), usefulArmor(hp, ar)};
    const Color number = mix(hc, bad, health_.hit * 0.8f), plates = ar ? ac : mute;
    const std::string hn = std::to_string(hp), an = std::to_string(ar);
    const int look = con_.find("cg_hudVitals")->i;
    if (look == 2) {   // around the crosshair, close enough to read without looking down
        const float cy = u.H / 2;
        // piece by piece, from `at` on, in turns: one side forwards, the other backwards
        auto arc = [&](const Strip& s, float r0, float at, float sweep) {
            const float lo = std::min(at, at + sweep), hi = std::max(at, at + sweep);
            u.ring(cx, cy, r0, 12, lo - 0.004f, hi + 0.004f, {0, 0, 0, 120});
            s.pieces(1.6f / (r0 * 6.28f * std::fabs(sweep)), [&](float x, float y, Color c, Color) {
                u.ring(cx, cy, r0, 7, at + std::min(sweep * x, sweep * y), at + std::max(sweep * x, sweep * y), c);
            });
        };
        auto value = [&](float x, float vy, const std::string& n, Color c, int align) {
            u.text(Font::Number, 26, x + 1.5f, vy + 1.5f, n, {0, 0, 0, 220}, align);
            u.text(Font::Number, 26, x, vy, n, c, align);
        };
        if (alone) {   // below the crosshair, where nobody strafes through it
            arc(life, 112, 0.5f, 0.115f);
            arc(life, 112, 0.5f, -0.115f);
            value(cx, cy + 121, hn, number, 1);
        } else {
            arc(life, 88, 0.63f, 0.24f);
            arc(armour, 88, 0.37f, -0.24f);
            value(cx - 74, cy + 68, hn, number, 2);
            value(cx + 74, cy + 68, an, plates, 0);
        }
    } else if (look == 1) {
        auto value = [&](float x, const std::string& n, Color c, int align) {
            u.text(Font::Number, 64, x + 2, y + 2, n, {0, 0, 0, 220}, align);
            u.text(Font::Number, 64, x, y, n, c, align);
        };
        if (alone)
            value(cx, hn, number, 1);
        else {
            value(cx - 26, hn, number, 2);
            value(cx + 26, an, plates, 0);
        }
    } else if (look <= 0) {
        // Both sides shrink towards the middle, so the length reads out of the corner of the eye.
        auto side = [&](bool l, const Strip& s, float in, float bw) {
            const float by = y + 13, bh = 36;
            s.pieces(2.5f / bw, [&](float a, float b, Color top, Color low) {
                u.grad({l ? cx - in - bw * b : cx + in + bw * a, by, bw * (b - a), bh}, top, low, false);
            });
        };
        const Color back = mix(kPanel, a(bad, std::max(int(kPanel.a), 150)), hurt * 0.55f);
        if (alone) {
            u.box({cx - 1 - w, y, w * 2 + 2, h}, back);
            side(true, life, 66, w - 80);
            side(false, life, 66, w - 80);
            u.text(Font::Number, 54, cx, y + 2, hn, number, 1);
        } else {
            u.box({cx - 1 - w, y, w, h}, back);
            u.box({cx + 1, y, w, h}, mix(kPanel, back, armor_.hit > 0 ? 1.0f : 0.0f));
            side(true, life, 112, w - 128);
            side(false, armour, 112, w - 128);
            u.text(Font::Number, 52, cx - 15, y + 3, hn, number, 2);
            u.text(Font::Number, 52, cx + 15, y + 3, an, plates, 0);
        }
    }

    const int wp = p.weapon, ammo = wp > 0 && wp < 16 ? p.ammo[wp] : 0;
    int n = 0;
    for (int i = 4; i < 9; i++)
        if (p.powerups[i] > int(t)) {
            const int left = (p.powerups[i] - int(t) + 999) / 1000;
            if (left > 999) continue;
            const Rect q{cx + 1 + w + 8, y - 54 - float(n++) * 52, 112, 46};
            u.box(q, kPanel);
            u.image({q.x + 8, q.y + 6, 34, 34}, itemIcons_[25 + i], {255, 255, 255, 255});
            u.text(Font::Number, 32, q.x + q.w - 12, q.y + 4, std::to_string(left), left <= 5 ? bad : kText, 2);
        }
    if (const int item = p.stats[STAT_HOLDABLE_ITEM]; item > 0 && item < kNumItems) {
        const Rect q{cx - 1 - w - 8 - 46, y - 54, 46, 46};
        u.box(q, kPanel);
        u.image({q.x + 6, q.y + 6, 34, 34}, itemIcons_[item], {255, 255, 255, 255});
    }
    if (lgHud_) return;
    if (wp > 0 && wp < WP_COUNT) {
        const Rect q{cx + 1 + w + 2, y, 140, h};
        u.box(q, kPanel);
        u.image({q.x + 12, y + 11, 40, 40}, weaponIcons_[wp], {255, 255, 255, 255});
        if (wp != WP_GAUNTLET && wp != WP_GRAPPLE)
            u.text(Font::Number, 40, q.x + q.w - 14, y + 7, ammo < 0 ? "-" : std::to_string(ammo),
                ammo == 0 ? bad : ammo > 0 && ammo <= 5 && wp != WP_MACHINEGUN && wp != WP_LIGHTNING ? warn : kText, 2);
    }
    if (const int side = con_.find("cg_weaponBar")->i) {
        static const int order[] = {
            WP_GAUNTLET, WP_MACHINEGUN, WP_HMG, WP_SHOTGUN, WP_GRENADE, WP_ROCKET, WP_LIGHTNING, WP_RAILGUN, WP_PLASMA,
            WP_BFG, WP_NAILGUN, WP_PROX, WP_CHAINGUN, WP_GRAPPLE
        };
        std::vector<int> own;
        for (int k : order) if (p.stats[STAT_WEAPONS] & (1 << k)) own.push_back(k);
        const float cw = 72, ch = 32, cnt = float(own.size()),
            x0 = side == 1 ? cx - cnt * cw / 2 : side == 2 ? 20 : u.W - 20 - cw,
            y0 = side == 1 ? y - ch - 8 : u.H / 2 - cnt * ch / 2;
        const int held = weaponInHand();
        for (size_t i = 0; i < own.size(); i++) {
            const int k = own[i], am = p.ammo[k];
            const Rect q{side == 1 ? x0 + float(i) * cw : x0, side == 1 ? y0 : y0 + float(i) * ch, cw, ch};
            const bool sel = k == held, dry = am == 0 && k != WP_GAUNTLET;
            u.box(q, kPanel);
            if (sel) u.box({q.x, q.y + ch - 4, cw, 4}, kText);
            u.image({q.x + 8, q.y + 3, 24, 24}, weaponIcons_[k],
                dry ? Color{150, 80, 80, 190} : Color{255, 255, 255, 255});
            if (k != WP_GAUNTLET && k != WP_GRAPPLE && am >= 0)
                u.text(Font::Number, 20, q.x + cw - 8, q.y + 5, std::to_string(am),
                    am == 0 ? bad : am <= 5 ? warn : sel ? kText : dim, 2);
        }
    }
}

// ---- lightning gun ------------------------------------------------------------------------------------------
void ClientGame::hudFight(double t) {
    auto& u = u_;
    const float cx = u.W / 2, h = 62, y = u.H - 30 - h - rise_, w = 214, off = 1 + 344 + 2;
    const bool on = fights.active();
    const LgFight& f = on ? fights.now : fights.last;
    const bool any = f.shots > 0 || f.taken > 0;
    const Color num = on ? kText : dim;
    if (lgHud_ && con_.find("cg_lgPanel")->i && pred_.stats[STAT_HEALTH] > 0) {
        const Rect d{cx - off - w, y, w, h}, c{cx + off, y, w, h};
        u.box(d, kPanel);
        u.box(c, kPanel);
        const float share = f.dealt + f.taken > 0 ? float(f.dealt) / float(f.dealt + f.taken) : 0.5f, bw = w - 28,
            k = u.anim(7001, share, 90);
        // damage: yours against theirs
        u.text(Font::Number, 32, d.x + 14, y + 9, any ? std::to_string(f.dealt) : "-", any ? kAccent : dim);
        u.text(Font::Number, 32, d.x + w - 14, y + 9, any ? std::to_string(f.taken) : "-", num, 2);
        u.box({d.x + 14, y + h - 12, bw * k - 1, 5}, any ? kAccent : hair);
        u.box({d.x + 14 + bw * k + 1, y + h - 12, bw * (1 - k) - 1, 5}, any ? dim : hair);
        const int am = pred_.ammo[WP_LIGHTNING];
        u.text(Font::Number, 36, c.x + 14, y + 6, any ? strf("%.0f%%", double(f.accuracy())) : "-", any ? kAccent : dim);
        u.text(Font::Number, 18, c.x + w - 14, y + 8, any ? strf("%d / %d", f.hits, f.shots) : "", dim, 2);
        u.text(Font::Body, 15, c.x + w - 14, y + 28, am > 0 ? strf("%d left", am) : fights.totalShots
            ? strf("match %.0f%%", 100.0 * fights.totalHits / fights.totalShots) : "", am > 0 && am <= 20 ? bad : mute,
            2);
        const float tw = bw / 40;
        const size_t n = fights.recent.size();
        for (size_t i = 0; i < 40; i++) {
            const bool have = i + n >= 40, hit = have && fights.recent[i + n - 40];
            u.box({c.x + 14 + tw * float(i), y + h - (hit ? 16 : 10), tw - 1.2f, hit ? 9.0f : 3.0f},
                hit ? kAccent : have ? mute : a(kText, 24));
        }
    }
    // The result of a fight, gone early when the next one is already on.
    const double age = t - fights.lastEnd;
    if (!con_.find("cg_lgRecap")->i || age < 0 || age > (on && fights.now.shots > 8 ? 1500 : 4600)
        || fights.last.shots <= 0)
        return;
    const LgFight& l = fights.last;
    const double k = std::clamp(age / 90, 0.0, 1.0) * std::clamp((4600 - age) / 250, 0.0, 1.0);
    const std::string head = l.won > 0 ? "Won against " : l.won < 0 ? "Lost to " : "Fight with ",
        name = r_.ellipsize(Font::Title, 24 * u.s, l.opponent, 320 * u.s);
    std::vector<std::pair<std::string, std::string>> cell = {
        {strf("%.0f%%", double(l.accuracy())), "accuracy"},
        {l.theirShots > 0 ? strf("%.0f%%", double(l.theirAccuracy())) : "-", "theirs"},
        {std::to_string(l.dealt), "dealt"},
        {std::to_string(l.taken), "taken"},
        {std::to_string(l.streak), "in a row"}
    };
    if (l.aimed && std::fabs(l.behind) >= 0.5f)
        cell.push_back({strf("%.0f", double(std::fabs(l.behind))), l.behind > 0 ? "units behind" : "units ahead"});
    if (l.react) cell.push_back({strf("%d ms", l.react), "to follow"});
    const float hw = u.width(Font::Title, 24, head), nw = u.width(Font::Title, 24, name);
    float tw = 40 + hw + nw + 24;
    for (auto& [v, n] : cell) tw += u.width(Font::Number, 24, v) + u.width(Font::Body, 17, n) + 8 + 24;
    float x = cx - tw / 2;
    const float ry = 84;
    u.box({x, ry, tw, 50}, fade({17, 18, 19, 236}, k));
    x += 20;
    x += u.text(Font::Title, 24, x, ry + 12, head, fade(l.won > 0 ? good : l.won < 0 ? bad : dim, k));
    x += u.text(Font::Title, 24, x, ry + 12, name, fade(kText, k)) + 30;
    for (auto& [v, n] : cell) {
        x += u.text(Font::Number, 24, x, ry + 11, v, fade(&v == &cell[0].first ? kAccent : kText, k)) + 8;
        x += u.text(Font::Body, 17, x, ry + 17, n, fade(mute, k)) + 24;
    }
}

// ---- clock and score ------------------------------------------------------------------------------------------
void ClientGame::syncHudCs() {
    hudGametype_ = atoi(infoValue(gs_.cs[CS_SERVERINFO], "g_gametype").c_str());
    const std::string& wu = gs_.cs[CS_WARMUP];
    const std::string wt = infoValue(wu, "time");
    hudWarmup_ = wt.empty() ? atoi(wu.c_str()) : atoi(wt.c_str());
    hudLevelStart_ = atoi(gs_.cs[CS_LEVEL_START].c_str());
    for (auto k : {hudGametype_ == 4 ? "roundlimit" : "fraglimit", "fraglimit", "scorelimit", "capturelimit", "roundlimit"})
        if ((hudLimit_ = atoi(infoValue(gs_.cs[CS_SERVERINFO], k).c_str())) > 0) break;
}

void ClientGame::hudMatch(double t) {
    auto& u = u_;
    const auto& p = pred_;
    const float cx = u.W / 2, y = 0, h = 48, cw = 116, sw = 262;
    const int gt = hudGametype_, start = hudLevelStart_, warm = hudWarmup_;
    // time left, when there is a limit; afterwards how long it has been over
    auto levelClock = [&](int played) {
        const int limit = match_.timelimit * 60000;
        if (!limit || !con_.find("cg_levelTimerDirection")->i) return played;
        return played < limit ? limit - played + 999 : played - limit;
    };
    u.box({cx - cw / 2, y, cw, h}, kPanel);
    u.text(Font::Number, warm ? 24 : 34, cx, y + (warm ? 10 : 4),
        warm < 0 ? "Warmup" : warm > int(t) ? "Starting"
        : clockText(levelClock(matchClock(t) - start) / 1000), warm ? warn : kText, 1);
    auto side = [&](bool left, const std::string& nm, const std::string& score, Color c, bool strong,
        const std::string& note = "") {
        const Rect q{left ? cx - cw / 2 - 2 - sw : cx + cw / 2 + 2, y, sw, h};
        u.box(q, kPanel);
        if (c.a) u.box({q.x, y + h - 3, sw, 3}, c);
        u.text(Font::Number, 36, left ? q.x + q.w - 14 : q.x + 14, y + 2, score, strong ? kText : dim, left ? 2 : 0);
        const float x = left ? q.x + 16 : q.x + q.w - 16;
        u.textFit(Font::Strong, 19, x, y + (note.empty() ? 13 : 5), sw - 100, nm, strong ? kText : dim, left ? 0 : 2);
        if (!note.empty()) u.text(Font::Body, 15, x, y + 26, note, mute, left ? 0 : 2);
    };
    const int s1v = atoi(gs_.cs[CS_SCORES1].c_str()), s2v = atoi(gs_.cs[CS_SCORES2].c_str());
    auto sc = [](int v) { return v <= -999 ? std::string("-") : std::to_string(v); };
    if (gt >= 3) {
        int ra = 0, ba = 0;
        for (auto& s : scores_)
            if (s.alive) {
                const int tm = clients_[size_t(s.client)].team;
                ra += tm == TEAM_RED;
                ba += tm == TEAM_BLUE;
            }
        const bool rounds = gt == 4 || gt == 9;
        const int me = clients_[size_t(p.clientNum & 63)].team;
        side(true, "Red", sc(s1v), kRed, me != TEAM_BLUE, rounds && ra + ba ? strf("%d alive", ra) : "");
        side(false, "Blue", sc(s2v), kBlue, me != TEAM_RED, rounds && ra + ba ? strf("%d alive", ba) : "");
    } else if (p.clientNum >= 0 && p.clientNum < 64 && (p.pm_type != PM_SPECTATOR || (p.pm_flags & PMF_FOLLOW))) {
        const int me = p.persistant[PERS_SCORE];
        const bool lead = me >= s1v;
        int rival = -1;
        if (gt == 1)
            for (int i = 0; i < 64; i++)
                if (i != p.clientNum && clients_[size_t(i)].valid && clients_[size_t(i)].team == TEAM_FREE) rival = i;
        side(true, clients_[size_t(p.clientNum)].name, std::to_string(me), kAccent, true);
        side(false, rival >= 0 ? clients_[size_t(rival)].name : lead ? "Second" : "Leader", sc(lead ? s2v : s1v), clear,
            !lead);
    } else {
        side(true, "Leader", sc(s1v), clear, true);
        side(false, "Second", sc(s2v), clear, false);
    }
    std::string note;
    if ((p.pm_flags & PMF_FOLLOW) && p.clientNum < 64)
        note = "Watching " + clients_[size_t(p.clientNum)].name + "^7";
    else if (p.pm_type == PM_SPECTATOR && net.live)
        note = "Watching. Fire follows a player, Escape opens the menu to join.";
    if (!note.empty() && !(t - fights.lastEnd >= 0 && t - fights.lastEnd < 4600)) {
        const float w = u.width(Font::Strong, 18, note) + 28;
        u.box({cx - w / 2, y + h + 8, w, 32}, kPanel);
        u.text(Font::Strong, 18, cx, y + h + 14, note, kText, 1);
    }
}

// ---- your team ---------------------------------------------------------------------------------------------------
// Health and armour come with every update of a teammate. The server sends the same numbers for enemies; those are
// never shown anywhere.
void ClientGame::hudTeam(double) {
    if (!con_.find("cg_drawTeamOverlay")->i || !cur_) return;
    const int me = pred_.clientNum, team = clients_[size_t(me & 63)].team;
    if (team != TEAM_RED && team != TEAM_BLUE) return;
    auto& u = u_;
    std::vector<const CEnt*> v;
    for (int i = 0; i < 64; i++) {
        auto& c = ents_[size_t(i)];
        if (i != me && clients_[size_t(i)].valid && clients_[size_t(i)].team == team && c.valid
            && c.cur.eType == ET_PLAYER && c.lastSeen > now_ - 1500)
            v.push_back(&c);
    }
    if (v.empty()) return;
    const float w = 268, rh = 28, x = 0;
    float y = u.H * 0.42f - float(v.size()) * rh / 2;
    for (auto* c : v) {
        const auto& e = c->cur;
        const bool dead = (e.eFlags & i32(EF_DEAD)) || e.health <= 0;
        u.box({x, y, w, rh - 2}, kPanel);
        u.textFit(Font::Strong, 17, x + 12, y + 4, 128, clients_[size_t(e.number)].name, dead ? mute : kText);
        if (dead)
            u.text(Font::Body, 16, x + w - 12, y + 5, "dead", mute, 2);
        else {
            if (e.weapon > 0 && e.weapon < WP_COUNT)
                u.image({x + 146, y + 3, 20, 20}, weaponIcons_[e.weapon], {255, 255, 255, 255});
            u.text(Font::Number, 19, x + 214, y + 3, std::to_string(e.health), healthColor(e.health, e.armor, kText), 2);
            u.text(Font::Number, 19, x + w - 12, y + 3, std::to_string(std::max(e.armor, 0)), e.armor > 0 ? good : mute,
                2);
        }
        y += rh;
    }
}

// When something was picked up, servers that allow timers say when it returns. Shown only where you can see the spot.
void ClientGame::hudItems(double t) {
    if (!con_.find("cg_itemTimers")->i || !cur_) return;
    auto& u = u_;
    for (auto& e : cur_->entities) {
        if (e.eType != ET_ITEM || !(e.eFlags & i32(EF_NODRAW)) || e.time2 <= 0 || double(e.time) <= t) continue;
        const Vec3 p = ents_[size_t(e.number)].origin + Vec3{0, 0, 10};
        float x, y, d;
        if (!project(p, x, y, d) || d > 2000) continue;
        Trace tr;
        map_.trace(tr, view_.origin, p, {}, {}, CONTENTS_SOLID);
        if (tr.fraction < 1) continue;
        const float left = float(double(e.time) - t), k = std::clamp(left / float(e.time2), 0.0f, 1.0f),
            sz = std::clamp(9000 / d, 13.0f, 34.0f), tsz = std::round(sz * 0.95f * 0.5f) * 2.0f;
        x /= u.s;
        y /= u.s;
        u.ring(x, y, sz, sz * 0.34f, 0, 1, {0, 0, 0, 130});
        u.ring(x, y, sz, sz * 0.22f, 0, 1 - k, kText);
        const std::string sec = strf("%.0f", std::ceil(double(left) / 1000));
        u.text(Font::Number, tsz, x + 1, y - sz * 0.56f + 1, sec, {0, 0, 0, 220}, 1);
        u.text(Font::Number, tsz, x, y - sz * 0.56f, sec, left < 5000 ? warn : kText, 1);
    }
}

// ---- messages ---------------------------------------------------------------------------------------------------
void ClientGame::hudMessages(double t) {
    auto& u = u_;
    const float cx = u.W / 2;
    const double age = t - centerTime_;
    if (age >= 0 && age < 2500 && !center_.empty()) {
        const double k = std::min(1.0, (2500 - age) / 300);
        float y = u.H * 0.24f;
        size_t i = 0;
        while (i <= center_.size()) {
            size_t e = center_.find('\n', i);
            if (e == center_.npos) e = center_.size();
            const std::string l = center_.substr(i, e - i);
            if (const float w = u.width(Font::Title, 27, l); w > 0) {
                u.box({cx - w / 2 - 16, y, w + 32, 40}, fade(kPanel, k * 0.85));
                u.text(Font::Title, 27, cx, y + 4, l, fade(kText, k), 1);
                y += 42;
            }
            i = e + 1;
        }
    }
    if (const double q = t - pickupTime_; !lgHud_ && q >= 0 && q < 2200 && con_.find("cg_drawItemPickups")->i) {
        const double k = std::min(1.0, (2200 - q) / 300);
        const float w = u.width(Font::Strong, 21, pickup_) + 62, y = u.H - 76;
        u.box({0, y, w + 12, 46}, fade(kPanel, k));
        u.image({12, y + 7, 32, 32}, pickupIcon_, fade({255, 255, 255, 255}, k));
        u.text(Font::Strong, 21, 54, y + 10, pickup_, fade(kText, k));
    }
    float y = 0;
    if (con_.find("cg_hudKillFeed")->i)
        for (auto& o : obits_) {
            const double q = t - o.t;
            if (q < 0 || q > 5000) continue;
            const double k = std::min(1.0, (5000 - q) / 300);
            const float wb = u.width(Font::Strong, 18, o.b), wa = u.width(Font::Strong, 18, o.a),
                tot = wa + wb + (wa > 0 ? 66 : 58), x = u.W - tot;
            const Color back = o.self ? o.won ? kAccent : bad : kPanel;   // your own kills and deaths stand out
            u.box({x, y, tot, 32}, fade(back, k));
            u.text(Font::Strong, 18, x + 12, y + 6, o.self ? stripColors(o.a) : o.a, fade(o.self ? ink : o.ca, k));
            const float ix = x + 12 + wa + (wa > 0 ? 9 : 0);
            // red and orange icons need something dark behind them
            if (o.self) u.box({ix - 3, y, 30, 32}, fade(ink, k));
            if (o.weapon > 0)
                u.image({ix, y + 4, 24, 24}, weaponIcons_[o.weapon], fade({255, 255, 255, 255}, k));
            else
                u.text(Font::Strong, 18, ix + 12, y + 6, "x", fade(bad, k), 1);
            u.text(Font::Strong, 18, x + tot - 12, y + 6, o.self ? stripColors(o.b) : o.b, fade(o.self ? ink : o.cb, k),
                2);
            y += 34;
        }
    int shown = 0;
    float cy = u.H - (lgHud_ ? 140 : 160);
    if (con_.find("cg_hudChat")->i || showChat)
        for (auto it = lines_.rbegin(); it != lines_.rend() && shown < (showChat ? 16 : 7); ++it) {
            const double q = t - it->t;
            if (!showChat && (q > 7000 || q < 0 || (!it->chat && q > 3500))) continue;
            const double k = showChat ? 1 : std::min(1.0, ((it->chat ? 7000 : 3500) - q) / 400);
            const float sz = it->chat ? 20 : 17,
                w = std::min(u.width(it->chat ? Font::Strong : Font::Body, sz, it->s), 860.0f);
            if (w <= 0) continue;
            u.box({0, cy, w + 24, 28}, fade({17, 18, 19, u8(it->chat ? 200 : 150)}, k));
            u.textFit(it->chat ? Font::Strong : Font::Body, sz, 12, cy + (it->chat ? 3 : 5), 860, it->s,
                fade(it->chat ? kText : dim, k));
            cy -= 28;
            shown++;
        }
}

void ClientGame::hudPlums(double t) {
    auto& u = u_;
    for (auto& q : plums_) {
        const float k = float((t - q.start) / 900);
        if (k < 0) continue;
        Vec3 w = q.pos + q.vel * (k * 0.9f);
        w.z += 20 - 40 * k * k;
        float x, yy, d;
        if (project(w, x, yy, d)) {
            const float sz = std::round(std::clamp(24 + float(q.value) * 0.12f, 24.0f, 46.0f)
                * std::clamp(con_.find("cg_damagePlumSize")->f, 0.4f, 3.0f) * 0.5f) * 2.0f;
            const std::string val = std::to_string(q.value);
            u.text(Font::Number, sz, x / u.s + 1.5f, yy / u.s + 1.5f, val, fade({0, 0, 0, 220}, 1 - k * k), 1);
            u.text(Font::Number, sz, x / u.s, yy / u.s, val, fade(q.c, 1 - k * k), 1);
        }
    }}

void ClientGame::hudNames(double t) {
    if (!cur_ || !others_) return;
    auto& u = u_;
    const Vec3 f = view_.axis.f;
    float best = 1;
    int hit = -1;
    // only what is actually in line of sight
    for (auto& e : others_->entities)
        if (e.eType == ET_PLAYER && !(e.eFlags & i32(EF_DEAD)) && e.number != pred_.clientNum) {
            if (e.powerups & (1 << 7) ) continue;
            Trace k;
            k.endpos = {};
            const Vec3 o = ents_[size_t(e.number)].origin;
            Map::traceBox(k, view_.origin, view_.origin + f * 8192, {}, {}, o + Vec3{-15, -15, -24},
                o + Vec3{15, 15, 32}, CONTENTS_BODY);
            if (k.fraction < best) { best = k.fraction; hit = e.clientNum; }
        }
    if (hit >= 0) {   // somebody is there; is a wall in between?
        Trace tr;
        map_.trace(tr, view_.origin, view_.origin + f * (8192 * best), {}, {}, CONTENTS_SOLID);
        if (tr.fraction >= 1) { crossClient_ = hit; crossTime_ = t; }
    }
    const int me = clients_[size_t(pred_.clientNum & 63)].team;
    const double q = t - crossTime_;
    if (crossClient_ >= 0 && q >= 0 && q < 500 && con_.find("cg_hudStyle")->i) {
        const bool en = isEnemy(crossClient_);
        if (!en || con_.find("cg_enemyCrosshairNames")->i) {
            const double k = std::min(1.0, (500 - q) / 250);
            std::string n = clients_[size_t(crossClient_)].name;
            if (const auto& e = ents_[size_t(crossClient_)].cur; !en && e.health > 0)
                n += strf("^7  %d / %d", e.health, std::max(e.armor, 0));
            const float w = u.width(Font::Strong, 18, n) + 20, y = u.H / 2 + 46;
            u.box({u.W / 2 - w / 2, y, w, 27}, fade({17, 18, 19, 170}, k));
            u.text(Font::Strong, 18, u.W / 2, y + 3, n, fade(en ? kText : good, k), 1);
        }
    }
    if (con_.find("cg_teammateNames")->i && (me == TEAM_RED || me == TEAM_BLUE))
        for (auto& e : others_->entities)
            if (e.eType == ET_PLAYER && e.number != pred_.clientNum && !(e.eFlags & i32(EF_DEAD))
                && clients_[size_t(e.clientNum & 63)].team == me) {
                float x, y, d;
                if (project(ents_[size_t(e.number)].origin + Vec3{0, 0, 50}, x, y, d) && d < 2500) {
                    const std::string& n = clients_[size_t(e.clientNum & 63)].name;
                    const float w = u.width(Font::Strong, 16, n) + 14;
                    u.box({x / u.s - w / 2, y / u.s - 4, w, 23}, {17, 18, 19, 140});
                    u.text(Font::Strong, 16, x / u.s, y / u.s - 1, n, good, 1);
                }
            }
}

// ---- scoreboard --------------------------------------------------------------------------------------------------
std::vector<RosterLine> ClientGame::roster() const {
    std::vector<RosterLine> v;
    for (int i = 0; i < 64; i++) {
        auto& c = clients_[size_t(i)];
        if (!c.valid) continue;
        RosterLine l;
        l.client = i;
        l.name = c.name;
        l.team = c.team;
        l.steam = c.steam;
        l.model = c.model;
        l.self = haveState_ && i == pred_.clientNum;
        for (auto& s : scores_) if (s.client == i) { l.score = s.score; l.ping = s.ping; }
        v.push_back(l);
    }
    std::sort(v.begin(), v.end(), [](auto& x, auto& y) {
        return x.team != y.team ? x.team < y.team : x.score != y.score ? x.score > y.score : x.client < y.client;
    });
    return v;
}

// Somebody's Steam picture. Bots, and people whose picture is still on its way, get the icon of their model.
void ClientGame::face(Rect q, int client) {
    const Client& c = clients_[size_t(client)];
    int m = pictureOf ? pictureOf(c.steam, false) : -1;
    if (m < 0 && !c.model.empty()) {
        m = r_.registerMaterial("models/players/" + c.model.substr(0, c.model.find('/')) + "/icon_default", Surface::Ui);
        if (!r_.imageReady(m)) m = -1;
    }
    if (m >= 0) u_.image(q, m, {255, 255, 255, 255});
}

void ClientGame::hudScores(double) {
    auto& u = u_;
    const int gt = atoi(infoValue(gs_.cs[0], "g_gametype").c_str());
    const bool teams = gt >= 3;
    std::vector<ScoreLine> all = scores_;
    for (int i = 0; i < 64; i++)
        if (clients_[size_t(i)].valid && std::none_of(all.begin(), all.end(), [&](auto& s) { return s.client == i; })) {
            ScoreLine s;
            s.client = i;
            s.ping = -1;
            all.push_back(s);
        }
    int count[4] = {};
    for (auto& s : all) if (clients_[size_t(s.client)].valid) count[clients_[size_t(s.client)].team & 3]++;
    const int n0 = teams ? std::max(count[TEAM_RED], count[TEAM_BLUE]) : count[TEAM_FREE];
    const float w = teams ? 1400 : 900, rh = n0 > 14 ? 30 : 36, x0 = (u.W - w) / 2,
        tot = 100 + (teams ? 54 : 0) + 34 + float(std::max(n0, 1)) * rh + (count[TEAM_SPEC] ? 52 : 16),
        y0 = std::max((u.H - tot) * 0.38f, 84.0f);
    u.box({x0, y0, w, tot}, {14, 15, 17, 246}, 8);
    const std::string map = gs_.cs[3].empty() ? mapName : gs_.cs[3];
    u.textFit(Font::Display, 36, x0 + 24, y0 + 14, w - 240, map, kText);
    u.textFit(Font::Body, 18, x0 + 24, y0 + 58, w - 240, infoValue(gs_.cs[0], "sv_hostname"), dim);
    u.text(Font::Number, 32, x0 + w - 24, y0 + 15, clockText((int(now_) - atoi(gs_.cs[CS_LEVEL_START].c_str())) / 1000),
        kText, 2);
    u.text(Font::Body, 17, x0 + w - 24, y0 + 58, strf("%d playing", int(count[0] + count[1] + count[2])), mute, 2);
    auto column = [&](int team, float x, float cw) {
        float y = y0 + 98;
        if (teams) {
            const Color c = team == TEAM_RED ? kRed : kBlue;
            u.text(Font::Title, 26, x + 24, y + 6, team == TEAM_RED ? "Red" : "Blue", c);
            u.text(Font::Number, 38, x + cw - 24, y - 3, gs_.cs[size_t(team == TEAM_RED ? CS_SCORES1 : CS_SCORES2)], kText,
                2);
            y += 46;
            u.box({x + 12, y, cw - 24, 3}, c);
            y += 8;
        }
        const float c[6] = {cw - 24, cw - 88, cw - 152, cw - 230, cw - 320, cw - 412};
        static const char* hd[6] = {"Ping", "Min", "Acc", "K / D", "Damage", "Score"};
        for (int i = 0; i < 6; i++) u.text(Font::Body, 16, x + c[i], y + 2, hd[i], mute, 2);
        y += 28;
        for (auto& s : all) {
            auto& ci = clients_[size_t(s.client)];
            if (!ci.valid || ci.team != team) continue;
            const bool me = s.client == pred_.clientNum;
            const Color k = me || s.alive ? theme::hi : mute, k2 = me ? theme::hi : s.alive ? dim : mute;
            if (me) u.box({x + 12, y, cw - 24, rh - 2}, pick, 5);
            const float ty = y + (rh - 24) / 2;
            face({x + 20, y + 4, rh - 8, rh - 8}, s.client);
            u.textFit(Font::Strong, 19, x + 20 + rh, ty, cw - 486 - rh, me || !s.alive ? stripColors(ci.name) : ci.name, k);
            u.text(Font::Number, 19, x + c[0], ty, s.ping < 0 ? "-" : std::to_string(s.ping),
                s.ping > 120 ? bad : s.ping > 80 ? warn : k2, 2);
            u.text(Font::Number, 19, x + c[1], ty, std::to_string(s.time), k2, 2);
            u.text(Font::Number, 19, x + c[2], ty, s.accuracy ? strf("%d%%", s.accuracy) : "-", k2, 2);
            u.text(Font::Number, 19, x + c[3], ty, s.kills || s.deaths ? strf("%d / %d", s.kills, s.deaths) : "-", k2,
                2);
            u.text(Font::Number, 19, x + c[4], ty, s.damage ? std::to_string(s.damage) : "-", k2, 2);
            u.text(Font::Number, 21, x + c[5], ty - 1, s.ping < 0 && !s.score ? "-" : std::to_string(s.score), k, 2);
            y += rh;
        }
        return y;
    };
    const float y = teams ? std::max(column(TEAM_RED, x0, w / 2), column(TEAM_BLUE, x0 + w / 2, w / 2))
        : column(TEAM_FREE, x0, w);
    if (count[TEAM_SPEC]) {
        float sx = x0 + 24 + u.text(Font::Body, 18, x0 + 24, y + 16, "Watching", mute) + 16;
        for (int i = 0; i < 64; i++) {
            const Client& c = clients_[size_t(i)];
            if (!c.valid || c.team != TEAM_SPEC) continue;
            const float nw = u.width(Font::Body, 18, c.name);
            if (sx + 30 + nw > x0 + w - 24) { u.text(Font::Body, 18, sx, y + 16, "...", mute); break; }
            face({sx, y + 15, 24, 24}, i);
            sx += 30 + u.text(Font::Body, 18, sx + 30, y + 16, c.name, dim) + 18;
        }
    }
}

void ClientGame::hudAccuracy(double t) {
    if (!showAcc || t - accAt_ > 4000 || accAt_ > t + 50) return;
    auto& u = u_;
    const float x = u.W - 210;
    float y = u.H * 0.3f;
    for (int w = 1; w < WP_COUNT; w++) {
        if (acc_[w] <= 0) continue;
        u.box({x, y, 210, 38}, kPanel);
        u.image({x + 12, y + 5, 28, 28}, weaponIcons_[w], {255, 255, 255, 255});
        u.text(Font::Number, 26, u.W - 16, y + 3, strf("%d%%", acc_[w]), w == WP_LIGHTNING ? kAccent : kText, 2);
        y += 40;
    }
    if (y == u.H * 0.3f) {
        u.box({x, y, 210, 38}, kPanel);
        u.text(Font::Strong, 18, x + 14, y + 9, "No hits yet", dim);
    }
}

// ---- performance, speed, keys --------------------------------------------------------------------------------------
// Frames per second and the last twelve seconds of the connection, counted whatever is shown.
static double g_low = 0;
void ClientGame::perfStep(double ms) {
    static double acc = 0;
    static int n = 0;
    static std::vector<float> win;
    acc += ms;
    if (win.capacity() < 8192) win.reserve(8192);
    if (win.size() < 16384) win.push_back(float(ms));
    n++;
    if (acc >= 250) {
        fps_ = n * 1000 / acc;
        if (!win.empty()) {
            const size_t k = win.size() - std::max<size_t>(1, win.size() / 100);
            std::nth_element(win.begin(), win.begin() + long(k), win.end());
            double sum = 0;
            for (size_t i = k; i < win.size(); i++) sum += win[i];
            const double avg1 = sum / double(win.size() - k);
            g_low = avg1 > 0 ? 1000.0 / avg1 : fps_;
        }
        win.clear();
        acc = 0;
        n = 0;
    }
    if (net.live && now_ - lagAt_ > 100) {
        lagAt_ = now_;
        lag_.push_back({net.ping, net.loss});
        if (lag_.size() > 118) lag_.pop_front();
    }
    if (now_ < lagAt_) lagAt_ = now_;
}

void ClientGame::hudPerf() {
    auto& u = u_;
    const float cx = u.W / 2;
    static int clkH = 0, clkM = -1;
    static i64 clkAt = 0;
    static std::string cachedLine;
    static u64 cachedKey = ~0ull;
    const double shown = fps_, low = g_low;
    const bool drawClk = con_.find("cg_drawClock")->i != 0;
    const bool drawFps = con_.find("cg_drawFPS")->i != 0;
    const int lag = con_.find("cg_lagometer")->i;
    if (const i64 at = nowNs(); drawClk && at - clkAt > 250000000LL) {
        clkAt = at;
        const time_t now = ::time(nullptr);
        if (const tm* c = localtime(&now)) { clkH = c->tm_hour; clkM = c->tm_min; }
    }
    const bool trouble = net.live && (net.loss > 0.5f || net.ping > 120);
    const int iShown = int(shown + 0.5), iLow = int(low + 0.5), iLoss = int(net.loss * 10.0f + 0.5f);
    const u64 key = u64(drawClk) | (u64(drawFps) << 1) | (u64(lag != 0) << 2) | (u64(net.live) << 3)
        | (u64(clkH & 31) << 4) | (u64(clkM & 63) << 9) | (u64(iShown & 65535) << 15)
        | (u64(iLow & 65535) << 31) | (u64(net.ping & 1023) << 47) | (u64(iLoss & 127) << 57);
    if (key != cachedKey) {
        cachedKey = key;
        cachedLine.clear();
        if (drawClk && clkM >= 0) cachedLine = strf("%02d:%02d   ", clkH, clkM);
        if (drawFps) cachedLine += strf("%d fps, 1%% %d", iShown, iLow);
        if (lag && net.live)
            cachedLine += strf("%s%d ms%s", cachedLine.empty() || cachedLine.ends_with(" ") ? "" : "   ", net.ping,
                net.loss > 0 ? strf("   %.1f%% lost", double(net.loss)).c_str() : "");
    }
    if (!cachedLine.empty()) {
        const float w = u.width(Font::Number, 17, cachedLine) + 24;
        u.box({u.W - w, u.H - 27, w, 27}, kPanel);
        u.text(Font::Number, 17, u.W - 12, u.H - 23, cachedLine, trouble ? bad : dim, 2);
    }
    if (lag > 1 && net.live) {   // the last twelve seconds: ping, red where something got lost
        const float gw = 236, gh = 40, x = u.W - gw, y = u.H - 27 - gh;
        u.box({x, y, gw, gh}, kPanel);
        for (size_t i = 0; i < lag_.size(); i++) {
            const float v = std::clamp(float(lag_[i].ping) / 150, 0.03f, 1.0f) * (gh - 6);
            u.box({x + gw - float(lag_.size() - i) * 2, y + gh - v, 1.6f, v}, lag_[i].loss > 0 ? bad : lag_[i].ping > 100 ? warn : dim);
        }
    }
    if (const int m = con_.find("cg_speedometer")->i; m && pred_.stats[STAT_HEALTH] > 0) {
        const float s = std::sqrt(pred_.velocity.x * pred_.velocity.x + pred_.velocity.y * pred_.velocity.y),
            y = u.H / 2 + 92;
        u.box({cx - 34, y, 68, 30}, {17, 18, 19, 170});
        u.text(Font::Number, 23, cx, y + 1, strf("%.0f", double(s)), kText, 1);
        if (m > 1) {
            speeds_.push_back(s);
            if (speeds_.size() > 200) speeds_.erase(speeds_.begin());
            u.box({cx - 104, y + 34, 208, 58}, {17, 18, 19, 170});
            for (size_t i = 1; i < speeds_.size(); i++)
                u.line(cx - 100 + float(i - 1), y + 88 - std::min(speeds_[i - 1] / 1000, 1.0f) * 50,
                    cx - 100 + float(i), y + 88 - std::min(speeds_[i] / 1000, 1.0f) * 50, 2, kAccent);
        }
    }
    if (const int keys = con_.find("cg_drawInputCmds")->i; (keys == 1 || (keys && pred_.pm_flags & PMF_FOLLOW)) && pred_.stats[STAT_HEALTH] > 0) {
        // same position settings as the original: a 640x480 grid
        const float k = std::clamp(con_.find("cg_drawInputCmdsSize")->f, 8.0f, 64.0f) * 1.4f, g = k + 2,
            x0 = cx + (con_.find("cg_drawInputCmdsX")->f - 320) * 2.25f - g * 1.5f,
            y0 = std::min(con_.find("cg_drawInputCmdsY")->f * 2.25f, u.H - 34 - 68 - 14 - g) - g;
        auto key = [&](float c, float r, const char* ic, bool on) {
            u.box({x0 + c * g, y0 + r * g, k, k}, on ? kText : kPanel);
            u.icon(ic, k * 0.42f, x0 + c * g + k / 2, y0 + r * g + k / 2, on ? ink : mute);
        };
        key(1, 0, "\uE70E", pred_.forwardmove > 0);
        key(0, 1, "\uE76B", pred_.rightmove < 0);
        key(1, 1, "\uE70D", pred_.forwardmove < 0);
        key(2, 1, "\uE76C", pred_.rightmove > 0);
        if (pred_.upmove > 0)
            key(2, 0, "\uE74A", true);
        else if (pred_.upmove < 0)
            key(2, 0, "\uE74B", true);
    }
}

void ClientGame::hud(double t, double ms) {
    matchFrame(t);
    if (!con_.find("cg_drawStatus")->i) return;
    u_.begin(float(ms), hudScale_);
    kPanel.a = u8(std::clamp(con_.find("cg_hudOpacity")->f, 0.0f, 1.0f) * 255);
    kText = col("cg_hudColor", theme::hi);
    kAccent = col("cg_hudAccent", theme::accent);
    rise_ = std::clamp(con_.find("cg_hudRise")->f, 0.0f, 400.0f);
    // Automatic layout: an LG server is one where the player carries a lightning gun but no other main weapon.
    if (const int mode = con_.find("ui_hud")->i; mode)
        lgHud_ = mode == 1;
    else if (pred_.stats[STAT_HEALTH] > 0 && pred_.pm_type != PM_SPECTATOR) {
        const int w = pred_.stats[STAT_WEAPONS];
        lgHud_ = (w & (1 << WP_LIGHTNING))
            && !(w & (1 << WP_ROCKET | 1 << WP_RAILGUN | 1 << WP_PLASMA | 1 << WP_SHOTGUN));
    }
    const bool board = pred_.pm_type == PM_INTERMISSION || showScores,
        playing = pred_.pm_type != PM_SPECTATOR || (pred_.pm_flags & PMF_FOLLOW);
    perfStep(ms);
    if (!con_.find("cg_hudStyle")->i) {
        if (!board) {
            hudItems(t);
            hudNames(t);
            hudSimpleName(t);
            if (playing) hudCrosshair(t);
            hudSimple(t, playing);
            hudTeam(t);
            hudAccuracy(t);
        }
        hudPlums(t);
        hudSimpleMessages(t);
        if (board) hudScores(t);
        return;
    }
    if (!board) {
        hudItems(t);
        hudNames(t);
        if (playing) {
            hudCrosshair(t);
            if (con_.find("cg_hudVitals")->i < 3 && !eyes) hudVitals(t);
        }
        if (con_.find("cg_hudTop")->i) hudMatch(t);
        hudTeam(t);
        if (playing && !eyes) hudFight(t);
        if (eyes)
            u_.text(Font::Strong, 20, u_.W / 2, 96, clients_[size_t(pred_.clientNum & 63)].name + (eyesSeen ? "^7's view" : "^7 is not in sight of this recording"), kText, 1);
        hudNotices(t);
        hudAccuracy(t);
    }
    hudPlums(t);
    hudMessages(t);
    hudPerf();
    if (board) hudScores(t);
}

// Sample values, so every part can be judged while it is being set up.
void ClientGame::hudPreview(Rect px) {
    const PlayerState keep = pred_;
    const LgFight now = fights.now, last = fights.last;
    const auto recent = fights.recent;
    const int end = fights.lastEnd, streak = fights.streak;
    const auto obits = obits_;
    const double hurt = hurtAt_, dir = hurtDirAt_;
    const bool lg = lgHud_, live = net.live;
    const Vital vitals[2] = {health_, armor_};
    const int of = vitalsOf_;
    const bool seen = armorSeen_;
    const Client me = clients_[0];
    const double t = now_;
    pred_ = {};
    pred_.pm_type = PM_NORMAL;
    // a short fight over and over: a beam, two pickups, a rocket
    const int mode = con_.find("ui_hud")->i;
    const double at = std::fmod(t, 8000.0);
    const bool plates = mode == 2 || (mode == 0 && std::fmod(t, 16000.0) >= 8000);
    int hits = 0;
    for (int i = 0; i < 44 && 1200 + i * 50 < at; i++) hits += i % 5 != 2 && i % 7 != 3;
    int hp = plates ? 125 - hits * 2 : 200 - hits * 6, ar = plates ? std::max(150 - hits * 4, 0) : 0;
    if (at > 4400) hp += 25;
    if (at > 5000) hp += 50;
    if (at > 6200) { hp -= plates ? 90 : 80; ar = std::max(ar - 40, 0); }
    pred_.stats[STAT_HEALTH] = std::max(hp, 18);
    pred_.stats[STAT_ARMOR] = ar;
    health_ = pvHealth_;
    armor_ = pvArmor_;
    vitalsOf_ = pred_.clientNum;
    armorSeen_ = plates;
    pred_.stats[STAT_WEAPONS] = 1 << WP_GAUNTLET | 1 << WP_MACHINEGUN | 1 << WP_LIGHTNING | 1 << WP_ROCKET | 1
        << WP_RAILGUN;
    pred_.weapon = WP_LIGHTNING;
    pred_.ammo[WP_LIGHTNING] = 96;
    pred_.ammo[WP_ROCKET] = 12;
    pred_.ammo[WP_RAILGUN] = 5;
    pred_.ammo[WP_MACHINEGUN] = 100;
    pred_.velocity = {320, 60, 0};
    pred_.rightmove = 127;
    pred_.persistant[PERS_SCORE] = 7;
    clients_[0].valid = true;
    clients_[0].name = con_.find("name") && !con_.find("name")->value.empty() ? con_.find("name")->value : "You";
    fights.last = LgFight{};
    fights.last.opponent = "^2Rival";
    fights.last.shots = 118;
    fights.last.hits = 56;
    fights.last.dealt = 336;
    fights.last.taken = 210;
    fights.last.streak = 14;
    fights.last.won = 1;
    fights.lastEnd = int(t) - 1000;
    fights.streak = 9;
    streakAt_ = t;
    fights.recent.clear();
    for (int i = 0; i < 40; i++) fights.recent.push_back(i % 5 != 2 && i % 7 != 3);
    net.live = false;
    obits_ = {
        {"^2Rival", clients_[0].name, WP_ROCKET, t - 1500, kText, kText, true, false},
        {clients_[0].name, "^2Rival", WP_LIGHTNING, t - 1000, kText, kText, true, true}
    };
    hurtAt_ = -1e9;
    hurtYaw_ = 60;
    hurtDirAt_ = t - 100;
    kPanel.a = u8(std::clamp(con_.find("cg_hudOpacity")->f, 0.0f, 1.0f) * 255);
    kText = col("cg_hudColor", theme::hi);
    kAccent = col("cg_hudAccent", theme::accent);
    rise_ = std::clamp(con_.find("cg_hudRise")->f, 0.0f, 400.0f);
    lgHud_ = con_.find("ui_hud")->i != 2;
    u_.begin(16, 1);
    // the whole width of a screen has to fit into this part of it
    const float scale = std::clamp(con_.find("cg_hudScale")->f, 0.5f, 2.0f);
    u_.r.clip(px.x, px.y, px.w, px.h);
    u_.window(px, px.w / 1240 * scale);
    const bool simple = !con_.find("cg_hudStyle")->i;
    if (simple) {
        const auto lag = lag_;
        const auto limits = match_;
        lag_.clear();
        for (int i = 0; i < 54; i++) lag_.push_back({i < 34 ? 24 + i * 2 : 92 - (i - 34) * 2, 0});
        net.live = true;
        const int ping = std::exchange(net.ping, 42);
        match_.fraglimit = 50;
        match_.timelimit = 0;
        hurtBy_ = 1;
        hurtByAt_ = t;
        hurtEvent_ = pred_.damageEvent;
        const Client other = std::exchange(clients_[1], clients_[0]);
        clients_[1].name = "Rival";
        hudSimple(t, true);
        clients_[1] = other;
        hurtBy_ = -1;
        net.ping = ping;
        match_ = limits;
        lag_ = lag;
        net.live = false;
    } else {
        if (con_.find("cg_hudVitals")->i < 3) hudVitals(t);
        if (con_.find("cg_hudTop")->i) hudMatch(t);
        hudFight(t);
    }
    const auto lines = lines_;
    lines_ = {{"^2Rival^7: gg", t - 1000, true}};
    const auto plums = std::move(plums_);
    plums_.clear();
    const std::string center = std::move(center_);
    center_.clear();
    if (simple) hudSimpleMessages(t); else hudMessages(t);
    lines_ = lines;
    plums_ = plums;
    center_ = center;
    if (!simple) hudPerf();
    if (con_.find("cg_streakCounter")->i && !simple)
        u_.text(Font::Number, 28, u_.W / 2 + 40, u_.H / 2 - 16, "9", mix(kText, kAccent, 0.5f));
    u_.r.unclip();
    u_.window({0, 0, float(r_.width()), float(r_.height())}, u_.s);
    pred_ = keep;
    fights.now = now;
    fights.last = last;
    fights.recent = recent;
    fights.lastEnd = end;
    fights.streak = streak;
    obits_ = obits;
    hurtAt_ = hurt;
    hurtDirAt_ = dir;
    lgHud_ = lg;
    net.live = live;
    pvHealth_ = health_;
    pvArmor_ = armor_;
    health_ = vitals[0];
    armor_ = vitals[1];
    vitalsOf_ = of;
    armorSeen_ = seen;
    clients_[0] = me;
}
