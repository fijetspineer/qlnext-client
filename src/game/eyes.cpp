#include "game/eyes.h"
#include "game/cgame.h"

static float top(const EntityState& e) { return e.solid ? float((e.solid >> 16) & 255) - 32 : 32; }   // 32 standing, 16 crouched

static bool beamTouches(Vec3 eye, float yaw, float pitch, Vec3 at) {
    Vec3 d;
    angleVectors({pitch, yaw, 0}, &d, nullptr, nullptr);
    return ClientGame::rayPlayer(eye, d, 768, at, 32) >= 0;
}

void LateFinder::add(const Snapshot& s) {
    const PlayerState& p = s.ps;
    const int by = by_;   // the aim that made a hit is only in the update after the damage
    by_ = hurt_ >= 0 && p.damageEvent != hurt_ && p.damageCount > 0 ? p.persistant[PERS_ATTACKER] : -1;
    hurt_ = p.damageEvent;
    if (p.pm_type != PM_NORMAL) return;
    path_.push_back({s.serverTime, p.origin});
    for (auto& e : s.entities) {
        if (e.eType != ET_PLAYER || e.weapon != WP_LIGHTNING || e.number == p.clientNum) continue;
        const bool hit = by == e.number;
        if (hit || (e.eFlags & i32(EF_FIRING)))
            looks_[e.number].push_back({s.serverTime, e.pos.trBase + Vec3{0, 0, top(e) > 20 ? 26.0f : 12.0f}, e.apos.trBase.y,
                e.apos.trBase.x, hit});
    }
}

std::map<int, int> LateFinder::find() const {
    std::map<int, int> r;
    auto where = [&](int t, Vec3& at) {
        auto i = std::upper_bound(path_.begin(), path_.end(), t, [](int a, auto& b) { return a < b.first; });
        if (i == path_.begin() || i == path_.end()) return false;
        const auto &b = *i, &a = *(i - 1);
        if (b.first - a.first > 80) return false;
        at = lerp(a.second, b.second, float(t - a.first) / float(b.first - a.first));
        return true;
    };
    for (auto& [who, l] : looks_) {
        std::vector<const Look*> hits, misses;
        for (auto& k : l) if (k.hit) hits.push_back(&k);
        if (hits.size() < 25) continue;
        size_t h = 0;
        for (auto& k : l) {   // a beam hits every 50 ms, so only a longer silence means that it missed
            while (h < hits.size() && hits[h]->time < k.time) h++;
            if ((h == 0 || k.time - hits[h - 1]->time > 70) && (h == hits.size() || hits[h]->time - k.time > 70)) misses.push_back(&k);
        }
        const size_t step = misses.size() / 2000 + 1;
        std::array<double, 41> score{};
        double best = 0;
        for (size_t i = 0; i < score.size(); i++) {
            auto share = [&](const std::vector<const Look*>& v, size_t by) {
                int n = 0, in = 0;
                for (size_t j = 0; j < v.size(); j += by)
                    if (Vec3 at; where(v[j]->time - int(i) * 4, at)) { n++; in += beamTouches(v[j]->eye, v[j]->yaw, v[j]->pitch, at); }
                return n ? double(in) / n : 0.0;
            };
            score[i] = share(hits, 1) - share(misses, step);
            best = std::max(best, score[i]);
        }
        double sum = 0;
        int n = 0;
        for (size_t i = 0; i < score.size(); i++) if (score[i] > best - 0.02) { sum += double(i) * 4; n++; }
        if (best > 0.4) r[who] = int(sum / n + 0.5);   // anything less would be a guess
    }
    return r;
}

Snapshot Eyes::through(const Snapshot& s) {
    Snapshot o = s;
    const PlayerState& me = s.ps;
    o.entities.clear();
    seen_ = false;
    for (auto& e : s.entities) {
        if (e.number != who_ || e.eType != ET_PLAYER) { o.entities.push_back(e); continue; }
        seen_ = true;
        const int seq = ps_.eventSequence, hits = ps_.persistant[PERS_HITS];
        PlayerState p{};
        const bool dead = e.eFlags & i32(EF_DEAD);
        p.clientNum = who_;
        p.pm_type = dead ? PM_DEAD : PM_NORMAL;
        p.origin = e.pos.trBase;
        p.velocity = e.pos.trDelta;
        p.viewangles = e.apos.trBase;
        p.viewheight = dead ? -16 : top(e) > 20 ? 26 : 12;
        p.groundEntityNum = e.groundEntityNum;
        p.legsAnim = e.legsAnim;
        p.torsoAnim = e.torsoAnim;
        p.eFlags = e.eFlags;
        p.weapon = p.weaponPrimary = e.weapon;
        p.speed = 320;
        p.gravity = me.gravity;
        p.stats[STAT_HEALTH] = dead ? 0 : 100;   // never shown: see ClientGame::eyes
        p.stats[STAT_WEAPONS] = 1 << (e.weapon & 31);
        for (i32& a : p.ammo) a = -1;
        p.persistant[PERS_TEAM] = me.persistant[PERS_TEAM];
        p.persistant[PERS_ATTACKER] = me.clientNum;
        p.persistant[PERS_HITS] = hits;
        p.eventSequence = seq;
        for (int i = 0; i < 2; i++) { p.events[i] = ps_.events[i]; p.eventParms[i] = ps_.eventParms[i]; }
        if (e.event != event_ && (e.event & 255)) {   // their own steps, jumps and shots
            p.events[seq & 1] = e.event & 255;
            p.eventParms[seq & 1] = e.eventParm;
            p.eventSequence++;
        }
        event_ = e.event;
        ps_ = p;
    }
    if (damage_ > 0) {   // from the update before, see LateFinder::add
        ps_.persistant[PERS_HITS]++;
        ps_.persistant[PERS_ATTACKEE_ARMOR] = damage_ << 8;
    }
    damage_ = hurt_ >= 0 && me.damageEvent != hurt_ && me.persistant[PERS_ATTACKER] == who_ ? me.damageCount : 0;
    hurt_ = me.damageEvent;
    ps_.clientNum = who_;
    ps_.commandTime = s.serverTime - late_;
    o.ps = ps_;
    if (me.pm_type == PM_NORMAL || me.pm_type == PM_DEAD) {   // and there you are
        EntityState e{};
        e.number = e.clientNum = me.clientNum;
        e.eType = ET_PLAYER;
        e.eFlags = me.eFlags;
        e.pos.trType = e.apos.trType = TR_INTERPOLATE;
        e.pos.trBase = me.origin;
        e.pos.trDelta = me.velocity;
        e.apos.trBase = me.viewangles;
        e.angles2.y = float(me.movementDir);
        e.groundEntityNum = me.groundEntityNum;
        e.legsAnim = me.legsAnim;
        e.torsoAnim = me.torsoAnim;
        e.weapon = me.weapon;
        e.solid = 15 | 24 << 8 | (me.viewheight > 20 ? 64 : 48) << 16;
        for (int i = 0; i < 16; i++) if (me.powerups[i]) e.powerups |= 1 << i;
        if (me.eventSequence != mySeq_ && mySeq_ >= 0) {
            const int k = (me.eventSequence - 1) & 1;
            myEvent_ = (me.events[k] & 255) | (me.eventSequence & 3) << 8;
            myEventParm_ = me.eventParms[k];
            myEventAt_ = s.serverTime;
        }
        mySeq_ = me.eventSequence;
        if (s.serverTime - myEventAt_ < 300) { e.event = myEvent_; e.eventParm = myEventParm_; }
        o.entities.insert(std::upper_bound(o.entities.begin(), o.entities.end(), e.number,
            [](int n, const EntityState& x) { return n < x.number; }), e);
    }
    return o;
}
