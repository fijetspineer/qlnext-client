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
    while (i < t.size()) {
        size_t e = t.find(' ', i);
        if (e == t.npos) e = t.size();
        const std::string wd(t.substr(i, e - i));
        if (!l.empty() && width(f, size, l + wd) > w) {
            text(f, size, x, y, l, c);
            y += std::round(size * 1.35f);
            l.clear();
        }
        l += wd + " ";
        i = e + 1;
    }
    if (!l.empty()) { text(f, size, x, y, l, c); y += std::round(size * 1.35f); }
    return y;
}

bool Ui::button(Rect q, std::string_view label, Kind k, bool enabled) {
    const bool h = enabled && hot(q);
    if (h) cursorHand = true;
    Color fill = k == Primary ? accent : panel, fg = k == Primary ? ink : k == Danger ? bad : hi;
    if (!enabled) {
        fill = panel;
        fg = mute;
    } else if (h)
        fill = k == Primary ? mix(accent, {255, 255, 255, 255}, down ? 0.1f : 0.25f) : down ? theme::hair : hover;
    box(q, fill, theme::round);
    const float size = std::clamp(q.h * 0.42f, 17.0f, 22.0f);
    textFit(Font::Title, size, q.x + q.w / 2, q.y + q.h / 2 - size * 0.56f, q.w - 12, label, fg, 1);
    return h && pressed;
}

bool Ui::link(float& x, float y, std::string_view label, bool right, float size) {
    const float w = width(Font::Strong, size, label);
    if (right) x -= w;
    const Rect q{x - 6, y - 5, w + 12, size + 12};
    const bool h = hot(q);
    if (h) cursorHand = true;
    text(Font::Strong, size, x, y, label, h ? hi : dim);
    x += right ? -24 : w + 24;
    return h && pressed;
}

bool Ui::toggle(float right, float y, bool on) {
    const Rect q{right - 46, y, 46, 26};
    const bool h = hot({q.x - 8, q.y - 8, q.w + 16, q.h + 16});
    if (h) cursorHand = true;
    const float k = anim(id("switch", int(q.x) * 4096 + int(q.y)), on ? 1.0f : 0.0f, 45);
    box(q, mix(h ? theme::hair : pick, accent, k), 13);
    const float kx = q.x + 3 + k * 20;
    box({kx, q.y + 3, 20, 20}, mix(dim, {255, 255, 255, 255}, k), 10);
    return h && pressed;
}

int Ui::segments(Rect q, const std::vector<std::string>& opt, int sel) {
    int out = -1;
    box(q, panel, theme::round);
    const float w = (q.w - 6) / float(opt.size());
    for (size_t n = 0; n < opt.size(); n++) {
        const Rect c{q.x + 3 + float(n) * w, q.y + 3, w, q.h - 6};
        const bool on = int(n) == sel, ho = hot(c);
        if (ho) cursorHand = true;
        if (on) box(c, {64, 68, 76, 255}, theme::round - 1);
        text(Font::Strong, 18, c.x + w / 2, c.y + c.h / 2 - 11, opt[n], on || ho ? hi : dim, 1);
        if (ho && pressed && !on) out = int(n);
    }
    return out;
}

int Ui::stepper(float right, float y, float w, const std::string& now) {
    int out = 0;
    for (int k : {-1, 1}) {
        const Rect b{k < 0 ? right - w : right - 30, y, 30, 32};
        const bool h = hot(b);
        if (h) { cursorHand = true; box(b, hover, theme::round); }
        icon(k < 0 ? "\uE76B" : "\uE76C", 13, b.x + 15, y + 16, h ? hi : dim);
        if (h && pressed) out = k;
    }
    textFit(Font::Strong, 19, right - w / 2, y + 5, w - 64, now, hi, 1);
    return out;
}

float Ui::choiceWidth(const std::vector<std::string>& opt) const {
    float w = 0;
    for (auto& o : opt) w += width(Font::Strong, 18, o) + 24;
    return w;
}

int Ui::choice(float x, float y, const std::vector<std::string>& opt, int sel, float maxW, float h) {
    float pad = 12, size = 18;
    if (const float need = choiceWidth(opt); need > maxW) {   // tight rows give up padding first, then size
        pad = std::max(pad - (need - maxW) / (2 * float(opt.size())), 5.0f);
        float w = 0;
        for (auto& o : opt) w += width(Font::Strong, size, o) + pad * 2;
        if (w > maxW) size = std::max(size * maxW / w, 14.0f);
    }
    int out = -1;
    for (size_t n = 0; n < opt.size(); n++) {
        const float w = width(Font::Strong, size, opt[n]) + pad * 2;
        const Rect c{x, y, w, h};
        const bool on = int(n) == sel, ho = hot(c);
        if (ho) cursorHand = true;
        if (on) box(c, pick, theme::round);
        text(Font::Strong, size, x + w / 2, y + h / 2 - size * 0.58f, opt[n], on || ho ? hi : mute, 1);
        if (ho && pressed && !on) out = int(n);
        x += w;
    }
    return out;
}

bool Ui::slider(Rect q, float& v, float lo, float top, float step, int i, const char* fmt) {
    const float vw = 72, tx = q.x + 8, tw = q.w - vw - 24, cy = q.y + q.h / 2;
    const Rect val{q.x + q.w - vw, cy - 16, vw, 32}, area{tx - 8, q.y, tw + 16, q.h};
    bool ch = false;
    if (typingId_ == i && editing != &typing_) typingId_ = 0;
    const bool typing = typingId_ == i;
    if (hot(val)) {
        cursorHand = true;
        if (pressed && !typing) {
            typing_ = trimmed(v);
            editing = &typing_;
            typingId_ = i;
        }
    }
    if (typing && (key == "ENTER" || (pressed && !hot(val)))) {   // clicking elsewhere keeps the number, too
        for (char& c : typing_) if (c == ',') c = '.';
        if (!typing_.empty()) { v = std::clamp(float(atof(typing_.c_str())), lo, top); ch = true; }
        editing = nullptr;
        typingId_ = 0;
    }
    const bool h = hot(area);
    if (h && pressed) drag_ = i;
    const bool d = drag_ == i && down;
    if (h || d) cursorHand = true;
    if (d) {
        const float k = std::clamp((at().x - tx) / tw, 0.0f, 1.0f), n = std::round((lo + k * (top - lo)) / step) * step;
        if (n != v) { v = std::clamp(n, lo, top); ch = true; }
    } else if (h && wheel != 0 && key == "CTRLWHEEL") { v = std::clamp(v + (wheel > 0 ? step : -step), lo, top); ch = true; }
    const float k = std::clamp((v - lo) / (top - lo), 0.0f, 1.0f);
    if (typing || hot(val)) box(val, typing ? bg : hover, theme::round, typing ? hi : clear);
    if (typing)
        text(Font::Strong, 19, q.x + q.w - 8, cy - 11, typing_ + (caretOn() ? "|" : " "), hi, 2);
    else
        text(Font::Strong, 19, q.x + q.w - 8, cy - 11, strf(fmt, double(v)), hi, 2);   // NOLINT: from the settings table
    box({tx, cy - 2, tw, 4}, theme::hair, 2);
    box({tx, cy - 2, tw * k, 4}, h || d ? hi : dim, 2);
    box({tx + tw * k - 8, cy - 8, 16, 16}, h || d ? Color{255, 255, 255, 255} : hi, 8);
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
    if (h) cursorHand = true;
    box(q, e ? bg : h ? hover : panel, theme::round, e ? theme::hair : clear, 2);
    clip({q.x + 12, q.y, q.w - 22, q.h});
    const float sz = 18, y = q.y + q.h / 2 - 11, mw = q.w - 28, w = width(Font::Body, sz, v),
        off = e && w > mw ? w - mw : 0;
    if (v.empty() && !e)
        text(Font::Body, sz, q.x + 12, y, hint, mute);
    else
        text(Font::Body, sz, q.x + 12 - off, y, v, hi);
    if (e && caretOn()) box({q.x + 13 - off + w, q.y + 8, 2, q.h - 16}, hi);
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
    if (mx <= 0) { to = 0; return anim(i + 8, 0, 45); }
    const float th = std::max(v.h * v.h / content, 36.0f), bx = v.x + v.w - 4;
    const Rect grabArea{bx - 8, v.y, 20, v.h};
    const bool h = hot(grabArea);
    if (h && pressed) {
        drag_ = i;
        grab_ = at().y - (v.y + (v.h - th) * (to / mx));
        if (grab_ < 0 || grab_ > th) grab_ = th / 2;
    }
    if (drag_ == i && down) to = std::clamp((at().y - grab_ - v.y) / (v.h - th), 0.0f, 1.0f) * mx;
    to = std::clamp(to, 0.0f, mx);
    const float p = anim(i + 8, to, 45);
    box({bx, v.y + (v.h - th) * (p / mx), 4, th}, h || drag_ == i ? dim : theme::hair, 2);
    return std::round(p * s) / s;
}

void Ui::drawTooltip() {
    if (tip.empty()) return;
    const float w = width(Font::Body, 16, tip) + 20;
    const Vec2 m = at();
    const float x = std::min(m.x + 14, W - w - 8), y = m.y + 22 + 30 > H ? m.y - 40 : m.y + 22;
    box({x, y, w, 30}, {56, 60, 68, 255}, theme::round);
    text(Font::Body, 16, x + 10, y + 6, tip, hi);
}

void Ui::drawToasts() {
    float y = H - 64;
    for (size_t n = toasts_.size(); n-- > 0;) {
        auto& t = toasts_[n];
        t.age += dt;
        const float k = std::clamp(t.age / 90, 0.0f, 1.0f) * std::clamp((4600 - t.age) / 200, 0.0f, 1.0f);
        if (k <= 0) continue;
        const float w = width(Font::Strong, 19, t.t) + 40;
        y -= 48;
        box({W / 2 - w / 2, y, w, 40}, a({40, 43, 49, 255}, int(250 * k)), 8);
        text(Font::Strong, 19, W / 2, y + 9, t.t, a(t.c, int(255 * k)), 1);
    }
    std::erase_if(toasts_, [](auto& t) { return t.age > 4600; });
}

bool Ui::colorPicker(Rect q, u32& c, int i) {   // saturation and brightness, hue, and ten common colours
    u8 rgb[3] = {u8(c >> 24), u8(c >> 16), u8(c >> 8)};
    float h = anim_.count(i + 40) ? anim_[i + 40] : 0, sa = 0, v = 0, hh = h;
    rgbToHsv(rgb, hh, sa, v);
    if (sa > 0.02f && v > 0.02f && drag_ != i + 1) { h = hh; anim_[i + 40] = h; }
    bool ch = false;
    const Rect sv{q.x, q.y, q.w, q.h - 52}, hu{q.x, q.y + q.h - 42, q.w, 14};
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
        const Rect b{q.x + float(k) * cw, q.y + q.h - 18, cw, 18};
        box(b, {u8(sw[k] >> 24), u8(sw[k] >> 16), u8(sw[k] >> 8), 255});
        if (clicked(b)) { c = sw[k]; ch = true; }
    }
    return ch;
}
