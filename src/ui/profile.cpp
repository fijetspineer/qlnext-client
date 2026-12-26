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

void Menu::profilePane(Rect z, const Person& who) {
    auto in = ui.enter(60, 40, 0, 320);
    const Rect q = z;
    const bool real = SteamPeople::valid(who.id), me = real && who.id == sh.steam->steamId(), on = sh.people && sh.people->running();
    const SteamProfile p = real && on ? sh.people->profile(who.id) : SteamProfile{};
    const float pic = 128, tx = q.x + pic + 20, tw = q.w - pic - 20;
    face({q.x, q.y, pic, pic}, who.id, who.model, true);
    const std::string here = stripColors(who.name), name = p.name.empty() ? here : p.name;
    ui.textFit(Font::Display, 44, tx, q.y - 8, tw, name.empty() ? "Player" : name, hi);
    float y = q.y + 46;
    if (!real) {
        ui.text(Font::Body, 20, tx, y, "Bot", mute);
        y += 28;
    } else if (p.state == SteamProfile::Ready && !p.status.empty()) {
        const bool playing = p.status.starts_with("In-Game"), online = p.status.starts_with("Online");
        ui.textFit(Font::Body, 20, tx, y, tw, playing && p.status.size() > 8 ? p.status.substr(8) : p.status, playing ? good : online ? hi : mute);
        y += 28;
    }
    if (!here.empty() && !p.name.empty() && here != p.name) {
        ui.textFit(Font::Body, 20, tx, y, tw, "Here: " + here, dim);
        y += 28;
    }
    if (p.vacBan || p.tradeBan) ui.text(Font::Strong, 20, tx, y, p.vacBan ? "VAC ban" : "Trade ban", bad);
    y = q.y + pic + 30;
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
    if (real) {
        if (!on || p.state == SteamProfile::Failed)
            ui.text(Font::Body, 20, q.x, y, on ? "Steam does not answer right now." : "Not connected to Steam.", warn);
        else if (p.state == SteamProfile::Ready) {
            fact("Name", p.realName);
            fact("From", p.place);
            fact("Since", p.since);
            if (p.level) fact("Steam level", std::to_string(p.level));
            if (p.recentHours >= 0) fact("Last two weeks", hours(p.recentHours));
            if (!p.open) fact("Profile", "Private", dim);
            if (!p.games.empty()) {
                title("Played Lately");
                for (size_t i = 0; i < std::min(p.games.size(), size_t(4)); i++) {
                    ui.textFit(Font::Body, 20, q.x, y, q.w - 100, p.games[i].name, dim);
                    ui.text(Font::Strong, 20, q.x + q.w, y, hours(std::max(p.games[i].total, p.games[i].recent)), hi, 2);
                    y += 32;
                }
            }
        }
    }
    if (!me) {   // by their account; by name only where that is all there is
        int n = 0, won = 0, lost = 0, hits = 0, shots = 0, theirHits = 0;
        float theirShots = 0;
        const auto& log = sh.game->fights.log();
        const auto ids = sh.game->fights.accounts();
        for (size_t i = 0; i < log.size(); i++) {
            auto& f = log[i];
            const std::string o = stripColors(f.opponent);
            if (real && ids[i] ? ids[i] != who.id : o.empty() || (o != here && o != p.name)) continue;
            n++;
            won += f.won > 0;
            lost += f.won < 0;
            hits += f.hits;
            shots += f.shots;
            theirHits += f.theirHits;
            theirShots += f.theirShots;
        }
        if (n) {
            title("Your Fights");
            fact("Won / lost", strf("%d / %d", won, lost), won > lost ? good : won < lost ? bad : hi);
            if (shots) fact("You", strf("%.0f%%", 100.0 * hits / shots), accent);
            if (theirShots > 20) fact("Them", strf("about %.0f%%", 100.0 * theirHits / std::max(double(theirShots), double(theirHits))));
        }
    }
    const float by = q.y + q.h - 72;
    if (me) {
        if (ui.button({q.x, by, q.w, 72}, "Name, Model and Colours", Ui::Primary)) { open(Settings); tab = Player; return; }
    } else if (who.client >= 0) {
        if (ui.button({q.x, by, q.w, 72}, "Follow", Ui::Primary)) { sh.live->command(strf("follow %d", who.client)); sh.resume(); return; }
    } else if (!who.server.empty())
        if (ui.button({q.x, by, q.w, 72}, "Join Their Server", Ui::Primary, true, "Enter")) { sh.connect(who.server); return; }
    float x = q.x, ly = by - 50;
    if (real) {
        if (ui.link(x, ly, "Open in Steam")) sh.steamPage(who.id, false);
        if (ui.link(x, ly, "Copy ID")) { sh.copy(std::to_string(who.id)); ui.toast("Steam ID copied"); }
        if (!me && on && !sh.people->isFriend(who.id) && ui.link(x, ly, "Add friend")) sh.steamPage(who.id, true);
        x = q.x;
        ly -= 38;
    }
    if (who.client >= 0 && ui.link(x, ly, sh.game->mutes(who.client) ? "Show their chat" : "Hide their chat")) sh.game->toggleMute(who.client);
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
    int playing = 0, online = 0;
    for (size_t i = 1; i < l.size(); i++) { playing += l[i].playing; online += l[i].online; }
    // friends on the left, whoever was picked on the right; when that is you, your fighter stands between them
    q.w = std::min(q.w, 600.0f);
    frost(q.x + q.w + 130, 150);
    const Rect p = side();
    ui.glass({p.x - 130, 0, ui.W - p.x + 130, ui.H}, {8, 10, 14, 140}, -120);
    const Rect room{q.x + q.w + 60, kTop, p.x - q.x - q.w - 110, p.h};
    if (ui.hot(room) && ui.down) spin_ += (ui.mouse.x - turnFrom_) / ui.s * 0.35f;
    turnFrom_ = ui.mouse.x;
    auto in = ui.enter(30, -24, 0);
    const float y = title(q, "Friends", strf("%d in Quake Live, %d of %d online", playing, online, int(l.size()) - 1)) + 10, rh = 58;
    const Rect lv{q.x, y, q.w, q.y + q.h - y};
    int sel = 0;
    for (size_t i = 0; i < l.size(); i++) if (l[i].id == friend_) sel = int(i);
    if (listKeys(sel, int(l.size()), 507, rh, lv.h)) friend_ = l[size_t(sel)].id;
    const float off = ui.scroll(lv, float(l.size()) * rh, 507);
    ui.clip(lv);
    auto show = [&](bool on) { for (size_t i = size_t(std::max(off / rh, 0.0f)); i < l.size(); i++) {
        const Rect b{q.x, lv.y + float(i) * rh - off, q.w - 10, rh - 2};
        if (b.y > lv.y + lv.h) break;
        auto& f = l[i];
        const auto r = ui.tone(b, on);
        face({b.x + 7, b.y + 7, 40, 40}, f.id, "", false);
        std::string what = !i ? "You" : f.playing ? "In Quake Live" : f.elsewhere ? "In another game" : f.online ? "Online" : "Offline";
        if (i && !f.server.empty()) for (auto& s : list_) if (s.address == f.server) what = stripColors(s.name);
        const float w = std::min(ui.width(Font::Body, 20, what), q.w * 0.45f);
        ui.textFit(Font::Strong, kText, b.x + 62, b.y + 14, b.w - w - 100, f.name, f.online || r.on ? r.a : r.c);
        ui.textFit(Font::Body, 20, b.x + b.w - 18 - w, b.y + 15, q.w * 0.45f, what, r.on ? r.b : i && f.playing ? good : r.c);
        if (!on && ui.clicked(b)) friend_ = f.id;
    } };
    show(false);
    Rect m = ui.glide(9430, {q.x, float(sel) * rh, q.w - 10, rh - 2});
    m.y += lv.y - off;
    ui.mark(m, show);
    ui.unclip();
    const auto& f = l[size_t(sel)];
    if (ui.key == "ENTER" && !ui.editing && sel && !f.server.empty()) { sh.connect(f.server); return; }
    profilePane(side(), {f.id, f.name, "", -1, f.server});
}
