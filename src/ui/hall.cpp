// The hall behind the pages, and the camera in it. Every page only says what it wants to see. Getting there is done here: the
// camera glides, one arena opens in the middle of the other, and on the way to a server it goes through the gate.
#include "ui/menu.h"
using namespace theme;

namespace {
    constexpr Vec3 kGate{160, -24, 51};
    constexpr float kGateTurn = -13, kGateHalf = 74;
}

Menu::Shot Menu::shotFor() const {
    Shot s;   // the front page: all of the gate, and your fighter in front of it
    switch (page) {
    case Home:
        if (shot_ == 1) { s.eye = {-212, 42, 2}; s.look = {0.8f, -5.6f, 0}; }   // over to the arena
        if (shot_ == 2) { s.eye = {-182, 24, 9}; s.look = {-0.4f, -3.6f, 0}; s.fov = 33; s.x = 0.27f; s.y = -0.24f; }   // closer to the fighter
        if (shot_ == 3) { s.open = 0.10f; s.line = 0.22f; s.eye = {-228, 30, 6}; }   // the lights go out
        break;
    case Play: case Practice: case Demos:
        s.eye = {-228, 62, 17};
        s.look = {-1.3f, -9.2f, 0};
        s.fov = 40;
        s.x = 0.55f;
        s.y = 0.15f;
        s.turn = 202;
        s.low = 0.90f;
        s.dark = 0.45f;
        break;
    case Stats:
        s.eye = {-226, 3, 10};
        s.look = {1.2f, -0.7f, 0};
        s.fov = 29;
        s.x = 0.62f;
        s.y = 0.03f;
        s.turn = 180;
        s.open = 0.5f;
        s.dark = 0.5f;
        s.low = 0.92f;
        break;
    case Profile:
        s.eye = {-190, 14, 4};
        s.look = {0, -3.4f, 0};
        s.fov = 30;
        s.x = -0.03f;
        s.y = -0.14f;
        s.open = 0.8f;
        s.dark = 0.6f;
        break;
    default:   // settings without a live picture: close to your fighter
        s.eye = {-165, 34, 12};
        s.look = {-0.4f, -7.2f, 0};
        s.fov = 36;
        s.x = 0.46f;
        s.y = -0.30f;
        s.turn = 204;
        s.open = 0.9f;
        s.dark = 0.4f;
        if (tab == Player && find_.empty() && !onlyChanged_) { s.eye = {-190, 20, 4}; s.look = {0, -4, 0}; s.fov = 30; s.x = 0.10f; s.y = -0.16f; s.turn = 188; }
    }
    return s;
}

static std::array<float, 15> numbers(const auto& s) {
    return {s.eye.x, s.eye.y, s.eye.z, s.look.x, s.look.y, s.fov, s.x, s.y, s.turn, s.light, s.open, s.line, s.dark, s.low, 0};
}

Menu::Shot Menu::shotNow() const {
    auto f = [&](size_t i) { return flow_[i].now; };
    Shot s;
    s.eye = {f(0), f(1), f(2)};
    s.look = {f(3), f(4), 0};
    s.fov = f(5);
    s.x = f(6);
    s.y = f(7);
    s.turn = f(8);
    s.light = f(9);
    s.open = f(10);
    s.line = f(11);
    s.dark = f(12);
    s.low = f(13);
    return s;
}

const Scene* Menu::stage(float ms) {
    if (sh.inGame || window().w > 0) { staged_ = false; return nullptr; }
    const bool cut = !staged_;   // coming from a live picture: be there at once
    staged_ = true;
    travel_ = 0;
    return &film(shotFor(), cut, picture_, ms);
}

// On the way to a server: up to the gate and through it, then its arena fills the screen and slowly comes closer.
const Scene& Menu::travel(const std::string& map, float ms) {
    const bool cut = !staged_;
    staged_ = true;
    travel_ += ms;
    Shot s;
    s.eye = {158, -13, 66};
    s.look = {0, kGateTurn, 0};
    s.fov = 40;
    s.x = s.y = 0;
    s.open = 1.15f;
    return film(s, cut, map.empty() ? picture_ : map, ms);
}

const Scene& Menu::film(const Shot& to, bool cut, std::string want, float ms) {
    const auto goal = numbers(to);
    const float dt = std::min(ms, 50.0f) * 0.001f, hurry = travel_ > 0 ? 10.0f : page == Home ? 8.0f : 10.5f;
    for (size_t i = 0; i < goal.size(); i++) {
        Flow& f = flow_[i];
        if (cut) { f = {goal[i], 0}; continue; }
        const float d = f.now - goal[i], t = f.speed + hurry * d, e = std::exp(-hurry * dt);   // starts and ends gently
        f.now = goal[i] + (d + t * dt) * e;
        f.speed = (f.speed - hurry * t * dt) * e;
    }
    const Shot at = shotNow();
    auto near2 = [&](float& v, float t, float tau) { v += (t - v) * (1 - std::exp(-ms / tau)); };
    near2(charge_, charging_ ? 1.0f : 0.0f, charging_ ? 130 : 260);
    Scene& s = scene_;
    // the arena behind the gate: the one a page asks for, as soon as it is there
    if (want.empty()) want = "campgrounds";
    want = lower(want);
    if (s.picture.empty()) { s.picture = want; s.next.clear(); s.turn = 0; ui.r.pictureReady(want); }
    if (s.next.empty() && want != s.picture && ui.r.pictureReady(want)) { s.next = want; s.turn = 0; }
    if (!s.next.empty()) {
        shotTurn_ += ms / 420;
        s.turn = std::clamp(shotTurn_, 0.0f, 1.0f);
        if (shotTurn_ >= 1) { s.picture = s.next; s.next.clear(); s.turn = shotTurn_ = 0; }
    }
    const double t = nsToMs(nowNs());
    const float mx = std::clamp(ui.mouse.x / std::max(float(ui.r.width()), 1.0f), 0.0f, 1.0f) - 0.5f, my = std::clamp(ui.mouse.y / std::max(float(ui.r.height()), 1.0f), 0.0f, 1.0f) - 0.5f;
    near2(lookAt_.x, ui.active ? mx : 0.0f, 260);
    near2(lookAt_.y, ui.active ? my : 0.0f, 260);
    const float slow = float(t * 0.001);
    s.ms = t;
    s.blur = 0;
    s.light = at.light;
    s.colour = 1.05f;
    s.zoom = travel_ > 0 ? 1.03f + 0.10f * (1 - std::exp(-travel_ / 9000)) : 1.03f;
    s.panX = s.panY = 0;
    // the camera hangs loosely: it breathes, and leans a little to where the mouse is, always round your fighter
    const float side = -lookAt_.x * 9 + 0.9f * std::sin(slow * 0.31f), rise = -lookAt_.y * 5 + 0.5f * std::sin(slow * 0.23f + 1);
    s.eye = at.eye + Vec3{0, side, std::max(rise, -14.0f - at.eye.z)};
    const float away = std::max(-at.eye.x, 60.0f) + 40;
    s.look = anglesToAxis({at.look.x + rad2deg(std::atan(rise / away)) * 0.8f, at.look.y - rad2deg(std::atan(side / away)) * 0.8f, 0});
    s.fov = at.fov;
    s.shiftX = at.x;
    s.shiftY = at.y;
    // Your fighter looks at the mouse, as if it hung in the air a step in front of them: from where the head is on the screen
    // to the mouse, in units of the place they stand in. Turned away by hand, they look ahead again.
    {
        const float dist = std::max(dot(s.look.f, Vec3{0, 0, 20} - s.eye), 40.0f), half = dist * std::tan(deg2rad(at.fov) / 2), step = 50, body = std::remainder(at.turn + spin_ - 180, 360.0f);
        const Vec2 head = onScreen({0, 0, 26});
        const float right = (ui.mouse.x / ui.s - head.x) / ui.H * 2 * half, down = (ui.mouse.y / ui.s - head.y) / ui.H * 2 * half;
        const bool sees = ui.active && ui.mouse.x >= 0 && page != Stats;
        const float k = sees ? std::clamp((130 - std::fabs(body)) / 40, 0.0f, 1.0f) : 0.0f;
        near2(gaze_.x, k * (rad2deg(std::atan(right / step)) - body), 110);
        near2(gaze_.y, k * rad2deg(std::atan(down / step)), 110);
        auto stand = [&](Scene& on, const std::string& who) { sh.game->pose(on, who, WP_LIGHTNING, t, page != Profile && page != Stats, at.turn + spin_, gaze_); };
        if (const std::string who = wears_.empty() ? model() : wears_; who != worn_) {   // whoever is there stays until the other one is ready
            Scene other;
            stand(other, who);
            if (ui.r.figureReady(other)) worn_ = who;
        }
        s.legs = {};
        s.gun = {};
        if (!worn_.empty()) stand(s, worn_);
    }
    // The lightning gun hums. While the mouse is on the one button that takes you into a fight, it wakes up, and so does the gate.
    const float c = charge_;
    if (t > nextSpark_) { sparkEnd_ = t + 90 + 160 * double(rnd()); nextSpark_ = sparkEnd_ + (c > 0.5f ? 60 + 160 * double(rnd()) : 2400 + 5200 * double(rnd())); }
    const bool spark = t < sparkEnd_;
    const float flick = 0.86f + 0.14f * float(std::sin(t * 0.021) * std::sin(t * 0.0137)), power = flick * (0.9f + 1.4f * c) + (spark ? 1.2f + 1.1f * c : 0.0f);
    s.gunLight = s.legs.model.empty() ? Vec3{} : Vec3{0.95f, 1.75f, 3.9f} * power;
    s.gunReach = 60 + 25 * c;
    s.bolts.clear();
    if (spark) {
        const u32 beat = u32(t / 33);
        const int n = c > 0.5f ? 4 : 2;
        for (int i = 0; i < n; i++) {
            const float a = float(beat % 13 + u32(i) * 5) * 1.7f;
            s.bolts.push_back({{-3, 0, 0}, {7 + 9 * c + 2 * std::sin(a * 1.3f), (3.4f + 2 * c) * std::sin(a), (3.4f + 2 * c) * std::cos(a)}, 0.5f, 0.26f, {0.45f, 0.75f, 1.5f}, beat * 7 + u32(i)});
        }
    }
    s.key = {{-0.62f, 0.72f, 0.62f}, Vec3{2.2f, 2.0f, 1.85f} * 0.85f, 0.25f};
    s.back[0] = {{0.72f, 0.68f, 0.34f}, {0, 0, 0}, 0.75f};
    s.back[1] = {{0.78f, -0.62f, 0.46f}, Vec3{2.2f, 4.2f, 8.0f} * 0.6f, 0};
    s.sky = {0.050f, 0.055f, 0.066f};
    s.ground = {0.020f, 0.020f, 0.022f};
    s.tone = {0.010f, 0.013f, 0.020f};
    s.toneK = 0.6f;
    s.hazeK = 0;
    s.haze = {0.9f, 0.6f, 0.5f};
    s.sunX = 0.5f + at.x * 0.5f;
    s.sunY = 0.40f;
    s.sunSize = 0.42f;
    s.dust = 0.22f;
    s.edges = 0.35f;
    s.grain = 0.012f;
    s.bloom = 0.12f;
    Scene::Hall& h = s.hall;
    h.on = true;
    h.at = kGate;
    h.turn = kGateTurn;
    h.half = kGateHalf;
    h.floor = -24;
    h.open = at.open * (1 + 0.25f * c);
    h.glow = 0.125f;
    h.mist = 0.75f;
    h.thick = 0.0006f;
    h.rays = 0.55f;
    h.line = Vec3{13.5f, 0.93f, 0.39f} * (at.line * (0.97f + 0.03f * flick) * (1 + 0.45f * c));
    h.light = Vec3{1.3f, 1.3f, 1.3f};
    h.enter = travel_ > 0 ? std::clamp((travel_ - 120) / 400, 0.0f, 1.0f) : 0.0f;
    if (travel_ > 540) h.on = false;   // through: nothing but the arena
    if (!h.on) { s.light = 1.0f; s.legs = {}; s.gun = {}; s.gunLight = {}; s.bolts.clear(); }
    // When the program starts it is dark. The line of light comes on like an old tube, then the gate opens.
    if (ui.r.pictureReady(s.picture) || dawn_ > 0) dawn_ += ms;
    if (dawn_ < 2200 && travel_ <= 0) {
        const float tube = dawn_ < 180 ? 0.0f : dawn_ < 250 ? 0.8f : dawn_ < 360 ? 0.05f : dawn_ < 410 ? 1.0f : dawn_ < 520 ? 0.15f : std::min(0.6f + (dawn_ - 520) / 500, 1.0f), wide = ease((dawn_ - 620) / 1100);
        h.line = h.line * tube;
        h.open *= wide;
        s.light *= wide;
        s.exposure = ease(dawn_ / 500);
    } else
        s.exposure = 1;
    s.veilFrom = 0;
    s.veilTo = 0.62f;
    s.veil = at.dark;
    s.veilLow = travel_ > 0 ? 0.80f : at.low;
    charging_ = false;   // the page says so again while it is true
    return s;
}

Vec2 Menu::onScreen(Vec3 p) const {
    const Scene& s = scene_;
    const Vec3 d = p - s.eye;
    const float z = std::max(dot(s.look.f, d), 1.0f), sy = 1 / std::tan(deg2rad(std::max(s.fov, 1.0f)) / 2), sx = sy * ui.H / std::max(ui.W, 1.0f);
    return {(0.5f + 0.5f * (-dot(s.look.l, d) * sx / z + s.shiftX)) * ui.W, (0.5f - 0.5f * (dot(s.look.u, d) * sy / z + s.shiftY)) * ui.H};
}

float Menu::rnd() { dice_ = dice_ * 1664525u + 1013904223u; return float(dice_ >> 8) / 16777216.0f; }
