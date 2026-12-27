#include "game/pmove.h"

void PmoveSettings::parse(const std::string& cs, const std::string& serverinfo) {
    quake3 = infoValue(serverinfo, "version").starts_with("Q3");
    quietSteps = atoi(infoValue(serverinfo, "dmflags").c_str()) & 32;
    auto F = [&](const char* k, float& v) {
        std::string t = infoValue(cs, k);
        if (!t.empty()) v = float(atof(t.c_str()));
    };
    auto I = [&](const char* k, int& v) {
        std::string t = infoValue(cs, k);
        if (!t.empty()) v = atoi(t.c_str());
    };
    auto B = [&](const char* k, bool& v) {
        std::string t = infoValue(cs, k);
        if (!t.empty()) v = atoi(t.c_str()) != 0;
    };
    F("pmove_AirAccel", airAccel);
    F("pmove_AirStepFriction", airStepFriction);
    F("pmove_AirStopAccel", airStopAccel);
    F("pmove_ChainJumpVelocity", chainJumpVelocity);
    F("pmove_CircleStrafeFriction", circleStrafeFriction);
    F("pmove_CrouchSlideFriction", crouchSlideFriction);
    F("pmove_JumpTimeDeltaMin", jumpTimeDeltaMin);
    F("pmove_JumpVelocity", jumpVelocity);
    F("pmove_JumpVelocityMax", jumpVelocityMax);
    F("pmove_JumpVelocityScaleAdd", jumpVelocityScaleAdd);
    F("pmove_JumpVelocityTimeThreshold", jumpThreshold);
    F("pmove_JumpVelocityTimeThresholdOffset", jumpThresholdOffset);
    F("pmove_RampJumpScale", rampJumpScale);
    F("pmove_StepHeight", stepHeight);
    F("pmove_StepJumpVelocity", stepJumpVelocity);
    F("pmove_StrafeAccel", strafeAccel);
    F("pmove_WalkAccel", walkAccel);
    F("pmove_WalkFriction", walkFriction);
    F("pmove_WaterSwimScale", waterSwimScale);
    F("pmove_WaterWadeScale", waterWadeScale);
    F("pmove_WishSpeed", wishSpeed);
    I("pmove_CrouchSlideTime", crouchSlideTime);
    I("pmove_AirSteps", airSteps);
    I("pmove_ChainJump", chainJump);
    I("pmove_WeaponRaiseTime", weaponRaise);
    I("pmove_WeaponDropTime", weaponDrop);
    B("pmove_AutoHop", autoHop);
    B("pmove_BunnyHop", bunnyHop);
    B("pmove_CrouchStepJump", crouchStepJump);
    B("pmove_RampJump", rampJump);
    B("pmove_StepJump", stepJump);
    B("pmove_noPlayerClip", noPlayerClip);
}

Vec3 Pmove::clip(Vec3 v, Vec3 n, float over) {
    float b = dot(v, n);
    b = b < 0 ? b * over : b / over;
    return v - n * b;
}

// The per-player ruleset flag swaps in a different constant set at the start of every step.
void Pmove::selectSettings() {
    s = *base;
    if (ps->pm_flags & PMF_PROMODE) {
        s.airControl = 150;
        s.airAccel = 1.1f;
        s.airStopAccel = 2.5f;
        s.circleStrafeFriction = 5.5f;
        s.strafeAccel = 70;
        s.walkAccel = 15;
        s.chainJump = 3;
        s.wishSpeed = 35;
    } else {
        s.airControl = 0;
        s.airAccel = s.airStopAccel = s.strafeAccel = 1;
        s.walkAccel = 10;
        s.chainJump = 1;
        s.circleStrafeFriction = 6;
        s.wishSpeed = 400;
    }
}

void Pmove::friction() {
    Vec3& v = ps->velocity;
    Vec3 h = v;
    if (walking) h.z = 0;
    float speed = length(h), drop = 0;
    if (speed < 1) { v.x = v.y = 0; return; }
    if (waterLevel <= 1 && walking && !(ground.surfaceFlags & SURF_SLICK) && !(ps->pm_flags & PMF_TIME_KNOCKBACK)) {
        float control = std::max(speed, 100.0f), f = s.walkFriction;
        int d = ps->movementDir;
        if ((ps->pm_flags & PMF_CROUCH_SLIDE) && cmd.upmove < 0 && ps->crouchSlideTime > 0)
            f = s.crouchSlideFriction;
        else if ((ps->pm_flags & PMF_PROMODE) && cmd.forwardmove && cmd.rightmove && (d == 1 || d == 3 || d == 5 || d == 7))
            f = s.circleStrafeFriction;
        drop += ft * control * f;
    }
    if (waterLevel && !ladder) drop += ft * speed * float(waterLevel);
    if (ps->pm_type == PM_SPECTATOR) drop += ft * speed * 5;
    if (ps->pm_type == PM_FREEZE || (ps->pm_flags & 0x2000)) drop *= 0.25f;
    if (ladder) drop += speed * 6 * ft;
    v *= std::max(speed - drop, 0.0f) / speed;
}

void Pmove::accelerate(Vec3 dir, float wish, float accel) {
    Vec3& v = ps->velocity;
    float add = wish - dot(v, dir);
    if (add > 0) { v += dir * std::min(ft * wish * accel, add); return; }
    // Running straight ahead at or above full speed still gains a little per step, fading out at
    // twice the run speed. It is not scaled by time, which is why movement must tick at a fixed rate.
    if (!s.bunnyHop || ps->movementDir != 0) return;
    float speed = std::sqrt(v.x * v.x + v.y * v.y), run = float(ps->speed), k = s.bunnyAccel;
    if (speed > run * 2) return;
    if (speed > run) k *= (run * 2 - speed) / run;
    v += dir * k;
}

float Pmove::cmdScale() const {
    int f = cmd.forwardmove, r = cmd.rightmove, u = cmd.upmove, m = std::max({std::abs(f), std::abs(r), std::abs(u)});
    return m ? float(double(ps->speed) * m / (127.0 * std::sqrt(double(f * f + r * r + u * u)))) : 0;
}

void Pmove::setMovementDir() {
    int f = cmd.forwardmove, r = cmd.rightmove;
    i32& d = ps->movementDir;
    // settle from a pure strafe
    if (!f && !r) {
        if (d == 2)
            d = 1;
        else if (d == 6)
            d = 7;
        return;
    }
    if (r == 0)
        d = f > 0 ? 0 : 4;
    else if (r < 0)
        d = f > 0 ? 1 : f == 0 ? 2 : 3;
    else
        d = f < 0 ? 5 : f == 0 ? 6 : 7;
}

bool Pmove::canJump() const {
    const int dt = cmd.serverTime - ps->jumpTime;
    const u32 fl = u32(ps->pm_flags);
    const bool manual = fl & PMF_NO_AUTOHOP;
    if ((!s.autoHop || manual) && (fl & PMF_RESPAWNED)) return false;
    if (cmd.upmove < 10 || s.jumpTimeDeltaMin > float(dt)) return false;
    return !((!s.autoHop || manual) && (fl & PMF_JUMP_HELD));
}

bool Pmove::canCrouchStepJump() const {
    return (ps->pm_flags & PMF_DUCKED) && !groundPlane && ps->velocity.z >= 0
        && float(cmd.serverTime - ps->jumpTime) >= s.jumpThreshold;
}

void Pmove::setJumpVelocity() {
    float v = s.jumpVelocity, dt = float(cmd.serverTime - ps->jumpTime);
    groundPlane = walking = false;
    ps->pm_flags |= PMF_JUMP_HELD;
    if (dt > 0 && dt < s.jumpThreshold) {
        const float full = stepJumping ? s.stepJumpVelocity : s.chainJumpVelocity;
        if (s.chainJump == 1)
            v = ((s.jumpThreshold - dt) / s.jumpThreshold * s.jumpVelocityScaleAdd + 1) * s.jumpVelocity;
        else if (s.chainJump == 2)
            v = full + s.jumpVelocity;
        else if (s.chainJump == 3) {
            float t = s.jumpThreshold * s.jumpThresholdOffset;
            v = dt < t ? full + s.jumpVelocity : (t - dt) / t * s.chainJumpVelocity + s.chainJumpVelocity
                + s.jumpVelocity;
        }
    }
    ps->groundEntityNum = kEntNone;
    add(EV_JUMP);
    if (s.rampJump && !crouchJumping)
        ps->velocity.z = std::min(std::max(ps->velocity.z * s.rampJumpScale + v, v), s.jumpVelocityMax);
    else
        ps->velocity.z = v;
    if (cmd.forwardmove >= 0)
        ps->pm_flags &= ~PMF_BACKWARDS_JUMP;
    else
        ps->pm_flags |= PMF_BACKWARDS_JUMP;
    ps->jumpTime = cmd.serverTime;
}

bool Pmove::checkJump(bool air) {
    if (!canJump()) {
        if (cmd.upmove >= 10 && (ps->pm_flags & PMF_JUMP_HELD) && (!s.autoHop || (ps->pm_flags & PMF_NO_AUTOHOP)))
            cmd.upmove = 0;
        return false;
    }
    if (air && (ps->pm_flags & PMF_DOUBLE_JUMP)) {
        if (ps->pm_flags & PMF_JUMP_HELD) { cmd.upmove = 0; return false; }
        if (ps->doubleJumped) return false;
    }
    if (ps->pm_flags & PMF_CROUCH_SLIDE) ps->crouchSlideTime = 0;
    setJumpVelocity();
    if (air && (ps->pm_flags & PMF_DOUBLE_JUMP)) ps->doubleJumped = 1;
    return true;
}

bool Pmove::slideMove(bool gravity) {
    Vec3 planes[5];
    int n = 0;
    Vec3 primal = ps->velocity, endVel;
    float left = ft;
    if (gravity) {
        endVel = ps->velocity;
        endVel.z -= float(ps->gravity) * ft;
        ps->velocity.z = (ps->velocity.z + endVel.z) * 0.5f;
        primal.z = endVel.z;
        if (groundPlane) ps->velocity = clip(ps->velocity, ground.plane.n);
    }
    if (groundPlane) planes[n++] = ground.plane.n;
    planes[n++] = normalize(ps->velocity);
    int bump = 0;
    for (; bump < 4; bump++) {
        Trace t;
        doTrace(t, ps->origin, ps->origin + ps->velocity * left);
        if (t.allsolid) { ps->velocity.z = 0; return true; }
        if (t.fraction > 0) ps->origin = t.endpos;
        if (t.fraction == 1) break;
        left -= left * t.fraction;
        if (n >= 5) { ps->velocity = {}; return true; }
        int i = 0;
        for (; i < n; i++) if (dot(t.plane.n, planes[i]) > 0.99f) { ps->velocity += t.plane.n; break; }
        if (i < n) continue;
        planes[n++] = t.plane.n;
        for (i = 0; i < n; i++) {
            if (dot(ps->velocity, planes[i]) >= 0.1f) continue;
            Vec3 cv = clip(ps->velocity, planes[i]), ec = clip(endVel, planes[i]);
            for (int j = 0; j < n; j++) {
                if (j == i || dot(cv, planes[j]) >= 0.1f) continue;
                cv = clip(cv, planes[j]);
                ec = clip(ec, planes[j]);
                if (dot(cv, planes[i]) >= 0) continue;
                Vec3 dir = normalize(cross(planes[i], planes[j]));
                cv = dir * dot(dir, ps->velocity);
                ec = dir * dot(dir, endVel);
                for (int k = 0; k < n; k++)
                    if (k != i && k != j && dot(cv, planes[k]) < 0.1f) { ps->velocity = {}; return true; }
            }
            ps->velocity = cv;
            endVel = ec;
            break;
        }
    }
    if (gravity) ps->velocity = endVel;
    if (ps->pm_time) ps->velocity = primal;   // knockback is never deflected
    return bump != 0;
}

void Pmove::stepSlideMove(bool gravity) {
    const Vec3 startO = ps->origin, startV = ps->velocity;
    if (!slideMove(gravity)) return;
    const Vec3 moved = startO + startV * ft;
    Trace t;
    if (!s.airSteps) {
        doTrace(t, startO, moved);
        Vec3 e = t.endpos;
        doTrace(t, e, e - Vec3{0, 0, s.stepHeight});
        if (startV.z > 0 && (t.fraction == 1 || t.plane.n.z < 0.7f)) return;
    }
    doTrace(t, startO, startO + Vec3{0, 0, s.stepHeight});
    if (t.allsolid) return;
    const float step = t.endpos.z - startO.z;
    ps->origin = t.endpos;
    ps->velocity = startV;
    slideMove(gravity);
    doTrace(t, ps->origin, ps->origin - Vec3{0, 0, step});
    if (!t.allsolid) ps->origin = t.endpos;
    if (t.fraction < 1) {
        float b = dot(ps->velocity, t.plane.n);
        if (b < 0 || std::fabs(b) < 0.001f) ps->velocity = clip(ps->velocity, t.plane.n);
    }
    doTrace(t, startO, ps->origin);
    if (t.fraction >= 1) return;
    const float rise = ps->origin.z - startO.z;
    if (rise > 2) stepUp = rise;
    if (!groundPlane && rise > 0 && startV.z > 0) {
        ps->velocity.x *= 1 - s.airStepFriction;
        ps->velocity.y *= 1 - s.airStepFriction;
    }
    if (!s.stepJump || ps->pm_type != PM_NORMAL || rise <= 0 || waterLevel >= 2
        || !(canJump() || (s.crouchStepJump && canCrouchStepJump())))
        return;
    doTrace(t, {moved.x, moved.y, moved.z + s.stepHeight}, {moved.x, moved.y, moved.z - s.stepHeight});
    if (t.startsolid || t.allsolid || t.plane.n.z < 0.7f || t.fraction == 1) return;
    if (canJump()) {
        stepJumping = true;
        setJumpVelocity();
        stepJumping = false;
    } else if (s.crouchStepJump && canCrouchStepJump()) {
        trace(t, ps->origin, ps->origin - Vec3{0, 0, 64}, mins + Vec3{1, 1, 0}, maxs - Vec3{1, 1, 0}, ps->clientNum,
            mask);
        if (t.fraction == 1) {
            crouchJumping = true;
            setJumpVelocity();
            crouchJumping = false;
        }
    }
}

void Pmove::airControl(Vec3 dir, float speed) {
    if ((ps->movementDir != 0 && ps->movementDir != 4) || speed == 0) return;
    Vec3& v = ps->velocity;
    float z = v.z;
    v.z = 0;
    float sp = normalizeInPlace(v), d = dot(v, dir), k = 32 * s.airControl * d * d * ft;
    if (d > 0) { v = v * sp + dir * k; normalizeInPlace(v); }
    v.x *= sp;
    v.y *= sp;
    v.z = z;
}

void Pmove::airMove() {
    if ((ps->pm_flags & PMF_CROUCH_SLIDE) && cmd.upmove >= 0)
        ps->crouchSlideTime = std::min(ps->crouchSlideTime + msec * 5, s.crouchSlideTime);
    friction();
    setMovementDir();
    fwd.z = right.z = 0;
    fwd = normalize(fwd);
    right = normalize(right);
    Vec3 dir = fwd * float(cmd.forwardmove) + right * float(cmd.rightmove);
    dir.z = 0;
    float scale = cmdScale(), wish = normalizeInPlace(dir) * scale;
    const float wish0 = wish;
    const bool pro = ps->pm_flags & PMF_PROMODE;
    float accel = pro && dot(ps->velocity, dir) < 0 ? s.airStopAccel : s.airAccel;
    if (pro && (ps->movementDir == 2 || ps->movementDir == 6)) {
        wish = std::min(wish, s.wishSpeed);
        accel = s.strafeAccel;
    }
    accelerate(dir, wish, accel);
    if (pro) airControl(dir, wish0);
    if (groundPlane) ps->velocity = clip(ps->velocity, ground.plane.n);
    stepSlideMove(true);
    if (ps->pm_flags & PMF_DOUBLE_JUMP) checkJump(true);
}

void Pmove::walkMove() {
    if (waterLevel > 2 && dot(fwd, ground.plane.n) > 0) { waterMove(); return; }
    if (checkJump(false)) {
        if (waterLevel > 1)
            waterMove();
        else
            airMove();
        return;
    }
    friction();
    setMovementDir();
    fwd.z = right.z = 0;
    fwd = normalize(clip(fwd, ground.plane.n));
    right = normalize(clip(right, ground.plane.n));
    Vec3 dir = fwd * float(cmd.forwardmove) + right * float(cmd.rightmove);
    float scale = cmdScale(), wish = normalizeInPlace(dir) * scale, run = float(ps->speed);
    if (ps->pm_flags & PMF_DUCKED) wish = std::min(wish, run * (ps->pm_flags & PMF_CROUCH_SLIDE ? 0.75f : 0.25f));
    if (waterLevel) {
        float w = 1 - (1 - (waterLevel == 1 ? s.waterWadeScale : s.waterSwimScale)) * (float(waterLevel) / 3);
        wish = std::min(wish, run * w);
    }
    const bool slick = ground.surfaceFlags & SURF_SLICK, knocked = ps->pm_flags & PMF_TIME_KNOCKBACK;
    float accel = slick || knocked ? 1.0f : s.walkAccel;
    if ((ps->pm_flags & PMF_DUCKED) && slick) accel = 1.4f;
    accelerate(dir, wish, accel);
    if (slick || knocked) ps->velocity.z -= float(ps->gravity) * ft;
    if (s.quake3) {
        float v = length(ps->velocity);
        ps->velocity = normalize(clip(ps->velocity, ground.plane.n)) * v;
    } else
        ps->velocity = clip(ps->velocity, ground.plane.n);
    if (ps->velocity.x == 0 && ps->velocity.y == 0) return;
    stepSlideMove(false);
}

void Pmove::waterMove() {
    if (ps->pm_time == 0 && waterLevel == 2) {   // climbing out of water
        Vec3 f = normalize({fwd.x, fwd.y, 0}), p = ps->origin + f * 30;
        p.z += 4;
        if (contents(p) & CONTENTS_SOLID) {
            p.z += 16;
            if (!contents(p)) {
                ps->velocity = fwd * 200;
                ps->velocity.z = 350;
                ps->pm_flags |= PMF_TIME_WATERJUMP;
                ps->pm_time = 2000;
            }
        }
    }
    if (ps->pm_flags & PMF_TIME_WATERJUMP) {
        stepSlideMove(true);
        ps->velocity.z -= float(ps->gravity) * ft;
        if (ps->velocity.z < 0) {
            ps->pm_flags &= ~(PMF_TIME_WATERJUMP | PMF_TIME_LAND | PMF_TIME_KNOCKBACK);
            ps->pm_time = 0;
        }
        return;
    }
    friction();
    float scale = cmdScale();
    Vec3 w = scale ? (fwd * float(cmd.forwardmove) + right * float(cmd.rightmove) + Vec3{0, 0, float(cmd.upmove)})
        * scale : Vec3{0, 0, -60};
    float wish = std::min(normalizeInPlace(w), float(ps->speed) * s.waterSwimScale);
    accelerate(w, wish, 4);
    if (groundPlane && dot(ps->velocity, ground.plane.n) < 0) {
        float v = length(ps->velocity);
        ps->velocity = normalize(clip(ps->velocity, ground.plane.n)) * v;
    }
    slideMove(false);
}

void Pmove::flyMove() {
    friction();
    Vec3 w;
    if (float sc = cmdScale())
        w = (fwd * float(cmd.forwardmove) + right * float(cmd.rightmove) + Vec3{0, 0, float(cmd.upmove)}) * sc;
    float sp = normalizeInPlace(w);
    accelerate(w, sp, 8);
    stepSlideMove(false);
}

void Pmove::ladderMove() {
    friction();
    float sc = cmdScale(), up2 = fwd.z > -0.5f ? 1.0f : -1.0f;
    Vec3 w;
    if (sc) {
        w = Vec3{0, 0, up2 * 0.9f * sc * float(cmd.forwardmove)};
        if (cmd.rightmove) {
            Vec3 r = right;
            r.z = 0;
            w += normalize(clip(r, ground.plane.n)) * (sc * float(cmd.rightmove));
        }
        w.z += float(cmd.upmove) * sc * 0.5f;
    }
    float sp = std::min(normalizeInPlace(w), float(ps->speed) * 0.7f);
    accelerate(w, sp, 10);
    if (cmd.forwardmove == 0 && cmd.upmove == 0) {
        if (ps->velocity.z > 0)
            ps->velocity.z = std::max(ps->velocity.z - float(ps->gravity) * ft, 0.0f);
        else
            ps->velocity.z = std::min(ps->velocity.z + float(ps->gravity) * ft, 0.0f);
    }
    stepSlideMove(false);
}

void Pmove::deadMove() {
    if (!walking) return;
    float f = length(ps->velocity) - 20;
    ps->velocity = f <= 0 ? Vec3{} : normalize(ps->velocity) * f;
}

void Pmove::grappleMove() {
    Vec3 v = ps->grapplePoint - fwd * 16.0f - ps->origin;
    float l = normalizeInPlace(v), k = 800;
    if (l <= 80)
        v = v * (10 * l);
    else
        v = v * k;
    if (waterLevel > 1) v = v * 0.75f;
    ps->velocity = v;
    groundPlane = false;
}

void Pmove::noclipMove() {
    ps->viewheight = 26;
    float sp = length(ps->velocity);
    if (sp < 1)
        ps->velocity = {};
    else
        ps->velocity *= std::max(sp - std::max(sp, 100.0f) * 9 * ft, 0.0f) / sp;
    Vec3 w = fwd * float(cmd.forwardmove) + right * float(cmd.rightmove);
    w.z += float(cmd.upmove);
    float wish = normalizeInPlace(w) * cmdScale();
    accelerate(w, wish, 10);
    ps->origin += ps->velocity * ft;
}

void Pmove::crashLand() {
    float dist = ps->origin.z - prevOrg.z, vel = prevVel.z, acc = -float(ps->gravity), a = acc / 2,
        den = vel * vel - 4 * a * -dist;
    if (den < 0) return;
    float t = (-vel - std::sqrt(den)) / (2 * a), d = vel + t * acc;
    d = d * d * 0.0001f;
    if (waterLevel == 3) return;
    if (waterLevel == 2)
        d *= 0.25f;
    else if (waterLevel == 1)
        d *= 0.5f;
    if (d < 1) return;
    ps->bobCycle = 0;
    if (ps->pm_flags & PMF_DOUBLE_JUMP) ps->doubleJumped = 0;
    add(d > 62 ? int(EV_FALL_FAR) : d > 42 ? int(EV_FALL) : d > 7 ? int(EV_LAND) : stepSound());
}

void Pmove::groundTrace() {
    Trace t;
    doTrace(t, ps->origin, ps->origin - Vec3{0, 0, 0.25f});
    ground = t;
    if (t.allsolid) {
        bool ok = false;
        for (int i = -1; i <= 1 && !ok; i++)
            for (int j = -1; j <= 1 && !ok; j++)
                for (int k = -1; k <= 1 && !ok; k++) {
                    Vec3 p = ps->origin + Vec3{float(i), float(j), float(k)};
                    Trace q;
                    doTrace(q, p, p);
                    ok = !q.allsolid;
                }
        if (!ok) {
            ps->groundEntityNum = kEntNone;
            groundPlane = walking = false;
            return;
        }
        doTrace(t, ps->origin, ps->origin - Vec3{0, 0, 0.25f});
        ground = t;
    }
    if (t.fraction == 1) {
        ps->groundEntityNum = kEntNone;
        groundPlane = walking = false;
        return;
    }
    // kicked off the ground
    if (ps->velocity.z > 0 && dot(ps->velocity, t.plane.n) > 10) {
        ps->groundEntityNum = kEntNone;
        groundPlane = walking = false;
        return;
    }
    if (t.plane.n.z < 0.7f) {
        ps->groundEntityNum = kEntNone;
        groundPlane = true;
        walking = false;
        return;
    }
    groundPlane = walking = true;
    if (ps->pm_flags & PMF_TIME_WATERJUMP) { ps->pm_flags &= ~(PMF_TIME_WATERJUMP | PMF_TIME_LAND); ps->pm_time = 0; }
    if (ps->groundEntityNum == kEntNone) {
        crashLand();
        if (prevVel.z < -200) { ps->pm_flags |= PMF_TIME_LAND; ps->pm_time = 250; }
    }
    ps->groundEntityNum = t.entityNum;
}

void Pmove::setWaterLevel() {
    waterLevel = 0;
    waterType = 0;
    Vec3 p = ps->origin;
    p.z = ps->origin.z - 23;
    u32 c = contents(p);
    waterType = c;
    if (!(c & MASK_WATER)) return;
    waterLevel = 1;
    p.z = ps->origin.z;
    if (!(contents(p) & MASK_WATER)) return;
    waterLevel = 2;
    p.z = ps->origin.z + float(ps->viewheight);
    if (contents(p) & MASK_WATER) waterLevel = 3;
}

void Pmove::checkDuck() {
    mins = {-15, -15, -24};
    maxs = {15, 15, 32};
    if (ps->pm_type == PM_SPECTATOR) {
        mins = {-8, -8, -8};
        maxs = {8, 8, 16};
        ps->pm_flags &= ~PMF_DUCKED;
        ps->viewheight = 26;
        return;
    }
    if (ps->pm_type == PM_DEAD) {
        maxs.z = -8;
        ps->viewheight = -16;
        return;
    }
    if (cmd.upmove < 0)
        ps->pm_flags |= PMF_DUCKED;
    else if (ps->pm_flags & PMF_DUCKED) {
        Trace t;
        doTrace(t, ps->origin, ps->origin);
        if (!t.allsolid) ps->pm_flags &= ~PMF_DUCKED;
    }
    if (ps->pm_flags & PMF_DUCKED) {
        maxs.z = 16;
        ps->viewheight = 12;
    } else
        ps->viewheight = 26;
}

void Pmove::checkLadder() {
    ladder = false;
    if (ps->pm_type == PM_DEAD || ps->pm_time) return;
    Vec3 f = fwd;
    f.z = 0;
    f = normalize(f);
    Trace t;
    doTrace(t, ps->origin, ps->origin + f);
    if (t.fraction < 1 && (t.surfaceFlags & SURF_LADDER)) { ladder = true; ground.plane = t.plane; }
}

void Pmove::dropTimers() {
    if (ps->pm_time) {
        if (msec >= ps->pm_time) {
            ps->pm_flags &= ~(PMF_TIME_WATERJUMP | PMF_TIME_LAND | PMF_TIME_KNOCKBACK);
            ps->pm_time = 0;
        } else
            ps->pm_time -= msec;
    }
}

void Pmove::updateAngles() {
    if (ps->pm_type == PM_INTERMISSION || ps->pm_type == PM_SPINTERMISSION
        || (ps->pm_type != PM_SPECTATOR && ps->stats[STAT_HEALTH] <= 0))
        return;
    for (int i = 0; i < 3; i++) {
        i16 t = i16(cmd.angles[i] + ps->delta_angles[i]);
        if (i == 0) {
            if (t > 16000) {
                ps->delta_angles[i] = 16000 - cmd.angles[i];
                t = 16000;
            } else if (t < -16000) { ps->delta_angles[i] = -16000 - cmd.angles[i]; t = -16000; }
        }
        ps->viewangles[i] = shortToAngle(t);
    }
}

// ---- weapon, steps, water: the same rules as the server, so their sounds and the first shot after a change do not
// wait for its answer --------------------------------------------------------------------------------------------
enum { WS_READY, WS_RAISING, WS_DROPPING, WS_FIRING };
enum { TORSO_ATTACK = 7, TORSO_ATTACK2, TORSO_DROP, TORSO_RAISE, TORSO_STAND, TORSO_STAND2 };

void Pmove::weapon() {
    if ((ps->pm_flags & PMF_RESPAWNED) || ps->pm_type != PM_NORMAL) return;
    if (ps->stats[STAT_HEALTH] <= 0) { ps->weapon = 0; return; }
    if (!(cmd.buttons & BUTTON_USE_HOLDABLE))
        ps->pm_flags &= ~PMF_USE_ITEM_HELD;
    else if (!(ps->pm_flags & PMF_USE_ITEM_HELD)) {   // once per press; holding it on does not keep you from firing
        ps->pm_flags |= PMF_USE_ITEM_HELD;
        i32& item = ps->stats[STAT_HOLDABLE_ITEM];
        const int kind = item == 27 ? 1 : item == 28 ? 2 : item >= 37 && item <= 39 ? item - 34 : item == 34 ? 6 : 0;
        if (kind == 6 || (kind == 2 && ps->stats[STAT_HEALTH] >= ps->stats[STAT_MAX_HEALTH] + 25)) return;
        add(EV_USE_ITEM + kind);
        item = 0;
        return;
    }
    if (ps->weaponTime > 0) ps->weaponTime -= msec;
    i32& spin = ps->stats[8];   // how fast the chaingun's barrels turn, 0 to 1000
    const auto owned = [&](int w) { return w > 0 && w < 16 && (ps->stats[STAT_WEAPONS] & (1 << w)); };
    if ((ps->weaponTime <= 0 || ps->weaponstate != WS_FIRING) && ps->weapon != cmd.weapon && owned(cmd.weapon)
        && ps->weaponstate != WS_DROPPING) {
        add(EV_CHANGE_WEAPON);
        ps->weaponstate = WS_DROPPING;
        ps->weaponTime += s.weaponDrop;
        torso(TORSO_DROP);
    }
    if (ps->weaponTime > 0) return;
    if (ps->weaponstate == WS_DROPPING) {
        ps->weapon = owned(cmd.weapon) ? cmd.weapon : 0;
        ps->weaponstate = WS_RAISING;
        ps->weaponTime += s.weaponRaise;
        spin = 0;
        torso(TORSO_RAISE);
        return;
    }
    if (ps->weaponstate == WS_RAISING) {
        ps->weaponstate = WS_READY;
        torso(ps->weapon == 1 ? TORSO_STAND2 : TORSO_STAND);
        return;
    }
    if (ps->weapon >= 15) return;   // no server of the game sends more than that, but the field has room for it
    const bool pressed = (cmd.buttons & BUTTON_ATTACK) && !(ps->pm_flags & PMF_NO_ATTACK);
    if (!pressed) spin = std::clamp(spin - msec, 0, 1000);
    if (pressed && (ps->pm_flags & 0x8000)) {
        ps->pm_flags &= ~0x8000;
        ps->eFlags &= ~0x100;
        ps->weaponTime = 0;
        ps->weaponstate = WS_READY;
        return;
    }
    if (!pressed || ps->weapon <= 1) {   // only the server knows whether the gauntlet touches somebody
        ps->weaponTime = 0;
        ps->weaponstate = WS_READY;
        return;
    }
    torso(TORSO_ATTACK);
    ps->weaponstate = WS_FIRING;
    i32& ammo = ps->ammo[ps->weapon];
    if (!ammo) {
        add(EV_NO_AMMO);
        ps->weaponTime += 500;
        return;
    }
    if (ammo > 0) ammo--;
    add(EV_FIRE);
    int pause = s.reload[ps->weapon];
    if (ps->weapon == 13) {
        if (spin < 1000) pause *= 2;
        spin = std::clamp(spin + pause, 0, 1000);
    }
    ps->weaponTime += ps->powerups[6] ? int(pause * 0.76923) : ps->stats[STAT_RUNE] == 1 ? int(pause / 1.25) : pause;   // haste, scout
}

int Pmove::stepSound() const {
    const auto f = ground.surfaceFlags;
    return f & SURF_NOSTEPS ? 0 : f & SURF_METALSTEPS ? EV_STEP_METAL : f & SURF_SNOWSTEPS ? EV_STEP_SNOW
        : f & SURF_WOODSTEPS ? EV_STEP_WOOD : EV_STEP;
}

void Pmove::footsteps() {
    if (ps->pm_type != PM_NORMAL || ps->groundEntityNum == kEntNone) return;
    if (!cmd.forwardmove && !cmd.rightmove) {
        if (std::hypot(ps->velocity.x, ps->velocity.y) < 5) ps->bobCycle = 0;
        return;
    }
    const bool duck = ps->pm_flags & PMF_DUCKED, walk = cmd.buttons & BUTTON_WALKING;
    const int old = ps->bobCycle;
    ps->bobCycle = int(float(old) + (duck ? 0.5f : walk ? 0.3f : 0.4f) * float(msec)) & 255;
    if (!(((old + 64) ^ (ps->bobCycle + 64)) & 128)) return;
    if (waterLevel == 0) {
        if (!duck && !walk && !s.quietSteps) add(stepSound());
    } else if (waterLevel == 1)
        add(EV_SPLASH);
    else if (waterLevel == 2)
        add(EV_SWIM);
}

void Pmove::waterEvents(int before) {
    if (!before && waterLevel) add(EV_WATER_IN);
    if (before && !waterLevel) add(EV_WATER_OUT);
    if (before != 3 && waterLevel == 3) add(EV_WATER_UNDER);
    if (before == 3 && waterLevel != 3) add(EV_WATER_CLEAR);
}

void Pmove::single() {
    selectSettings();
    waterLevel = 0;
    waterType = 0;
    u32 keep = mask;
    if (ps->stats[STAT_HEALTH] <= 0 || base->noPlayerClip) mask &= ~u32(CONTENTS_BODY);
    if (ps->stats[STAT_HEALTH] > 0 && !(cmd.buttons & (BUTTON_ATTACK | BUTTON_USE_HOLDABLE)))
        ps->pm_flags &= ~PMF_RESPAWNED;
    if (cmd.buttons & BUTTON_TALK) { cmd.buttons = BUTTON_TALK; cmd.forwardmove = cmd.rightmove = cmd.upmove = 0; }
    walking = groundPlane = ladder = false;
    ground = Trace{};
    msec = std::clamp(cmd.serverTime - ps->commandTime, 1, 200);
    ps->commandTime = cmd.serverTime;
    ft = float(msec) * 0.001f;
    prevOrg = ps->origin;
    prevVel = ps->velocity;
    if (ps->pm_flags & 0x100) { mask = keep; return; }
    updateAngles();
    angleVectors(ps->viewangles, &fwd, &right, &up);
    ps->forwardmove = cmd.forwardmove;
    ps->rightmove = cmd.rightmove;
    ps->upmove = cmd.upmove;
    if (cmd.upmove < 10) ps->pm_flags &= ~PMF_JUMP_HELD;
    if (cmd.forwardmove < 0)
        ps->pm_flags |= PMF_BACKWARDS_RUN;
    else if (cmd.forwardmove > 0 || cmd.rightmove)
        ps->pm_flags &= ~PMF_BACKWARDS_RUN;
    if (ps->pm_type >= PM_DEAD) cmd.forwardmove = cmd.rightmove = cmd.upmove = 0;
    if (ps->pm_type == PM_SPECTATOR) {
        checkDuck();
        flyMove();
        dropTimers();
        mask = keep;
        return;
    }
    if (ps->pm_type == PM_NOCLIP) {
        noclipMove();
        dropTimers();
        mask = keep;
        return;
    }
    if (ps->pm_type >= PM_INTERMISSION) { mask = keep; return; }
    setWaterLevel();
    const int before = waterLevel;
    checkDuck();
    groundTrace();
    if (ps->pm_type == PM_DEAD) deadMove();
    dropTimers();
    checkLadder();
    if (ps->pm_flags & PMF_GRAPPLE_PULL) {
        grappleMove();
        airMove();
    } else if (ps->pm_flags & PMF_TIME_WATERJUMP)
        waterMove();
    else if (waterLevel > 1)
        waterMove();
    else if (ladder)
        ladderMove();
    else if (walking)
        walkMove();
    else
        airMove();
    groundTrace();
    setWaterLevel();
    weapon();
    footsteps();
    waterEvents(before);
    mask = keep;
    if (s.quake3) for (int i = 0; i < 3; i++) ps->velocity[i] = std::nearbyint(ps->velocity[i]);
}

void Pmove::run() {
    const int final = cmd.serverTime;
    if (final < ps->commandTime) return;
    if (final > ps->commandTime + 1000) ps->commandTime = final - 1000;
    const i8 up0 = cmd.upmove;
    while (ps->commandTime != final) {
        cmd.serverTime = ps->commandTime + std::min(final - ps->commandTime, 66);
        single();
        if (ps->pm_flags & PMF_JUMP_HELD) cmd.upmove = 20;
    }
    cmd.serverTime = final;
    cmd.upmove = up0;
}
