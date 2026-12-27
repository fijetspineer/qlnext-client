// What a match tells you besides the fight itself: the announcer, countdowns, votes, pauses and medals. When it says
// what was read from the original's cgame, and the settings have its names.
#include "game/cgame.h"
using namespace theme;

enum { CS_INTERMISSION = 14, CS_ROUND_START = 662,
    CS_PAUSE = 669, CS_PAUSE_END = 670 };
enum { GT_DUEL = 1, GT_RACE = 2, GT_TDM = 3, GT_FREEZE = 9, GT_ATTACK = 11 };

static bool rounds(int gametype) { return gametype == 4 || gametype == 9 || gametype == 11 || gametype == 12; }

static int number(const std::string& s) { return atoi(s.c_str()); }

std::string ClientGame::voice(const std::string& line) const {
    static const char* from[] = {"", "vo", "vo_evil", "vo_female"};
    const int v = con_.find("cg_announcer")->i;
    if (v < 1 || v > 3) return "";
    const std::string s = std::string("sound/") + from[v] + "/" + line;
    return fs_.exists(s + ".ogg") ? s : "sound/vo/" + line;
}

void ClientGame::say(const std::string& line) {   // one after the other
    if (match_.over || match_.queue.size() > 8) return;
    if (const std::string s = voice(line); !s.empty()) match_.queue.push_back(s);
}

void ClientGame::sayNow(const std::string& line) {
    if (const std::string s = voice(line); !s.empty()) audio_.playLocal(sound(s), 1, SND_ANNOUNCER);
}

void ClientGame::loadVoices() {   // before the match, so nothing is read from disk in the middle of it
    std::vector<std::string> v;
    static const char* from[] = {"", "vo", "vo_evil", "vo_female"};
    if (const int k = con_.find("cg_announcer")->i; k > 0 && k < 4)
        for (auto& f : fs_.list(std::string("sound/") + from[k] + "/", ".ogg")) v.push_back(f.substr(0, f.rfind('.')));
    for (auto n : {"sound/world/klaxon1", "sound/world/klaxon2", "sound/world/buzzer", "sound/world/bell_01",
        "sound/misc/chaching", "sound/weapons/lowammo", "sound/items/wearoff", "sound/items/damage3",
        "sound/items/protect3", "sound/items/regen", "sound/misc/electrogib_01", "sound/misc/electrogib_02",
        "sound/misc/electrogib_03", "sound/misc/electrogib_04"})
        v.push_back(n);
    for (int i = 1; i < 7; i++) v.push_back(strf("sound/feedback/impact%d", i));
    audio_.preload(v);
}

void ClientGame::resetMatch(bool whole) {
    const bool had = match_.known;
    match_ = {};
    match_.known = had && !whole;
    readMatch();
    match_.warm = match_.warmConfig();
}

int ClientGame::Match::warmConfig() const { return roundWarm ? roundWarm : warmup; }

void ClientGame::readMatch() {
    auto& m = match_;
    const std::string &si = gs_.cs[CS_SERVERINFO], &w = gs_.cs[CS_WARMUP], &r = gs_.cs[CS_ROUND];
    m.gametype = number(infoValue(si, "g_gametype"));
    m.timelimit = number(infoValue(si, "timelimit"));
    m.fraglimit = number(infoValue(si, "fraglimit"));
    m.overtime = number(infoValue(si, "g_overtime"));
    m.roundlimit = number(infoValue(si, "roundtimelimit"));
    const std::string t = infoValue(w, "time");
    m.warmup = number(t.empty() ? w : t);
    m.roundWarm = rounds(m.gametype) ? number(infoValue(r, "time")) : 0;
    m.round = rounds(m.gametype) ? number(infoValue(r, "round")) : 0;
    m.pause = number(gs_.cs[CS_PAUSE]);
    m.resume = number(gs_.cs[CS_PAUSE_END]);
    m.over = number(gs_.cs[CS_INTERMISSION]) == 1;
    const std::string g = infoValue(si, "g_gravity");
    setWorldGravity(g.empty() ? 800.0f : float(atof(g.c_str())));   // what grenades and dropped things fall with
    tiered_ = number(infoValue(si, "armor_tiered"));
    weaponsGo_ = number(infoValue(si, "g_weaponRespawn"));
}

void ClientGame::matchChanged(int i, const std::string& was) {
    auto& m = match_;
    const int warmup = m.warmup, pause = m.pause;
    readMatch();
    if (i == CS_WARMUP && m.warmup > 0 && warmup <= 0)
        sayNow(m.gametype >= GT_TDM && m.gametype != 12 ? "prepare_your_team" : "prepare_to_fight");
    if (i == CS_ROUND) m.timeSaid &= ~8;
    m.warm = m.warmConfig();
    if (i == CS_VOTE_STRING && !gs_.cs[CS_VOTE_STRING].empty() && gs_.cs[CS_VOTE_STRING] != was) say("vote_now");
    if (i == CS_PAUSE && m.pause && !pause) audio_.playLocal(sound("sound/world/klaxon1"), 1, SND_FEEDBACK);
}

void ClientGame::fight() {
    match_.second = -1;
    match_.fightAt = now_;
    match_.queue.clear();
    center_ = match_.gametype == GT_RACE ? "GO!" : "FIGHT!";
    centerTime_ = now_ - 1000;   // shorter than other messages
    sayNow(match_.gametype == GT_RACE ? "go" : "fight");
}

void ClientGame::countdown(int s) {
    auto& m = match_;
    if (s == 5) {
        if (m.pause) sayNow("prepare_to_fight");
        else if (rounds(m.gametype)) sayNow("round_begins_in");
    } else if (s == 3) sayNow("three");
    else if (s == 2) sayNow("two");
    else if (s == 1) sayNow("one");
    else if (s == 0 && rounds(m.gametype) && now_ - m.fightAt > 3000) fight();
}

void ClientGame::reward(const char* medal, const std::string& line, int count) {
    if (con_.find("cg_announcerRewardsVO")->i) say(line);
    if (!con_.find("cg_drawRewards")->i || previewing_) return;
    if (match_.medals.size() > 5) match_.medals.pop_front();
    match_.medals.push_back({r_.registerMaterial(std::string("menu/medals/medal_") + medal, Surface::Ui), count, now_});
}

void ClientGame::awardEvent(int kind, int count) {
    static const std::pair<const char*, int> a[] = {{"combokill", 3}, {"rampage", 3}, {"midair", 3}, {"revenge", 3},
        {"perforated", 0}, {"headshot", 0}, {"accuracy", 0}, {"quadgod", 0}, {"firstfrag", 0}, {"perfect", 0}};
    if (kind < 0 || kind > 9) return;
    const std::string n = a[kind].first;
    reward(n.c_str(), n == "quadgod" ? "quad_god" : n == "firstfrag" ? "first_frag"
        : a[kind].second ? n + char('1' + random(3)) : n, count);
}

// Compares two updates of the player being watched, like CG_CheckLocalSounds.
void ClientGame::matchStep(const PlayerState& p, int time) {
    auto& m = match_;
    const PlayerState o = m.last;
    const int old = m.lastTime;
    const bool same = m.known && o.clientNum == p.clientNum && time > old;
    m.last = p;
    m.lastTime = time;
    m.known = true;
    if (!same || m.over) return;
    auto V = [](const PlayerState& s, int i) { return s.persistant[i]; };
    if (V(p, PERS_SPAWN_COUNT) == V(o, PERS_SPAWN_COUNT)) {
        auto grew = [&](int i) { return V(p, i) && V(p, i) != V(o, i); };
        auto one = [&](const char* n) { return n + std::string(1, char('1' + random(3))); };
        if (grew(13)) reward("capture", "", V(p, 13));
        if (grew(11)) reward("assist", "assist", V(p, 11));
        if (grew(10)) reward("defense", "defense", V(p, 10));
        if (grew(8)) reward("impressive", V(p, 8) == 1 ? "first_impressive" : one("impressive"), V(p, 8));
        if (grew(9)) reward("excellent", V(p, 9) == 1 ? "first_excellent" : one("excellent"), V(p, 9));
        if (grew(12)) reward("gauntlet", V(p, 12) == 1 ? "first_gauntlet" : one("humiliation"), V(p, 12));
        const int e = V(p, PERS_PLAYEREVENTS) ^ V(o, PERS_PLAYEREVENTS);
        if (e & 7 && con_.find("cg_announcerRewardsVO")->i) say(e & 1 ? "denied" : e & 2 ? one("humiliation") : "holy_shit");
        const int rank = V(p, PERS_RANK), before = V(o, PERS_RANK);
        if (!m.warm && !(e & 8) && rank != before && m.gametype < GT_TDM) {
            const bool leads = con_.find("cg_announcerLeadsVO")->i, ties = con_.find("cg_announcerTiesVO")->i;
            if (rank == 0) { if (leads) say("lead_taken"); }
            else if (rank == 0x4000) { if (ties) say("lead_tied"); }
            else if (!(before & ~0x4000) && leads) say("lead_lost");
        }
    }
    if (m.warmup || m.pause) return;
    const int start = number(gs_.cs[CS_LEVEL_START]), minute = 60000, limit = m.timelimit * minute;
    auto passed = [&](int at) { return time - start > at && old - start <= at; };
    if (limit > 0) {
        if (!(m.timeSaid & 4) && passed(limit + 2000)) {
            m.timeSaid |= 7;
            if (!m.overtime || rounds(m.gametype)) say("sudden_death");
        } else if (!(m.timeSaid & 2) && passed(limit - minute)) {
            m.timeSaid |= 3;
            say("1_minute");
        } else if (m.timelimit > 5 && !(m.timeSaid & 1) && passed(limit - 5 * minute)) {
            m.timeSaid |= 1;
            say("5_minute");
        }
    }
    if (const int r = number(gs_.cs[CS_ROUND_START]); rounds(m.gametype) && m.roundlimit > 30 && r > 0
        && !(m.timeSaid & 8) && time > r + m.roundlimit * 1000 - 30000 && old <= r + m.roundlimit * 1000 - 30000) {
        m.timeSaid |= 8;
        say("30_second_warning");
    }
    if (m.fraglimit > 0 && m.gametype <= GT_TDM) {
        const int left = m.fraglimit - number(gs_.cs[CS_SCORES1]);
        if (left == 1 && !(m.fragsSaid & 4)) { m.fragsSaid |= 7; say("1_frag"); }
        else if (left == 2 && m.fraglimit > 2 && !(m.fragsSaid & 2)) { m.fragsSaid |= 3; say("2_frags"); }
        else if (left == 3 && m.fraglimit > 3 && !(m.fragsSaid & 1)) { m.fragsSaid |= 1; say("3_frags"); }
    }
}

void ClientGame::matchFrame(double t) {
    auto& m = match_;
    if (m.sayAt > t + 2000) m.sayAt = 0;   // a jump in a recording
    if (!m.queue.empty() && t >= m.sayAt) {
        audio_.playLocal(sound(m.queue.front()), 1, SND_ANNOUNCER);
        m.queue.pop_front();
        m.sayAt = t + 1500;
    }
    const int until = m.pause ? m.resume : m.warm;
    if (until > 0) {
        const int s = std::max(int((until - t + 1000) / 1000), 0);
        if (s != m.second) {
            // before a round-based match only the rounds are counted down
            if (m.second >= 0 && (m.pause || !rounds(m.gametype) || m.round > 0 || m.gametype == GT_ATTACK)) countdown(s);
            m.second = s;
        }
    } else if (m.second >= 0) {
        if (rounds(m.gametype) && m.round > 0 && now_ - m.fightAt > 3000) fight();
        m.second = -1;
    }
    if (pred_.pm_type != PM_NORMAL || pred_.stats[STAT_HEALTH] <= 0) { m.low = 0; return; }
    // ammunition: a fifth of what the weapon can hold
    static const int full[16] = {0, 0, 150, 25, 25, 25, 150, 25, 150, 25, 0, 25, 25, 200, 150, 0};
    const int w = pred_.weapon, a = w > 0 && w < 16 ? pred_.ammo[w] : -1,
        low = a < 0 || !full[w & 15] || float(a) >= float(full[w]) * con_.find("cg_lowAmmoWarningPercentile")->f ? 0 : a ? 1 : 2;
    if (low == 1 && m.low == 0 && w == m.lowOf && con_.find("cg_lowAmmoWarningSound")->i)
        audio_.playLocal(sound("sound/weapons/lowammo"), 1, SND_WEAPONS);
    m.low = low;
    m.lowOf = w;
    for (int i = 1; i < 16; i++)
        if (const int left = pred_.powerups[i] - int(t); left > 0 && left < 5000 && !m.pause) {
            if (left / 1000 != m.wearing) audio_.playLocal(sound("sound/items/wearoff"), 1, SND_ITEMS);
            m.wearing = left / 1000;
        }
}

int ClientGame::matchClock(double t) const { return match_.pause ? match_.pause : int(t); }

void ClientGame::gameOver() {
    auto& m = match_;
    m.queue.clear();
    if (con_.find("cg_buzzerSound")->i) audio_.playLocal(sound("sound/world/buzzer"), 1, SND_FEEDBACK);
    if (m.gametype < GT_TDM && m.last.persistant[PERS_TEAM] != TEAM_SPEC)
        say(m.last.persistant[PERS_RANK] == 0 ? "you_win" : "you_lose");
    if (!m.queue.empty()) { sayNow(m.queue.front().substr(m.queue.front().rfind('/') + 1)); m.queue.clear(); }
    m.over = true;
}

void ClientGame::teamEvent(int k) {
    auto& m = match_;
    const int me = clients_[size_t(pred_.clientNum & 63)].team;
    const bool leads = con_.find("cg_announcerLeadsVO")->i && m.gametype != GT_ATTACK;
    auto tell = [&](const char* s) { center_ = s; centerTime_ = now_; };
    // red and blue come in pairs: even numbers are about red
    auto by = [&](bool red, const char* ours, const char* theirs, const char* seen) {
        say(me == TEAM_RED || me == TEAM_BLUE ? (me == TEAM_RED) == red ? ours : theirs : seen);
    };
    auto flag = [&](const char* what, bool good) {
        audio_.playLocal(sound(std::string("sound/teamplay/") + what + (good ? "_yourteam" : "_opponent")), 1, SND_FEEDBACK);
    };
    switch (k) {
    case 0: flag("flagcapture", me == TEAM_RED); break;
    case 1: flag("flagcapture", me == TEAM_BLUE); break;
    case 2: flag("flagreturn", me != TEAM_BLUE); by(false, "your_flag_returned", "enemy_flag_returned", "blue_flag_returned"); break;
    case 3: flag("flagreturn", me != TEAM_RED); by(true, "your_flag_returned", "enemy_flag_returned", "red_flag_returned"); break;
    case 4: by(false, "your_flag_taken", "enemy_flag_taken", "blue_flag_taken"); break;
    case 5: by(true, "your_flag_taken", "enemy_flag_taken", "red_flag_taken"); break;
    case 8: if (m.gametype != GT_ATTACK) by(true, "your_team_scores", "enemy_scores", "red_scores"); break;
    case 9: if (m.gametype != GT_ATTACK) by(false, "your_team_scores", "enemy_scores", "blue_scores"); break;
    case 10: if (leads) by(true, "lead_taken", "lead_lost", "red_leads"); break;
    case 11: if (leads) by(false, "lead_taken", "lead_lost", "blue_leads"); break;
    case 12: if (con_.find("cg_announcerTiesVO")->i && m.gametype != GT_ATTACK) say("teams_tied"); break;
    case 14:
    case 15:
        m.queue.clear();
        if (con_.find("cg_buzzerSound")->i) audio_.playLocal(sound("sound/world/buzzer"), 1, SND_FEEDBACK);
        sayNow(k == 14 ? "red_wins" : "blue_wins");
        m.over = true;
        break;
    case 16: tell("Red wins the round"); say("red_wins_round"); break;
    case 17: tell("Blue wins the round"); say("blue_wins_round"); break;
    case 18: tell("Round draw"); m.queue.clear(); say("round_draw"); break;
    case 19: if (con_.find("cg_announcerLastStandingVO")->i) say("last_standing"); break;
    case 20: say("round_over"); break;
    default: break;
    }
}

// ---- on the screen ---------------------------------------------------------------------------------------------------
std::string ClientGame::keyFor(const char* cmd) const {
    for (auto& [k, v] : con_.binds) if (iequals(v, cmd)) return k;
    return "";
}

std::string ClientGame::voteLine(double t) {
    const int at = number(gs_.cs[CS_VOTE_TIME]), left = 30 - int(t - at) / 1000;
    if (at <= 0 || left < 0 || left > 30 || gs_.cs[CS_VOTE_STRING].empty()) return "";
    const std::string yes = keyFor("vote yes"), no = keyFor("vote no");
    return strf("Vote (%d): %s   yes%s %d   no%s %d", left, gs_.cs[CS_VOTE_STRING].c_str(), yes.empty() ? "" : (" [" + yes + "]").c_str(),
        number(gs_.cs[CS_VOTE_YES]), no.empty() ? "" : (" [" + no + "]").c_str(), number(gs_.cs[CS_VOTE_NO]));
}

std::string ClientGame::noticeLine(double t) {
    auto& m = match_;
    if (m.pause) return m.resume > int(t) ? strf("The match goes on in %d", int((m.resume - t + 1000) / 1000)) : "The match is paused";
    if (m.warm > int(t))
        return strf(rounds(m.gametype) && m.round > 0 ? "Round begins in %d" : "Starts in %d", int((m.warm - t + 1000) / 1000));
    if (m.warm >= 0 || !con_.find("cg_drawPregameMessages")->i) return "";
    return clients_[size_t(gs_.clientNum & 63)].ready ? "Warmup, you are ready" : "Warmup";
}

void ClientGame::hudNotices(double t) {
    auto& u = u_;
    auto& m = match_;
    const float cx = u.W / 2;
    const Color back{14, 15, 17, 224};
    // a vote runs for 30 seconds
    if (const int at = number(gs_.cs[CS_VOTE_TIME]), left = 30 - int(t - at) / 1000; at > 0 && left >= 0 && left <= 30
        && !gs_.cs[CS_VOTE_STRING].empty()) {
        const std::string yes = keyFor("vote yes"), no = keyFor("vote no"), what = "Vote: " + gs_.cs[CS_VOTE_STRING];
        const float w = std::max(u.width(Font::Title, 26, what) + 130, 400.0f), top = 116;
        part(HUD_VOTE);
        u.plate({0, top, w, 100}, back, 20, 4);
        u.text(Font::Title, 26, 24, top + 14, what, hi);
        u.text(Font::Display, 46, w - 20, top + 2, std::to_string(left), left < 6 ? bad : dim, 2);
        float x = 24;
        auto side = [&](const std::string& k, const char* l, const std::string& n, Color c) {
            if (!k.empty()) {
                const float kw = std::max(u.width(Font::Strong, 16, k) + 16, 28.0f);
                u.cap(x + kw, top + 71, k, hi, a(hi, 130));
                x += kw + 10;
            }
            x += u.text(Font::Strong, 22, x, top + 58, std::string(l) + " " + n, c) + 34;
        };
        side(yes, "Yes", std::to_string(number(gs_.cs[CS_VOTE_YES])), good);
        side(no, "No", std::to_string(number(gs_.cs[CS_VOTE_NO])), bad);
    }
    part(HUD_NOTICE);
    float y = u.H * 0.16f;
    auto line = [&](const std::string& s, float size, Color c) {
        const float w = u.capsWidth(Font::Title, size, s, 0.04f) + 320, h = size * 1.6f;
        u.band(cx, y, w, h, back);
        u.caps(Font::Title, size, cx, y + h * 0.15f, s, c, 1, 0.04f);
        y += h;
    };
    const bool playing = pred_.pm_type != PM_SPECTATOR && !(pred_.pm_flags & PMF_FOLLOW);
    const int until = m.pause ? m.resume : m.warm;
    if (until > int(t)) {   // the last five seconds are a number you cannot miss
        const int s = int((until - t + 1000) / 1000);
        const std::string what = m.pause ? "The match goes on" : rounds(m.gametype) && m.round > 0 ? "Round begins" : "Match starts";
        if (s > 5) line(what + strf(" in %d", s), 30, hi);
        else {
            line(what, 26, dim);
            // comes in a little larger with every second
            const float left = float(until - t) * 0.001f, in = 1 - ease((1 - (left - std::floor(left))) * 5), size2 = std::round((150 + 26 * in) / 4) * 4;
            u.band(cx, y, 460, 150, back);
            u.text(Font::Display, size2, cx, y + 75 - size2 * 0.62f, std::to_string(s), hi, 1);
        }
    } else if (m.pause)
        line("Paused", 30, warn);
    else if (m.warm < 0 && con_.find("cg_drawPregameMessages")->i) {
        int n[4] = {}, people = 0, ready = 0;
        for (auto& c : clients_) {
            if (!c.valid) continue;
            n[c.team & 3]++;
            if (c.team != TEAM_SPEC && c.steam) { people++; ready += c.ready; }
        }
        const bool teams = m.gametype >= GT_TDM && m.gametype != 12;
        const bool enough = teams ? n[TEAM_RED] && n[TEAM_BLUE] : n[TEAM_FREE] > 1;
        const std::string k = keyFor("readyup");
        if (!enough) line("Waiting for players", 24, dim);
        else if (playing && clients_[size_t(gs_.clientNum & 63)].ready)   // the same key would take it back
            line(people > 1 ? strf("You are ready, %d of %d", ready, people) : "You are ready", 26, good);
        else if (playing && !k.empty()) line("Press " + k + " when you are ready", 26, hi);
        else line("Waiting until everybody is ready", 24, dim);
    }
    // medals, side by side, for three seconds
    while (!m.medals.empty() && (t - m.medals.front().at > 3000 || m.medals.front().at > t + 50)) m.medals.pop_front();
    float x = cx - float(m.medals.size()) * 38;
    part(HUD_MEDALS);
    for (auto& q : m.medals) {
        const double age = t - q.at;
        const u8 al = u8(255 * std::clamp(std::min(age / 80, (3000 - age) / 300), 0.0, 1.0));
        u.image({x + 6, 150, 64, 64}, q.icon, {255, 255, 255, al});
        if (q.count > 1) u.text(Font::Display, 30, x + 38, 212, std::to_string(q.count), a(hi, al), 1);
        x += 76;
    }
    part(HUD_PARTS);
}
