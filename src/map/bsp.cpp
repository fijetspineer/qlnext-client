#include "map/bsp.h"

namespace {
    struct Lump { i32 ofs, len; };
    struct DShader { char name[64]; u32 flags, contents; };
    struct DNode { i32 plane, child[2], mins[3], maxs[3]; };
    struct DLeaf { i32 cluster, area, mins[3], maxs[3], firstSurf, numSurfs, firstBrush, numBrushes; };
    struct DModel { float mins[3], maxs[3]; i32 firstSurf, numSurfs, firstBrush, numBrushes; };
    struct DBrush { i32 first, num, shader; };
    struct DSide { i32 plane, shader; };
    struct DVert { float xyz[3], st[2], lm[2], n[3]; u8 color[4]; };
    struct DFog { char name[64]; i32 brush, side; };
    struct DSurf {
        i32 shader, fog, type, firstVert, numVerts, firstIndex, numIndexes, lightmap, lmx, lmy, lmw, lmh;
        float lmOrigin[3], lmVecs[3][3];
        i32 pw, ph;
    };
    static_assert(sizeof(DSurf) == 104 && sizeof(DVert) == 44 && sizeof(DLeaf) == 48 && sizeof(DNode) == 36);
    enum {
        L_ENTS, L_SHADERS, L_PLANES, L_NODES, L_LEAFS, L_LEAFSURF, L_LEAFBRUSH, L_MODELS, L_BRUSHES, L_SIDES, L_VERTS,
        L_INDEX, L_FOGS, L_SURFS, L_LMAPS, L_GRID, L_VIS
    };

    MapVertex bez(const MapVertex& a, const MapVertex& b, const MapVertex& c, float t) {
        float s = 1 - t, wa = s * s, wb = 2 * s * t, wc = t * t;
        MapVertex r;
        r.pos = a.pos * wa + b.pos * wb + c.pos * wc;
        r.normal = a.normal * wa + b.normal * wb + c.normal * wc;
        r.uv = {a.uv.x * wa + b.uv.x * wb + c.uv.x * wc, a.uv.y * wa + b.uv.y * wb + c.uv.y * wc};
        r.lm = {a.lm.x * wa + b.lm.x * wb + c.lm.x * wc, a.lm.y * wa + b.lm.y * wb + c.lm.y * wc};
        for (int i = 0; i < 4; i++)
            r.color[i] = u8(std::clamp(a.color[i] * wa + b.color[i] * wb + c.color[i] * wc + 0.5f, 0.0f, 255.0f));
        return r;
    }
}

bool Map::load(const Vfs& fs, const std::string& path) {
    Bytes d;
    if (!fs.read(path, d)) { error = "cannot read " + path; return false; }
    if (d.size() < 8 + 17 * 8 || memcmp(d.data(), "IBSP", 4)) { error = "not a BSP"; return false; }
    i32 ver;
    memcpy(&ver, &d[4], 4);
    if (ver != 46 && ver != 47) { error = strf("unsupported BSP version %d", ver); return false; }
    Lump L[17];
    memcpy(L, &d[8], sizeof L);
    for (auto& l : L)
        if (l.ofs < 0 || l.len < 0 || size_t(l.ofs) + size_t(l.len) > d.size()) {
            error = "corrupt lump table";
            return false;
        }
    auto view = [&]<class T>(int i, T*) {
        std::vector<T> v(size_t(L[i].len) / sizeof(T));
        if (!v.empty()) memcpy(static_cast<void*>(v.data()), &d[size_t(L[i].ofs)], v.size() * sizeof(T));
        return v;
    };
    name = path;
    entities.assign(reinterpret_cast<const char*>(&d[size_t(L[L_ENTS].ofs)]), size_t(L[L_ENTS].len));

    for (auto& s : view(L_SHADERS, (DShader*)nullptr))
        shaders.push_back({lower(std::string(s.name, strnlen(s.name, 64))), s.flags, s.contents});
    struct DPlane { float n[3], d; };
    for (auto& p : view(L_PLANES, (DPlane*)nullptr)) planes_.push_back(makePlane({p.n[0], p.n[1], p.n[2]}, p.d));
    for (auto& n : view(L_NODES, (DNode*)nullptr))
        nodes_.push_back({n.plane, {n.child[0], n.child[1]},
            {float(n.mins[0]), float(n.mins[1]), float(n.mins[2])},
            {float(n.maxs[0]), float(n.maxs[1]), float(n.maxs[2])}});
    for (auto& l : view(L_LEAFS, (DLeaf*)nullptr)) {
        leafs_.push_back({l.cluster, l.area, l.firstSurf, l.numSurfs, l.firstBrush, l.numBrushes, 0, 0,
            {float(l.mins[0]), float(l.mins[1]), float(l.mins[2])},
            {float(l.maxs[0]), float(l.maxs[1]), float(l.maxs[2])}});
        numClusters_ = std::max(numClusters_, l.cluster + 1);
    }
    leafSurfs_ = view(L_LEAFSURF, (int*)nullptr);
    leafBrushes_ = view(L_LEAFBRUSH, (int*)nullptr);
    auto shaderOk = [&](int i) { return i >= 0 && size_t(i) < shaders.size(); };
    for (auto& s : view(L_SIDES, (DSide*)nullptr)) {
        if (size_t(s.plane) >= planes_.size() || !shaderOk(s.shader)) { error = "bad brush side"; return false; }
        sides_.push_back({planes_[size_t(s.plane)], shaders[size_t(s.shader)].surfaceFlags});
    }
    for (auto& b : view(L_BRUSHES, (DBrush*)nullptr)) {
        if (!shaderOk(b.shader) || b.num < 6 || size_t(b.first + b.num) > sides_.size()) {
            error = "bad brush";
            return false;
        }
        const BrushSide* s = &sides_[size_t(b.first)];   // the compiler always writes the six axial planes first
        brushes_.push_back({
            shaders[size_t(b.shader)].contents,
            shaders[size_t(b.shader)].surfaceFlags,
            b.first,
            b.num,
            {-s[0].p.d, -s[2].p.d, -s[4].p.d},
            {s[1].p.d, s[3].p.d, s[5].p.d}
        });
    }
    for (auto& f : view(L_FOGS, (DFog*)nullptr)) {
        MapFog o{lower(std::string(f.name, strnlen(f.name, 64))), f.brush, f.side, {}, {}};
        if (f.brush >= 0 && size_t(f.brush) < brushes_.size()) {
            o.mins = brushes_[size_t(f.brush)].mins;
            o.maxs = brushes_[size_t(f.brush)].maxs;
        }
        fogs.push_back(o);
    }

    auto dv = view(L_VERTS, (DVert*)nullptr);
    auto di = view(L_INDEX, (i32*)nullptr);
    auto ds = view(L_SURFS, (DSurf*)nullptr);
    auto conv = [&](const DVert& v) {
        MapVertex o;
        o.pos = {v.xyz[0], v.xyz[1], v.xyz[2]};
        o.uv = {v.st[0], v.st[1]};
        o.lm = {v.lm[0], v.lm[1]};
        o.normal = {v.n[0], v.n[1], v.n[2]};
        memcpy(o.color, v.color, 4);
        return o;
    };
    verts.reserve(dv.size() * 3);
    indexes.reserve(di.size() * 3);
    surfPatch_.assign(ds.size(), -1);
    for (size_t i = 0; i < ds.size(); i++) {
        const DSurf& s = ds[i];
        if (!shaderOk(s.shader) || s.firstVert < 0 || s.numVerts < 0
            || size_t(s.firstVert) + size_t(s.numVerts) > dv.size() || s.firstIndex < 0 || s.numIndexes < 0
            || size_t(s.firstIndex) + size_t(s.numIndexes) > di.size()) {
            error = "bad surface";
            return false;
        }
        MapSurface o{
            s.shader,
            s.fog >= 0 && size_t(s.fog) < fogs.size() ? s.fog : -1,
            s.lightmap,
            u32(indexes.size()),
            0,
            {1e9f, 1e9f, 1e9f},
            {-1e9f, -1e9f, -1e9f},
            s.type
        };
        surfaces.push_back(o);
        u32 base = u32(verts.size());
        if (s.type == 1 || s.type == 3) {
            for (int k = 0; k < s.numVerts; k++) verts.push_back(conv(dv[size_t(s.firstVert + k)]));
            for (int k = 0; k + 2 < s.numIndexes; k += 3) {
                u32 t[3];
                bool ok = true;
                for (int c = 0; c < 3; c++) {
                    t[c] = u32(di[size_t(s.firstIndex + k + c)]);
                    ok &= t[c] < u32(s.numVerts);
                }
                if (ok) for (u32 x : t) indexes.push_back(base + x);
            }
        } else if (s.type == 2 && s.pw >= 3 && s.ph >= 3 && s.pw * s.ph == s.numVerts) {
            std::vector<MapVertex> c;
            for (int k = 0; k < s.numVerts; k++) c.push_back(conv(dv[size_t(s.firstVert + k)]));
            tessellate(int(i), c.data(), s.pw, s.ph, shaders[size_t(s.shader)].contents,
                shaders[size_t(s.shader)].surfaceFlags);
        }
        MapSurface& r = surfaces.back();
        r.numIndexes = u32(indexes.size()) - r.firstIndex;
        for (size_t k = base; k < verts.size(); k++) {
            r.mins = vmin(r.mins, verts[k].pos);
            r.maxs = vmax(r.maxs, verts[k].pos);
        }
    }
    // Lists that point outside of what the file has count as empty, and whole maps that cannot be walked through are refused.
    auto within = [](int first, int& n, size_t all) { if (first < 0 || n < 0 || size_t(first) + size_t(n) > all) n = 0; };
    for (int& s : leafSurfs_) if (size_t(s) >= surfaces.size()) { error = "bad leaf"; return false; }
    for (int& b : leafBrushes_) if (size_t(b) >= brushes_.size()) { error = "bad leaf"; return false; }
    for (auto& n : nodes_)
        for (int c : n.child)
            if (size_t(n.plane) >= planes_.size() || (c >= 0 ? size_t(c) >= nodes_.size() : size_t(-(c + 1)) >= leafs_.size())) {
                error = "bad node";
                return false;
            }
    for (auto& l : leafs_) {
        if (l.area > 255) l.area = -1;   // the server's list of closed doors has room for 256
        within(l.firstSurf, l.numSurfs, leafSurfs_.size());
        within(l.firstBrush, l.numBrushes, leafBrushes_.size());
        l.firstPatch = int(leafPatches_.size());
        for (int k = 0; k < l.numSurfs; k++) {
            int s = leafSurfs_[size_t(l.firstSurf + k)];
            if (surfPatch_[size_t(s)] >= 0) leafPatches_.push_back(surfPatch_[size_t(s)]);
        }
        l.numPatches = int(leafPatches_.size()) - l.firstPatch;
    }
    for (auto& m : view(L_MODELS, (DModel*)nullptr)) {
        models.push_back({
            {m.mins[0], m.mins[1], m.mins[2]},
            {m.maxs[0], m.maxs[1], m.maxs[2]},
            m.firstSurf,
            m.numSurfs,
            m.firstBrush,
            m.numBrushes
        });
        within(m.firstSurf, m.numSurfs, surfaces.size());
        within(m.firstBrush, m.numBrushes, brushes_.size());
        models.back().numSurfaces = m.numSurfs;
        models.back().numBrushes = m.numBrushes;
        // each inline model behaves like one leaf
        Leaf l{0, 0, 0, 0, int(leafBrushes_.size()), m.numBrushes, int(leafPatches_.size()), 0};
        if (models.size() > 1) {
            for (int k = 0; k < m.numBrushes; k++) leafBrushes_.push_back(m.firstBrush + k);
            for (int k = 0; k < m.numSurfs; k++)
                if (surfPatch_[size_t(m.firstSurf + k)] >= 0)
                    leafPatches_.push_back(surfPatch_[size_t(m.firstSurf + k)]);
            l.numPatches = int(leafPatches_.size()) - l.firstPatch;
        }
        modelLeafs_.push_back(l);
    }
    for (int i = 0; i < L[L_LMAPS].len / 49152; i++) {
        const u8* p = &d[size_t(L[L_LMAPS].ofs) + size_t(i) * 49152];
        lightmaps.emplace_back(p, p + 49152);
    }

    if (models.empty() || leafs_.empty()) { error = "map has no world"; return false; }
    // worldspawn may override the grid spacing
    Lexer lx(entities);
    std::string t, v;
    if (lx.next(t) && t == "{")
        while (lx.next(t) && t != "}" && lx.next(v))
            if (iequals(t, "gridsize")) sscanf(v.c_str(), "%f %f %f", &gridSize.x, &gridSize.y, &gridSize.z);
    for (int i = 0; i < 3; i++) {
        gridOrigin[i] = gridSize[i] * std::ceil(models[0].mins[i] / gridSize[i]);
        gridBounds[i] = int((gridSize[i] * std::floor(models[0].maxs[i] / gridSize[i]) - gridOrigin[i]) / gridSize[i])
            + 1;
    }
    if (i64(gridBounds[0]) * gridBounds[1] * gridBounds[2] * 8 == L[L_GRID].len)
        grid.assign(&d[size_t(L[L_GRID].ofs)], &d[size_t(L[L_GRID].ofs)] + L[L_GRID].len);
    if (L[L_VIS].len > 8) {
        i32 h[2];
        memcpy(h, &d[size_t(L[L_VIS].ofs)], 8);
        if (h[0] >= numClusters_ && h[1] >= (h[0] + 7) / 8 && i64(h[0]) * h[1] + 8 <= L[L_VIS].len) {   // or everything is visible
            numClusters_ = h[0];
            clusterBytes_ = h[1];
            vis_.assign(&d[size_t(L[L_VIS].ofs) + 8], &d[size_t(L[L_VIS].ofs) + 8] + size_t(h[0]) * size_t(h[1]));
        }
    }
    return true;
}

// ---- curves -----------------------------------------------------------------------------------
// Only for shots and other lines, which should end on the curve you see. Players: curve_hull.cpp.
void Map::addFacet(Vec3 a, Vec3 b, Vec3 c) {
    Vec3 n = cross(c - a, b - a);
    float len = length(n);
    if (len < 0.01f) return;
    n = n * (1 / len);
    Facet f{int(facetSides_.size()), 0, vmin(vmin(a, b), c), vmax(vmax(a, b), c)};
    auto add = [&](Vec3 pn, float pd) {
        for (int i = f.first; i < int(facetSides_.size()); i++)
            if (dot(facetSides_[size_t(i)].p.n, pn) > 0.99999f && std::fabs(facetSides_[size_t(i)].p.d - pd) < 0.02f)
                return;
        facetSides_.push_back({makePlane(pn, pd), 0});
    };
    add(n, dot(n, a));   // side 0 is always the visible face
    Vec3 p[3] = {a, b, c};
    Vec3 mid = (a + b + c) * (1 / 3.0f);
    for (int i = 0; i < 3; i++) {
        Vec3 en = normalize(cross(p[(i + 1) % 3] - p[i], n));
        float ed = dot(en, p[i]);
        if (dot(en, mid) > ed) { en = -en; ed = -ed; }
        add(en, ed);
    }
    add(-n, -dot(n, a));   // closes the hull; traceSides treats it specially
    f.count = int(facetSides_.size()) - f.first;
    facets_.push_back(f);
}

void Map::tessellate(int surf, const MapVertex* c, int w, int h, u32 contents, u32 flags) {
    // Every curve uses the same parametric subdivision, so shared edges line up exactly and
    // there are no LOD cracks or popping, unlike the retail renderer's distance-based LOD.
    constexpr int kSub = 8;
    const int sw = (w - 1) / 2, sh = (h - 1) / 2;
    auto grid = [&](int sub, std::vector<MapVertex>& out, int& ow, int& oh) {
        ow = sw * sub + 1;
        oh = sh * sub + 1;
        out.resize(size_t(ow) * size_t(oh));
        for (int y = 0; y < oh; y++)
            for (int x = 0; x < ow; x++) {
                int px = std::min(x / sub, sw - 1), py = std::min(y / sub, sh - 1);
                float u = float(x - px * sub) / float(sub), v = float(y - py * sub) / float(sub);
                const MapVertex* p = c + py * 2 * w + px * 2;
                MapVertex r[3];
                for (int i = 0; i < 3; i++) r[i] = bez(p[i * w], p[i * w + 1], p[i * w + 2], u);
                MapVertex q = bez(r[0], r[1], r[2], v);
                q.normal = normalize(q.normal);
                out[size_t(y * ow + x)] = q;
            }
    };
    std::vector<MapVertex> g;
    int gw, gh;
    grid(kSub, g, gw, gh);
    u32 base = u32(verts.size());
    verts.insert(verts.end(), g.begin(), g.end());
    for (int y = 0; y + 1 < gh; y++)
        for (int x = 0; x + 1 < gw; x++) {
            u32 a = base + u32(y * gw + x), b = a + 1, e = a + u32(gw), f = e + 1;
            for (u32 i : {a, e, b, b, e, f}) indexes.push_back(i);
        }
    if (!(contents & (MASK_PLAYERSOLID | MASK_SHOT))) return;
    float bend = 0;   // collision detail follows curvature
    for (int y = 0; y < h; y++)
        for (int x = 0; x + 2 < w; x += 2) {
            const MapVertex* p = c + y * w + x;
            bend = std::max(bend, length((p[0].pos + p[2].pos) * 0.5f - p[1].pos));
        }
    for (int x = 0; x < w; x++)
        for (int y = 0; y + 2 < h; y += 2) {
            const MapVertex* p = c + y * w + x;
            bend = std::max(bend, length((p[0].pos + p[2 * w].pos) * 0.5f - p[w].pos));
        }
    int cs = bend < 1 ? 1 : bend < 16 ? 2 : bend < 80 ? 4 : 8;
    std::vector<MapVertex> q;
    int qw, qh;
    grid(cs, q, qw, qh);
    Patch pt{contents, flags, int(facets_.size()), 0, 0, 0, {1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
    for (int y = 0; y + 1 < qh; y++)
        for (int x = 0; x + 1 < qw; x++) {
            Vec3 a = q[size_t(y * qw + x)].pos, b = q[size_t(y * qw + x + 1)].pos, e = q[size_t((y + 1) * qw + x)].pos,
                f = q[size_t((y + 1) * qw + x + 1)].pos;
            addFacet(a, e, b);
            addFacet(b, e, f);
        }
    pt.numFacets = int(facets_.size()) - pt.firstFacet;
    curveHull(c, w, h, pt);
    for (int i = 0; i < pt.numFacets + pt.numHulls; i++) {
        pt.mins = vmin(pt.mins, facets_[size_t(pt.firstFacet + i)].mins);
        pt.maxs = vmax(pt.maxs, facets_[size_t(pt.firstFacet + i)].maxs);
    }
    surfPatch_[size_t(surf)] = int(patches_.size());
    patches_.push_back(pt);
}

// ---- visibility ------------------------------------------------------------------------------------
int Map::leafAt(Vec3 p) const {
    int n = 0;
    if (nodes_.empty()) return 0;
    while (n >= 0) {
        const Node& nd = nodes_[size_t(n)];
        const Plane& pl = planes_[size_t(nd.plane)];
        n = nd.child[dot(p, pl.n) - pl.d < 0];
    }
    return -n - 1;
}

bool Map::clusterVisible(int from, int to) const {
    if (vis_.empty() || from < 0) return true;
    if (to < 0) return false;
    return vis_[size_t(from) * size_t(clusterBytes_) + size_t(to >> 3)] & (1 << (to & 7));
}

bool Map::boxVisibleClusters(Vec3 mn, Vec3 mx, std::vector<u8>& visMask) const {
    if (vis_.empty() || clusterBytes_ <= 0) { visMask.clear(); return false; }
    visMask.assign(size_t(clusterBytes_), 0);
    bool any = false;
    for (const auto& l : leafs_) {
        if (l.cluster < 0) continue;
        if (l.maxs.x < mn.x || l.mins.x > mx.x || l.maxs.y < mn.y || l.mins.y > mx.y || l.maxs.z < mn.z || l.mins.z > mx.z)
            continue;
        const u8* row = &vis_[size_t(l.cluster) * size_t(clusterBytes_)];
        for (int i = 0; i < clusterBytes_; i++) visMask[size_t(i)] |= row[i];
        any = true;
    }
    if (!any) visMask.clear();
    return any;
}

void Map::visibleSurfaces(int cluster, const u8* areamask, std::vector<u8>& out) const {
    out.assign(surfaces.size(), 0);
    for (auto& l : leafs_) {
        if (!clusterVisible(cluster, l.cluster)) continue;
        // set bits mean "closed off"
        if (areamask && l.area >= 0 && (areamask[l.area >> 3] & (1 << (l.area & 7)))) continue;
        for (int i = 0; i < l.numSurfs; i++) out[size_t(leafSurfs_[size_t(l.firstSurf + i)])] = 1;
    }
}

void Map::visibleSurfacesOrdered(Vec3 origin, const Vec3 frustumN[5], const float frustumD[5], int cluster,
    const u8* areamask, std::vector<u8>& mark, std::vector<int>& outOrder) const {
    mark.assign(surfaces.size(), 0);
    outOrder.clear();
    if (surfaces.empty() || leafs_.empty()) return;
    constexpr float kPad = 16.0f;   // conservative world-unit margin so deforming/curved surfaces never pop
    auto inFrustum = [&](Vec3 mn, Vec3 mx) {
        if (!frustumN || !frustumD) return true;
        for (int i = 0; i < 5; i++) {
            const Vec3& n = frustumN[i];
            const float x = n.x >= 0 ? mx.x : mn.x;
            const float y = n.y >= 0 ? mx.y : mn.y;
            const float z = n.z >= 0 ? mx.z : mn.z;
            if (n.x * x + n.y * y + n.z * z + frustumD[i] + kPad < 0) return false;
        }
        return true;
    };
    auto visitLeaf = [&](const Leaf& l) {
        if (!clusterVisible(cluster, l.cluster)) return;
        if (areamask && l.area >= 0 && (areamask[l.area >> 3] & (1 << (l.area & 7)))) return;
        if (!inFrustum(l.mins, l.maxs)) return;
        for (int i = 0; i < l.numSurfs; i++) {
            const int s = leafSurfs_[size_t(l.firstSurf + i)];
            if (mark[size_t(s)]) continue;
            const MapSurface& sf = surfaces[size_t(s)];
            if (!sf.numIndexes || !inFrustum(sf.mins, sf.maxs)) continue;
            mark[size_t(s)] = 1;
            outOrder.push_back(s);
        }
    };
    if (nodes_.empty()) {
        for (const auto& l : leafs_) visitLeaf(l);
        return;
    }
    int stack[1024];
    int sp = 0;
    stack[sp++] = 0;
    while (sp > 0) {
        const int idx = stack[--sp];
        if (idx < 0) {
            visitLeaf(leafs_[size_t(-idx - 1)]);
            continue;
        }
        const Node& nd = nodes_[size_t(idx)];
        if (!inFrustum(nd.mins, nd.maxs)) continue;
        const Plane& pl = planes_[size_t(nd.plane)];
        const float dist = pl.type < 3 ? origin[pl.type] - pl.d : dot(origin, pl.n) - pl.d;
        const int nearChild = dist < 0 ? 1 : 0;
        const int farChild = nearChild ^ 1;
        // LIFO stack: push far first so near is popped and visited first (exact front-to-back order).
        if (sp + 2 <= 1024) {
            stack[sp++] = nd.child[farChild];
            stack[sp++] = nd.child[nearChild];
        }
    }
}

// ---- swept collision --------------------------------------------------------------------------------
struct Map::Work {
    Vec3 start, end, mins, maxs, offsets[8], extents, amins, amaxs;
    bool isPoint, still;
    u32 mask;
    Trace tr;
    std::vector<u32>* seen;
    u32 stamp;
};
static constexpr float kClipEps = 0.125f;

void Map::traceSides(Work& w, const BrushSide* s, int n, u32 contents, u32 flags, bool facet) const {
    float enter = -1, leave = 1;
    const BrushSide* lead = nullptr;
    bool startOut = false, getOut = false;
    for (int i = 0; i < n; i++) {
        const Plane& p = s[i].p;
        float dist = p.d - (w.isPoint ? 0 : dot(w.offsets[p.signbits], p.n));
        if (facet && w.isPoint && i == n - 1) dist += 1.0f;   // one-sided surface with a shallow backing
        float d1 = dot(w.start, p.n) - dist, d2 = dot(w.end, p.n) - dist;
        if (d2 > 0) getOut = true;
        if (d1 > 0) startOut = true;
        if (d1 > 0 && (d2 >= kClipEps || d2 >= d1)) return;
        if (d1 <= 0 && d2 <= 0) continue;
        if (d1 > d2) {
            float f = std::max((d1 - kClipEps) / (d1 - d2), 0.0f);
            if (f > enter) { enter = f; lead = &s[i]; }
        } else
            leave = std::min(leave, std::min((d1 + kClipEps) / (d1 - d2), 1.0f));
    }
    if (!startOut) {
        if (facet && (w.isPoint || !w.still)) return;   // you can walk out of a curve, but not stand up in one
        w.tr.startsolid = true;
        if (!getOut) {
            w.tr.allsolid = true;
            w.tr.fraction = 0;
            w.tr.contents = contents;
        }
        return;
    }
    if (enter < leave && enter > -1 && enter < w.tr.fraction && lead) {
        if (facet && (lead == &s[n - 1] || (w.isPoint && dot(w.end - w.start, s[0].p.n) >= 0))) return;
        w.tr.fraction = std::max(enter, 0.0f);
        w.tr.plane = lead->p;
        w.tr.surfaceFlags = facet ? flags : lead->flags;
        w.tr.contents = contents;
    }
}

void Map::traceLeaf(Work& w, const Leaf& l) const {
    auto apart = [&](Vec3 mn, Vec3 mx) {
        return w.amins.x > mx.x + 1 || w.amins.y > mx.y + 1 || w.amins.z > mx.z + 1 || w.amaxs.x < mn.x - 1
            || w.amaxs.y < mn.y - 1 || w.amaxs.z < mn.z - 1;
    };
    for (int i = 0; i < l.numBrushes; i++) {
        size_t bi = size_t(leafBrushes_[size_t(l.firstBrush + i)]);
        if ((*w.seen)[bi] == w.stamp) continue;
        (*w.seen)[bi] = w.stamp;
        const Brush& b = brushes_[bi];
        if (!(b.contents & w.mask) || apart(b.mins, b.maxs)) continue;
        traceSides(w, &sides_[size_t(b.first)], b.count, b.contents, b.flags, false);
        if (w.tr.fraction == 0) return;
    }
    for (int i = 0; i < l.numPatches; i++) {
        size_t pi = size_t(leafPatches_[size_t(l.firstPatch + i)]);
        if ((*w.seen)[brushes_.size() + pi] == w.stamp) continue;
        (*w.seen)[brushes_.size() + pi] = w.stamp;
        const Patch& p = patches_[pi];
        if (!(p.contents & w.mask) || apart(p.mins, p.maxs)) continue;
        for (int k = 0, first = w.isPoint ? p.firstFacet : p.firstHull; k < (w.isPoint ? p.numFacets : p.numHulls); k++) {
            const Facet& f = facets_[size_t(first + k)];
            if (apart(f.mins, f.maxs)) continue;
            traceSides(w, &facetSides_[size_t(f.first)], f.count, p.contents, p.flags, true);
            if (w.tr.fraction == 0) return;
        }
    }
}

void Map::traceNode(Work& w, int num, float p1f, float p2f, Vec3 p1, Vec3 p2) const {
    if (w.tr.fraction <= p1f) return;
    if (num < 0) { traceLeaf(w, leafs_[size_t(-num - 1)]); return; }
    const Node& n = nodes_[size_t(num)];
    const Plane& p = planes_[size_t(n.plane)];
    float t1, t2, offset;
    if (p.type < 3) {
        t1 = p1[p.type] - p.d;
        t2 = p2[p.type] - p.d;
        offset = w.extents[p.type];
    } else {
        t1 = dot(p.n, p1) - p.d;
        t2 = dot(p.n, p2) - p.d;
        offset = w.isPoint ? 0 : 2048;
    }
    if (t1 >= offset + 1 && t2 >= offset + 1) { traceNode(w, n.child[0], p1f, p2f, p1, p2); return; }
    if (t1 < -offset - 1 && t2 < -offset - 1) { traceNode(w, n.child[1], p1f, p2f, p1, p2); return; }
    int side;
    float f1, f2;
    if (t1 < t2) {
        float id = 1 / (t1 - t2);
        side = 1;
        f2 = (t1 + offset + kClipEps) * id;
        f1 = (t1 - offset + kClipEps) * id;
    } else if (t1 > t2) {
        float id = 1 / (t1 - t2);
        side = 0;
        f2 = (t1 - offset - kClipEps) * id;
        f1 = (t1 + offset + kClipEps) * id;
    } else {
        side = 0;
        f1 = 1;
        f2 = 0;
    }
    f1 = std::clamp(f1, 0.0f, 1.0f);
    f2 = std::clamp(f2, 0.0f, 1.0f);
    traceNode(w, n.child[side], p1f, p1f + (p2f - p1f) * f1, p1, p1 + (p2 - p1) * f1);
    traceNode(w, n.child[side ^ 1], p1f + (p2f - p1f) * f2, p2f, p1 + (p2 - p1) * f2, p2);
}

void Map::trace(Trace& out, Vec3 start, Vec3 end, Vec3 mins, Vec3 maxs, u32 mask, int model) const {
    static thread_local std::vector<u32> seen;
    static thread_local u32 stamp = 0;
    size_t need = brushes_.size() + patches_.size();
    if (seen.size() < need || ++stamp == 0) { seen.assign(need, 0); stamp = 1; }
    Work w;
    w.seen = &seen;
    w.stamp = stamp;
    w.mask = mask;
    // Centre the box on the sweep so the plane offsets are symmetric.
    Vec3 off = (mins + maxs) * 0.5f, half = maxs - off;
    w.start = start + off;
    w.end = end + off;
    w.mins = -half;
    w.maxs = half;
    w.extents = half;
    w.isPoint = half.x == 0 && half.y == 0 && half.z == 0;
    w.still = start == end;
    for (int i = 0; i < 8; i++)
        w.offsets[i] = {i & 1 ? half.x : -half.x, i & 2 ? half.y : -half.y, i & 4 ? half.z : -half.z};
    w.amins = vmin(w.start, w.end) - half;
    w.amaxs = vmax(w.start, w.end) + half;
    if (model > 0) {
        if (size_t(model) < modelLeafs_.size()) traceLeaf(w, modelLeafs_[size_t(model)]);
    } else if (!nodes_.empty())
        traceNode(w, 0, 0, 1, w.start, w.end);
    out = w.tr;
    out.endpos = out.fraction == 1 ? end : start + (end - start) * out.fraction;
    out.entityNum = out.fraction < 1 || out.startsolid ? 1022 : 1023;
}

u32 Map::pointContents(Vec3 p, int model) const {
    const Leaf& l = model > 0 ? modelLeafs_[size_t(model)] : leafs_[size_t(leafAt(p))];
    u32 c = 0;
    for (int i = 0; i < l.numBrushes; i++) {
        const Brush& b = brushes_[size_t(leafBrushes_[size_t(l.firstBrush + i)])];
        bool in = true;
        for (int k = 0; k < b.count && in; k++) {
            const Plane& pl = sides_[size_t(b.first + k)].p;
            in = dot(p, pl.n) <= pl.d;
        }
        if (in) c |= b.contents;
    }
    return c;
}

void Map::traceBox(Trace& out, Vec3 start, Vec3 end, Vec3 mins, Vec3 maxs, Vec3 bmins, Vec3 bmaxs, u32 contents) {
    Vec3 lo = bmins - maxs, hi = bmaxs - mins, d = end - start;
    float enter = -1, leave = 1;
    int axis = -1;
    bool startOut = false, getOut = false, neg = false;
    for (int i = 0; i < 6; i++) {
        int a = i >> 1;
        bool n = i & 1;
        float d1 = n ? lo[a] - start[a] : start[a] - hi[a], d2 = n ? lo[a] - end[a] : end[a] - hi[a];
        if (d2 > 0) getOut = true;
        if (d1 > 0) startOut = true;
        if (d1 > 0 && (d2 >= kClipEps || d2 >= d1)) return;
        if (d1 <= 0 && d2 <= 0) continue;
        if (d1 > d2) {
            float f = std::max((d1 - kClipEps) / (d1 - d2), 0.0f);
            if (f > enter) {
                enter = f;
                axis = a;
                neg = n;
            }
        } else
            leave = std::min(leave, std::min((d1 + kClipEps) / (d1 - d2), 1.0f));
    }
    if (!startOut) {
        out.startsolid = true;
        if (!getOut) {
            out.allsolid = true;
            out.fraction = 0;
            out.endpos = start;
            out.contents = contents;
        }
        return;
    }
    if (enter < leave && enter > -1 && enter < out.fraction && axis >= 0) {
        out.fraction = enter;
        out.endpos = start + d * enter;
        out.contents = contents;
        out.surfaceFlags = 0;
        Vec3 n;
        n[axis] = neg ? -1.0f : 1.0f;
        out.plane = makePlane(n, neg ? -bmins[axis] : bmaxs[axis]);
    }
}
