// Everything drawn over the game. Lightning keeps only what helps while tracking, Classic adds weapons and ammunition.
// A thing is only here when it can change what you do in the next two seconds. Health and armour stand in one block at the
// bottom: large numbers for reading, and below them bars that can be read without looking away from the target. The score and
// the time are the block at the top. How dark the plates are is a setting. Nothing moves unless something happened.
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

std::vector<std::string> textRows(const Ui& u, Font f, float size, const std::string& s, float w) {
    if (u.width(f, size, s) <= w) return {s};
    std::vector<std::string> v;
    std::string row, color;
    auto put = [&](const std::string& word) {
        row += word;
        for (size_t i = 0; i + 1 < word.size(); i++) if (word[i] == '^' && isalnum(u8(word[i + 1]))) color = word.substr(i, 2);
    };
    auto next = [&] { v.push_back(row); row = color; };
    for (size_t i = 0; i < s.size();) {
        size_t e = std::min(s.find(' ', i), s.size());
        while (e < s.size() && s[e] == ' ') e++;   // spaces stay with the word before them
        std::string word = s.substr(i, e - i);
        i = e;
        if (row.size() > color.size() && u.width(f, size, row + word.substr(0, word.find_last_not_of(' ') + 1)) > w) next();
        while (u.width(f, size, row + word) > w) {   // longer than a whole line, such as an address: through the middle
            size_t n = word.size();
            while (n > 1 && (u.width(f, size, row + word.substr(0, n)) > w || (u8(word[n < word.size() ? n : n - 1]) & 0xc0) == 0x80 || word[n - 1] == '^')) n--;
            if (n >= word.size()) break;
            put(word.substr(0, n));
            next();
            word = word.substr(n);
        }
        put(word);
    }
    if (row.size() > color.size()) v.push_back(row);
    return v;
}

static constexpr Color kRed{246, 88, 78, 255}, kBlue{96, 150, 255, 255};
static Color cPlate{13, 12, 14, 214};   // its strength is a setting
static Color cText = theme::hi, cAccent = theme::hi;   // both can be chosen
static constexpr float kFoot = 26, kBlock = 96, kLine = 14;   // the block at the bottom: room below, height, and its line of bars

void ClientGame::hudColors() {
    cPlate.a = u8(std::clamp(con_.find("cg_hudOpacity")->f, 0.0f, 1.0f) * 255);
    cText = col("cg_hudColor", theme::hi);
    cAccent = col("cg_hudAccent", theme::hi);
    rise_ = std::clamp(con_.find("cg_hudRise")->f, 0.0f, 400.0f);
}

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
    if (pred_.stats[STAT_HEALTH] <= 0 || (third_ > 0.2f && !previewing_)) return;
    auto& u = u_;
    const float cx = u.W / 2, cy = u.H / 2;
    const CrosshairState st{t, hitTime_, killAt_, true, crossLit(t)};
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
    Crosshair x = chCached;
    if (con_.find("cg_crosshairHealth")->i)
        x.color = healthColor(pred_.stats[STAT_HEALTH], std::max(pred_.stats[STAT_ARMOR], 0), {255, 255, 255, 255});
    const double got = t - pickupTime_;
    drawCrosshairAt(r_, x, st, std::round(float(r_.width()) * (0.5f + con_.find("cg_crosshairX")->f / 640)),
        std::round(float(r_.height()) * (0.5f + con_.find("cg_crosshairY")->f / 480)),
        got >= 0 && got < 200 && con_.find("cg_crosshairPulse")->i ? 1 + float(got / 200) : 1);
    if (con_.find("cg_streakCounter")->i && fights.streak >= 3 && t - streakAt_ >= 0 && t - streakAt_ < 500) {
        const float k = std::min(float(fights.streak) / 18, 1.0f), sz = std::round((20 + 16 * k) * 0.5f) * 2.0f;
        const std::string n = std::to_string(fights.streak);
        part(HUD_STREAK);
        u.text(Font::Number, sz, cx + 41.5f, cy - sz * 0.6f + 1.5f, n, {0, 0, 0, 210});
        u.text(Font::Number, sz, cx + 40, cy - sz * 0.6f, n, mix(cText, cAccent, k));
        part(HUD_PARTS);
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
            const Color c = from >= 100 ? high : low, faint = a(cText, from >= 100 ? 16 : 30), unused = a(c, 90);
            part(from, to, faint, faint);
            part(0, std::min(steady, used), mix(c, {255, 255, 255, c.a}, 0.08f), mix(c, {0, 0, 0, c.a}, 0.08f));
            part(used, steady, unused, unused);
            part(v.then, now, won, won);
            part(now, v.then, lost, lost);
        }
    }
};

static void plusSign(Ui& u, float x, float cy, Color c) {
    u.box({x, cy - 4, 24, 8}, c);
    u.box({x + 8, cy - 12, 8, 24}, c);
}
static void shieldSign(Ui& u, float x, float cy, Color c) { u.plate({x, cy - 12, 22, 25}, c, 10, 12); }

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
    const float cx = u.W / 2, w = 290, h = kBlock, y = u.H - kFoot - h - rise_, hurt = std::min(health_.hit + armor_.hit, 1.0f);
    const Color own = col("cg_hudHealthColor", clear), plate = col("cg_hudArmorColor", clear);
    const Color white{255, 255, 255, 255}, base = own.a ? own : cText;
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
    part(HUD_HEALTH);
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
            value(cx - 74, cy + 68, hn, number, 2);
            part(HUD_ARMOR);
            arc(armour, 88, 0.37f, -0.24f);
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
            part(HUD_ARMOR);
            value(cx + 26, an, plates, 0);
        }
    } else if (look <= 0) {
        // Both sides shrink towards the middle, so the length reads out of the corner of the eye.
        const float by = y + h - kLine - 9, tilt = -kLine * kSlope;
        auto side = [&](bool l, const Strip& s) {
            const float in = 12, bw = w - in - 24;
            s.pieces(5.0f / bw, [&](float a, float b, Color top, Color low) {
                u.lean({l ? cx - in - bw * b : cx + in + bw * a, by, bw * (b - a), kLine}, top, tilt, low);
            });
        };
        const Color back = mix(cPlate, a(bad, std::max(int(cPlate.a), 150)), hurt * 0.6f), deep = a(back, int(float(back.a) * 0.86f));
        if (alone) {
            u.lean({cx - w, y, w * 2, h}, back, -h * kSlope, deep);
            side(true, life);
            side(false, life);
            const float nw = u.width(Font::Title, 84, hn);
            plusSign(u, cx - nw / 2 - 42, y + 36, a(number, 200));
            u.text(Font::Title, 84, cx, y - 9, hn, number, 1);
        } else {
            u.lean({cx - w, y, w - 2, h}, back, -h * kSlope, deep);
            side(true, life);
            plusSign(u, cx - w + 34, y + 36, a(number, 200));
            u.text(Font::Title, 84, cx - 34, y - 9, hn, number, 2);
            part(HUD_ARMOR);
            const Color ab = mix(cPlate, back, armor_.hit > 0 ? 1.0f : 0.0f);
            u.lean({cx + 2, y, w - 2, h}, ab, -h * kSlope, a(ab, int(float(ab.a) * 0.86f)));
            side(false, armour);
            shieldSign(u, cx + w - 62, y + 36, a(plates, 200));
            u.text(Font::Title, 84, cx + 24, y - 9, an, plates, 0);
        }
    }

    const int wp = p.weapon, ammo = wp > 0 && wp < 16 ? p.ammo[wp] : 0;
    int n = 0;
    part(HUD_POWERUPS);
    for (int i = 4; i < 9; i++)
        if (p.powerups[i] > int(t)) {
            const int left = (p.powerups[i] - int(t) + 999) / 1000;
            if (left > 999) continue;
            const Rect q{cx + w + 24, y - 66 - float(n++) * 60, 132, 54};
            u.chip(q, cPlate);
            u.image({q.x + 10, q.y + 7, 40, 40}, itemIcons_[25 + i], {255, 255, 255, 255});
            u.text(Font::Title, 42, q.x + q.w - 20, q.y + 4, std::to_string(left), left <= 5 ? bad : cText, 2);
        }
    if (const int item = p.stats[STAT_HOLDABLE_ITEM]; item > 0 && item < kNumItems) {
        const Rect q{cx - w - 24 - 54, y - 66, 54, 54};
        part(HUD_ITEM);
        u.chip(q, cPlate);
        u.image({q.x + 7, q.y + 7, 40, 40}, itemIcons_[item], {255, 255, 255, 255});
    }
    if (lgHud_ || eyes) return;
    static const int full[16] = {0, 0, 150, 25, 25, 25, 150, 25, 150, 25, 0, 25, 5, 200, 150, 0};
    if (wp > 0 && wp < WP_COUNT) {
        const Rect q{cx + w + 6, y, 206, h};
        const bool counts = wp != WP_GAUNTLET && wp != WP_GRAPPLE;
        const Color c = ammo == 0 ? bad : ammo > 0 && full[wp] && ammo * 5 <= full[wp] ? warn : cText;
        part(HUD_WEAPON);
        u.chip(q, cPlate);
        u.image({q.x + 14, y + 14, 48, 48}, weaponIcons_[wp], {255, 255, 255, 255});
        if (counts) {
            u.text(Font::Title, 62, q.x + q.w - 34, y + 2, ammo < 0 ? "-" : std::to_string(ammo), c, 2);
            const float k = ammo < 0 || !full[wp] ? 1.0f : std::clamp(float(ammo) / float(full[wp]), 0.0f, 1.0f), bw = q.w - 62;
            u.lean({q.x + 36, y + h - kLine - 5, bw, 8}, a(cText, 34), -8 * kSlope);
            u.lean({q.x + 36, y + h - kLine - 5, bw * k, 8}, c, -8 * kSlope);
        }
    }
    if (const int side = con_.find("cg_weaponBar")->i) {
        static const int order[] = {
            WP_GAUNTLET, WP_MACHINEGUN, WP_HMG, WP_SHOTGUN, WP_GRENADE, WP_ROCKET, WP_LIGHTNING, WP_RAILGUN, WP_PLASMA,
            WP_BFG, WP_NAILGUN, WP_PROX, WP_CHAINGUN, WP_GRAPPLE
        };
        std::vector<int> own;
        for (int k : order) if (p.stats[STAT_WEAPONS] & (1 << k)) own.push_back(k);
        const float cw = 92, ch = 42, cnt = float(own.size()),
            x0 = side == 1 ? cx - cnt * cw / 2 : side == 2 ? 0 : u.W - cw,
            y0 = side == 1 ? y - ch - 10 : u.H / 2 - cnt * ch / 2;
        const int held = weaponInHand();
        part(HUD_WEAPONS);
        for (size_t i = 0; i < own.size(); i++) {
            const int k = own[i], am = p.ammo[k];
            const Rect q{side == 1 ? x0 + float(i) * cw : x0, side == 1 ? y0 : y0 + float(i) * ch, cw, ch};
            const bool sel = k == held, dry = am == 0 && k != WP_GAUNTLET;
            if (sel) u.chip({q.x, q.y - 2, q.w - 2, q.h + 2}, red);
            else u.chip({q.x, q.y, q.w - 2, q.h - 2}, cPlate);
            u.image({q.x + 10, q.y + 7, 28, 28}, weaponIcons_[k], dry ? Color{150, 80, 80, 190} : Color{255, 255, 255, 255});
            if (k != WP_GAUNTLET && k != WP_GRAPPLE && am >= 0)
                u.text(Font::Number, 25, q.x + cw - 10, q.y + 6, std::to_string(am), sel ? hi : am == 0 ? bad : am * 5 <= full[k & 15] ? warn : dim, 2);
        }
    }
}

// ---- lightning gun ------------------------------------------------------------------------------------------
void ClientGame::hudFight(double t) {
    auto& u = u_;
    const float cx = u.W / 2, h = 72, y = u.H - kFoot - h - rise_, w = 236, off = 300, by = y + h - 19;
    const bool on = fights.active();
    const LgFight& f = on ? fights.now : fights.last;
    const bool any = f.shots > 0 || f.taken > 0;
    if (lgHud_ && con_.find("cg_lgPanel")->i && pred_.stats[STAT_HEALTH] > 0) {
        const Rect d{cx - off - w, y, w, h}, c{cx + off, y, w, h};
        const float bw = w - 40;
        part(HUD_DAMAGE);
        u.chip(d, cPlate);
        const float share = f.dealt + f.taken > 0 ? float(f.dealt) / float(f.dealt + f.taken) : 0.5f, k = u.anim(7001, share, 90);
        // damage: yours against theirs
        u.text(Font::Title, 44, d.x + 14, y + 4, any ? std::to_string(f.dealt) : "-", any ? cAccent : dim);
        u.text(Font::Title, 44, d.x + w - 32, y + 4, any ? std::to_string(f.taken) : "-", dim, 2);
        u.lean({d.x + 22, by, bw * k - 3, 8}, any ? cAccent : a(cText, 34), -8 * kSlope);
        u.lean({d.x + 22 + bw * k + 3, by, bw * (1 - k) - 3, 8}, any ? a(cText, 110) : a(cText, 34), -8 * kSlope);
        const int am = pred_.ammo[WP_LIGHTNING];
        part(HUD_ACCURACY);
        u.chip(c, cPlate);
        u.text(Font::Title, 44, c.x + 14, y + 4, any ? strf("%.0f%%", double(f.accuracy())) : "-", any ? cAccent : dim);
        u.text(Font::Strong, 19, c.x + w - 26, y + 7, any ? strf("%d / %d", f.hits, f.shots) : "", dim, 2);
        u.text(Font::Strong, 19, c.x + w - 32, y + 28, am > 0 ? strf("%d ammo", am) : fights.totalShots
            ? strf("%.0f%% all", 100.0 * fights.totalHits / fights.totalShots) : "", am > 0 && am <= 20 ? bad : mute, 2);
        // the last 40 shots: a hit stands up
        const float tw = bw / 40;
        const size_t n = fights.recent.size();
        for (size_t i = 0; i < 40; i++) {
            const bool have = i + n >= 40, hit = have && fights.recent[i + n - 40];
            u.box({c.x + 26 + tw * float(i), hit ? by - 2 : by + 5, tw - 1.4f, hit ? 12.0f : 3.0f}, hit ? cAccent : have ? a(cText, 120) : a(cText, 34));
        }
    }
    // The result of a fight, gone early when the next one is already on.
    const double age = t - fights.lastEnd;
    if (!con_.find("cg_lgRecap")->i || age < 0 || age > (on && fights.now.shots > 8 ? 1500 : 4600)
        || fights.last.shots <= 0)
        return;
    const LgFight& l = fights.last;
    const double k = std::clamp(age / 90, 0.0, 1.0) * std::clamp((4600 - age) / 250, 0.0, 1.0);
    const std::string head = l.won > 0 ? "Won" : l.won < 0 ? "Lost" : "Draw", name = r_.ellipsize(Font::Strong, 26 * u.s, stripColors(names ? names->called(l.steam, l.opponent) : l.opponent), 300 * u.s);
    std::vector<std::pair<std::string, std::string>> cell = {
        {strf("%.0f%%", double(l.accuracy())), "you"},
        {l.theirShots > 0 ? strf("%.0f%%", double(l.theirAccuracy())) : "-", "them"},
        {std::to_string(l.dealt), "dealt"},
        {std::to_string(l.taken), "taken"},
        {std::to_string(l.streak), "in a row"}
    };
    if (l.aimed && std::fabs(l.behind) >= 0.5f) cell.push_back({strf("%.0f", double(std::fabs(l.behind))), l.behind > 0 ? "behind" : "ahead"});
    const float hw = u.capsWidth(Font::Title, 25, head) + 38, nw = u.width(Font::Strong, 26, name);
    float tw = hw + 20 + nw + 34;
    for (auto& [v, n] : cell) tw += u.width(Font::Number, 27, v) + u.width(Font::Body, 20, n) + 7 + 26;
    float x = cx - tw / 2;
    const float ry = 92 - float(1 - ease(float(age) / 220)) * 14, rh = 60;
    part(HUD_SUMMARY);
    u.chip({x, ry, tw, rh}, fade({13, 12, 14, 238}, k));
    u.chip({x, ry, hw, rh}, fade(l.won > 0 ? hi : l.won < 0 ? red : dim, k));
    u.caps(Font::Title, 25, x + 18, ry + 15, head, fade(l.won < 0 ? hi : ink, k));
    x += hw + 20;
    x += u.text(Font::Strong, 26, x, ry + 14, name, fade(cText, k)) + 34;
    for (auto& [v, n] : cell) {
        x += u.text(Font::Number, 27, x, ry + 13, v, fade(&v == &cell[0].first ? cAccent : cText, k)) + 7;
        x += u.text(Font::Body, 20, x, ry + 19, n, fade(mute, k)) + 26;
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
    const float cx = u.W / 2, y = 0, h = 60, cw = 150, sw = 340;
    const int gt = hudGametype_, start = hudLevelStart_, warm = hudWarmup_;
    // time left, when there is a limit; afterwards how long it has been over
    auto levelClock = [&](int played) {
        const int limit = match_.timelimit * 60000;
        if (!limit || !con_.find("cg_levelTimerDirection")->i) return played;
        return played < limit ? limit - played + 999 : played - limit;
    };
    part(HUD_MATCH);
    u.box({cx - cw / 2, y, cw, h}, cPlate);
    u.text(Font::Title, warm ? 26 : 44, cx, y + (warm ? 17 : 6),
        warm < 0 ? "Warmup" : warm > int(t) ? "Starting" : clockText(levelClock(matchClock(t) - start) / 1000), warm ? warn : cText, 1);
    // A name on its plate, and the score next to the clock on the colour of its side.
    auto side = [&](bool left, const std::string& nm, const std::string& score, Color c, bool strong, int alive = -1, int of = 0) {
        const float sc = 92;
        const Rect q{left ? cx - cw / 2 - sw - 3 : cx + cw / 2 + 3, y, sw, h}, n{left ? q.x + sw - sc : q.x, y, sc, h};
        const Color back = a(cPlate, int(float(cPlate.a) * 0.8f));
        if (left) u.slabLeft({q.x - h * kSlope, y, sw - sc + h * kSlope, h}, back);
        else u.slab({q.x + sc, y, sw - sc + h * kSlope, h}, back);
        u.box(n, c.a ? c : cPlate);
        const float sz = score.size() > 4 ? 26 : 44;   // a race time
        u.text(Font::Title, sz, n.x + sc / 2, y + 6 + (44 - sz) * 0.62f, score, c.a ? c.r == red.r && c.g == red.g ? hi : ink : strong ? cText : dim, 1);
        const float x = left ? n.x - 16 : n.x + sc + 16;
        const bool pips = alive >= 0 && of > 0;
        u.textFit(Font::Strong, 22, x, y + (pips ? 6 : 16), sw - sc - 30, nm, strong ? cText : dim, left ? 2 : 0);
        for (int i = 0; pips && i < std::min(of, 12); i++)   // who is still standing, to be counted at a glance
            u.box({left ? x - 14 - float(i) * 18 : x + float(i) * 18, y + 38, 14, 10}, i < alive ? c : a(cText, 40));
    };
    const int s1v = atoi(gs_.cs[CS_SCORES1].c_str()), s2v = atoi(gs_.cs[CS_SCORES2].c_str());
    auto sc = [&](int v) { return scoreText(v); };
    if (gt >= 3) {
        int up[2] = {}, all[2] = {};
        for (auto& s : scores_)
            if (const int tm = clients_[size_t(s.client)].team; tm == TEAM_RED || tm == TEAM_BLUE) { all[tm == TEAM_BLUE]++; up[tm == TEAM_BLUE] += s.alive; }
        const bool rounds = (gt == 4 || gt == 9) && all[0] + all[1];
        const int me = clients_[size_t(p.clientNum & 63)].team;
        side(true, "Red", sc(s1v), kRed, me != TEAM_BLUE, rounds ? up[0] : -1, all[0]);
        side(false, "Blue", sc(s2v), kBlue, me != TEAM_RED, rounds ? up[1] : -1, all[1]);
        // where the flags are
        auto flag = [&](int team, float x, float top) {
            if (const std::string f = flagState(team); !f.empty()) u.image({x, top, 40, 40}, r_.registerMaterial(f, Surface::Ui), {255, 255, 255, 255});
        };
        flag(TEAM_RED, cx - cw / 2 - sw - 48, y + 9);
        flag(TEAM_BLUE, cx + cw / 2 + sw + 8, y + 9);
        flag(TEAM_FREE, cx - 20, y + h + 6);
    } else if (p.clientNum >= 0 && p.clientNum < 64 && (p.pm_type != PM_SPECTATOR || (p.pm_flags & PMF_FOLLOW))) {
        const int me = p.persistant[PERS_SCORE];
        const bool lead = gt == 2 ? me > 0 && (s1v <= 0 || me <= s1v) : me >= s1v;
        int rival = -1;
        if (gt == 1)
            for (int i = 0; i < 64; i++)
                if (i != p.clientNum && clients_[size_t(i)].valid && clients_[size_t(i)].team == TEAM_FREE) rival = i;
        side(true, clients_[size_t(p.clientNum)].name, sc(me), cText, true);
        side(false, rival >= 0 ? clients_[size_t(rival)].name : lead ? placed(CS_SECOND, "Second") : placed(CS_FIRST, "Leader"), sc(lead ? s2v : s1v), clear, !lead);
    } else {
        side(true, placed(CS_FIRST, "Leader"), sc(s1v), clear, true);
        side(false, placed(CS_SECOND, "Second"), sc(s2v), clear, false);
    }
    std::string note;
    if ((p.pm_flags & PMF_FOLLOW) && p.clientNum < 64) note = "Watching " + clients_[size_t(p.clientNum)].name + "^7";
    else if (p.pm_type == PM_SPECTATOR && net.live) note = "Fire follows a player, Escape to join";
    if (!note.empty() && (canvas_ == 2 || !(t - fights.lastEnd >= 0 && t - fights.lastEnd < 4600))) {
        part(HUD_WATCH);
        const float w = u.width(Font::Strong, 21, note) + 220;
        u.band(cx, y + h + 20, w, 40, cPlate);
        u.text(Font::Strong, 21, cx, y + h + 27, note, cText, 1);
        if (const std::string keys = watchHint(t); !keys.empty()) {
            u.band(cx, y + h + 62, u.width(Font::Body, 19, keys) + 180, 32, cPlate);
            u.text(Font::Body, 19, cx, y + h + 66, keys, dim, 1);
        }
    }
}

// ---- your team ---------------------------------------------------------------------------------------------------
// Health and armour come with every update of a teammate. The server sends the same numbers for enemies; those are
// never shown anywhere.
void ClientGame::hudTeam(double) {
    if (!con_.find("cg_drawTeamOverlay")->i) return;
    struct Mate { std::string name; int health, armor, weapon; bool dead; };
    std::vector<Mate> v;
    if (canvas_ == 2)
        v = {{"Teammate", 125, 50, WP_LIGHTNING, false}, {"Teammate", 60, 0, WP_ROCKET, false}};
    else {
        const int me = pred_.clientNum, team = clients_[size_t(me & 63)].team;
        if (!cur_ || (team != TEAM_RED && team != TEAM_BLUE)) return;
        for (int i = 0; i < 64; i++) {
            auto& c = ents_[size_t(i)];
            if (i != me && clients_[size_t(i)].valid && clients_[size_t(i)].team == team && c.valid
                && c.cur.eType == ET_PLAYER && c.lastSeen > now_ - 1500)
                v.push_back({clients_[size_t(c.cur.number)].name, c.cur.health, c.cur.armor, c.cur.weapon,
                    (c.cur.eFlags & i32(EF_DEAD)) || c.cur.health <= 0});
        }
    }
    if (v.empty()) return;
    auto& u = u_;
    const float w = 320, rh = 40, x = 0;
    float y = u.H * 0.42f - float(v.size()) * rh / 2;
    part(HUD_TEAM);
    for (auto& e : v) {
        u.slab({x, y, w, rh - 2}, cPlate);
        u.textFit(Font::Strong, 21, x + 14, y + 6, 160, e.name, e.dead ? mute : cText);
        if (e.dead)
            u.text(Font::Body, 20, x + w - 14, y + 7, "dead", mute, 2);
        else {
            const Color c = healthColor(e.health, e.armor, cText);
            if (e.weapon > 0 && e.weapon < WP_COUNT) u.image({x + 180, y + 6, 24, 24}, weaponIcons_[e.weapon], {255, 255, 255, 255});
            u.text(Font::Number, 22, x + 252, y + 5, std::to_string(e.health), c, 2);
            u.text(Font::Number, 22, x + w - 30, y + 5, std::to_string(std::max(e.armor, 0)), e.armor > 0 ? good : mute, 2);
            u.box({x, y + rh - 6, w * std::clamp(float(e.health) / 200, 0.0f, 1.0f), 4}, c);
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
        u.ring(x, y, sz, sz * 0.22f, 0, 1 - k, cText);
        const std::string sec = strf("%.0f", std::ceil(double(left) / 1000));
        u.text(Font::Number, tsz, x + 1, y - sz * 0.56f + 1, sec, {0, 0, 0, 220}, 1);
        u.text(Font::Number, tsz, x, y - sz * 0.56f, sec, left < 5000 ? warn : cText, 1);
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
        part(HUD_CENTER);
        while (i <= center_.size()) {
            size_t e = center_.find('\n', i);
            if (e == center_.npos) e = center_.size();
            const bool first = !i;
            const float sz = first ? 36.0f : 24.0f;
            for (auto& l : textRows(u, Font::Strong, sz, center_.substr(i, e - i), u.W * 0.86f))
                if (const float w = u.width(Font::Strong, sz, l); w > 0) {
                    u.band(cx, y, w + 300, sz * 1.5f, fade(cPlate, k));
                    u.text(Font::Strong, sz, cx, y + sz * 0.15f, l, fade(first ? cText : dim, k), 1);
                    y += sz * 1.5f;
                }
            i = e + 1;
        }
    }
    if (const double q = t - pickupTime_; !lgHud_ && q >= 0 && q < 2200 && con_.find("cg_drawItemPickups")->i) {
        const double k = std::min(1.0, (2200 - q) / 300);
        const float w = u.width(Font::Strong, 23, pickup_) + 74, y = u.H - kFoot - 52;
        part(HUD_PICKUP);
        u.grad({0, y, w + 90, 52}, fade(cPlate, k), a(cPlate, 0), true);
        u.image({14, y + 8, 36, 36}, pickupIcon_, fade({255, 255, 255, 255}, k));
        u.text(Font::Strong, 23, 64, y + 12, pickup_, fade(cText, k));
    }
    float y = 0;
    part(HUD_FEED);
    if (con_.find("cg_hudKillFeed")->i)
        for (auto& o : obits_) {
            const double q = t - o.t;
            if (q < 0 || q > 5000) continue;
            const double k = std::min(1.0, (5000 - q) / 300);
            const float wb = u.width(Font::Strong, 21, o.b), wa = u.width(Font::Strong, 21, o.a), tot = wa + wb + (wa > 0 ? 82 : 72), x = u.W - tot;
            // your own stand out: light when you did it, red when it was you
            const Color on = o.won ? ink : hi;
            u.slabLeft({x - 18, y, tot + 18, 38}, fade(o.self ? o.won ? cText : red : cPlate, k));
            u.text(Font::Strong, 21, x + 14, y + 7, o.self ? stripColors(o.a) : o.a, fade(o.self ? on : o.ca, k));
            const float ix = x + 14 + wa + (wa > 0 ? 12 : 0);
            if (o.self) u.box({ix - 4, y, 34, 38}, fade(ink, k));   // the icons need something dark behind them
            if (o.weapon > 0) u.image({ix, y + 6, 26, 26}, weaponIcons_[o.weapon], fade({255, 255, 255, 255}, k));
            else u.text(Font::Strong, 21, ix + 13, y + 7, "x", fade(bad, k), 1);
            u.text(Font::Strong, 21, x + tot - 14, y + 7, o.self ? stripColors(o.b) : o.b, fade(o.self ? on : o.cb, k), 2);
            y += 40;
        }
    int shown = 0, skip = showChat ? chatBack : 0;
    float cy = u.H - 176;
    part(HUD_CHAT);
    if (con_.find("cg_hudChat")->i || showChat)
        for (auto it = lines_.rbegin(); it != lines_.rend() && shown < (showChat ? 16 : 6); ++it) {
            const double q = t - it->t;
            if (!showChat && (q > 7000 || q < 0 || (!it->chat && q > 3500))) continue;
            const double k = showChat ? 1 : std::min(1.0, ((it->chat ? 7000 : 3500) - q) / 400);
            const Font f = it->chat ? Font::Strong : Font::Body;
            const float sz = it->chat ? 22 : 20;
            if (u.width(f, sz, it->s) <= 0 || skip-- > 0) continue;
            const auto rows = textRows(u, f, sz, it->s, 860);   // nobody's last words are cut off
            for (auto l = rows.rbegin(); l != rows.rend(); ++l, cy -= 32, shown++) {
                u.grad({0, cy, u.width(f, sz, *l) + 110, 32}, fade(a(cPlate, it->chat ? 200 : 140), k), a(cPlate, 0), true);
                u.text(f, sz, 14, cy + (it->chat ? 4 : 5), *l, fade(it->chat ? cText : dim, k));
            }
        }
    part(HUD_PARTS);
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
            if (e.powerups & PW_INVIS) continue;
            Trace k;
            k.endpos = {};
            const Vec3 o = ents_[size_t(e.number)].origin;
            Map::traceBox(k, view_.origin, view_.origin + f * 8192, {}, {}, o + Vec3{-15, -15, -24},
                o + Vec3{15, 15, 32}, CONTENTS_BODY);
            if (k.fraction < best) { best = k.fraction; hit = e.clientNum; }
        }
    if (hit >= 0 && !behind_) {   // somebody is there; is a wall in between?
        Trace tr;
        map_.trace(tr, view_.origin, view_.origin + f * (8192 * best), {}, {}, CONTENTS_SOLID);
        if (tr.fraction >= 1) { crossClient_ = hit; crossTime_ = t; }
    }
    const int me = clients_[size_t(pred_.clientNum & 63)].team;
    auto tag = [&](float x, float y, const std::string& n, Color c) {
        const float w = u.width(Font::Strong, 18, n) + 16;
        u.box({x / u.s - w / 2, y / u.s - 5, w, 27}, {14, 15, 17, 150});
        u.text(Font::Strong, 18, x / u.s, y / u.s - 2, n, c, 1);
    };
    const bool names = con_.find("cg_teammateNames")->i, signs = con_.find("cg_teammatePOIs")->i;
    const bool watching = cur_->ps.pm_type == PM_SPECTATOR || (cur_->ps.pm_flags & PMF_FOLLOW);
    if ((names || signs) && (me == TEAM_RED || me == TEAM_BLUE))
        for (auto& e : others_->entities) {
            const bool frozen = e.powerups & PW_FROZEN, carries = e.powerups & PW_FLAGS;
            if (e.eType != ET_PLAYER || e.number == pred_.clientNum || ((e.eFlags & i32(EF_DEAD)) && !frozen)
                || clients_[size_t(e.clientNum & 63)].team != me)
                continue;
            float x, y, d;
            if (!project(ents_[size_t(e.number)].origin + Vec3{0, 0, 50}, x, y, d) || d > 4000) continue;
            if (names && d < 2500) tag(x, y, clients_[size_t(e.clientNum & 63)].name, good);
            if (signs && (frozen || carries || !names)) {
                const float z = std::clamp(14000 / d, 16.0f, 40.0f);
                u.image({x / u.s - z / 2, y / u.s - 8 - z, z, z}, mMates_[carries ? e.powerups & PW_NEUTRALFLAG ? 3 : 2 : frozen ? 1 : 0], {255, 255, 255, 255});
            }
        }
    if (watching && con_.find("cg_specNames")->i)   // only whom you can see, and never their health
        for (auto& e : others_->entities) {
            const int team = clients_[size_t(e.clientNum & 63)].team;
            if (e.eType != ET_PLAYER || e.number == pred_.clientNum || (e.eFlags & i32(EF_DEAD)) || (e.powerups & PW_INVIS)
                || (names && team == me && (me == TEAM_RED || me == TEAM_BLUE)))
                continue;
            CEnt& c = ents_[size_t(e.number)];
            float x, y, d;
            if (!project(c.origin + Vec3{0, 0, 50}, x, y, d) || d > 3000) continue;
            if (t < c.sightTime || t - c.sightTime > 20 + e.number % 8) {
                Trace tr;
                map_.trace(tr, view_.origin, c.origin + Vec3{0, 0, 26}, {}, {}, CONTENTS_SOLID);
                c.inSight = tr.fraction >= 1;
                c.sightTime = t;
            }
            if (c.inSight) tag(x, y, clients_[size_t(e.clientNum & 63)].name, team == TEAM_RED ? kRed : team == TEAM_BLUE ? kBlue : cText);
        }
}

// Who you look at, below the crosshair.
void ClientGame::hudName(double t) {
    const double q = t - crossTime_;
    if (crossClient_ < 0 || q < 0 || q >= 500) return;
    const bool en = isEnemy(crossClient_);
    if (en && !con_.find("cg_enemyCrosshairNames")->i) return;
    auto& u = u_;
    const double k = std::min(1.0, (500 - q) / 250);
    std::string n = clients_[size_t(crossClient_)].name;
    if (const auto& e = ents_[size_t(crossClient_)].cur; !en && e.health > 0)
        n += strf("^7  %d / %d", e.health, std::max(e.armor, 0));
    const float w = u.width(Font::Strong, 21, n) + 24, y = u.H / 2 + 46;
    part(HUD_NAME);
    u.band(u.W / 2, y, w + 80, 32, fade({9, 11, 15, 190}, k));
    u.text(Font::Strong, 21, u.W / 2, y + 4, n, fade(en ? cText : good, k), 1);
    part(HUD_PARTS);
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
        l.real = c.real;
        l.team = c.team;
        l.steam = c.steam;
        l.handicap = c.handicap;
        l.model = c.model;
        l.self = haveState_ && i == pred_.clientNum;
        for (auto& s : scores_) if (s.client == i) { l.score = s.score; l.ping = s.ping; }
        v.push_back(l);
    }
    std::sort(v.begin(), v.end(), [race = hudGametype_ == 2](auto& x, auto& y) {
        return x.team != y.team ? x.team < y.team : x.score != y.score ? race ? u32(x.score - 1) < u32(y.score - 1) : x.score > y.score : x.client < y.client;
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
    const bool teams = gt >= 3 && gt != 12, rounds = gt == 4 || gt == 9;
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
    const int n0 = std::max(teams ? std::max(count[TEAM_RED], count[TEAM_BLUE]) : count[TEAM_FREE] + count[TEAM_RED] + count[TEAM_BLUE], 1);
    const float w = std::min(teams ? 1560.0f : 1080.0f, u.W - 60), head = 116 + (teams ? 64 : 0) + 38, foot = count[TEAM_SPEC] ? 60 : 20,
        rh = std::clamp((u.H - 150 - head - foot) / float(n0), 26.0f, 46.0f), tot = head + float(n0) * rh + foot,
        x0 = std::round((u.W - w) / 2), y0 = std::round(std::max((u.H - tot) * 0.36f, 76.0f));
    u.box({x0, y0, w, tot}, {13, 12, 14, 240});
    // Where, and how long already. A map has a title of its own; many servers put their name there instead, in colours.
    const std::string &title = gs_.cs[CS_MESSAGE], &map = title.empty() || title.size() > 32 || title.find('^') != title.npos ? mapName : title;
    const int start = hudLevelStart_;
    const std::string clock = hudWarmup_ < 0 ? "Warmup" : hudWarmup_ > int(now_) ? "Starting" : clockText((matchClock(now_) - start) / 1000);
    float big = 54;
    while (big > 30 && u.width(Font::Display, big, map) > w - 330) big -= 3;
    u.word(Font::Display, big, x0 + 26, y0 + 64, r_.ellipsize(Font::Display, big * u.s, map, (w - 330) * u.s), cText);
    u.textFit(Font::Body, 21, x0 + 28, y0 + 74, w - 280, infoValue(gs_.cs[0], "sv_hostname"), dim);
    u.word(Font::Title, 54, x0 + w - 28, y0 + 64, clock, cText, 2);
    u.text(Font::Body, 21, x0 + w - 28, y0 + 74, strf("%d playing", int(count[0] + count[1] + count[2])), dim, 2);
    auto column = [&](int team, float x, float cw) {
        float y = y0 + 116;
        if (teams) {
            const Color c = team == TEAM_RED ? kRed : kBlue;
            u.slab({x, y, cw + (team == TEAM_BLUE ? 14.0f : 0.0f), 56}, c, team == TEAM_BLUE ? kSlope : 0.0f);
            u.wordIn(Font::Display, 38, x + 28, y + 28, team == TEAM_RED ? "Red" : "Blue", ink);
            u.wordIn(Font::Title, 52, x + cw - 40, y + 28, gs_.cs[size_t(team == TEAM_RED ? CS_SCORES1 : CS_SCORES2)], ink, 2);
            y += 64;
        }
        const float r = x + cw - 28, k = std::min(cw / 1080, 1.0f), c[6] = {r, r - 76 * k, r - 152 * k, r - 262 * k, r - 372 * k, r - 480 * k};
        static const char* hd[6] = {"Ping", "Min", "Acc", "K / D", "Damage", "Score"};
        for (int i = 0; i < 6; i++) u.text(Font::Body, 18, c[i], y + 6, gt == 2 && i == 5 ? "Time" : hd[i], mute, 2);
        y += 38;
        int rank = 0;
        for (auto& s : all) {
            auto& ci = clients_[size_t(s.client)];
            if (!ci.valid || (teams ? ci.team != team : ci.team == TEAM_SPEC)) continue;
            const bool me = s.client == pred_.clientNum, dead = rounds && !s.alive;
            const float sz = std::min(rh * 0.52f, 23.0f), ty = y + (rh - 2) / 2 - sz * 0.58f;
            const Color a1 = me ? hi : dead ? mute : cText, a2 = me ? hi : dead ? mute : dim, soft{255, 206, 198, 255};
            if (me) u.slab({x - (x > x0 ? 0.0f : 16.0f), y, cw + (x > x0 ? 0.0f : 16.0f) + (!teams || x > x0 ? 16 + (rh - 2) * kSlope : 0.0f), rh - 2}, red, !teams || x > x0 ? kSlope : 0.0f);
            if (!teams) u.text(Font::Strong, sz, x + 44, ty, std::to_string(++rank), me ? soft : mute, 2);
            const float fx = x + (teams ? 28.0f : 58.0f), fs = rh - 10;
            face({fx, y + 4, fs, fs}, s.client);
            float nx = fx + fs + 12;
            if (!ci.country.empty())
                if (const int fl = r_.registerMaterial("ui/assets/flags/" + ci.country, Surface::Ui); r_.imageReady(fl)) {
                    const float d = std::round(sz * 1.15f);
                    u.image({nx, y + (rh - 2 - d) / 2, d, d}, fl, {255, 255, 255, u8(dead ? 110 : 255)});
                    nx += d + 9;
                }
            const std::string hc = ci.handicap < 100 ? strf("HC %d", ci.handicap) : "";
            const float hz = sz * 0.8f, nw = c[5] - nx + 12 - 90 * k - (dead ? 50 : 0) - (hc.empty() ? 0 : u.width(Font::Body, hz, hc) + 12);
            u.textFit(Font::Strong, sz, nx, ty, nw, me || dead ? stripColors(ci.name) : ci.name, a1);
            if (!hc.empty()) u.text(Font::Body, hz, nx + 12 + std::min(u.width(Font::Strong, sz, ci.name), nw), ty + sz * 0.16f, hc, me ? soft : mute);
            if (dead) u.text(Font::Body, 18, c[5] - 90 * k, ty + sz * 0.1f, "dead", a2, 2);
            u.wordIn(Font::Number, sz * 1.05f, c[5], y + (rh - 2) / 2, s.ping < 0 && !s.score ? "-" : scoreText(s.score), a1, 2);
            u.text(Font::Strong, sz, c[4], ty, s.damage ? std::to_string(s.damage) : "-", a2, 2);
            u.text(Font::Strong, sz, c[3], ty, s.kills || s.deaths ? strf("%d / %d", s.kills, s.deaths) : "-", a2, 2);
            u.text(Font::Strong, sz, c[2], ty, s.accuracy ? strf("%d%%", s.accuracy) : "-", a2, 2);
            u.text(Font::Strong, sz, c[1], ty, std::to_string(s.time), a2, 2);
            u.text(Font::Strong, sz, c[0], ty, s.ping < 0 ? "-" : std::to_string(s.ping), me ? hi : s.ping > 120 ? bad : s.ping > 80 ? warn : a2, 2);
            y += rh;
        }
    };
    if (teams) { column(TEAM_RED, x0, w / 2 - 4); column(TEAM_BLUE, x0 + w / 2 + 4, w / 2 - 4); }
    else column(TEAM_FREE, x0, w);
    if (count[TEAM_SPEC]) {
        const float y = y0 + tot - 46;
        float sx = x0 + 28 + u.text(Font::Body, 20, x0 + 28, y + 3, "Watching", mute) + 18;
        for (int i = 0; i < 64; i++) {
            const Client& c = clients_[size_t(i)];
            if (!c.valid || c.team != TEAM_SPEC) continue;
            const std::string& n = c.called ? c.name : c.real;   // some servers write "spectator" where the clan goes
            const float nw = u.width(Font::Body, 20, n);
            if (sx + 36 + nw > x0 + w - 28) { u.text(Font::Body, 20, sx, y + 3, "...", mute); break; }
            face({sx, y, 28, 28}, i);
            sx += 36 + u.text(Font::Body, 20, sx + 36, y + 3, n, dim) + 20;
        }
    }
}

void ClientGame::hudAccuracy(double t) {
    if (!showAcc || t - accAt_ > 4000 || accAt_ > t + 50) return;
    auto& u = u_;
    const float w = 190, x = u.W - w, y0 = u.H * 0.3f;
    float y = y0;
    part(HUD_WEAPON_ACC);
    for (int k = 1; k < WP_COUNT; k++) {
        if (acc_[size_t(k)] <= 0) continue;
        u.slabLeft({x - 14, y, w + 14, 46}, cPlate);
        u.image({x + 18, y + 7, 32, 32}, weaponIcons_[k], {255, 255, 255, 255});
        u.text(Font::Title, 32, u.W - 18, y + 5, strf("%d%%", acc_[size_t(k)]), k == WP_LIGHTNING ? cAccent : cText, 2);
        y += 48;
    }
    if (y == y0) {
        u.box({x, y, w, 46}, cPlate);
        u.text(Font::Strong, 21, x + 16, y + 10, "No hits yet", dim);
    }
    part(HUD_PARTS);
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
    static std::string cachedLine, cachedOwn;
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
    if (const std::string own = handicapLine(); key != cachedKey || own != cachedOwn) {
        cachedKey = key;
        cachedOwn = own;
        cachedLine = own.empty() ? "" : own + "   ";
        if (drawClk && clkM >= 0) cachedLine += strf("%02d:%02d   ", clkH, clkM);
        if (drawFps) cachedLine += strf("%d fps, 1%% %d", iShown, iLow);
        if (lag && net.live)
            cachedLine += strf("%s%d ms%s", cachedLine.empty() || cachedLine.ends_with(" ") ? "" : "   ", net.ping,
                net.loss > 0 ? strf("   %.1f%% lost", double(net.loss)).c_str() : "");
        while (cachedLine.ends_with(" ")) cachedLine.pop_back();
    }
    if (!cachedLine.empty()) {
        const float w = u.width(Font::Strong, 18, cachedLine) + 34;
        part(HUD_PERF);
        u.slabLeft({u.W - w, u.H - 32, w, 32}, cPlate);
        u.text(Font::Strong, 18, u.W - 12, u.H - 27, cachedLine, trouble ? bad : dim, 2);
    }
    if (lag > 1 && net.live) {   // the last twelve seconds: ping, red where something got lost
        const float gw = 252, gh = 48, x = u.W - gw, y = u.H - 32 - gh;
        part(HUD_NET);
        u.box({x, y, gw, gh}, cPlate);
        for (size_t i = 0; i < lag_.size(); i++) {
            const float v = std::clamp(float(lag_[i].ping) / 150, 0.03f, 1.0f) * (gh - 6);
            u.box({x + gw - 8 - float(lag_.size() - i) * 2, y + gh - v, 1.6f, v}, lag_[i].loss > 0 ? bad : lag_[i].ping > 100 ? warn : dim);
        }
    }
    if (const int keys = con_.find("cg_drawInputCmds")->i; (keys == 1 || (keys && (eyes || pred_.pm_flags & PMF_FOLLOW))) && pred_.stats[STAT_HEALTH] > 0) {
        // same position settings as the original: a 640x480 grid
        const float k = std::clamp(con_.find("cg_drawInputCmdsSize")->f, 8.0f, 64.0f) * 1.4f, g = k + 2,
            x0 = cx + (con_.find("cg_drawInputCmdsX")->f - 320) * 2.25f - g * 1.5f,
            y0 = std::min(con_.find("cg_drawInputCmdsY")->f * 2.25f, u.H - kFoot - kBlock - 66 - g) - g;
        part(HUD_KEYS);
        auto key = [&](float c, float r, const char* ic, bool on) {
            u.box({x0 + c * g, y0 + r * g, k, k}, on ? cText : cPlate);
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
    part(HUD_PARTS);
}

// How fast you move over the ground, and the last five seconds of it with a line at running speed.
void ClientGame::hudSpeed(double t) {
    const int m = con_.find("cg_speedometer")->i;
    if (!m || pred_.stats[STAT_HEALTH] <= 0) return;
    auto& u = u_;
    const bool plain = !con_.find("cg_hudStyle")->i;
    const float s = std::sqrt(pred_.velocity.x * pred_.velocity.x + pred_.velocity.y * pred_.velocity.y), cx = u.W / 2,
        y = u.H / 2 + 92;
    const std::string n = strf("%.0f", double(s));
    part(HUD_SPEED);
    if (plain) {
        u.text(Font::Classic, 30, cx + 1.4f, y + 1.4f, n, {26, 22, 30, 204}, 1);
        u.text(Font::Classic, 30, cx, y, n, {255, 247, 250, 255}, 1);
    } else {
        u.chip({cx - 54, y, 108, 40}, cPlate);
        u.text(Font::Title, 32, cx, y + 3, n, cText, 1);
    }
    if (canvas_ == 0 && (t < speedAt_ || t - speedAt_ >= 25)) {   // by time, so it looks the same at every frame rate
        if (t < speedAt_ || t - speedAt_ > 1000) speeds_.clear();
        speedAt_ = t;
        speeds_.push_back(s);
        if (speeds_.size() > 200) speeds_.erase(speeds_.begin());
    }
    if (m > 1) {
        const Rect g{cx - 104, y + 40, 208, 58};
        const float run = pred_.speed > 0 ? float(pred_.speed) : 320.0f;
        float top = run * 2;
        for (float v : speeds_) top = std::max(top, v);
        auto at = [&](float v) { return g.y + g.h - 4 - v / top * (g.h - 8); };
        u.box(g, plain ? Color{17, 18, 19, 120} : cPlate);
        u.box({g.x + 4, at(run), g.w - 8, 1}, a(cText, 60));
        const float x0 = g.x + g.w - 4 - float(speeds_.size());
        for (size_t i = 1; i < speeds_.size(); i++)
            u.line(x0 + float(i - 1), at(speeds_[i - 1]), x0 + float(i), at(speeds_[i]), 2, plain ? Color{255, 247, 250, 255} : cAccent);
    }
    part(HUD_PARTS);
}

void ClientGame::hud(double t, double ms) {
    matchFrame(t);
    followKiller(t);
    if (!con_.find("cg_drawStatus")->i) return;
    u_.begin(float(ms), hudScale_);
    layHud(0, {float(r_.height()) / 1080, float(r_.height()) / 1080});
    hudColors();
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
            if (playing) hudSpeed(t);
            hudTeam(t);
            hudAccuracy(t);
            hudExtra(t, playing);
        }
        hudPlums(t);
        hudSimpleMessages(t);
        if (board) hudScores(t);
        hudMapVote(t);
        return;
    }
    if (!board) {
        hudItems(t);
        hudNames(t);
        hudName(t);
        if (playing) {
            hudCrosshair(t);
            if (con_.find("cg_hudVitals")->i < 3 && (!eyes || eyesHealth)) hudVitals(t);
        }
        if (con_.find("cg_hudTop")->i) hudMatch(t);
        hudTeam(t);
        if (playing && !eyes) hudFight(t);
        part(HUD_WATCH);
        if (eyes)
            u_.text(Font::Strong, 20, u_.W / 2, 96, clients_[size_t(pred_.clientNum & 63)].name + (eyesSeen ? "^7's view" : "^7 is not in sight of this recording"), cText, 1);
        hudNotices(t);
        hudAccuracy(t);
        part(HUD_PARTS);
        hudExtra(t, playing);
    }
    part(HUD_PARTS);
    hudPlums(t);
    hudMessages(t);
    hudPerf();
    if (playing) hudSpeed(t);
    if (board) hudScores(t);
    hudMapVote(t);
}
