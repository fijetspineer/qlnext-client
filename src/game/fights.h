// Lightning-gun statistics: splits play into fights and measures each one. It only looks at the player's own
// shots and hits plus what was already drawn on screen, and strafe analysis is shown after a fight, never during it.
#pragma once
#include "core/base.h"
#include <deque>
#include <future>

struct LgFight {
    i64 when = 0;
    std::string opponent, map;
    u64 steam = 0;   // their account; 0 for bots and in fights from before it was kept
    int shots = 0, hits = 0, dealt = 0, taken = 0, streak = 0;
    float mirror = 0, anti = 0, seconds = 0;
    int won = 0;
    bool aimed = false;
    float behind = 0, high = 0;
    int react = 0;   // from older fights: it counted your own turns as well, so it is kept but never shown
    int answer = 0;   // ms until your aim follows what they do, 0 unknown
    // the other side: hits are what reached you, shots a guess from how long they fired
    int theirHits = 0;
    float theirShots = 0;
    // your dodging: turns, their usual distance in ms, how even that is (0 a clock, 1 and more random), and how much of it only
    // answers your opponent
    int turns = 0, strafe = 0;
    float evenness = 0, follow = 0;
    std::string demo;
    int at = 0;   // demo and at: the recording it is in and its start time. won: 1 yes, -1 no, 0 nobody died
    float theirAccuracy() const { return theirShots > 0 ? 100.0f * float(theirHits) / std::max(theirShots, float(theirHits)) : 0; }
    float accuracy() const { return shots > 0 ? 100.0f * float(hits) / float(shots) : 0; }
};

std::vector<std::string> dodgeAdvice(const LgFight& f);   // what the dodging of a fight looked like, in plain words

class FightTracker {
public:
    std::string path;   // history file; empty keeps results in memory only
    void load();
    void saved() { if (saving_.valid()) saving_.get(); }   // waits until the last fight is in the file
    void remove(size_t index);
    void clear();
    void restore(std::vector<LgFight> all);   // these rewrite the file
    const std::vector<LgFight>& log() const { return log_; }

    // One server update of the player being watched.
    struct Step {
        int time = 0;
        bool alive = true;
        int shots = 0, hits = 0, damage = 0, taken = 0;
        int target = -1, attacker = -1, theirHits = 0;
        float theirShots = 0;
        Vec3 pos, vel, targetPos, targetVel;
        bool targetSeen = false;
    };
    std::function<std::string(int)> nameOf;
    std::function<u64(int)> steamOf;
    std::vector<u64> accounts() const;   // whose fight each one is; old ones by name where only one account had it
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
    void meet(int client);
    std::string foeName_;
    u64 foe_ = 0;
    std::future<void> saving_;
    void finish(int time, int result, bool record);
    struct Side { int dir = 0, at = 0; std::vector<int> gaps; } mine_, theirs_;
    int turnsSeen_ = 0, answers_ = 0;
    void dodging();
    std::vector<LgFight> log_;
    int opponent_ = -1, start_ = 0, touch_ = 0, result_ = 0, spray_ = 0, sprayAt_ = 0, other_ = -1, otherHits_ = 0,
        mirrorN_ = 0, antiN_ = 0, moveN_ = 0;
};
