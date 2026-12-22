#include "game/aim.h"

void AimRecorder::sample(double t, Vec3 eye, Vec3 dir, Vec3 target) {
    if (!s_.empty() && t < s_.back().t)
        segment_++;
    else if (!s_.empty() && t - s_.back().t < 3.9)
        return;
    else if (!s_.empty() && t - s_.back().t > 120)
        segment_++;
    const Vec3 to = target + Vec3{0, 0, 4} - eye;
    const float dist = std::hypot(to.x, to.y), flat = std::hypot(dir.x, dir.y);
    if (dist < 24 || flat < 0.05f || s_.size() > 40000) return;
    double b = double(rad2deg(std::atan2(to.y, to.x))), a = double(rad2deg(std::atan2(dir.y, dir.x)));
    if (!s_.empty() && s_.back().segment == segment_) {
        b = s_.back().bearing + double(angleNormalize180(float(b - s_.back().bearing)));
        a = s_.back().aim + double(angleNormalize180(float(a - s_.back().aim)));
    } else
        a = b + double(angleNormalize180(float(a - b)));
    // looking somewhere else
    const float err = deg2rad(float(a - b));
    if (std::fabs(err) > 0.6f) return;
    s_.push_back({t, -std::tan(err) * dist, dir.z / flat * dist - to.z, dist, b, a, segment_});
}

void AimRecorder::shot(bool hit) {
    if (!s_.empty() && shots_.size() < 4000) shots_.push_back({s_.back().x, s_.back().z, hit});
}

AimReport AimRecorder::report() const {
    AimReport r;
    r.shots = shots_;
    const int n = int(s_.size());
    if (n < 120) return r;
    constexpr int W = 4;
    auto rate = [&](int i, double S::*f) {
        const int a = std::max(i - W, 0), b = std::min(i + W, n - 1);
        if (s_[size_t(a)].segment != s_[size_t(b)].segment || s_[size_t(b)].t - s_[size_t(a)].t < 1) return 0.0f;
        return float((s_[size_t(b)].*f - s_[size_t(a)].*f) / (s_[size_t(b)].t - s_[size_t(a)].t) * 1000);
    };
    std::vector<float> w(static_cast<size_t>(n)), a(static_cast<size_t>(n));
    for (int i = 0; i < n; i++) { w[size_t(i)] = rate(i, &S::bearing); a[size_t(i)] = rate(i, &S::aim); }
    // bearing grows to the left, so being right of the target is behind it
    double sum = 0, hi = 0, off = 0;
    int moving = 0;
    for (int i = 0; i < n; i++) {
        auto& q = s_[size_t(i)];
        hi += double(q.z);
        off += double(std::fabs(q.x));
        if (std::fabs(w[size_t(i)]) > 12) { sum += double(w[size_t(i)] > 0 ? q.x : -q.x); moving++; }
    }
    r.high = float(hi / n);
    r.off = float(off / n);
    r.behind = moving > 60 ? float(sum / moving) : 0;
    // A reversal: the target's direction as seen by the player flips and stays flipped. The answer is the aim turning
    // the same way.
    std::vector<int> times;
    for (int i = 1; i < n; i++) {
        const float now = w[size_t(i)], before = w[size_t(i - 1)];
        if (now * before > 0 || now == 0) continue;
        const float sg = now > 0 ? 1.0f : -1.0f;
        float was = 0, will = 0;
        int j = i;
        for (; j >= 0 && s_[size_t(i)].t - s_[size_t(j)].t < 130; j--) was = std::max(was, -sg * w[size_t(j)]);
        for (j = i; j < n && s_[size_t(j)].t - s_[size_t(i)].t < 130; j++) will = std::max(will, sg * w[size_t(j)]);
        // already moving that way: guessed, not reacted
        if (was < 18 || will < 18) continue;
        r.turns++;
        if (sg * a[size_t(i)] > 4) continue;
        for (j = i; j + 2 < n && s_[size_t(j)].t - s_[size_t(i)].t < 700
            && s_[size_t(j)].segment == s_[size_t(i)].segment; j++)
            if (sg * a[size_t(j)] > 6 && sg * a[size_t(j + 2)] > 6) {
                const int ms = int(s_[size_t(j)].t - s_[size_t(i)].t);
                if (ms >= 40) times.push_back(ms);
                break;
            }
        while (i + 1 < n && s_[size_t(i + 1)].t - s_[size_t(i)].t < 40 && w[size_t(i + 1)] * now < 0) i++;
    }
    if (times.size() >= 3) { std::sort(times.begin(), times.end()); r.react = times[times.size() / 2]; }
    r.ok = true;
    return r;
}

std::vector<std::string> aimAdvice(float behind, float high, int react) {
    std::vector<std::string> v;
    if (behind > 4)
        v.push_back(
            strf("You trail %.0f units behind the strafe. Follow each new direction in one firm motion instead of "
            "several small ones.", double(behind)));
    else if (behind < -3)
        v.push_back(strf("You run %.0f units ahead. Wait for the strafe instead of guessing it.", double(-behind)));
    else
        v.push_back("You sit well on the strafe. Keep that motion.");
    if (react > 0)
        v.push_back(react > 230
            ? strf("You follow a reversal after %d ms. Watch the legs: they turn before the body does.", react)
            : strf("You follow a reversal after %d ms, which is quick.", react));
    if (high > 9)
        v.push_back(strf("Your beam runs %.0f units high. Aim at the chest: most of the hitbox is below the head.",
            double(high)));
    else if (high < -9)
        v.push_back(strf("Your beam runs %.0f units low. Aim at the chest, so jumps do not lose you.", double(-high)));
    return v;
}
