// Core types, math and logging shared by every module.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <algorithm>
#include <memory>
#include <functional>
#include <span>

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using i8 = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;

constexpr float kPi = 3.14159265358979323846f;
constexpr float deg2rad(float d) { return d * (kPi / 180.0f); }
constexpr float rad2deg(float r) { return r * (180.0f / kPi); }

struct Vec2 { float x = 0, y = 0; };

struct Vec3 {
    float x = 0, y = 0, z = 0;
    constexpr Vec3() = default;
    constexpr Vec3(float a, float b, float c) : x(a), y(b), z(c) {}
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
    constexpr Vec3 operator+(Vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(Vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }

    Vec3& operator+=(Vec3 o) {
        x += o.x;
        y += o.y;
        z += o.z;
        return *this;
    }

    Vec3& operator-=(Vec3 o) {
        x -= o.x;
        y -= o.y;
        z -= o.z;
        return *this;
    }

    Vec3& operator*=(float s) {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }

    constexpr bool operator==(const Vec3& o) const { return x == o.x && y == o.y && z == o.z; }
};
constexpr float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Vec3 v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(Vec3 v) { float l = length(v); return l > 0 ? v * (1.0f / l) : Vec3{}; }

// Normalises in place and returns the original length.
inline float normalizeInPlace(Vec3& v) {
    float l = length(v);
    if (l > 0) v *= 1.0f / l;
    return l;
}

constexpr Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
constexpr float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline Vec3 vmin(Vec3 a, Vec3 b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
inline Vec3 vmax(Vec3 a, Vec3 b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

inline float angleNormalize180(float a) {
    a = std::fmod(a, 360.0f);
    if (a > 180) a -= 360;
    if (a < -180) a += 360;
    return a;
}

inline float lerpAngle(float from, float to, float t) { return from + angleNormalize180(to - from) * t; }

inline Vec3 lerpAngles(Vec3 a, Vec3 b, float t) {
    return {lerpAngle(a.x, b.x, t), lerpAngle(a.y, b.y, t), lerpAngle(a.z, b.z, t)};
}

// Keeps the view within what the server allows, a little inside, so it never has to correct it. `own` is our angle, the
// server adds `delta`. Both wander further with every respawn and wrap around, so only their sum says where you look.
inline float limitPitch(float own, float delta) {
    const float look = std::remainder(own + delta, 360.0f);
    return own + std::clamp(look, -87.88f, 87.88f) - look;
}
inline int angleToShort(float a) { return int(a * 65536.0f / 360.0f) & 65535; }
constexpr float shortToAngle(int s) { return float(s) * (360.0f / 65536.0f); }

struct Axis { Vec3 f{1, 0, 0}, l{0, 1, 0}, u{0, 0, 1}; };   // forward, left, up

inline void angleVectors(Vec3 a, Vec3* fwd, Vec3* right, Vec3* up) {
    float sy = std::sin(deg2rad(a.y)), cy = std::cos(deg2rad(a.y));
    float sp = std::sin(deg2rad(a.x)), cp = std::cos(deg2rad(a.x));
    float sr = std::sin(deg2rad(a.z)), cr = std::cos(deg2rad(a.z));
    if (fwd) *fwd = {cp * cy, cp * sy, -sp};
    if (right) *right = {-sr * sp * cy + cr * sy, -sr * sp * sy - cr * cy, -sr * cp};
    if (up) *up = {cr * sp * cy + sr * sy, cr * sp * sy - sr * cy, cr * cp};
}

inline Axis anglesToAxis(Vec3 a) {
    Axis x;
    Vec3 r;
    angleVectors(a, &x.f, &r, &x.u);
    x.l = -r;
    return x;
}

inline Vec3 vecToAngles(Vec3 v) {
    if (v.x == 0 && v.y == 0) return {v.z > 0 ? -90.0f : 90.0f, 0, 0};
    float yaw = rad2deg(std::atan2(v.y, v.x));
    if (yaw < 0) yaw += 360;
    return {-rad2deg(std::atan2(v.z, std::sqrt(v.x * v.x + v.y * v.y))), yaw, 0};
}

inline Axis mul(const Axis& a, const Axis& b) {   // a expressed in the frame of b
    auto r = [&](Vec3 v) { return b.f * v.x + b.l * v.y + b.u * v.z; };
    return {r(a.f), r(a.l), r(a.u)};
}

inline Vec3 rotate(const Axis& a, Vec3 v) { return a.f * v.x + a.l * v.y + a.u * v.z; }
inline Vec3 unrotate(const Axis& a, Vec3 v) { return {dot(v, a.f), dot(v, a.l), dot(v, a.u)}; }

struct Mat4 { float m[16]; };   // column-major storage, column vectors

inline Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int c = 0; c < 4; c++)
        for (int i = 0; i < 4; i++)
            r.m[c * 4 + i] = a.m[i] * b.m[c * 4] + a.m[4 + i] * b.m[c * 4 + 1] + a.m[8 + i] * b.m[c * 4 + 2]
                + a.m[12 + i] * b.m[c * 4 + 3];
    return r;
}

void logf(const char* fmt, ...) __attribute__((format(gnu_printf, 1, 2)));
std::string strf(const char* fmt, ...) __attribute__((format(gnu_printf, 1, 2)));
extern void (*g_logSink)(const char* line);

std::string lower(std::string_view s);
bool iequals(std::string_view a, std::string_view b);
// Value for a key in a backslash-delimited info string ("\key\value\...").
std::string infoValue(std::string_view info, std::string_view key);
std::string stripColors(std::string_view s);

// Whitespace/comment-aware tokenizer used by shader, skin and entity scripts.
struct Lexer {
    const char *p, *e;
    bool newline = false;
    explicit Lexer(std::string_view s) : p(s.data()), e(s.data() + s.size()) {}
    bool next(std::string& out, bool sameLine = false);

    void skipLine() {
        while (p < e && *p != '\n') p++;
    }

    void skipBlock();   // call after '{' has been consumed
};

// High-resolution clock. The retail engine only has whole milliseconds; this is QPC, in nanoseconds.
i64 nowNs();
inline double nsToMs(i64 ns) { return double(ns) * 1e-6; }
// Waits until a deadline with sub-0.1 ms accuracy: waitable timer first, then a short spin.
void sleepUntilNs(i64 deadline);
