#include "ui/ui.h"
using namespace theme;

void hsvToRgb(float h, float s, float v, u8* o) {
    for (int i = 0; i < 3; i++) {
        float k = std::fmod(h * 6 + (i == 0 ? 0.0f : i == 1 ? 4.0f : 2.0f), 6.0f),
            c = std::clamp(std::fabs(k - 3) - 1, 0.0f, 1.0f);
        o[i] = u8(255 * v * (1 - s + s * c) + 0.5f);
    }
}

void rgbToHsv(const u8* c, float& h, float& s, float& v) {
    float r = c[0] / 255.0f, g = c[1] / 255.0f, b = c[2] / 255.0f, mx = std::max({r, g, b}), mn = std::min({r, g, b}),
        d = mx - mn;
    v = mx;
    s = mx > 0 ? d / mx : 0;
    if (d > 0) { h = mx == r ? std::fmod((g - b) / d + 6, 6.0f) : mx == g ? (b - r) / d + 2 : (r - g) / d + 4; h /= 6; }
}

std::string trimmed(float v, int decimals) {
    std::string s = strf("%.*f", decimals, double(v));
    if (s.find('.') != s.npos) {
        while (s.back() == '0') s.pop_back();
        if (s.back() == '.') s.pop_back();
    }
    return s == "-0" ? "0" : s;
}

static bool caretOn() { return (nowNs() / 530000000) % 2 == 0; }

float Ui::paragraph(Font f, float size, float x, float y, float w, std::string_view t, Color c) {
    std::string l;
    size_t i = 0;
    const float step = std::round(size * 1.4f);
    while (i < t.size()) {
        size_t e = t.find(' ', i);
        if (e == t.npos) e = t.size();
        const std::string wd(t.substr(i, e - i));
        if (!l.empty() && width(f, size, l + wd) > w) {
            text(f, size, x, y, l, c);
            y += step;
            l.clear();
        }
        l += wd + " ";
        i = e + 1;
    }
    if (!l.empty()) { text(f, size, x, y, l, c); y += step; }
    return y;
}

// A key as it lies on the desk: its top, and the front of it in the shade. c: what it is made of; what is on it is the opposite.
void Ui::cap(float right, float cy, std::string_view k, Color c, Color) {
    const float w = std::max(width(Font::Strong, 16, k) + 18, 28.0f);
    const bool dark = c.r * 3 + c.g * 6 + c.b < 1200;
    auto shade = [&](float f) { return Color{u8(float(c.r) * f), u8(float(c.g) * f), u8(float(c.b) * f), c.a}; };
    lit({right - w, cy - 12, w, 27}, White, 0, 0, 0, 8, shade(dark ? 0.35f : 0.52f));
    lit({right - w, cy - 14, w, 25}, White, 0, 0, 0, 0, shade(dark ? 1.0f : 0.88f));
    text(Font::Strong, 16, right - w / 2, cy - 11.5f, k, dark ? Color{255, 214, 184, 255} : ink, 1);
}

// Letters struck into the metal: their lower edge catches the light.
static void struck(Ui& u, Font f, float size, float x, float y, std::string_view t, int align, float apart) {
    u.caps(f, size, x, y + std::max(1.0f, 1.4f / u.s), t, {255, 190, 130, 96}, align, apart);
    u.caps(f, size, x, y, t, {24, 8, 2, 255}, align, apart);
}

bool Ui::button(Rect q, std::string_view label, Kind k, bool enabled, std::string_view shortcut) {
    const bool h = enabled && hot(q), main = k == Primary;
    if (h) { touch(q); main_ = main; }
    const int i = spot(q) + int(label.size());
    const float t = anim(id("button", i), h ? 1.0f : 0.0f, h ? 26.0f : 60.0f), p = pressing(id("press", i), h && down);
    const float size = std::clamp(q.h * (main ? 0.46f : 0.40f), 19.0f, 34.0f), cy = q.y + q.h / 2, ty = cy - size * 0.58f, apart = 0.045f;
    const Font f = main && q.h > 60 ? Font::Display : Font::Title;
    if (!enabled) lit(q, Steel, 0, 0, 0, 14, {17, 17, 19, 120});   // the same plate, gone out
    else if (main) lit(q, Hot, t, p, 0, std::clamp(q.h * 0.85f, 26.0f, 64.0f));
    else lit(q, Steel, t, p, 0, 18);
    const Color fg = !enabled ? a(mute, 150) : mix(k == Danger ? bad : mix(Color{226, 229, 235, 255}, hi, t), ink, p * 1.6f);
    auto put = [&](float x, float room, int align) {
        const float w = capsWidth(f, size, label, apart), z = w > room ? std::max(size * room / w, 16.0f) : size;
        const float yy = ty + (size - z) * 0.58f;
        if (capsWidth(f, z, label, apart) > room) textFit(f, z, x, yy, room, upper(label), main && enabled ? Color{24, 8, 2, 255} : fg, align);
        else if (main && enabled) struck(*this, f, z, x, yy, label, align, apart);
        else caps(f, z, x, yy, label, fg, align, apart);
    };
    if (shortcut.empty() || !enabled) put(q.x + q.w / 2, q.w - 20, 1);
    else {   // the name on the left, the key that does the same on the right
        const float in = std::min(q.h * 0.38f, 28.0f), kw = std::max(width(Font::Strong, 16, shortcut) + 18, 28.0f);
        put(q.x + in, q.w - in * 2 - kw - 12, 0);
        cap(q.x + q.w - std::max(in * 0.8f, 14.0f), cy, shortcut, main ? Color{52, 17, 5, 255} : mix(Color{176, 182, 192, 255}, hi, t), clear);
    }
    return h && pressed;
}

bool Ui::link(float& x, float y, std::string_view label, bool right, float size) {
    const float w = width(Font::Strong, size, label);
    if (right) x -= w;
    const Rect q{x - 8, y - 6, w + 16, size + 14};
    const bool h = hot(q);
    if (h) touch(q);
    const float t = anim(id("link", spot(q)), h ? 1.0f : 0.0f, h ? 30.0f : 70.0f), ly = y + size * 1.26f;
    text(Font::Strong, size, x, y, label, mix(dim, hi, t));
    box({x, ly, w, 1}, theme::hair);
    if (t > 0.01f) {   // its line lights up from where the mouse is
        const float m = std::clamp(at().x, x, x + w), l = lerp(m, x, t), e = lerp(m, x + w, t);
        grad({l, ly - 5, e - l, 6}, a(hi, 0), a(hi, int(46 * t)), false);
        box({l, ly, e - l, 2}, a(hi, int(255 * std::min(t * 2, 1.0f))));
    }
    x += right ? -28 : w + 28;
    return h && pressed;
}

bool Ui::toggle(float right, float y, bool on) {   // off to the left and dark, on to the right and light
    const Rect q{right - 56, y - 1, 56, 28}, r0{q.x - 10, q.y - 9, q.w + 20, q.h + 18};
    const bool h = hot(r0);
    if (h) touch(r0);
    const float k = anim(id("switch", spot(q)), on ? 1.0f : 0.0f, 34), t = anim(id("switchh", spot(q)), h ? 1.0f : 0.0f, 30);
    lit(q, Groove, t);
    if (k > 0.01f) {
        const float f = fade;
        fade *= k;
        lit(q, White, t, 0, 0.55f, 20);
        fade = f;
    }
    const Rect n{q.x + 4 + k * 24, q.y + 4, 24, 20};
    lit(n, White, 0, 0, 0, 6, mix(mix(Color{150, 156, 167, 255}, hi, t), {22, 25, 31, 255}, k));
    box({n.x + 11, n.y + 5, 2, 10}, mix(Color{40, 44, 52, 255}, hi, k));   // a notch to hold it by
    return h && pressed;
}

int Ui::segments(Rect q, const std::vector<std::string>& opt, int sel) {
    int out = -1;
    lit(q, Groove);
    const float w = (q.w - 6) / float(opt.size()), size = std::clamp(q.h * 0.46f, 18.0f, 20.0f);
    auto show = [&](bool on) {
        for (size_t n = 0; n < opt.size(); n++) {
            const Rect c{q.x + 3 + float(n) * w, q.y + 3, w, q.h - 6};
            const bool ho = !on && hot(c);
            if (ho) touch(c);
            if (ho && int(n) != sel) lit(c, Steel, 1, 0, 0, 0, {40, 45, 54, 120});
            textFit(Font::Strong, size, c.x + w / 2, c.y + c.h / 2 - size * 0.58f, w - 12, opt[n], on ? ink : ho ? hi : dim, 1);
            if (ho && pressed && int(n) != sel) out = int(n);
        }
    };
    show(false);
    if (sel >= 0) {   // measured from the control, so it stays on it when that moves
        Rect m = glide(id("segments", spot(q)), {3 + float(sel) * w, 3, w, q.h - 6});
        m.x += q.x;
        m.y += q.y;
        mark(m, show, 0.7f);
    }
    return out;
}

int Ui::stepper(float right, float y, float w, const std::string& now, int which, int n) {
    int out = 0;
    const Rect q{right - w, y, w, 36};
    lit(q, Groove);
    for (int k : {-1, 1}) {
        const Rect b{k < 0 ? q.x + 3 : right - 39, y + 3, 36, 30};
        const bool can = which < 0 || n <= 0 || (k < 0 ? which > 0 : which < n - 1), h = can && hot(b);
        const int i = id("arrow", spot(q) + k);
        const float t = anim(i, h ? 1.0f : 0.0f, h ? 26.0f : 60.0f), p = pressing(id("arrowp", spot(q) + k), h && down);
        if (h) touch(b);
        lit(b, Steel, t, p, 0, 10, can ? Color{38, 43, 52, 235} : Color{24, 26, 31, 120});
        icon(k < 0 ? "\uE76B" : "\uE76C", 13, b.x + 18 + float(k) * t, y + 18, can ? mix(mix(dim, hi, t), ink, p * 1.6f) : a(mute, 90));
        if (h && pressed) out = k;
    }
    const bool dots = which >= 0 && n > 1 && n <= 12;
    textFit(Font::Strong, 20, right - w / 2, y + (dots ? 3.0f : 6.0f), w - 82, now, hi, 1);
    if (dots) {   // which one of how many
        const float dw = std::min(14.0f, (w - 110) / float(n)), x0 = right - w / 2 - dw * float(n) / 2;
        for (int i = 0; i < n; i++) box({x0 + float(i) * dw + 1.5f, y + 28, dw - 3, 2}, i == which ? hi : Color{255, 255, 255, 60});
    }
    return out;
}

float Ui::choiceWidth(const std::vector<std::string>& opt) const {
    float w = 6;
    for (auto& o : opt) w += width(Font::Strong, 19, o) + 26;
    return w;
}

int Ui::choice(float x, float y, const std::vector<std::string>& opt, int sel, float maxW, float h) {
    float pad = 13, size = 19;
    if (const float need = choiceWidth(opt); need > maxW) {   // tight rows give up padding first, then size
        pad = std::max(pad - (need - maxW) / (2 * float(opt.size())), 6.0f);
        float w = 6;
        for (auto& o : opt) w += width(Font::Strong, size, o) + pad * 2;
        if (w > maxW) size = std::max(size * maxW / w, 16.0f);
    }
    std::vector<Rect> at;
    const float x0 = x;
    x += 3;
    for (auto& o : opt) { at.push_back({x, y + 3, width(Font::Strong, size, o) + pad * 2, h - 6}); x += at.back().w; }
    lit({x0, y, x + 3 - x0, h}, Groove);
    int out = -1;
    auto show = [&](bool on) {
        for (size_t n = 0; n < opt.size(); n++) {
            const Rect& c = at[n];
            const bool ho = !on && hot({c.x, y, c.w, h});
            if (ho) touch(c);
            if (ho && int(n) != sel) lit(c, Steel, 1, 0, 0, 0, {40, 45, 54, 120});
            text(Font::Strong, size, c.x + c.w / 2, y + h / 2 - size * 0.58f, opt[n], on ? ink : ho ? hi : dim, 1);
            if (ho && pressed && int(n) != sel) out = int(n);
        }
    };
    show(false);
    if (sel >= 0 && size_t(sel) < at.size()) {
        const Rect& to = at[size_t(sel)];
        Rect m = glide(id("choice", spot({x0, y, 0, 0})), {to.x - x0, 3, to.w, to.h});
        m.x += x0;
        m.y += y;
        mark(m, show, 0.35f);
    }
    return out;
}

bool Ui::slider(Rect q, float& v, float lo, float top, float step, int i, const char* fmt) {
    const float vw = 92, tx = q.x + 8, tw = q.w - vw - 34, cy = q.y + q.h / 2;
    const Rect val{q.x + q.w - vw, cy - 17, vw, 34}, area{tx - 10, q.y, tw + 20, q.h};
    bool ch = false;
    if (typingId_ == i && editing != &typing_) typingId_ = 0;
    const bool typing = typingId_ == i, over = hot(val);
    if (over) {
        touch(val);
        if (pressed && !typing) {
            typing_ = trimmed(v);
            editing = &typing_;
            typingId_ = i;
        }
    }
    if (typing && (key == "ENTER" || (pressed && !over))) {   // clicking elsewhere keeps the number, too
        for (char& c : typing_) if (c == ',') c = '.';
        if (!typing_.empty()) { v = std::clamp(float(atof(typing_.c_str())), lo, top); ch = true; }
        editing = nullptr;
        typingId_ = 0;
    }
    const bool h = hot(area);
    if (h && pressed) drag_ = i;
    const bool d = drag_ == i && down;
    if (h || d) touch(area);
    if (d) {
        const float k = std::clamp((at().x - tx) / tw, 0.0f, 1.0f), n = std::round((lo + k * (top - lo)) / step) * step;
        if (n != v) { v = std::clamp(n, lo, top); ch = true; }
    } else if (h && wheel != 0 && key == "CTRLWHEEL") { v = std::clamp(v + (wheel > 0 ? step : -step), lo, top); ch = true; }
    const float k = std::clamp((v - lo) / (top - lo), 0.0f, 1.0f), t = anim(id("slide", i), h || d ? 1.0f : 0.0f, 30);
    // the number is the exact way in, so it looks like something to type into
    lit(val, Groove, anim(id("slidev", i), over ? 1.0f : 0.0f, 30), 0, typing ? 1.0f : 0.0f);
    if (typing)
        text(Font::Strong, 20, q.x + q.w - 12, cy - 12, typing_ + (caretOn() ? "|" : " "), hi, 2);
    else
        text(Font::Strong, 20, q.x + q.w - 12, cy - 12, strf(fmt, double(v)), hi, 2);   // NOLINT: from the settings table
    // a slot, the light in it up to the handle, and the handle
    lit({tx - 3, cy - 4, tw + 6, 8}, Groove, t * 0.5f);
    if (k > 0.004f) lit({tx, cy - 2, tw * k, 4}, White, 0, 0, 0.35f + 0.35f * t, 12, mix(Color{198, 203, 212, 255}, hi, t));
    const Rect n{tx + tw * k - 7, cy - 12, 14, 24};
    lit(n, White, t, 0, 0.7f * t, 16, mix(Color{222, 226, 232, 255}, hi, t));
    box({n.x + 6, n.y + 7, 2, 10}, {90, 96, 106, 255});
    return ch;
}

bool Ui::field(Rect q, std::string& v, std::string_view hint) {
    const bool h = hot(q);
    bool e = editing == &v;
    if (pressed) {
        if (h) {
            editing = &v;
            e = true;
        } else if (e) { editing = nullptr; e = false; }
    }
    if (h) touch(q);
    const int who = int(reinterpret_cast<uintptr_t>(&v) >> 3);
    lit(q, Groove, anim(id("fieldh", who), h ? 1.0f : 0.0f, 30), 0, anim(id("field", who), e ? 1.0f : 0.0f, 40), 0, {5, 6, 9, 170});
    clip({q.x + 14, q.y, q.w - 26, q.h});
    const float sz = 20, y = q.y + q.h / 2 - 12, mw = q.w - 32, w = width(Font::Body, sz, v),
        off = e && w > mw ? w - mw : 0;
    if (v.empty() && !e)
        text(Font::Body, sz, q.x + 14, y, hint, dim);
    else
        text(Font::Body, sz, q.x + 14 - off, y, v, hi);
    if (e && caretOn()) box({q.x + 15 - off + w, q.y + 10, 2, q.h - 20}, hi);
    unclip();
    return e && key == "ENTER";
}

void Ui::reveal(int i, float top, float bottom, float viewH) {
    float& to = scrollTo_[i];
    if (top < to) to = top;
    if (bottom > to + viewH) to = bottom - viewH;
}

float Ui::scroll(Rect v, float content, int i) {
    const float mx = std::max(content - v.h, 0.0f);
    float& to = scrollTo_[i];
    if (hot(v) && wheel != 0 && key != "CTRLWHEEL") to -= wheel * 120;
    if (mx <= 0) { to = 0; return anim(id("scroll", i), 0, 45); }
    const float th = std::max(v.h * v.h / content, 44.0f), bx = v.x + v.w - 6;
    const Rect grabArea{bx - 8, v.y, 22, v.h};
    const bool h = hot(grabArea);
    if (h && pressed) {
        drag_ = i;
        grab_ = at().y - (v.y + (v.h - th) * (to / mx));
        if (grab_ < 0 || grab_ > th) grab_ = th / 2;
    }
    if (drag_ == i && down) to = std::clamp((at().y - grab_ - v.y) / (v.h - th), 0.0f, 1.0f) * mx;
    to = std::clamp(to, 0.0f, mx);
    const float p = anim(id("scroll", i), to, 45);
    const float t = anim(id("scrollbar", i), h || drag_ == i ? 1.0f : 0.0f, 40);
    box({bx + 2, v.y, 2, v.h}, {255, 255, 255, 16});
    box({bx + 1 - t, v.y + (v.h - th) * (p / mx), 4 + 2 * t, th}, mix(Color{255, 255, 255, 90}, hi, t));
    return std::round(p * s) / s;
}

void Ui::drawTooltip() {
    if (tip.empty()) return;
    const float w = width(Font::Strong, 18, tip) + 24;
    const Vec2 m = at();
    const float x = std::min(m.x + 14, W - w - 8), y = m.y + 24 + 34 > H ? m.y - 42 : m.y + 24;
    lit({x, y, w, 34}, White, 0, 0, 0.4f, 22);
    text(Font::Strong, 18, x + 12, y + 6, tip, ink);
}

void Ui::drawToasts() {   // short news at the top, out of the way of everything
    float y = 112;
    for (auto& t : toasts_) {
        t.age += dt;
        const float in = ease(t.age / 260), k = std::min(in, std::clamp((4600 - t.age) / 200, 0.0f, 1.0f));
        if (k <= 0) continue;
        const bool trouble = t.c.r == bad.r && t.c.g == bad.g;
        const float w = width(Font::Strong, 21, t.t) + 52;
        const Rect q{W / 2 - w / 2, y - (1 - in) * 20, w, 50};
        const float f = fade;
        fade *= k;
        lit(q, White, 0, 0, 0.7f, 26, trouble ? bad : hi);
        fade = f;
        text(Font::Strong, 21, W / 2, q.y + 12, stripColors(t.t), a(ink, int(255 * k)), 1);
        y += 60 * k;
    }
    std::erase_if(toasts_, [](auto& t) { return t.age > 4600; });
}

bool Ui::colorPicker(Rect q, u32& c, int i) {   // saturation and brightness, hue, and ten common colours
    u8 rgb[3] = {u8(c >> 24), u8(c >> 16), u8(c >> 8)};
    float h = anim_.count(i + 40) ? anim_[i + 40] : 0, sa = 0, v = 0, hh = h;
    rgbToHsv(rgb, hh, sa, v);
    if (sa > 0.02f && v > 0.02f && drag_ != i + 1) { h = hh; anim_[i + 40] = h; }
    bool ch = false;
    const Rect sv{q.x, q.y, q.w, q.h - 60}, hu{q.x, q.y + q.h - 50, q.w, 16};
    u8 pure[3];
    hsvToRgb(h, 1, 1, pure);
    grad(sv, {255, 255, 255, 255}, {pure[0], pure[1], pure[2], 255}, true);
    grad(sv, {0, 0, 0, 0}, {0, 0, 0, 255}, false);
    for (int k = 0; k < 6; k++) {
        u8 x0[3], x1[3];
        hsvToRgb(float(k) / 6, 1, 1, x0);
        hsvToRgb(float(k + 1) / 6, 1, 1, x1);
        grad({hu.x + hu.w * float(k) / 6, hu.y, hu.w / 6 + 0.5f, hu.h}, {x0[0], x0[1], x0[2], 255},
            {x1[0], x1[1], x1[2], 255}, true);
    }
    if (hot(sv) && pressed) drag_ = i;
    if (hot({hu.x, hu.y - 6, hu.w, hu.h + 12}) && pressed) drag_ = i + 1;
    if (hot(sv) || hot(hu)) cursorHand = true;
    const Vec2 m = at();
    if (down && drag_ == i) {
        sa = std::clamp((m.x - sv.x) / sv.w, 0.0f, 1.0f);
        v = 1 - std::clamp((m.y - sv.y) / sv.h, 0.0f, 1.0f);
        ch = true;
    }
    if (down && drag_ == i + 1) {
        h = std::clamp((m.x - hu.x) / hu.w, 0.0f, 0.9999f);
        anim_[i + 40] = h;
        if (sa < 0.02f) sa = 1;
        if (v < 0.02f) v = 1;
        ch = true;
    }
    if (ch) { hsvToRgb(h, sa, v, rgb); c = u32(rgb[0]) << 24 | u32(rgb[1]) << 16 | u32(rgb[2]) << 8 | 255; }
    const float kx = sv.x + sa * sv.w, ky = sv.y + (1 - v) * sv.h;
    clip({sv.x - 8, sv.y - 8, sv.w + 16, sv.h + 16});
    box({kx - 7, ky - 7, 14, 14}, {rgb[0], rgb[1], rgb[2], 255}, 0, {0, 0, 0, 255}, 4);
    box({kx - 6, ky - 6, 12, 12}, clear, 0, {255, 255, 255, 255}, 2);
    unclip();
    lit(sv, Frame, 0, 0, 0, 0, {0, 0, 0, 1}, 0, -1);
    lit(hu, Frame, 0, 0, 0, 0, {0, 0, 0, 1}, 0, -1);
    lit({hu.x + h * hu.w - 5, hu.y - 4, 10, hu.h + 8}, White, 0, 0, 0, 8);
    static const u32 sw[] = {0xff0000ff, 0xff7a00ff, 0xffff00ff, 0x00ff00ff, 0x00ffffff, 0x3d7bffff, 0xb400ffff,
        0xff00ffff, 0xffffffff, 0x101010ff};
    const float cw = q.w / 10;
    for (int k = 0; k < 10; k++) {
        const Rect b{q.x + float(k) * cw, q.y + q.h - 24, cw, 24};
        box(b, {u8(sw[k] >> 24), u8(sw[k] >> 16), u8(sw[k] >> 8), 255});
        if (hot(b)) box(b, clear, 0, hi, 2);
        if (clicked(b)) { c = sw[k]; ch = true; }
    }
    return ch;
}
