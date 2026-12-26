#include "ui/logo.h"
#include <cmath>
#include <cstdio>

namespace {
    struct Outline { std::vector<Vec2> p; };
    struct Ink { float r, g, b; };
    struct Shape { std::vector<Outline> add, cut; Ink ink; float lean = 0, x = 0, y = 0, k = 1; };
    constexpr Ink kWhite{0.97f, 0.973f, 0.98f}, kOrange{1, 0.376f, 0.133f}, kDark{0.043f, 0.051f, 0.067f};
    // the letters are 100 high; upright strokes, level strokes, cut corners, how far everything leans to the right
    constexpr float kUp = 24, kLevel = 20, kCut = 17, kLean = 0.17f;

    float distance(const Outline& s, float x, float y) {   // below 0 inside
        float d = 1e9f;
        bool in = false;
        for (size_t i = 0, j = s.p.size() - 1; i < s.p.size(); j = i++) {
            const Vec2 a = s.p[i], b = s.p[j];
            const float ex = b.x - a.x, ey = b.y - a.y, wx = x - a.x, wy = y - a.y,
                k = std::clamp((wx * ex + wy * ey) / std::max(ex * ex + ey * ey, 1e-9f), 0.0f, 1.0f);
            d = std::min(d, std::hypot(wx - ex * k, wy - ey * k));
            if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x) in = !in;
        }
        return in ? -d : d;
    }

    Outline box(float x, float y, float w, float h) { return {{{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}}; }
    Outline eight(float x, float y, float w, float h, float c) {
        return {{{x, y + c}, {x + c, y}, {x + w - c, y}, {x + w, y + c}, {x + w, y + h - c}, {x + w - c, y + h}, {x + c, y + h}, {x, y + h - c}}};
    }

    // The Q: eight corners, and a stroke that keeps its distance.
    void sign(std::vector<Shape>& v, Ink letter, Ink stroke, float gap, float x, float y, float k) {
        Shape q{{eight(0, 0, 98, 100, 27)}, {eight(kUp, kLevel, 98 - 2 * kUp, 100 - 2 * kLevel, 14)}, letter, kLean, x, y, k};
        const float gx = gap * 1.16f;   // measured along the line, not across
        // the ring ends level above it, and along it below: nothing thin is left standing beside it
        q.cut.push_back({{{52 - gx - gap * 0.55f, 56 - gap}, {130, 56 - gap}, {130, 154}, {105 - gx, 154}}});
        v.push_back(q);
        v.push_back({{{{{52, 56}, {80, 56}, {113, 117}, {85, 117}}}}, {}, stroke, kLean, x, y, k});
    }

    Image paint(const std::vector<Shape>& v, int w, int h, float scale, float ox, float oy) {
        Image im;
        im.w = w;
        im.h = h;
        im.hasAlpha = true;
        im.rgba.assign(size_t(w) * size_t(h) * 4, 0);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                float c[4] = {};
                for (auto& s : v) {
                    const float uy = ((float(y) + 0.5f - oy) / scale - s.y) / s.k;
                    const float ux = ((float(x) + 0.5f - ox) / scale - s.x) / s.k + (uy - 100) * s.lean;
                    float d = 1e9f;
                    for (auto& p : s.add) d = std::min(d, distance(p, ux, uy));
                    for (auto& p : s.cut) d = std::max(d, -distance(p, ux, uy));
                    const float a = std::clamp(0.5f - d * scale * s.k, 0.0f, 1.0f), keep = 1 - a;
                    c[0] = s.ink.r * a + c[0] * keep;
                    c[1] = s.ink.g * a + c[1] * keep;
                    c[2] = s.ink.b * a + c[2] * keep;
                    c[3] = a + c[3] * keep;
                }
                u8* o = &im.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
                for (int k = 0; k < 3; k++) o[k] = u8(std::clamp(c[3] > 0 ? c[k] / c[3] : 1.0f, 0.0f, 1.0f) * 255 + 0.5f);
                o[3] = u8(c[3] * 255 + 0.5f);
            }
        return im;
    }
}

Image drawLogo(int height) {
    std::vector<Shape> v;
    sign(v, kWhite, kOrange, 7, 0, 0, 1);
    constexpr float F = 60, U = kUp, L = kLevel, C = kCut;
    const Outline top{{{-F, C + F}, {-F, -F}, {C + F, -F}}}, bottom{{{-F, 100 - C - F}, {-F, 100 + F}, {C + F, 100 + F}}};   // cut corners
    float x = 98 + 15;
    auto letter = [&](std::vector<Outline> add, std::vector<Outline> cut, float next) {
        v.push_back({std::move(add), std::move(cut), kWhite, kLean, x, 0, 1});
        x += next;
    };
    letter({box(0, 0, U, 100), box(0, 100 - L, 66, L)}, {bottom}, 66 + 11);
    letter({box(0, 0, U, 100), box(68, 0, U, 100), {{{0, 0}, {28, 0}, {92, 100}, {64, 100}}}}, {}, 92 + 15);
    letter({box(0, 0, U, 100), box(0, 0, 70, L), box(0, 40, 63, L), box(0, 100 - L, 70, L)}, {top, bottom}, 70 + 6);
    letter({{{{0, 0}, {30, 0}, {95, 100}, {65, 100}}}, {{{65, 0}, {95, 0}, {30, 100}, {0, 100}}}}, {}, 95 + 2);
    letter({box(0, 0, 84, L), box(42 - U / 2, 0, U, 100)}, {}, 84);
    const float s = float(height) / 100;
    return paint(v, int(std::ceil((x + 100 * kLean + 4) * s)) + 2, int(std::ceil(118 * s)) + 2, s, 1, 1);
}

Image drawIcon(int size) {
    std::vector<Shape> v;
    v.push_back({{{{{0, 0}, {100, 0}, {100, 76}, {76, 100}, {0, 100}}}}, {}, kOrange, 0, 0, 0, 1});
    sign(v, kDark, kDark, size < 40 ? 11 : 8.5f, 11, 14, 0.68f);
    return paint(v, size, size, float(size) / 100, 0, 0);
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
