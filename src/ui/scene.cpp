// What stands behind the pages, the bar at the top, and the first page.
#include "ui/menu.h"
#include "ui/logo.h"
using namespace theme;

// ---- the scene -----------------------------------------------------------------------------------------------------------
// Every page only says what it wants to see. Getting there is done here: pictures melt into each other, and the camera glides.
const Scene* Menu::stage(float ms) {
    if (sh.inGame || window().w > 0) { staged_ = false; return nullptr; }
    const bool cut = !staged_;   // coming from a live picture: be there at once
    staged_ = true;
    stageAt_ += double(ms);
    Shot to;
    bool hero = false;
    std::string want = picture_;
    switch (page) {
    case Home: hero = true; break;
    case Play: to = {1.7f, 0, 15.5f, 160, 0, 0.92f, 1.05f, 0.30f, 0.45f, 0.25f, practice_ ? -0.25f : -0.29f, 0}; break;
    case Stats: to = {1.7f, 0, 15.5f, 160, 0.16f, 0.80f, 1.0f, 0.3f, 0.6f, 0.3f, 0, 0}; break;
    case Demos: to = {1.7f, 0, 15.5f, 160, 0, 0.85f, 0.95f, 0.30f, 0.45f, 0.25f, -0.29f, 0}; break;
    case Profile: hero = !friend_ || friend_ == sh.steam->steamId(); to = {0.04f, 0.02f, 21, 178, 0.12f, 0.50f, 0.95f, 0.3f, 0.4f, 0.35f, 0, 0}; break;
    default:
        hero = tab == Player && find_.empty() && !onlyChanged_;
        to = hero ? Shot{0.26f, 0.02f, 25.5f, 182, 0.14f, 0.46f, 0.95f, 0.3f, 0.4f, 0.3f, 0, 0} : Shot{1.7f, 0, 15.5f, 160, 0.20f, 0.95f, 1.0f, 0.2f, 0.4f, 0.2f, 0, 0};
    }
    if (practice_ && page == Play) to.light = 0.95f;
    if (!hero) to.x = 1.7f;
    travel_ = 0;
    return &film(to, hero, cut, want, ms);
}

// On the way to a server: its arena, sharp and slowly coming closer.
const Scene& Menu::travel(const std::string& map, float ms) {
    const bool cut = !staged_;
    staged_ = true;
    travel_ += ms;
    return film({1.7f, 0, 15.5f, 160, 0, 1.0f, 1.05f, 0.62f, 0.8f, 0.96f, 0, 0}, false, cut, map.empty() ? picture_ : map, ms);
}

const Scene& Menu::film(Shot to, bool hero, bool cut, std::string want, float ms) {
    to.charge = charging_ ? 1.0f : 0.0f;
    if (cut) shot_ = to;
    auto near2 = [&](float& v, float t, float tau) { v += (t - v) * (1 - std::exp(-ms / tau)); };
    near2(shot_.x, to.x, hero ? 150 : 210);
    for (auto m : {&Shot::y, &Shot::fov, &Shot::yaw, &Shot::pan}) near2(shot_.*m, to.*m, 170);
    for (auto m : {&Shot::blur, &Shot::light, &Shot::colour, &Shot::veil, &Shot::reach, &Shot::low}) near2(shot_.*m, to.*m, 130);
    near2(shot_.charge, to.charge, to.charge > shot_.charge ? 130 : 260);
    Scene& s = scene_;
    // the picture: the one a page asks for, as soon as it is there
    if (want.empty()) want = "campgrounds";
    want = lower(want);
    if (s.picture.empty() || cut) { s.picture = want; s.next.clear(); s.turn = 0; ui.r.pictureReady(want); }
    if (s.next.empty() && want != s.picture && ui.r.pictureReady(want)) { s.next = want; s.turn = 0; }
    if (!s.next.empty()) {
        shotTurn_ += ms / 380;
        s.turn = std::clamp(shotTurn_, 0.0f, 1.0f);
        s.turn = s.turn * s.turn * (3 - 2 * s.turn);
        if (shotTurn_ >= 1) { s.picture = s.next; s.next.clear(); s.turn = shotTurn_ = 0; }
    }
    const double t = nsToMs(nowNs());
    const float mx = std::clamp(ui.mouse.x / std::max(float(ui.r.width()), 1.0f), 0.0f, 1.0f) - 0.5f, my = std::clamp(ui.mouse.y / std::max(float(ui.r.height()), 1.0f), 0.0f, 1.0f) - 0.5f;
    near2(lookAt_.x, ui.active ? mx : 0.0f, 260);
    near2(lookAt_.y, ui.active ? my : 0.0f, 260);
    const float asp = ui.W / ui.H, wide = std::clamp(asp / (16.0f / 9), 0.7f, 1.4f);
    s.ms = t;
    s.blur = shot_.blur;
    s.light = shot_.light;
    s.colour = shot_.colour;
    s.zoom = travel_ > 0 ? 1.04f + 0.10f * (1 - std::exp(-travel_ / 9000)) : (std::fabs(shot_.pan) > 0.1f ? 1.02f : 1.09f) + 0.015f * float(std::sin(t * 0.00009));
    s.panX = shot_.pan + lookAt_.x * 0.014f + 0.004f * float(std::sin(t * 0.00013));   // far away moves less than what is near
    s.panY = lookAt_.y * 0.010f;
    s.legs = {};
    if (shot_.x < 1.55f) {
        s.shiftX = shot_.x / std::max(wide, 0.8f) - lookAt_.x * 0.035f;
        s.shiftY = -0.16f + shot_.y + lookAt_.y * 0.022f;
        // Your fighter looks at the mouse, as if it hung in the air a step in front of them: from where the head is on the
        // screen to the mouse, in units of the place they stand in. Turned away by hand, they look ahead again.
        const float half = 150 * std::tan(deg2rad(shot_.fov) / 2), step = 45, body = std::remainder(shot_.yaw + spin_ - 180, 360.0f);
        const float right = (mx * 2 - s.shiftX) * half * asp, down = (my * 2 + s.shiftY) * half + 12;   // the head is 12 above the lens
        const float sees = ui.active ? std::clamp((130 - std::fabs(body)) / 40, 0.0f, 1.0f) : 0.0f;
        near2(gaze_.x, sees * (rad2deg(std::atan(right / step)) - body), 110);
        near2(gaze_.y, sees * rad2deg(std::atan(down / step)), 110);
        auto stand = [&](Scene& on, const std::string& who) {
            sh.game->pose(on, who, WP_LIGHTNING, t, page == Home || page == Play, shot_.yaw + spin_, gaze_);
        };
        if (const std::string who = model(); who != worn_) {   // whoever is there stays until the other one is ready
            Scene other;
            stand(other, who);
            if (ui.r.figureReady(other)) worn_ = who;
        }
        if (worn_.empty()) shot_.x = 1.15f;   // steps in from the side as soon as there is somebody
        else stand(s, worn_);
        s.eye = {-150, 0, 16};
        s.look = {};
        s.fov = shot_.fov;
    } else
        s.gun = {};
    // The lightning gun hums. While the mouse is on the one button that takes you into a fight, it wakes up.
    const float c = shot_.charge;
    if (t > nextSpark_) { sparkEnd_ = t + 90 + 160 * double(rnd()); nextSpark_ = sparkEnd_ + (c > 0.5f ? 60 + 160 * double(rnd()) : 2400 + 5200 * double(rnd())); }
    const bool spark = t < sparkEnd_;
    const float flick = 0.86f + 0.14f * float(std::sin(t * 0.021) * std::sin(t * 0.0137)), power = flick * (1 + 1.6f * c) + (spark ? 1.3f + 1.2f * c : 0.0f);
    s.gunLight = s.legs.model.empty() ? Vec3{} : Vec3{0.9f, 1.7f, 3.9f} * power;   // nobody there, no glow
    s.gunReach = 55 + 25 * c;
    s.bolts.clear();
    if (spark && shot_.x < 1.55f) {
        const u32 beat = u32(t / 33);
        const int n = c > 0.5f ? 4 : 2;
        for (int i = 0; i < n; i++) {
            const float a = float(beat % 13 + u32(i) * 5) * 1.7f;
            s.bolts.push_back({{-3, 0, 0}, {7 + 9 * c + 2 * std::sin(a * 1.3f), (3.4f + 2 * c) * std::sin(a), (3.4f + 2 * c) * std::cos(a)}, 0.62f, 0.26f, {0.45f, 0.75f, 1.5f}, beat * 7 + u32(i)});
        }
    }
    s.key = {{-0.62f, 0.72f, 0.62f}, Vec3{2.1f, 1.95f, 1.8f} * 0.9f, 0.22f};
    s.back[0] = {{0.72f, 0.68f, 0.34f}, {6.2f, 3.4f, 2.0f}, 0.75f};   // takes the colour of the place
    s.back[1] = {{0.78f, -0.62f, 0.46f}, Vec3{2.0f, 3.9f, 7.6f}, 0};
    s.sky = {0.10f, 0.12f, 0.15f};
    s.ground = {0.05f, 0.042f, 0.036f};
    s.tone = {0.008f, 0.013f, 0.021f};
    s.toneK = 0.6f;
    s.haze = {0.75f, 0.62f, 0.52f};
    s.hazeK = shot_.x < 1.55f ? 0.085f : 0.0f;
    s.sunX = 0.5f + shot_.x * 0.52f;
    s.sunY = 0.36f;
    s.sunSize = 0.42f;
    s.dust = shot_.x < 1.55f ? 0.32f : 0.10f;
    s.edges = 0.5f;
    s.grain = 0.012f;
    s.bloom = 0.12f;
    if (ui.r.pictureReady(s.picture)) dawn_ = std::min(dawn_ + ms / 700, 1.0f);   // the first picture comes out of the dark
    s.exposure = ease(dawn_);
    s.veilFrom = shot_.reach * 0.12f;
    s.veilTo = shot_.reach;
    s.veil = shot_.veil;
    s.veilLow = shot_.low;
    charging_ = false;   // the page says so again while it is true
    return s;
}

float Menu::rnd() { dice_ = dice_ * 1664525u + 1013904223u; return float(dice_ >> 8) / 16777216.0f; }

void Menu::frost(float right, float edge) {
    ui.glass({0, 0, right, ui.H}, {7, 9, 13, 158}, edge, 0, 0, {6, 7, 10, 186});
    topShade();
}

void Menu::topShade() { ui.grad({0, 0, ui.W, 170}, {4, 5, 8, 205}, {4, 5, 8, 0}, false); }   // for the bar, below everything of the page

void Menu::lowLight(Rect q, int strength) { ui.grad(q, {4, 5, 8, 0}, {4, 5, 8, u8(strength)}, false); }

void Menu::place(Rect q, const std::string& name, const std::string& note) {   // the last line stands at the bottom of q
    float size = 60;
    while (size > 34 && ui.capsWidth(Font::Display, size, name, 0.01f) > q.w * 2 - 40) size -= 4;
    // two lines when one is too short for it, broken at a space
    std::string a = name, b;
    if (ui.capsWidth(Font::Display, size, name, 0.01f) > q.w) {
        size_t cut = a.npos;
        for (size_t i = a.find(' '); i != a.npos; i = a.find(' ', i + 1)) if (ui.capsWidth(Font::Display, size, a.substr(0, i), 0.01f) <= q.w) cut = i;
        if (cut != a.npos) { b = a.substr(cut + 1); a.resize(cut); }
    }
    float y = q.y + q.h - 34 - size * 1.02f * (b.empty() ? 1.0f : 2.0f);
    for (auto* l : {&a, &b}) {
        if (l->empty()) continue;
        const std::string fit = ui.r.ellipsize(Font::Display, size * ui.s, Ui::upper(*l), q.w * ui.s);
        ui.caps(Font::Display, size, q.x, y, fit, hi, 0, 0.01f);
        y += size * 1.02f;
    }
    if (!note.empty()) ui.textFit(Font::Strong, kText, q.x, q.y + q.h - 26, q.w, note, dim);
}

bool Menu::primary(Rect q, const std::string& label, const std::string& key, bool enabled) {
    if (enabled && ui.hot(q)) charging_ = true;
    return ui.button(q, label, Ui::Primary, enabled, key);
}

// ---- the bar at the top ----------------------------------------------------------------------------------------------------
std::vector<int> Menu::pagesNow() const {
    if (sh.isLive) return {Match, Play, Stats, Demos, Settings};
    if (sh.inGame) return {Settings, Demos, Play, Stats};
    return {Home, Play, Stats, Demos, Settings};
}

void Menu::logo(float x, float y, float height) {
    const int px = std::max(int(std::round(height * ui.s)), 8);
    if (px != logo_.px) {
        const Image im = drawLogo(px);
        logo_ = {px, im.w, im.h, ui.r.addPicture(im.w, im.h, im.rgba.data())};
    }
    if (logo_.id >= 0)   // pixel for pixel
        ui.r.image(std::round(x * ui.s) - 1 + ui.ox, std::round(y * ui.s) - 1 + ui.oy, float(logo_.w), float(logo_.h), logo_.id, ui.seen({255, 255, 255, 255}));
}

void Menu::topBar() {
    static const std::map<int, const char*> names = {{Home, "Play"}, {Play, "Servers"}, {Match, "Match"}, {Stats, "Stats"}, {Demos, "Demos"}, {Settings, "Settings"}};
    const auto pages = pagesNow();
    if (!ui.editing && !ask_.go && capture_.empty() && (ui.key == "TAB" || ui.key == "Q" || ui.key == "E")) {
        int at = -1;
        for (size_t i = 0; i < pages.size(); i++) if (pages[i] == page) at = int(i);
        const int n = int(pages.size());
        const int to = at < 0 ? 0 : (at + (ui.key == "Q" ? n - 1 : 1)) % n;
        ui.key.clear();
        open(Page(pages[size_t(to)]));
    }
    const bool tight = ui.W < 1700;
    float x = kEdge;
    if (sh.inGame) {
        if (ui.button({kEdge - 16, 26, 196, 50}, sh.isLive ? "Game" : "Demo", Ui::Primary, true, "Esc")) sh.resume();
        x = kEdge + 224;
    } else {
        logo(x, 34, 30);
        x += tight ? 214 : 250;
    }
    const float size = 25, gap = tight ? 30 : 44;
    float ux = 0, uw = 0;
    int to = -1;
    for (int i : pages) {
        const float w = ui.capsWidth(Font::Title, size, names.at(i), 0.05f);
        const Rect q{x - gap / 2, 22, w + gap, 60};
        const bool on = page == i, warm = ui.hot(q);
        const float k = ui.anim(9100 + i, on || warm ? 1.0f : 0.0f, 40);
        if (!on && k > 0.01f) ui.beam({x - 18, 40, w + 36, 42}, a(hi, int(26 * k)));
        ui.caps(Font::Title, size, x, 37, names.at(i), mix(a(hi, 170), hi, k), 0, 0.05f);
        if (on) { ux = x; uw = w; }
        if (ui.clicked(q) && !on) to = i;
        x += w + gap;
    }
    if (uw > 0) {   // a lit bar, and what it throws up onto the word
        const Rect m = ui.glide(9120, {ux, 78, uw, 4}, 55);
        ui.beam({m.x - 26, 24, m.w + 52, 55}, a(hi, 58));
        ui.lit(m, Ui::White, 0, 0, 1, 20);
    }
    // on the right: the way out, you, and who else is around
    float rx = ui.W - kEdge;
    const Rect quit{rx - 34, 30, 50, 44};
    const bool out = ui.hot(quit);
    if (const float t = ui.anim(9131, out ? 1.0f : 0.0f, 40); t > 0.01f) {
        const float f = ui.fade;
        ui.fade *= t;
        ui.lit(quit, Ui::Steel, 1);
        ui.fade = f;
    }
    ui.icon("\uE7E8", 20, quit.x + 25, 52, out ? hi : dim);
    if (out) ui.tooltip(sh.isLive ? "Leave" : sh.inGame ? "Stop" : "Quit");
    if (ui.clicked(quit)) {
        if (sh.inGame) sh.leave();
        else sh.quit();
        return;
    }
    rx = quit.x - 18;
    const bool steam = sh.steam->ready();
    std::string nm = var("name").empty() ? sh.steam->personaName() : var("name");
    if (nm.empty()) nm = "Player";
    int playing = 0;
    if (sh.people) for (auto& f : sh.people->friends()) playing += f.playing;
    const std::string sub = !steam ? "Not on Steam" : playing ? strf("%d friend%s playing", playing, playing == 1 ? "" : "s") : "";
    const float tw = std::min(std::max(ui.width(Font::Strong, kText, nm), ui.width(Font::Body, kNote, sub)), 260.0f);
    const Rect me{rx - tw - 58 - 14, 20, tw + 58 + 24, 64};
    const float mk = ui.anim(9130, ui.hot(me) || page == Profile ? 1.0f : 0.0f, 40);
    if (mk > 0.01f) {
        const float f = ui.fade;
        ui.fade *= mk;
        ui.lit(me, Ui::Steel, ui.hot(me) ? 1.0f : 0.0f);
        ui.fade = f;
    }
    face({rx - 46, 29, 46, 46}, steam ? sh.steam->steamId() : 0, model(), false);
    ui.lit({rx - 46, 29, 46, 46}, Ui::Frame, 0, 0, 0, 0, clear, 0, -1);
    const float mid = sub.empty() ? 40.0f : 27.0f;
    ui.textFit(Font::Strong, kText, rx - 58, mid, tw + 2, nm, hi, 2);
    if (!sub.empty()) ui.textFit(Font::Body, kNote, rx - 58, mid + 25, tw + 2, sub, playing ? good : dim, 2);
    if (ui.clicked(me)) {
        open(steam ? Profile : Settings);
        if (steam) friend_ = 0;
        else tab = Player;
        return;
    }
    rx = me.x - 20;
    if (std::string label; sh.update && !sh.inGame) {   // only while there is something new
        const bool can = sh.update(label, false);
        if (!label.empty()) {
            const float w = ui.capsWidth(Font::Title, 19, label) + 40;
            if (ui.button({rx - w, 32, w, 42}, label, Ui::Primary, can)) sh.update(label, true);
            rx -= w + 20;
        }
    }
    if (!sh.waiting.empty() && !sh.inGame) ui.text(Font::Strong, kNote, rx, 42, "Waiting for a slot", warm, 2);
    if (to >= 0) {
        open(Page(to));
        if (!noticeBad) notice.clear();
    }
}

void Menu::columnItems(const std::vector<Item>& items, int sel) {   // what the page has to choose from
    if (items.empty()) return;
    auto in = ui.enter(0, -26, 0);
    const Rect q = column();
    const float h = items.size() > 12 ? 44.0f : 48.0f;
    std::vector<Rect> at;
    float y = q.y;
    for (auto& i : items) { if (i.gap) y += 16; at.push_back({q.x, y, q.w, h - 2}); y += h; }
    int to = -1;
    auto show = [&](bool on) {
        for (size_t k = 0; k < items.size(); k++) {
            const Rect& b = at[k];
            const bool warm = !on && ui.hot(b);
            if (!on && int(k) != sel)
                if (const float t = ui.anim(9210 + int(k), warm ? 1.0f : 0.0f, warm ? 26.0f : 70.0f); t > 0.01f) {
                    const float f = ui.fade;
                    ui.fade *= t;
                    ui.lit(b, Ui::Steel, 1, 0, 0, 0, {40, 45, 54, 120});
                    ui.fade = f;
                }
            ui.textFit(Font::Strong, kText, b.x + 16, b.y + b.h / 2 - 12.5f, b.w - (items[k].note.empty() ? 28 : 72), items[k].name, on ? ink : warm ? hi : dim);
            if (!items[k].note.empty()) ui.text(Font::Strong, kNote, b.x + b.w - 14, b.y + b.h / 2 - 11, items[k].note, on ? inkDim : mute, 2);
            if (!on && ui.clicked(b) && int(k) != sel) to = int(k);
        }
    };
    show(false);
    if (sel >= 0) ui.mark(ui.glide(9200 + page, at[size_t(sel)]), show);
    if (to >= 0) openItem(to);
}

// ---- home --------------------------------------------------------------------------------------------------------------------
// The best places to fight right now, each with its arena behind you. Enter takes you there.
void Menu::chooseCards() {
    auto here = [&](const std::string& a) -> const ServerInfo* { for (auto& s : list_) if (s.address == a) return &s; return nullptr; };
    std::string last;
    { Lexer lx(var("ui_recent")); lx.next(last); }
    auto good1 = [&](const ServerInfo& s) { return s.humans() > 0 && s.humans() < s.maxPlayers && !s.password; };
    std::erase_if(cards_, [&](auto& a) { const auto* s = here(a); return !s || !good1(*s); });
    if (cards_.size() >= 5) return;   // they never change places while you look at them
    std::vector<std::pair<int, const ServerInfo*>> v;
    for (size_t k = 0; k < list_.size() && k < group_.size(); k++) {
        auto& s = list_[k];
        if (!good1(s) || std::find(cards_.begin(), cards_.end(), s.address) != cards_.end()) continue;
        const bool mine = s.address == last, fav = favs_.count(s.address) > 0, kind = filter_ < 5 ? group_[k] >> filter_ & 1 : true;
        v.push_back({(mine ? 0 : fav ? 1000 : kind ? 2000 : 8000) + s.ping / 30 * 400 - std::min(s.humans(), 12) * 40, &s});
    }
    std::sort(v.begin(), v.end(), [](auto& x, auto& y) { return x.first != y.first ? x.first < y.first : x.second->address < y.second->address; });
    for (auto& [n, s] : v) { if (cards_.size() >= 5) break; cards_.push_back(s->address); }
}

void Menu::homePage() {
    chooseCards();
    std::vector<const ServerInfo*> v;
    for (auto& a2 : cards_) for (auto& s : list_) if (s.address == a2) v.push_back(&s);
    const int n = int(v.size()), all = n + 1;   // the last card is a game against bots
    card_ = std::clamp(card_, 0, all - 1);
    if (!ui.editing && !ask_.go) {
        if (ui.key == "LEFTARROW") card_ = (card_ + all - 1) % all;
        if (ui.key == "RIGHTARROW") card_ = (card_ + 1) % all;
        if (ui.key == "R" && !sh.browser->busy()) { cards_.clear(); sh.exec("findservers"); }
    }
    const ServerInfo* s = card_ < n ? v[size_t(card_)] : nullptr;
    picture_ = s ? s->map : practiceMap_;
    std::string last;
    { Lexer lx(var("ui_recent")); lx.next(last); }
    // the strip at the bottom
    const float gap = 14, cw = std::min((ui.W - kEdge * 2 - gap * 5) / 6, 292.0f), ch = std::round(cw * 0.46f), lh = 58, y0 = ui.H - kFoot - ch - lh;
    {
        const float ty = y0 - 52, x = kEdge, w = std::min(ui.W * 0.52f, 1000.0f);
        auto in = ui.enter(40, -30, 0, 320);
        const std::string name = s ? stripColors(s->name) : "Against Bots";
        const std::string kind = !s ? "" : s->address == last ? "Last played" : favs_.count(s->address) ? "Favourite" : isLgServer(*s) ? "Lightning" : s->game;
        // large, in one or two lines
        float size = 92;
        auto lines = [&](float z) {
            std::vector<std::string> l{""};
            Lexer lx(name);
            for (size_t i = 0; i < name.size();) {
                size_t e = name.find(' ', i);
                if (e == name.npos) e = name.size();
                const std::string word = name.substr(i, e - i), joined = l.back().empty() ? word : l.back() + " " + word;
                if (!l.back().empty() && ui.capsWidth(Font::Display, z, joined, 0.01f) > w) l.push_back(word);
                else l.back() = joined;
                i = e + 1;
            }
            return l;
        };
        auto l = lines(size);
        while (l.size() > 2 && size > 52) l = lines(size -= 6);
        if (l.size() > 2) l.resize(2);
        const float step = size * 1.0f, bh = 72, by = ty - bh;
        float y = by - 34 - 34 - step * float(l.size());
        ui.caps(Font::Title, 23, x + 2, y - 32, kind, dim, 0, 0.06f);
        for (auto& t : l) { ui.caps(Font::Display, size, x, y, ui.r.ellipsize(Font::Display, size * ui.s, Ui::upper(t), w * ui.s), hi, 0, 0.01f); y += step; }
        y += 8;
        float mx = x + 2;
        auto fact = [&](const std::string& t, Color c1) { mx += ui.text(Font::Strong, 25, mx, y, t, c1) + 30; };
        if (s) {
            fact(s->map, hi);
            fact(strf("%d / %d", s->humans(), s->maxPlayers), hi);
            fact(strf("%d ms", s->ping), s->ping < 90 ? hi : s->ping < 130 ? warn : bad);
        } else {
            fact(practiceMap_, hi);
            fact(strf("%d bot%s", practiceBots_, practiceBots_ == 1 ? "" : "s"), hi);
        }
        if (primary({x, by, 330, bh}, s ? "Join" : "Start", "Enter") || (ui.key == "ENTER" && !ask_.go)) {
            ui.key.clear();
            if (s) sh.connect(s->address);
            else sh.practice(practiceMap_, practiceBots_, practiceSkill_ + 1, lgOnly_);
            return;
        }
        if (ui.button({x + 330 + 12, by, 190, bh}, s ? "Details" : "Change", Ui::Secondary)) {
            const std::string to = s ? s->address : "";
            open(Play);
            selected_ = to;
            practice_ = !s;
            search_.clear();
            if (s) for (int i : {filter_, 0, 1, 2, 3, 4, 6}) {   // a list it is in
                bool has = false;
                for (size_t k = 0; k < list_.size() && k < group_.size(); k++) has |= list_[k].address == to && (i == 5 ? favs_.count(to) > 0 : (group_[k] >> i & 1) != 0);
                if (has) { filter_ = i; break; }
            }
            return;
        }
    }
    for (int i = 0; i < 6; i++) {
        auto in = ui.enter(90 + 35 * float(i), 0, 46, 340);
        const bool bots = i == n, real = i < n;
        if (!bots && !real && !sh.browser->busy() && !list_.empty()) continue;
        const bool on = i == card_, warm = i < all && ui.hot({kEdge + float(i) * (cw + gap), y0, cw, ch + lh});
        const float up = 10 * ui.anim(9300 + i, on ? 1.0f : 0.0f, 60);
        const Rect q{kEdge + float(i) * (cw + gap), y0 - up, cw, ch}, b{q.x, q.y + ch, cw, lh};
        if (i > n) {   // still asking
            const float f = ui.fade;
            ui.fade *= 0.45f + 0.25f * float(std::sin(nsToMs(nowNs()) * 0.004 - i));
            ui.lit({q.x, q.y, cw, ch + lh}, Ui::Steel, 0, 0, 0, 0, {30, 34, 42, 130}, 0, -1);
            ui.fade = f;
            continue;
        }
        if (on) ui.shadow({q.x, q.y + 10, cw, ch + lh}, 26, 150);
        const std::string map = real ? v[size_t(i)]->map : practiceMap_;
        const int m = ui.r.smallPicture(lower(map));
        const float crop = 0.5f - 0.5f * (ch / cw) * (16.0f / 9);
        ui.box(q, theme::side);
        const int shade = int(lerp(150.0f, 255.0f, ui.anim(9310 + i, on || warm ? 1.0f : 0.0f, 50)));
        if (m >= 0) ui.image(q, m, {u8(shade), u8(shade), u8(shade), 255}, 0, crop, 1, 1 - crop);
        const float t = ui.anim(9320 + i, warm ? 1.0f : 0.0f, warm ? 26.0f : 70.0f);
        if (on) ui.lit(b, Ui::White, t, 0, 0, 0, clear, 0, -1);
        else ui.lit(b, Ui::Steel, t * 0.6f, 0, 0, 0, clear, 0, -1);
        ui.rim({q.x, q.y, cw, ch + lh}, on, 9330 + i);
        const Color c1 = on ? ink : hi, c2 = on ? inkDim : dim;
        ui.textFit(Font::Strong, 20, b.x + 14, b.y + 7, cw - 28, real ? stripColors(v[size_t(i)]->name) : "Against Bots", c1);
        if (real) {
            ui.text(Font::Body, kNote, b.x + 14, b.y + 31, strf("%d / %d", v[size_t(i)]->humans(), v[size_t(i)]->maxPlayers), c2);
            ui.text(Font::Body, kNote, b.x + cw - 14, b.y + 31, strf("%d ms", v[size_t(i)]->ping), c2, 2);
        } else
            ui.text(Font::Body, kNote, b.x + 14, b.y + 31, strf("%d bot%s", practiceBots_, practiceBots_ == 1 ? "" : "s"), c2);
        if (ui.clicked({q.x, q.y, cw, ch + lh})) {
            if (on && ui.doubleClick && real) { sh.connect(v[size_t(i)]->address); return; }
            card_ = i;
        }
    }
}
