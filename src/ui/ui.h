// Interface toolkit: one set of colours, sizes and controls used by every screen.
// Layout is written for a 1080-unit-high canvas and scaled to whole pixels.
//
// The rules (where they come from is in docs/ANALYSIS.md):
// - The scene is the background, never a grey wall. Writing stands on frosted glass or on the dark side of the picture.
// - What is selected is a white block with dark writing, and it glides to where you go. Nothing else is that bright.
// - Orange means one thing: the main action, or the player's own numbers. Green, yellow and red only judge a value.
// - Big words in capitals say where you are, everything else is written normally. Nothing below 18.
// - Whatever can be pressed says which key does the same. Changes count at once, there is no Apply.
// - A page comes in within a quarter of a second, and nothing ever waits for it.
#pragma once
#include "render/renderer.h"
#include <deque>
#include <functional>
#include <utility>

namespace theme {
    constexpr Color hi{247, 248, 250, 255}, dim{200, 204, 212, 255}, mute{152, 158, 168, 255};
    constexpr Color ink{11, 13, 17, 255}, inkDim{74, 78, 86, 255};   // on a white block
    constexpr Color accent{255, 96, 34, 255}, warm{255, 150, 96, 255};
    constexpr Color glass{8, 10, 14, 150}, deep{6, 7, 10, 205};   // what lies on what is behind
    constexpr Color panel{255, 255, 255, 18}, hover{255, 255, 255, 38}, hair{255, 255, 255, 52};
    constexpr Color rail{6, 7, 10, 255}, bg{12, 14, 18, 255}, side{18, 20, 25, 255};   // where nothing may shine through
    constexpr float kTitle = 64, kName = 34, kText = 21, kNote = 18;
    constexpr Color good{104, 214, 128, 255}, warn{246, 200, 72, 255}, bad{255, 74, 84, 255}, blue{96, 162, 255, 255},
        clear{0, 0, 0, 0};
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
        r.box(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h),
            {c, c, seen(border), rad * s, border.a ? std::max(bw * s, 1.0f) : 0, false});
    }

    void grad(Rect q, Color a, Color b, bool horizontal) {
        cover(q);
        r.box(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), {seen(a), seen(b), theme::clear, 0, 0, horizontal});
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

    // Frosted glass: shows the scene behind it out of focus. edge: over how much it ends on the right, below 0 on the left.
    void glass(Rect q, Color tint = theme::glass, float edge = 0, float cut = 0, int corners = 4, Color tint2 = theme::clear) {
        Box b{tint, tint2.a ? tint2 : tint, theme::clear};
        b.glass = std::max(fade, 0.004f);
        b.fade = edge * s;
        b.cut = cut * s;
        b.corners = corners;
        r.box(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), b);
    }

    // The controls are one material at three temperatures: cold steel for what can be pressed, white hot for what is chosen,
    // glowing for the one main action. Groove: where something lies or is written. Frame: the edge of a picture.
    // warm: how much the mouse is on it, press: how much it is pressed, on: see plates.hlsl. shine: how far its light reaches.
    enum Stuff { Steel, Groove, White, Hot, Frame };
    static constexpr Color kSteel{19, 22, 28, 214}, kGroove{6, 7, 10, 186};
    void lit(Rect q, Stuff stuff, float warm = 0, float press = 0, float on = 0, float shine = 0, Color fill = theme::clear, float cut = 0, int corners = 4) {
        cover(q);
        Plate p;
        p.kind = int(stuff);
        p.fill = fill.a ? fill : stuff == White ? theme::hi : stuff == Groove ? kGroove : kSteel;
        p.cut = cut * s;
        p.corners = corners;
        p.on = on;
        p.warm = warm;
        p.press = press;
        p.mouse = {mouse.x, mouse.y};
        p.unit = s;
        p.shine = shine * s;
        p.seen = fade;
        r.plate(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), p);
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
    [[nodiscard]] Entry enter(float after, float dx = 0, float dy = 16, float ms = 260) {
        Entry e{*this, fade, ox, oy};
        const float k = theme::ease((age - after) / ms);
        fade *= k;
        ox += std::round((1 - k) * dx * s);
        oy += std::round((1 - k) * dy * s);
        return e;
    }

    // A marker that glides to where you go; returns where it is now.
    Rect glide(int i, Rect to, float ms = 38) {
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
    // The marker, and once more what lies below it, dark: letters turn exactly where it covers them, also on its way.
    // show(true) draws in dark whatever show(false) has drawn already. glow: how much light it throws.
    template <class Show> void mark(Rect m, Show show, float glow = 1) {
        if (m.w <= 0 || m.h <= 0) return;
        lit(m, White, hot(m) ? 1.0f : 0.0f, 0, glow, 26);
        clip(m);
        show(true);
        unclip();
    }

    void rule(float x, float y, float w) { box({x, y, w, 1}, theme::hair); }

    float text(Font f, float size, float x, float y, std::string_view t, Color c, int align = 0) {
        const float w = r.label(f, size * s, x * s + ox, y * s + oy, t, seen(c), align) / s;
        cover({x - w * float(align) / 2, y, w, size * 1.2f});
        return w;
    }

    // In capitals and a little apart, for the few words that say where you are or what happens.
    static std::string upper(std::string_view t) {
        std::string o(t);
        for (char& c : o) if (c >= 'a' && c <= 'z') c = char(c - 32);
        return o;
    }
    float caps(Font f, float size, float x, float y, std::string_view t, Color c, int align = 0, float apart = 0.02f) {
        return r.label(f, size * s, x * s + ox, y * s + oy, upper(t), seen(c), align, apart) / s;
    }
    float capsWidth(Font f, float size, std::string_view t, float apart = 0.02f) const { return r.labelWidth(f, size * s, upper(t), apart) / s; }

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
        r.image(px(q.x) + ox, px(q.y) + oy, pw(q.x, q.w), pw(q.y, q.h), mat, seen(c), rad * s, u0, v0, u1, v1);
    }

    // A line of a list. What is written on it: what matters, the rest, notes.
    struct Line { bool on, warm; Color a, b, c; };
    Line row(Rect q, bool on) {
        const bool warm = hot(q);
        if (warm) touch(q);
        if (on) lit(q, White, warm ? 1.0f : 0.0f, 0, 0.6f, 22);
        else if (warm) lit(q, Steel, 1, 0, 0, 0, {40, 45, 54, 120});
        return {on, warm, on ? theme::ink : theme::hi, on ? theme::ink : theme::dim, on ? theme::inkDim : theme::mute};
    }
    // The same for lists with a marker that glides, see mark(): once for what is there, once for what it covers.
    Line tone(Rect q, bool on) {
        const bool warm = hot(q);
        if (warm) touch(q);
        if (!on && warm) lit(q, Steel, 1, 0, 0, 0, {40, 45, 54, 120});
        return {on, warm, on ? theme::ink : theme::hi, on ? theme::ink : theme::dim, on ? theme::inkDim : theme::mute};
    }

    // Something to choose among others of its kind: a plate, white hot when it is the one. i: its own number.
    Line tile(Rect q, bool on, int i, float glow = 0.6f) {
        const bool warm = hot(q);
        if (warm) touch(q);
        const float t = anim(id("tile", scope ^ i * 7919), warm ? 1.0f : 0.0f, warm ? 26.0f : 70.0f);
        if (on) lit(q, White, t, 0, glow, 20);
        else lit(q, Steel, t);
        return {on, warm, on ? theme::ink : theme::hi, on ? theme::ink : warm ? theme::hi : theme::dim, on ? theme::inkDim : theme::mute};
    }
    // The edge of a picture; the chosen one gets a second line and light around it.
    void rim(Rect q, bool on, int i, bool plain = false) {   // plain: what is in it keeps its colour
        const bool warm = hot(q);
        const float t = anim(id("rim", scope ^ i * 7919), warm ? 1.0f : 0.0f, warm ? 26.0f : 70.0f), k = anim(id("rimon", scope ^ i * 7919), on ? 1.0f : 0.0f, 50);
        lit(q, Frame, t, 0, k, 10 + 16 * k, {0, 0, 0, u8(plain ? 1 : 214)}, 0, -1);
    }
    // Light that rises from a line, softer to both sides.
    void beam(Rect q, Color c) {
        cover(q);
        for (int k : {-1, 1}) {
            Box b{seen(theme::a(c, 0)), seen(c), theme::clear};
            b.fade = float(k) * q.w * 0.5f * s;
            const float x = k < 0 ? q.x : q.x + q.w / 2;
            r.box(px(x) + ox, px(q.y) + oy, pw(x, q.w / 2), pw(q.y, q.h), b);
        }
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

    // How much a control is pressed: at once with the click, and it fades when let go, like something that was hot.
    float pressing(int i, bool now) { return anim(i, now ? 1.0f : 0.0f, now ? 0.1f : 110.0f); }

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
    bool button(Rect q, std::string_view label, Kind k = Secondary, bool enabled = true, std::string_view shortcut = "");
    // plain text button; moves x past it
    bool link(float& x, float y, std::string_view label, bool rightAligned = false, float size = 19);
    bool toggle(float right, float y, bool on);   // a switch, by its right edge; true when clicked
    int segments(Rect q, const std::vector<std::string>& opt, int sel);   // two or three ways to see a page
    void cap(float right, float y, std::string_view k, Color c, Color edge);   // a key, as it looks on the keyboard
    int stepper(float right, float y, float w, const std::string& now, int at = -1, int n = 0);   // one of many: -1 and 1 for the arrows
    float choiceWidth(const std::vector<std::string>& opt) const;
    // options side by side as plain words, the chosen one marked; returns the clicked one or -1
    int choice(float x, float y, const std::vector<std::string>& opt, int sel, float maxW = 1e6f, float h = 34);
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
