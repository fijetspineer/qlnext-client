// The "Fun" page: relieving yourself on whoever you beat. Only you see it. The server hears nothing of it, and it changes nothing
// about the match: the keys work as always, a shot brings your own view back at once, and nobody is shown whom you could not
// see with your own eyes.
#include "game/cgame.h"

static constexpr float kFall = 800;
static constexpr double kShake = 650;   // the last drops

static Vec3 blend(Vec3 a, Vec3 b, float k) { return a + (b - a) * k; }

// The camera goes behind you, to the right, and looks at what you are aiming at.
void ClientGame::peeView(Vec3& org, Vec3& ang, double t, double ms) {
    const bool can = pred_.pm_type == PM_NORMAL && pred_.stats[STAT_HEALTH] > 0 && !(pred_.pm_flags & PMF_FOLLOW) && !behind_;
    if (!peeing) peeOver_ = false;
    if ((pred_.eFlags & i32(EF_FIRING)) || t - kickAt_ < 100) peeOver_ = true;   // a fight goes first
    const bool on = peeing && can && !peeOver_;
    if (peeEnd_ > t || peeFrom_ > t) peeEnd_ = peeFrom_ = -1e9;   // another clock
    if (on != peeOn_) { peeOn_ = on; (on ? peeFrom_ : peeEnd_) = t; }
    const bool stay = can && !peeOver_ && (on || t - peeEnd_ < kShake);
    third_ = std::clamp(third_ + float(std::clamp(ms, 0.0, 50.0)) / (stay ? 280.0f : peeOver_ || !can ? -80.0f : -240.0f), 0.0f, 1.0f);
    if (third_ <= 0) return;
    const float k = third_ * third_ * (3 - 2 * third_), far0 = std::clamp(con_.find("cg_peeCamera")->f, 50.0f, 200.0f);
    const Axis a = anglesToAxis({0, ang.y, 0});
    const Vec3 mn{-4, -4, -4}, mx{4, 4, 4}, from = pred_.origin + Vec3{0, 0, 20};
    Vec3 at = from - a.f * (far0 * 0.72f) - a.l * (far0 * 0.62f) + a.u * (far0 * 0.26f);
    Trace tr;
    map_.trace(tr, from, at, mn, mx, CONTENTS_SOLID);
    at = tr.endpos;
    Vec3 to = vecToAngles(pred_.origin + a.f * (far0 * 0.42f) - Vec3{0, 0, 8} - at);
    to.x = angleNormalize180(to.x);
    org = blend(org, at, k);
    ang = {angleNormalize180(ang.x) * (1 - k) + to.x * k, ang.y + angleNormalize180(to.y - ang.y) * k, ang.z * (1 - k)};
}

// With your own eyes, not with the camera behind you.
bool ClientGame::inPlainSight(const CEnt& c) const {
    const Axis a = anglesToAxis(vecToAngles(c.origin - aimEye_));
    for (const Vec3 p : {Vec3{0, 0, 8}, Vec3{0, 0, 30}, Vec3{0, 0, -20}, a.l * 14, a.l * -14}) {
        Trace tr;
        map_.trace(tr, aimEye_, c.origin + p, {}, {}, CONTENTS_SOLID);
        if (tr.fraction >= 1) return true;
    }
    return false;
}

void ClientGame::splash(Vec3 p, Vec3 n, Color c) {
    for (int i = 0; i < 2; i++)
        puff(mDrop_, p + n * 0.5f, n * (50 + 70 * frnd()) + Vec3{frnd() - 0.5f, frnd() - 0.5f, frnd() * 0.5f} * 90, 230, 0.75f, 0.35f, c, c, kFall);
}

// from: where it starts, dir: where it goes, carry: how fast you walk, force: 0 none, 1 all of it
void ClientGame::stream(Vec3 from, Vec3 dir, Vec3 carry, float force, double t, const std::vector<CEnt*>& others) {
    Color c = col("cg_peeColor", {255, 222, 64, 255});
    c.a = 215;
    const double before = streamAt_;
    const float dt = float(std::clamp(t - streamAt_, 0.0, 60.0)) * 0.001f;
    if (t < streamAt_ - 50 || t > streamAt_ + 500) { drops_.clear(); dropAt_ = t; streamFrom_ = from; streamDir_ = dir; }
    streamAt_ = t;
    Vec3 landed;
    bool lands = false;
    const bool pools = con_.find("cg_peePuddles")->i;
    for (auto& d : drops_) {
        const Vec3 to = d.p + d.v * dt - Vec3{0, 0, kFall * 0.5f * dt * dt};
        d.v.z -= kFall * dt;
        for (CEnt* o : others) {
            const Vec3 r = to - o->origin;
            const bool dead = o->cur.eFlags & i32(EF_DEAD);
            if (std::hypot(r.x, r.y) > (dead ? 26.0f : 15.0f) || r.z < -25 || r.z > (dead ? -13.0f : 30.0f)) continue;
            o->wetAt = t;
            o->wet = std::min(o->wet + 0.012f, 1.0f);
            if (random(2)) splash(to, normalize(Vec3{r.x, r.y, dead ? 20.0f : 4.0f}), c);
            landed = to;
            lands = d.gone = true;
            if (dead && pools) soak(o->origin - Vec3{r.x * -0.6f, r.y * -0.6f, 10}, t);
            break;
        }
        if (d.gone) continue;
        Trace tr;
        map_.trace(tr, d.p, to, {}, {}, CONTENTS_SOLID);
        d.p = tr.endpos;
        if (tr.fraction < 1 || tr.startsolid) {
            landed = d.p;
            lands = d.gone = true;
            if (random(2)) splash(d.p, tr.plane.n, c);
            if (tr.plane.n.z > 0.7f && pools) soak(d.p + Vec3{0, 0, 8}, t);
        } else if (t - d.at > 2500)
            d.gone = true;
    }
    std::erase_if(drops_, [](const Drop& d) { return d.gone; });
    if (force <= 0 || dropAt_ >= t) { streamFrom_ = from; streamDir_ = dir; }
    if (force <= 0)
        dropAt_ = t;
    else
        for (; dropAt_ <= t; dropAt_ += 7) {   // evenly, whatever the frame rate is
            const float s = float(t - dropAt_) * 0.001f, w = float(dropAt_);
            // you have moved and turned since the last frame, so each drop starts where you were at its time
            const float k = t > before ? std::clamp(float((dropAt_ - before) / (t - before)), 0.0f, 1.0f) : 1;
            const Vec3 at = blend(streamFrom_, from, k), to = normalize(blend(streamDir_, dir, k)), side = normalize(cross(to, {0, 0, 1}));
            const float push = 235 * std::clamp(con_.find("cg_peePower")->f, 0.4f, 2.5f) * force * (1 + 0.035f * std::sin(w * 0.011f) + 0.02f * std::sin(w * 0.037f));
            const Vec3 v = to * push + side * (5 * std::sin(w * 0.0063f) + 3 * std::sin(w * 0.019f)) + carry;
            drops_.push_back({at + v * s, v, dropAt_, false});
        }
    streamFrom_ = from;
    streamDir_ = dir;
    for (size_t i = 0; i < drops_.size(); i++) {
        const Drop& d = drops_[i];
        const float age = float(t - d.at) * 0.001f, w = 1.5f - std::min(age, 0.5f) * 0.9f;
        const bool joined = i + 1 < drops_.size() && drops_[i + 1].at - d.at < 8 && length(drops_[i + 1].p - d.p) < 24;
        const Vec3 b = joined && (age < 0.42f || i % 3) ? drops_[i + 1].p : d.p - normalize(d.v) * 1.6f;   // further down it breaks into drops
        softLine(mBeamCore_, d.p, b, w, c);
        softLine(mBeamCore_, d.p, b, w * 0.35f, {u8(c.r + (255 - c.r) * 3 / 4), u8(c.g + (255 - c.g) * 3 / 4), u8(c.b + (255 - c.b) * 3 / 4), 200});
    }
    if (lands && !previewing_ && con_.find("cg_peeSound")->i) heardAt_ = t, heardOf_ = landed;
    if (t - heardAt_ < 90 && t >= heardAt_) audio_.loop(sound("sound/ambient/loop_water_02"), heardOf_, 1020, 0.55f, SND_OTHER);
}

// A puddle grows where it lands, and dries up later.
void ClientGame::soak(Vec3 at, double t) {
    Trace tr;
    map_.trace(tr, at, at - Vec3{0, 0, 60}, {}, {}, CONTENTS_SOLID);
    if (tr.fraction >= 1 || tr.startsolid || tr.plane.n.z < 0.7f) return;
    Pool* p = nullptr;
    for (auto& q : pools_)
        if (std::fabs(q.at.z - tr.endpos.z) < 6 && length(q.at - tr.endpos) < q.size * 0.7f + 5) { p = &q; break; }
    if (!p) {
        if (pools_.size() >= 24) pools_.erase(pools_.begin());
        pools_.push_back({tr.endpos, tr.plane.n, 3, 0, float(random(360)), t, {}});
        p = &pools_.back();
    }
    p->fed = t;
    p->size = std::min(p->size + 1.6f / p->size, 34.0f);
    if (p->size - p->laid < 0.5f) return;
    p->laid = p->size;
    p->v.clear();
    decals_.lay(p->at, p->n, p->size, p->turn, {}, p->v);
}

void ClientGame::addPools(double t) {
    std::erase_if(pools_, [&](const Pool& p) { return t > p.fed + 25000 || t < p.fed - 500; });
    const Color c = col("cg_peeColor", {255, 222, 64, 255});
    for (auto& p : pools_) {
        if (p.v.empty()) continue;
        PolyVert* o = r_.addTriangles(mPuddle_, int(p.v.size() / 3));
        const float left = std::clamp(float(p.fed + 25000 - t) / 6000, 0.0f, 1.0f);
        for (auto& v : p.v) { *o = v; o++->col = {c.r, c.g, c.b, u8(165 * left)}; }
    }
}

// What of it is seen in a match. Called with everybody in place.
void ClientGame::addPee(double t) {
    addPools(t);
    if (third_ <= 0 && drops_.empty()) return;
    std::vector<CEnt*> others;
    for (auto& e : others_->entities)
        if (e.eType == ET_PLAYER && e.number != pred_.clientNum && !(e.eFlags & i32(EF_NODRAW))) others.push_back(&ents_[size_t(e.number)]);
    const float start = std::clamp(float((t - peeFrom_ - 260) / 350), 0.0f, 1.0f), since = float(t - peeEnd_);
    const float force = peeOn_ ? start : third_ > 0.5f && since < 420 ? (0.55f - since / 900) * (std::sin(since * 0.035f) > -0.2f ? 1.0f : 0.0f) : 0;
    const float up = std::clamp(18 - angleNormalize180(pred_.viewangles.x) * 0.8f, -65.0f, 65.0f);
    const Axis a = anglesToAxis({0, pred_.viewangles.y, 0});
    stream(pred_.origin + a.f * 8.5f + Vec3{0, 0, 2}, anglesToAxis({-up, pred_.viewangles.y + (peeOn_ ? 0 : 5 * std::sin(since * 0.045f)), 0}).f,
        pred_.velocity * 0.8f, force, t, others);
}

// Hands low, hips forward, eyes on the job; at the end a shake.
void ClientGame::peePose(const PlayerModel& m, Vec3& legs, Vec3& torso, Vec3& head, Lerp& up, double t) const {
    const float k = peePose_;
    const Anim& d = m.anims[ANIM_DROP];
    up.frame = up.old = d.reversed ? d.first : d.first + std::max(d.num - 1, 0);
    up.back = 0;
    legs.x -= 9 * k;
    torso.x += 5 * k;
    head.x = head.x * (1 - k) + 24 * k;
    if (const double q = t - peeEnd_; !peeOn_ && q >= 0 && q < kShake) {
        const float s = std::sin(float(q) * 0.045f) * float(1 - q / kShake);
        legs.x += 4 * s;
        torso.y += 5 * s;
    } else
        torso.y += 1.5f * std::sin(float(t) * 0.0021f);
}

// On the settings page: you, and somebody who lost.
void ClientGame::previewPee(const Spot& at, double t) {
    Vec3 f;
    angleVectors({0, at.yaw, 0}, &f, nullptr, nullptr);
    const Vec3 side{-f.y, f.x, 0};
    auto& e = pv_.cur;
    e = {};
    e.eType = ET_PLAYER;
    e.number = e.clientNum = 63;
    e.eFlags = i32(EF_DEAD);
    e.legsAnim = e.torsoAnim = ANIM_DEATH1 + 1;
    pv_.origin = at.stand - side * 44;
    pv_.angles = {0, at.yaw + 60, 0};
    pv_.vel = {};
    clients_[63] = Client{};
    clients_[63].model = "sarge";
    clients_[62] = Client{};
    clients_[62].model = con_.find("model")->value;
    addPlayer(pv_, 63, t, false);
    auto& s = fun_.cur;
    s = {};
    s.eType = ET_PLAYER;
    s.number = s.clientNum = 62;
    s.legsAnim = ANIM_IDLE;
    s.torsoAnim = ANIM_STAND;
    fun_.origin = at.stand + side * 40;
    fun_.angles = {8, vecToAngles(side * -1).y, 0};
    fun_.vel = {};
    peeOn_ = true;
    peePose_ = 1;
    addPlayer(fun_, 62, t, true);
    peePose_ = 0;
    addPools(t);
    stream(fun_.origin - side * 8.5f + Vec3{0, 0, 2}, normalize(side * -1 + Vec3{0, 0, 0.3f}), {}, 1, t, {&pv_});
}
