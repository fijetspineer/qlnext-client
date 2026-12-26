// Reads the whole retail archive: every file, image, map and material, plus collision checks.
#include "map/bsp.h"
#include "render/material.h"
#include <set>

int main() {
    std::string ql = findQuakeLive();
    if (ql.empty()) { puts("Quake Live install not found"); return 2; }
    int fails = 0;
    Vfs fs;
    i64 t = nowNs();
    fs.mountDir(ql + "/baseq3");
    logf("mounted %zu files in %.1f ms", fs.fileCount(), nsToMs(nowNs() - t));

    auto all = fs.list("", "");
    std::atomic<int> bad{0}, badImg{0}, imgs{0};
    std::atomic<i64> bytes{0};
    t = nowNs();
    jobs().parallelFor(int(all.size()), [&](int i) {
        Bytes b;
        auto& n = all[size_t(i)];
        if (!fs.read(n, b)) {
            bad++;
            logf("  unreadable: %s", n.c_str());
            return;
        }
        bytes += i64(b.size());
        if (n.ends_with(".jpg") || n.ends_with(".png") || n.ends_with(".tga")) {
            Image im;
            imgs++;
            if (!decodeImage(b, n, im)) {
                if (badImg++ < 8) logf("  undecodable: %s", n.c_str());
            }
        }
    });
    double ms = nsToMs(nowNs() - t);
    logf("%s %zu files, %lld MB, %d images decoded in %.0f ms on %d threads (%d unreadable, %d bad images)",
        bad ? "FAIL" : "ok  ", all.size(), (long long)(bytes >> 20), imgs.load(), ms, jobs().threads(), bad.load(),
        badImg.load());
    fails += bad != 0;

    MaterialLib lib;
    t = nowNs();
    lib.loadScripts(fs);
    logf("%zu material scripts indexed in %.1f ms", lib.scriptCount(), nsToMs(nowNs() - t));

    auto maps = fs.list("maps/", ".bsp");
    std::atomic<int> mapFail{0}, spawnBad{0}, spawns{0}, facetsWrong{0};
    std::mutex mu;
    std::set<std::string> missing;
    t = nowNs();
    jobs().parallelFor(int(maps.size()), [&](int i) {
        Map m;
        if (!m.load(fs, maps[size_t(i)])) {
            mapFail++;
            logf("  FAIL %s: %s", maps[size_t(i)].c_str(), m.error.c_str());
            return;
        }
        // Triangle winding must agree with stored normals, otherwise curves collide inside out.
        int agree = 0, against = 0;
        for (auto& s : m.surfaces)
            if (s.type == 2)
                for (u32 k = s.firstIndex; k + 2 < s.firstIndex + s.numIndexes; k += 3) {
                    auto &a = m.verts[m.indexes[k]], &b = m.verts[m.indexes[k + 1]], &c = m.verts[m.indexes[k + 2]];
                    float d = dot(cross(c.pos - a.pos, b.pos - a.pos), a.normal + b.normal + c.normal);
                    if (d > 0.01f)
                        agree++;
                    else if (d < -0.01f)
                        against++;
                }
        if (against > agree) {
            facetsWrong++;
            logf("  curve winding disagrees in %s (%d vs %d)", maps[size_t(i)].c_str(), agree, against);
        }
        // Every player spawn must be clear and have a floor below it.
        Lexer lx(m.entities);
        std::string k, v, cls, org;
        while (lx.next(k)) {
            if (k == "{") {
                cls.clear();
                org.clear();
                continue;
            }
            if (k == "}") {
                if (cls == "info_player_deathmatch" && !org.empty()) {
                    Vec3 p;
                    sscanf(org.c_str(), "%f %f %f", &p.x, &p.y, &p.z);
                    p.z += 9;
                    Trace tr;
                    spawns++;
                    m.trace(tr, p, p - Vec3{0, 0, 4096}, {-15, -15, -24}, {15, 15, 32}, MASK_PLAYERSOLID);
                    if (tr.startsolid || tr.fraction == 1) spawnBad++;
                }
                continue;
            }
            if (!lx.next(v)) break;
            if (k == "classname")
                cls = v;
            else if (k == "origin")
                org = v;
        }
        std::set<std::string> miss;
        for (auto& s : m.surfaces) {
            Material mt = lib.compile(fs, m.shaders[size_t(s.shader)].name,
                s.lightmap >= 0 ? Surface::Lightmapped : Surface::VertexLit);
            for (auto& st : mt.stages) for (auto& im : st.images) if (resolveImage(fs, im).empty()) miss.insert(im);
        }
        std::lock_guard l(mu);
        missing.insert(miss.begin(), miss.end());
    });
    logf("%s %zu maps in %.0f ms: %d failed, %d with inverted curves, %d/%d spawns blocked or floorless, "
        "%zu missing textures", mapFail || facetsWrong ? "FAIL" : "ok  ", maps.size(), nsToMs(nowNs() - t),
        mapFail.load(), facetsWrong.load(), spawnBad.load(), spawns.load(), missing.size());
    int shown = 0;
    for (auto& s : missing) {
        if (shown++ >= 12) break;
        logf("  missing %s", s.c_str());
    }
    fails += mapFail != 0 || facetsWrong != 0 || spawnBad > spawns / 50;

    Map m;
    if (!m.load(fs, "maps/campgrounds.bsp")) return 1;
    u32 rng = 99;
    auto rnd = [&] {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return float(rng >> 8) / 16777216.0f;
    };
    Vec3 mn = m.models[0].mins, sz = m.models[0].maxs - mn;
    int hits = 0, inside = 0, grazing = 0, behind = 0;
    // Curves only stop what comes from the side you see, in the game as well.
    auto fromBehind = [&](Vec3 from, Vec3 at) {
        float best = 1e9f;
        bool back = false;
        for (auto& s : m.surfaces) {
            if (s.type != 2 || s.mins.x > at.x + 16 || s.mins.y > at.y + 16 || s.mins.z > at.z + 33 || s.maxs.x < at.x - 16
                || s.maxs.y < at.y - 16 || s.maxs.z < at.z - 25)
                continue;
            for (u32 k = 0; k < s.numIndexes; k++) {
                const MapVertex& v = m.verts[m.indexes[s.firstIndex + k]];
                if (const float d = length(v.pos - at); d < best) { best = d; back = dot(from - v.pos, v.normal) < 0; }
            }
        }
        return back;
    };
    float worst = 0;
    constexpr int N = 200000;
    std::vector<std::array<Vec3, 2>> rays;
    for (int i = 0; i < N; i++) {
        Vec3 a{mn.x + rnd() * sz.x, mn.y + rnd() * sz.y, mn.z + rnd() * sz.z};
        rays.push_back({a, a + Vec3{rnd() * 400 - 200, rnd() * 400 - 200, rnd() * 400 - 200}});
    }
    t = nowNs();
    for (auto& r : rays) {
        Trace tr;
        m.trace(tr, r[0], r[1], {-15, -15, -24}, {15, 15, 32}, MASK_PLAYERSOLID);
        hits += tr.fraction < 1 && !tr.startsolid;
    }
    double per = double(nowNs() - t) / N;
    for (auto& r : rays) {
        Trace tr, back;
        m.trace(tr, r[0], r[1], {-15, -15, -24}, {15, 15, 32}, MASK_PLAYERSOLID);
        if (tr.startsolid || tr.fraction == 1) continue;
        m.trace(back, r[0], r[0], {-15, -15, -24}, {15, 15, 32}, MASK_PLAYERSOLID);
        if (back.startsolid) continue;
        m.trace(back, tr.endpos, tr.endpos, {-15, -15, -24}, {15, 15, 32}, MASK_PLAYERSOLID);
        if (!back.startsolid) continue;
        // Overlap up to the clip epsilon is inherent to the algorithm (and to the server); deeper is a bug.
        float depth = 0;
        for (float s = 0.01f; s < 8; s += 0.01f) {
            Trace k;
            Vec3 e{s, s, s};
            m.trace(k, tr.endpos, tr.endpos, Vec3{-15, -15, -24} + e, Vec3{15, 15, 32} - e, MASK_PLAYERSOLID);
            if (!k.startsolid) break;
            depth = s;
        }
        if (depth > 0.13f && fromBehind(r[0], tr.endpos)) { behind++; continue; }
        worst = std::max(worst, depth);
        (depth > 0.13f ? inside : grazing)++;
    }
    logf("%s collision: %.0f ns per player sweep, %d hits, %d ended inside a wall, %d within the clip "
        "epsilon (worst overlap %.2f units), %d came from behind a curve", inside ? "FAIL" : "ok  ", per, hits, inside, grazing,
        double(worst), behind);
    fails += inside != 0;

    // Whoever a curve has stopped stays stopped. Not told by this: whether it stops them where the game's own curve does.
    Map curved;
    int spots = 0, passed = 0;
    if (curved.load(fs, "maps/leviathan.bsp"))
        for (auto& s : curved.surfaces) {
            if (s.type != 2 || !(curved.shaders[size_t(s.shader)].contents & CONTENTS_SOLID) || s.maxs.z - s.mins.z < 56) continue;
            for (u32 k = 0; k < s.numIndexes; k += 111) {
                const MapVertex& v = curved.verts[curved.indexes[s.firstIndex + k]];
                if (std::fabs(v.normal.z) > 0.1f) continue;
                const Vec3 n = normalize({v.normal.x, v.normal.y, 0}), a{v.pos.x + n.x * 44, v.pos.y + n.y * 44, (s.mins.z + s.maxs.z) / 2};
                Trace tr, on;
                curved.trace(tr, a, a - n * 60, {-15, -15, -24}, {15, 15, 32}, MASK_PLAYERSOLID);
                if (tr.startsolid || tr.fraction == 1) continue;
                spots++;
                curved.trace(on, tr.endpos, tr.endpos - n * 16, {-15, -15, -24}, {15, 15, 32}, MASK_PLAYERSOLID);
                passed += on.fraction > 0.05f;
            }
        }
    logf("%s curves: a player pressed against them stays outside at %d of %d places", passed ? "FAIL" : "ok  ", spots - passed, spots);
    fails += passed != 0;
    logf(fails ? "ASSETS: %d FAILED" : "ASSETS: all passed", fails);
    return fails != 0;
}
