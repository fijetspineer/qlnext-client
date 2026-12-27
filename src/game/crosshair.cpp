#include "game/crosshair.h"
#include "game/looks.h"
#include "core/settings.h"
#include <filesystem>
#include <fstream>
namespace stdfs = std::filesystem;

Color crosshairWheel(int i) {
    const u32 k = u32(strtoul(wheelColor(i), nullptr, 16));
    return {u8(k >> 16), u8(k >> 8), u8(k), 255};
}

const char* crosshairName(int shape) {
    static const char* n[] = {"Dot", "Square", "Cross", "T", "X", "Circle", "Box", "Corners", "Diamond", "Your own"};
    return shape <= CROSS_NONE ? "Off" : shape >= CROSS_DOT && shape < CROSS_END ? n[shape - CROSS_DOT] : "Quake Live";
}

Crosshair crosshairFromSettings(Console& c) {
    Crosshair x;
    x.shape = std::clamp(c.find("cg_drawCrosshair")->i, 0, CROSS_END - 1);
    x.size = std::clamp(c.find("cg_crosshairSize")->f, 2.0f, 200.0f);
    x.thick = std::clamp(c.find("cg_crosshairThickness")->f, 1.0f, 20.0f);
    x.gap = std::clamp(c.find("cg_crosshairGap")->f, 0.0f, 60.0f);
    x.dot = c.find("cg_crosshairDot")->i;
    x.outline = c.find("cg_crosshairOutline")->i;
    x.color = toColor(c.find("cg_crosshairRGB")->value, crosshairWheel(c.find("cg_crosshairColor")->i));
    const int hit = c.find("cg_crosshairHitStyle")->i;
    x.hitColored = hit & 1;
    x.hitPulse = hit & 2;
    x.hit = toColor(c.find("cg_crosshairHitRGB")->value, crosshairWheel(c.find("cg_crosshairHitColor")->i));
    x.hitTime = std::clamp(c.find("cg_crosshairHitTime")->f, 0.0f, 2000.0f);
    x.marker = c.find("cg_hitMarker")->i;
    x.own = ownCrosshair(c.find("cg_crosshairFile")->value);
    return x;
}

// ---- pictures of yours ---------------------------------------------------------------------------------------------
std::string crosshairFolder;

namespace {
    struct Own {
        std::string file;
        int w = 0, h = 0;
        Bytes px[2];   // in its own colours, and without them, to be painted
        int pic[2] = {-1, -1}, big[2] = {-1, -1};   // big: every pixel four times as large and still sharp
        bool tried = false;
    };
    std::vector<Own> owns;

    bool readPicture(const std::string& path, Image& im) {
        std::ifstream f(path, std::ios::binary);
        const Bytes b((std::istreambuf_iterator<char>(f)), {});
        return b.size() > 16 && b.size() < (32u << 20) && decodeImage(b, path, im) && im.w > 0 && im.h > 0 && im.w <= 8192 && im.h <= 8192;
    }

    // Leaves what is seen of it. False when that is nothing.
    bool cutOut(Image& im) {
        const size_t w = size_t(im.w), h = size_t(im.h);
        auto at = [&](size_t x, size_t y) { return &im.rgba[(y * w + x) * 4]; };
        bool solid = true;
        for (size_t i = 3; solid && i < w * h * 4; i += 4) solid = im.rgba[i] == 255;
        if (const u8* c = at(0, 0); solid) {   // no transparency at all: the colour of its corners is the background
            const u8 back[3] = {c[0], c[1], c[2]};
            bool same = true, plain = true;
            for (const u8* q : {at(w - 1, 0), at(0, h - 1), at(w - 1, h - 1)}) for (int k = 0; k < 3; k++) same &= std::abs(int(q[k]) - back[k]) < 14;
            for (size_t i = 0; plain && i < w * h * 4; i++) plain = i % 4 == 3 || std::abs(int(im.rgba[i]) - back[i % 4]) < 14;
            same &= !plain;   // a square of one colour is meant to be one
            for (size_t i = 0; same && i < w * h; i++) {   // as much of another colour as is needed to make this one out of the background
                u8* p = &im.rgba[i * 4];
                float a = 0;
                for (int k = 0; k < 3; k++) a = std::max(a, p[k] > back[k] ? float(p[k] - back[k]) / float(255 - back[k]) : p[k] < back[k] ? float(back[k] - p[k]) / float(back[k]) : 0.0f);
                if (a < 0.06f) { p[3] = 0; continue; }
                for (int k = 0; k < 3; k++) p[k] = u8(std::clamp((float(p[k]) - float(back[k]) * (1 - a)) / a, 0.0f, 255.0f) + 0.5f);
                p[3] = u8(a * 255 + 0.5f);
            }
        }
        size_t mx = w, my = h;   // empty on both sides
        for (size_t y = 0; y < h; y++)
            for (size_t x = 0; x < w; x++)
                if (at(x, y)[3] > 8) { mx = std::min({mx, x, w - 1 - x}); my = std::min({my, y, h - 1 - y}); }
        if (mx >= w) return false;
        Image o;
        o.w = int(w - 2 * mx);
        o.h = int(h - 2 * my);
        o.hasAlpha = true;
        o.rgba.resize(size_t(o.w) * size_t(o.h) * 4);
        for (size_t y = 0; y < size_t(o.h); y++) memcpy(&o.rgba[y * size_t(o.w) * 4], at(mx, y + my), size_t(o.w) * 4);
        while (o.w > 256 || o.h > 256) {   // half the size, by what is seen of each colour
            Image q;
            q.w = o.w / 2;
            q.h = o.h / 2;
            q.hasAlpha = true;
            q.rgba.resize(size_t(q.w) * size_t(q.h) * 4);
            for (int y = 0; y < q.h; y++)
                for (int x = 0; x < q.w; x++) {
                    float sum[4] = {};
                    for (int j = 0; j < 4; j++) {
                        const u8* p = &o.rgba[(size_t(y * 2 + j / 2) * size_t(o.w) + size_t(x * 2 + j % 2)) * 4];
                        for (int k = 0; k < 3; k++) sum[k] += float(p[k]) * float(p[3]);
                        sum[3] += float(p[3]);
                    }
                    u8* t = &q.rgba[(size_t(y) * size_t(q.w) + size_t(x)) * 4];
                    for (int k = 0; k < 3; k++) t[k] = u8(sum[3] > 0 ? sum[k] / sum[3] + 0.5f : 0.0f);
                    t[3] = u8(sum[3] / 4 + 0.5f);
                }
            o = std::move(q);
        }
        // the colour of its edge goes on where it is empty, or it would get a dark rim when it is shown larger
        for (int pass = 0; pass < 2; pass++) {
            const Bytes was = o.rgba;
            for (int y = 0; y < o.h; y++)
                for (int x = 0; x < o.w; x++) {
                    u8* t = &o.rgba[(size_t(y) * size_t(o.w) + size_t(x)) * 4];
                    if (t[3] || (pass && (t[0] || t[1] || t[2]))) continue;
                    int sum[3] = {}, n = 0;
                    for (int j = 0; j < 9; j++) {
                        const int a = x + j % 3 - 1, b = y + j / 3 - 1;
                        if (a < 0 || b < 0 || a >= o.w || b >= o.h) continue;
                        const u8* p = &was[(size_t(b) * size_t(o.w) + size_t(a)) * 4];
                        if (!p[3] && !(pass && (p[0] || p[1] || p[2]))) continue;
                        for (int k = 0; k < 3; k++) sum[k] += p[k];
                        n++;
                    }
                    for (int k = 0; k < 3; k++) t[k] = u8(n ? sum[k] / n : 0);
                }
        }
        im = std::move(o);
        return true;
    }

    Own* ownPicture(Renderer& r, int i) {   // read when it is seen for the first time
        if (i < 0 || i >= int(owns.size())) return nullptr;
        Own& o = owns[size_t(i)];
        if (!o.tried) {
            o.tried = true;
            Image im;
            if (readPicture(crosshairFolder + "/" + o.file, im) && cutOut(im)) {
                o.w = im.w;
                o.h = im.h;
                o.px[0] = im.rgba;
                int most = 1;
                for (size_t k = 0; k < im.rgba.size(); k += 4) if (im.rgba[k + 3] > 8) most = std::max({most, int(im.rgba[k]), int(im.rgba[k + 1]), int(im.rgba[k + 2])});
                for (size_t k = 0; k < im.rgba.size(); k += 4)
                    im.rgba[k] = im.rgba[k + 1] = im.rgba[k + 2] = u8(std::min(std::max({im.rgba[k], im.rgba[k + 1], im.rgba[k + 2]}) * 255 / most, 255));   // black edges stay black
                o.px[1] = std::move(im.rgba);
                for (int k = 0; k < 2; k++) o.pic[k] = r.addPicture(o.w, o.h, o.px[k].data());
            }
        }
        return o.w ? &o : nullptr;
    }

    int bigPicture(Renderer& r, Own& o, int k) {
        if (o.big[k] < 0) {
            Bytes b(o.px[k].size() * 16);
            const size_t w = size_t(o.w) * 4;
            for (size_t y = 0; y < size_t(o.h) * 4; y++)
                for (size_t x = 0; x < w; x++) memcpy(&b[(y * w + x) * 4], &o.px[k][(y / 4 * size_t(o.w) + x / 4) * 4], 4);
            o.big[k] = r.addPicture(int(w), o.h * 4, b.data());
        }
        return o.big[k];
    }
}

int ownCrosshair(const std::string& file) {
    if (file.empty() || file.find_first_of("/\\:") != file.npos) return -1;
    for (size_t i = 0; i < owns.size(); i++) if (owns[i].file == file) return int(i);
    owns.emplace_back().file = file;
    return int(owns.size()) - 1;
}

std::string importCrosshair(const std::string& path, std::string& file, int& side) {
    Image im;
    if (!readPicture(path, im)) return "Could not read the picture.";
    if (!cutOut(im)) return "The picture is empty.";
    std::error_code ec;
    stdfs::create_directories(crosshairFolder, ec);
    file = stdfs::path(path).stem().string() + ".png";
    if (!savePng(crosshairFolder + "/" + file, im.w, im.h, im.rgba.data(), true)) return "Could not save the picture.";
    side = std::max(im.w, im.h);
    if (const int i = ownCrosshair(file); i >= 0) {   // there may have been one of that name before
        owns[size_t(i)] = {};
        owns[size_t(i)].file = file;
    }
    return "";
}

void drawCrosshairAt(Renderer& r, const Crosshair& x, const CrosshairState& s, float cx, float cy, float zoom) {
    const double since = s.live ? s.t - s.hitAt : -1, sinceKill = s.live ? s.t - s.killAt : -1;
    // On or off, never in between: anything that fades starts over with every hit, 20 times a second.
    const bool lit = s.live && (s.lit || (since >= 0 && since < double(x.hitTime)));
    Color color = x.hitColored && lit ? x.hit : x.color;
    color.a = 255;
    const float grow = x.hitPulse && lit ? 1.2f : 1;
    if (Own* o = x.shape == CROSS_FILE ? ownPicture(r, x.own) : nullptr) {
        // At its own size every pixel of it is one of the screen.
        const float side = float(std::max(o->w, o->h));
        float q = std::round(x.size * float(r.height()) / 1080);
        if (std::fabs(q - side) <= 1) q = side;
        const int k = color.r == 255 && color.g == 255 && color.b == 255 ? 0 : 1, m = zoom >= 4 && q == side ? bigPicture(r, *o, k) : o->pic[k];
        q *= zoom * grow / side;
        const float w = std::round(float(o->w) * q), h = std::round(float(o->h) * q);
        r.quad(std::floor(cx - w / 2 + 0.5f), std::floor(cy - h / 2 + 0.5f), w, h, 0, 0, 1, 1, m, color);
    } else if (x.shape == CROSS_FILE) {   // the file is gone: better a plain cross than none
        Crosshair c = x;
        c.shape = CROSS_PLUS;
        drawCrosshairAt(r, c, s, cx, cy, zoom);
        return;
    } else if (x.shape > CROSS_NONE && x.shape <= CROSS_PICTURES) {
        static int pics[CROSS_PICTURES + 1] = {};
        int& p = pics[x.shape];
        if (!p) p = r.registerMaterial(strf("gfx/2d/crosshair%d", x.shape), Surface::Ui) + 1;
        // Quake Live's own rule: its size counts in 640ths of the screen's width
        const float q = std::round(x.size * float(r.width()) / 640 * zoom * grow);
        r.quad(std::round(cx - q / 2), std::round(cy - q / 2), q, q, 0, 0, 1, 1, p - 1, color);
    } else if (x.shape >= CROSS_DOT) {
        // How wide each shape is at a size of 1: as much as a picture of that size seems to be.
        static const float kWide[] = {0.2f, 0.2f, 0.75f, 0.75f, 0.75f, 0.9f, 0.5f, 0.75f, 0.6f};
        // Every edge lies on a whole pixel, so nothing is blurred. Measured at real size first: the enlarged view then
        // shows exactly those pixels.
        const float z = zoom > 1 ? std::round(zoom) : 1, unit = float(r.height()) / 1080 * std::min(zoom, 1.0f), ox = std::floor(cx),
            oy = std::floor(cy);
        auto px = [&](float v) { return std::max(std::round(v * unit), 1.0f); };
        const int k = x.shape;
        const bool solid = k == CROSS_DOT || k == CROSS_SQUARE;
        const float full = px(x.size * kWide[k - CROSS_DOT] * grow), w = std::min(px(x.thick), full), out = px(1);
        const float band = solid ? full : w, b0 = -std::floor(band / 2), b1 = b0 + band, mid = (b0 + b1) / 2,   // what both lines share
            gap = std::max(std::round(x.gap * unit - w / 2), 0.0f), tip = std::max(std::round((full - w) / 2), gap + 1);
        for (int pass = x.outline ? 0 : 1; pass < 2; pass++) {
            const float e = pass ? 0 : out, thick = (w + e * 2) * z, mx = ox + mid * z, my = oy + mid * z;
            const Color c = pass ? color : Color{0, 0, 0, 217};
            auto rect = [&](float x0, float y0, float x1, float y1, float round = 0) {
                r.box(ox + (x0 - e) * z, oy + (y0 - e) * z, (x1 - x0 + e * 2) * z, (y1 - y0 + e * 2) * z,
                    {c, c, {}, round > 0 ? (round + e) * z : 0, 0, false});
            };
            auto line = [&](float ax, float ay, float bx, float by) {
                r.line(mx + ax * z, my + ay * z, mx + bx * z, my + by * z, thick, c);
            };
            switch (k) {
            case CROSS_DOT: rect(b0, b0, b1, b1, full > 4 ? full / 2 : 0); break;
            case CROSS_SQUARE: rect(b0, b0, b1, b1); break;
            case CROSS_PLUS:
            case CROSS_T: {
                const bool top = k == CROSS_PLUS;
                if (gap == 0) {   // one piece, so the middle is filled
                    rect(b0, top ? b0 - tip : b0, b1, b1 + tip);
                    rect(b0 - tip, b0, b0 - (pass ? 0 : e * 2), b1);
                    rect(b1 + (pass ? 0 : e * 2), b0, b1 + tip, b1);
                } else {
                    if (top) rect(b0, b0 - tip, b1, b0 - gap);
                    rect(b0, b1 + gap, b1, b1 + tip);
                    rect(b0 - tip, b0, b0 - gap, b1);
                    rect(b1 + gap, b0, b1 + tip, b1);
                }
                break;
            }
            case CROSS_X: {   // the ends of a line are round and half its width long
                const float d = std::sqrt(0.5f), to = std::max(full / 2, 1.0f) * d * 1.2f, from = gap > 0 ? std::min((gap + w) * d, to - 0.5f) : 0;
                for (float a : {-1.0f, 1.0f}) for (float b : {-1.0f, 1.0f}) line(a * from, b * from, a * to, b * to);
                break;
            }
            case CROSS_CIRCLE: r.ring(mx, my, std::max((full - w) / 2, 1.0f) * z, thick, 0, 1, c); break;
            case CROSS_DIAMOND: {
                const float q = std::max((full - w) / 2, 1.0f);
                line(0, -q, q, 0);
                line(q, 0, 0, q);
                line(0, q, -q, 0);
                line(-q, 0, 0, -q);
                break;
            }
            default: {   // box and corners; the uprights fit between top and bottom
                const float q = std::max(std::round((full - w) / 2), 1.0f), arm = k == CROSS_CORNERS ? std::max(std::round(full * 0.2f), 1.0f) : 0;
                for (int side = 0; side < 2; side++) {
                    const float y0 = side ? b0 + q : b0 - q, y1 = y0 + w;
                    if (arm > 0) {
                        rect(b0 - q, y0, b0 - q + w + arm, y1);
                        rect(b1 + q - w - arm, y0, b1 + q, y1);
                        for (float x0 : {b0 - q, b1 + q - w}) rect(x0, side ? y0 - arm : y1, x0 + w, side ? y0 : y1 + arm);
                    } else {
                        rect(b0 - q, y0, b1 + q, y1);
                        const float x0 = side ? b1 + q - w : b0 - q;
                        rect(x0, b0 - q + w, x0 + w, b1 + q - w);
                    }
                }
            }
            }
            if (x.dot && !solid) {
                float d = px(2);
                if (std::fmod(d + w, 2.0f) > 0.5f) d += 1;   // or it could not sit in the middle
                rect(mid - d / 2, mid - d / 2, mid + d / 2, mid + d / 2);
            }
        }
    }
    if (x.marker) {
        const bool kill = sinceKill >= 0 && sinceKill < 420;
        const double q = kill ? sinceKill / 420 : x.marker == 1 && lit ? 0 : x.marker == 1 && since >= 0 ? since / 170 : 2;
        if (q >= 1) return;
        const float m = float(r.height()) / 1080 * zoom * (kill ? 1.5f : 1), a0 = 9 * m, a1 = 18 * m;
        const u8 a = u8(255 * (1 - q * q));
        for (float sx : {-1.0f, 1.0f})
            for (float sy : {-1.0f, 1.0f}) {
                r.line(cx + sx * a0, cy + sy * a0, cx + sx * a1, cy + sy * a1, 4.4f * m, {0, 0, 0, u8(a * 0.7f)});
                r.line(cx + sx * a0, cy + sy * a0, cx + sx * a1, cy + sy * a1, 2.2f * m, {255, 255, 255, a});
            }
    }
}
