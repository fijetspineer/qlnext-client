// What stops players at curved walls. The server decides where you can stand, so this has to be the same solid the game
// builds: the curve is halved until its middle is less than 16 units off, and every flat piece is closed off by the planes
// of the pieces next to it. A finer curve looks closer to the picture but reaches further out. Then the server lets you
// stand inside it, and prediction, which does not stop anybody who is already inside, walks on through the wall.
#include "map/bsp.h"

namespace {
constexpr float kSame = 0.1f;         // points and planes closer than this are one
constexpr float kSubdivide = 16;
constexpr double kHuge = 65535;

struct Grid {
    int w, h;
    bool wrapW = false, wrapH = false;
    std::vector<Vec3> p;   // a column after the other, so that columns come and go
    Vec3& at(int x, int y) { return p[size_t(x) * size_t(h) + size_t(y)]; }

    bool sameColumn(int a, int b) {
        for (int y = 0; y < h; y++)
            for (int i = 0; i < 3; i++)
                if (std::fabs(at(a, y)[i] - at(b, y)[i]) > kSame) return false;
        return true;
    }
    void drop(int x) {
        p.erase(p.begin() + long(x) * h, p.begin() + long(x + 1) * h);
        w--;
    }
    void refine() {
        wrapW = sameColumn(0, w - 1);
        for (int x = 0; x < w - 2;) {
            bool bent = false;
            for (int y = 0; y < h && !bent; y++) {
                const Vec3 a = at(x, y), b = at(x + 1, y), c = at(x + 2, y);
                bent = length(((a + b) * 0.5f + (b + c) * 0.5f) * 0.5f - (a + c) * 0.5f) >= kSubdivide;
            }
            if (!bent) { drop(x + 1); x++; continue; }
            std::vector<Vec3> in;
            for (int k = 0; k < 3; k++)
                for (int y = 0; y < h; y++) {
                    const Vec3 a = at(x, y), b = at(x + 1, y), c = at(x + 2, y), l = (a + b) * 0.5f, r = (b + c) * 0.5f;
                    in.push_back(k == 0 ? l : k == 1 ? (l + r) * 0.5f : r);
                }
            drop(x + 1);
            p.insert(p.begin() + long(x + 1) * h, in.begin(), in.end());
            w += 3;
        }
        for (int x = 0; x < w - 1;)
            if (sameColumn(x, x + 1)) drop(x + 1);
            else x++;
    }
    void turn() {
        std::vector<Vec3> q;
        q.reserve(p.size());
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) q.push_back(at(x, y));
        p = std::move(q);
        std::swap(w, h);
        std::swap(wrapW, wrapH);
    }
};

struct Flat { Vec3 n; float d; };
struct P3 { double v[3]; };

double over(const P3& p, const Flat& f) { return p.v[0] * f.n.x + p.v[1] * f.n.y + p.v[2] * f.n.z - f.d; }

std::vector<P3> sheet(const Flat& f) {
    int ax = 0;
    for (int i = 1; i < 3; i++) if (std::fabs(f.n[i]) > std::fabs(f.n[ax])) ax = i;
    Vec3 up;
    up[ax == 2 ? 0 : 2] = 1;
    up = normalize(up - f.n * dot(up, f.n));
    const Vec3 side = cross(up, f.n);
    std::vector<P3> o;
    for (int i = 0; i < 4; i++) {
        P3 q;
        for (int k = 0; k < 3; k++)
            q.v[k] = double(f.n[k]) * f.d + kHuge * ((i == 1 || i == 2 ? 1 : -1) * double(side[k]) + (i < 2 ? 1 : -1) * double(up[k]));
        o.push_back(q);
    }
    return o;
}
// Keeps what is in front of the plane. A piece that only touches it is gone.
void chop(std::vector<P3>& w, const Flat& f) {
    std::vector<P3> o;
    bool front = false, back = false;
    for (auto& p : w) { const double d = over(p, f); front |= d > kSame; back |= d < -kSame; }
    if (!front) { w.clear(); return; }
    if (!back) return;
    for (size_t i = 0; i < w.size(); i++) {
        const P3 &a = w[i], &b = w[(i + 1) % w.size()];
        const double da = over(a, f), db = over(b, f);
        const int sa = da > kSame ? 1 : da < -kSame ? -1 : 0, sb = db > kSame ? 1 : db < -kSame ? -1 : 0;
        if (sa >= 0) o.push_back(a);
        if (sa * sb >= 0) continue;
        P3 m;
        for (int k = 0; k < 3; k++) m.v[k] = a.v[k] + (b.v[k] - a.v[k]) * da / (da - db);
        o.push_back(m);
    }
    w = std::move(o);
}

struct Builder {
    Grid g;
    std::vector<Flat> flats;
    std::vector<std::array<int, 2>> tri;   // the planes of the two triangles of every square

    int find(Vec3 a, Vec3 b, Vec3 c) {
        Vec3 n = cross(c - a, b - a);
        if (normalizeInPlace(n) == 0) return -1;
        for (size_t i = 0; i < flats.size(); i++) {
            const Flat& f = flats[i];
            auto off = [&](Vec3 p) { return std::fabs(dot(p, f.n) - f.d) > kSame; };
            if (dot(n, f.n) >= 0 && !off(a) && !off(b) && !off(c)) return int(i);
        }
        flats.push_back({n, dot(a, n)});
        return int(flats.size()) - 1;
    }
    int plane(int x, int y, int t) { return tri[size_t(x * (g.h - 1) + y)][size_t(t)]; }
    // Stands on an edge, for the rim of the curve and between pieces that lie in one plane.
    int wall(int x, int y, Vec3 a, Vec3 b, int t) {
        const int own = plane(x, y, t) >= 0 ? plane(x, y, t) : plane(x, y, !t);
        return own < 0 ? -1 : find(a, b, a + flats[size_t(own)].n * 4);
    }
};
bool alike(const Flat& a, const Flat& b) {
    return std::fabs(a.n.x - b.n.x) < 0.0001f && std::fabs(a.n.y - b.n.y) < 0.0001f && std::fabs(a.n.z - b.n.z) < 0.0001f
        && std::fabs(a.d - b.d) < 0.02f;
}
}

void Map::curveHull(const MapVertex* c, int w, int h, Patch& out) {
    Builder b;
    Grid& g = b.g;
    g.w = w;
    g.h = h;
    for (int x = 0; x < w; x++)
        for (int y = 0; y < h; y++) g.p.push_back(c[y * w + x].pos);
    g.refine();
    g.turn();
    g.refine();
    out.firstHull = int(facets_.size());
    for (int x = 0; x < g.w - 1; x++)
        for (int y = 0; y < g.h - 1; y++) {
            const int a = b.find(g.at(x, y), g.at(x + 1, y), g.at(x + 1, y + 1));
            b.tri.push_back({a, b.find(g.at(x + 1, y + 1), g.at(x, y + 1), g.at(x, y))});
        }

    auto add = [&](int face, std::vector<int> sides, const std::vector<Vec3>& corners) {
        if (face < 0) return;
        const Flat top = b.flats[size_t(face)], under{-top.n, -top.d};
        std::vector<Flat> hull;
        std::vector<P3> area = sheet(top);
        for (int s : sides) {
            if (s < 0) return;
            Flat f = b.flats[size_t(s)];
            int front = 0, back = 0;
            for (Vec3 p : corners) {
                const float d = dot(p, f.n) - f.d;
                front += d > kSame;
                back += d < -kSame;
            }
            if (!front && !back) return;
            if (front && !back) f = {-f.n, -f.d};
            hull.push_back(f);
            if (s != face) chop(area, {-f.n, -f.d});
            if (area.empty()) return;
        }
        double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9};
        for (auto& p : area)
            for (int i = 0; i < 3; i++) { lo[i] = std::min(lo[i], p.v[i]); hi[i] = std::max(hi[i], p.v[i]); }
        for (int i = 0; i < 3; i++)
            if (hi[i] - lo[i] > kHuge || lo[i] >= kHuge || hi[i] <= -kHuge) return;   // not closed
        auto fresh = [&](const Flat& f) {
            if (alike(f, top) || alike(f, under)) return false;
            for (auto& o : hull) if (alike(f, o) || alike(f, {-o.n, -o.d})) return false;
            return true;
        };
        for (int ax = 0; ax < 3; ax++)
            for (int s = -1; s <= 1; s += 2) {
                Flat f{{}, float(s > 0 ? hi[ax] : -lo[ax])};
                f.n[ax] = float(s);
                if (fresh(f)) hull.push_back(f);
            }
        // Boxes also touch with their edges.
        for (size_t i = 0; i < area.size(); i++) {
            const P3 &p = area[i], &q = area[(i + 1) % area.size()];
            Vec3 e{float(p.v[0] - q.v[0]), float(p.v[1] - q.v[1]), float(p.v[2] - q.v[2])};
            if (normalizeInPlace(e) < 0.5f) continue;
            if (std::max({std::fabs(e.x), std::fabs(e.y), std::fabs(e.z)}) > 0.9999f) continue;
            for (int ax = 0; ax < 3; ax++)
                for (int s = -1; s <= 1; s += 2) {
                    Vec3 v;
                    v[ax] = float(s);
                    Flat f{cross(e, v), 0};
                    if (normalizeInPlace(f.n) < 0.5f) continue;
                    f.d = float(p.v[0] * f.n.x + p.v[1] * f.n.y + p.v[2] * f.n.z);
                    bool outside = false;
                    for (auto& o : area) outside |= over(o, f) > kSame;
                    if (outside || !fresh(f)) continue;
                    auto left = area;
                    chop(left, {-f.n, -f.d});
                    if (!left.empty()) hull.push_back(f);
                }
        }
        Facet f{int(facetSides_.size()), int(hull.size()) + 2, {float(lo[0]), float(lo[1]), float(lo[2])},
            {float(hi[0]), float(hi[1]), float(hi[2])}};
        facetSides_.push_back({makePlane(top.n, top.d), 0});
        for (auto& s : hull) facetSides_.push_back({makePlane(s.n, s.d), 0});
        facetSides_.push_back({makePlane(under.n, under.d), 0});
        facets_.push_back(f);
    };

    for (int x = 0; x < g.w - 1; x++)
        for (int y = 0; y < g.h - 1; y++) {
            const Vec3 p00 = g.at(x, y), p10 = g.at(x + 1, y), p11 = g.at(x + 1, y + 1), p01 = g.at(x, y + 1);
            const int t0 = b.plane(x, y, 0), t1 = b.plane(x, y, 1);
            int top = y > 0 ? b.plane(x, y - 1, 1) : g.wrapH ? b.plane(x, g.h - 2, 1) : -1;
            if (top < 0 || top == t0) top = b.wall(x, y, p00, p10, 0);
            int bottom = y < g.h - 2 ? b.plane(x, y + 1, 0) : g.wrapH ? b.plane(x, 0, 0) : -1;
            if (bottom < 0 || bottom == t1) bottom = b.wall(x, y, p11, p01, 1);
            int left = x > 0 ? b.plane(x - 1, y, 0) : g.wrapW ? b.plane(g.w - 2, y, 0) : -1;
            if (left < 0 || left == t1) left = b.wall(x, y, p01, p00, 1);
            int right = x < g.w - 2 ? b.plane(x + 1, y, 1) : g.wrapW ? b.plane(0, y, 1) : -1;
            if (right < 0 || right == t0) right = b.wall(x, y, p10, p11, 0);
            if (t0 == t1) { add(t0, {top, right, bottom, left}, {p00, p10, p11, p01}); continue; }
            add(t0, {top, right, t1 >= 0 ? t1 : bottom}, {p00, p10, p11});
            add(t1, {bottom, left, t0 >= 0 ? t0 : top}, {p11, p01, p00});
        }
    out.numHulls = int(facets_.size()) - out.firstHull;
}
