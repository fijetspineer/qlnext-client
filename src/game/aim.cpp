#include "game/aim.h"

void AimRecorder::sample(double t, Vec3 eye, Vec3 dir, Vec3 target, Vec3 ownSpeed, Vec3 theirSpeed) {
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
    const Vec3 left{-to.y / dist, to.x / dist, 0};
    s_.push_back({t, -std::tan(err) * dist, dir.z / flat * dist - to.z, dist, b, a, -rad2deg(dot(ownSpeed, left) / dist),
        rad2deg(dot(theirSpeed, left) / dist), segment_});
}

void AimRecorder::shot(bool hit) {
    if (!s_.empty() && shots_.size() < 4000) shots_.push_back({s_.back().x, s_.back().z, hit});
}

// How late the hand answers the opponent. The line between both turns because of either one's movement, and only the opponent's
// comes as a surprise. So the turning of the aim is taken as a mix of the two parts, each with a delay of its own, and the pair of
// delays that explains it best is looked for. Counting single turns does not work: most of them fall into one of your own.
int AimRecorder::answerTime() const {
    constexpr int kStep = 8, kOwn0 = -3, kOwn1 = 15, kLate = 37, kPairs = kOwn1 - kOwn0 + kLate + 1;   // in steps of 8 ms
    std::array<double, kOwn1 - kOwn0 + 1> own{};
    std::array<double, kLate + 1> late{};
    std::array<double, kPairs> both{};   // own against theirs, by how far they are apart
    double ownOwn = 0, lateLate = 0, all = 0;
    int used = 0, turns = 0;
    std::vector<float> o, h, v, a;
    for (size_t i = 0, e; i < s_.size(); i = e) {
        for (e = i + 1; e < s_.size() && s_[e].segment == s_[i].segment;) e++;
        o.clear();
        h.clear();
        a.clear();
        for (double t = s_[i].t; i + 1 < e; t += kStep) {   // evenly spaced
            while (i + 1 < e && s_[i + 1].t < t) i++;
            if (i + 1 >= e) break;
            const S &x = s_[i], &y = s_[i + 1];
            const float k = float((t - x.t) / std::max(y.t - x.t, 0.01));
            o.push_back(lerp(x.own, y.own, k));
            h.push_back(lerp(x.theirs, y.theirs, k));
            a.push_back(float(x.aim - s_[e - 1].aim + (y.aim - x.aim) * double(k)));
        }
        const int n = int(o.size());
        if (n < kLate + 20) continue;
        v.assign(size_t(n), 0);
        for (int j = 2; j + 2 < n; j++) v[size_t(j)] = (a[size_t(j + 2)] - a[size_t(j - 2)]) / (4 * kStep) * 1000;
        int way = 0;
        for (int j = kLate; j + 4 < n; j++) {
            const double z = double(v[size_t(j)]), x = double(o[size_t(j)]), y = double(h[size_t(j)]);
            for (int d = kOwn0; d <= kOwn1; d++) own[size_t(d - kOwn0)] += double(o[size_t(j - d)]) * z;
            for (int d = 0; d <= kLate; d++) late[size_t(d)] += double(h[size_t(j - d)]) * z;
            for (int d = 0; d < kPairs; d++)
                if (const int at = j + d + kOwn0 - kLate; at >= 0 && at < n) both[size_t(d)] += x * double(h[size_t(at)]);
            ownOwn += x * x;
            lateLate += y * y;
            all += z * z;
            used++;
            if (const int w = y > 20 ? 1 : y < -20 ? -1 : 0; w && w != way) { turns += way != 0; way = w; }
        }
    }
    if (used < 600 || turns < 8 || all <= 0) return 0;   // five seconds of beam, and an opponent who turned
    const bool still = ownOwn < lateLate * 0.02;   // you hardly moved: there is only one part
    if (still) ownOwn += lateLate;
    double best = 0.15;   // explaining less than that is no answer
    int at = 0;
    for (int d = kOwn0; d <= kOwn1; d++)
        for (int q = 1; q < kLate; q++) {
            const double b = both[size_t(d - q - kOwn0 + kLate)], det = ownOwn * lateLate - b * b;
            if (det <= 0) continue;
            const double p = own[size_t(d - kOwn0)], r = late[size_t(q)], g1 = (p * lateLate - r * b) / det, g2 = (r * ownOwn - p * b) / det,
                e = (g1 * p + g2 * r) / all;
            if ((g1 > 0 || still) && g2 > 0.4 && g2 < 2.5 && e > best) { best = e; at = q * kStep; }
        }
    return at;
}

// Whether aiming higher or lower would have helped: every shot moved by the same amount against the shape the server tests. The
// middle is 4 units above a player's origin, the body reaches 28 units up and down from there, and the head sits on top.
void AimRecorder::height(AimReport& r) const {
    auto hits = [&](float up) {
        int n = 0;
        for (auto& s : shots_) {
            const float z = s.z + up, top = z - 28;
            n += (std::fabs(s.x) <= 16.5f && std::fabs(z) <= 28) || s.x * s.x + top * top <= 10.5f * 10.5f;
        }
        return n;
    };
    const int all = int(shots_.size()), now = hits(0);
    if (all < 60) return;
    int best = now, lift = 0;
    for (int up = 2; up <= 24; up += 2)
        for (int q : {up, -up}) if (const int n = hits(float(q)); n > best) { best = n; lift = q; }
    if ((best - now) * 100 < all * 3) return;   // three in a hundred, or it is not worth a sentence
    r.lift = lift;
    r.now = 100.0f * float(now) / float(all);
    r.better = 100.0f * float(best) / float(all);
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
    // bearing grows to the left, so being right of the target is behind it
    double sum = 0, hi = 0, off = 0;
    int moving = 0;
    for (int i = 0; i < n; i++) {
        auto& q = s_[size_t(i)];
        hi += double(q.z);
        off += double(std::fabs(q.x));
        if (const float w = rate(i, &S::bearing); std::fabs(w) > 12) { sum += double(w > 0 ? q.x : -q.x); moving++; }
    }
    r.high = float(hi / n);
    r.off = float(off / n);
    r.behind = moving > 60 ? float(sum / moving) : 0;
    r.answer = answerTime();
    height(r);
    r.ok = true;
    return r;
}

std::vector<std::string> aimAdvice(const AimReport& r) {
    std::vector<std::string> v;
    if (r.behind > 4)
        v.push_back(
            strf("You trail %.0f units behind the strafe. Follow each new direction in one firm motion instead of "
            "several small ones.", double(r.behind)));
    else if (r.behind < -3)
        v.push_back(strf("You run %.0f units ahead. Wait for the strafe instead of guessing it.", double(-r.behind)));
    else
        v.push_back("You sit well on the strafe. Keep that motion.");
    if (r.answer)
        v.push_back(strf("You follow your opponent's turns after %d ms.%s", r.answer,
            r.answer > 200 ? " Watch the legs: they turn before the body does." : ""));
    if (r.lift)
        v.push_back(strf("Aim %s: the same shots would have hit %.0f%% instead of %.0f%%.", r.lift > 0 ? "higher" : "lower", double(r.better),
            double(r.now)));
    return v;
}
