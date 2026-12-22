#include "render/texture_work.h"

namespace {
    struct Px { float r, g, b, a; };
    inline Px operator+(Px a, Px b) { return {a.r + b.r, a.g + b.g, a.b + b.b, a.a + b.a}; }
    inline Px operator*(Px a, float s) { return {a.r * s, a.g * s, a.b * s, a.a * s}; }
    inline float luma(Px p) { return p.r * 0.299f + p.g * 0.587f + p.b * 0.114f; }
    inline u8 q(float v) { return u8(std::clamp(v + 0.5f, 0.0f, 255.0f)); }

    struct Sampler {
        const Image& im;
        bool wrap;
        int fold(int v, int n) const { return wrap ? ((v % n) + n) % n : std::clamp(v, 0, n - 1); }

        Px at(int x, int y) const {
            const u8* p = &im.rgba[(size_t(fold(y, im.h)) * size_t(im.w) + size_t(fold(x, im.w))) * 4];
            return {float(p[0]), float(p[1]), float(p[2]), float(p[3])};
        }
    };

    const std::array<float, 256>& toLinear() {
        static const auto t = [] {
            std::array<float, 256> a;
            for (int i = 0; i < 256; i++) a[size_t(i)] = std::pow(float(i) / 255, 2.2f);
            return a;
        }();
        return t;
    }

    const std::array<u8, 4097>& toGamma() {
        static const auto t = [] {
            std::array<u8, 4097> a;
            for (int i = 0; i <= 4096; i++) a[size_t(i)] = q(std::pow(float(i) / 4096, 1 / 2.2f) * 255);
            return a;
        }();
        return t;
    }
}

Image upscale2x(const Image& in, bool wrap) {
    Image o;
    o.w = in.w * 2;
    o.h = in.h * 2;
    o.hasAlpha = in.hasAlpha;
    o.rgba.resize(size_t(o.w) * size_t(o.h) * 4);
    Sampler s{in, wrap};
    auto clampTo = [](Px v, const Px* n, int count) {
        Px lo = n[0], hi = n[0];
        for (int i = 1; i < count; i++) {
            lo = {std::min(lo.r, n[i].r), std::min(lo.g, n[i].g), std::min(lo.b, n[i].b), std::min(lo.a, n[i].a)};
            hi = {std::max(hi.r, n[i].r), std::max(hi.g, n[i].g), std::max(hi.b, n[i].b), std::max(hi.a, n[i].a)};
        }
        return Px{std::clamp(v.r, lo.r, hi.r), std::clamp(v.g, lo.g, hi.g), std::clamp(v.b, lo.b, hi.b),
            std::clamp(v.a, lo.a, hi.a)};
    };
    // Output texel centres sit at +-1/4 of a source texel: cubic weights for t = 0.25 and 0.75.
    static const float w25[4] = {-0.0703125f, 0.8671875f, 0.2265625f, -0.0234375f};
    for (int y = 0; y < o.h; y++)
        for (int x = 0; x < o.w; x++) {
            // even texels sit at t = 0.75 of the previous pair
            int bx = (x - 1) >> 1, by = (y - 1) >> 1;
            bool fx = !(x & 1), fy = !(y & 1);
            Px n[4][4];
            for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) n[j][i] = s.at(bx - 1 + i, by - 1 + j);
            Px c{0, 0, 0, 0};
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) c = c + n[j][i] * ((fx ? w25[3 - i] : w25[i]) * (fy ? w25[3 - j] : w25[j]));
            // Where one diagonal is clearly smoother than the other, an edge runs along it: follow it instead of
            // stair-stepping.
            float d1 = std::fabs(luma(n[1][1]) - luma(n[2][2])) + 0.5f
                * (std::fabs(luma(n[0][1]) - luma(n[1][2])) + std::fabs(luma(n[1][0]) - luma(n[2][1])));
            float d2 = std::fabs(luma(n[1][2]) - luma(n[2][1])) + 0.5f
                * (std::fabs(luma(n[0][2]) - luma(n[1][1])) + std::fabs(luma(n[1][3]) - luma(n[2][2])));
            float bias = (d1 - d2) / (d1 + d2 + 24);
            if (std::fabs(bias) > 0.25f) {
                Px e = bias > 0 ? (n[1][2] + n[2][1]) * 0.5f : (n[1][1] + n[2][2]) * 0.5f;
                float k = std::min((std::fabs(bias) - 0.25f) * 0.9f, 0.5f);
                c = c * (1 - k) + e * k;
            }
            Px blur = (n[1][1] + n[1][2] + n[2][1] + n[2][2]) * 0.25f;
            c = c + (c + blur * -1.0f) * 0.12f;
            // never overshoot: sharpening without halos
            Px near4[4] = {n[1][1], n[1][2], n[2][1], n[2][2]};
            Px k = clampTo(c, near4, 4);
            c = c * 0.45f + k * 0.55f;
            u8* p = &o.rgba[(size_t(y) * size_t(o.w) + size_t(x)) * 4];
            p[0] = q(c.r);
            p[1] = q(c.g);
            p[2] = q(c.b);
            p[3] = in.hasAlpha ? q(c.a) : 255;
        }
    return o;
}

Image deriveSurface(const Image& a) {
    const int w = a.w, h = a.h;
    const size_t n = size_t(w) * size_t(h);
    std::vector<float> lum(n), wide(n), tmp(n);
    for (size_t i = 0; i < n; i++)
        lum[i] = (a.rgba[i * 4] * 0.299f + a.rgba[i * 4 + 1] * 0.587f + a.rgba[i * 4 + 2] * 0.114f) / 255;
    auto W = [](int v, int m) { return ((v % m) + m) % m; };
    const int r = std::max(2, std::min(w, h) / 32);   // remove large painted shading; it is colour, not shape
    for (int y = 0; y < h; y++) {
        float sum = 0;
        for (int i = -r; i <= r; i++) sum += lum[size_t(y * w + W(i, w))];
        for (int x = 0; x < w; x++) {
            tmp[size_t(y * w + x)] = sum / float(2 * r + 1);
            sum += lum[size_t(y * w + W(x + r + 1, w))] - lum[size_t(y * w + W(x - r, w))];
        }
    }
    for (int x = 0; x < w; x++) {
        float sum = 0;
        for (int i = -r; i <= r; i++) sum += tmp[size_t(W(i, h) * w + x)];
        for (int y = 0; y < h; y++) {
            wide[size_t(y * w + x)] = sum / float(2 * r + 1);
            sum += tmp[size_t(W(y + r + 1, h) * w + x)] - tmp[size_t(W(y - r, h) * w + x)];
        }
    }
    // compress so single bright texels do not spike
    std::vector<float> ht(n);
    for (size_t i = 0; i < n; i++) { float d = lum[i] - wide[i]; ht[i] = d / (0.18f + std::fabs(d)) * 0.5f; }
    Image o;
    o.w = w;
    o.h = h;
    o.rgba.resize(n * 4);
    const float k = 0.7f * float(std::min(w, h)) / 512.0f + 0.35f;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            auto H = [&](int dx, int dy) { return ht[size_t(W(y + dy, h) * w + W(x + dx, w))]; };
            float gx = (H(1, -1) + 2 * H(1, 0) + H(1, 1) - H(-1, -1) - 2 * H(-1, 0) - H(-1, 1)) * 0.25f,
                gy = (H(-1, 1) + 2 * H(0, 1) + H(1, 1) - H(-1, -1) - 2 * H(0, -1) - H(1, -1)) * 0.25f;
            Vec3 nn = normalize({-gx * k, -gy * k, 1});
            size_t i = size_t(y * w + x);
            const u8* c = &a.rgba[i * 4];
            float mx = float(std::max({c[0], c[1], c[2]})) / 255, mn = float(std::min({c[0], c[1], c[2]})) / 255,
                sat = mx > 0 ? (mx - mn) / mx : 0;
            // grey and bright reads as metal or polished stone
            float gloss = std::clamp((1 - sat * 1.4f) * (0.25f + lum[i] * 0.9f) + ht[i] * 0.5f, 0.0f, 1.0f);
            u8* p = &o.rgba[i * 4];
            p[0] = q((nn.x * 0.5f + 0.5f) * 255);
            p[1] = q((nn.y * 0.5f + 0.5f) * 255);
            p[2] = q(gloss * 255);
            p[3] = 255;
        }
    return o;
}

MipChain buildMips(const Image& in, bool wrap, bool colour, bool alphaTested) {
    MipChain m;
    m.w = in.w;
    m.h = in.h;
    m.levels.push_back(in.rgba);
    const auto &lin = toLinear();
    const auto& gam = toGamma();
    int w = in.w, h = in.h;
    const float weights[4] = {-0.05f, 0.55f, 0.55f, -0.05f};
    float coverage = 0;
    if (alphaTested) {
        for (size_t i = 3; i < in.rgba.size(); i += 4) coverage += in.rgba[i] >= 128;
        coverage /= float(in.rgba.size() / 4);
    }
    while (w > 1 || h > 1) {
        int nw = std::max(w / 2, 1), nh = std::max(h / 2, 1);
        const Bytes& s = m.levels.back();
        Bytes d(size_t(nw) * size_t(nh) * 4);
        auto fold = [&](int v, int n) { return wrap ? ((v % n) + n) % n : std::clamp(v, 0, n - 1); };
        // separable 4-tap filter with a slight negative lobe keeps mips crisp
        std::vector<Px> row(size_t(nw) * size_t(h));
        auto load = [&](const u8* p) {
            return colour ? Px{lin[p[0]], lin[p[1]], lin[p[2]], float(p[3]) / 255}
                : Px{float(p[0]) / 255, float(p[1]) / 255, float(p[2]) / 255, float(p[3]) / 255};
        };
        for (int y = 0; y < h; y++)
            for (int x = 0; x < nw; x++) {
                Px c{0, 0, 0, 0};
                if (w == 1)
                    c = load(&s[size_t(y) * size_t(w) * 4]);
                else
                    for (int k = 0; k < 4; k++)
                        c = c + load(&s[(size_t(y) * size_t(w) + size_t(fold(x * 2 - 1 + k, w))) * 4]) * weights[k];
                row[size_t(y) * size_t(nw) + size_t(x)] = c;
            }
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++) {
                Px c{0, 0, 0, 0};
                if (h == 1)
                    c = row[size_t(x)];
                else
                    for (int k = 0; k < 4; k++)
                        c = c + row[size_t(fold(y * 2 - 1 + k, h)) * size_t(nw) + size_t(x)] * weights[k];
                u8* p = &d[(size_t(y) * size_t(nw) + size_t(x)) * 4];
                auto e = [&](float v) {
                    v = std::clamp(v, 0.0f, 1.0f);
                    return colour ? gam[size_t(v * 4096 + 0.5f)] : q(v * 255);
                };
                p[0] = e(c.r);
                p[1] = e(c.g);
                p[2] = e(c.b);
                p[3] = q(c.a * 255);
            }
        if (alphaTested && coverage > 0 && coverage < 1) {
            // rescale alpha so grates and foliage keep their density at range
            float lo = 0, hi = 4;
            for (int it = 0; it < 10; it++) {
                float mid = (lo + hi) / 2, cov = 0;
                for (size_t i = 3; i < d.size(); i += 4) cov += float(d[i]) * mid >= 128;
                (cov / float(d.size() / 4) < coverage ? lo : hi) = mid;
            }
            for (size_t i = 3; i < d.size(); i += 4) d[i] = q(float(d[i]) * hi);
        }
        m.levels.push_back(std::move(d));
        w = nw;
        h = nh;
    }
    return m;
}
