#include "game/decals.h"

void Decals::build(const Map& m) {
    tris_.clear();
    first_.clear();
    in_.clear();
    n_[0] = n_[1] = n_[2] = 0;
    if (m.models.empty()) return;
    const MapModel& world = m.models[0];
    for (int i = world.firstSurface; i < world.firstSurface + world.numSurfaces; i++) {
        const MapSurface& s = m.surfaces[size_t(i)];
        if ((s.type != 1 && s.type != 2) || s.shader < 0 || size_t(s.shader) >= m.shaders.size()) continue;
        const MapShader& sh = m.shaders[size_t(s.shader)];
        constexpr u32 kNoMarks = 32;
        if ((sh.surfaceFlags & (SURF_SKY | SURF_NOIMPACT | SURF_NODRAW | kNoMarks)) || !(sh.contents & CONTENTS_SOLID)
            || (sh.contents & (CONTENTS_FOG | MASK_WATER)))
            continue;
        for (u32 k = 0; k + 2 < s.numIndexes; k += 3) {
            Tri t;
            Vec3 way;
            for (u32 j = 0; j < 3; j++) {
                const MapVertex& v = m.verts[m.indexes[s.firstIndex + k + j]];
                t.p[j] = v.pos;
                way += v.normal;
            }
            t.n = cross(t.p[1] - t.p[0], t.p[2] - t.p[0]);
            if (length(t.n) < 1e-3f) continue;
            t.n = normalize(t.n);
            if (dot(t.n, way) < 0) t.n = -t.n;   // corners go around clockwise or not, but light always falls on the front
            t.flat = s.type == 1;
            for (int i = 0; i < 3; i++) {
                t.lo[i] = std::min({t.p[0][i], t.p[1][i], t.p[2][i]});
                t.hi[i] = std::max({t.p[0][i], t.p[1][i], t.p[2][i]});
            }
            tris_.push_back(t);
        }
    }
    if (tris_.empty()) return;
    lo_ = world.mins;
    const Vec3 size = world.maxs - world.mins;
    for (cell_ = 128;; cell_ *= 2) {
        double all = 1;
        for (int i = 0; i < 3; i++) { n_[i] = std::max(int(size[i] / cell_) + 1, 1); all *= n_[i]; }
        if (all < 400000) break;
    }
    auto each = [&](auto put) {
        for (u32 i = 0; i < tris_.size(); i++) {
            int a[3], b[3];
            for (int k = 0; k < 3; k++) {
                a[k] = std::clamp(int((tris_[i].lo[k] - lo_[k]) / cell_), 0, n_[k] - 1);
                b[k] = std::clamp(int((tris_[i].hi[k] - lo_[k]) / cell_), 0, n_[k] - 1);
            }
            for (int z = a[2]; z <= b[2]; z++)
                for (int y = a[1]; y <= b[1]; y++)
                    for (int x = a[0]; x <= b[0]; x++) put(size_t((z * n_[1] + y) * n_[0] + x), i);
        }
    };
    first_.assign(size_t(n_[0]) * size_t(n_[1]) * size_t(n_[2]) + 1, 0);
    each([&](size_t c, u32) { first_[c + 1]++; });
    for (size_t i = 1; i < first_.size(); i++) first_[i] += first_[i - 1];
    in_.resize(first_.back());
    std::vector<u32> at(first_.begin(), first_.end() - 1);
    each([&](size_t c, u32 i) { in_[at[c]++] = i; });
    seen_.assign(tris_.size(), 0);
    turn_ = 0;
}

void Decals::lay(Vec3 at, Vec3 normal, float size, float turn, Color c, std::vector<PolyVert>& out) const {
    if (tris_.empty()) return;
    // as far as the original reaches: 20 units into the wall, 32 out of it
    constexpr float kIn = 20, kOut = 32;
    const Vec3 w = normalize(normal), any = std::fabs(w.z) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0},
        e0 = normalize(cross(any, w)), e1 = cross(w, e0);
    const float s = std::sin(deg2rad(turn)), k = std::cos(deg2rad(turn));
    const Vec3 u = e0 * k + e1 * s, v = e1 * k - e0 * s;
    int a[3], b[3];
    Vec3 lo, hi;   // the space it can reach
    for (int i = 0; i < 3; i++) {
        const float r = size * (std::fabs(u[i]) + std::fabs(v[i])), d0 = -w[i] * kIn, d1 = w[i] * kOut;
        lo[i] = at[i] - r + std::min(d0, d1);
        hi[i] = at[i] + r + std::max(d0, d1);
        a[i] = std::clamp(int((lo[i] - lo_[i]) / cell_), 0, n_[i] - 1);
        b[i] = std::clamp(int((hi[i] - lo_[i]) / cell_), 0, n_[i] - 1);
    }
    turn_++;
    struct P { float x, y, z; };
    std::array<P, 12> p, q;
    for (int z = a[2]; z <= b[2]; z++)
        for (int y = a[1]; y <= b[1]; y++)
            for (int x = a[0]; x <= b[0]; x++) {
                const size_t cell = size_t((z * n_[1] + y) * n_[0] + x);
                for (u32 n = first_[cell]; n < first_[cell + 1]; n++) {
                    const u32 id = in_[n];
                    if (seen_[id] == turn_) continue;
                    seen_[id] = turn_;
                    const Tri& t = tris_[id];
                    if (t.lo.x > hi.x || t.hi.x < lo.x || t.lo.y > hi.y || t.hi.y < lo.y || t.lo.z > hi.z || t.hi.z < lo.z) continue;
                    if (dot(t.n, w) < (t.flat ? 0.5f : 0.1f)) continue;   // it would be smeared along the wall
                    size_t m = 3;
                    for (size_t i = 0; i < 3; i++) {
                        const Vec3 d = t.p[i] - at;
                        p[i] = {dot(d, u), dot(d, v), dot(d, w)};
                    }
                    // cut to the square, one side after the other
                    auto cut = [&](float P::* axis, float sign, float edge) {
                        size_t o = 0;
                        for (size_t i = 0; i < m; i++) {
                            const P &f = p[i], &g = p[(i + 1) % m];
                            const float df = edge - f.*axis * sign, dg = edge - g.*axis * sign;
                            if (df >= 0) q[o++] = f;
                            if ((df > 0 && dg < 0) || (df < 0 && dg > 0)) {
                                const float r = df / (df - dg);
                                q[o++] = {f.x + (g.x - f.x) * r, f.y + (g.y - f.y) * r, f.z + (g.z - f.z) * r};
                            }
                        }
                        p = q;
                        m = o;
                        return m >= 3;
                    };
                    if (!cut(&P::x, 1, size) || !cut(&P::x, -1, size) || !cut(&P::y, 1, size) || !cut(&P::y, -1, size)
                        || !cut(&P::z, 1, kOut) || !cut(&P::z, -1, kIn))
                        continue;
                    auto corner = [&](const P& c0) {
                        return PolyVert{at + u * c0.x + v * c0.y + w * c0.z + t.n * 0.06f,
                            {0.5f + c0.x * 0.5f / size, 0.5f + c0.y * 0.5f / size}, c};
                    };
                    for (size_t i = 2; i < m; i++) {
                        out.push_back(corner(p[0]));
                        out.push_back(corner(p[i - 1]));
                        out.push_back(corner(p[i]));
                    }
                }
            }
}
