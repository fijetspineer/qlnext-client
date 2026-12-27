// People: the Steam profile of somebody in your match, your friends, and you.
#include "ui/menu.h"
#include <ctime>
using namespace theme;

static std::string hours(float h) { return h < 0.05f ? "none" : h < 10 ? strf("%.1f h", double(h)) : strf("%.0f h", double(h)); }

static std::string dayText(i64 t) {   // when somebody was seen, as people say it
    const time_t a = time_t(t), b = ::time(nullptr);
    tm x = *localtime(&a), y = *localtime(&b);
    const tm day = x;
    for (tm* d : {&x, &y}) { d->tm_hour = 12; d->tm_min = d->tm_sec = 0; d->tm_isdst = -1; }
    const i64 ago = (i64(mktime(&y)) - i64(mktime(&x)) + 43200) / 86400;
    if (ago <= 0) return "today";
    if (ago == 1) return "yesterday";
    if (ago < 7) return strf("%d days ago", int(ago));
    char s[24];
    strftime(s, sizeof s, ago < 330 ? "%d %b" : "%b %Y", &day);
    return s[0] == '0' ? s + 1 : s;
}

// Somebody's picture; whoever has none, such as a bot, gets the icon of their model.
void Menu::face(Rect q, u64 id, const std::string& model, bool large) {
    int m = sh.picture ? sh.picture(id, large) : -1;
    if (m < 0 && large && sh.picture) m = sh.picture(id, false);
    if (m < 0 && !model.empty()) {
        m = ui.r.registerMaterial("models/players/" + lower(model.substr(0, model.find('/'))) + "/icon_default", Surface::Ui);
        if (!ui.r.imageReady(m)) m = -1;
    }
    if (m < 0) ui.box(q, hover);
    else ui.image(q, m, {255, 255, 255, 255});
}

void Menu::profilePane(Rect z, const Person& who) {
    auto in = ui.enter(60, 40, 0, 320);
    const Rect q = z;
    const bool real = SteamPeople::valid(who.id), me = real && who.id == sh.steam->steamId(), on = sh.people && sh.people->running();
    const SteamProfile p = real && on ? sh.people->profile(who.id) : SteamProfile{};
    Names* known = real && !me ? sh.names : nullptr;
    const std::string here = stripColors(who.name), name = p.name.empty() ? here : p.name, alias = known ? known->alias(who.id) : "";
    const float pic = 128, tx = q.x + pic + 20, tw = q.w - pic - 20;
    face({q.x, q.y, pic, pic}, who.id, who.model, true);
    ui.textFit(Font::Display, 44, tx, q.y - 8, tw, !alias.empty() ? alias : name.empty() ? "Player" : name, hi);
    float y = q.y + 46;
    auto under = [&](Font f, const std::string& t, Color c) { ui.textFit(f, 20, tx, y, tw, t, c); y += 28; };
    if (!real) under(Font::Body, "Bot", mute);
    else if (p.state == SteamProfile::Ready && !p.status.empty()) {
        const bool playing = p.status.starts_with("In-Game"), online = p.status.starts_with("Online");
        under(Font::Body, playing && p.status.size() > 8 ? p.status.substr(8) : p.status, playing ? good : online ? hi : mute);
    }
    if (!alias.empty() && !name.empty()) under(Font::Body, name, dim);   // the real one stays in sight
    if (!here.empty() && here != name) under(Font::Body, "Here: " + here, dim);
    if (p.vacBan || p.tradeBan) under(Font::Strong, p.vacBan ? "VAC ban" : "Trade ban", bad);
    y = std::max(q.y + pic + 30, y + 12);
    if (known) {
        if (aliasOf_ != who.id && ui.editing == &alias_) ui.editing = nullptr;
        if (ui.editing != &alias_) alias_ = alias;   // whatever was not confirmed is gone
        aliasOf_ = who.id;
        if (ui.field({q.x, y, q.w, 46}, alias_, "Alias")) {
            known->setAlias(who.id, alias_);
            ui.editing = nullptr;
            if (const std::string now = known->alias(who.id); now != alias) ui.toast(now.empty() ? "Alias removed" : "Alias saved");
        }
        y += 46 + 24;
    }
    const float end = q.y + q.h - 72 - 50 - (real && who.client >= 0 ? 38.0f : 0.0f) - 16;   // above the links
    auto fact = [&](const char* l, const std::string& v, Color c = hi) {
        if (v.empty()) return;
        ui.text(Font::Body, 20, q.x, y, l, mute);
        ui.textFit(Font::Strong, 20, q.x + 170, y, q.w - 170, v, c);
        y += 32;
    };
    auto title = [&](const char* l) {
        y += 18;
        ui.text(Font::Title, 26, q.x, y, l, hi);
        y += 42;
    };
    // your fights against them: by their account and every other with the same alias, by name only where that is all there is
    int n = 0, won = 0, lost = 0, hits = 0, shots = 0, theirHits = 0;
    float theirShots = 0;
    if (!me) {
        const auto& log = sh.game->fights.log();
        const auto ids = sh.game->fights.accounts();
        const std::string who1 = known ? known->key(who.id, "") : "";
        for (size_t i = 0; i < log.size(); i++) {
            auto& f = log[i];
            const std::string o = stripColors(f.opponent);
            if (real && ids[i] ? (known ? known->key(ids[i], "") != who1 : ids[i] != who.id) : o.empty() || (o != here && o != p.name)) continue;
            n++;
            won += f.won > 0;
            lost += f.won < 0;
            hits += f.hits;
            shots += f.shots;
            theirHits += f.theirHits;
            theirShots += f.theirShots;
        }
    }
    const float fights = n ? 60 + 32.0f * float(1 + (shots > 0) + (theirShots > 20)) : 0;
    // names they were seen with here and those Steam shows to everybody, then the other accounts with the same alias
    struct Line { std::string text, note; std::function<void()> go; };
    std::vector<Line> before, others;
    if (real) {
        std::vector<std::pair<i64, std::string>> also;
        auto add = [&](const std::string& raw, i64 at) {
            const std::string t = stripColors(raw), k = lower(t);
            if (t.empty() || k == lower(here) || k == lower(stripColors(name))) return;
            for (auto& [when, o] : also) if (lower(o) == k) { when = std::max(when, at); return; }
            also.push_back({at, t});
        };
        if (const Names::Person* k = known ? known->find(who.id) : nullptr) for (auto& o : k->names) add(o.text, o.last);
        for (auto& o : p.past) add(o.name, o.at);
        std::stable_sort(also.begin(), also.end(), [](auto& a, auto& b) { return a.first > b.first; });
        for (auto& [at, t] : also) before.push_back({t, at ? dayText(at) : "", nullptr});
        if (known) for (u64 id : known->alike(who.id)) {
            const auto& o = known->find(id)->names;
            others.push_back({o.empty() ? std::to_string(id) : stripColors(o[0].text), o.empty() ? "" : dayText(o[0].last), [this, id] { sh.steamPage(id, false); }});
        }
    }
    auto tall = [](const std::vector<Line>& v, int most) { return v.empty() ? 0.0f : 60 + 30.0f * float(std::min(int(v.size()), most)); };
    const float twins = tall(others, 3);
    // a list as long as there is room for it; keep: for what comes below it and always fits
    auto list = [&](const char* l, const std::vector<Line>& v, int most, float keep, bool rest = true) {
        const int fit = std::min({int((end - keep - y - 60) / 30), most, int(v.size())});
        if (fit < 1) return;
        title(l);
        for (int i = 0; i < fit; i++) {
            const bool more = rest && i && i + 1 == fit && int(v.size()) > fit;   // rest: says how many there are besides
            const float w = more ? 0 : ui.text(Font::Body, 20, q.x + q.w, y, v[size_t(i)].note, mute, 2);
            const Rect b{q.x - 8, y - 4, q.w + 16, 30};
            const bool can = !more && v[size_t(i)].go;
            ui.textFit(Font::Body, 20, q.x, y, q.w - w - 24, more ? strf("and %d more", int(v.size()) - i) : v[size_t(i)].text, can && ui.hot(b) ? hi : dim);
            if (can && ui.clicked(b)) v[size_t(i)].go();
            y += 30;
        }
    };
    if (real) {
        if (!on || p.state == SteamProfile::Failed) {
            ui.text(Font::Body, 20, q.x, y, on ? "Steam does not answer." : "Not connected to Steam.", warn);
            y += 32;
        } else if (p.state == SteamProfile::Ready) {
            fact("Name", p.realName);
            fact("From", p.place);
            fact("Since", p.since);
            if (p.level && y + 32 + 32 * float(!p.open) + tall(before, 4) + twins + fights <= end)   // the names matter more
                fact("Steam level", std::to_string(p.level));
            if (!p.open) fact("Profile", "Private", dim);
        }
        list("Also Known As", before, 6, twins + fights);
        list("Other Accounts", others, 3, fights);
    }
    if (n) {
        title("Your Fights");
        fact("Won / lost", strf("%d / %d", won, lost), won > lost ? good : won < lost ? bad : hi);
        if (shots) fact("You", strf("%.0f%%", 100.0 * hits / shots), accent);
        if (theirShots > 20) fact("Them", strf("~%.0f%%", 100.0 * theirHits / std::max(double(theirShots), double(theirHits))));
    }
    if (p.state == SteamProfile::Ready) {
        std::vector<Line> v;
        for (auto& g : p.games) v.push_back({g.name, hours(std::max(g.total, g.recent)), nullptr});
        list("Played Lately", v, 4, 0, false);
    }
    const float by = q.y + q.h - 72;
    if (me) {
        if (ui.button({q.x, by, q.w, 72}, "Edit Profile", Ui::Primary)) { open(Settings); tab = Player; return; }
    } else if (who.client >= 0) {
        if (ui.button({q.x, by, q.w, 72}, "Follow", Ui::Primary)) { sh.live->command(strf("follow %d", who.client)); sh.resume(); return; }
    } else if (!who.server.empty())
        if (ui.button({q.x, by, q.w, 72}, "Join", Ui::Primary, true, "Enter")) { sh.connect(who.server); return; }
    float x = q.x, ly = by - 50;
    if (real) {
        if (ui.link(x, ly, "Open in Steam")) sh.steamPage(who.id, false);
        if (ui.link(x, ly, "Copy ID")) { sh.copy(std::to_string(who.id)); ui.toast("Copied"); }
        if (!me && on && !sh.people->isFriend(who.id) && ui.link(x, ly, "Add friend")) sh.steamPage(who.id, true);
        x = q.x;
        ly -= 38;
    }
    if (who.client >= 0 && ui.link(x, ly, sh.game->mutes(who.client) ? "Show chat" : "Hide chat")) sh.game->toggleMute(who.client);
}

// You and your friends; whoever is in Quake Live comes first and can be joined.
void Menu::profilePage(Rect q) {
    std::vector<SteamFriend> l;
    SteamFriend self;
    self.id = sh.steam->steamId();
    self.name = sh.steam->personaName();
    self.online = self.playing = true;
    l.push_back(self);
    if (sh.people) for (auto& f : sh.people->friends()) l.push_back(std::move(f));
    // friends on the left, whoever was picked on the right; when that is you, your fighter stands between them
    q.w = std::min(q.w, 600.0f);
    frost(q.x + q.w + 130, 150);
    const Rect p = side();
    ui.glass({p.x - 130, 0, ui.W - p.x + 130, ui.H}, {8, 10, 14, 140}, -120);
    const Rect room{q.x + q.w + 60, kTop, p.x - q.x - q.w - 110, p.h};
    if (ui.hot(room) && ui.down) spin_ += (ui.mouse.x - turnFrom_) / ui.s * 0.35f;
    turnFrom_ = ui.mouse.x;
    auto in = ui.enter(30, -24, 0);
    const float y = title(q, "Friends", "") + 10, rh = 58;
    const Rect lv{q.x, y, q.w, q.y + q.h - y};
    int sel = 0;
    for (size_t i = 0; i < l.size(); i++) if (l[i].id == friend_) sel = int(i);
    if (listKeys(sel, int(l.size()), 507, rh, lv.h)) friend_ = l[size_t(sel)].id;
    const float off = ui.scroll(lv, float(l.size()) * rh, 507);
    ui.clip(lv);
    bool joins = false;
    auto show = [&](bool on) { for (size_t i = size_t(std::max(off / rh, 0.0f)); i < l.size(); i++) {
        const Rect b{q.x, lv.y + float(i) * rh - off, q.w - 10, rh - 2};
        if (b.y > lv.y + lv.h) break;
        auto& f = l[i];
        const auto r = ui.tone(b, on);
        face({b.x + 7, b.y + 7, 40, 40}, f.id, "", false);
        std::string what = !i ? "You" : f.playing ? "In Quake Live" : f.elsewhere ? "In another game" : f.online ? "Online" : "Offline";
        if (i && !f.server.empty()) for (auto& s : list_) if (s.address == f.server) what = stripColors(s.name);
        const float w = std::min(ui.width(Font::Body, 20, what), q.w * 0.45f);
        ui.textFit(Font::Strong, kText, b.x + 62, b.y + 14, b.w - w - 100, sh.names ? sh.names->called(f.id, f.name) : f.name, f.online || r.on ? r.a : r.c);
        ui.textFit(Font::Body, 20, b.x + b.w - 18 - w, b.y + 15, q.w * 0.45f, what, r.on ? r.b : i && f.playing ? good : r.c);
        if (!on && ui.clicked(b)) {
            joins = friend_ == f.id && ui.doubleClick;
            friend_ = f.id;
        }
    } };
    show(false);
    Rect m = ui.glide(9430, {q.x, float(sel) * rh, q.w - 10, rh - 2});
    m.y += lv.y - off;
    ui.mark(m, show);
    ui.unclip();
    const auto& f = l[size_t(sel)];
    if ((joins || (ui.key == "ENTER" && !ui.editing)) && sel && !f.server.empty()) { sh.connect(f.server); return; }
    profilePane(side(), {f.id, f.name, "", -1, f.server});
}
