#include "game/crosshair.h"
#include "game/looks.h"
#include "core/settings.h"

static Color blend(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto f = [&](u8 x, u8 y) { return u8(float(x) + (float(y) - float(x)) * t + 0.5f); };
    return {f(a.r, b.r), f(a.g, b.g), f(a.b, b.b), f(a.a, b.a)};
}

Color crosshairWheel(int i) {
    const u32 k = u32(strtoul(wheelColor(i), nullptr, 16));
    return {u8(k >> 16), u8(k >> 8), u8(k), 255};
}

const char* crosshairName(int shape) {
    static const char* n[] = {"Dot", "Square", "Cross", "T", "X", "Circle", "Box", "Corners", "Diamond"};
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
    x.hitTime = std::max(c.find("cg_crosshairHitTime")->f, 20.0f);
    x.marker = c.find("cg_hitMarker")->i;
    return x;
}

void drawCrosshairAt(Renderer& r, const Crosshair& x, const CrosshairState& s, float cx, float cy, float zoom) {
    const double since = s.live ? s.t - s.hitAt : -1, sinceKill = s.live ? s.t - s.killAt : -1;
    Color color = x.color;
    if (x.hitColored && since >= 0 && since < double(x.hitTime))   // full for the first quarter, so a steady beam gives a steady colour
        color = blend(x.color, x.hit, std::min((1 - float(since) / x.hitTime) * 1.35f, 1.0f));
    color.a = 255;
    const float grow = x.hitPulse && since >= 0 ? 1 + 0.25f * float(std::exp(-since / 80)) : 1;
    if (x.shape > CROSS_NONE && x.shape <= CROSS_PICTURES) {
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
        const double q = kill ? sinceKill / 420 : x.marker == 1 && since >= 0 ? since / 170 : 2;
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
