// Plain beams, hitboxes and hit feedback. Everything in the world is depth-tested, so nothing here shows through walls.
#include "game/cgame.h"

static Color alpha(Color c, float a) { c.a = u8(std::clamp(float(c.a) * a, 0.0f, 255.0f)); return c; }

static Color whiter(Color c, float t) {
    auto f = [&](u8 v) { return u8(float(v) + (255 - float(v)) * t); };
    return {f(c.r), f(c.g), f(c.b), c.a};
}

void ClientGame::softLoop(int mat, const std::vector<Vec3>& p, const std::vector<Vec3>& side, float w, Color c) {
    const size_t n = p.size();
    PolyVert* o = r_.addTriangles(mat, int(n) * 2);
    for (size_t i = 0; i < n; i++) {
        const size_t j = i + 1 == n ? 0 : i + 1;
        const Vec3 a = side[i] * (w * 0.5f), b = side[j] * (w * 0.5f);
        const PolyVert q[4] = {
            {p[i] + a, {0, 0}, c},
            {p[j] + b, {1, 0}, c},
            {p[j] - b, {1, 1}, c},
            {p[i] - a, {0, 1}, c}
        };
        *o++ = q[0];
        *o++ = q[1];
        *o++ = q[2];
        *o++ = q[0];
        *o++ = q[2];
        *o++ = q[3];
    }
}

void ClientGame::softLine(int mat, Vec3 a, Vec3 b, float w, Color c) {
    Vec3 d = b - a;
    const float l = normalizeInPlace(d);
    if (l < 0.01f) return;
    // pieces of a curve overlap a little, so corners stay closed
    if (l < 24) { a -= d * (w * 0.2f); b += d * (w * 0.2f); }
    const Vec3 side = normalize(cross(d, view_.origin - a)) * (w * 0.5f);
    PolyVert v[4] = {{a + side, {0, 0}, c}, {b + side, {1, 0}, c}, {b - side, {1, 1}, c}, {a - side, {0, 1}, c}};
    r_.addPoly(mat, v, 4);
}

void ClientGame::lineBeam(Vec3 a, Vec3 b, float w, Color c) {
    softLine(mBeamGlow_, a, b, w * 2.6f, alpha(c, 0.55f));
    // the solid core keeps it visible on white walls
    softLine(mBeamCore_, a, b, w * 0.55f, whiter(c, 0.35f));
}

// The shape Quake Live tests shots against, read from its own code (0x4c6bd0 in quakelive_steam.exe): an upright
// cylinder, sv_cylinderScale (1.1) times as wide as the 30-unit player box, and a ball of 0.7 times that box on top for
// the head.
static constexpr float kBodyRadius = 15 * 1.1f, kHeadRadius = 15 * 0.7f, kFeet = -24;

// Distance along a ray to a player, or negative for a miss. The flat top and bottom count: somebody shot at from right below
// is hit through the bottom (measured, see docs/ANALYSIS.md).
float ClientGame::rayPlayer(Vec3 s, Vec3 d, float range, Vec3 o, float top) {
    const Vec3 r = s - o;
    float best = range + 1, in = 0, out = range;
    const float a = d.x * d.x + d.y * d.y, b = r.x * d.x + r.y * d.y,
        c = r.x * r.x + r.y * r.y - kBodyRadius * kBodyRadius;
    if (a > 1e-9f) {
        const float q = b * b - a * c, w = q > 0 ? std::sqrt(q) : 0;
        if (q <= 0) out = -1;
        in = std::max(in, (-b - w) / a);
        out = std::min(out, (-b + w) / a);
    } else if (c > 0)
        out = -1;
    if (std::fabs(d.z) > 1e-6f) {
        const float t0 = (kFeet - r.z) / d.z, t1 = (top - r.z) / d.z;
        in = std::max(in, std::min(t0, t1));
        out = std::min(out, std::max(t0, t1));
    } else if (r.z < kFeet || r.z > top)
        out = -1;
    if (in <= out) best = in;
    const Vec3 h = r - Vec3{0, 0, top};
    const float hb = dot(h, d), hc = dot(h, h) - kHeadRadius * kHeadRadius;
    if (hc < 0) return 0;
    if (const float q = hb * hb - hc; q > 0)
        if (const float t = -hb - std::sqrt(q); t >= 0 && t < best && t <= range) best = t;
    return best <= range ? best : -1;
}

void ClientGame::hitbox(Vec3 o, float top, Color c) {
    const float far0 = length(o - view_.origin), w = std::clamp(far0 * 0.0035f, 0.5f, 3.0f);
    Color soft = c;
    soft.a = 70;
    // The outline of that solid as seen from here. Whatever is inside the line is a hit.
    Vec3 to = view_.origin - o;
    const float tilt = std::fabs(to.z) / std::max(length(to), 1.0f);
    to.z = 0;
    const float dist = normalizeInPlace(to);
    if (dist < kBodyRadius + 6) return;
    // drawn just in front of the body, shrunk to match
    const Vec3 side{-to.y, to.x, 0};
    const float k = (dist - kBodyRadius - 2) / dist;
    auto at = [&](float x, float z) {
        const Vec3 p = o + side * x + Vec3{0, 0, z};
        return view_.origin + (p - view_.origin) * k;
    };
    // round edges seen at an angle
    auto rim = [&](float x) {
        return kBodyRadius * tilt * std::sqrt(std::max(1 - x * x / (kBodyRadius * kBodyRadius), 0.0f));
    };
    static std::vector<Vec3> p;
    p.clear();
    p.push_back(at(-kBodyRadius, top));
    const float neck = kHeadRadius * 0.985f;
    for (int i = 1; i <= 5; i++) {
        const float x = -kBodyRadius + (kBodyRadius - neck) * float(i) / 5;
        p.push_back(at(x,
            top + std::min(rim(x), std::sqrt(std::max(kHeadRadius * kHeadRadius - x * x, 0.0f)) + rim(x))));
    }
    const int head = far0 > 450 ? 14 : 24, foot = far0 > 450 ? 10 : 20;
    for (int i = 0; i <= head; i++) {
        const float g = kPi - kPi * float(i) / float(head), x = std::cos(g) * kHeadRadius,
            z = std::sin(g) * kHeadRadius;
        p.push_back(at(x, top + std::max(z, std::fabs(x) <= neck ? rim(x) : 0.0f)));
    }
    for (int i = 5; i >= 0; i--) {
        const float x = kBodyRadius - (kBodyRadius - neck) * float(i) / 5;
        p.push_back(at(x, top + (i ? rim(x) : 0.0f)));
    }
    for (int i = 0; i <= foot; i++) {
        const float x = kBodyRadius * std::cos(kPi * float(i) / float(foot));
        p.push_back(at(x, kFeet - rim(x)));
    }
    static std::vector<Vec3> sides, along;
    const size_t n = p.size();
    sides.resize(n);
    along.resize(n);
    const Vec3 facing = normalize(view_.origin - o);
    for (size_t i = 0; i < n; i++) along[i] = normalize(p[i + 1 == n ? 0 : i + 1] - p[i]);
    // corners are mitred: the band keeps its width around them
    for (size_t i = 0; i < n; i++) {
        const Vec3 a = along[i ? i - 1 : n - 1], b = along[i];
        const float bend = std::max(1 + dot(a, b), 0.6f);
        sides[i] = cross(a + b, facing) * (1 / bend);
    }
    softLoop(mBeamGlow_, p, sides, w * 5, soft);
    softLoop(mBeamCore_, p, sides, w * 1.15f, c);
}

// ---- hits
// ------------------------------------------------------------------------------------------------------------
// The player a straight shot would hit right now, exactly as drawn; -1 for nobody or a teammate.
int ClientGame::shotTarget(Vec3 eye, Vec3 dir, float range) const {
    if (!cur_ || !others_) return -1;
    Trace tr;
    map_.trace(tr, eye, eye + dir * range, {}, {}, MASK_SHOT);
    float best = tr.fraction * range;
    int who = -1;
    for (auto& e : others_->entities)
        if (e.eType == ET_PLAYER && !(e.eFlags & i32(EF_DEAD)) && e.number != pred_.clientNum) {
            const float q = rayPlayer(eye, dir, range, ents_[size_t(e.number)].origin,
                e.solid ? float((e.solid >> 16) & 255) - 32 : 32);
            if (q >= 0 && q < best) { best = q; who = e.number; }
        }
    return who >= 0 && isEnemy(ents_[size_t(who)].cur.clientNum) ? who : -1;
}

void ClientGame::hitFeedback(int dmg, double t, int who) {
    hitDamage_ = dmg;
    hitTime_ = t;
    lit_ = true;
    playHit(dmg);
    if (who >= 0) ents_[size_t(who)].hitAt = t;
}

// One solid colour for as long as shots hit. It ends with the first one that misses, or when no more come: a little after the
// next should have been there. A single shot shows for 120 ms. cg_crosshairHitTime keeps the colour longer than that.
bool ClientGame::crossLit(double t) const {
    const double since = t - hitTime_;
    const int w = std::clamp(pred_.weapon, 0, 15);
    if (since < 0) return false;
    if (!lit_ && w == WP_LIGHTNING) return false;
    return since < (reload_[w] <= 100 ? std::max(reload_[w], 50) + (eyes ? 25 : 35) : 120);
}

// Instant hits: the server rewinds everyone to what this screen showed when the shot was fired, so whether a beam
// touches an enemy here is nearly always its answer too. The sound plays on that frame instead of a round trip later.
// Every guess is checked against the server's own count; if guesses turn out unreliable on a server, sounds go back to
// waiting for it.
void ClientGame::guessHit(double t) {
    const int w = pendingShot_;
    pendingShot_ = 0;
    if (w != WP_LIGHTNING && w != WP_RAILGUN) return;
    const int who = shotTarget(aimEye_, aimDir_, w == WP_LIGHTNING ? 768.0f : 8192.0f);
    if (w == WP_LIGHTNING) guessStreak_ = who >= 0 ? guessStreak_ + 1 : 0;
    if (w == WP_LIGHTNING) aim.shot(who >= 0);
    if (who < 0) {
        if (w == WP_LIGHTNING && instantHits()) missed();
        return;
    }
    const bool play = instantHits();
    guesses_.push_back({t, play});
    if (play) { soundStreak_ = guessStreak_; hitFeedback(w == WP_RAILGUN ? 80 : 6, t, who); }
}

// Feeds the aim report with the picture the player really had: drawn target, drawn view.
void ClientGame::recordAim(double t) {
    const int who = fights.active() ? fights.opponent() : -1;
    if (who < 0 || !others_ || pred_.weapon != WP_LIGHTNING || !(pred_.eFlags & i32(EF_FIRING))) return;
    for (auto& e : others_->entities)
        if (e.eType == ET_PLAYER && e.clientNum == who && !(e.eFlags & i32(EF_DEAD))) {
            aim.sample(t, aimEye_, aimDir_, ents_[size_t(e.number)].origin, pred_.velocity, ents_[size_t(e.number)].vel);
            return;
        }
}

bool ClientGame::hitsAtArrival(const PlayerState& p) const {
    return net.live && input.predict && !(p.pm_flags & PMF_FOLLOW) && p.pm_type == PM_NORMAL;
}

void ClientGame::hitArrival(const Snapshot& s) {
    // runs the moment the update is received, not when the picture reaches it
    const PlayerState& p = s.ps;
    const int d = p.persistant[PERS_HITS] - arrivedHits_;
    const bool same = arrivedClient_ == p.clientNum;
    arrivedHits_ = p.persistant[PERS_HITS];
    arrivedClient_ = p.clientNum;
    bool fired = false;
    for (int i = std::max(arrivedSeq_, p.eventSequence - 2); i < p.eventSequence; i++) fired |= (p.events[i & 1] & 255) == EV_FIRE;
    arrivedSeq_ = p.eventSequence;
    if (same && fired && d <= 0 && hitsAtArrival(p) && !instantHits()) missed();   // the server says so
    while (!guesses_.empty() && (now_ - guesses_.front().at > net.ping + 250 || guesses_.front().at > now_ + 50)) {
        guesses_.pop_front();
        trust_ -= trust_ * 0.05f;
        guessStats.wrong++;
    }
    if (!same || !hitsAtArrival(p)) return;
    if (d < 0) {
        if (d > -10) audio_.playLocal(sound("sound/feedback/hit_teammate"), 1, SND_FEEDBACK);
    } else if (d > 0) {
        bool fresh = false;
        for (int i = 0; i < std::min(d, 8); i++)
            if (guesses_.empty()) {
                fresh = true;
                guessStats.missed++;
            } else {
                guessStats.right++;
                guessStats.lead += now_ - guesses_.front().at;
                fresh |= !guesses_.front().played;
                guesses_.pop_front();
                trust_ += (1 - trust_) * 0.05f;
            }
        // A lightning hit that looked like a miss here: now it would sound and flash a round trip late, in the middle of
        // other shots, as if the gun was not yours.
        if (fresh && !(p.weapon == WP_LIGHTNING && instantHits())) {
            Vec3 eye = p.origin, f;
            eye.z += float(p.viewheight);
            angleVectors(p.viewangles, &f, nullptr, nullptr);
            float best = 90;
            int who = -1;
            for (auto& e : s.entities)
                if (e.eType == ET_PLAYER && !(e.eFlags & i32(EF_DEAD)) && e.number != p.clientNum) {
                    const Vec3 v = e.pos.trBase - eye;
                    if (dot(v, f) > 0)
                        if (const float off = length(cross(v, f)); off < best) { best = off; who = e.number; }
                }
            soundStreak_ = fights.streak + 1;
            hitFeedback((p.persistant[PERS_ATTACKEE_ARMOR] >> 8) & 255, now_, who);
        }
    }
    const bool was = guessing_;
    if (trust_ < 0.5f)
        guessing_ = false;
    else if (trust_ > 0.7f)
        guessing_ = true;
    if (was != guessing_)
        logf(guessing_ ? "hit sounds: instant again"
            : "hit sounds: this server often disagrees with the picture, waiting for its answer");
}

// ---- feedback sounds and volumes ---------------------------------------------------------------------------------
void ClientGame::mixer() {
    static const std::pair<SoundGroup, const char*> g[] = {
        {SND_WEAPONS, "s_weapons"},
        {SND_ENEMY_WEAPONS, "s_enemyWeapons"},
        {SND_STEPS, "s_steps"},
        {SND_VOICES, "s_voices"},
        {SND_ITEMS, "s_items"},
        {SND_AMBIENT, "s_ambient"},
        {SND_ANNOUNCER, "s_announcerVolume"},
        {SND_OTHER, "s_other"}
    };
    for (auto& [k, n] : g) audio_.groups[k] = std::clamp(con_.find(n)->f, 0.0f, 2.0f);
    if (toneTry_ > 0) {   // trying it out in the settings: a second of hits with a few misses
        static const char* shots = "xxxxxxx.xxxxx..xxxxxxx";
        const double age = nsToMs(nowNs()) - toneTry_;
        const int k = int(age / 50);
        if (k >= 22)
            toneTry_ = 0;
        else if (k != toneAt_) {
            toneAt_ = k;
            soundStreak_ = shots[k] == 'x' ? soundStreak_ + 1 : 0;
            if (shots[k] == 'x')
                playHit(6);
            else
                audio_.release();
        }
    }
}

int ClientGame::feedbackSound(const char* var, const char* original) {
    auto stock = [&] {
        const int id = sound(original);
        if (trimmed_.insert(id).second) audio_.trimStart(id);
        return id;
    };
    const std::string& v = con_.find(var)->value;
    if (v.empty()) return stock();
    const std::string key = "extra/" + v;
    if (auto it = extra_.find(key); it != extra_.end()) return it->second >= 0 ? it->second : stock();
    Pcm p;
    int id = -1;
    if (v.starts_with("tone:") ? makeTone(v.substr(5), p) : v.starts_with("file:")
        && decodeAnyFile(soundDir + "/" + v.substr(5), p))
        id = audio_.loadExtra(key, p);
    if (id < 0) logf("cannot use the sound %s, playing the original instead", v.c_str());
    extra_[key] = id;
    return id >= 0 ? id : stock();
}

void ClientGame::playHit(int dmg) {
    const int mode = con_.find("cg_hitBeep")->i;
    if (mode <= 0) return;
    const int k = dmg >= 100 ? 3 : dmg >= 75 ? 2 : dmg >= 50 ? 1 : 0;
    const std::string original = mode == 1 ? "sound/feedback/hit1"
        : strf("sound/feedback/hit%d", mode == 3 ? 3 - k : k);
    float pitch = std::clamp(con_.find("cg_hitTune")->f, 0.25f, 4.0f);
    if (const int p = con_.find("cg_hitPitch")->i; p == 1)
        pitch *= std::clamp(1.25f - float(dmg) * 0.006f, 0.6f, 1.25f);
    else if (p == 2)
        pitch *= 1 + 0.03f * float(std::min(soundStreak_, 25));
    const float volume = std::clamp(con_.find("cg_hitVolume")->f, 0.0f, 3.0f);
    if (const int tone = con_.find("cg_hitTone")->i; tone > 0 && dmg <= 12 && (pred_.weapon == WP_LIGHTNING || previewing_ || toneTry_ > 0)) {
        // The gun fires every 50 ms and a miss cuts the tone at once (see release), so it may last well past the next hit.
        // An opponent's misses are not in a recording: seen through their eyes it lasts just long enough to reach the next
        // hit, which is what the mixer works ahead plus how unevenly hits arrive.
        const int apart = cur_ && nxt_ ? std::clamp(nxt_->serverTime - cur_->serverTime, 4, 25) : 8;
        audio_.hold(520 * pitch, volume, eyes ? 52 + std::min(audio_.blockMs(), 12.0) + apart : 95, tone == 2);
        return;
    }
    // Beeps closer together than the hits. They go on until the next hit should have been there, and a miss ends them.
    const int w = previewing_ || toneTry_ > 0 ? int(WP_LIGHTNING) : std::clamp(pred_.weapon, 0, 15), pause = w == WP_LIGHTNING ? 50 : reload_[w];
    if (const float every = con_.find("cg_hitInterval")->f; every > 0 && every < 50 && dmg <= 20 && pause > 0 && pause <= 100) {
        const int apart = cur_ && nxt_ ? std::clamp(nxt_->serverTime - cur_->serverTime, 4, 25) : 8;
        audio_.beat(feedbackSound("cg_hitSound", original.c_str()), volume, SND_FEEDBACK, pitch, double(std::max(every, 10.0f)),
            pause + (eyes ? 2 + std::min(audio_.blockMs(), 12.0) + apart : 15.0));
        return;
    }
    audio_.playLocal(feedbackSound("cg_hitSound", original.c_str()), volume, SND_FEEDBACK, pitch);
}

void ClientGame::playKill() {
    static const char* s[] = {"feedback/impact1", "feedback/impact2", "feedback/impact3", "feedback/impact4", "feedback/impact5",
        "feedback/impact6", "world/bell_01", "misc/chaching"};
    if (const int k = con_.find("cg_killBeep")->i; k > 0)
        audio_.playLocal(feedbackSound("cg_killSound", (std::string("sound/") + s[k > 8 ? 0 : k - 1]).c_str()),
            std::clamp(con_.find("cg_killVolume")->f, 0.0f, 3.0f), SND_FEEDBACK,
            std::clamp(con_.find("cg_killTune")->f, 0.25f, 4.0f));
}
