// What the map and the players carry besides themselves: holes and burns on walls, shadows, signs over heads, flags and the
// smoke behind somebody with haste. Sizes, places and times are the original's (cgamex86.dll).
#include "game/cgame.h"

EntityState ClientGame::asEntity(const PlayerState& p) {
    EntityState e{};
    e.number = e.clientNum = p.clientNum;
    e.eType = ET_PLAYER;
    e.weapon = p.weapon;
    e.eFlags = p.eFlags;
    if (p.stats[STAT_HEALTH] <= 0) e.eFlags |= i32(EF_DEAD);
    e.groundEntityNum = p.groundEntityNum;
    e.pos.trBase = p.origin;
    e.pos.trDelta = p.velocity;
    e.apos.trBase = p.viewangles;
    e.angles2.y = float(p.movementDir);
    e.legsAnim = p.legsAnim;
    e.torsoAnim = p.torsoAnim;
    e.generic1 = p.generic1;
    for (int i = 0; i < 16; i++) if (p.powerups[i]) e.powerups |= 1 << i;
    return e;
}

int ClientGame::lastAttacker() const {
    const int a = pred_.persistant[PERS_ATTACKER];
    return haveState_ && a >= 0 && a < 64 && a != pred_.clientNum && clients_[size_t(a)].valid ? a : -1;
}

std::string ClientGame::toggleMute(int c) {
    if (c < 0 || c > 63 || !clients_[size_t(c)].valid) return "there is no player with that number";
    const std::string n = stripColors(clients_[size_t(c)].name);
    if (muted_.erase(chatKey(c))) return n + " can be read again";
    muted_.insert(chatKey(c));
    return "you no longer see what " + n + " writes";
}

// ---- walls and floors ------------------------------------------------------------------------------------------------
// The lightning gun leaves nothing: it would paint the wall black behind whoever you are tracking.
void ClientGame::leaveMark(int w, Vec3 p, Vec3 n, double t, Color tint) {
    if (previewing_ || !con_.find("cg_marks")->i) return;
    enum { BULLET, BURN, PLASMA, HOLE };
    int m = BULLET;
    float size = 8;
    switch (w) {
    case WP_SHOTGUN: size = 4; break;
    case WP_MACHINEGUN:
    case WP_HMG:
    case WP_CHAINGUN: break;
    case WP_ROCKET:
    case WP_GRENADE:
    case WP_PROX: m = BURN; size = 64; break;
    case WP_BFG: m = BURN; size = 32; break;
    case WP_RAILGUN: m = PLASMA; size = 24; break;
    case WP_PLASMA: m = PLASMA; size = 16; break;
    case WP_NAILGUN: m = HOLE; size = 12; break;
    default: return;
    }
    Mark k{mMarks_[m], t, t + std::clamp(con_.find("cg_impactMarkTime")->f, 100.0f, 120000.0f), m == PLASMA, {}};
    decals_.lay(p, n, size, float(random(360)), tint, k.v);
    if (k.v.empty() || k.v.size() > 600) return;
    if (marks_.size() >= 256) marks_.pop_front();
    marks_.push_back(std::move(k));
}

void ClientGame::addMarks(double t) {
    std::erase_if(marks_, [&](const Mark& m) { return t >= m.end || t < m.start - 500; });
    if (marks_.empty()) return;
    for (int mat : mMarks_)   // one kind after the other, so each is a single draw
        for (auto& m : marks_) {
            if (m.mat != mat) continue;
            const Vec3 d = m.v[0].pos - view_.origin;
            if (dot(d, view_.axis.f) < -130) continue;
            PolyVert* o = r_.addTriangles(mat, int(m.v.size() / 3));
            std::copy(m.v.begin(), m.v.end(), o);
            if (const double left = m.end - t; left < 1000) {
                const float k = float(left / 1000);
                for (size_t i = 0; i < m.v.size(); i++) {
                    Color& c = o[i].col;
                    if (m.clear) c.a = u8(float(c.a) * k);
                    else c = {u8(float(c.r) * k), u8(float(c.g) * k), u8(float(c.b) * k), c.a};
                }
            }
        }
}

// Cut out of the floor every 8 ms and moved along in between: at a thousand frames a second nobody sees the difference.
// Everybody has a turn of their own, so it never all lands in one frame.
void ClientGame::addShadow(CEnt& c, Vec3 at, float yaw, double t) {
    if (!con_.find("cg_shadows")->i || dot(at - view_.origin, view_.axis.f) < -60) return;
    Vec3 on = at - c.shadeAt;
    on.z = 0;
    if (const i64 turn = i64((t + double(c.cur.number % 16) * 0.5) / 8); turn != c.shadeTurn || length(on) > 8) {
        on = {};
        c.shadeAt = at;
        c.shadeTurn = turn;
        c.shade.clear();
        Trace tr;
        map_.trace(tr, at, at - Vec3{0, 0, 128}, {-15, -15, 0}, {15, 15, 2}, MASK_PLAYERSOLID);
        const u8 dark = u8(255 * (1 - tr.fraction));
        if (dark && !tr.startsolid) decals_.lay(tr.endpos, tr.plane.n, 24, yaw, {dark, dark, dark, 255}, c.shade);
    }
    if (c.shade.empty()) return;
    PolyVert* o = r_.addTriangles(matShadow_, int(c.shade.size() / 3));
    for (auto& v : c.shade) { *o = v; o++->pos += on; }
}

// ---- on players -------------------------------------------------------------------------------------------------------
void ClientGame::addSign(const EntityState& e, Vec3 at) {
    if (e.powerups & PW_INVIS) return;
    static constexpr struct { u32 flag; bool alive; } what[8] = {{0x2000, false}, {0x1000, true}, {0x8000, false}, {8, false},
        {0x40, false}, {0x10000, false}, {0x20000, false}, {0x800, false}};
    for (int i = 0; i < 8; i++)
        if ((u32(e.eFlags) & what[i].flag) && !(what[i].alive && (e.eFlags & i32(EF_DEAD)))) {
            sprite(mSigns_[i], at + Vec3{0, 0, 48}, 10, {});
            return;
        }
}

void ClientGame::addCarried(CEnt& c, double t) {
    const EntityState& e = c.cur;
    if ((e.powerups & PW_HASTE) && !(e.powerups & PW_INVIS)) {
        const int legs = c.legs.anim & 127;
        if (c.puffAt > t + 200) c.puffAt = 0;   // a jump in a recording
        if (t >= c.puffAt && (legs == 15 || legs == 16)) {   // running, forwards or back
            c.puffAt = std::max(c.puffAt + 100, t);
            puff(matPuff_, c.origin - Vec3{0, 0, 16}, {}, 500, 8, 16, {255, 255, 255, 255}, {255, 255, 255, 0});
        }
    }
    if (!(e.powerups & PW_FLAGS)) return;
    const int kind = e.powerups & PW_REDFLAG ? 0 : e.powerups & PW_BLUEFLAG ? 1 : 2;
    static constexpr Vec3 light[3] = {{1, 0.2f, 0.2f}, {0.2f, 0.2f, 1}, {1, 1, 1}};
    RefEntity r;
    r.model = mFlags_[kind];
    r.origin = c.origin - anglesToAxis({0, c.angles.y, 0}).f * 16 + Vec3{0, 0, 16};
    r.axis = anglesToAxis({0, c.angles.y + 90, 0});
    r.lightOrigin = c.origin;
    r.hasLightOrigin = true;
    r.flags = RF_MINLIGHT;
    r_.addEntity(r);
    r_.addLight(c.origin, 210, light[kind]);
}
