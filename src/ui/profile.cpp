// People: the Steam profile of somebody in your match, your friends, and you.
#include "ui/menu.h"
using namespace theme;

static std::string hours(float h) { return h < 0.05f ? "none" : h < 10 ? strf("%.1f h", double(h)) : strf("%.0f h", double(h)); }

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

void Menu::profilePane(Rect q, const Person& who) {
    const bool real = SteamPeople::valid(who.id), me = real && who.id == sh.steam->steamId(), on = sh.people && sh.people->running();
    const SteamProfile p = real && on ? sh.people->profile(who.id) : SteamProfile{};
    const float pic = 136, tx = q.x + pic + 20, tw = q.w - pic - 20;
    face({q.x, q.y, pic, pic}, who.id, who.model, true);
    const std::string here = stripColors(who.name), name = p.name.empty() ? here : p.name;
    ui.textFit(Font::Title, 28, tx, q.y - 4, tw, name.empty() ? "Player" : name, hi);
    float y = q.y + 34;
    if (!real) {
        ui.text(Font::Body, 18, tx, y, "A bot", mute);
        y += 26;
    } else if (p.state == SteamProfile::Ready && !p.status.empty()) {
        const bool playing = p.status.starts_with("In-Game"), online = p.status.starts_with("Online");
        ui.textFit(Font::Body, 18, tx, y, tw, playing && p.status.size() > 8 ? p.status.substr(8) : p.status,
            playing ? good : online ? blue : mute);
        y += 26;
    }
    if (!here.empty() && !p.name.empty() && here != p.name) {
        const float w = ui.text(Font::Body, 18, tx, y, "Here as ", mute);
        ui.textFit(Font::Body, 18, tx + w, y, tw - w, here, dim);
        y += 26;
    }
    if (p.vacBan || p.tradeBan) ui.text(Font::Strong, 18, tx, y, p.vacBan ? "Has a VAC ban" : "Banned from trading", bad);
    y = q.y + pic + 22;
    auto fact = [&](const char* l, const std::string& v, Color c = hi) {
        if (v.empty()) return;
        ui.text(Font::Body, 18, q.x, y, l, mute);
        ui.textFit(Font::Strong, 18, q.x + 156, y, q.w - 156, v, c);
        y += 27;
    };
    auto title = [&](const char* l) {
        y += 12;
        ui.text(Font::Title, 20, q.x, y, l, hi);
        y += 32;
        ui.rule(q.x, y - 4, q.w);
        y += 5;
    };
    if (real) {
        if (!on || p.state == SteamProfile::Failed)
            fact("Steam profile", on ? "Steam does not answer right now" : "Not connected to Steam", warn);
        else if (p.state == SteamProfile::Loading)
            fact("Steam profile", "Loading...", dim);
        else {
            fact("Name", p.realName);
            fact("From", p.place);
            fact("On Steam since", p.since);
            if (p.level) fact("Steam level", std::to_string(p.level));
            if (p.recentHours >= 0) fact("Last two weeks", hours(p.recentHours));
            if (!p.open) fact("Steam profile", "Private", dim);
            if (!p.games.empty()) {
                title("Played Lately");
                for (size_t i = 0; i < std::min(p.games.size(), size_t(4)); i++) {
                    ui.textFit(Font::Body, 18, q.x, y, q.w - 100, p.games[i].name, dim);
                    ui.text(Font::Number, 18, q.x + q.w, y, hours(std::max(p.games[i].total, p.games[i].recent)), hi, 2);
                    y += 27;
                }
            }
        }
    }
    if (!me) {   // your own statistics know people by their name
        int n = 0, won = 0, lost = 0, hits = 0, shots = 0, theirHits = 0;
        float theirShots = 0;
        for (auto& f : sh.game->fights.log()) {
            const std::string o = stripColors(f.opponent);
            if (o.empty() || (o != here && o != p.name)) continue;
            n++;
            won += f.won > 0;
            lost += f.won < 0;
            hits += f.hits;
            shots += f.shots;
            theirHits += f.theirHits;
            theirShots += f.theirShots;
        }
        if (n) {
            title("Your LG Fights");
            fact("Won and lost", strf("%d : %d", won, lost), won > lost ? good : won < lost ? bad : hi);
            if (shots) fact("Your accuracy", strf("%.0f%%", 100.0 * hits / shots), accent);
            if (theirShots > 20) fact("Their accuracy", strf("about %.0f%%", 100.0 * theirHits / std::max(double(theirShots), double(theirHits))));
        }
    }
    float by = q.y + q.h - 78;
    if (me) {
        if (ui.button({q.x, by, q.w, 46}, "Name, Model and Colours", Ui::Primary)) { open(Settings); tab = Player; return; }
    } else if (who.client >= 0) {
        if (ui.button({q.x, by, q.w, 46}, "Follow", Ui::Primary)) { sh.live->command(strf("follow %d", who.client)); sh.resume(); return; }
    } else if (!who.server.empty()) {
        if (ui.button({q.x, by, q.w, 46}, "Join Their Server", Ui::Primary)) { sh.connect(who.server); return; }
    } else
        by += 54;
    if (real) {
        float x = q.x;
        if (ui.link(x, q.y + q.h - 24, "Open in Steam")) sh.steamPage(who.id, false);
        if (!me && on && !sh.people->isFriend(who.id) && ui.link(x, q.y + q.h - 24, "Add friend")) sh.steamPage(who.id, true);
        if (ui.link(x, q.y + q.h - 24, "Copy Steam ID")) { sh.copy(std::to_string(who.id)); ui.toast("Steam ID copied"); }
    }
}

// You and your friends; whoever is in Quake Live comes first and can be joined.
void Menu::profilePage(Rect q) {
    const float pw = 460, lw = q.w - pw - 60;
    std::vector<SteamFriend> l;
    SteamFriend self;
    self.id = sh.steam->steamId();
    self.name = sh.steam->personaName();
    self.online = self.playing = true;
    l.push_back(self);
    if (sh.people) for (auto& f : sh.people->friends()) l.push_back(std::move(f));
    int playing = 0, online = 0;
    for (size_t i = 1; i < l.size(); i++) { playing += l[i].playing; online += l[i].online; }
    ui.text(Font::Title, 26, q.x, q.y - 2, "You and Your Friends", hi);
    ui.text(Font::Body, 17, q.x + lw - 10, q.y + 6, strf("%d in Quake Live, %d of %d online", playing, online, int(l.size()) - 1), mute, 2);
    ui.rule(q.x, q.y + 40, lw);
    const Rect lv{q.x, q.y + 42, lw, q.h - 42};
    const float rh = 44;
    int sel = 0;
    for (size_t i = 0; i < l.size(); i++) if (l[i].id == friend_) sel = int(i);
    if (listKeys(sel, int(l.size()), 507, rh, lv.h)) friend_ = l[size_t(sel)].id;
    const float off = ui.scroll(lv, float(l.size()) * rh, 507);
    ui.clip(lv);
    for (size_t i = size_t(std::max(off / rh, 0.0f)); i < l.size(); i++) {
        const Rect b{q.x, lv.y + float(i) * rh - off, lw - 10, rh};
        if (b.y > lv.y + lv.h) break;
        auto& f = l[i];
        const bool on = int(i) == sel;
        ui.row(b, on, ui.hot(b));
        face({b.x + 6, b.y + 5, 34, 34}, f.id, "", false);
        ui.textFit(Font::Strong, 19, b.x + 54, b.y + 11, lw - 380, f.name, on ? hi : f.online ? hi : mute);
        std::string what = !i ? "You" : f.playing ? "In Quake Live" : f.elsewhere ? "In another game" : f.online ? "Online" : "Offline";
        if (i && !f.server.empty())
            for (auto& s : list_) if (s.address == f.server) what = "On " + stripColors(s.name);
        const float w = std::min(ui.width(Font::Body, 18, what), 300.0f);
        ui.textFit(Font::Body, 18, b.x + b.w - 14 - w, b.y + 11, 300, what, on ? hi : i && f.playing ? good : f.online ? dim : mute);
        if (ui.clicked(b)) friend_ = f.id;
    }
    ui.unclip();
    const auto& f = l[size_t(sel)];
    if (ui.key == "ENTER" && !ui.editing && sel && !f.server.empty()) { sh.connect(f.server); return; }
    profilePane({q.x + q.w - pw, q.y, pw, q.h}, {f.id, f.name, "", -1, f.server});
    hints({{"\u2191 \u2193", "person"}, {"Enter", "join their server"}});
}
