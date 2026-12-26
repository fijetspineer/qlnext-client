// Every part of the HUD in its real place and size, to be dragged somewhere else. What is only there for a moment is shown too.
#include "ui/menu.h"
using namespace theme;

void Menu::hudEditor() {
    auto& g = *sh.game;
    const bool simple = !sh.con->find("cg_hudStyle")->i, choose = !simple && var("ui_hud") == "0";   // choose: the server picks the layout
    const char* places = simple ? "cg_hudPlacesSimple" : "cg_hudPlaces";
    auto spots = g.hudEditor(choose ? placeClassic_ : var("ui_hud") == "2");
    for (auto& s : spots)
        for (Rect* q : {&s.at, &s.home}) *q = {q->x / ui.s, q->y / ui.s, q->w / ui.s, q->h / ui.s};
    const Vec2 m = ui.at();
    auto find = [&](int part) {
        const auto i = std::find_if(spots.begin(), spots.end(), [&](auto& s) { return s.part == part; });
        return i == spots.end() ? nullptr : &*i;
    };
    if (!find(held_)) held_ = -1;

    // ---- the bar with the buttons: where nothing else is, and gone while something is dragged ----
    const float bw = choose ? 850 : 640, bh = 62;
    auto barAt = [&](float y) { return Rect{(ui.W - bw) / 2, y, bw, bh}; };
    auto free = [&](float y) {
        const Rect b = barAt(y);
        return std::none_of(spots.begin(), spots.end(), [&](auto& s) {
            return s.at.x < b.x + b.w && b.x < s.at.x + s.at.w && s.at.y < b.y + b.h && b.y < s.at.y + s.at.h; });
    };
    if (!ui.down && !free(barY_))
        for (float y : {330.0f, 760.0f, 400.0f, 690.0f, 260.0f, 830.0f}) if (free(y)) { barY_ = y; break; }
    const Rect bar = barAt(barY_);
    const bool onBar = !dragging_ && bar.has(m);

    // ---- picking up and dragging ----
    int over = -1;
    float least = 1e12f;
    for (auto& s : spots)   // the smallest one under the mouse, so nothing hides below something large
        if (!onBar && ui.active && s.at.has(m) && s.at.w * s.at.h < least) { least = s.at.w * s.at.h; over = s.part; }
    if (over >= 0 || dragging_) ui.cursorHand = true;
    if (ui.pressed && !onBar) {
        held_ = over;
        grabAt_ = m;
        if (held_ >= 0) {   // from where it is seen, which can be less far than what was asked for
            auto* s = find(held_);
            grabMove_ = {s->at.x - s->home.x, s->at.y - s->home.y};
        }
    }
    float lineX = -1, lineY = -1;
    if (held_ >= 0 && ui.down && !onBar) {
        const auto* s = find(held_);
        const Vec2 by{m.x - grabAt_.x, m.y - grabAt_.y};
        if (!dragging_ && std::fabs(by.x) + std::fabs(by.y) > 4) { dragging_ = true; undoPlaces_.clear(); }
        if (dragging_) {
            // to the edges and the middle of the screen, and in line with the parts that are always there
            auto snap = [&](float at, float size, float all, bool across, float& line) {
                float best = 6, to = at;
                auto offer = [&](float mine, float theirs) {
                    if (const float d = std::fabs(theirs - mine); d < best) { best = d; to = at + theirs - mine; line = theirs; }
                };
                offer(at + size / 2, all / 2);
                offer(at, 0);
                offer(at + size, all);
                for (auto& o : spots) {
                    if (o.part == held_ || kHudParts[o.part].brief) continue;
                    const float a0 = across ? o.at.x : o.at.y, a1 = a0 + (across ? o.at.w : o.at.h);
                    offer(at, a0);
                    offer(at + size, a1);
                    offer(at, a1);
                    offer(at + size, a0);
                    offer(at + size / 2, (a0 + a1) / 2);
                    if (across) offer(at + size / 2, all - (a0 + a1) / 2);   // as far from the middle as its counterpart
                }
                return std::clamp(to, 0.0f, std::max(all - size, 0.0f));
            };
            const float x = snap(s->home.x + grabMove_.x + by.x, s->home.w, ui.W, true, lineX),
                y = snap(s->home.y + grabMove_.y + by.y, s->home.h, ui.H, false, lineY);
            g.hudMove(held_) = {x - s->home.x, y - s->home.y};
        }
    } else if (dragging_) {
        dragging_ = false;
        g.hudKeep();
    }

    // ---- keys ----
    auto moveBy = [&](float x, float y) {
        const auto* s = find(held_);
        if (!s) return;
        g.hudMove(held_) = {std::clamp(s->at.x + x, 0.0f, std::max(ui.W - s->at.w, 0.0f)) - s->home.x,
            std::clamp(s->at.y + y, 0.0f, std::max(ui.H - s->at.h, 0.0f)) - s->home.y};
        g.hudKeep();
    };
    auto putBack = [&] {
        if (held_ < 0) return;
        g.hudMove(held_) = {};
        g.hudKeep();
    };
    if (!dragging_) {
        if (ui.key == "LEFTARROW") moveBy(-1, 0);
        if (ui.key == "RIGHTARROW") moveBy(1, 0);
        if (ui.key == "UPARROW") moveBy(0, -1);
        if (ui.key == "DOWNARROW") moveBy(0, 1);
        if (ui.key == "BACKSPACE") putBack();
        if (ui.key == "TAB" && !spots.empty()) {
            size_t i = 0;
            while (i < spots.size() && spots[i].part != held_) i++;
            held_ = spots[(i + 1) % spots.size()].part;
        }
    }

    // ---- frames and the name of what is meant ----
    for (auto& s : spots) {
        const bool on = s.part == held_, warm = s.part == over && !dragging_;
        ui.box({s.at.x - 1, s.at.y - 1, s.at.w + 2, s.at.h + 2}, a(hi, warm || on ? 18 : 0), 0, on ? accent : a(hi, warm ? 190 : 60), on ? 2.0f : 1.0f);
        if (!warm && !on) continue;
        const char* name = kHudParts[s.part].name;
        const float w = ui.width(Font::Strong, 16, name) + 16, x = std::clamp(s.at.x - 1, 0.0f, ui.W - w),
            y = s.at.y >= 28 ? s.at.y - 27 : s.at.y + s.at.h + 3;
        ui.box({x, y, w, 24}, on ? accent : bg);
        ui.text(Font::Strong, 16, x + 8, y + 3, name, on ? ink : hi);
    }
    if (lineX >= 0) ui.box({std::min(lineX, ui.W - 1), 0, 1, ui.H}, accent);
    if (lineY >= 0) ui.box({0, std::min(lineY, ui.H - 1), ui.W, 1}, accent);
    if (dragging_) return;

    ui.box(bar, a(panel, 248), theme::round);
    ui.text(Font::Strong, 19, bar.x + 20, bar.y + 10, held_ < 0 ? "Drag anything to move it" : kHudParts[held_].name, hi);
    ui.text(Font::Body, 16, bar.x + 20, bar.y + 34, held_ < 0 ? "Escape when you are done" : "Arrow keys for small steps", mute);
    float r = bar.x + bar.w - 12;
    auto button = [&](const char* label, float w, Ui::Kind k, bool can) {
        r -= w;
        const bool hit = ui.button({r, bar.y + 12, w, 38}, label, k, can);
        r -= 8;
        return hit;
    };
    if (button("Done", 90, Ui::Primary, true)) placing_ = false;
    static const char* old[] = {"cg_hudRise", "cg_drawInputCmdsX", "cg_drawInputCmdsY"};   // moved things before there was this page
    if (!undoPlaces_.empty()) {
        if (button("Undo", 104, Ui::Secondary, true)) {
            for (auto& [n, v] : undoPlaces_) sh.con->set(n, v);
            undoPlaces_.clear();
        }
    } else {
        bool any = !var(places).empty();
        for (auto* n : old) any |= !simple && var(n) != sh.con->find(n)->def;
        if (button("Reset All", 104, Ui::Secondary, any)) {
            undoPlaces_ = {{places, var(places)}};
            if (!simple) for (auto* n : old) undoPlaces_.push_back({n, var(n)});
            for (auto& [n, v] : undoPlaces_) sh.con->set(n, sh.con->find(n)->def);
        }
    }
    const Vec2 now = held_ < 0 ? Vec2{} : g.hudMove(held_);
    if (button("Reset", 84, Ui::Secondary, now.x || now.y)) putBack();
    if (choose)
        if (const int to = ui.segments({r - 194, bar.y + 12, 190, 38}, {"Lightning", "Classic"}, placeClassic_); to >= 0) {
            placeClassic_ = to;
            held_ = -1;
        }
}
