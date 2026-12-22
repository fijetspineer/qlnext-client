// What the health and armour bars show besides the number: what changed during the last second, and how hard the last
// hits were. No drawing in here.
#pragma once
#include <deque>

class Vital {
public:
    int now = 0;
    float then = 0;   // what it was a second ago. The part in between is drawn as lost or won
    float hit = 0;   // 0-1, by how much damage it was
    void reset() { *this = {}; }
    // t: game time in ms. wears: this drop is the point a second that goes by itself above 100
    void step(int value, double t, bool wears = false);
private:
    struct At { double t; int v; };
    std::deque<At> past_;
    double last_ = -1;
};

// Raw damage you survive. Armour takes two thirds of a hit, so more than twice your health of it is never used up.
int survives(int health, int armor);
int usefulArmor(int health, int armor);
