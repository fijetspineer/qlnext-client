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

void Ui::cap(float right, float cy, std::string_view k, Color c, Color edge) {
    const float w = std::max(width(Font::Strong, 16, k) + 16, 28.0f);
    box({right - w, cy - 14, w, 28}, clear, 4, edge, 1);
    text(Font::Strong, 16, right - w / 2, cy - 10, k, c, 1);
}

bool Ui::button(Rect q, std::string_view label, Kind k, bool enabled, std::string_view shortcut) {
    const bool h = enabled && hot(q);
    if (h) { touch(q); main_ = k == Primary; }
    const float t = anim(id("button", spot(q) + int(label.size())), h ? 1.0f : 0.0f, 32), cut = k == Primary ? std::min(q.h * 0.30f, 20.0f) : 0;
    Color fg = k == Danger ? bad : hi;
    if (!enabled) {
        plate(q, panel, cut);
        fg = mute;
    } else if (k == Primary) {   // the one thing to do here
        if (t > 0.01f) {   // a second line around it while you are on it
            const float o = 3 + 3 * t;
            plate({q.x - o, q.y - o, q.w + o * 2, q.h + o * 2}, clear, cut + o * 0.6f, 4, a(hi, int(230 * t)), 2);
        }
        plate(q, mix(accent, {255, 122, 66, 255}, t), cut, 4, clear, 1, mix({232, 74, 18, 255}, accent, t));
        if (h && down) plate(q, {0, 0, 0, 50}, cut);
        fg = {14, 10, 8, 255};
    } else {
        box(q, mix(Color{255, 255, 255, 22}, h && down ? dim : hi, t));
        fg = mix(fg, ink, t > 0.5f ? 1.0f : 0.0f);
    }
    const float size = std::clamp(q.h * 0.42f, 19.0f, 32.0f), cy = q.y + q.h / 2, ty = cy - size * 0.58f, apart = 0.03f;
    if (shortcut.empty() || !enabled) {
        const float w = capsWidth(Font::Title, size, label, apart);
        if (w <= q.w - 16) caps(Font::Title, size, q.x + q.w / 2, ty, label, fg, 1, apart);
        else textFit(Font::Title, size, q.x + q.w / 2, ty, q.w - 16, upper(label), fg, 1);
    } else {   // the name on the left, the key that does the same on the right
        const float x = q.x + std::min(q.h * 0.40f, 26.0f) + (k == Primary ? 5 * t : 0), room = q.w - 70 - width(Font::Strong, 16, shortcut);
        if (capsWidth(Font::Title, size, label, apart) <= room) caps(Font::Title, size, x, ty, label, fg, 0, apart);
        else textFit(Font::Title, size, x, ty, room, upper(label), fg);
        cap(q.x + q.w - 18 - cut * 0.2f, cy, shortcut, fg, a(fg, 120));
    }
    return h && pressed;
}

bool Ui::link(float& x, float y, std::string_view label, bool right, float size) {
    const float w = width(Font::Strong, size, label);
    if (right) x -= w;
    const Rect q{x - 8, y - 6, w + 16, size + 14};
    const bool h = hot(q);
    if (h) touch(q);
    text(Font::Strong, size, x, y, label, h ? hi : dim);
    box({x, y + size * 1.24f, w, h ? 2.0f : 1.0f}, h ? hi : theme::hair);
    x += right ? -28 : w + 28;
    return h && pressed;
}

bool Ui::toggle(float right, float y, bool on) {   // off to the left and dark, on to the right and light
    const Rect q{right - 54, y, 54, 26}, r0{q.x - 10, q.y - 10, q.w + 20, q.h + 20};
    const bool h = hot(r0);
    if (h) touch(r0);
    const float k = anim(id("switch", spot(q)), on ? 1.0f : 0.0f, 34), t = anim(id("switchh", spot(q)), h ? 1.0f : 0.0f, 30);
    plate(q, mix(mix(Color{255, 255, 255, 34}, {255, 255, 255, 70}, t), hi, k), 7, 5);
    plate({q.x + 3 + k * 26, q.y + 3, 22, 20}, mix(mix(dim, hi, t), ink, k), 5, 5);
    return h && pressed;
}

int Ui::segments(Rect q, const std::vector<std::string>& opt, int sel) {
    int out = -1;
    box(q, {255, 255, 255, 22});
    const float w = q.w / float(opt.size()), size = std::clamp(q.h * 0.46f, 18.0f, 20.0f);
    auto show = [&](bool on) {
        for (size_t n = 0; n < opt.size(); n++) {
            const Rect c{q.x + float(n) * w, q.y, w, q.h};
            const bool ho = !on && hot(c);
            if (ho) touch(c);
            if (ho && int(n) != sel) box(c, hover);
            textFit(Font::Strong, size, c.x + w / 2, c.y + c.h / 2 - size * 0.58f, w - 12, opt[n], on ? ink : ho ? hi : dim, 1);
            if (ho && pressed && int(n) != sel) out = int(n);
        }
    };
    show(false);
    if (sel >= 0) {   // measured from the control, so it stays on it when that moves
        Rect m = glide(id("segments", spot(q)), {float(sel) * w, 0, w, q.h});
        m.x += q.x;
        m.y += q.y;
        mark(m, show);
    }
    return out;
}

int Ui::stepper(float right, float y, float w, const std::string& now) {
    int out = 0;
    box({right - w, y, w, 36}, {255, 255, 255, 22});
    for (int k : {-1, 1}) {
        const Rect b{k < 0 ? right - w : right - 36, y, 36, 36};
        const bool h = hot(b);
        if (h) { touch(b); box(b, down ? dim : hi); }
        icon(k < 0 ? "\uE76B" : "\uE76C", 13, b.x + 18, y + 18, h ? ink : dim);
        if (h && pressed) out = k;
    }
    textFit(Font::Strong, 20, right - w / 2, y + 6, w - 80, now, hi, 1);
    return out;
}

float Ui::choiceWidth(const std::vector<std::string>& opt) const {
    float w = 0;
    for (auto& o : opt) w += width(Font::Strong, 19, o) + 26;
    return w;
}

int Ui::choice(float x, float y, const std::vector<std::string>& opt, int sel, float maxW, float h) {
    float pad = 13, size = 19;
    if (const float need = choiceWidth(opt); need > maxW) {   // tight rows give up padding first, then size
        pad = std::max(pad - (need - maxW) / (2 * float(opt.size())), 6.0f);
        float w = 0;
        for (auto& o : opt) w += width(Font::Strong, size, o) + pad * 2;
        if (w > maxW) size = std::max(size * maxW / w, 16.0f);
    }
    std::vector<Rect> at;
    const float x0 = x;
    for (auto& o : opt) { at.push_back({x, y, width(Font::Strong, size, o) + pad * 2, h}); x += at.back().w; }
    box({x0, y, x - x0, h}, {255, 255, 255, 14});
    int out = -1;
    auto show = [&](bool on) {
        for (size_t n = 0; n < opt.size(); n++) {
            const Rect& c = at[n];
            const bool ho = !on && hot(c);
            if (ho) touch(c);
            if (ho && int(n) != sel) box(c, hover);
            text(Font::Strong, size, c.x + c.w / 2, y + h / 2 - size * 0.58f, opt[n], on ? ink : ho ? hi : dim, 1);
            if (ho && pressed && int(n) != sel) out = int(n);
        }
    };
    show(false);
    if (sel >= 0 && size_t(sel) < at.size()) {
        const Rect& to = at[size_t(sel)];
        Rect m = glide(id("choice", spot({x0, y, 0, 0})), {to.x - x0, 0, to.w, to.h});
        m.x += x0;
        m.y += y;
        mark(m, show);
    }
    return out;
}

bool Ui::slider(Rect q, float& v, float lo, float top, float step, int i, const char* fmt) {
    const float vw = 92, tx = q.x + 6, tw = q.w - vw - 30, cy = q.y + q.h / 2;
    const Rect val{q.x + q.w - vw, cy - 17, vw, 34}, area{tx - 8, q.y, tw + 16, q.h};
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
    box(val, typing ? ink : over ? hover : Color{255, 255, 255, 22}, 0, typing ? hi : clear, 2);
    if (typing)
        text(Font::Strong, 20, q.x + q.w - 12, cy - 12, typing_ + (caretOn() ? "|" : " "), hi, 2);
    else
        text(Font::Strong, 20, q.x + q.w - 12, cy - 12, strf(fmt, double(v)), hi, 2);   // NOLINT: from the settings table
    const float th = 4 + 2 * t;
    box({tx, cy - th / 2, tw, th}, {255, 255, 255, 48});
    box({tx, cy - th / 2, tw * k, th}, mix(dim, hi, t));
    plate({tx + tw * k - 6 - t, cy - 11 - t, 12 + 2 * t, 22 + 2 * t}, hi, 4, 5);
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
    box(q, e ? Color{0, 0, 0, 150} : h ? hover : Color{255, 255, 255, 22});
    const float k = anim(id("field", int(reinterpret_cast<uintptr_t>(&v) >> 3)), e ? 1.0f : 0.0f, 40);   // a line runs along below it while you type
    box({q.x, q.y + q.h - 2, q.w, 2}, h || e ? theme::hair : clear);
    if (k > 0) box({q.x, q.y + q.h - 2, q.w * k, 2}, hi);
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
    shadow({x, y + 4, w, 34}, 14, 150);
    box({x, y, w, 34}, hi);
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
        shadow({q.x, q.y + 6, q.w, q.h}, 22, int(140 * k));
        plate(q, a(trouble ? bad : hi, int(255 * k)), 14);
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
    box({hu.x + h * hu.w - 3, hu.y - 4, 6, hu.h + 8}, {255, 255, 255, 255}, 0, {0, 0, 0, 255});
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
