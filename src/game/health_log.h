// The health of everybody in a recording. While you play, the server sends 0 for all enemies, but every hit comes with who
// dealt it, how much, and where. So it is counted from the start of each life, and set right wherever the recording does say.
// Only for replays: nothing in a live match uses it.
#pragma once
#include "net/protocol.h"
#include <map>

class HealthLog {
public:
    struct Vital { int time, health, armor; };   // health -1: not known
    void gamestate(const Gamestate& gs);
    void command(const std::string& c);
    void add(const Snapshot& s);
    void finish();   // after the last update
    Vital at(int who, int time) const;
    float healing() const { return heal_; }   // the share of a hit that its owner gets back
private:
    enum Kind : u8 { Real, Hit, Heal, Level, Spawn, Dead, Item };
    struct Step { int time; Kind kind; int a, b; };
    void player(int n, const std::string& info);
    void hit(const Snapshot& s, const EntityState& plum);
    std::vector<Vital> play(const std::vector<Step>& steps, int from, int most, float* off, float* drift) const;
    int begins(size_t n, int one) const;
    std::array<std::vector<Step>, 64> steps_;
    std::array<std::vector<Vital>, 64> out_;
    std::array<int, 64> full_{}, event_{};
    std::array<bool, 64> dead_{}, real_{};
    std::map<int, std::pair<int, int>> seen_;   // events stay in several updates: kind and last time by entity
    PlayerState was_{};
    int time_ = -1, begin_ = 0, start_ = 0, gametype_ = 0, extra_ = 0, armor_ = 0, dealt_ = 0, taken_ = 0;
    std::vector<float> shares_;
    float heal_ = 0;
};
