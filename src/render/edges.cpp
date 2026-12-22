// Finds the corners of a map: every place where two surfaces meet at an angle or one ends in the open. Drawn as thin
// lines they keep a plain map readable.
//
// Neighbouring faces in a map rarely share whole edges, so edges cannot simply be compared with each other. All edges
// that lie on the same endless line are collected, and for every stretch of that line it is asked who borders it.
#include "render/edges.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace {
    struct Piece { float a, b; Vec3 n, out; bool model, extra; };   // out: along the face, away from it
    struct Edge { Vec3 a, b, n, out; float len; bool model, extra; };
    struct Face { Vec3 a, b, c, n; };
    struct Line {
        Vec3 d, p;   // direction and a point on it
        std::vector<Piece> parts;
        int into = -1;   // joined with this one
    };
    constexpr float kCell = 32, kNear = 0.3f;

    u64 cellKey(int x, int y, int z) {
        return u64(u32(x) & 0x1fffff) << 42 | u64(u32(y) & 0x1fffff) << 21 | u64(u32(z) & 0x1fffff);
    }
}

std::vector<MapEdge> findEdges(const Map& m, const std::vector<int>& surfaces, const std::vector<int>& extras) {
    std::vector<Edge> all;
    std::vector<Face> faces;
    std::unordered_map<u64, std::vector<int>> room;   // which faces are near
    constexpr float kRoom = 96;
    auto big = [](float v) { return int(std::floor(v / kRoom)); };
    for (size_t q = 0; q < surfaces.size() + extras.size(); q++) {
        const bool extra = q >= surfaces.size();
        const MapSurface& s = m.surfaces[size_t(extra ? extras[q - surfaces.size()] : surfaces[q])];
        for (u32 k = 0; k + 2 < s.numIndexes; k += 3) {
            Vec3 v[3];
            for (u32 t = 0; t < 3; t++) v[t] = m.verts[m.indexes[s.firstIndex + k + t]].pos;
            Vec3 n = cross(v[1] - v[0], v[2] - v[0]);
            const float area = length(n);
            if (area < 0.05f) continue;
            n = n * (1 / area);
            Vec3 lo = v[0], hi = v[0];
            for (int i = 0; i < 3; i++)
                for (int t = 1; t < 3; t++) { lo[i] = std::min(lo[i], v[t][i]); hi[i] = std::max(hi[i], v[t][i]); }
            for (int x = big(lo.x - 1); x <= big(hi.x + 1); x++)
                for (int y = big(lo.y - 1); y <= big(hi.y + 1); y++)
                    for (int z = big(lo.z - 1); z <= big(hi.z + 1); z++) {
                        const Vec3 mid{(float(x) + 0.5f) * kRoom, (float(y) + 0.5f) * kRoom, (float(z) + 0.5f) * kRoom};
                        if (std::fabs(dot(mid - v[0], n)) < kRoom) room[cellKey(x, y, z)].push_back(int(faces.size()));
                    }
            faces.push_back({v[0], v[1], v[2], n});
            for (int t = 0; t < 3; t++) {
                const Vec3 a = v[t], b = v[(t + 1) % 3];
                if (const float len = length(b - a); len > 0.5f) {
                    Vec3 out = normalize(cross(b - a, n));
                    if (dot(v[(t + 2) % 3] - a, out) > 0) out = -out;
                    all.push_back({a, b, n, out, len, s.type == 3, extra});
                }
            }
        }
    }
    // The longest first: they know their direction best, and the short ones are measured against them where they lie.
    std::sort(all.begin(), all.end(), [](const Edge& x, const Edge& y) { return x.len > y.len; });
    std::vector<Line> lines;
    std::unordered_map<u64, std::vector<int>> cells;
    auto root = [&](int i) { while (lines[size_t(i)].into >= 0) i = lines[size_t(i)].into; return i; };
    auto at = [](float v) { return int(std::floor(v / kCell)); };
    std::vector<int> found;
    for (const Edge& e : all) {
        const Vec3 d = (e.b - e.a) * (1 / e.len);
        found.clear();
        auto look = [&](Vec3 p) {
            for (int x = at(p.x - kNear); x <= at(p.x + kNear); x++)
                for (int y = at(p.y - kNear); y <= at(p.y + kNear); y++)
                    for (int z = at(p.z - kNear); z <= at(p.z + kNear); z++) {
                        auto it = cells.find(cellKey(x, y, z));
                        if (it == cells.end()) continue;
                        for (int id : it->second) {
                            const int r = root(id);
                            if (std::find(found.begin(), found.end(), r) != found.end()) continue;
                            const Line& l = lines[size_t(r)];
                            if (std::fabs(dot(l.d, d)) < (e.len > 16 ? 0.999f : 0.98f)) continue;
                            auto off = [&](Vec3 v) { v = v - l.p; return length(v - l.d * dot(v, l.d)); };
                            if (off(e.a) < kNear && off(e.b) < kNear) found.push_back(r);
                        }
                    }
        };
        const Vec3 in = d * std::min(0.4f, e.len * 0.25f);
        look(e.a + in);
        look(e.b - in);
        look((e.a + e.b) * 0.5f);
        if (found.empty()) {
            found.push_back(int(lines.size()));
            lines.push_back({d, e.a, {}, -1});
        }
        const int id = found[0];
        for (size_t k = 1; k < found.size(); k++) {   // it closes the gap between lines that had not met yet
            Line &to = lines[size_t(id)], &from = lines[size_t(found[k])];
            for (Piece p : from.parts) {
                const float a = dot(from.p + from.d * p.a - to.p, to.d), b = dot(from.p + from.d * p.b - to.p, to.d);
                p.a = std::min(a, b);
                p.b = std::max(a, b);
                to.parts.push_back(p);
            }
            from.parts.clear();
            from.into = id;
        }
        Line& l = lines[size_t(id)];
        const float a = dot(e.a - l.p, l.d), b = dot(e.b - l.p, l.d);
        l.parts.push_back({std::min(a, b), std::max(a, b), e.n, e.out, e.model, e.extra});
        u64 last = ~0ull;
        for (float t = 0;; t += kCell / 4) {
            const Vec3 p = e.a + d * std::min(t, e.len);
            const u64 key = cellKey(at(p.x), at(p.y), at(p.z));
            if (key != last) {
                auto& c = cells[key];
                if (std::find(c.begin(), c.end(), id) == c.end()) c.push_back(id);
                last = key;
            }
            if (t >= e.len) break;
        }
    }
    // Brushes overlap: an edge in the middle of a surface that simply goes on is no corner.
    auto goesOn = [&](Vec3 p, const Piece& e) {
        p += e.out * 0.8f;
        auto it = room.find(cellKey(big(p.x), big(p.y), big(p.z)));
        if (it == room.end()) return false;
        for (int i : it->second) {
            const Face& f = faces[size_t(i)];
            if (dot(f.n, e.n) < 0.98f || std::fabs(dot(p - f.a, f.n)) > 0.4f) continue;
            const float x = dot(cross(f.b - f.a, p - f.a), f.n), y = dot(cross(f.c - f.b, p - f.b), f.n),
                z = dot(cross(f.a - f.c, p - f.c), f.n);
            if (x >= 0 && y >= 0 && z >= 0) return true;
        }
        return false;
    };
    std::vector<MapEdge> out;
    std::vector<float> cut;
    for (Line& l : lines) {
        cut.clear();
        for (auto& p : l.parts) { cut.push_back(p.a); cut.push_back(p.b); }
        std::sort(cut.begin(), cut.end());
        std::sort(l.parts.begin(), l.parts.end(), [](auto& x, auto& y) { return x.a < y.a; });
        float from = 0, to = 0;
        bool open = false;
        auto close = [&] {
            if (open && to - from > 3) out.push_back({l.p + l.d * from, 0, l.p + l.d * to, 0});
            open = false;
        };
        std::vector<const Piece*> now;
        size_t next = 0;
        for (size_t i = 0; i + 1 < cut.size(); i++) {
            const float a = cut[i], b = cut[i + 1], mid = (a + b) / 2;
            if (b - a < 0.05f) continue;
            while (next < l.parts.size() && l.parts[next].a < mid) now.push_back(&l.parts[next++]);
            std::erase_if(now, [&](const Piece* p) { return p->b < mid; });
            // round things are made of many small faces: only a real bend counts, and more so on small models
            bool corner = now.size() == 1;
            for (size_t x = 0; x < now.size() && !corner; x++)
                for (size_t y = x + 1; y < now.size() && !corner; y++)
                    corner = dot(now[x]->n, now[y]->n) < (now[x]->model || now[y]->model ? 0.5f : 0.87f);
            if (std::none_of(now.begin(), now.end(), [](const Piece* p) { return !p->extra; })) corner = false;
            if (!corner) { close(); continue; }
            const Piece* alone = now.size() == 1 ? now[0] : nullptr;
            const int steps = alone ? std::clamp(int((b - a) / 24) + 1, 1, 200) : 1;
            for (int k = 0; k < steps; k++) {
                const float s = a + (b - a) * float(k) / float(steps), t = a + (b - a) * float(k + 1) / float(steps);
                if (alone && goesOn(l.p + l.d * ((s + t) / 2), *alone)) { close(); continue; }
                if (!open || s - to > 0.1f) { close(); open = true; from = s; }
                to = t;
            }
        }
        close();
    }
    return out;
}
