// Parts of the screen that only show up now and then, for both layouts: low ammunition, races, the flash when you are hurt,
// and the vote for the next map.
#include "game/cgame.h"
using namespace theme;

enum { CS_VOTE_MAPS = 705, CS_VOTE_COUNT, CS_VOTE_OVER, CS_FLAGS = 658 };

std::string raceTime(int ms) {
    const int a = std::abs(ms);
    return a >= 60000 ? strf("%d:%02d.%03d", a / 60000, a / 1000 % 60, a % 1000) : strf("%d.%03d", a / 1000, a % 1000);
}

void ClientGame::hudExtra(double t, bool playing) {
    auto& u = u_;
    const float cx = u.W / 2;
    auto say = [&](Font f, float size, float y, const std::string& s, Color c) {
        u.text(f, size, cx + 1.5f, y + 1.5f, stripColors(s), {14, 14, 16, u8(c.a * 0.8f)}, 1);
        u.text(f, size, cx, y, s, c, 1);
    };
    const bool alive = playing && pred_.stats[STAT_HEALTH] > 0;
    if (const double age = t - hurtAt_; alive && age >= 0 && age < 500) {
        const std::string& set = con_.find("cg_screenDamage")->value;
        const u32 v = set.size() > 2 ? parseColor(set, 0) : 0;   // as in the original, the last two digits are how strong it is
        if (Color c{u8(v >> 24), u8(v >> 16), u8(v >> 8), u8(v)}; c.a) {
            c.a = u8(float(c.a) * float(1 - age / 500) * 0.8f);
            const Color none{c.r, c.g, c.b, 0};
            const float d = u.H * 0.16f;
            u.grad({0, 0, u.W, d}, c, none, false);
            u.grad({0, u.H - d, u.W, d}, none, c, false);
            u.grad({0, 0, d, u.H}, c, none, true);
            u.grad({u.W - d, 0, d, u.H}, none, c, true);
        }
    }
    if (const int how = con_.find("cg_drawAmmoWarning")->i; alive && how && match_.low)
        say(Font::Strong, how == 1 ? 30 : 20, u.H / 2 + (how == 1 ? -150 : 150), match_.low == 2 ? "Out of ammo" : "Low ammo",
            match_.low == 2 ? bad : warn);
    if (match_.gametype == 2 && playing) {
        const float y = u.H * 0.17f + 44;
        if (race_.on && race_.start > 0) say(Font::Number, 34, y, raceTime(std::max(int(t) - race_.start, 0)), hi);
        if (race_.last > 0) say(Font::Number, 20, y + 42, "Last " + raceTime(race_.last), dim);
        if (const double age = t - race_.splitAt; age >= 0 && age < 3000)
            say(Font::Number, 24, y + 68, (race_.split < 0 ? "-" : "+") + raceTime(race_.split), race_.split < 0 ? good : bad);
    }
}

std::string ClientGame::scoreText(int v) const {
    if (hudGametype_ == 2) return v > 0 && v < 0x7fffffff ? raceTime(v) : "-";
    return v <= -999 ? "-" : std::to_string(v);
}

std::string ClientGame::placed(int cs, const char* otherwise) const {
    const std::string& s = gs_.cs[size_t(cs)];
    if (s.empty()) return otherwise;
    for (auto& c : clients_) if (c.valid && c.called && stripColors(c.real) == stripColors(s)) return c.name;
    return s;
}

int ClientGame::watchable() const {
    return net.live && haveState_ && pred_.pm_type == PM_SPECTATOR && !(pred_.pm_flags & PMF_FOLLOW) && crossClient_ >= 0
        && now_ - crossTime_ >= 0 && now_ - crossTime_ < 200 && clients_[size_t(crossClient_)].valid ? crossClient_ : -1;
}

std::string ClientGame::flagState(int team) const {
    const int gt = hudGametype_;
    const std::string& s = gs_.cs[CS_FLAGS];
    if (gt == 5 && s.size() >= 2) {
        const char c = s[team == TEAM_BLUE];
        return strf("gfx/2d/flag_status/%s_flag_%s", team == TEAM_BLUE ? "blue" : "red", c == '1' ? "taken" : c == '2' ? "dropped" : "at_base");
    }
    if (gt == 6 && !s.empty() && team == TEAM_FREE)
        return s[0] == '2' ? "gfx/2d/flag_status/red_flag_taken" : s[0] == '3' ? "gfx/2d/flag_status/blue_flag_taken"
            : s[0] == '4' ? "gfx/2d/flag_status/flag_dropped" : "gfx/2d/flag_status/flag_at_base";
    return "";
}

// ---- the next map ------------------------------------------------------------------------------------------------------
bool ClientGame::mapVoteOpen() const {
    return haveState_ && pred_.pm_type == PM_INTERMISSION && !mapVoteHidden_ && !gs_.cs[CS_VOTE_MAPS].empty()
        && gs_.cs[CS_VOTE_OVER] != "1";
}

void ClientGame::hudMapVote(double) {
    if (!mapVoteOpen()) return;
    auto& u = u_;
    const std::string &maps = gs_.cs[CS_VOTE_MAPS], &votes = gs_.cs[CS_VOTE_COUNT];
    const float w = std::min(340.0f, (u.W - 120) / 3), h = std::round(w * 9 / 16), gap = 10, x0 = std::round((u.W - 3 * w - 2 * gap) / 2), y = u.H - h - 52 - 40;
    int n[3], most = 0;
    for (int i = 0; i < 3; i++) most = std::max(most, n[i] = atoi(infoValue(votes, std::to_string(i)).c_str()));
    for (int i = 0; i < 3; i++) {
        const std::string map = infoValue(maps, strf("map_%d", i)), title = infoValue(maps, strf("title_%d", i)), gt = infoValue(maps, strf("gt_%d", i));
        if (map.empty()) continue;
        const bool mine = mapPick == i + 1;
        const Rect q{x0 + float(i) * (w + gap), y, w, h};
        u.box(q, {30, 32, 36, 255});
        if (const int m = r_.smallPicture(lower(map)); m >= 0) u.image(q, m, {255, 255, 255, 255});
        u.plate({q.x, y + h, w, 52}, mine ? hi : a(bg, 240), 16, 4);
        u.cap(q.x + 42, y + h + 26, std::to_string(i + 1), mine ? ink : hi, a(mine ? ink : hi, 130));
        u.textFit(Font::Strong, 21, q.x + 54, y + h + 13, w - 120, title.empty() ? map : title, mine ? ink : hi);
        u.text(Font::Display, 40, q.x + w - 14, y + h + 1, std::to_string(n[i]), mine ? ink : n[i] && n[i] == most ? good : dim, 2);
        if (!gt.empty()) {
            const float gw = u.width(Font::Strong, 18, gt) + 20;
            u.box({q.x, y, gw, 30}, a(bg, 220));
            u.text(Font::Strong, 18, q.x + 10, y + 4, gt, hi);
        }
    }
}

// What the keys do while you watch somebody, for the first seconds. Only spectators can let go: whoever died in a team
// round stays with the team unless the server allows it (qagame 0x10033f82, g_teamSpecFreeCam).
std::string ClientGame::watchHint(double t) {
    const bool on = net.live && !canvas_ && (pred_.pm_flags & PMF_FOLLOW) && clients_[size_t(gs_.clientNum & 63)].team == TEAM_SPEC;
    if (on && !watching_) watchingAt_ = t;
    watching_ = on;
    return on && t - watchingAt_ < 6000 ? "Fire: next player, Jump: fly free" : "";
}

std::string ClientGame::handicapLine() const {
    const auto& p = pred_;
    if (p.clientNum < 0 || p.clientNum > 63 || p.pm_type == PM_SPECTATOR || (p.pm_flags & PMF_FOLLOW)) return "";
    const int own = clients_[size_t(p.clientNum)].handicap;
    return own < 100 ? strf("Handicap %d", own) : "";
}

// While you watch somebody who dies, the view goes on to whoever did it.
void ClientGame::followKiller(double t) {
    if (killer_ < 0 || t - killerAt_ < 400) return;
    const int who = std::exchange(killer_, -1);
    if (!con_.find("cg_followKiller")->i || !net.live || !cur_ || !(cur_->ps.pm_flags & PMF_FOLLOW) || who > 63 || who == cur_->ps.clientNum
        || !clients_[size_t(who)].valid || clients_[size_t(who)].team == TEAM_SPEC || t - killerAt_ > 1500)
        return;
    if (appCommand) appCommand({"follow", std::to_string(who)});
}
