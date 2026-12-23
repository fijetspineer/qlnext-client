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

namespace {
    struct BitWriter {
        u64 lo = 0, hi = 0;
        int pos = 0;
        void put(u32 val, int bits) {
            const u64 v = u64(val) & ((1ull << bits) - 1ull);
            if (pos < 64) {
                lo |= v << pos;
                if (pos + bits > 64) hi |= v >> (64 - pos);
            } else {
                hi |= v << (pos - 64);
            }
            pos += bits;
        }
        void store(u8* dst) const {
            memcpy(dst, &lo, 8);
            memcpy(dst + 8, &hi, 8);
        }
    };

    static constexpr int kW4[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
    static constexpr int kW2[4] = {0, 21, 43, 64};

    // Fit 1D line through 16 N-component pixels (N = 3 or 4) via 2-step power iteration + 1-pass least squares.
    template <int N>
    static void fitAxis(const float px[16][4], float e0[N], float e1[N], const int* weights, int levels) {
        float mean[N] = {};
        for (int i = 0; i < 16; i++) for (int c = 0; c < N; c++) mean[c] += px[i][c];
        for (int c = 0; c < N; c++) mean[c] *= (1.0f / 16.0f);

        float mn[N], mx[N];
        for (int c = 0; c < N; c++) mn[c] = mx[c] = px[0][c];
        for (int i = 1; i < 16; i++)
            for (int c = 0; c < N; c++) { mn[c] = std::min(mn[c], px[i][c]); mx[c] = std::max(mx[c], px[i][c]); }

        float axis[N];
        float len2 = 0;
        for (int c = 0; c < N; c++) { axis[c] = mx[c] - mn[c]; len2 += axis[c] * axis[c]; }
        if (len2 < 1e-4f) {
            for (int c = 0; c < N; c++) e0[c] = e1[c] = mean[c];
            return;
        }
        // Two fast covariance power-iteration steps find the true principal axis of the block.
        for (int it = 0; it < 2; it++) {
            float next[N] = {};
            for (int i = 0; i < 16; i++) {
                float d[N], proj = 0;
                for (int c = 0; c < N; c++) { d[c] = px[i][c] - mean[c]; proj += d[c] * axis[c]; }
                for (int c = 0; c < N; c++) next[c] += d[c] * proj;
            }
            float n2 = 0;
            for (int c = 0; c < N; c++) n2 += next[c] * next[c];
            if (n2 < 1e-6f) break;
            const float inv = 1.0f / std::sqrt(n2);
            for (int c = 0; c < N; c++) axis[c] = next[c] * inv;
        }
        float pMin = 1e30f, pMax = -1e30f;
        int iMin = 0, iMax = 0;
        for (int i = 0; i < 16; i++) {
            float p = 0;
            for (int c = 0; c < N; c++) p += (px[i][c] - mean[c]) * axis[c];
            if (p < pMin) { pMin = p; iMin = i; }
            if (p > pMax) { pMax = p; iMax = i; }
        }
        for (int c = 0; c < N; c++) { e0[c] = px[iMin][c]; e1[c] = px[iMax][c]; }

        // One pass of least-squares endpoint refinement given the quantized interpolation weights.
        float dir[N], d2 = 0;
        for (int c = 0; c < N; c++) { dir[c] = e1[c] - e0[c]; d2 += dir[c] * dir[c]; }
        if (d2 < 1e-4f) return;
        const float invD2 = 1.0f / d2;
        float a00 = 0, a01 = 0, a11 = 0, b0[N] = {}, b1[N] = {};
        const float scale = float(levels - 1);
        for (int i = 0; i < 16; i++) {
            float t = 0;
            for (int c = 0; c < N; c++) t += (px[i][c] - e0[c]) * dir[c];
            const int idx = std::clamp(int(t * invD2 * scale + 0.5f), 0, levels - 1);
            const float w1 = float(weights[idx]) * (1.0f / 64.0f), w0 = 1.0f - w1;
            a00 += w0 * w0; a01 += w0 * w1; a11 += w1 * w1;
            for (int c = 0; c < N; c++) { b0[c] += w0 * px[i][c]; b1[c] += w1 * px[i][c]; }
        }
        const float det = a00 * a11 - a01 * a01;
        if (det > 1e-4f) {
            const float invDet = 1.0f / det;
            for (int c = 0; c < N; c++) {
                e0[c] = std::clamp((a11 * b0[c] - a01 * b1[c]) * invDet, 0.0f, 255.0f);
                e1[c] = std::clamp((a00 * b1[c] - a01 * b0[c]) * invDet, 0.0f, 255.0f);
            }
        }
    }

    // BC7 Mode 6: 1 subset, 7-bit RGBA + unique p-bits (= exact 8-bit endpoints), 4-bit indices (16 levels).
    static u64 encodeMode6(const u8 block[16][4], u8 out[16]) {
        // Fast path for flat/near-flat blocks (common in mipmaps and smooth walls).
        bool flat = true;
        for (int i = 1; i < 16; i++)
            if (memcmp(block[i], block[0], 4)) { flat = false; break; }
        if (flat) {
            BitWriter bw;
            bw.put(0x40, 7);
            for (int c = 0; c < 4; c++) { u32 v = block[0][c] >> 1; bw.put(v, 7); bw.put(v, 7); }
            u32 p = u32((block[0][0] & 1) + (block[0][1] & 1) + (block[0][2] & 1) >= 2);
            bw.put(p, 1); bw.put(p, 1);
            bw.put(0, 3);
            for (int i = 1; i < 16; i++) bw.put(0, 4);
            bw.store(out);
            return 0;
        }
        float px[16][4];
        for (int i = 0; i < 16; i++) for (int c = 0; c < 4; c++) px[i][c] = float(block[i][c]);
        float fe0[4], fe1[4];
        fitAxis<4>(px, fe0, fe1, kW4, 16);

        // Choose optimal p-bits directly from majority channel parity (4x faster than exhaustive 2x2 search).
        auto pickP = [](const float fe[4]) -> u32 {
            int odd = 0;
            for (int c = 0; c < 3; c++) odd += (int(fe[c] + 0.5f) & 1);
            return u32(odd >= 2);
        };
        u32 bp0 = pickP(fe0), bp1 = pickP(fe1);
        u8 bc0[4], bc1[4], e0[4], e1[4];
        for (int c = 0; c < 4; c++) {
            bc0[c] = u8(std::clamp(int((fe0[c] - float(bp0)) * 0.5f + 0.5f), 0, 127));
            bc1[c] = u8(std::clamp(int((fe1[c] - float(bp1)) * 0.5f + 0.5f), 0, 127));
            e0[c] = u8((bc0[c] << 1) | bp0);
            e1[c] = u8((bc1[c] << 1) | bp1);
        }
        int pal[16][4];
        for (int k = 0; k < 16; k++)
            for (int c = 0; c < 4; c++)
                pal[k][c] = ((64 - kW4[k]) * e0[c] + kW4[k] * e1[c] + 32) >> 6;
        float dir[4], d2 = 0;
        for (int c = 0; c < 4; c++) { dir[c] = float(e1[c] - e0[c]); d2 += dir[c] * dir[c]; }
        const float invD2 = d2 > 1e-4f ? 15.0f / d2 : 0.0f;

        u64 bestErr = 0;
        u8 bidx[16];
        for (int i = 0; i < 16; i++) {
            float t = 0;
            for (int c = 0; c < 4; c++) t += float(int(block[i][c]) - int(e0[c])) * dir[c];
            const int est = std::clamp(int(t * invD2 + 0.5f), 0, 15);
            int bestK = est, bestD = 1 << 30;
            const int lo = std::max(est - 1, 0), hi = std::min(est + 1, 15);
            for (int k = lo; k <= hi; k++) {
                int d = 0;
                for (int c = 0; c < 4; c++) { int df = int(block[i][c]) - pal[k][c]; d += df * df; }
                if (d < bestD) { bestD = d; bestK = k; }
            }
            bidx[i] = u8(bestK);
            bestErr += u64(bestD);
        }
        if (bidx[0] >= 8) {
            for (int c = 0; c < 4; c++) std::swap(bc0[c], bc1[c]);
            std::swap(bp0, bp1);
            for (int i = 0; i < 16; i++) bidx[i] = u8(15 - bidx[i]);
        }
        BitWriter bw;
        bw.put(0x40, 7);
        for (int c = 0; c < 4; c++) { bw.put(bc0[c], 7); bw.put(bc1[c], 7); }
        bw.put(bp0, 1);
        bw.put(bp1, 1);
        bw.put(bidx[0], 3);
        for (int i = 1; i < 16; i++) bw.put(bidx[i], 4);
        bw.store(out);
        return bestErr;
    }

    // BC7 Mode 5: 1 subset, 7-bit RGB (2-bit indices) + independent 8-bit Alpha (2-bit indices), with channel rotation.
    // rot: 0 = none, 1 = swap R<->A, 2 = swap G<->A, 3 = swap B<->A (hardware swaps back on decode).
    static u64 encodeMode5(const u8 rawBlock[16][4], u32 rot, u8 out[16]) {
        u8 block[16][4];
        float px[16][4];
        int aMin = 255, aMax = 0;
        for (int i = 0; i < 16; i++) {
            for (int c = 0; c < 4; c++) block[i][c] = rawBlock[i][c];
            if (rot >= 1 && rot <= 3) std::swap(block[i][rot - 1], block[i][3]);
            for (int c = 0; c < 4; c++) px[i][c] = float(block[i][c]);
            aMin = std::min(aMin, int(block[i][3]));
            aMax = std::max(aMax, int(block[i][3]));
        }
        float fe0[3], fe1[3];
        fitAxis<3>(px, fe0, fe1, kW2, 4);

        u8 c0[3], c1[3], e0[3], e1[3];
        for (int c = 0; c < 3; c++) {
            c0[c] = u8(std::clamp(int(fe0[c] * (127.0f / 255.0f) + 0.5f), 0, 127));
            c1[c] = u8(std::clamp(int(fe1[c] * (127.0f / 255.0f) + 0.5f), 0, 127));
            e0[c] = u8((c0[c] << 1) | (c0[c] >> 6));
            e1[c] = u8((c1[c] << 1) | (c1[c] >> 6));
        }
        int cpal[4][3];
        for (int k = 0; k < 4; k++)
            for (int c = 0; c < 3; c++)
                cpal[k][c] = ((64 - kW2[k]) * e0[c] + kW2[k] * e1[c] + 32) >> 6;

        u8 a0 = u8(aMin), a1 = u8(aMax);
        int apal[4];
        for (int k = 0; k < 4; k++) apal[k] = ((64 - kW2[k]) * a0 + kW2[k] * a1 + 32) >> 6;

        u8 cidx[16], aidx[16];
        u64 err = 0;
        for (int i = 0; i < 16; i++) {
            int bc = 0, bd = 1 << 30;
            for (int k = 0; k < 4; k++) {
                int d = 0;
                for (int c = 0; c < 3; c++) { int df = int(block[i][c]) - cpal[k][c]; d += df * df; }
                if (d < bd) { bd = d; bc = k; }
            }
            cidx[i] = u8(bc);
            err += u64(bd);

            int ba = 0, ad = 1 << 30;
            for (int k = 0; k < 4; k++) {
                int df = int(block[i][3]) - apal[k];
                int d = df * df;
                if (d < ad) { ad = d; ba = k; }
            }
            aidx[i] = u8(ba);
            err += u64(ad);
        }
        if (cidx[0] >= 2) {
            for (int c = 0; c < 3; c++) std::swap(c0[c], c1[c]);
            for (int i = 0; i < 16; i++) cidx[i] = u8(3 - cidx[i]);
        }
        if (aidx[0] >= 2) {
            std::swap(a0, a1);
            for (int i = 0; i < 16; i++) aidx[i] = u8(3 - aidx[i]);
        }
        BitWriter bw;
        bw.put(0x20, 6);
        bw.put(rot, 2);
        for (int c = 0; c < 3; c++) { bw.put(c0[c], 7); bw.put(c1[c], 7); }
        bw.put(a0, 8);
        bw.put(a1, 8);
        bw.put(cidx[0], 1);
        for (int i = 1; i < 16; i++) bw.put(cidx[i], 2);
        bw.put(aidx[0], 1);
        for (int i = 1; i < 16; i++) bw.put(aidx[i], 2);
        bw.store(out);
        return err;
    }
}

MipChain compressBC7(const MipChain& in, bool normalMap) {
    if (in.w < 4 || in.h < 4 || (in.w & 3) || (in.h & 3)) return in;
    MipChain out;
    out.w = in.w;
    out.h = in.h;
    out.bc7 = true;
    out.levels.resize(in.levels.size());
    for (size_t li = 0; li < in.levels.size(); li++) {
        const int mw = std::max(in.w >> li, 1), mh = std::max(in.h >> li, 1);
        const int bw = (mw + 3) / 4, bh = (mh + 3) / 4;
        const u8* src = in.levels[li].data();
        out.levels[li].resize(size_t(bw) * size_t(bh) * 16);
        u8* dst = out.levels[li].data();
        for (int by = 0; by < bh; by++) {
            for (int bx = 0; bx < bw; bx++) {
                u8 blk[16][4];
                bool alphaVaries = false;
                u8 aFirst = 0;
                for (int y = 0; y < 4; y++) {
                    const int sy = std::min(by * 4 + y, mh - 1);
                    for (int x = 0; x < 4; x++) {
                        const int sx = std::min(bx * 4 + x, mw - 1);
                        const u8* p = src + (size_t(sy) * size_t(mw) + size_t(sx)) * 4;
                        const int idx = y * 4 + x;
                        blk[idx][0] = p[0]; blk[idx][1] = p[1]; blk[idx][2] = p[2]; blk[idx][3] = p[3];
                        if (idx == 0) aFirst = p[3];
                        else if (p[3] != aFirst) alphaVaries = true;
                    }
                }
                u8* ob = dst + (size_t(by) * size_t(bw) + size_t(bx)) * 16;
                u64 err = encodeMode6(blk, ob);
                if (normalMap && err > 64) {
                    u8 cand[16];
                    u64 e2 = encodeMode5(blk, 2, cand);   // independent ny (G<->A)
                    if (e2 < err) { err = e2; memcpy(ob, cand, 16); }
                    u64 e1 = encodeMode5(blk, 1, cand);   // independent nx (R<->A)
                    if (e1 < err) { memcpy(ob, cand, 16); }
                } else if (!normalMap && alphaVaries && err > 64) {
                    u8 cand[16];
                    if (encodeMode5(blk, 0, cand) < err) memcpy(ob, cand, 16);
                }
            }
        }
    }
    return out;
}
