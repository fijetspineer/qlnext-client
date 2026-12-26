// Player movement, matched to the server's behaviour (see docs/ANALYSIS.md for the derivation).
#pragma once
#include "net/protocol.h"
#include "map/bsp.h"
#include <array>

enum PmType { PM_NORMAL, PM_NOCLIP, PM_SPECTATOR, PM_DEAD, PM_FREEZE, PM_INTERMISSION, PM_SPINTERMISSION };
enum PmFlags : u32 {
    PMF_DUCKED = 1, PMF_JUMP_HELD = 2, PMF_NO_ATTACK = 4, PMF_BACKWARDS_JUMP = 8, PMF_BACKWARDS_RUN = 16, PMF_TIME_LAND = 32,
    PMF_TIME_KNOCKBACK = 64, PMF_TIME_WATERJUMP = 128, PMF_RESPAWNED = 512, PMF_USE_ITEM_HELD = 1024,
    PMF_GRAPPLE_PULL = 2048, PMF_FOLLOW = 4096, PMF_PROMODE = 0x10000, PMF_DOUBLE_JUMP = 0x20000,
    PMF_NO_AUTOHOP = 0x40000, PMF_CROUCH_SLIDE = 0x100000
};

// Servers publish these in configstring 681; the defaults are the retail module's.
struct PmoveSettings {
    float airAccel = 1, airStepFriction = 0.03f, airStopAccel = 1, chainJumpVelocity = 110, circleStrafeFriction = 6,
        crouchSlideFriction = 0.5f;
    float jumpTimeDeltaMin = 100, jumpVelocity = 275, jumpVelocityMax = 700, jumpVelocityScaleAdd = 0.4f,
        jumpThreshold = 500, jumpThresholdOffset = 0.6f;
    float rampJumpScale = 1, stepHeight = 22, stepJumpVelocity = 48, strafeAccel = 1, walkAccel = 10, walkFriction = 6,
        waterSwimScale = 0.6f, waterWadeScale = 0.8f, wishSpeed = 400;
    float airControl = 0, bunnyAccel = 0.55f;
    int crouchSlideTime = 2000, airSteps = 1, chainJump = 1, weaponRaise = 200, weaponDrop = 200;
    int reload[16] = {0, 400, 100, 1000, 800, 800, 50, 1500, 100, 300, 100, 1000, 800, 50, 75, 0};   // ms per weapon
    bool autoHop = true, bunnyHop = true, crouchStepJump = true, rampJump = false, stepJump = true,
        noPlayerClip = false;
    // Quake 3 engines speaking protocol 91 round velocity after every step and keep speed on slopes
    bool quake3 = false;
    bool quietSteps = false;   // nobody hears footsteps on this server
    void parse(const std::string& cs, const std::string& serverinfo);
};

// Things a player does that everybody hears. Numbers as on the wire.
enum PlayerEvent {
    EV_STEP = 1, EV_STEP_METAL, EV_SPLASH, EV_SWIM = 5, EV_LAND, EV_FALL, EV_FALL_FAR, EV_JUMP_PAD, EV_JUMP,
    EV_WATER_IN, EV_WATER_OUT, EV_WATER_UNDER, EV_WATER_CLEAR, EV_NO_AMMO = 17, EV_CHANGE_WEAPON, EV_FIRE = 20, EV_USE_ITEM,
    EV_STEP_SNOW = 81, EV_STEP_WOOD
};

// true for events the client works out itself, so they need not wait for the server
inline bool ownEvent(int e) {
    return (e >= EV_STEP && e <= EV_WATER_CLEAR) || e == EV_NO_AMMO || e == EV_CHANGE_WEAPON
        || (e >= EV_FIRE && e <= EV_USE_ITEM + 6)
        || e == EV_STEP_SNOW || e == EV_STEP_WOOD;
}

using TraceFn = std::function<void(Trace&, Vec3 start, Vec3 end, Vec3 mins, Vec3 maxs, int skipEnt, u32 mask)>;

struct Pmove {
    PlayerState* ps = nullptr;
    Usercmd cmd;
    const PmoveSettings* base = nullptr;
    TraceFn trace;
    std::function<u32(Vec3)> contents;
    u32 mask = MASK_PLAYERSOLID;
    // results
    Vec3 mins{-15, -15, -24}, maxs{15, 15, 32};
    int waterLevel = 0;
    u32 waterType = 0;
    float stepUp = 0;
    std::array<u8, 8> events{};   // what happened during run(), oldest first
    int numEvents = 0;

    void add(int e) {
        if (e && numEvents < int(events.size())) events[size_t(numEvents++)] = u8(e);
    }

    void run();   // advances ps to cmd.serverTime, exactly as the server does
private:
    PmoveSettings s;
    float ft = 0;
    int msec = 0;
    Vec3 fwd, right, up, prevVel, prevOrg;
    bool walking = false, groundPlane = false, ladder = false, stepJumping = false, crouchJumping = false;
    Trace ground;
    void single();
    void selectSettings();
    void friction();
    void accelerate(Vec3 dir, float speed, float accel);
    float cmdScale() const;
    void setMovementDir();
    bool canJump() const;
    bool canCrouchStepJump() const;
    bool checkJump(bool air);
    void setJumpVelocity();
    void airMove();
    void walkMove();
    void waterMove();
    void flyMove();
    void ladderMove();
    void deadMove();
    void grappleMove();
    void noclipMove();
    void airControl(Vec3 dir, float speed);
    bool slideMove(bool gravity);
    void stepSlideMove(bool gravity);
    void groundTrace();
    void crashLand();
    void setWaterLevel();
    void checkDuck();
    void checkLadder();
    void dropTimers();
    void updateAngles();
    void weapon();
    void footsteps();
    void waterEvents(int before);
    int stepSound() const;
    void torso(int anim) { ps->torsoAnim = ((ps->torsoAnim & 128) ^ 128) | anim; }
    static Vec3 clip(Vec3 v, Vec3 n, float over = 1.001f);
    void doTrace(Trace& t, Vec3 a, Vec3 b) { trace(t, a, b, mins, maxs, ps->clientNum, mask); }
};
