// Lightning-gun statistics: splits play into fights and measures each one. It only looks at the player's own
// shots and hits plus what was already drawn on screen, and strafe analysis is shown after a fight, never during it.
#pragma once
#include "core/base.h"
#include <deque>

struct LgFight {
    i64 when = 0;
    std::string opponent, map;
    int shots = 0, hits = 0, dealt = 0, taken = 0, streak = 0;
    float mirror = 0, anti = 0, seconds = 0;
    int won = 0;
    bool aimed = false;
    float behind = 0, high = 0;
    int react = 0;
    std::string demo;
    int at = 0;   // demo and at: the recording it is in and its start time. won: 1 yes, -1 no, 0 nobody died
    float accuracy() const { return shots > 0 ? 100.0f * float(hits) / float(shots) : 0; }
};

class FightTracker {
public:
    std::string path;   // history file; empty keeps results in memory only
    void load();
    void remove(size_t index);
    void clear();
    void restore(std::vector<LgFight> all);   // these rewrite the file
    const std::vector<LgFight>& log() const { return log_; }

    // One server update of the player being watched.
    struct Step {
        int time = 0;
        bool alive = true;
        int shots = 0, hits = 0, damage = 0, taken = 0;
        int target = -1, attacker = -1;
        Vec3 pos, vel, targetPos, targetVel;
        bool targetSeen = false;
    };
    std::function<std::string(int)> nameOf;
    std::string map, demo;
    std::function<void(LgFight&)> extra;   // extra: fills in the aim before a fight is stored
    void step(const Step& s, bool record);
    void death(int victim, int killer, int me);   // before the step of the same update
    void reset();   // new map or a different player being watched

    bool active() const { return opponent_ >= 0; }
    int opponent() const { return opponent_; }
    LgFight now, last;
    int lastEnd = -1000000;
    int totalShots = 0, totalHits = 0, streak = 0;
    std::deque<u8> recent;   // last 40 shots, 1 = hit
private:
    void rewrite();
    void finish(int time, int result, bool record);
    std::vector<LgFight> log_;
    int opponent_ = -1, start_ = 0, touch_ = 0, result_ = 0, spray_ = 0, sprayAt_ = 0, other_ = -1, otherHits_ = 0,
        mirrorN_ = 0, antiN_ = 0, moveN_ = 0;
};
