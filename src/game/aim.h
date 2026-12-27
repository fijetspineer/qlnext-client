// Aim report: compares where the beam pointed with where the target was drawn, and says in plain words what went wrong.
// It is worked out after a fight, never shown during one.
#pragma once
#include "core/base.h"

// where the beam passed the target: units to the right of and above its middle
struct AimShot { float x = 0, z = 0; bool hit = false; };
// behind: units, negative means ahead of the strafe. answer: ms until the aim follows what the opponent does, 0 when there was too
// little to tell; your own movement is not in it, you know that beforehand. lift: so many units higher the same shots would have
// hit best, with an accuracy of better instead of now, or 0 when it makes no real difference.
struct AimReport {
    bool ok = false;
    float behind = 0, high = 0, off = 0, now = 0, better = 0;
    int answer = 0, lift = 0;
    std::vector<AimShot> shots;
};

class AimRecorder {
public:
    void reset() {
        s_.clear();
        shots_.clear();
        segment_ = 0;
    }

    void sample(double t, Vec3 eye, Vec3 dir, Vec3 target, Vec3 ownSpeed, Vec3 theirSpeed);
    void shot(bool hit);
    AimReport report() const;
private:
    struct S {
        double t;
        float x, z, dist;
        double bearing, aim;
        float own, theirs;   // how fast the line between both turns because of either one's movement, in degrees a second
        int segment;
    };
    int answerTime() const;
    void height(AimReport& r) const;
    std::vector<S> s_;
    std::vector<AimShot> shots_;
    int segment_ = 0;
};
std::vector<std::string> aimAdvice(const AimReport& r);
