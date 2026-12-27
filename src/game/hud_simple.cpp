// The simple HUD: what the game is and how far it goes, frames per second, who hit you last, your health and the
// connection. White letters with a shadow, no panels. Every place is measured on a 2000x1125 picture of the original.
#include "game/cgame.h"
using namespace theme;

static constexpr Color kWhite{255, 247, 250, 255};

static Color fade(Color c, double k) { c.a = u8(std::clamp(double(c.a) * k, 0.0, 255.0)); return c; }

void ClientGame::hudSimple(double t, bool playing) {
    auto& u = u_;
    const auto& p = pred_;
    const float cx = u.W / 2;
    // base: the line the letters stand on. Names keep their colours, but not in the shadow.
    auto say = [&](float size, float x, float base, const std::string& s, Color c, int align = 0) {
        const float y = base - u.r.baseline(Font::Classic, size * u.s) / u.s, d = std::max(size * 0.034f, 1.2f);
        u.text(Font::Classic, size, x + d, y + d, stripColors(s), {26, 22, 30, u8(c.a * 0.8f)}, align);
        return u.text(Font::Classic, size, x, y, s, c, align);
    };
    // ---- what is played, and to how many frags and minutes ----
    if (con_.find("cg_hudTop")->i) {
        part(HUD_MATCH);
        static const char* modes[] = {"ffa", "duel", "race", "tdm", "ca", "ctf", "1f", "ca", "har", "ft", "dom", "ad", "rr"};
        const int gt = std::clamp(hudGametype_, 0, 12);
        u.image({4.6f, -0.7f, 72.6f, 145}, r_.registerMaterial("ui/assets/hud/scoreboxl", Surface::Ui), {255, 255, 255, 255});
        u.image({17.6f, 15.3f, 44, 43.6f}, r_.registerMaterial(strf("ui/assets/hud/%s", modes[gt]), Surface::Ui), {255, 255, 255, 255});
        if (const int limit = hudLimit_ > 0 ? hudLimit_ : match_.fraglimit; limit > 0)
            u.text(Font::Classic, 27, 38.4f, 83.4f - u.r.baseline(Font::Classic, 27 * u.s) / u.s, std::to_string(limit), {52, 52, 52, 255}, 1);
        const bool timed = match_.timelimit > 0;
        u.image({5.6f, 109, 25, 28.6f}, r_.registerMaterial("icons/icon_time", Surface::Ui), {255, 255, 255, u8(timed ? 255 : 110)});
        if (timed) say(24, 38, 132, std::to_string(match_.timelimit), kWhite);
        float x = 6;
        for (int team : {int(TEAM_FREE), int(TEAM_RED), int(TEAM_BLUE)})   // where the flags are
            if (const std::string f = flagState(team); !f.empty()) {
                u.image({x, 146, 30, 30}, r_.registerMaterial(f, Surface::Ui), {255, 255, 255, 255});
                x += 34;
            }
    }
    part(HUD_PERF);
    if (con_.find("cg_drawFPS")->i) say(26.4f, u.W * 0.25125f, 24, strf("%dfps", int(fps_ + 0.5)), {226, 226, 226, 255}, 1);
    if (playing) {
        // ---- names: who hurt you last, and who is in front of you ----
        // The counter also changes with a new life and when somebody else is being watched; only a hit brings damage with it.
        const int by = p.persistant[PERS_ATTACKER];
        if (hurtOf_ != p.clientNum) hurtBy_ = -1;
        else if (by >= 0 && by < 64 && by != p.clientNum && clients_[size_t(by)].valid && p.damageEvent != hurtEvent_ && p.damageCount > 0) {
            hurtBy_ = by;
            hurtByAt_ = t;
        }
        hurtEvent_ = p.damageEvent;
        hurtOf_ = p.clientNum;
        part(HUD_ATTACKER);
        if (const double age = t - hurtByAt_; hurtBy_ >= 0 && age >= 0 && age < 10000 && clients_[size_t(hurtBy_)].valid)
            say(19.4f, u.W - 23, 128.6f, clients_[size_t(hurtBy_)].name, fade({238, 238, 238, 255}, std::min(1.0, (10000 - age) / 500)), 2);
        // ---- health in the middle; armour and ammunition only where they exist ----
        const int hp = p.stats[STAT_HEALTH], ar = p.stats[STAT_ARMOR], w = p.weapon;
        part(HUD_HEALTH);
        if (hp > 0 && (!eyes || eyesHealth)) say(80.4f, cx + 2, 958, std::to_string(hp), hp > 25 ? kWhite : Color{255, 64, 56, 255}, 1);
        part(HUD_ARMOR);
        if (hp > 0 && ar > 0) say(80.4f, cx + 300, 958, std::to_string(ar), {150, 230, 140, 255}, 1);
        part(HUD_WEAPON);
        if (hp > 0 && w > WP_GAUNTLET && w < WP_COUNT && p.ammo[w] >= 0 && !lgHud_ && !eyes)
            say(80.4f, cx - 300, 958, std::to_string(p.ammo[w]), p.ammo[w] > 5 ? Color{255, 226, 130, 255} : Color{255, 64, 56, 255}, 1);
    }
    part(HUD_WATCH);
    if (!playing && net.live) say(24, cx, 92, "Watching. Fire follows a player, Escape opens the menu.", {226, 226, 226, 255}, 1);
    if (eyes) say(24, cx, 92, clients_[size_t(p.clientNum & 63)].name + (eyesSeen ? "^7's view" : "^7 is not in sight of this recording"), kWhite, 1);
    if (playing && (p.pm_flags & PMF_FOLLOW)) say(24, cx, 92, "Following " + clients_[size_t(p.clientNum & 63)].name, kWhite, 1);
    if (const std::string keys = watchHint(t); !keys.empty()) say(19.4f, cx, 118, keys, {226, 226, 226, 255}, 1);
    // ---- the connection: ping as a green hill, red where something was lost ----
    if (net.live && con_.find("cg_lagometer")->i) {
        const float s = 107.6f, x = u.W - s, y = 863.6f, b = 5;
        part(HUD_NET);
        u.grad({x, y, s, s}, {74, 2, 2, 255}, {44, 0, 0, 255}, false);
        const size_t n = lag_.size(), fit = 54, from = n > fit ? n - fit : 0;
        const float in = s - b, step = in / float(fit);
        for (size_t i = from; i < n; i++) {
            const float h = std::clamp(float(lag_[i].ping) * 0.31f, 2.0f, s - 24);
            u.box({x + b + in - float(n - i) * step, y + s - h, step + 0.4f, h}, lag_[i].loss > 0 ? Color{255, 210, 0, 255} : Color{0, 255, 0, 255});
        }
        u.box({x, y, s, b}, {214, 0, 0, 255});
        u.box({x, y, b, s}, {198, 0, 0, 255});
        say(15.4f, x + 1.5f, 882.4f, std::to_string(net.ping), {240, 214, 214, 255});
    }
    if (const std::string own = handicapLine(); !own.empty()) {
        part(HUD_NET);
        say(19.4f, u.W - 8, 994, own, {226, 226, 226, 255}, 2);
    }
    part(HUD_PARTS);
}

// Who you look at, over the crosshair.
void ClientGame::hudSimpleName(double t) {
    const double q = t - crossTime_;
    if (crossClient_ < 0 || q < 0 || q >= 500) return;
    const bool en = isEnemy(crossClient_);
    if (en && !con_.find("cg_enemyCrosshairNames")->i) return;
    auto& u = u_;
    const Color c = fade(en ? Color{238, 238, 238, 255} : good, std::min(1.0, (500 - q) / 250));
    const std::string& n = clients_[size_t(crossClient_)].name;
    const float y = u.H / 2 - 110 - u.r.baseline(Font::Classic, 28 * u.s) / u.s;
    part(HUD_NAME);
    u.text(Font::Classic, 28, u.W / 2 + 1.4f, y + 1.4f, stripColors(n), {26, 22, 30, u8(c.a * 0.8f)}, 1);
    u.text(Font::Classic, 28, u.W / 2, y, n, c, 1);
    part(HUD_PARTS);
}

// Votes, countdowns, messages and chat, in the same plain letters.
void ClientGame::hudSimpleMessages(double t) {
    auto& u = u_;
    const float cx = u.W / 2;
    auto say = [&](float size, float x, float y, const std::string& s, Color c, int align = 0) {
        u.text(Font::Classic, size, x + 1.4f, y + 1.4f, stripColors(s), {26, 22, 30, u8(c.a * 0.8f)}, align);
        u.text(Font::Classic, size, x, y, s, c, align);
    };
    const std::string note = noticeLine(t);
    part(HUD_NOTICE);
    if (!note.empty()) say(34, cx, u.H * 0.17f, note, kWhite, 1);
    part(HUD_VOTE);
    if (const std::string v = voteLine(t); !v.empty()) say(24, 14, 160, v, {255, 226, 130, 255});
    part(HUD_CENTER);
    if (const double age = t - centerTime_; age >= 0 && age < 2500 && !center_.empty()) {
        float y = u.H * 0.24f;
        for (size_t i = 0, e; i <= center_.size() && y < u.H * 0.45f; i = e + 1) {
            e = std::min(center_.find('\n', i), center_.size());
            for (auto& l : textRows(u, Font::Classic, i ? 24.0f : 30.0f, center_.substr(i, e - i), u.W * 0.9f)) {
                if (!l.empty()) say(i ? 24.0f : 30.0f, cx, y, l, fade(kWhite, std::min(1.0, (2500 - age) / 300)), 1);
                y += i ? 30 : 38;
            }
        }
    }
    int shown = 0, skip = showChat ? chatBack : 0;
    float y = u.H - 150;
    part(HUD_CHAT);
    if (con_.find("cg_hudChat")->i || showChat)
        for (auto it = lines_.rbegin(); it != lines_.rend() && shown < (showChat ? 16 : 4); ++it) {
            const double q = t - it->t, life = it->chat ? 7000 : 3500;
            if (!showChat && (q > life || q < 0)) continue;
            if (skip-- > 0) continue;
            const float size = it->chat ? 23.0f : 20.0f;
            const auto rows = textRows(u, Font::Classic, size, it->s, cx - 130);   // the health stands in the middle
            for (auto l = rows.rbegin(); l != rows.rend(); ++l, y -= 28, shown++)
                say(size, 14, y, *l, fade(it->chat ? kWhite : Color{214, 214, 214, 255}, showChat ? 1 : std::min(1.0, (life - q) / 400)));
        }
    part(HUD_PARTS);
}
