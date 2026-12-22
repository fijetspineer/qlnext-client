// Aim report: compares where the beam pointed with where the target was drawn, and says in plain words what went wrong.
// It is worked out after a fight, never shown during one.
#pragma once
#include "core/base.h"

// where the beam passed the target: units to the right of and above its middle
struct AimShot { float x = 0, z = 0; bool hit = false; };
// behind: units, negative means ahead of the strafe; react: ms to follow a reversal
struct AimReport {
    bool ok = false;
    float behind = 0, high = 0, off = 0;
    int react = 0, turns = 0;
    std::vector<AimShot> shots;
};

class AimRecorder {
public:
    void reset() {
        s_.clear();
        shots_.clear();
        segment_ = 0;
    }

    void sample(double t, Vec3 eye, Vec3 dir, Vec3 target);
    void shot(bool hit);
    AimReport report() const;
private:
    struct S {
        double t;
        float x, z, dist;
        double bearing, aim;
        int segment;
    };
    std::vector<S> s_;
    std::vector<AimShot> shots_;
    int segment_ = 0;
};
std::vector<std::string> aimAdvice(float behind, float high, int react);
