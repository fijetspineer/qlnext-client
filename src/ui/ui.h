// Interface toolkit: one set of colours, sizes and controls used by every screen.
// Layout is written for a 1080-unit-high canvas and scaled to whole pixels.
//
// The rules: two levels and never more, a place and what is in it. Nothing gets a box that is not selected or pressed.
// Three sizes of writing: titles, text and notes. Orange means one thing: the main action, or the player's own numbers.
// Green, yellow and red only judge a value.
#pragma once
#include "render/renderer.h"
#include <deque>

namespace theme {
    constexpr Color bg{14, 15, 17, 255}, panel{24, 26, 29, 255}, hover{34, 36, 40, 255}, hair{44, 47, 52, 255}, pick{43, 46, 52, 255};
    constexpr Color hi{240, 240, 242, 255}, dim{172, 174, 180, 255}, mute{118, 121, 129, 255};
    constexpr float round = 6;   // corners of everything that can be clicked
    constexpr Color accent{255, 106, 43, 255}, ink{20, 16, 14, 255};
    constexpr Color good{120, 204, 128, 255}, warn{238, 194, 74, 255}, bad{242, 78, 92, 255}, blue{108, 160, 250, 255},
        clear{0, 0, 0, 0};
    constexpr Color a(Color c, int alpha) { return {c.r, c.g, c.b, u8(alpha)}; }

    inline Color mix(Color x, Color y, float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        auto f = [&](u8 p, u8 q) { return u8(float(p) + (float(q) - float(p)) * t + 0.5f); };
        return {f(x.r, y.r), f(x.g, y.g), f(x.b, y.b), f(x.a, y.a)};
    }
}

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool has(Vec2 p) const { return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h; }
};

class Ui {
public:
    Renderer& r;
    float s = 1, W = 0, H = 0, dt = 0;   // s: pixels per unit; W, H: canvas size in units
    float ox = 0, oy = 0;   // where the canvas starts, in pixels
    Vec2 mouse;
    bool down = false, pressed = false, released = false, active = true, doubleClick = false;
    bool moved = false;   // the mouse, since the last frame
    float wheel = 0;
    std::string key;   // last non-text key pressed this frame
    std::string* editing = nullptr;
    std::string tip;
    Rect* extent = nullptr;   // while set, grows over everything drawn (start with a width below 0)
    bool blocked = false, cursorHand = false;   // blocked: a question is open, only it takes clicks
    explicit Ui(Renderer& rr) : r(rr) {}

    void begin(float dtMs, float scale) {
        dt = dtMs;
        ox = oy = 0;
        s = float(r.height()) / 1080.0f * scale;
        W = float(r.width()) / s;
        H = float(r.height()) / s;
        tip.clear();
        cursorHand = false;
        moved = mouse.x != was_.x || mouse.y != was_.y;
        was_ = mouse;
    }

    void end() {
        if (!down) drag_ = 0;
        pressed = released = doubleClick = false;
        wheel = 0;
        key.clear();
    }

    // ---- drawing in units ----
    void window(Rect px0, float scale) {   // draw into this part of the screen, given in pixels
        ox = px0.x;
        oy = px0.y;
        s = scale;
        W = px0.w / s;
        H = px0.h / s;
    }

    void cover(Rect q) {
        if (!extent) return;
        Rect& e = *extent;
        if (e.w < 0) { e = q; return; }
        const float x1 = std::max(e.x + e.w, q.x + q.w), y1 = std::max(e.y + e.h, q.y + q.h);
        e.x = std::min(e.x, q.x);
        e.y = std::min(e.y, q.y);
        e.w = x1 - e.x;
        e.h = y1 - e.y;
    }

    void box(Rect q, Color c, float rad = 0, Color border = theme::clear, float bw = 1) {
        cover(q);
        r.box(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h),
            {c, c, border, rad * s, border.a ? std::max(bw * s, 1.0f) : 0, false});
    }

    void grad(Rect q, Color a, Color b, bool horizontal) {
        cover(q);
        r.box(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), {a, b, theme::clear, 0, 0, horizontal});
    }

    void rule(float x, float y, float w) { box({x, y, w, 1}, theme::hair); }

    float text(Font f, float size, float x, float y, std::string_view t, Color c, int align = 0) {
        const float w = r.label(f, size * s, x * s + ox, y * s + oy, t, c, align) / s;
        cover({x - w * float(align) / 2, y, w, size * 1.2f});
        return w;
    }

    float width(Font f, float size, std::string_view t) const { return r.labelWidth(f, size * s, t) / s; }

    void textFit(Font f, float size, float x, float y, float maxW, std::string_view t, Color c, int align = 0) {
        text(f, size, x, y, r.ellipsize(f, size * s, t, maxW * s), c, align);
    }

    float paragraph(Font f, float size, float x, float y, float w, std::string_view t, Color c);   // returns the new y

    void icon(const char* g, float size, float cx, float cy, Color c) {
        text(Font::Icon, size, cx, cy - size / 2, g, c, 1);
    }

    void image(Rect q, int mat, Color c, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1, float rad = 0) {
        cover(q);
        r.image(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), mat, c, rad * s, u0, v0, u1, v1);
    }

    void row(Rect q, bool on, bool warm) { if (on || warm) box(q, on ? theme::pick : theme::panel, theme::round); }   // a line of a list

    void line(float x0, float y0, float x1, float y1, float w, Color c) {
        cover({std::min(x0, x1), std::min(y0, y1), std::fabs(x1 - x0), std::fabs(y1 - y0)});
        r.line(x0 * s + ox, y0 * s + oy, x1 * s + ox, y1 * s + oy, std::max(w * s, 1.0f), c);
    }

    void ring(float cx, float cy, float rad, float w, float a, float b, Color c) {   // a and b in turns, clockwise from the top
        for (int i = 0; extent && i <= 8; i++) {
            const float t = (a + (b - a) * float(i) / 8) * 6.2831853f, k = rad + w;
            cover({cx + k * std::sin(t) - 1, cy - k * std::cos(t) - 1, 2, 2});
        }
        r.ring(cx * s + ox, cy * s + oy, rad * s, w * s, a, b, c);
    }

    void clip(Rect q) {
        r.clip(q.x * s + ox, q.y * s + oy, q.w * s, q.h * s);
        Rect p = clips_.empty() ? Rect{0, 0, W, H} : clips_.back();
        float x0 = std::max(q.x, p.x), y0 = std::max(q.y, p.y), x1 = std::min(q.x + q.w, p.x + p.w),
            y1 = std::min(q.y + q.h, p.y + p.h);
        clips_.push_back({x0, y0, std::max(x1 - x0, 0.0f), std::max(y1 - y0, 0.0f)});
    }

    void unclip() {
        r.unclip();
        if (!clips_.empty()) clips_.pop_back();
    }

    // ---- behaviour ----
    Vec2 at() const { return {mouse.x / s, mouse.y / s}; }
    bool hot(Rect q) const { return active && !blocked && q.has(at()) && (clips_.empty() || clips_.back().has(at())); }

    bool clicked(Rect q) {   // also shows the hand
        if (!hot(q)) return false;
        cursorHand = true;
        return pressed;
    }

    int id(std::string_view n, int salt = 0) const {
        u32 h = 2166136261u + u32(salt) * 16777619u;
        for (char c : n) h = (h ^ u8(c)) * 16777619u;
        return int(h | 1);
    }

    // Eased value per control: exponential approach, so it is smooth at any frame rate and interruptible.
    float anim(int i, float target, float ms = 70) {
        auto [it, fresh] = anim_.try_emplace(i, target);
        if (!fresh) {
            it->second += (target - it->second) * (1 - std::exp(-dt / ms));
            if (std::fabs(it->second - target) < 0.002f) it->second = target;
        }
        return it->second;
    }

    // ---- controls ----
    enum Kind { Primary, Secondary, Danger };
    bool button(Rect q, std::string_view label, Kind k = Secondary, bool enabled = true);
    // plain text button; moves x past it
    bool link(float& x, float y, std::string_view label, bool rightAligned = false, float size = 18);
    bool toggle(float right, float y, bool on);   // a switch, by its right edge; true when clicked
    int segments(Rect q, const std::vector<std::string>& opt, int sel);   // two or three ways to see a page
    int stepper(float right, float y, float w, const std::string& now);   // one of many: -1 and 1 for the arrows
    float choiceWidth(const std::vector<std::string>& opt) const;
    // options side by side as plain words, the chosen one marked; returns the clicked one or -1
    int choice(float x, float y, const std::vector<std::string>& opt, int sel, float maxW = 1e6f, float h = 32);
    // value box, which can be typed into, then a track
    bool slider(Rect q, float& v, float lo, float hi, float step, int i, const char* fmt);
    bool field(Rect q, std::string& v, std::string_view hint);   // true when Enter is pressed
    float scroll(Rect view, float content, int i);   // smooth offset to subtract from y; draws the bar
    void scrollTo(int i, float y) { scrollTo_[i] = y; }
    void reveal(int i, float top, float bottom, float viewH);   // scrolls a row into view
    bool colorPicker(Rect q, u32& rgba, int i);
    void tooltip(std::string t) { tip = std::move(t); }
    void drawTooltip();

    void toast(std::string t, Color c = theme::hi) {
        toasts_.push_back({std::move(t), c, 0});
        if (toasts_.size() > 4) toasts_.pop_front();
    }

    void drawToasts();
private:
    float px(float v) const { return std::round(v * s); }
    // edges land on whole pixels
    float pw(float x, float w) const { return std::round((x + w) * s) - std::round(x * s); }
    struct Toast {
        std::string t;
        Color c;
        float age;
    };
    std::deque<Toast> toasts_;
    std::unordered_map<int, float> anim_, scrollTo_;
    std::vector<Rect> clips_;
    int drag_ = 0, typingId_ = 0;
    std::string typing_;
    float grab_ = 0;
    Vec2 was_;
};
std::string trimmed(float v, int decimals = 3);   // 2.50 -> 2.5
void hsvToRgb(float h, float s, float v, u8* rgb);
void rgbToHsv(const u8* rgb, float& h, float& s, float& v);
