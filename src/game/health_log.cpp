#include "game/health_log.h"
#include "game/cgame.h"
#include <numeric>

void HealthLog::gamestate(const Gamestate& gs) {
    start_ = atoi(infoValue(gs.cs[CS_SERVERINFO], "g_startingHealth").c_str());
    gametype_ = atoi(infoValue(gs.cs[CS_SERVERINFO], "g_gametype").c_str());
    for (int i = 0; i < 64; i++) player(i, gs.cs[size_t(CS_PLAYERS + i)]);
}

void HealthLog::player(int n, const std::string& info) {
    const int own = atoi(infoValue(info, "hc").c_str());
    full_[size_t(n)] = own > 0 ? own : start_ > 0 ? start_ : 100;
}

void HealthLog::command(const std::string& c) {
    if (!c.starts_with("cs ")) return;
    const auto a = Console::split(c);
    const int n = a.size() > 2 ? atoi(a[1].c_str()) - CS_PLAYERS : -1;
    if (n >= 0 && n < 64) player(n, a[2]);
}

// The number that flies off a player says who hit and how hard, and it starts over the head of whoever was hit.
void HealthLog::hit(const Snapshot& s, const EntityState& plum) {
    int who = -1;
    float best = 90;
    auto near = [&](int n, Vec3 at) {
        if (n == plum.clientNum) return;
        if (const float d = length(plum.pos.trBase - at - Vec3{0, 0, 32}); d < best) { best = d; who = n; }
    };
    for (auto& e : s.entities) if (e.eType == ET_PLAYER && e.number < 64) near(e.number, e.pos.trBase);
    if (s.ps.pm_type == PM_NORMAL || s.ps.pm_type == PM_DEAD) near(s.ps.clientNum, s.ps.origin);
    if (who < 0) return;
    steps_[size_t(who)].push_back({s.serverTime, Hit, plum.generic1, 0});
    if (plum.clientNum >= 0 && plum.clientNum < 64) steps_[size_t(plum.clientNum)].push_back({s.serverTime, Heal, plum.generic1, 0});
    if (who == s.ps.clientNum) taken_ += plum.generic1;
    if (plum.clientNum == s.ps.clientNum) dealt_ += plum.generic1;
}

void HealthLog::add(const Snapshot& s) {
    const int t = s.serverTime;
    const PlayerState& me = s.ps;
    const size_t self = size_t(me.clientNum & 63);
    const bool first = time_ < 0;
    std::vector<std::pair<size_t, int>> screams;
    dealt_ = taken_ = 0;
    const bool on = me.pm_type == PM_NORMAL && me.stats[STAT_HEALTH] > 0,
        same = !first && was_.clientNum == me.clientNum && was_.pm_type == PM_NORMAL && was_.stats[STAT_HEALTH] > 0;
    if (on && (first || was_.clientNum != me.clientNum || was_.persistant[PERS_SPAWN_COUNT] != me.persistant[PERS_SPAWN_COUNT])) {
        if (!first) {
            extra_ = std::max(me.stats[STAT_HEALTH] - me.stats[STAT_MAX_HEALTH], 0);
            armor_ = me.stats[STAT_ARMOR];
        }
        // a new life without having died, or a new round: that is one for everybody
        const bool rounds = gametype_ == 4 || gametype_ == 9 || gametype_ >= 11;
        for (size_t i = 0; i < 64; i++)
            if (!first && (i == self || rounds || same)) { steps_[i].push_back({t, Spawn, full_[i] + extra_, armor_}); dead_[i] = false; }
    }
    for (auto& e : s.entities) {
        if (e.eType == ET_PLAYER && e.number < 64) {
            const size_t n = size_t(e.number);
            auto& v = steps_[n];
            const bool dead = e.eFlags & i32(EF_DEAD);
            if (dead && !dead_[n]) v.push_back({t, Dead, 0, 0});
            if (!dead && dead_[n]) v.push_back({t, Spawn, full_[n] + extra_, armor_});
            dead_[n] = dead;
            if (e.event != event_[n] && !first) {
                const int ev = e.event & 255;
                if (ev == 53) screams.push_back({n, e.eventParm});
                if (ev == 15 || ev == 16) v.push_back({t, Item, e.eventParm, 0});
            }
            event_[n] = e.event;
            continue;
        }
        const int kind = e.eType - ET_EVENTS;
        if (kind <= 0) continue;
        auto& [was, last] = seen_[e.number];
        const bool fresh = was != kind || t - last > 320;
        was = kind;
        last = t;
        if (!fresh || first) continue;
        if (kind == 96 && e.generic1 > 0) hit(s, e);
        if (kind == 58 && e.otherEntityNum >= 0 && e.otherEntityNum < 64) {
            const size_t n = size_t(e.otherEntityNum);
            if (!dead_[n]) steps_[n].push_back({t, Dead, 0, 0});
            dead_[n] = true;
        }
    }
    for (auto [n, level] : screams) {   // after the hit that caused it, and what its owner got back in the same update is on top
        int back = 0;
        for (auto i = steps_[n].rbegin(); i != steps_[n].rend() && i->time == t; ++i) if (i->kind == Heal) back += i->a;
        steps_[n].push_back({t, Level, level, back});
    }
    // what it does say: everybody's while you are dead or watching, your team's always
    bool any = false;
    for (auto& e : s.entities) any |= e.eType == ET_PLAYER && e.number < 64 && e.health > 0 && e.health < 1000;
    if (any)
        for (auto& e : s.entities)
            if (e.eType == ET_PLAYER && e.number < 64 && e.health > 0 && e.health < 1000 && !(e.eFlags & i32(EF_DEAD)))
                steps_[size_t(e.number)].push_back({t, Real, e.health, e.armor});
    if (on && same && dealt_ > 0 && me.stats[STAT_HEALTH] < me.stats[STAT_MAX_HEALTH] && me.stats[STAT_ARMOR] == 0)
        shares_.push_back(float(me.stats[STAT_HEALTH] - was_.stats[STAT_HEALTH] + taken_) / float(dealt_));
    was_ = me;
    if (first) begin_ = t;
    time_ = t;
}

// from: what they had when the recording began, -1 when that is not known. off: how far the count was from what the recording
// says, up to the first time it says it. drift: the same against the screams, all the way.
std::vector<HealthLog::Vital> HealthLog::play(const std::vector<Step>& steps, int from, int most, float* off, float* drift) const {
    std::vector<Vital> r;
    int hp = from, ar = 0, full = most, tick = 0;
    auto put = [&](int t) {
        if (!r.empty() && r.back().time == t) r.back() = {t, hp, ar};
        else if (r.empty() || r.back().health != hp || r.back().armor != ar) r.push_back({t, hp, ar});
    };
    for (size_t k = 0; k < steps.size(); k++) {
        const Step& s = steps[k];
        if (full > 0) for (; s.time - tick >= 1000 && (hp > full || ar > full); tick += 1000) {   // above full it melts
            hp -= hp > full;
            ar -= ar > full;
            put(tick + 1000);
        }
        if (hp <= full && ar <= full) tick = s.time;
        switch (s.kind) {
        case Real:
            if (off) { *off += float(std::abs(hp - s.a) * 4); return r; }
            hp = s.a;
            ar = std::max(s.b, 0);
            break;
        case Spawn:
            if (off) return r;
            hp = s.a; ar = s.b; full = s.a - extra_; tick = s.time; break;
        case Dead:
            if (off) { *off += float(std::max(hp - 1, 0) * 4); return r; }
            hp = ar = 0;
            break;
        case Hit:
            if (hp <= 0) break;
            {
                const int save = std::min(int(std::ceil(float(s.a) * 0.66f)), ar);
                ar -= save;
                hp = std::max(hp - (s.a - save), 1);   // whoever is dead says so
            }
            break;
        case Heal:
            if (hp > 0 && heal_ > 0) hp = std::max(hp, std::min(hp + int(float(s.a) * heal_ + 0.5f), full > 0 ? full : 200));
            break;
        case Level: {   // how loud somebody screams goes by what is left: below 25, 50, 75, or more
            if (hp <= 0) break;
            const int lo = s.a <= 20 ? 1 : s.a <= 40 ? 25 : s.a <= 60 ? 50 : 75, was = hp;
            hp = std::clamp(hp, lo, lo < 75 ? (lo == 1 ? 24 : lo + 24) + int(float(s.b) * heal_ + 0.5f) : 999);
            if (off) *off += float(std::abs(hp - was));
            if (drift) *drift += float(std::abs(hp - was));
            if (off) hp = was;
            break;
        }
        case Item: {
            if (hp <= 0 || s.a < 1 || s.a >= kNumItems || full <= 0) break;
            static const int armor[] = {0, 100, 50, 25, 5}, health[] = {0, 100, 50, 25, 5};
            const ItemDef& i = kItems[s.a];
            if (i.type == 3 && i.tag < 5) ar = std::max(ar, std::min(ar + armor[i.tag], full * 2));
            if (i.type == 4 && i.tag < 5) hp = std::max(hp, std::min(hp + health[i.tag], i.tag == 1 || i.tag == 4 ? full * 2 : full));
            break;
        }
        }
        put(s.time);
    }
    return r;
}

void HealthLog::finish() {
    for (auto& v : steps_) {   // and by everybody whose health was seen before and after a hit
        const Step* a = nullptr;
        int dealt = 0, taken = 0;
        for (auto& x : v) {
            if (x.kind == Heal) dealt += x.a;
            else if (x.kind == Hit) taken += x.a;
            else if (x.kind == Real) {
                if (a && dealt > 0 && x.b <= 0 && a->b <= 0 && x.a < 100 && x.time - a->time < 100)
                    shares_.push_back(float(x.a - a->a + taken) / float(dealt));
                a = &x;
                dealt = taken = 0;
            } else if (x.kind != Level) a = nullptr;
        }
    }
    std::sort(shares_.begin(), shares_.end());
    heal_ = shares_.size() < 5 ? 0 : std::clamp(shares_[shares_.size() / 2], 0.0f, 2.0f);
    int one = 0;   // on a lightning server every hit is the same, so health only ever has certain values
    for (auto& v : steps_) for (auto& x : v) if (x.kind == Hit) one = std::gcd(one, x.a);
    // Where nobody was seen getting something back, it is tried both ways: the wrong one soon contradicts the screams.
    float drift[2] = {};
    if (shares_.size() < 5) {
        for (int k = 0; k < 2; k++) {
            heal_ = float(k);
            for (size_t i = 0; i < 64; i++) play(steps_[i], begins(i, one), full_[i], nullptr, &drift[k]);
        }
        heal_ = drift[1] < drift[0] ? 1.0f : 0.0f;
    }
    for (size_t i = 0; i < 64; i++) {
        const int h = begins(i, one);
        out_[i] = play(steps_[i], h, full_[i], nullptr, nullptr);
        if (h > 0) out_[i].insert(out_[i].begin(), {begin_, h, 0});
    }
}

// Who was in the middle of a life at the start: every value is tried, and what follows says which one it was. -1: it does not.
int HealthLog::begins(size_t n, int one) const {
    const auto& v = steps_[n];
    if (v.empty() || v[0].kind == Real || v[0].kind == Spawn || armor_) return -1;
    std::vector<int> fit;
    float best = 1e9f;
    for (int h = 1; h <= full_[n]; h++) {
        float off = 0;
        play(v, h, full_[n], &off, nullptr);
        if (off < best) { best = off; fit.clear(); }
        if (off <= best) fit.push_back(h);
    }
    if (fit.back() - fit.front() > 12) return -1;
    for (int h : fit) if (one > 1 && (full_[n] - h) % one == 0) return h;
    return fit[fit.size() / 2];
}

HealthLog::Vital HealthLog::at(int who, int time) const {
    if (who < 0 || who > 63) return {time, -1, 0};
    const auto& v = out_[size_t(who)];
    const auto i = std::upper_bound(v.begin(), v.end(), time, [](int t, const Vital& x) { return t < x.time; });
    return i == v.begin() ? Vital{time, -1, 0} : *(i - 1);
}
