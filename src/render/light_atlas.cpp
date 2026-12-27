#include "render/light_atlas.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

u8 facingOf(Vec3 n) {
    if (n.z > 0.7f) return 8;
    if (n.z < -0.7f) return 9;
    return u8((int(std::lround(std::atan2(n.y, n.x) * 1.2732395f)) + 8) % 8);
}

Vec3 acrossOf(int f) {
    if (f >= 8) return {1, 0, 0};
    const float a = float(f) * 0.7853982f;
    return {-std::sin(a), std::cos(a), 0};
}

Vec3 downOf(int f) { return f < 8 ? Vec3{0, 0, -1} : Vec3{0, f == 9 ? 1.0f : -1.0f, 0}; }

static Vec3 stored(Vec3 n) {   // the way the card gets a normal: in steps of 1/127
    n = normalize(n);
    for (int k = 0; k < 3; k++) n[k] = float(int(std::clamp(n[k], -1.0f, 1.0f) * 127)) / 127;
    return normalize(n);
}

FacingCorners splitByFacing(const Map& m, std::vector<u32>& tris) {
    FacingCorners o;
    const size_t n = m.verts.size();
    o.from.resize(n);
    for (size_t i = 0; i < n; i++) o.from[i] = u32(i);
    o.facing.assign(n, 255);
    std::unordered_map<u64, u32> twin;
    for (size_t t = 0; t + 2 < tris.size(); t += 3) {
        if (tris[t] >= n) continue;
        const u8 f = facingOf(stored(m.verts[tris[t]].normal));
        for (size_t k = 0; k < 3; k++) {
            u32& v = tris[t + k];
            if (v >= n) continue;
            if (o.facing[v] == 255) o.facing[v] = f;
            if (o.facing[v] == f) continue;
            auto [it, fresh] = twin.try_emplace(u64(v) << 8 | f, u32(o.from.size()));
            if (fresh) { o.from.push_back(v); o.facing.push_back(f); }
            v = it->second;
        }
    }
    for (u8& f : o.facing) if (f == 255) f = 0;
    return o;
}

namespace {
    // One piece of a surface: everything that faces the same way. In its own coordinates, one unit is one point of a page.
    struct Piece {
        std::vector<u32> tri;   // corners, three each
        std::vector<std::pair<float, float>> at;   // where each of them is
        std::vector<u32> more;   // corners of the map around it, painted as well: what lies next to a piece shines into its edge
        std::vector<std::pair<float, float>> moreAt;
        int w = 0, h = 0;   // points, without the edge
        int x = 0, y = 0, page = 0;
        bool sheet = false;   // flat: painted as one rectangle first, so that light goes on beyond its edges
        Vec3 o, du, dv, normal;   // the place of 0, 0 and one step to the right and down
        float lm[3] = {}, lu[2] = {}, lv[2] = {};
        bool plain = true;   // one normal everywhere: the rectangle is all there is to paint
    };
    constexpr int kEdge = 1, kMost = LightAtlas::kSide - 2 * kEdge;
}

bool LightAtlas::build(const Map& m, const std::vector<u32>& tris, const FacingCorners& c, const std::vector<u8>& use) {
    pages = pieces = 0;
    places.assign(c.from.size(), {});
    corners.clear();
    first.clear();
    std::vector<Piece> all;
    double points = 0;
    auto cut = [&](float coarse) {
        all.clear();
        points = 0;
        auto add = [&](Piece&& p) {
            points += double(p.w + 2 * kEdge) * double(p.h + 2 * kEdge);
            all.push_back(std::move(p));
        };
        for (size_t s = 0; s < m.surfaces.size(); s++) {
            const auto& q = m.surfaces[s];
            if (!use[s] || q.numIndexes < 3) continue;
            std::vector<u32> by[10];
            for (u32 k = 0; k + 2 < q.numIndexes; k += 3) {
                const u32* t = &tris[q.firstIndex + k];
                auto& to = by[std::min(int(c.facing[t[0]]), 9)];
                to.insert(to.end(), t, t + 3);
            }
            // how large a point of the map's own light is; surfaces of one colour only have a single one
            double world = 0, light = 0;
            float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
            for (u32 k = 0; k + 2 < q.numIndexes; k += 3) {
                const MapVertex* v[3];
                for (u32 i = 0; i < 3; i++) {
                    v[i] = &m.verts[c.from[tris[q.firstIndex + k + i]]];
                    x0 = std::min(x0, v[i]->lm.x);
                    x1 = std::max(x1, v[i]->lm.x);
                    y0 = std::min(y0, v[i]->lm.y);
                    y1 = std::max(y1, v[i]->lm.y);
                }
                world += double(length(cross(v[1]->pos - v[0]->pos, v[2]->pos - v[0]->pos))) / 2;
                light += std::fabs(double(v[1]->lm.x - v[0]->lm.x) * double(v[2]->lm.y - v[0]->lm.y)
                    - double(v[2]->lm.x - v[0]->lm.x) * double(v[1]->lm.y - v[0]->lm.y)) / 2 * 128 * 128;
            }
            const float grain = light > 0.25 ? float(std::sqrt(world / light)) : 32.0f, step = std::clamp(grain / 4, 1.0f, 8.0f) * coarse;
            for (int f = 0; f < 10; f++) {
                if (by[f].empty()) continue;
                Piece p;
                p.tri = std::move(by[f]);
                p.lm[2] = float(std::max(q.lightmap, 0));
                if (q.type == 2) {   // a curve is a grid, and so is its area: as many points for every step as the longest one needs
                    const u32 base = m.indexes[q.firstIndex], gw = m.indexes[q.firstIndex + 1] - base;
                    auto col = [&](u32 v) { return int((c.from[v] - base) % gw); };
                    auto row = [&](u32 v) { return int((c.from[v] - base) / gw); };
                    int a0 = 1 << 20, a1 = 0, b0 = 1 << 20, b1 = 0;
                    float lu = 0, lv = 0;
                    for (size_t k = 0; k < p.tri.size(); k++) {
                        const u32 v = p.tri[k], n = p.tri[k % 3 == 2 ? k - 2 : k + 1];
                        a0 = std::min(a0, col(v));
                        a1 = std::max(a1, col(v));
                        b0 = std::min(b0, row(v));
                        b1 = std::max(b1, row(v));
                        const float l = length(m.verts[c.from[n]].pos - m.verts[c.from[v]].pos);
                        if (row(v) == row(n)) lu = std::max(lu, l);
                        if (col(v) == col(n)) lv = std::max(lv, l);
                    }
                    const int nu = std::max(a1 - a0, 1), nv = std::max(b1 - b0, 1);
                    const float su = float(std::clamp(int(std::lround(lu / step)), 1, std::max((kMost - 1) / nu, 1))),
                        sv = float(std::clamp(int(std::lround(lv / step)), 1, std::max((kMost - 1) / nv, 1)));
                    p.w = std::min(int(float(nu) * su) + 1, kMost);
                    p.h = std::min(int(float(nv) * sv) + 1, kMost);
                    p.plain = false;
                    for (u32 v : p.tri) p.at.push_back({float(col(v) - a0) * su, float(row(v) - b0) * sv});
                    if (p.tri.size() < size_t(nu) * size_t(nv) * 6)   // it does not fill its rectangle: the rest of the curve does
                        for (u32 k = 0; k + 2 < q.numIndexes; k += 3) {
                            const u32* t = &tris[q.firstIndex + k];
                            bool in = c.facing[t[0]] != u8(f);
                            for (int i = 0; i < 3; i++) in &= col(t[i]) >= a0 && col(t[i]) <= a1 && row(t[i]) >= b0 && row(t[i]) <= b1;
                            for (int i = 0; in && i < 3; i++) {
                                p.more.push_back(t[i]);
                                p.moreAt.push_back({float(col(t[i]) - a0) * su, float(row(t[i]) - b0) * sv});
                            }
                        }
                    add(std::move(p));
                    continue;
                }
                // everything else is flat: measured along the plane of its largest triangle
                {
                    Piece& r = p;
                    size_t big = 0;
                    float most = -1;
                    for (size_t k = 0; k < r.tri.size(); k += 3) {
                        const Vec3 a = m.verts[c.from[r.tri[k]]].pos, b = m.verts[c.from[r.tri[k + 1]]].pos, d = m.verts[c.from[r.tri[k + 2]]].pos;
                        if (const float l = length(cross(b - a, d - a)); l > most) { most = l; big = k; }
                    }
                    const MapVertex *a = &m.verts[c.from[r.tri[big]]], *b = &m.verts[c.from[r.tri[big + 1]]], *d = &m.verts[c.from[r.tri[big + 2]]];
                    Vec3 n = cross(b->pos - a->pos, d->pos - a->pos);
                    n = most > 1e-4f ? n * (1 / most) : Vec3{0, 0, 1};
                    const Vec3 T = std::fabs(n.z) > 0.7f ? normalize(Vec3{1, 0, 0} - n * n.x) : normalize(cross(Vec3{0, 0, 1}, n)), B = cross(n, T);
                    float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f, off = 0;
                    const Vec3 n0 = m.verts[c.from[r.tri[0]]].normal;
                    for (u32 v : r.tri) {
                        const MapVertex& x = m.verts[c.from[v]];
                        const Vec3 e = x.pos - a->pos;
                        const float u = dot(e, T), w = dot(e, B);
                        u0 = std::min(u0, u);
                        u1 = std::max(u1, u);
                        v0 = std::min(v0, w);
                        v1 = std::max(v1, w);
                        off = std::max(off, std::fabs(dot(e, n)));
                        r.plain &= dot(x.normal, n0) > 0.99999f * length(x.normal) * length(n0);
                    }
                    const float su = std::max(step, (u1 - u0) / float(kMost - 1)), sv = std::max(step, (v1 - v0) / float(kMost - 1));
                    r.w = std::min(int(std::ceil((u1 - u0) / su - 1e-3f)) + 1, kMost);
                    r.h = std::min(int(std::ceil((v1 - v0) / sv - 1e-3f)) + 1, kMost);
                    r.o = a->pos + T * u0 + B * v0;
                    r.du = T * su;
                    r.dv = B * sv;
                    r.normal = stored(n0);
                    for (u32 v : r.tri) {
                        const Vec3 e = m.verts[c.from[v]].pos - a->pos;
                        r.at.push_back({(dot(e, T) - u0) / su, (dot(e, B) - v0) / sv});
                    }
                    // how the map's own light lies on it
                    const auto [ax, ay] = r.at[big];
                    const float bx = r.at[big + 1].first - ax, by1 = r.at[big + 1].second - ay, dx = r.at[big + 2].first - ax, dy = r.at[big + 2].second - ay,
                        det = bx * dy - dx * by1;
                    r.sheet = std::fabs(det) > 1e-3f && off < 2;
                    if (r.sheet) {
                        const float l1[2] = {b->lm.x - a->lm.x, b->lm.y - a->lm.y}, l2[2] = {d->lm.x - a->lm.x, d->lm.y - a->lm.y},
                            l0[2] = {a->lm.x, a->lm.y};
                        for (int k = 0; k < 2; k++) {
                            r.lu[k] = (l1[k] * dy - l2[k] * by1) / det;
                            r.lv[k] = (l2[k] * bx - l1[k] * dx) / det;
                            r.lm[k] = l0[k] - r.lu[k] * ax - r.lv[k] * ay;
                        }
                    }
                    r.plain &= r.sheet;
                    if (off >= 2 && light > 0.25) {   // ground with hills: from above some of it could cover the rest, on the map's own light it never does
                        float lx = 1e9f, ly = 1e9f, hx = -1e9f, hy = -1e9f;
                        for (u32 v : r.tri) {
                            const Vec2 q0 = m.verts[c.from[v]].lm;
                            lx = std::min(lx, q0.x);
                            ly = std::min(ly, q0.y);
                            hx = std::max(hx, q0.x);
                            hy = std::max(hy, q0.y);
                        }
                        const float fine = 128 * grain / step, fx = std::min(fine, float(kMost - 1) / std::max(hx - lx, 1e-6f)), fy = std::min(fine, float(kMost - 1) / std::max(hy - ly, 1e-6f));
                        r.w = std::min(int(std::ceil((hx - lx) * fx - 1e-3f)) + 1, kMost);
                        r.h = std::min(int(std::ceil((hy - ly) * fy - 1e-3f)) + 1, kMost);
                        for (size_t k = 0; k < r.tri.size(); k++) {
                            const Vec2 q0 = m.verts[c.from[r.tri[k]]].lm;
                            r.at[k] = {(q0.x - lx) * fx, (q0.y - ly) * fy};
                        }
                    }
                }
                add(std::move(p));
            }
        }
    };
    constexpr double kBudget = 16e6;   // points, twelve bytes each
    cut(1);
    if (points > kBudget) cut(float(std::sqrt(points / kBudget)) * 1.05f);
    if (all.empty()) return false;
    pieces = int(all.size());

    // rows of similar height, the highest first
    std::vector<u32> order(all.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = u32(i);
    std::sort(order.begin(), order.end(), [&](u32 a, u32 b) { return all[a].h != all[b].h ? all[a].h > all[b].h : all[a].w != all[b].w ? all[a].w > all[b].w : a < b; });
    int x = 0, y = 0, row = 0, page = 0;
    for (u32 i : order) {
        Piece& p = all[i];
        const int w = p.w + 2 * kEdge, h = p.h + 2 * kEdge;
        if (x + w > kSide) { x = 0; y += row; row = 0; }
        if (y + h > kSide) { x = y = row = 0; page++; }
        row = std::max(row, h);
        p.x = x + kEdge;
        p.y = y + kEdge;
        p.page = page;
        x += w;
    }
    pages = page + 1;
    if (pages > 255) return false;

    for (auto& p : all)
        for (size_t k = 0; k < p.tri.size(); k++)
            places[p.tri[k]] = {(float(p.x) + p.at[k].first + 0.5f) / kSide, (float(p.y) + p.at[k].second + 0.5f) / kSide, u32(p.page)};
    first.assign(size_t(pages) + 1, 0);
    std::stable_sort(order.begin(), order.end(), [&](u32 a, u32 b) { return all[a].page < all[b].page; });
    int at = -1;
    for (u32 i : order) {
        const Piece& p = all[i];
        while (at < p.page) first[size_t(++at)] = u32(corners.size());
        if (p.sheet) {
            auto corner = [&](float u, float v) {
                return Corner{float(p.x) + u + 0.5f, float(p.y) + v + 0.5f, p.o + p.du * u + p.dv * v, p.normal,
                    {p.lm[0] + p.lu[0] * u + p.lv[0] * v, p.lm[1] + p.lu[1] * u + p.lv[1] * v, p.lm[2]}, u32(c.facing[p.tri[0]])};
            };
            const float l0 = -0.5f - kEdge, r0 = float(p.w) - 0.5f + kEdge, b0 = float(p.h) - 0.5f + kEdge;
            const Corner q[4] = {corner(l0, l0), corner(r0, l0), corner(l0, b0), corner(r0, b0)};
            for (int k : {0, 1, 2, 2, 1, 3}) corners.push_back(q[k]);
        }
        if (p.plain) continue;
        // Every triangle a little larger first, with its light going on beyond its edges: a look into the page takes in the points
        // around it. Then all of them as they are.
        const float l = -0.5f - kEdge, r = float(p.w) - 0.5f + kEdge, b = float(p.h) - 0.5f + kEdge;
        auto larger = [&](const std::vector<u32>& tri, const std::vector<std::pair<float, float>>& where, bool thin) {
            for (size_t k = 0; k + 2 < tri.size(); k += 3) {
                const MapVertex* v[3];
                float x[3], y[3], nx[3], ny[3], len[3];
                for (size_t q = 0; q < 3; q++) { v[q] = &m.verts[c.from[tri[k + q]]]; x[q] = where[k + q].first; y[q] = where[k + q].second; }
                const float det = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]), side = det < 0 ? -1.0f : 1.0f, out = 1.5f;
                int most = 0;
                for (int q = 0; q < 3; q++) {   // out of the edge that starts at each corner
                    const float ex = x[(q + 1) % 3] - x[q], ey = y[(q + 1) % 3] - y[q];
                    len[q] = std::hypot(ex, ey);
                    nx[q] = ey / std::max(len[q], 1e-4f) * side;
                    ny[q] = -ex / std::max(len[q], 1e-4f) * side;
                    if (len[q] > len[most]) most = q;
                }
                const float high = std::fabs(det) / std::max(len[most], 1e-4f);
                if ((high < 2) != thin) continue;
                auto corner = [&](float u, float t, float g1, float g2) {
                    const Vec3 n0 = stored(v[0]->normal);
                    return Corner{float(p.x) + u + 0.5f, float(p.y) + t + 0.5f, v[0]->pos + (v[1]->pos - v[0]->pos) * g1 + (v[2]->pos - v[0]->pos) * g2,
                        n0 + (stored(v[1]->normal) - n0) * g1 + (stored(v[2]->normal) - n0) * g2,
                        {v[0]->lm.x + (v[1]->lm.x - v[0]->lm.x) * g1 + (v[2]->lm.x - v[0]->lm.x) * g2,
                            v[0]->lm.y + (v[1]->lm.y - v[0]->lm.y) * g1 + (v[2]->lm.y - v[0]->lm.y) * g2, p.lm[2]}, u32(c.facing[p.tri[0]])};
                };
                if (thin) {   // too thin to say how its light goes on sideways: only what its longest edge has
                    const int a = most, e = (most + 1) % 3;
                    const float dx = len[a] > 1e-3f ? (x[e] - x[a]) / len[a] * out : out, dy = len[a] > 1e-3f ? (y[e] - y[a]) / len[a] * out : 0,
                        ox = len[a] > 1e-3f ? nx[a] * out : 0, oy = len[a] > 1e-3f ? ny[a] * out : out, in = -(high + out) / out;
                    auto end = [&](int q, float along, float off) {
                        return corner(std::clamp(x[q] + dx * along + ox * off, l, r), std::clamp(y[q] + dy * along + oy * off, l, b), float(q == 1), float(q == 2));
                    };
                    const Corner q[4] = {end(a, -1, 1), end(e, 1, 1), end(a, -1, in), end(e, 1, in)};
                    for (int z : {0, 1, 2, 2, 1, 3}) corners.push_back(q[z]);
                    continue;
                }
                for (int q = 0; q < 3; q++) {
                    const int a = (q + 2) % 3;   // the edge that ends here
                    const float far = out / std::max(1 + nx[a] * nx[q] + ny[a] * ny[q], 0.35f),   // not too far at a sharp corner
                        u = std::clamp(x[q] + (nx[a] + nx[q]) * far, l, r), t = std::clamp(y[q] + (ny[a] + ny[q]) * far, l, b);
                    corners.push_back(corner(u, t, ((u - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (t - y[0])) / det,
                        ((x[1] - x[0]) * (t - y[0]) - (u - x[0]) * (y[1] - y[0])) / det));
                }
            }
        };
        for (bool thin : {true, false}) {
            larger(p.more, p.moreAt, thin);
            larger(p.tri, p.at, thin);
        }
        const float w = float(p.w - 1), h = float(p.h - 1);
        auto paint = [&](const std::vector<u32>& tri, const std::vector<std::pair<float, float>>& where) {
            for (size_t k = 0; k < tri.size(); k++) {
                const MapVertex& v = m.verts[c.from[tri[k]]];
                auto [u, t] = where[k];   // points on the edge itself belong to it
                u += u <= 0.001f ? -0.02f : u >= w - 0.001f ? 0.02f : 0;
                t += t <= 0.001f ? -0.02f : t >= h - 0.001f ? 0.02f : 0;
                corners.push_back({float(p.x) + u + 0.5f, float(p.y) + t + 0.5f, v.pos, stored(v.normal),
                    {v.lm.x, v.lm.y, p.lm[2]}, u32(c.facing[p.tri[0]])});
            }
        };
        paint(p.more, p.moreAt);
        paint(p.tri, p.at);
    }
    while (at < pages) first[size_t(++at)] = u32(corners.size());
    return true;
}
