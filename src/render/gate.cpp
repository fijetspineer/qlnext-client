#include "render/gate.h"
#include <cmath>

namespace {
    // The frame cut across, from its outer edge behind over the front to its inner edge behind: how far in, how far to the front.
    // One narrow band lies deep between two others. That is where its light is.
    struct Cut { float in, out; };
    constexpr Cut kCut[] = {{0, -1}, {0, 0.74f}, {0.045f, 0.90f}, {0.185f, 0.90f}, {0.205f, 0.66f}, {0.255f, 0.66f}, {0.275f, 0.84f}, {0.610f, 0.84f}, {0.640f, 0.48f},
        {0.705f, 0.48f}, {0.735f, 0.82f}, {0.930f, 0.82f}, {1, 0.62f}, {1, -1}};
    constexpr int kLight = 8;   // the band after this point
    constexpr float kFrame = 0.27f, kLevel = 0.225f, kDeep = 0.17f, kWide = 1.09f, kCorner = 0.62f, kInner = 0.27f, kBend = 2.45f;   // of half its height

    struct Way { Vec2 a, b; };   // both edges of the frame at one place along it

    struct Mason {
        GateMesh& m;
        Vec3 at, right, up{0, 0, 1}, front;
        float k;   // half the height

        Vec3 place(Vec2 p, float out) const { return at + right * (p.x * k) + up * (p.y * k) + front * (out * kDeep * k); }

        void quad(std::vector<u32>& to, const GateVert (&v)[4]) {
            const u32 n = u32(m.verts.size());
            for (auto& x : v) m.verts.push_back(x);
            for (u32 i : {0u, 1u, 2u, 2u, 1u, 3u}) to.push_back(n + i);
        }

        // Along a way: long blocks with a narrow joint between them, the light runs through.
        void sweep(const std::vector<Way>& way, std::vector<u32>& body, std::vector<u32>& light, float block, float first) {
            std::vector<float> far{0};
            for (size_t i = 1; i < way.size(); i++) {
                const Vec2 p{(way[i].a.x + way[i].b.x) / 2, (way[i].a.y + way[i].b.y) / 2}, q{(way[i - 1].a.x + way[i - 1].b.x) / 2, (way[i - 1].a.y + way[i - 1].b.y) / 2};
                far.push_back(far.back() + std::hypot(p.x - q.x, p.y - q.y));
            }
            struct Stop { float s, sink; };
            std::vector<Stop> stops;
            for (float f : far) stops.push_back({f, 0});
            for (float s = first; s < far.back() - 0.04f; s += block)
                for (auto [d, k2] : {std::pair{-0.014f, 0.0f}, {-0.007f, 1.0f}, {0.007f, 1.0f}, {0.014f, 0.0f}}) stops.push_back({s + d, k2});
            std::sort(stops.begin(), stops.end(), [](auto& x, auto& y) { return x.s < y.s; });
            auto on = [&](float s) {
                size_t i = 1;
                while (i + 1 < far.size() && far[i] < s) i++;
                const float t = std::clamp((s - far[i - 1]) / std::max(far[i] - far[i - 1], 1e-5f), 0.0f, 1.0f);
                auto mix = [&](Vec2 p, Vec2 q) { return Vec2{lerp(p.x, q.x, t), lerp(p.y, q.y, t)}; };
                return Way{mix(way[i - 1].a, way[i].a), mix(way[i - 1].b, way[i].b)};
            };
            const int n = int(std::size(kCut));
            for (size_t j = 0; j + 1 < stops.size(); j++) {
                if (stops[j + 1].s - stops[j].s < 1e-5f) continue;
                const Way w[2] = {on(stops[j].s), on(stops[j + 1].s)};
                for (int c = 0; c + 1 < n; c++) {
                    const bool shines = c == kLight;
                    GateVert v[4];
                    for (int e = 0; e < 2; e++) {
                        const Vec2 across{w[e].b.x - w[e].a.x, w[e].b.y - w[e].a.y};
                        const float len = std::hypot(across.x, across.y), sink = c >= kLight - 1 && c <= kLight + 1 ? 0.0f : stops[j + size_t(e)].sink;
                        const Vec3 in = right * (across.x / len) + up * (across.y / len);
                        const float da = (kCut[c + 1].in - kCut[c].in) * len, dd = (kCut[c + 1].out - kCut[c].out) * kDeep;
                        const Vec3 nrm = normalize(in * -dd + front * da);
                        for (int q = 0; q < 2; q++) {
                            const Cut& u = kCut[c + q];
                            const float a = 0.5f + (u.in - 0.5f) * (1 - 0.05f * sink), out = u.out > 0 ? u.out - 0.13f * sink : u.out;
                            v[e * 2 + q] = {place({w[e].a.x + across.x * a, w[e].a.y + across.y * a}, out), nrm, {stops[j + size_t(e)].s * k, float(c) + 0.998f * float(q)}};
                        }
                    }
                    quad(shines ? light : body, v);
                }
            }
            for (int e = 0; e < 2; e++) {   // both ends
                const Way& w = e ? way.back() : way.front();
                const Way& o = e ? way[way.size() - 2] : way[1];
                const Vec2 d{w.a.x + w.b.x - o.a.x - o.b.x, w.a.y + w.b.y - o.a.y - o.b.y};
                const Vec3 nrm = normalize(right * d.x + up * d.y);
                auto p = [&](float a, float out) { return place({lerp(w.a.x, w.b.x, a), lerp(w.a.y, w.b.y, a)}, out); };
                for (int c = 1; c + 2 < n; c++) {
                    const GateVert v[4] = {{p(kCut[c].in, kCut[c].out), nrm, {0, 20}}, {p(kCut[c + 1].in, kCut[c + 1].out), nrm, {0, 20.9f}}, {p(kCut[c].in, -1), nrm, {8, 20}}, {p(kCut[c + 1].in, -1), nrm, {8, 20.9f}}};
                    quad(body, v);
                }
            }
        }

        void box(std::vector<u32>& to, Vec3 lo, Vec3 hi, float id) {
            const Vec3 c = (lo + hi) * 0.5f, h = (hi - lo) * 0.5f;
            const Vec3 n[5] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, 1}};
            for (auto& d : n) {
                const Vec3 a = d.z != 0 ? Vec3{1, 0, 0} : Vec3{-d.y, d.x, 0}, b = d.z != 0 ? Vec3{0, 1, 0} : Vec3{0, 0, 1};
                GateVert v[4];
                for (int i = 0; i < 4; i++) {
                    const float s = i & 1 ? 1.0f : -1.0f, t = i & 2 ? 1.0f : -1.0f;
                    const Vec3 q = d + a * s + b * t;
                    v[i] = {c + Vec3{q.x * h.x, q.y * h.y, q.z * h.z}, d, {s * (std::fabs(a.x) * h.x + std::fabs(a.y) * h.y), id}};
                }
                quad(to, v);
            }
        }
    };
}

GateMesh buildGate(Vec3 at, float turn, float half, float floor) {
    GateMesh m;
    const float t = turn * kPi / 180;
    Mason s{m, at, {std::sin(t) * -1.0f, -std::cos(t), 0}, {0, 0, 1}, {-std::cos(t), std::sin(t), 0}, half};
    m.at = at;
    m.front = s.front;
    m.right = s.right;
    m.wide = (kWide - kFrame) * half;
    m.high = (1 - kLevel) * half;
    // the ring, from where its stroke cuts it at the bottom round to where it ends above it
    constexpr float lean = 0.541f, from = -0.10f, gap = 0.105f, x0 = -0.03f, thick = 0.33f;   // the stroke: starts here, leans, and is as wide as that
    auto edge = [&](float y) { return x0 + (from - y) * lean; };
    std::vector<Way> ring;
    auto corner = [&](float sx, float sy, bool back) {   // a quarter round, both edges
        for (int i = 0; i <= 20; i++) {
            const float a = 1.5707963f * float(back ? 20 - i : i) / 20, c = std::pow(std::cos(a), 2 / kBend), d = std::pow(std::sin(a), 2 / kBend);
            const float bx = kWide - kFrame, by = 1 - kLevel;
            ring.push_back({{sx * (kWide - kCorner + kCorner * c), sy * (1 - kCorner + kCorner * d)}, {sx * (bx - kInner + kInner * c), sy * (by - kInner + kInner * d)}});
        }
    };
    ring.push_back({{edge(-1) - gap, -1}, {edge(-1 + kLevel) - gap, -1 + kLevel}});
    corner(-1, -1, true);
    corner(-1, 1, false);
    corner(1, 1, true);
    ring.push_back({{kWide, from + gap * 0.9f}, {kWide - kFrame, from + gap * 0.9f}});
    std::vector<u32> body, light, hole, hall, ground;
    s.sweep(ring, body, light, 0.40f, 0.31f);
    const float low = -1.42f;
    s.sweep({{{edge(from), from}, {edge(from) + thick, from}}, {{edge(low), low}, {edge(low) + thick, low}}}, body, light, 0.40f, 0.36f);
    {   // the opening: everything inside the ring and left of the stroke
        std::vector<Vec2> o;
        for (auto& w : ring) o.push_back(w.b);
        o.push_back({edge(from) + thick * 0.5f, from + gap * 0.9f});
        o.push_back({edge(from), from});
        const Vec2 mid{-0.10f, 0.12f};
        const u32 n = u32(m.verts.size());
        m.verts.push_back({s.place(mid, -0.1f), s.front, {mid.x, 0}});
        for (auto& p : o) m.verts.push_back({s.place(p, -0.1f), s.front, {p.x, 1}});
        for (u32 i = 0; i < u32(o.size()); i++) for (u32 v : {n, n + 1 + i, n + 1 + (i + 1) % u32(o.size())}) hole.push_back(v);
    }
    // columns on both sides, one behind the other
    for (int i = 0; i < 7; i++)
        for (int side : {-1, 1}) {
            const float x = -70 + float(i) * 105, y = at.y + float(side) * (195 + (side < 0 ? 0.0f : 20.0f)), w = 17;
            s.box(hall, {x - w, y - w, floor - 2}, {x + w, y + w, floor + 620}, 40 + float(i));
            s.box(hall, {x - w - 5, y - w - 5, floor - 2}, {x + w + 5, y + w + 5, floor + 9}, 40 + float(i));
        }
    s.box(hall, {at.x + 560, -2400, floor - 2}, {at.x + 600, 2400, floor + 900}, 50);   // and a wall far behind
    {
        const u32 n = u32(m.verts.size());
        for (int i = 0; i < 4; i++) m.verts.push_back({{i & 1 ? 3000.0f : -900.0f, i & 2 ? 3000.0f : -3000.0f, floor}, {0, 0, 1}, {0, 60}});
        for (u32 i : {0u, 1u, 2u, 2u, 1u, 3u}) ground.push_back(n + i);
    }
    auto put = [&](GateMesh::Part& p, const std::vector<u32>& l) {
        p = {u32(m.idx.size()), u32(l.size())};
        m.idx.insert(m.idx.end(), l.begin(), l.end());
    };
    put(m.body, body);
    put(m.line, light);
    put(m.hole, hole);
    put(m.hall, hall);
    put(m.floor, ground);
    return m;
}
