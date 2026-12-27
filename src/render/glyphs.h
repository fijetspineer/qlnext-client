// Text for the interface: each glyph is rasterised by Windows at the exact pixel size it is shown
// at and cached in one texture. Scaled font atlases blur at small sizes; this does not.
#pragma once
#include "render/renderer.h"
#include "render/typeface.h"
#include <windows.h>
#include <array>
#include <memory>
#include <unordered_map>

class GlyphCache {
public:
    static constexpr int kSize = 2048;
    struct Glyph { float advance = 0; int x = 0, y = 0, w = 0, h = 0, u = 0, v = 0; };
    Bytes px = Bytes(size_t(kSize) * kSize);
    bool dirty = false;
    int y0 = kSize, y1 = 0;

    void clean() {
        dirty = false;
        y0 = kSize;
        y1 = 0;
    }

    // Pre-rasterize common ASCII HUD glyphs once at startup/resize to eliminate mid-match Windows GDI hitches.
    void prewarm(int screenH = 1080) {
        const float sc = std::max(float(screenH) / 1080.0f, 0.5f);
        auto warm = [&](Font f, float baseSz, u32 lo, u32 hi) {
            const int pxSz = std::max(int(baseSz * sc + 0.5f), 6);
            for (u32 cp = lo; cp <= hi; cp++) get(f, pxSz, cp);
        };
        for (float sz : {17.0f, 18.0f, 20.0f, 21.0f, 22.0f, 24.0f, 25.0f, 26.0f, 28.0f, 30.0f, 32.0f, 34.0f, 36.0f, 64.0f})
            warm(Font::Number, sz, 32u, 64u);
        for (float sz : {34.0f, 42.0f, 46.0f, 50.0f, 66.0f, 82.0f}) warm(Font::Display, sz, 37u, 58u);   // digits, percent, colon
        for (float sz : {18.0f, 20.0f, 21.0f, 22.0f}) warm(Font::Strong, sz, 32u, 126u);
        for (float sz : {18.0f, 20.0f, 21.0f}) warm(Font::Body, sz, 32u, 126u);
        for (float sz : {25.0f, 26.0f, 36.0f}) warm(Font::Title, sz, 32u, 126u);
    }

    float used() const { return float(y_) / float(kSize); }

    void restart() {   // whatever is shown comes back letter by letter
        map_.clear();
        for (auto& p : pages_) p->known.fill(false);
        for (auto& e : fast_) e.key = ~0ull;
        x_ = y_ = 1;
        row_ = 0;
        std::fill(px.begin(), px.end(), u8(0));
        y0 = 0;
        y1 = kSize;
        dirty = true;
    }

    ~GlyphCache() {
        for (auto& [k, f] : faces_) for (HFONT h : f.h) if (h) DeleteObject(h);
        if (dc_) DeleteDC(dc_);
    }

    int ascent(Font f, int size) {
        if (!dc_) dc_ = CreateCompatibleDC(nullptr);
        return face(f, size).ascent;
    }

    const Glyph& get(Font f, int size, u32 cp) {
        if (cp >= 128) {
            const u64 key = u64(f) << 56 | u64(u32(size)) << 32 | cp;
            auto& e = fast_[(key ^ (key >> 16) ^ (key >> 32)) & 255];
            if (e.key == key) return e.g;
            const Glyph g = find(f, size, cp);
            e = {key, g};
            return e.g;
        }
        const u32 key = u32(f) << 16 | u32(size);   // plain letters: a table for every font and size in use
        if (!page_ || page_->key != key) {
            page_ = nullptr;
            for (auto& p : pages_) if (p->key == key) { page_ = p.get(); break; }
            if (!page_) {
                pages_.push_back(std::make_unique<Page>());
                page_ = pages_.back().get();
                page_->key = key;
            }
        }
        Page* p = page_;
        if (!p->known[cp]) {
            const Glyph g = find(f, size, cp);   // may start the picture over, and every table with it
            p->g[cp] = g;
            p->known[cp] = true;
        }
        return p->g[cp];
    }
private:
    struct Page { u32 key = 0; std::array<Glyph, 128> g; std::array<bool, 128> known{}; };
    struct Fast { u64 key = ~0ull; Glyph g; };
    std::vector<std::unique_ptr<Page>> pages_;
    Page* page_ = nullptr;
    std::array<Fast, 256> fast_{};

    const Glyph& find(Font f, int size, u32 cp) {
        const u64 key = u64(f) << 56 | u64(u32(size)) << 32 | cp;
        auto it = map_.find(key);
        if (it != map_.end()) return it->second;
        if (!dc_) dc_ = CreateCompatibleDC(nullptr);
        Face& fc = face(f, size);
        Glyph g;
        HFONT use = fc.h[0];
        wchar_t w[2] = {wchar_t(cp), 0};
        WORD gi = 0;
        bool found = false;
        if (cp > 0xffff) { g.advance = float(size) * 0.6f; return map_[key] = g; }
        for (HFONT h : fc.h) {
            if (!h) continue;
            SelectObject(dc_, h);
            if (GetGlyphIndicesW(dc_, w, 1, &gi, GGI_MARK_NONEXISTING_GLYPHS) != GDI_ERROR && gi != 0xffff) {
                use = h;
                found = true;
                break;
            }
        }
        // no font has it (stacked accents in player names): draw nothing rather than a box
        if (!found && cp > 0x7f) return map_[key] = g;
        SelectObject(dc_, use);
        GLYPHMETRICS m{};
        const MAT2 id{{0, 1}, {0, 0}, {0, 0}, {0, 1}};
        const UINT fmt = GGO_GRAY8_BITMAP;
        DWORD n = GetGlyphOutlineW(dc_, cp, fmt, &m, 0, nullptr, &id);
        if (n == GDI_ERROR) return map_[key] = g;
        g.advance = float(m.gmCellIncX);
        if (n) {
            Bytes b(n);
            GetGlyphOutlineW(dc_, cp, fmt, &m, n, b.data(), &id);
            g.w = int(m.gmBlackBoxX);
            g.h = int(m.gmBlackBoxY);
            const int pitch = (g.w + 3) & ~3;
            if (x_ + g.w + 1 > kSize) {
                x_ = 1;
                y_ += row_ + 1;
                row_ = 0;
            }
            // full: start over, the visible text refills it at once
            if (y_ + g.h + 1 > kSize) { restart(); return find(f, size, cp); }
            g.u = x_;
            g.v = y_;
            g.x = m.gmptGlyphOrigin.x;
            g.y = fc.ascent - m.gmptGlyphOrigin.y;
            for (int y = 0; y < g.h; y++)
                for (int x = 0; x < g.w; x++) {
                    int a = b[size_t(y * pitch + x)] * 255 / 64;
                    px[size_t(y_ + y) * kSize + size_t(x_ + x)] = u8(std::min(a, 255));
                }
            y0 = std::min(y0, y_);
            y1 = std::max(y1, y_ + g.h);
            dirty = true;
            x_ += g.w + 1;
            row_ = std::max(row_, g.h);
        }
        return map_[key] = g;
    }
    struct Face { HFONT h[3] = {}; int ascent = 0; };

    Face& face(Font f, int size) {
        u32 k = u32(f) << 16 | u32(size);
        auto it = faces_.find(k);
        if (it != faces_.end()) return it->second;
        static const struct {
            const wchar_t* name;
            int weight;
        } names[int(Font::Count)] = {
            {kFaceWide, FW_NORMAL},
            {kFaceSlim, FW_NORMAL},
            {L"Bahnschrift SemiCondensed", FW_NORMAL},
            {L"Bahnschrift SemiBold SemiCondensed", FW_SEMIBOLD},
            {kFaceSlim, FW_NORMAL},
            {L"Segoe Fluent Icons", FW_NORMAL},
            {L"Consolas", FW_NORMAL},
            {L"Tempus Sans ITC", FW_NORMAL}
        };
        auto make = [&](const wchar_t* n, int w) {
            return CreateFontW(-size, 0, 0, 0, w, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0,
                n);
        };
        loadFaces();
        auto& n = names[int(f)];
        const bool ours = f == Font::Display || f == Font::Title || f == Font::Number;   // these have no small letters and no accents
        Face c;
        c.h[0] = make(n.name, n.weight);
        if (f == Font::Classic) {   // comes with Office; without it something as round and as light
            wchar_t is[64] = {};
            SelectObject(dc_, c.h[0]);
            GetTextFaceW(dc_, 64, is);
            if (wcscmp(is, n.name)) { DeleteObject(c.h[0]); c.h[0] = make(L"Segoe Print", FW_NORMAL); }
        }
        if (f == Font::Icon)
            c.h[1] = make(L"Segoe MDL2 Assets", FW_NORMAL);
        else {
            c.h[1] = make(ours ? L"Bahnschrift SemiBold" : L"Segoe UI Symbol", ours ? FW_SEMIBOLD : n.weight);
            c.h[2] = make(L"Yu Gothic UI", ours ? FW_BOLD : n.weight);
        }
        SelectObject(dc_, c.h[0]);
        TEXTMETRICW tm;
        GetTextMetricsW(dc_, &tm);
        c.ascent = f == Font::Icon ? size : tm.tmAscent - tm.tmInternalLeading / 2;
        return faces_[k] = c;
    }

    std::unordered_map<u64, Glyph> map_;
    std::unordered_map<u32, Face> faces_;
    HDC dc_ = nullptr;
    int x_ = 1, y_ = 1, row_ = 0;
};
