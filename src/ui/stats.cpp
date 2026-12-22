// Lightning statistics: accuracy over time, every fight, the record against each opponent, and what the aim did wrong.
#include "ui/menu.h"
#include <filesystem>
namespace stdfs = std::filesystem;
using namespace theme;

// Every shot as a dot around the real hitbox: a cloud to one side or too high says more than a percentage.
static void shotMap(Ui& ui, Rect q, const std::vector<AimShot>& shots) {
    ui.box(q, panel);
    const float k = std::min(q.w / 110, q.h / 96), cx = q.x + q.w / 2, cy = q.y + q.h * 0.55f;
    auto X = [&](float x) { return cx + x * k; };
    auto Y = [&](float z) { return cy - z * k; };
    ui.clip(q);
    ui.box({X(-16.5f), Y(28), 33 * k, 56 * k}, a(hi, 14), 0, a(hi, 90));
    ui.ring(X(0), Y(28), 10.5f * k, 1.6f, 0, 1, a(hi, 90));
    const size_t from = shots.size() > 600 ? shots.size() - 600 : 0;
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = from; i < shots.size(); i++)
            if (shots[i].hit == bool(pass))
                ui.box({X(shots[i].x) - 2, Y(shots[i].z) - 2, 4, 4}, pass ? a(good, 200) : a(bad, 180));
    ui.unclip();
    if (shots.empty()) ui.text(Font::Body, 17, cx, q.y + q.h - 32, "Your shots appear here after a fight", mute, 1);
}

static void chart(Ui& ui, Rect g, const std::vector<LgFight>& f) {
    const Rect p{g.x + 44, g.y + 8, g.w - 44, g.h - 16};
    const size_t N = f.size(), from = N > 120 ? N - 120 : 0, n = N - from;
    float lo = 100, top = 0;
    for (size_t i = from; i < N; i++) { lo = std::min(lo, f[i].accuracy()); top = std::max(top, f[i].accuracy()); }
    lo = std::floor(std::max(lo - 4, 0.0f) / 10) * 10;
    top = std::ceil(std::min(top + 4, 100.0f) / 10) * 10;
    if (top - lo < 20) top = lo + 20;
    auto X = [&](size_t i) { return p.x + (n > 1 ? p.w * float(i) / float(n - 1) : p.w / 2); };
    auto Y = [&](float v) { return p.y + p.h * (1 - (v - lo) / (top - lo)); };
    for (float v = lo; v <= top + 0.1f; v += top - lo > 50 ? 20.0f : 10.0f) {
        ui.rule(p.x, Y(v), p.w);
        ui.text(Font::Number, 16, p.x - 10, Y(v) - 10, strf("%.0f%%", double(v)), mute, 2);
    }
    float py = 0;
    for (size_t i = 0; i < n; i++) {
        const size_t k = from + i, b0 = k >= 9 ? k - 9 : 0;
        float m = 0;
        for (size_t j = b0; j <= k; j++) m += f[j].accuracy();
        m /= float(k - b0 + 1);
        const float v = f[k].accuracy();
        const bool h = ui.hot({X(i) - 6, p.y, 12, p.h});
        ui.box({X(i) - 2, Y(v) - 2, h ? 6.0f : 4.0f, h ? 6.0f : 4.0f}, h ? hi : mute);
        if (i) ui.line(X(i - 1), Y(py), X(i), Y(m), 2.5f, accent);
        py = m;
        if (h)
            ui.tooltip(strf("%.0f%% against %s, %d shots", double(v), stripColors(f[k].opponent).c_str(), f[k].shots));
    }
}

void Menu::statsPage(Rect q) {
    auto& f = sh.game->fights.log();
    const size_t N = f.size();
    const float pw = 420, lw = q.w - pw - 40;
    if (!N) {
        ui.text(Font::Title, 30, q.x, q.y, "No fights yet", hi);
        ui.paragraph(Font::Body, 19, q.x, q.y + 44, 620,
            "Every lightning fight on a server is recorded here: accuracy, damage, who won, and where your "
            "shots went.", dim);
        if (ui.button({q.x, q.y + 112, 240, 46}, "Find an LG server", Ui::Primary)) { filter_ = 0; open(Play); }
        if (!deleted_.empty() && ui.button({q.x + 256, q.y + 112, 240, 46}, "Bring the history back")) {
            sh.game->fights.restore(std::move(deleted_));
            deleted_.clear();
        }
        return;
    }
    // the last 20 fights in one sentence
    double hit = 0, shots = 0, oldHit = 0, oldShots = 0, behind = 0, react = 0;
    int won = 0, lost = 0, nb = 0, nr = 0;
    const size_t last = N > 20 ? N - 20 : 0, prev = last > 20 ? last - 20 : 0;
    for (size_t i = last; i < N; i++) {
        hit += f[i].hits;
        shots += f[i].shots;
        won += f[i].won > 0;
        lost += f[i].won < 0;
        if (f[i].aimed) { behind += double(f[i].behind); nb++; }
        if (f[i].react) { react += f[i].react; nr++; }
    }
    for (size_t i = prev; i < last; i++) { oldHit += f[i].hits; oldShots += f[i].shots; }
    const double now = 100 * hit / std::max(shots, 1.0), was = 100 * oldHit / std::max(oldShots, 1.0);
    const float w = ui.text(Font::Number, 46, q.x, q.y - 8, strf("%.1f%%", now), accent);
    std::string line = strf("accuracy in your last %d fights", int(N - last));
    if (oldShots > 0)
        line += strf(", %.1f %s than the %d before", std::fabs(now - was), now >= was ? "better" : "worse",
            int(last - prev));
    ui.text(Font::Title, 22, q.x + w + 16, q.y - 2, line, hi);
    std::string more = strf("%d won, %d lost", won, lost);
    if (nb)
        more += std::fabs(behind / nb) < 0.5 ? ", aim right on the strafe"
            : strf(", aim %.0f units %s the strafe", std::fabs(behind / nb), behind > 0 ? "behind" : "ahead of");
    if (nr) more += strf(", reversals followed after %.0f ms", react / nr);
    ui.text(Font::Body, 18, q.x + w + 16, q.y + 26, more, dim);
    chart(ui, {q.x, q.y + 66, lw, 230}, f);
    float y = q.y + 316;
    if (const int c = ui.choice(q.x, y, {"Fights", "Opponents"}, byOpponent_, 300, 34); c >= 0) byOpponent_ = c;
    y += 48;
    const Rect lv{q.x, y + 29, lw, q.y + q.h - y - 29};
    auto head = [&](float x, const char* l, bool right = false) {
        ui.text(Font::Body, 16, x, y, l, mute, right ? 2 : 0);
    };
    ui.rule(q.x, y + 28, lw);
    head(q.x + 12, "Opponent");
    if (byOpponent_) {   // the record against everybody met more than once comes first
        struct Rival {
            std::string name;
            int n = 0, won = 0, lost = 0, shots = 0, hits = 0, dealt = 0, taken = 0;
            i64 at = 0;
        };
        std::map<std::string, Rival> all;
        for (auto& x : f) {
            auto& r = all[lower(stripColors(x.opponent))];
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
        const float c[4] = {q.x + lw * 0.52f, q.x + lw * 0.68f, q.x + lw * 0.84f, q.x + lw - 20};
        head(c[0], "Fights", true);
        head(c[1], "Won / lost", true);
        head(c[2], "Accuracy", true);
        head(c[3], "Damage each way", true);
        const float off = ui.scroll(lv, float(v.size()) * 34, 513);
        ui.clip(lv);
        for (size_t i = 0; i < v.size(); i++) {
            const float ry = lv.y + float(i) * 34 - off;
            if (ry > lv.y + lv.h || ry < lv.y - 34) continue;
            auto& r = v[i];
            ui.textFit(Font::Strong, 18, q.x + 12, ry + 7, lw * 0.38f, r.name, hi);
            ui.text(Font::Number, 18, c[0], ry + 7, std::to_string(r.n), dim, 2);
            ui.text(Font::Number, 18, c[1], ry + 7, strf("%d / %d", r.won, r.lost),
                r.won > r.lost ? good : r.won < r.lost ? bad : hi, 2);
            ui.text(Font::Number, 18, c[2], ry + 7, strf("%.0f%%", 100.0 * r.hits / std::max(r.shots, 1)), hi, 2);
            ui.text(Font::Number, 18, c[3], ry + 7, strf("%d / %d", r.dealt / r.n, r.taken / r.n), dim, 2);
        }
        ui.unclip();
        hints({{"", "Damage each way: dealt and taken in an average fight"}});
    } else {
        const float c[5] = {q.x + lw * 0.48f, q.x + lw * 0.63f, q.x + lw * 0.73f, q.x + lw * 0.87f, q.x + lw - 20};
        head(c[0], "Accuracy, you / them", true);
        head(c[1], "Dealt / taken", true);
        head(c[2], "Streak", true);
        head(c[3], "Aim", true);
        head(c[4], "Result", true);
        int si = fightSel_ < 0 ? 0 : std::min(fightSel_, int(N) - 1);
        listKeys(si, int(N), 503, 34, lv.h);
        fightSel_ = si;
        const float off = ui.scroll(lv, float(N) * 34, 503);
        ui.clip(lv);
        for (size_t k = size_t(std::max(off / 34, 0.0f)); k < N; k++) {
            const float ry = lv.y + float(k) * 34 - off;
            if (ry > lv.y + lv.h) break;
            auto& x = f[N - 1 - k];
            const Rect b{q.x, ry, lw - 10, 34};
            const bool on = int(k) == si;
            if (on || ui.hot(b)) ui.box(b, on ? hi : panel);
            const Color c1 = on ? ink : hi, c2 = on ? ink : dim;
            ui.textFit(Font::Strong, 18, q.x + 12, ry + 7, lw * 0.30f, on ? stripColors(x.opponent) : x.opponent, c1);
            ui.text(Font::Number, 18, c[0], ry + 7, x.theirShots > 0 ? strf("%.0f / %.0f%%", double(x.accuracy()), double(x.theirAccuracy()))
                : strf("%.0f%%", double(x.accuracy())), c1, 2);
            ui.text(Font::Number, 18, c[1], ry + 7, strf("%d / %d", x.dealt, x.taken), c2, 2);
            ui.text(Font::Number, 18, c[2], ry + 7, std::to_string(x.streak), c2, 2);
            ui.text(Font::Body, 18, c[3], ry + 7, !x.aimed ? "" : std::fabs(x.behind) < 0.5f ? "on it"
                : strf("%.0f %s", double(std::fabs(x.behind)), x.behind > 0 ? "behind" : "ahead"), c2, 2);
            ui.text(Font::Strong, 18, c[4], ry + 7, x.won > 0 ? "Won" : x.won < 0 ? "Lost" : "Broke off",
                on ? ink : x.won > 0 ? good : x.won < 0 ? bad : mute, 2);
            if (ui.clicked(b)) fightSel_ = int(k);
        }
        ui.unclip();
        hints({{"Enter", "watch this fight"}, {"Del", "delete it"}});
    }
    // right: the shots of the last fight and what they say
    const AimReport& r = sh.game->lastAim;
    const float x = q.x + q.w - pw;
    shotMap(ui, {x, q.y, pw, 330}, r.shots);
    y = q.y + 346;
    ui.text(Font::Title, 22, x, y, "Aim, last fight", hi);
    y += 34;
    if (r.ok)
        for (auto& s : aimAdvice(r.behind, r.high, r.react)) y = ui.paragraph(Font::Body, 18, x, y, pw, s, dim) + 6;
    else
        ui.paragraph(Font::Body, 18, x, y, pw,
            "After a fight this shows whether your beam was behind or ahead of the strafe, too high or low, "
            "and how fast " "you followed a change of direction.", mute);
    const LgFight* sel = byOpponent_ ? nullptr : &f[N - 1 - size_t(std::clamp(fightSel_, 0, int(N) - 1))];
    const float by = q.y + q.h - 92;
    if (sel) {
        const auto lines = dodgeAdvice(*sel);
        y = std::max(y + 14, q.y + 520);
        if (y < by - 130) {
            ui.text(Font::Title, 22, x, y, "Dodging, selected fight", hi);
            y += 34;
            if (lines.empty()) ui.paragraph(Font::Body, 18, x, y, pw, "Too few changes of direction to say anything.", mute);
            for (auto& s : lines) if (y < by - 60) y = ui.paragraph(Font::Body, 18, x, y, pw, s, dim) + 6;
        }
        const std::string demo = sel->demo.empty() ? "" : sh.home + "/demos/" + sel->demo;
        std::error_code ec;
        const bool can = !demo.empty() && stdfs::exists(demo, ec);
        if (!can)
            ui.text(Font::Body, 16, x, by - 26, sel->demo.empty() ? "Not recorded." : "Not saved. A key for Save Match Demo keeps a match afterwards.", mute);
        if (ui.button({x, by, pw, 50}, "Watch this fight", Ui::Primary, can) || (can && ui.key == "ENTER")) {
            sh.watch(demo, sel->at);
            return;
        }
    }
    float lx = x;
    if (sel && (ui.link(lx, q.y + q.h - 26, "Delete this fight") || ui.key == "DEL")) {
        deleted_ = f;
        sh.game->fights.remove(N - 1 - size_t(fightSel_));
        ui.toast("Fight deleted");
        return;
    }
    if (ui.link(lx, q.y + q.h - 26, "Delete everything"))
        ask_ = {"Delete your whole history?", strf("%d fights will be removed.", int(N)), "Delete", [this] {
            deleted_ = sh.game->fights.log();
            sh.game->fights.clear();
        }};
    if (!deleted_.empty() && ui.link(lx, q.y + q.h - 26, "Undo")) {
        sh.game->fights.restore(std::move(deleted_));
        deleted_.clear();
    }
}
