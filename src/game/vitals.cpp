#include "game/vitals.h"
#include <algorithm>
#include <cmath>

int usefulArmor(int health, int armor) { return std::clamp(armor, 0, std::max(health, 0) * 2); }
int survives(int health, int armor) { return std::max(health, 0) + usefulArmor(health, armor); }

void Vital::step(int v, double t, bool wears) {
    if (last_ < 0 || t < last_ || t > last_ + 2000) {   // a new life, or a jump in a recording
        reset();
        now = v;
        then = float(v);
        last_ = t;
        past_ = {{t, v}};
        return;
    }
    const float dt = float(t - last_);
    last_ = t;
    hit = hit < 0.004f ? 0 : hit * std::exp(-dt / 160);
    if (v != now) {
        if (v < now && wears) {
            for (auto& p : past_) p.v--;
            then -= 1;
        } else if (v < now)
            hit = std::min(hit + float(now - v) / 40, 1.0f);
        past_.push_back({t, v});
        now = v;
    }
    while (past_.size() > 1 && past_[1].t <= t - 1000) past_.pop_front();   // the first one is what it was back then
    const float to = float(past_.front().v);
    then += (to - then) * (1 - std::exp(-dt / 70));
    if (std::fabs(then - to) < 0.4f) then = to;
}
