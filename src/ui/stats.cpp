// Lightning statistics: every fight as a line and as a bar, the record against each opponent, and where your beam went, on
// somebody who stands there for it.
#include "ui/menu.h"
#include <filesystem>
namespace stdfs = std::filesystem;
using namespace theme;

// One bar for every fight, as high as its accuracy: won ones are bright, the chosen one is red. The line is the mean of ten.
static int bars(Ui& ui, Rect g, const std::vector<LgFight>& f, int chosen, const std::function<std::string(size_t)>& foe) {
    const size_t N = f.size(), from = N > 90 ? N - 90 : 0, n = N - from;
    float top = 0;
    for (size_t i = from; i < N; i++) top = std::max(top, f[i].accuracy());
    top = std::max(std::ceil(top / 10) * 10, 20.0f);
    const float w = std::min(g.w / float(n), 18.0f), x0 = g.x + g.w - w * float(n);
    auto Y = [&](float v) { return g.y + g.h * (1 - v / top); };
    int hit = -1;
    float px = 0, py = 0;
    for (size_t i = 0; i < n; i++) {
        const size_t k = from + i;
        const Rect all{x0 + w * float(i), g.y, w, g.h};
        const bool h = ui.hot(all), on = int(k) == chosen;
        const float y = Y(f[k].accuracy());
        ui.box({all.x, y, std::max(w - 3, 1.5f), g.y + g.h - y}, on ? red : h ? hi : a(hi, f[k].won > 0 ? 150 : 62));
        if (h) ui.tooltip(strf("%.0f%% against %s", double(f[k].accuracy()), stripColors(foe(k)).c_str()));
        if (ui.clicked(all)) hit = int(k);
        const size_t b0 = k >= 9 ? k - 9 : 0;
        float m = 0;
        for (size_t j = b0; j <= k; j++) m += f[j].accuracy();
        const float mx = all.x + w / 2, my = Y(m / float(k - b0 + 1));
        if (i) ui.line(px, py, mx, my, 3, hi);
        px = mx;
        py = my;
    }
    return hit;
}

void Menu::statsPage() {
    auto& f = sh.game->fights.log();
    const size_t N = f.size();
    if (!N) {
        head("Stats", {}, -1);
        auto in = ui.enter(40, -30, 0);
        ui.text(Font::Body, kText, edge(), 180, "No fights yet.", dim);
        if (primary({edge(), 240, 400, 76}, "Find a server", "")) { filter_ = 0; open(Play); return; }
        keys({{"Esc", "Back"}, {"Z", "Undo delete", !deleted_.empty()}});
        if (ui.key == "Z" && !deleted_.empty()) { sh.game->fights.restore(std::move(deleted_)); deleted_.clear(); }
        return;
    }
    if (const int to = head("Stats", {"Fights", "Opponents"}, byOpponent_); to >= 0) byOpponent_ = to;
    const std::string enemy = var("cg_forceEnemyModel");
    wears_ = enemy.empty() ? "keel" : enemy;
    const Rect p = aside(), q = body(std::min(p.x - 90 - edge(), 1060.0f));
    auto in = ui.enter(40, -30, 0);
    // the last 20 fights in one number, and all of them as bars
    double hit = 0, shots = 0;
    int won = 0, lost = 0;
    const size_t last = N > 20 ? N - 20 : 0;
    for (size_t i = last; i < N; i++) { hit += f[i].hits; shots += f[i].shots; won += f[i].won > 0; lost += f[i].won < 0; }
    const auto ids = sh.game->fights.accounts();
    auto foe = [&](size_t i) { return sh.names ? sh.names->called(ids[i], f[i].opponent) : f[i].opponent; };
    ui.word(Font::Title, 74, q.x - 2, q.y + 62, strf("%.1f%%", 100 * hit / std::max(shots, 1.0)), hi);
    ui.text(Font::Body, 20, q.x, q.y + 82, strf("last %d fights: %d won, %d lost", int(N - last), won, lost), dim);
    int si = fightSel_ < 0 ? 0 : std::min(fightSel_, int(N) - 1);
    if (const int b = bars(ui, {q.x + 370, q.y + 2, q.w - 370, 104}, f, byOpponent_ ? -1 : int(N) - 1 - si, foe); b >= 0) { byOpponent_ = false; si = int(N) - 1 - b; ui.reveal(503, float(si) * 46, float(si + 1) * 46, 300); }
    const float y = q.y + 142, rh = 46;
    const Rect lv{0, y + 34, q.x + q.w, q.y + q.h - y - 34}, sv{q.x, lv.y, q.w + 12, lv.h};
    auto top = [&](float x, const char* l) { ui.text(Font::Body, kNote, x, y, l, mute, 2); };
    ui.text(Font::Body, kNote, q.x, y, "Opponent", mute);
    bool plays = false;
    if (byOpponent_) {   // the record against everybody met more than once comes first
        struct Rival {
            std::string name;
            int n = 0, won = 0, lost = 0, shots = 0, hits = 0, dealt = 0, taken = 0;
            i64 at = 0;
        };
        std::map<std::string, Rival> all;
        const Names none;
        for (size_t i = 0; i < N; i++) {
            auto& x = f[i];
            auto& r = all[(sh.names ? *sh.names : none).key(ids[i], x.opponent)];   // the newest name stays, one alias is one person
            r.name = foe(i);
            r.n++;
            r.won += x.won > 0;
            r.lost += x.won < 0;
            r.shots += x.shots;
            r.hits += x.hits;
            r.dealt += x.dealt;
            r.taken += x.taken;
            r.at = x.when;
        }
        std::vector<Rival> v;
        for (auto& [k, r] : all) v.push_back(r);
        std::sort(v.begin(), v.end(), [](auto& x, auto& y) { return x.n != y.n ? x.n > y.n : x.at > y.at; });
        const float c[4] = {q.x + q.w * 0.50f, q.x + q.w * 0.66f, q.x + q.w * 0.82f, q.x + q.w - 24};
        top(c[0], "Fights");
        top(c[1], "Won / lost");
        top(c[2], "Accuracy");
        top(c[3], "Dealt / taken");
        const float off = ui.scroll(sv, float(v.size()) * rh, 513);
        ui.clip({0, lv.y, lv.w + 40, lv.h});
        for (size_t i = 0; i < v.size(); i++) {
            const float ry = lv.y + float(i) * rh - off;
            if (ry > lv.y + lv.h || ry < lv.y - rh) continue;
            auto& r = v[i];
            const Rect b{0, ry, q.x + q.w + 10, rh};
            if (ui.hot(b)) ui.box(b, hover);
            ui.textFit(Font::Strong, kText, q.x, ry + 9, q.w * 0.36f, r.name, hi);
            ui.text(Font::Strong, kText, c[0], ry + 9, std::to_string(r.n), dim, 2);
            ui.text(Font::Strong, kText, c[1], ry + 9, strf("%d / %d", r.won, r.lost), r.won > r.lost ? good : r.won < r.lost ? bad : hi, 2);
            ui.text(Font::Strong, kText, c[2], ry + 9, strf("%.0f%%", 100.0 * r.hits / std::max(r.shots, 1)), hi, 2);
            ui.text(Font::Strong, kText, c[3], ry + 9, strf("%d / %d", r.dealt / r.n, r.taken / r.n), dim, 2);
        }
        ui.unclip();
    } else {
        const float c[5] = {q.x + q.w * 0.42f, q.x + q.w * 0.53f, q.x + q.w * 0.69f, q.x + q.w * 0.81f, q.x + q.w - 24};
        top(c[0], "You");
        top(c[1], "Them");
        top(c[2], "Dealt / taken");
        top(c[3], "Streak");
        top(c[4], "Result");
        listKeys(si, int(N), 503, rh, lv.h);
        fightSel_ = si;
        const float off = ui.scroll(sv, float(N) * rh, 503);
        ui.clip({0, lv.y, lv.w + 40, lv.h});
        ui.bar(9420, {0, float(si) * rh, q.x + q.w + 10, rh}, lv.y - off);
        for (size_t k = size_t(std::max(off / rh, 0.0f)); k < N; k++) {
            const float ry = lv.y + float(k) * rh - off;
            if (ry > lv.y + lv.h) break;
            auto& x = f[N - 1 - k];
            const Rect b{0, ry, q.x + q.w + 10, rh};
            const auto l = ui.tone(b, int(k) == si);
            ui.textFit(Font::Strong, kText, q.x, ry + 9, q.w * 0.30f, l.on ? stripColors(foe(N - 1 - k)) : foe(N - 1 - k), l.a);
            ui.text(Font::Strong, kText, c[0], ry + 9, strf("%.0f%%", double(x.accuracy())), l.a, 2);
            ui.text(Font::Strong, kText, c[1], ry + 9, x.theirShots > 0 ? strf("%.0f%%", double(x.theirAccuracy())) : "", l.b, 2);
            ui.text(Font::Body, kText, c[2], ry + 9, strf("%d / %d", x.dealt, x.taken), l.b, 2);
            ui.text(Font::Body, kText, c[3], ry + 9, std::to_string(x.streak), l.b, 2);
            ui.text(Font::Strong, kText, c[4], ry + 9, x.won > 0 ? "Won" : x.won < 0 ? "Lost" : "Draw", l.on ? hi : x.won > 0 ? good : x.won < 0 ? bad : mute, 2);
            if (ui.clicked(b)) { plays = fightSel_ == int(k) && ui.doubleClick; fightSel_ = int(k); }
        }
        ui.unclip();
    }
    // every shot of the last fight, on somebody of the right size
    const AimReport& r = sh.game->lastAim;
    if (!sh.inGame && !worn_.empty() && !r.shots.empty()) {
        auto in2 = ui.enter(260, 0, 0, 400);
        const Vec2 lo = onScreen({-12, 16.5f, -24}), hi2 = onScreen({-12, -16.5f, 32});
        for (auto [cx, cy, sx, sy] : {std::array{lo.x, hi2.y, 1.0f, 1.0f}, {hi2.x, hi2.y, -1.0f, 1.0f}, {lo.x, lo.y, 1.0f, -1.0f}, {hi2.x, lo.y, -1.0f, -1.0f}}) {   // the corners of what counts as a hit
            ui.box({cx - (sx < 0 ? 26.0f : 0.0f), cy - (sy < 0 ? 3.0f : 0.0f), 26, 3}, hi);
            ui.box({cx - (sx < 0 ? 3.0f : 0.0f), cy - (sy < 0 ? 26.0f : 0.0f), 3, 26}, hi);
        }
        const size_t from = r.shots.size() > 500 ? r.shots.size() - 500 : 0;
        for (int pass = 0; pass < 2; pass++)
            for (size_t i = from; i < r.shots.size(); i++)
                if (r.shots[i].hit == bool(pass)) {
                    const Vec2 at = onScreen({-14, -r.shots[i].x, 4 + r.shots[i].z});
                    ui.box({at.x - 3, at.y - 3, 6, 6}, pass ? a(hi, 235) : a(red, 235));
                }
    }
    if (!sh.inGame) pool(p.x, ui.H * 0.66f);
    auto in3 = ui.enter(120, 50, 0, 280);
    const float by = ui.H - 52 - 84;
    const LgFight* sel = byOpponent_ ? nullptr : &f[N - 1 - size_t(std::clamp(fightSel_, 0, int(N) - 1))];
    {
        std::vector<std::string> lines = r.ok ? aimAdvice(r) : std::vector<std::string>{"Your shots appear here after a fight."};
        if (sel) for (auto& t : dodgeAdvice(*sel)) lines.push_back(t);
        if (lines.size() > 3) lines.resize(3);
        float ty = by - 24;
        for (size_t i = lines.size(); i-- > 0;) {   // from the bottom upwards
            float rowsN = 1, w = 0;
            for (size_t c = 0; c < lines[i].size();) { const size_t e = std::min(lines[i].find(' ', c), lines[i].size()); const float ww = ui.width(Font::Body, 20, lines[i].substr(c, e - c) + " "); if (w + ww > p.w) { rowsN++; w = 0; } w += ww; c = e + 1; }
            ty -= rowsN * 28 + 6;
            ui.paragraph(Font::Body, 20, p.x, ty, p.w, lines[i], hi);
        }
    }
    const std::string demo = !sel || sel->demo.empty() ? "" : sh.home + "/demos/" + sel->demo;
    std::error_code ec;
    const bool can = !demo.empty() && stdfs::exists(demo, ec);
    if (sel && (primary({p.x, by, p.w, 84}, can ? "Watch" : "Not recorded", "Enter", can) || (can && (plays || ui.key == "ENTER") && !ask_.go))) {
        sh.watch(demo, sel->at);
        return;
    }
    keys({{"Esc", "Back"}, {"Del", "Delete", sel != nullptr}, {"X", "Delete all"}, {"Z", "Undo delete", !deleted_.empty()}});
    if (page != Stats || ui.editing || ask_.go) return;
    if (ui.key == "Q" || ui.key == "E") byOpponent_ = !byOpponent_;
    if (ui.key == "DEL" && sel) {
        deleted_ = f;
        sh.game->fights.remove(N - 1 - size_t(fightSel_));
        ui.toast("Deleted");
    } else if (ui.key == "X")
        ask_ = {strf("Delete all %d fights?", int(N)), "", "Delete", [this] {
            deleted_ = sh.game->fights.log();
            sh.game->fights.clear();
        }};
    else if (ui.key == "Z" && !deleted_.empty()) {
        sh.game->fights.restore(std::move(deleted_));
        deleted_.clear();
    }
}
