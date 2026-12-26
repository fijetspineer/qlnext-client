// Lightning statistics: accuracy over time, every fight, the record against each opponent, and what the aim did wrong.
#include "ui/menu.h"
#include <filesystem>
namespace stdfs = std::filesystem;
using namespace theme;

// Every shot as a dot around the real hitbox: a cloud to one side or too high says more than a percentage.
static void shotMap(Ui& ui, Rect q, const std::vector<AimShot>& shots) {
    ui.box(q, panel);
    const float k = std::min(q.w / 110, q.h / 92), cx = q.x + q.w / 2, cy = q.y + q.h * 0.56f;
    auto X = [&](float x) { return cx + x * k; };
    auto Y = [&](float z) { return cy - z * k; };
    ui.clip(q);
    ui.box({X(-16.5f), Y(28), 33 * k, 56 * k}, a(hi, 16), 0, a(hi, 110), 2);
    ui.ring(X(0), Y(28), 10.5f * k, 2, 0, 1, a(hi, 110));
    const size_t from = shots.size() > 600 ? shots.size() - 600 : 0;
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = from; i < shots.size(); i++)
            if (shots[i].hit == bool(pass))
                ui.box({X(shots[i].x) - 2.5f, Y(shots[i].z) - 2.5f, 5, 5}, pass ? a(good, 210) : a(bad, 190));
    ui.unclip();
}

static void chart(Ui& ui, Rect g, const std::vector<LgFight>& f) {
    const Rect p{g.x + 58, g.y + 8, g.w - 58, g.h - 16};
    const size_t N = f.size(), from = N > 120 ? N - 120 : 0, n = N - from;
    float lo = 100, top = 0;
    for (size_t i = from; i < N; i++) { lo = std::min(lo, f[i].accuracy()); top = std::max(top, f[i].accuracy()); }
    lo = std::floor(std::max(lo - 4, 0.0f) / 10) * 10;
    top = std::ceil(std::min(top + 4, 100.0f) / 10) * 10;
    if (top - lo < 20) top = lo + 20;
    auto X = [&](size_t i) { return p.x + (n > 1 ? p.w * float(i) / float(n - 1) : p.w / 2); };
    auto Y = [&](float v) { return p.y + p.h * (1 - (v - lo) / (top - lo)); };
    for (float v = lo; v <= top + 0.1f; v += top - lo > 30 ? 20.0f : 10.0f) {
        ui.box({p.x, Y(v), p.w, 1}, panel);
        ui.text(Font::Strong, kNote, p.x - 14, Y(v) - 11, strf("%.0f%%", double(v)), mute, 2);
    }
    {   // the ground below the line, lighter towards it
        std::vector<float> mean(n);
        for (size_t i = 0; i < n; i++) {
            const size_t k = from + i, b0 = k >= 9 ? k - 9 : 0;
            for (size_t j = b0; j <= k; j++) mean[i] += f[j].accuracy() / float(k - b0 + 1);
        }
        for (float x = 0; n > 1 && x < p.w; x += 3) {
            const float at = x / p.w * float(n - 1);
            const size_t i = std::min(size_t(at), n - 2);
            const float y = Y(lerp(mean[i], mean[i + 1], at - float(i)));
            ui.grad({p.x + x, y, 3, p.y + p.h - y}, a(accent, 74), a(accent, 0), false);
        }
    }
    float py = 0;
    for (size_t i = 0; i < n; i++) {
        const size_t k = from + i, b0 = k >= 9 ? k - 9 : 0;
        float m = 0;
        for (size_t j = b0; j <= k; j++) m += f[j].accuracy();
        m /= float(k - b0 + 1);
        const float v = f[k].accuracy();
        const bool h = ui.hot({X(i) - 6, p.y, 12, p.h});
        ui.box({X(i) - (h ? 4.0f : 2.5f), Y(v) - (h ? 4.0f : 2.5f), h ? 8.0f : 5.0f, h ? 8.0f : 5.0f}, h ? hi : mute);
        if (i) ui.line(X(i - 1), Y(py), X(i), Y(m), 3.5f, accent);
        py = m;
        if (h) ui.tooltip(strf("%.0f%% against %s", double(v), stripColors(f[k].opponent).c_str()));
    }
}

void Menu::statsPage(Rect q) {
    auto& f = sh.game->fights.log();
    const size_t N = f.size();
    const Rect p = side();
    if (!N) {
        auto in = ui.enter(30, -24, 0);
        const float y = title({kEdge, kTop + 40, ui.W - kEdge * 2, 0}, "No fights yet", "Your lightning fights show up here.") + 20;
        if (primary({kEdge, y, 340, 72}, "Find a server", "")) { open(Play); openItem(0); return; }
        if (!deleted_.empty() && ui.button({kEdge + 354, y, 320, 72}, "Bring them back")) {
            sh.game->fights.restore(std::move(deleted_));
            deleted_.clear();
        }
        return;
    }
    {
        int sel = -1;
        const auto items = pageItems(sel);
        columnItems(items, sel);
    }
    auto in = ui.enter(50, -24, 0);
    // the last 20 fights in one number, which runs up when you open the page
    double hit = 0, shots = 0, oldHit = 0, oldShots = 0;
    int won = 0, lost = 0;
    const size_t last = N > 20 ? N - 20 : 0, prev = last > 20 ? last - 20 : 0;
    for (size_t i = last; i < N; i++) { hit += f[i].hits; shots += f[i].shots; won += f[i].won > 0; lost += f[i].won < 0; }
    for (size_t i = prev; i < last; i++) { oldHit += f[i].hits; oldShots += f[i].shots; }
    const double now = 100 * hit / std::max(shots, 1.0), was = 100 * oldHit / std::max(oldShots, 1.0);
    ui.text(Font::Display, 168, q.x - 4, q.y - 48, strf("%.1f%%", now * double(ease((ui.age - 60) / 900))), accent);
    const float w = ui.width(Font::Display, 168, strf("%.1f%%", now)) + 30;
    ui.textFit(Font::Title, 30, q.x + w, q.y + 34, q.w - w, strf("in your last %d fights", int(N - last)), hi);
    std::string more = strf("%d won, %d lost", won, lost);
    if (oldShots > 0) more += strf(", %.1f %s", std::fabs(now - was), now >= was ? "better than before" : "worse than before");
    ui.textFit(Font::Body, 23, q.x + w, q.y + 76, q.w - w, more, dim);
    chart(ui, {q.x, q.y + 152, q.w, 216}, f);
    float y = q.y + 398;
    const float rh = 46;
    const Rect lv{q.x, y + 34, q.w, q.y + q.h - y - 34};
    auto head = [&](float x, const char* l, bool right = true) { ui.text(Font::Body, kNote, x, y, l, mute, right ? 2 : 0); };
    head(q.x + 16, "Opponent", false);
    if (byOpponent_) {   // the record against everybody met more than once comes first
        struct Rival {
            std::string name;
            int n = 0, won = 0, lost = 0, shots = 0, hits = 0, dealt = 0, taken = 0;
            i64 at = 0;
        };
        std::map<std::string, Rival> all;
        const auto ids = sh.game->fights.accounts();
        for (size_t i = 0; i < N; i++) {
            auto& x = f[i];
            auto& r = all[ids[i] ? "#" + std::to_string(ids[i]) : lower(stripColors(x.opponent))];   // the newest name stays
            r.name = x.opponent;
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
        head(c[0], "Fights");
        head(c[1], "Won / lost");
        head(c[2], "Accuracy");
        head(c[3], "Damage a fight");
        const float off = ui.scroll(lv, float(v.size()) * rh, 513);
        ui.clip(lv);
        for (size_t i = 0; i < v.size(); i++) {
            const float ry = lv.y + float(i) * rh - off;
            if (ry > lv.y + lv.h || ry < lv.y - rh) continue;
            auto& r = v[i];
            ui.row({q.x, ry, q.w - 10, rh - 2}, false);
            ui.textFit(Font::Strong, kText, q.x + 16, ry + 9, q.w * 0.36f, r.name, hi);
            ui.text(Font::Strong, kText, c[0], ry + 9, std::to_string(r.n), dim, 2);
            ui.text(Font::Strong, kText, c[1], ry + 9, strf("%d / %d", r.won, r.lost), r.won > r.lost ? good : r.won < r.lost ? bad : hi, 2);
            ui.text(Font::Strong, kText, c[2], ry + 9, strf("%.0f%%", 100.0 * r.hits / std::max(r.shots, 1)), hi, 2);
            ui.text(Font::Strong, kText, c[3], ry + 9, strf("%d / %d", r.dealt / r.n, r.taken / r.n), dim, 2);
        }
        ui.unclip();
    } else {
        const float c[5] = {q.x + q.w * 0.40f, q.x + q.w * 0.51f, q.x + q.w * 0.67f, q.x + q.w * 0.79f, q.x + q.w - 24};
        head(c[0], "You");
        head(c[1], "Them");
        head(c[2], "Dealt / taken");
        head(c[3], "In a row");
        head(c[4], "Result");
        int si = fightSel_ < 0 ? 0 : std::min(fightSel_, int(N) - 1);
        listKeys(si, int(N), 503, rh, lv.h);
        fightSel_ = si;
        const float off = ui.scroll(lv, float(N) * rh, 503);
        ui.clip(lv);
        auto show = [&](bool on) { for (size_t k = size_t(std::max(off / rh, 0.0f)); k < N; k++) {
            const float ry = lv.y + float(k) * rh - off;
            if (ry > lv.y + lv.h) break;
            auto& x = f[N - 1 - k];
            const Rect b{q.x, ry, q.w - 10, rh - 2};
            const auto l = ui.tone(b, on);
            ui.textFit(Font::Strong, kText, q.x + 16, ry + 9, q.w * 0.28f, l.on ? stripColors(x.opponent) : x.opponent, l.a);
            ui.text(Font::Strong, kText, c[0], ry + 9, strf("%.0f%%", double(x.accuracy())), l.a, 2);
            ui.text(Font::Strong, kText, c[1], ry + 9, x.theirShots > 0 ? strf("%.0f%%", double(x.theirAccuracy())) : "", l.b, 2);
            ui.text(Font::Strong, kText, c[2], ry + 9, strf("%d / %d", x.dealt, x.taken), l.b, 2);
            ui.text(Font::Strong, kText, c[3], ry + 9, std::to_string(x.streak), l.b, 2);
            ui.text(Font::Strong, kText, c[4], ry + 9, x.won > 0 ? "Won" : x.won < 0 ? "Lost" : "Broke off",
                l.on ? ink : x.won > 0 ? good : x.won < 0 ? bad : mute, 2);
            if (!on && ui.clicked(b)) fightSel_ = int(k);
        } };
        show(false);
        Rect m = ui.glide(9420, {q.x, float(si) * rh, q.w - 10, rh - 2});
        m.y += lv.y - off;
        ui.mark(m, show);
        ui.unclip();
    }
    // right: the shots of the last fight and what they say
    const AimReport& r = sh.game->lastAim;
    auto in2 = ui.enter(120, 40, 0, 320);
    const float x = p.x, pw = p.w, mh = std::round(p.w * 0.62f), by = p.y + p.h - 72;
    ui.box({p.x, p.y, p.w, mh}, {255, 255, 255, 10});
    shotMap(ui, {p.x, p.y, p.w, mh}, r.shots);
    y = p.y + mh + 24;
    ui.text(Font::Title, 26, x, y, "Last Fight", hi);
    y += 42;
    if (r.ok) for (auto& t : aimAdvice(r.behind, r.high, r.react)) y = ui.paragraph(Font::Body, 20, x, y, pw, t, dim) + 6;
    else y = ui.paragraph(Font::Body, 20, x, y, pw, "Your shots show up here after a fight.", mute);
    const LgFight* sel = byOpponent_ ? nullptr : &f[N - 1 - size_t(std::clamp(fightSel_, 0, int(N) - 1))];
    float lx = x;
    if (sel) {
        y += 18;
        if (const auto lines = dodgeAdvice(*sel); !lines.empty() && y < by - 200) {
            ui.text(Font::Title, 26, x, y, "Your Dodging", hi);
            y += 42;
            for (auto& t : lines) if (y < by - 120) y = ui.paragraph(Font::Body, 20, x, y, pw, t, dim) + 6;
        }
        const std::string demo = sel->demo.empty() ? "" : sh.home + "/demos/" + sel->demo;
        std::error_code ec;
        const bool can = !demo.empty() && stdfs::exists(demo, ec);
        if (primary({x, by, pw, 72}, can ? "Watch this fight" : "Not recorded", "Enter", can) || (can && ui.key == "ENTER" && !ask_.go)) {
            sh.watch(demo, sel->at);
            return;
        }
        if (ui.link(lx, by - 50, "Delete") || (ui.key == "DEL" && !ask_.go)) {
            deleted_ = f;
            sh.game->fights.remove(N - 1 - size_t(fightSel_));
            ui.toast("Fight deleted");
            return;
        }
    }
    if (ui.link(lx, by - 50, "Delete all"))
        ask_ = {strf("Delete all %d fights?", int(N)), "", "Delete", [this] {
            deleted_ = sh.game->fights.log();
            sh.game->fights.clear();
        }};
    if (!deleted_.empty() && ui.link(lx, by - 50, "Undo")) {
        sh.game->fights.restore(std::move(deleted_));
        deleted_.clear();
    }
}
