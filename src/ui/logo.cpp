#include "ui/logo.h"
#include "render/typeface.h"
#include <cmath>
#include <cstdio>

namespace {
    using Outline = std::vector<Vec2>;

    float distance(const Outline& s, float x, float y) {   // below 0 inside
        float d = 1e9f;
        bool in = false;
        for (size_t i = 0, j = s.size() - 1; i < s.size(); j = i++) {
            const Vec2 a = s[i], b = s[j];
            const float ex = b.x - a.x, ey = b.y - a.y, wx = x - a.x, wy = y - a.y,
                k = std::clamp((wx * ex + wy * ey) / std::max(ex * ex + ey * ey, 1e-9f), 0.0f, 1.0f);
            d = std::min(d, std::hypot(wx - ex * k, wy - ey * k));
            if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x) in = !in;
        }
        return in ? -d : d;
    }
}

Image drawIcon(int size) {   // bone on red; the plate ends in the cut of the stroke
    const auto ring = faceOutline(0xE000), stroke = faceOutline(0xE001);
    struct Shape { const Outline* o; float r, g, b; };
    const Outline plate{{0, 0}, {100, 0}, {100, 52}, {74, 100}, {0, 100}};
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (auto* l : {&ring, &stroke}) for (auto& o : *l) for (auto& p : o) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
    const float k = 68 / (y1 - y0), ox = 13 - x0 * k, oy = 84 + y0 * k;
    std::vector<Outline> own;
    for (auto* l : {&ring, &stroke}) for (auto& o : *l) { own.emplace_back(); for (auto& p : o) own.back().push_back({ox + p.x * k, oy - p.y * k}); }
    Image im;
    im.w = im.h = size;
    im.hasAlpha = true;
    im.rgba.assign(size_t(size) * size_t(size) * 4, 0);
    const float s = float(size) / 100;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            const float px = (float(x) + 0.5f) / s, py = (float(y) + 0.5f) / s, a = std::clamp(0.5f - distance(plate, px, py) * s, 0.0f, 1.0f);
            float in = 0;
            for (auto& o : own) in = std::max(in, std::clamp(0.5f - distance(o, px, py) * s + (size < 40 ? 0.15f : 0.0f), 0.0f, 1.0f));
            u8* q = &im.rgba[(size_t(y) * size_t(size) + size_t(x)) * 4];
            const float red[3] = {224, 28, 18}, bone[3] = {244, 240, 232};
            for (int c = 0; c < 3; c++) q[c] = u8(red[c] + (bone[c] - red[c]) * in + 0.5f);
            q[3] = u8(a * 255 + 0.5f);
        }
    return im;
}

bool saveIcon(const std::string& path) {
    Bytes o;
    auto put = [&](u32 v, int n) { for (int i = 0; i < n; i++) o.push_back(u8(v >> (8 * i))); };
    const int sizes[] = {16, 20, 24, 32, 40, 48, 64, 96, 128, 256};
    const int n = int(std::size(sizes));
    put(0, 2);
    put(1, 2);
    put(u32(n), 2);
    std::vector<Bytes> data;
    u32 at = u32(6 + 16 * n);
    for (int s : sizes) {
        const Image im = drawIcon(s);
        Bytes d;
        auto add = [&](u32 v, int k) { for (int i = 0; i < k; i++) d.push_back(u8(v >> (8 * i))); };
        const u32 mask = u32((s + 31) / 32 * 4 * s);
        if (s >= 96) {   // the large ones packed
            const std::string t = path + ".part";
            savePng(t, s, s, im.rgba.data(), true);
            if (FILE* f = fopen(t.c_str(), "rb")) {
                fseek(f, 0, SEEK_END);
                d.resize(size_t(ftell(f)));
                rewind(f);
                d.resize(fread(d.data(), 1, d.size(), f));
                fclose(f);
            }
            remove(t.c_str());
        } else {
            add(40, 4); add(u32(s), 4); add(u32(s * 2), 4); add(1, 2); add(32, 2); add(0, 4); add(u32(s * s * 4) + mask, 4); add(0, 4); add(0, 4); add(0, 4); add(0, 4);
            for (int y = s - 1; y >= 0; y--)
                for (int x = 0; x < s; x++) {
                    const u8* p = &im.rgba[(size_t(y) * size_t(s) + size_t(x)) * 4];
                    d.push_back(p[2]);
                    d.push_back(p[1]);
                    d.push_back(p[0]);
                    d.push_back(p[3]);
                }
            d.resize(d.size() + mask);
        }
        put(u32(s & 255), 1); put(u32(s & 255), 1); put(0, 2); put(1, 2); put(32, 2); put(u32(d.size()), 4); put(at, 4);
        at += u32(d.size());
        data.push_back(std::move(d));
    }
    for (auto& d : data) o.insert(o.end(), d.begin(), d.end());
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    const bool ok = fwrite(o.data(), 1, o.size(), f) == o.size();
    return !fclose(f) && ok;
}
