#include "game/crosshair.h"
#include "game/looks.h"

static Color blend(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto f = [&](u8 x, u8 y) { return u8(float(x) + (float(y) - float(x)) * t + 0.5f); };
    return {f(a.r, b.r), f(a.g, b.g), f(a.b, b.b), f(a.a, b.a)};
}

Color crosshairWheel(int i) {
    if (i < 1 || i >= 26) return {255, 255, 255, 255};
    const float h = float(i - 1) / 25 * 6;
    auto k = [&](float o) { return u8(255 * std::clamp(std::fabs(std::fmod(h + o, 6.0f) - 3) - 1, 0.0f, 1.0f)); };
    return {k(0), k(4), k(2), 255};
}

Crosshair crosshairFromSettings(Console& c) {
    auto F = [&](const char* n) { return c.find(n)->f; };
    Crosshair x;
    x.type = c.find("cg_crosshairType")->i;
    x.image = c.find("cg_drawCrosshair")->i;
    x.size = F("cg_crosshairSize");
    x.color = toColor(c.find("cg_crosshairRGB")->value, crosshairWheel(c.find("cg_crosshairColor")->i));
    x.opacity = std::clamp(F("cg_crosshairOpacity"), 0.05f, 1.0f);
    x.length = F("cg_chLength");
    x.gap = F("cg_chGap");
    x.thick = F("cg_chThickness");
    x.outline = F("cg_chOutline");
    x.dot = F("cg_chDot");
    x.circle = F("cg_chCircle");
    x.rotate = F("cg_chRotate");
    x.top = c.find("cg_chTop")->i;
    x.square = F("cg_chSquare");
    x.open = std::clamp(F("cg_chSquareOpen"), 0.0f, 0.9f);
    x.dotColor = toColor(c.find("cg_chDotRGB")->value, {0, 0, 0, 0});
    x.dark = toColor(c.find("cg_chOutlineRGB")->value, {0, 0, 0, 255});
    return x;
}

void crosshairToSettings(Console& c, const Crosshair& x) {
    auto S = [&](const char* n, float v) {
        std::string s = strf("%.2f", double(v));
        while (s.back() == '0') s.pop_back();
        if (s.back() == '.') s.pop_back();
        c.set(n, s);
    };
    S("cg_crosshairType", float(x.type));
    if (!x.type) { S("cg_drawCrosshair", float(x.image)); S("cg_crosshairSize", x.size); }
    c.set("cg_crosshairRGB", toHex(x.color));
    S("cg_crosshairOpacity", x.opacity);
    if (x.type) {
        S("cg_chLength", x.length);
        S("cg_chGap", x.gap);
        S("cg_chThickness", x.thick);
        S("cg_chOutline", x.outline);
        S("cg_chDot", x.dot);
        S("cg_chCircle", x.circle);
        S("cg_chRotate", x.rotate);
        S("cg_chTop", x.top);
        S("cg_chSquare", x.square);
        S("cg_chSquareOpen", x.open);
        c.set("cg_chDotRGB", x.dotColor.a ? toHex(x.dotColor) : "");
        c.set("cg_chOutlineRGB", toHex(x.dark));
    }
}

CrosshairReaction reactionFromSettings(Console& c) {
    // Quake Live's eight hit colours, for configs that only have the number
    static const Color old[8] = {
        {255, 255, 255, 255},
        {255, 40, 40, 255},
        {60, 255, 60, 255},
        {255, 235, 60, 255},
        {70, 110, 255, 255},
        {60, 235, 255, 255},
        {255, 80, 255, 255},
        {255, 255, 255, 255}
    };
    CrosshairReaction r;
    r.mode = CrosshairReaction::Mode(std::clamp(c.find("cg_crosshairHitStyle")->i, 0, 4));
    r.part = CrosshairReaction::Part(std::clamp(c.find("cg_crosshairHitPart")->i, 0, 3));
    r.hit = toColor(c.find("cg_crosshairHitRGB")->value, old[std::clamp(c.find("cg_crosshairHitColor")->i, 0, 7)]);
    r.strong = toColor(c.find("cg_crosshairHitRGB2")->value, {255, 235, 60, 255});
    r.killColor = !c.find("cg_crosshairKillRGB")->value.empty();
    r.kill = toColor(c.find("cg_crosshairKillRGB")->value, r.hit);
    r.fade = c.find("cg_crosshairHitFade")->i;
    r.time = std::max(c.find("cg_crosshairHitTime")->f, 20.0f);
    r.grow = c.find("cg_crosshairPulse")->f;
    r.markers = c.find("cg_hitMarker")->i;
    r.markerSize = std::clamp(c.find("cg_hitMarkerSize")->f, 0.3f, 4.0f);
    r.marker = toColor(c.find("cg_hitMarkerColor")->value);
    return r;
}

// Codes read like "QX1 L8 G4 T2 O1 D2 C0 R0 U1 A100 #00FF66". Unknown or missing parts keep their defaults.
std::string crosshairCode(const Crosshair& x) {
    auto n = [](float v) {
        std::string s = strf("%.2f", double(v));
        while (s.back() == '0') s.pop_back();
        if (s.back() == '.') s.pop_back();
        return s;
    };
    std::string more;   // only what is used, so older codes stay the same
    if (x.square > 0) more += " Q" + n(x.square);
    if (x.square > 0 && x.open > 0) more += " K" + n(x.open * 100);
    if (x.dotColor.a) more += strf(" @%02X%02X%02X", x.dotColor.r, x.dotColor.g, x.dotColor.b);
    if (x.dark.r | x.dark.g | x.dark.b) more += strf(" !%02X%02X%02X", x.dark.r, x.dark.g, x.dark.b);
    const std::string tail = strf(" A%d #%02X%02X%02X", int(x.opacity * 100 + 0.5f), x.color.r, x.color.g, x.color.b);
    return x.type ? "QX1 L" + n(x.length) + " G" + n(x.gap) + " T" + n(x.thick) + " O" + n(x.outline) + " D" + n(x.dot)
        + " C" + n(x.circle) + " R" + n(x.rotate) + " U" + (x.top ? "1" : "0") + more + tail
        : "QX1 I" + std::to_string(x.image) + " S" + n(x.size) + tail;
}

bool crosshairFromCode(const std::string& s, Crosshair& o) {
    auto a = Console::split(s);
    if (a.empty() || !iequals(a[0], "QX1")) return false;
    Crosshair x;
    bool any = false;
    for (size_t i = 1; i < a.size(); i++) {
        const std::string& p = a[i];
        if (p.size() < 2) continue;
        if (p[0] == '#' && p.size() == 7) {
            x.color = toColor("0x" + p.substr(1) + "ff", x.color);
            any = true;
            continue;
        }
        if ((p[0] == '@' || p[0] == '!') && p.size() == 7) {
            Color& to = p[0] == '@' ? x.dotColor : x.dark;
            to = toColor("0x" + p.substr(1) + "ff", to);
            any = true;
            continue;
        }
        const float v = float(atof(p.c_str() + 1));
        any = true;
        switch (p[0]) {
        case 'I': x.type = 0; x.image = std::clamp(int(v), 1, 29); break;
        case 'S': x.size = std::clamp(v, 4.0f, 100.0f); break;
        case 'L': x.length = std::clamp(v, 0.0f, 60.0f); break;
        case 'G': x.gap = std::clamp(v, 0.0f, 40.0f); break;
        case 'T': x.thick = std::clamp(v, 1.0f, 12.0f); break;
        case 'O': x.outline = std::clamp(v, 0.0f, 4.0f); break;
        case 'D': x.dot = std::clamp(v, 0.0f, 16.0f); break;
        case 'C': x.circle = std::clamp(v, 0.0f, 80.0f); break;
        case 'R': x.rotate = std::clamp(v, 0.0f, 90.0f); break;
        case 'U': x.top = v != 0; break;
        case 'Q': x.square = std::clamp(v, 0.0f, 60.0f); break;
        case 'K': x.open = std::clamp(v / 100, 0.0f, 0.9f); break;
        case 'A': x.opacity = std::clamp(v / 100, 0.1f, 1.0f); break;
        default: break;
        }
    }
    if (any) o = x;
    return any;
}

static Crosshair make(float l, float g, float t, float o, float d, float c, Color k, bool top = true, float rot = 0) {
    Crosshair x;
    x.length = l;
    x.gap = g;
    x.thick = t;
    x.outline = o;
    x.dot = d;
    x.circle = c;
    x.color = k;
    x.top = top;
    x.rotate = rot;
    return x;
}

static Crosshair square(float s, float open, float d, float rot, Color k) {
    Crosshair x = make(0, 0, 2, 1, d, 0, k, true, rot);
    x.square = s;
    x.open = open;
    return x;
}

const std::vector<std::pair<const char*, Crosshair>> kCrosshairs = {
    {"Dot", make(0, 0, 2, 1, 4, 0, {0, 255, 255, 255})},
    {"Big dot", make(0, 0, 2, 1, 8, 0, {90, 255, 120, 255})},
    {"Small cross", make(5, 3, 2, 1, 0, 0, {0, 255, 255, 255})},
    {"Classic plus", make(10, 0, 2, 1, 0, 0, {255, 255, 255, 255})},
    {"Open cross", make(8, 7, 2, 1, 0, 0, {90, 255, 120, 255})},
    {"Cross and dot", make(7, 6, 2, 1, 2, 0, {255, 255, 255, 255})},
    {"T shape", make(9, 5, 2, 1, 2, 0, {255, 230, 60, 255}, false)},
    {"Ring", make(0, 0, 2, 1, 2, 14, {255, 255, 255, 255})},
    {"Beam ring", make(0, 0, 3, 1, 0, 20, {0, 255, 255, 255})},
    {"Ring and cross", make(6, 14, 2, 1, 2, 14, {255, 120, 220, 255})},
    {"X", make(8, 5, 2, 1, 0, 0, {90, 255, 120, 255}, true, 45)},
    {"Heavy", make(12, 6, 4, 1.5f, 4, 0, {255, 70, 70, 255})},
    {"Square", square(8, 0, 2, 0, {255, 255, 255, 255})},
    {"Corners", square(12, 0.6f, 2, 0, {0, 255, 255, 255})},
    {"Diamond", square(9, 0, 2, 45, {255, 230, 60, 255})}
};

void drawCrosshairAt(Renderer& r, const Crosshair& x, const CrosshairReaction& re, const CrosshairState& s, float cx,
    float cy, float zoom) {
    const float k = float(r.height()) / 1080 * zoom;
    const double since = s.t - s.hitAt, sinceKill = s.t - s.killAt;
    Color hot = x.color;
    float amount = 0;
    if (s.live && re.mode != CrosshairReaction::None && since >= 0 && since < double(re.time)) {
        // stays full for the first quarter, so a steady beam gives a steady colour
        amount = re.fade ? 1 - float(since) / re.time : 1;
        if (re.fade) amount = std::min(amount * 1.35f, 1.0f);
        switch (re.mode) {
        case CrosshairReaction::Damage: hot = blend(re.hit, re.strong, float(s.damage - 5) / 95); break;
        case CrosshairReaction::Each: hot = s.streak & 1 ? re.hit : re.strong; break;
        case CrosshairReaction::Streak: hot = blend(re.hit, re.strong, float(s.streak - 1) / 14); break;
        default: hot = re.hit;
        }
    }
    if (s.live && re.killColor && sinceKill >= 0 && sinceKill < 600) {
        hot = re.kill;
        amount = sinceKill < 300 ? 1 : 1 - float(sinceKill - 300) / 300;
    }
    const u8 al = u8(x.opacity * 255);
    auto shade = [&](Color base, bool reacts) {
        Color c = reacts ? blend(base, hot, amount) : base;
        c.a = al;
        return c;
    };
    const auto P = re.part;
    const bool all = P == CrosshairReaction::All || !x.type;
    const float grow = s.live && since >= 0 ? 1 + re.grow * 0.5f * float(std::exp(-since / 80)) : 1;
    if (!x.type) {
        if (x.image > 0) {
            static int pics[30] = {};
            const int i = std::clamp(x.image, 1, 29);
            if (!pics[i]) pics[i] = r.registerMaterial(strf("gfx/2d/crosshair%d", i), Surface::Ui) + 1;
            // Quake Live's own rule: its size counts in 640ths of the screen's width
            const float q = std::round(std::max(x.size, 1.0f) * float(r.width()) / 640 * zoom * grow);
            r.quad(std::round(cx - q / 2), std::round(cy - q / 2), q, q, 0, 0, 1, 1, pics[i] - 1, shade(x.color, true));
        }
    } else {
        const Color lines = shade(x.color, all || P == CrosshairReaction::Lines),
            dot = shade(x.dotColor.a ? x.dotColor : x.color, all || P == CrosshairReaction::Dot);
        Color dark = shade(x.dark, P == CrosshairReaction::Outline);
        dark.a = u8(float(al) * (P == CrosshairReaction::Outline ? 0.85f + 0.15f * amount : 0.85f));
        // Every edge lies on a whole pixel, so nothing is blurred. Measured at real size first: the enlarged view then
        // shows exactly those pixels.
        const float z = zoom > 1 ? std::round(zoom) : 1, unit = zoom > 1 ? k / zoom : k, ox = std::floor(cx),
            oy = std::floor(cy);
        auto px = [&](float v, float least) { return v > 0 ? std::max(std::round(v * unit), least) : 0.0f; };
        const bool shape = x.length > 0 || x.square > 0;
        const float w = px(x.thick, 1), out = px(x.outline, 1), thickness = shape ? w : px(x.dot, 1),
            b0 = -std::floor(thickness / 2), b1 = b0 + thickness, mid = (b0 + b1) / 2,   // the band both lines share
            g = std::max(std::round(x.gap * unit * grow - w / 2), 0.0f),
            o = std::max(std::round((x.gap + x.length) * unit * grow - w / 2), g + 1), rot = deg2rad(x.rotate);
        float d = px(x.dot, 1);
        if (shape && d > 0 && std::fmod(d + w, 2.0f) > 0.5f) d += 1;   // or it could not sit in the middle
        for (int pass = out > 0 ? 0 : 1; pass < 2; pass++) {
            const float e = pass ? 0 : out;
            const Color c = pass ? lines : dark;
            auto rect = [&](float x0, float y0, float x1, float y1) {
                r.box(ox + (x0 - e) * z, oy + (y0 - e) * z, (x1 - x0 + e * 2) * z, (y1 - y0 + e * 2) * z,
                    {c, c, {}, 0, 0, false});
            };
            const float mx = ox + mid * z, my = oy + mid * z, sn = std::sin(rot), cs = std::cos(rot),
                thick = (w + e * 2) * z;
            auto line = [&](float ax, float ay, float bx, float by) {   // turned shapes, from the middle
                r.line(mx + (ax * cs - ay * sn) * z, my + (ax * sn + ay * cs) * z, mx + (bx * cs - by * sn) * z,
                    my + (bx * sn + by * cs) * z, thick, c);
            };
            if (x.length > 0 && rot == 0) {
                if (g == 0) {   // one piece, so the middle is filled
                    rect(b0, x.top ? b0 - o : b0, b1, b1 + o);
                    rect(b0 - o, b0, b0 - (pass ? 0 : e * 2), b1);
                    rect(b1 + (pass ? 0 : e * 2), b0, b1 + o, b1);
                } else {
                    if (x.top) rect(b0, b0 - o, b1, b0 - g);
                    rect(b0, b1 + g, b1, b1 + o);
                    rect(b0 - o, b0, b0 - g, b1);
                    rect(b1 + g, b0, b1 + o, b1);
                }
            } else if (x.length > 0)
                for (int i = x.top ? 0 : 1; i < 4; i++) {
                    const float a = float(i) * kPi / 2, sx = std::sin(a), sy = -std::cos(a), from = g + w,
                        to = std::max(o, from + 0.5f);   // the ends of a line are round and half its width long
                    line(sx * from, sy * from, sx * to, sy * to);
                }
            if (const float q = std::round(x.square * unit * grow); q > 0) {
                const float arm = x.open > 0 ? std::max(std::round((q + w / 2) * (1 - x.open)), 1.0f) : 0;
                if (rot != 0) {
                    const float in = x.open > 0 ? q - arm : 0;
                    for (float s0 : {-1.0f, 1.0f}) {
                        line(-q, s0 * q, -in, s0 * q);
                        line(q, s0 * q, in, s0 * q);
                        line(s0 * q, -q, s0 * q, -in);
                        line(s0 * q, q, s0 * q, in);
                    }
                } else
                    for (int side = 0; side < 2; side++) {
                        const float y0 = side ? b0 + q : b0 - q, y1 = y0 + w;   // top, bottom; the uprights fit between
                        if (arm > 0) {
                            rect(b0 - q, y0, b0 - q + w + arm, y1);
                            rect(b1 + q - w - arm, y0, b1 + q, y1);
                            for (float x0 : {b0 - q, b1 + q - w})
                                rect(x0, side ? y0 - arm : y1, x0 + w, side ? y0 : y1 + arm);
                        } else {
                            rect(b0 - q, y0, b1 + q, y1);
                            const float x0 = side ? b1 + q - w : b0 - q;
                            rect(x0, b0 - q + w, x0 + w, b1 + q - w);
                        }
                    }
            }
            if (const float rad = px(x.circle * grow, 2); rad > 0) r.ring(mx, my, rad * z, thick, 0, 1, c);
            if (d > 0) {
                const Color q = pass ? dot : dark;
                const float h = d / 2 + e;
                r.box(mx - h * z, my - h * z, h * 2 * z, h * 2 * z, {q, q, {}, d > 4 ? h * z : 0, 0, false});
            }
        }
    }
    if (s.live && re.markers) {
        const bool kill = sinceKill >= 0 && sinceKill < 420;
        const double q = kill ? sinceKill / 420 : re.markers == 1 && since >= 0 ? since / 170 : 2;
        if (q >= 1) return;
        const float m = k * (kill ? 1.5f : 1) * re.markerSize, a0 = 9 * m, a1 = 18 * m;
        Color c = kill && re.killColor ? re.kill : re.marker;
        c.a = u8(255 * (1 - q * q));
        for (int i = 0; i < 4; i++) {
            const float sx = i & 1 ? 1.0f : -1.0f, sy = i & 2 ? 1.0f : -1.0f;
            r.line(cx + sx * a0, cy + sy * a0, cx + sx * a1, cy + sy * a1, 4.4f * m, {0, 0, 0, u8(c.a * 0.7f)});
            r.line(cx + sx * a0, cy + sy * a0, cx + sx * a1, cy + sy * a1, 2.2f * m, c);
        }
    }
}
