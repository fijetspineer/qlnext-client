// Where a player will be a few milliseconds after the newest server update, on the straight line to the next one,
// because that is the line the server uses when it judges a shot. Two things improve on "carry on at the same speed":
// speed that is changing keeps changing for a moment, and somebody whose last step came out short (their commands
// arrived late) catches up in the next.
#pragma once
#include "core/base.h"

inline Vec3 predictAhead(Vec3 at, Vec3 vel, Vec3 atBefore, Vec3 velBefore, float ms, float gap = 25,
    float change = 0.5f, float catchUp = 0.4f) {
    // more than running can do in one update is a push, and those do not go on
    const float T = gap * 0.001f;
    Vec3 dv = vel - velBefore;
    dv.z = 0;
    const float d = std::hypot(dv.x, dv.y);
    if (d > 90) dv = d > 220 ? Vec3{} : dv * (90 / d);
    Vec3 late = (vel + velBefore) * (0.5f * T) - (at - atBefore);
    late.z = 0;
    if (length(late) > 6) late = {};
    const float k = ms * 0.001f / T;
    return at + (vel * T + dv * (change * T) + late * catchUp) * std::min(k, 1.0f) + (vel + dv)
        * (std::max(k - 1, 0.0f) * T);
}
