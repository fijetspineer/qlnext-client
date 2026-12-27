// Interface toolkit: one set of colours, sizes and controls used by every screen.
// Layout is written for a 1080-unit-high canvas and scaled to whole pixels.
//
// The rules (where they come from is in docs/ANALYSIS.md):
// - The picture is the hall or the game. The interface is flat: ink, bone and one red. No glass, no metal, no glow, no frames.
// - Red means where you are. There is one red bar on the screen, it is under the mouse or the arrow keys, and it glides.
// - The one thing to do on a page is a block of bone with dark letters. Everything else is writing.
// - Every bar and block ends in the cut of the Q. Nothing else is slanted.
// - Our own letters say where you are, what a button does and how much something is. All that people type is in the other face.
// - Options are words next to each other, the chosen one is bright. What a key does stands at the bottom left and can be clicked.
// - Changes count at once. A page is there within a quarter of a second, and nothing ever waits for it.
#pragma once
#include "render/renderer.h"
#include <deque>
#include <functional>
#include <unordered_map>
#include <utility>

namespace theme {
    constexpr Color hi{244, 240, 232, 255}, dim{197, 192, 184, 255}, mute{143, 138, 132, 255};   // bone, in three strengths
    constexpr Color ink{13, 12, 14, 255};   // on bone, and what lies under everything
    constexpr Color red{224, 28, 18, 255}, deepRed{150, 14, 8, 255};
    constexpr Color accent = red, warm{255, 150, 96, 255};
    constexpr Color deep{10, 9, 11, 232};   // what lies over the game
    constexpr Color panel{244, 240, 232, 20}, hover{244, 240, 232, 30}, hair{244, 240, 232, 52};
    constexpr Color bg{13, 12, 14, 255}, side{22, 20, 23, 255};   // where nothing may shine through
    constexpr float kTitle = 60, kText = 22, kNote = 18;
    constexpr float kSlope = 0.541f;   // of the stroke of the Q: so far to the right for every step down
    constexpr Color good{122, 208, 118, 255}, warn{244, 190, 66, 255}, bad{255, 74, 60, 255}, blue{104, 162, 255, 255}, clear{0, 0, 0, 0};
    constexpr Color a(Color c, int alpha) { return {c.r, c.g, c.b, u8(alpha)}; }

    inline Color mix(Color x, Color y, float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        auto f = [&](u8 p, u8 q) { return u8(float(p) + (float(q) - float(p)) * t + 0.5f); };
        return {f(x.r, y.r), f(x.g, y.g), f(x.b, y.b), f(x.a, y.a)};
    }
    inline float ease(float k) { k = 1 - std::clamp(k, 0.0f, 1.0f); return 1 - k * k * k * k; }   // fast, then gently to rest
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
    float fade = 1;   // how visible everything is that is drawn now
    float age = 1e6f;   // of the page, in ms
    enum Noise { Tick, Press, Go, Back };
    std::function<void(Noise)> noise;
    explicit Ui(Renderer& rr) : r(rr) {}

    void begin(float dtMs, float scale) {
        dt = dtMs;
        age += dtMs;
        fade = 1;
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
        if (noise && active) {
            if (over_.w > 0 && (over_.x != was2_.x || over_.y != was2_.y) && moved) noise(Tick);
            if (pressed && over_.w > 0) noise(std::exchange(main_, false) ? Go : Press);
            main_ = false;
        }
        was2_ = over_;
        over_ = {};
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

    Color seen(Color c) const { if (fade < 1) c.a = u8(float(c.a) * fade); return c; }

    void box(Rect q, Color c, float rad = 0, Color border = theme::clear, float bw = 1) {
        cover(q);
        c = seen(c);
        r.box(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), {c, c, seen(border), rad * s, border.a ? std::max(bw * s, 1.0f) : 0, false});
    }

    void grad(Rect q, Color a, Color b, bool horizontal) {
        cover(q);
        r.box(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), {seen(a), seen(b), theme::clear, 0, 0, horizontal});
    }

    // The shape everything is made of: straight on the left, cut like the stroke of the Q on the right. q.w reaches to the
    // lower corner. cut: how high the part is that is cut, all of it when below 0.
    void slab(Rect q, Color c, float slope = theme::kSlope) {
        cover(q);
        Box b{seen(c), seen(c), theme::clear};
        b.slash = q.h * slope * s;
        r.box(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), b);
    }
    // The same cut on both sides; q is where its middle line runs.
    void chip(Rect q, Color c) { lean(q, c, -q.h * theme::kSlope); }
    void slabLeft(Rect q, Color c) {   // only on the left, for what ends at the right edge of something
        const float d = q.h * theme::kSlope;
        clip({q.x, q.y, d, q.h});
        lean({q.x + d / 2, q.y, d * 2, q.h}, c, -d);
        unclip();
        box({q.x + d, q.y, q.w - d, q.h}, c);
    }

    // With corners cut off: 1 top left, 2 top right, 4 bottom right, 8 bottom left.
    void plate(Rect q, Color c, float cut, int corners = 4, Color border = theme::clear, float bw = 1, Color c2 = theme::clear) {
        cover(q);
        Box b{seen(c), seen(c2.a ? c2 : c), seen(border), 0, border.a ? std::max(bw * s, 1.0f) : 0, false};
        b.cut = cut * s;
        b.corners = corners;
        r.box(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), b);
    }

    // Leans to the right by so much, or to the left below 0; q is where its middle line runs.
    void lean(Rect q, Color c, float by, Color c2 = theme::clear) {
        cover(q);
        Box b{seen(c), seen(c2.a ? c2 : c), theme::clear};
        b.lean = by * s;
        r.box(q.x * s + ox, px(q.y) + oy, q.w * s, pw(q.y, q.h), b);
    }

    // Dark in the middle and gone at both ends, for a line of writing over the game.
    void band(float cx, float y, float w, float h, Color c) {
        grad({cx - w / 2, y, w / 2, h}, theme::a(c, 0), c, true);
        grad({cx, y, w / 2, h}, c, theme::a(c, 0), true);
    }

    void shadow(Rect q, float size, int strength) {
        Box b{seen({0, 0, 0, u8(strength)}), seen({0, 0, 0, u8(strength)}), theme::clear};
        b.soft = size * s;
        r.box(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), b);
    }

    // What is drawn while it lives comes in with the page: after so many ms, from this far away.
    struct Entry {
        Ui& u;
        float f, x, y;
        ~Entry() { u.fade = f; u.ox = x; u.oy = y; }
    };
    [[nodiscard]] Entry enter(float after, float dx = 0, float dy = 0, float ms = 240) {
        Entry e{*this, fade, ox, oy};
        const float k = theme::ease((age - after) / ms);
        fade *= k;
        ox += std::round((1 - k) * dx * s);
        oy += std::round((1 - k) * dy * s);
        return e;
    }

    // Something that glides to where you go; returns where it is now.
    Rect glide(int i, Rect to, float ms = 26) {
        auto [it, fresh] = marks_.try_emplace(i, to);
        Rect& m = it->second;
        const float k = fresh ? 1.0f : 1 - std::exp(-dt / ms);
        m.x += (to.x - m.x) * k;
        m.y += (to.y - m.y) * k;
        m.w += (to.w - m.w) * k;
        m.h += (to.h - m.h) * k;
        if (std::fabs(m.x - to.x) + std::fabs(m.y - to.y) + std::fabs(m.w - to.w) < 0.3f) m = to;
        return m;
    }

    void rule(float x, float y, float w) { box({x, y, w, 1}, theme::hair); }

    float text(Font f, float size, float x, float y, std::string_view t, Color c, int align = 0) {
        const float w = r.label(f, size * s, x * s + ox, y * s + oy, t, seen(c), align) / s;
        cover({x - w * float(align) / 2, y, w, size * 1.2f});
        return w;
    }

    static std::string upper(std::string_view t) {
        std::string o(t);
        for (char& c : o) if (c >= 'a' && c <= 'z') c = char(c - 32);
        return o;
    }
    float caps(Font f, float size, float x, float y, std::string_view t, Color c, int align = 0, float apart = 0) {
        return r.label(f, size * s, x * s + ox, y * s + oy, upper(t), seen(c), align, apart) / s;
    }
    float capsWidth(Font f, float size, std::string_view t, float apart = 0) const { return r.labelWidth(f, size * s, upper(t), apart) / s; }

    float width(Font f, float size, std::string_view t) const { return r.labelWidth(f, size * s, t) / s; }

    void textFit(Font f, float size, float x, float y, float maxW, std::string_view t, Color c, int align = 0) {
        text(f, size, x, y, r.ellipsize(f, size * s, t, maxW * s), c, align);
    }

    // In our own letters, standing with their feet on this line.
    float word(Font f, float size, float x, float base, std::string_view t, Color c, int align = 0) {
        return text(f, size, x, base - r.baseline(f, size * s) / s, t, c, align);
    }
    // The same, in the middle of a height.
    float wordIn(Font f, float size, float x, float cy, std::string_view t, Color c, int align = 0) { return word(f, size, x, cy + size * 0.35f, t, c, align); }

    float paragraph(Font f, float size, float x, float y, float w, std::string_view t, Color c);   // returns the new y

    void icon(const char* g, float size, float cx, float cy, Color c) { text(Font::Icon, size, cx, cy - size / 2, g, c, 1); }

    void image(Rect q, int mat, Color c, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1, float rad = 0) {
        cover(q);
        r.image(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), mat, seen(c), rad * s, u0, v0, u1, v1);
    }

    void line(float x0, float y0, float x1, float y1, float w, Color c) {
        cover({std::min(x0, x1), std::min(y0, y1), std::fabs(x1 - x0), std::fabs(y1 - y0)});
        r.line(x0 * s + ox, y0 * s + oy, x1 * s + ox, y1 * s + oy, std::max(w * s, 1.0f), seen(c));
    }

    void ring(float cx, float cy, float rad, float w, float a, float b, Color c) {   // a and b in turns, clockwise from the top
        for (int i = 0; extent && i <= 8; i++) {
            const float t = (a + (b - a) * float(i) / 8) * 6.2831853f, k = rad + w;
            cover({cx + k * std::sin(t) - 1, cy - k * std::cos(t) - 1, 2, 2});
        }
        r.ring(cx * s + ox, cy * s + oy, rad * s, w * s, a, b, seen(c));
    }

    void clip(Rect q) {
        r.clip(q.x * s + ox, q.y * s + oy, q.w * s, q.h * s);
        Rect p = clips_.empty() ? Rect{0, 0, W, H} : clips_.back();
        float x0 = std::max(q.x, p.x), y0 = std::max(q.y, p.y), x1 = std::min(q.x + q.w, p.x + p.w), y1 = std::min(q.y + q.h, p.y + p.h);
        clips_.push_back({x0, y0, std::max(x1 - x0, 0.0f), std::max(y1 - y0, 0.0f)});
    }

    void unclip() {
        r.unclip();
        if (!clips_.empty()) clips_.pop_back();
    }

    // ---- behaviour ----
    Vec2 at() const { return {mouse.x / s, mouse.y / s}; }
    bool hot(Rect q) const { return active && !blocked && q.has(at()) && (clips_.empty() || clips_.back().has(at())); }

    void touch(Rect q) { cursorHand = true; over_ = q; }   // the mouse is on something that can be pressed

    bool clicked(Rect q) {   // also shows the hand
        if (!hot(q)) return false;
        touch(q);
        return pressed;
    }

    int id(std::string_view n, int salt = 0) const {
        u32 h = 2166136261u + u32(salt) * 16777619u;
        for (char c : n) h = (h ^ u8(c)) * 16777619u;
        return int(h | 1);
    }

    // Controls remember how far a movement is by this. In lists that scroll it is the setting they belong to: by their place on
    // the screen every one would take over from its neighbour.
    int scope = 0;
    int spot(Rect q) const { return scope ? scope : int(q.x) * 4096 + int(q.y); }

    // Eased value per control: exponential approach, so it is smooth at any frame rate and interruptible.
    float anim(int i, float target, float ms = 70) {
        auto [it, fresh] = anim_.try_emplace(i, target);
        if (!fresh) {
            it->second += (target - it->second) * (1 - std::exp(-dt / ms));
            if (std::fabs(it->second - target) < 0.002f) it->second = target;
        }
        return it->second;
    }

    // ---- lists: the red bar lies under the line that is chosen, a pale one under the mouse ----
    struct Line { bool on, warm; Color a, b, c; };   // what is written on it: what matters, the rest, notes
    Line tone(Rect q, bool on) {
        const bool warm = hot(q);
        if (warm) touch(q);
        if (!on && warm) box(q, theme::hover);
        return {on, warm, theme::hi, on ? theme::hi : theme::dim, on ? Color{255, 206, 198, 255} : theme::mute};
    }
    Line row(Rect q, bool on) {
        if (on) slab(q, theme::red);
        return tone(q, on);
    }
    void bar(int i, Rect to, float y = 0) {   // glides from line to line; y: how far its list is scrolled away
        if (to.w <= 0) return;
        Rect m = glide(i, to);
        m.y += y;
        slab(m, theme::red);
    }

    // ---- controls ----
    enum Kind { Primary, Secondary, Danger };
    bool button(Rect q, std::string_view label, Kind k = Secondary, bool enabled = true, std::string_view shortcut = "");
    bool link(float& x, float y, std::string_view label, bool rightAligned = false, float size = 20);   // writing that can be pressed; moves x past it
    float cap(float x, float cy, std::string_view k, bool dark = false, int align = 0);   // a key; returns its width
    bool prompt(float& x, float cy, std::string_view k, std::string_view label);   // a key and what it does; also takes the click
    // Words next to each other, the chosen one bright and underlined. Returns the clicked one or -1. align 2: x is the right end.
    int words(float x, float cy, const std::vector<std::string>& opt, int sel, bool lit = false, int align = 0, float size = theme::kText, float gap = 26);
    float wordsWidth(const std::vector<std::string>& opt, float size = theme::kText, float gap = 26) const;
    int tabs(float x, float y, const std::vector<std::string>& names, int sel, float size = theme::kText, float gap = 34, float most = 1e6f);
    int stepper(float right, float cy, float w, const std::string& now, int at = -1, int n = 0, bool lit = false);   // one of many: -1 and 1 for the arrows
    bool slider(Rect q, float& v, float lo, float hi, float step, int i, const char* fmt, bool lit = false);   // a track and its number, which can be typed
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
    std::unordered_map<int, Rect> marks_;
    Rect over_, was2_;
    bool main_ = false;   // the mouse is on the main action
    std::vector<Rect> clips_;
    int drag_ = 0, typingId_ = 0;
    std::string typing_;
    float grab_ = 0;
    Vec2 was_;
};
std::string trimmed(float v, int decimals = 3);   // 2.50 -> 2.5
void hsvToRgb(float h, float s, float v, u8* rgb);
void rgbToHsv(const u8* rgb, float& h, float& s, float& v);
