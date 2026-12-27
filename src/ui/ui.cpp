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

float Ui::cap(float x, float cy, std::string_view k, bool dark, int align) {
    const float w = std::max(width(Font::Strong, 16, k) + 14, 26.0f), x0 = x - w * float(align) / 2;
    box({x0, cy - 12, w, 24}, dark ? ink : hi, 3);
    text(Font::Strong, 16, x0 + w / 2, cy - 9.5f, k, dark ? hi : ink, 1);
    return w;
}

bool Ui::prompt(float& x, float cy, std::string_view k, std::string_view label) {
    const float kw = std::max(width(Font::Strong, 16, k) + 14, 26.0f), lw = width(Font::Strong, 20, label);
    const Rect q{x - 6, cy - 20, kw + lw + 22, 40};
    const bool h = hot(q);
    if (h) touch(q);
    const float t = anim(id(label, 71), h ? 1.0f : 0.0f, 40);
    cap(x, cy, k);
    text(Font::Strong, 20, x + kw + 10, cy - 12, label, mix(dim, hi, t));
    x += kw + lw + 10 + 34;
    return h && pressed;
}

// The main one is a block of bone. Under the mouse every one is red and reaches a little further.
bool Ui::button(Rect q, std::string_view label, Kind k, bool enabled, std::string_view shortcut) {
    const bool h = enabled && hot(q), main = k == Primary;
    if (h) { touch(q); main_ = main; }
    const int i = spot(q) + int(label.size());
    const float t = anim(id("button", i), h ? 1.0f : 0.0f, h ? 22.0f : 60.0f), p = anim(id("press", i), h && down ? 1.0f : 0.0f, h && down ? 0.1f : 90.0f);
    const float size = std::clamp(q.h * 0.46f, 19.0f, 46.0f), cy = q.y + q.h / 2, in = std::clamp(q.h * 0.42f, 16.0f, 36.0f);
    const Rect b{q.x, q.y, q.w + std::min(q.h * 0.16f, 12.0f) * t, q.h};
    const Color base = !enabled ? Color{244, 240, 232, 26} : main ? hi : Color{244, 240, 232, 34};
    slab(b, mix(mix(base, red, t), deepRed, p * 0.7f));
    const Color fg = !enabled ? a(mute, 170) : main ? mix(ink, hi, t) : mix(k == Danger ? Color{255, 140, 126, 255} : hi, hi, t);
    const float kw = shortcut.empty() || !enabled ? 0 : std::max(width(Font::Strong, 16, shortcut) + 14, 26.0f), end = q.h * kSlope * 0.62f;
    const float room = q.w - in - end - (kw > 0 ? kw + 22 : 8), w = width(Font::Title, size, label), z = w > room ? std::max(size * room / w, 15.0f) : size;
    word(Font::Title, z, q.x + in + 4 * t, cy + z * 0.35f, r.ellipsize(Font::Title, z * s, label, room * s), fg);
    if (kw > 0) cap(q.x + q.w - end - 10, cy, shortcut, main && t < 0.5f, 2);
    return h && pressed;
}

bool Ui::link(float& x, float y, std::string_view label, bool right, float size) {
    const float w = width(Font::Strong, size, label);
    if (right) x -= w;
    const Rect q{x - 10, y - 8, w + 20, size + 18};
    const bool h = hot(q);
    if (h) touch(q);
    const float t = anim(id("link", spot(q)), h ? 1.0f : 0.0f, h ? 24.0f : 70.0f);
    text(Font::Strong, size, x, y, label, mix(dim, hi, t));
    box({x, y + size * 1.24f, w * (0.35f + 0.65f * t), 2}, mix(a(hi, 90), red, t));
    x += right ? -30 : w + 30;
    return h && pressed;
}

float Ui::wordsWidth(const std::vector<std::string>& opt, float size, float gap) const {
    float w = -gap;
    for (auto& o : opt) w += width(Font::Strong, size, o) + gap;
    return std::max(w, 0.0f);
}

int Ui::words(float x, float cy, const std::vector<std::string>& opt, int sel, bool lit, int align, float size, float gap) {
    if (align) x -= wordsWidth(opt, size, gap) * float(align) / 2;
    int out = -1;
    const int me = spot({x, cy, 0, 0});
    float mx = 0, mw = 0;
    for (size_t n = 0; n < opt.size(); n++) {
        const float w = width(Font::Strong, size, opt[n]);
        const Rect q{x - gap / 2, cy - 22, w + gap, 44};
        const bool h = hot(q), on = int(n) == sel;
        if (h && !on) touch(q);
        const float t = anim(id("word", me + int(n) * 131), on ? 1.0f : h ? 0.75f : 0.0f, 30);
        text(Font::Strong, size, x, cy - size * 0.58f, opt[n], mix(lit ? Color{255, 190, 180, 255} : mute, hi, t));
        if (on) { mx = x; mw = w; }
        if (h && pressed && !on) out = int(n);
        x += w + gap;
    }
    if (mw > 0) {
        const Rect m = glide(id("words", me), {mx, 0, mw, 3}, 34);
        box({m.x, cy + size * 0.68f, m.w, 3}, lit ? hi : red);
    }
    return out;
}

int Ui::tabs(float x, float y, const std::vector<std::string>& names, int sel, float size, float gap, float most) {
    float all = -gap;
    for (auto& n : names) all += width(Font::Strong, size, n) + gap;
    if (all > most) { const float k = most / all; gap *= k; size = std::max(size * std::max(k, 0.8f), 16.0f); }
    int out = -1;
    float mx = 0, mw = 0;
    for (size_t n = 0; n < names.size(); n++) {
        const float w = width(Font::Strong, size, names[n]);
        const Rect q{x - gap / 2, y - 12, w + gap, size + 26};
        const bool h = hot(q), on = int(n) == sel;
        if (h && !on) touch(q);
        const float t = anim(id("tab", int(n) * 131 + int(y)), on ? 1.0f : h ? 0.8f : 0.0f, 30);
        text(Font::Strong, size, x, y, names[n], mix(a(hi, 150), hi, t));
        if (on) { mx = x; mw = w; }
        if (h && pressed && !on) out = int(n);
        x += w + gap;
    }
    if (mw > 0) {
        const Rect m = glide(id("tabs", int(y)), {mx, 0, mw, 4}, 40);
        box({m.x, y + size * 1.36f, m.w, 4}, red);
    }
    return out;
}

int Ui::stepper(float right, float cy, float w, const std::string& now, int which, int n, bool lit) {
    int out = 0;
    const float x0 = right - w;
    for (int k : {-1, 1}) {
        const Rect b{k < 0 ? x0 : right - 40, cy - 20, 40, 40};
        const bool can = which < 0 || n <= 0 || (k < 0 ? which > 0 : which < n - 1), h = can && hot(b);
        if (h) touch(b);
        const float t = anim(id("arrow", spot({right, cy, 0, 0}) + k), h ? 1.0f : 0.0f, h ? 22.0f : 60.0f);
        icon(k < 0 ? "\uE76B" : "\uE76C", 15, b.x + 20 + float(k) * 3 * t, cy, !can ? a(hi, 50) : mix(lit ? Color{255, 206, 198, 255} : dim, hi, t));
        if (h && pressed) out = k;
    }
    textFit(Font::Strong, kText, right - w / 2, cy - 13, w - 86, now, hi, 1);
    if (which >= 0 && n > 1 && n <= 12) {   // which one of how many
        const float dw = std::min(14.0f, (w - 110) / float(n)), a0 = right - w / 2 - dw * float(n) / 2;
        for (int i = 0; i < n; i++) box({a0 + float(i) * dw + 1.5f, cy + 17, dw - 3, 3}, i == which ? lit ? hi : red : a(hi, 60));
    }
    return out;
}

bool Ui::slider(Rect q, float& v, float lo, float top, float step, int i, const char* fmt, bool lit) {
    const float vw = 88, tx = q.x, tw = q.w - vw - 14, cy = q.y + q.h / 2;
    const Rect val{q.x + q.w - vw, cy - 19, vw, 38}, area{tx - 12, q.y, tw + 24, q.h};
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
    if (typing || over) box({val.x + 10, cy + 15, vw - 10, 3}, typing ? hi : a(hi, 120));   // the number can be typed
    if (typing) text(Font::Strong, kText, q.x + q.w, cy - 13, typing_ + (caretOn() ? "|" : " "), hi, 2);
    else text(Font::Strong, kText, q.x + q.w, cy - 13, strf(fmt, double(v)), hi, 2);   // NOLINT: from the settings table
    const float th = 6 + 2 * t;
    box({tx, cy - th / 2, tw, th}, lit ? Color{70, 6, 2, 150} : a(hi, 44));
    if (k > 0.002f) box({tx, cy - th / 2, tw * k, th}, hi);
    const float kh = 22 + 6 * t;
    lean({tx + tw * k - 5, cy - kh / 2, 10, kh}, hi, -kh * kSlope);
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
    const float t = anim(id("fieldh", who), h || e ? 1.0f : 0.0f, 30), on = anim(id("field", who), e ? 1.0f : 0.0f, 40);
    box(q, {10, 9, 11, 150});
    box({q.x, q.y + q.h - 2, q.w, 2}, a(hi, int(70 + 90 * t)));
    if (on > 0.01f) box({q.x, q.y + q.h - 3, q.w * on, 3}, red);
    clip({q.x + 14, q.y, q.w - 26, q.h});
    const float sz = 21, y = q.y + q.h / 2 - 12.5f, mw = q.w - 32, w = width(Font::Body, sz, v),
        off = e && w > mw ? w - mw : 0;
    if (v.empty() && !e) text(Font::Body, sz, q.x + 14, y, hint, dim);
    else text(Font::Body, sz, q.x + 14 - off, y, v, hi);
    if (e && caretOn()) box({q.x + 15 - off + w, q.y + 11, 2, q.h - 22}, hi);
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
    box({bx + 1 - t, v.y + (v.h - th) * (p / mx), 4 + 2 * t, th}, mix(a(hi, 80), hi, t));
    return std::round(p * s) / s;
}

void Ui::drawTooltip() {
    if (tip.empty()) return;
    const float w = width(Font::Strong, 18, tip) + 24;
    const Vec2 m = at();
    const float x = std::min(m.x + 14, W - w - 8), y = m.y + 24 + 34 > H ? m.y - 42 : m.y + 24;
    box({x, y, w, 34}, hi);
    text(Font::Strong, 18, x + 12, y + 6, tip, ink);
}

void Ui::drawToasts() {   // short news from the right edge, out of the way of everything
    float y = 150;
    for (auto& t : toasts_) {
        t.age += dt;
        const float in = ease(t.age / 240), out = std::clamp((4400 - t.age) / 180, 0.0f, 1.0f);
        if (out <= 0) continue;
        const bool trouble = t.c.r == bad.r && t.c.g == bad.g;
        const std::string plain = stripColors(t.t);
        const float w = width(Font::Strong, kText, plain) + 76, x = W - w * in * ease(out);
        lean({x + 12, y, w + 40, 54}, trouble ? red : hi, -54 * kSlope);
        text(Font::Strong, kText, x + 40, y + 13, plain, trouble ? hi : ink);
        y += 64 * out;
    }
    std::erase_if(toasts_, [](auto& t) { return t.age > 4400; });
}

bool Ui::colorPicker(Rect q, u32& c, int i) {   // saturation and brightness, hue, and ten common colours
    u8 rgb[3] = {u8(c >> 24), u8(c >> 16), u8(c >> 8)};
    float h = anim_.count(i + 40) ? anim_[i + 40] : 0, sa = 0, v = 0, hh = h;
    rgbToHsv(rgb, hh, sa, v);
    if (sa > 0.02f && v > 0.02f && drag_ != i + 1) { h = hh; anim_[i + 40] = h; }
    bool ch = false;
    const Rect sv{q.x, q.y, q.w, q.h - 66}, hu{q.x, q.y + q.h - 56, q.w, 18};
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
    ring(kx, ky, 9, 6, 0, 1, {0, 0, 0, 255});
    ring(kx, ky, 9, 3, 0, 1, {255, 255, 255, 255});
    unclip();
    lean({hu.x + h * hu.w - 5, hu.y - 6, 10, hu.h + 12}, {0, 0, 0, 255}, -(hu.h + 12) * kSlope);
    lean({hu.x + h * hu.w - 3, hu.y - 4, 6, hu.h + 8}, hi, -(hu.h + 8) * kSlope);
    static const u32 sw[] = {0xff0000ff, 0xff7a00ff, 0xffff00ff, 0x00ff00ff, 0x00ffffff, 0x3d7bffff, 0xb400ffff,
        0xff00ffff, 0xffffffff, 0x101010ff};
    const float cw = q.w / 10;
    for (int k = 0; k < 10; k++) {
        const Rect b{q.x + float(k) * cw, q.y + q.h - 28, cw, 28};
        const bool w = hot(b);
        box({b.x, b.y - (w ? 4.0f : 0.0f), b.w, b.h + (w ? 4.0f : 0.0f)}, {u8(sw[k] >> 24), u8(sw[k] >> 16), u8(sw[k] >> 8), 255});
        if (clicked(b)) { c = sw[k]; ch = true; }
    }
    return ch;
}
