// Signed-distance-field font atlas, so text stays sharp at every resolution and HUD scale.
// Covers Latin, Greek, Cyrillic and the symbols people put in player names, with Windows
// supplying fallback glyphs the main face lacks.
#pragma once
#include "core/fs.h"
#include <windows.h>
#include <unordered_map>

// Decodes one UTF-8 code point and advances i. Bad bytes are read as Latin-1, as old configs contain those.
inline u32 utf8Next(std::string_view s, size_t& i) {
    u8 c = u8(s[i++]);
    int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc2 ? 1 : 0;
    if (!n || i + size_t(n) > s.size()) return c;
    u32 v = c & (0x3f >> n);
    for (int k = 0; k < n; k++) {
        u8 b = u8(s[i + size_t(k)]);
        if ((b & 0xc0) != 0x80) return c;
        v = v << 6 | (b & 0x3f);
    }
    i += size_t(n);
    return v;
}

struct FontAtlas {
    // in units of the font size
    struct Glyph { float x = 0, y = 0, w = 0, h = 0, advance = 0, u0 = 0, v0 = 0, u1 = 0, v1 = 0; };
    static constexpr int kHi = 128, kLo = 40, kPad = 5;
    static constexpr float kScale = float(kHi) / kLo;
    int size = 1536;
    std::vector<u8> sdf = std::vector<u8>(1536 * 1536);
    std::unordered_map<u32, Glyph> glyphs;

    const Glyph& get(u32 c) const {
        auto it = glyphs.find(c);
        if (it == glyphs.end()) it = glyphs.find('?');
        return it->second;
    }

    void build(const wchar_t* face = L"Bahnschrift SemiBold Condensed") {
        std::vector<u32> cs;
        auto range = [&](u32 a, u32 b) {
            for (u32 c = a; c <= b; c++) cs.push_back(c);
        };
        range(32, 126);
        range(160, 0x17f);
        range(0x370, 0x3ff);
        range(0x400, 0x45f);
        range(0x2010, 0x2027);
        range(0x2190, 0x2199);
        range(0x25a0, 0x25ff);
        range(0x2600, 0x266f);
        range(0x2700, 0x2756);
        for (u32 c : {0x20acu, 0x2122u, 0x221eu, 0x30c4u, 0x30c3u, 0x30b7u}) cs.push_back(c);
        struct Out {
            Glyph g;
            int w = 0, h = 0;
            Bytes px;
        };
        std::vector<Out> out(cs.size());
        const int batch = 24, jobsN = (int(cs.size()) + batch - 1) / batch;
        jobs().parallelFor(jobsN, [&](int job) {
            constexpr int W = 384, H = 256;
            HDC dc = CreateCompatibleDC(nullptr);
            BITMAPINFO bi{};
            bi.bmiHeader = {sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
            void* bits = nullptr;
            HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            HFONT f0 = CreateFontW(-kHi * 3 / 4, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                ANTIALIASED_QUALITY, 0, face),
                f1 = CreateFontW(-kHi * 3 / 4, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                ANTIALIASED_QUALITY, 0, L"Segoe UI Symbol"),
                f2 = CreateFontW(-kHi * 3 / 4, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                ANTIALIASED_QUALITY, 0, L"Yu Gothic UI");
            auto ob = SelectObject(dc, bm);
            auto of = SelectObject(dc, f0);
            SetBkColor(dc, 0);
            SetTextColor(dc, 0xffffff);
            for (int k = job * batch; k < std::min((job + 1) * batch, int(cs.size())); k++) {
                wchar_t wc = wchar_t(cs[size_t(k)]);
                WORD gi = 0;
                for (HFONT f : {f0, f1, f2}) {
                    SelectObject(dc, f);
                    if (GetGlyphIndicesW(dc, &wc, 1, &gi, GGI_MARK_NONEXISTING_GLYPHS) != GDI_ERROR && gi != 0xffff)
                        break;
                }
                if (gi == 0xffff) continue;
                ABC abc{};
                if (!GetCharABCWidthsW(dc, wc, wc, &abc)) continue;
                Out& o = out[size_t(k)];
                o.g.advance = float(abc.abcA + int(abc.abcB) + abc.abcC) / kHi;
                if (wc == 32 || wc == 160) continue;
                memset(bits, 0, size_t(W * H) * 4);
                const int m = 48;
                ExtTextOutW(dc, m - abc.abcA, 24, 0, nullptr, &wc, 1, nullptr);
                GdiFlush();
                const u32* s = static_cast<u32*>(bits);
                int x1 = std::min(m + int(abc.abcB) + 2, W), y0 = H, y1 = 0;
                for (int y = 0; y < H; y++)
                    for (int x = m - 2; x < x1; x++)
                        if ((s[y * W + x] & 255) > 8) { y0 = std::min(y0, y); y1 = std::max(y1, y + 1); }
                if (y1 <= y0) continue;
                o.w = int(std::ceil(float(int(abc.abcB) + 4) / kScale)) + kPad * 2;
                o.h = int(std::ceil(float(y1 - y0) / kScale)) + kPad * 2;
                o.px.resize(size_t(o.w * o.h));
                auto in = [&](int x, int y) {
                    return x >= 0 && y >= 0 && x < W && y < H && (s[y * W + x] & 255) > 127;
                };
                const int R = int(kPad * kScale);
                for (int y = 0; y < o.h; y++)
                    for (int x = 0; x < o.w; x++) {
                        int cx = m - 2 + int((float(x - kPad) + 0.5f) * kScale),
                            cy = y0 + int((float(y - kPad) + 0.5f) * kScale), best = R * R;
                        bool ins = in(cx, cy);
                        for (int dy = 0; dy * dy < best; dy++)
                            for (int dx = 0; dx * dx + dy * dy < best; dx++)
                                if (in(cx + dx, cy + dy) != ins || in(cx - dx, cy + dy) != ins
                                    || in(cx + dx, cy - dy) != ins || in(cx - dx, cy - dy) != ins) {
                                    best = dx * dx + dy * dy;
                                    break;
                                }
                        float d = std::sqrt(float(best)) / float(R) * 0.5f;
                        o.px[size_t(y * o.w + x)] = u8(std::clamp((0.5f + (ins ? d : -d)) * 255, 0.0f, 255.0f));
                    }
                o.g.w = float(o.w) * kScale / kHi;
                o.g.h = float(o.h) * kScale / kHi;
                o.g.x = (float(abc.abcA - 2) - kPad * kScale) / kHi;
                o.g.y = (float(y0 - 24) - kPad * kScale) / kHi;
            }
            SelectObject(dc, ob);
            SelectObject(dc, of);
            DeleteObject(bm);
            DeleteObject(f0);
            DeleteObject(f1);
            DeleteObject(f2);
            DeleteDC(dc);
        });
        int px = 1, py = 1, row = 0;
        for (size_t k = 0; k < cs.size(); k++) {
            Out& o = out[k];
            if (o.g.advance == 0) continue;
            if (o.w) {
                if (px + o.w + 1 > size) {
                    px = 1;
                    py += row + 1;
                    row = 0;
                }
                if (py + o.h + 1 > size) break;
                for (int y = 0; y < o.h; y++)
                    memcpy(&sdf[size_t(py + y) * size_t(size) + size_t(px)], &o.px[size_t(y * o.w)], size_t(o.w));
                o.g.u0 = float(px) / float(size);
                o.g.v0 = float(py) / float(size);
                o.g.u1 = float(px + o.w) / float(size);
                o.g.v1 = float(py + o.h) / float(size);
                px += o.w + 1;
                row = std::max(row, o.h);
            }
            glyphs[cs[k]] = o.g;
        }
        if (!glyphs.count('?')) glyphs['?'] = {};
    }
};
