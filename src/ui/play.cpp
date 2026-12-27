// Places to go: servers, a game against bots, recorded matches. And during a match: who is here, and votes.
#include "ui/menu.h"
#include <chrono>
#include <filesystem>
namespace stdfs = std::filesystem;
using namespace theme;

static std::string ago(i64 t) {
    const i64 d = i64(::time(nullptr)) - t;
    auto some = [](i64 n, const char* what) { return strf("%d %s%s ago", int(n), what, n == 1 ? "" : "s"); };
    return d < 90 ? "just now" : d < 5400 ? some(d / 60, "minute") : d < 86400 ? some(d / 3600, "hour") : d < 172800 ? "yesterday" : some(d / 86400, "day");
}

static Color pingColor(int p, Color normal) { return p < 120 ? normal : warn; }   // only trouble gets a colour

// ---- servers -----------------------------------------------------------------------------------------------------
void Menu::favourite(const std::string& a) {
    if (!favs_.erase(a)) favs_.insert(a);
    std::string l;
    for (auto& f : favs_) l += f + " ";
    sh.con->set("ui_favorites", l);
}

void Menu::keepPlace() {
    sh.con->set("ui_servers", strf("%d %d %d", filter_, sort_, int(sortDown_)));
    sh.con->set("ui_practice", strf("%s %d %d %d", practiceMap_.c_str(), practiceBots_, practiceSkill_, int(lgOnly_)));
}

void Menu::readServers() {   // sorted into groups a few times a second, not every frame
    if (!scanned_) { scanned_ = true; sh.exec("findservers"); }
    if (nowNs() - listAt_ < 250000000LL) return;
    listAt_ = nowNs();
    list_ = sh.browser->list();
    group_.clear();
    std::fill(std::begin(counts_), std::end(counts_), 0);
    for (auto& s : list_) {
        const std::string g = lower(s.game);
        const bool lg = isLgServer(s);
        group_.push_back(u8(lg | (g == "duel") << 1 | (g == "clan arena") << 2 | (g == "free for all" && !lg) << 3
            | (g == "capture the flag" || g == "team deathmatch" || g == "freeze tag") << 4 | (favs_.count(s.address) > 0) << 5 | 64));
        for (int i = 0; i < 7; i++) counts_[i] += group_.back() >> i & 1;
    }
}

std::vector<std::string> Menu::groups() { return {"Lightning", "Duel", "Clan Arena", "Free for All", "Team Games", "Favourites", "All"}; }

void Menu::playPage() {
    if (const int to = head("Servers", groups(), search_.empty() ? filter_ : -1); to >= 0) { filter_ = to; selected_.clear(); search_.clear(); keepPlace(); }
    std::vector<const ServerInfo*> v;
    int empty = 0;   // nobody on them: out of the way until you ask
    const std::string f = lower(search_);
    std::string last;   // where you were last
    { Lexer lx(var("ui_recent")); lx.next(last); }
    for (size_t k = 0; k < list_.size() && k < group_.size(); k++) {
        auto& s = list_[k];
        const bool in = filter_ == 5 ? favs_.count(s.address) > 0 : (group_[k] >> filter_ & 1) != 0;
        if (!in && f.empty()) continue;   // searching looks through all of them
        if (!f.empty() && lower(stripColors(s.name) + " " + s.map + " " + s.tags + " " + s.address).find(f) == std::string::npos) continue;
        if (!showEmpty_ && !s.humans() && f.empty() && filter_ != 5) { empty++; continue; }
        v.push_back(&s);
    }
    // Unsorted means by how good it is to join now: people first, then low delay.
    std::sort(v.begin(), v.end(), [&](auto x, auto y) {
        const int p = x->humans(), r = y->humans();
        const bool d = sortDown_;
        switch (sort_) {
        case 1:
            if (x->ping != y->ping) return (x->ping < y->ping) != d;
            break;
        case 2:
            if (const int c = lower(stripColors(x->name)).compare(lower(stripColors(y->name)))) return (c < 0) != d;
            break;
        case 3:
            if (const int c = x->map.compare(y->map)) return (c < 0) != d;
            break;
        case 4:
            if (p != r) return (p > r) != d;
            break;
        default:
            if ((p > 0) != (r > 0)) return p > 0;
            if (p && (x->address == last) != (y->address == last)) return x->address == last;
            if (x->ping / 40 != y->ping / 40) return x->ping / 40 < y->ping / 40;
            if (p != r) return p > r;
        }
        return x->address < y->address;
    });
    const Rect side = aside();
    Rect q = body(std::min(side.x - 70 - edge(), 1100.0f));
    {
        auto in = ui.enter(40, 40, 0);
        if (ui.field({side.x, 58, side.w, 52}, search_, "Search or address") && !search_.empty()) {
            const std::string t = search_;
            if (std::string at, pw; v.empty() && serverLink(t, at, pw)) { search_.clear(); sh.connect(t); return; }
            if (!v.empty()) { sh.connect(v[0]->address); return; }
        }
    }
    auto in = ui.enter(40, -30, 0);
    const bool mode = !f.empty() || filter_ > 3;   // elsewhere they are all the same
    const float cn = q.x, cl = q.x + q.w - 24, cp = cl - 84, cm = q.x + q.w * (mode ? 0.46f : 0.56f), cg = q.x + q.w * 0.65f;
    auto col = [&](int id, float x, const char* l, int align) {
        const bool on = id && sort_ == id;
        const std::string t = std::string(l) + (on ? sortDown_ ? " \u25BC" : " \u25B2" : "");
        const float w = ui.width(Font::Body, kNote, t);
        const Rect h{align ? x - w - 6 : x - 6, q.y - 6, w + 12, 32};
        ui.text(Font::Body, kNote, x, q.y, t, on || (id && ui.hot(h)) ? hi : mute, align);
        if (id && ui.clicked(h)) {   // up, down, back to the usual order
            if (sort_ != id) { sort_ = id; sortDown_ = false; }
            else if (!sortDown_) sortDown_ = true;
            else sort_ = 0;
            keepPlace();
        }
    };
    col(2, cn, "Server", 0);
    col(3, cm, "Map", 0);
    if (mode) col(0, cg, "Mode", 0);
    col(4, cp, "Players", 2);
    col(1, cl, "Ping", 2);
    const Rect lv{0, q.y + 34, q.x + q.w, q.h - 34};
    const float rh = 48;
    // the first one with room is where Enter goes
    if (selected_.empty())
        for (auto s : v)
            if (s->humans() && s->humans() < s->maxPlayers && !s->password) { selected_ = s->address; break; }
    int si = -1;
    for (size_t i = 0; i < v.size(); i++) if (v[i]->address == selected_) si = int(i);
    if (int k = si; listKeys(k, int(v.size()), 501, rh, lv.h)) { si = k; selected_ = v[size_t(k)]->address; }
    const float off = ui.scroll({q.x, lv.y, q.w + 12, lv.h}, float(v.size()) * rh, 501);
    ui.clip({0, lv.y, lv.w + 40, lv.h});
    if (si >= 0) ui.bar(9400, {0, float(si) * rh, q.x + q.w + 10, rh}, lv.y - off);
    bool joins = false;
    for (size_t i = size_t(std::max(off / rh, 0.0f)); i < v.size(); i++) {
        const float ry = lv.y + float(i) * rh - off;
        if (ry > lv.y + lv.h) break;
        auto& s = *v[i];
        const Rect b{0, ry, q.x + q.w + 10, rh};
        const bool nobody = s.humans() == 0, full = s.humans() >= s.maxPlayers, on = int(i) == si;
        const auto l = ui.tone(b, on);
        const Color c1 = nobody && !on ? l.c : l.a, c2 = nobody && !on ? l.c : l.b;
        float right = cm - 16;
        if (s.password || favs_.count(s.address)) { right -= 20; ui.icon(s.password ? "\uE72E" : "\uE735", 15, right + 8, ry + rh / 2, l.c); }
        ui.textFit(Font::Strong, kText, cn, ry + 10, right - cn - 8, stripColors(s.name), c1);
        ui.textFit(Font::Body, kText, cm, ry + 10, (mode ? cg : cp - 70) - cm - 16, s.map, c2);
        if (mode) ui.textFit(Font::Body, kText, cg, ry + 10, cp - cg - 80, isLgServer(s) ? "Lightning" : s.game, c2);
        const float w = ui.text(Font::Body, kText, cp, ry + 10, strf(" / %d", s.maxPlayers), l.c, 2);
        ui.text(Font::Strong, kText, cp - w, ry + 10, std::to_string(s.humans()), on ? l.a : full ? warn : c1, 2);
        ui.text(Font::Strong, kText, cl, ry + 10, std::to_string(s.ping), on ? l.a : pingColor(s.ping, c2), 2);
        if (ui.clicked(b)) {
            joins = lastClick_ == s.address && ui.doubleClick;
            selected_ = lastClick_ = s.address;
        }
    }
    ui.unclip();
    if (joins) { sh.connect(selected_); return; }
    if (v.empty())
        ui.text(Font::Body, kText, cn, lv.y + 14, sh.browser->busy() ? "Looking for servers" : !f.empty() ? "Nothing found." : filter_ == 5
            ? "Press F on a server to keep it here." : empty ? "Only empty servers." : "No servers.", dim);
    const ServerInfo* sel = si >= 0 && si < int(v.size()) ? v[size_t(si)] : nullptr;
    if (sel && asked_ != sel->address) { asked_ = sel->address; sh.browser->askPlayers(asked_); }
    if (sel) picture_ = sel->map;
    keys({{"Esc", "Back"}, {"F", !sel ? "" : favs_.count(sel->address) ? "Remove favourite" : "Favourite", sel != nullptr}, {"C", "Copy address", sel != nullptr},
        {"H", showEmpty_ ? "Hide empty" : "Show empty", f.empty() && filter_ != 5 && (empty || showEmpty_)}, {"R", sh.browser->busy() ? "Searching" : "Refresh"}});
    if (!ui.editing && !ask_.go && page == Play) {
        if (ui.key == "ENTER" && sel) { sh.connect(sel->address); return; }
        if (ui.key == "F" && sel) favourite(sel->address);
        if (ui.key == "C" && sel) { sh.copy(sel->address); ui.toast("Copied"); }
        if (ui.key == "H") showEmpty_ = !showEmpty_;
        if (ui.key == "R" && !sh.browser->busy()) { asked_.clear(); sh.exec("findservers"); }
        if (ui.key == "/") ui.editing = &search_;
        if (ui.key == "W" && sel) sh.waitFor(sh.waiting == sel->address ? "" : sel->address);
        if (ui.key == "LEFTARROW" || ui.key == "RIGHTARROW" || ui.key == "Q" || ui.key == "E") {
            filter_ = (filter_ + (ui.key == "LEFTARROW" || ui.key == "Q" ? 6 : 1)) % 7;
            selected_.clear();
            keepPlace();
        }
    }
    serverDetails(side, sel);
}

// The one you picked. Its arena is behind the gate; its name, who is there and one large button stand on the floor in front.
void Menu::serverDetails(Rect q, const ServerInfo* s) {
    if (!s || page != Play) return;
    pool(q.x, ui.H * 0.58f);
    auto in = ui.enter(110, 50, 0, 280);
    const float x = q.x, w = q.w, bh = 84, by = ui.H - 52 - bh;
    const auto pl = sh.browser->players(s->address);
    const bool full = s->humans() >= s->maxPlayers, waits = sh.waiting == s->address;
    if (full || waits) {
        if (primary({x, by, w, bh}, waits ? "Stop waiting" : "Join when free", "W")) sh.waitFor(waits ? "" : s->address);
    } else if (primary({x, by, w, bh}, "Join", "Enter")) {
        if (s->password) {
            password_.clear();
            const std::string to = s->address;
            ask_ = {"Password", "", "Join", [this, to] { sh.con->set("password", password_); sh.connect(to); }, &password_};
            ui.editing = &password_;
            ui.pressed = false;
        } else
            sh.connect(s->address);
        return;
    }
    // who is there, in two columns, up to ten
    const size_t show = std::min(pl.size(), size_t(10)), rows = (show + 1) / 2;
    float y = by - 26 - float(rows) * 32;
    const float top = y, cw = (w - 36) / 2;
    for (size_t i = 0; i < show; i++) {
        const float px = x + float(i % 2) * (cw + 36), py = top + float(i / 2) * 32;
        if (i + 1 == show && pl.size() > show) { ui.text(Font::Body, 20, px, py, strf("and %d more", int(pl.size() - show + 1)), dim); break; }
        ui.textFit(Font::Body, 20, px, py, cw - 52, pl[i].name.empty() ? "connecting" : pl[i].name, pl[i].name.empty() ? mute : hi);
        ui.text(Font::Strong, 20, px + cw, py, std::to_string(pl[i].score), dim, 2);
    }
    const std::string name = stripColors(s->name);
    const bool two = ui.width(Font::Strong, 40, name) > w;
    nameOf({x, y - 22 - (two ? 90.0f : 45.0f), w, 0}, name, 40);
}

// ---- against bots --------------------------------------------------------------------------------------------------
void Menu::practicePage() {   // a private game on this PC
    static std::vector<std::string> maps;
    static const std::map<std::string, std::string> called = {{"furiousheights", "Furious Heights"}};
    if (maps.empty())
        for (std::string m : {"thunderstruck", "campgrounds", "aerowalk", "bloodrun", "toxicity", "furiousheights"})
            if (sh.fs->exists("maps/" + m + ".bsp")) maps.push_back(m);
    if (std::find(maps.begin(), maps.end(), practiceMap_) == maps.end() && !maps.empty()) practiceMap_ = maps[0];
    picture_ = practiceMap_;
    head("Practice", {}, -1);
    int mi = 0;
    for (size_t i = 0; i < maps.size(); i++) if (maps[i] == practiceMap_) mi = int(i);
    if (!ui.editing && !ask_.go && !maps.empty()) {
        const int to = mi + (ui.key == "DOWNARROW") - (ui.key == "UPARROW");
        if (to >= 0 && to < int(maps.size()) && to != mi) { mi = to; practiceMap_ = maps[size_t(to)]; keepPlace(); }
    }
    const float x = edge(), rh = 66, y0 = 168;
    if (!maps.empty()) {   // the arena you point at is behind the gate
        Rect m = ui.glide(9500, {0, y0 + float(mi) * rh, x + ui.width(Font::Display, 44, called.count(practiceMap_) ? called.at(practiceMap_) : practiceMap_) + 48, rh - 6});
        m.w *= ease((ui.age - 40) / 260);
        ui.slab(m, red);
    }
    for (size_t i = 0; i < maps.size(); i++) {
        auto in = ui.enter(30 + 20 * float(i), -50, 0);
        const Rect b{0, y0 + float(i) * rh, ui.W * 0.42f, rh - 6};
        const float k = ui.anim(9510 + int(i), int(i) == mi ? 1.0f : ui.hot(b) ? 0.6f : 0.0f, 30);
        ui.wordIn(Font::Display, 44, x + 6 * k, b.y + b.h / 2, called.count(maps[i]) ? called.at(maps[i]) : maps[i], mix(a(hi, 180), hi, k));
        if (ui.clicked(b)) { practiceMap_ = maps[i]; keepPlace(); }
    }
    {
        auto in = ui.enter(120, -30, 0);
        float y = y0 + float(maps.size()) * rh + 62;
        auto row = [&](const char* l, const std::vector<std::string>& o, int now) {
            ui.text(Font::Body, kText, x, y - 13, l, dim);
            const int c = ui.words(x + 150, y, o, now);
            y += 54;
            return c;
        };
        if (const int c = row("Bots", {"1", "2", "3", "4", "5", "6", "7"}, practiceBots_ - 1); c >= 0) { practiceBots_ = c + 1; keepPlace(); }
        if (const int c = row("Skill", {"Easy", "Medium", "Hard", "Expert", "Brutal"}, practiceSkill_); c >= 0) { practiceSkill_ = c; keepPlace(); }
        if (const int c = row("Weapons", {"Lightning only", "All"}, lgOnly_ ? 0 : 1); c >= 0) { lgOnly_ = !c; keepPlace(); }
    }
    keys({{"Esc", "Back"}});
    if (page != Practice) return;
    auto in = ui.enter(110, 50, 0, 280);
    const Rect p = aside();
    if (primary({p.x, ui.H - 52 - 84, p.w, 84}, "Start", "Enter", !maps.empty()) || (ui.key == "ENTER" && !maps.empty() && !ask_.go)) {
        open(Home);
        sh.practice(practiceMap_, practiceBots_, practiceSkill_ + 1, lgOnly_);
    }
}

// ---- during a match ------------------------------------------------------------------------------------------------
void Menu::peoplePage() {   // everybody here, by team; a double click follows them
    auto say = [&](const std::string& c) { sh.live->command(c); sh.resume(); };
    head("Players", {}, -1);
    auto pl = sh.game->roster();
    if (std::none_of(pl.begin(), pl.end(), [&](auto& s) { return s.client == person_; }))
        for (auto& s : pl) if (person_ < 0 || !s.self) { person_ = s.client; if (!s.self) break; }
    const Rect side = aside(), q{edge(), 160, std::min(side.x - 90 - edge(), 900.0f), ui.H - 160 - kFoot};
    auto in = ui.enter(40, -30, 0);
    const float cp = q.x + q.w - 24, cs = cp - 96;
    ui.text(Font::Body, kNote, cs, q.y, "Score", mute, 2);
    ui.text(Font::Body, kNote, cp, q.y, "Ping", mute, 2);
    const Rect lv{0, q.y + 34, q.x + q.w, q.h - 34};
    const float rh = 54;
    int si = 0;
    for (size_t i = 0; i < pl.size(); i++) if (pl[i].client == person_) si = int(i);
    if (listKeys(si, int(pl.size()), 502, rh, lv.h) && si < int(pl.size())) person_ = pl[size_t(si)].client;
    const float off = ui.scroll({q.x, lv.y, q.w + 12, lv.h}, float(pl.size()) * rh, 502);
    ui.clip({0, lv.y, lv.w + 40, lv.h});
    if (!pl.empty()) ui.bar(9405, {0, float(si) * rh, q.x + q.w + 10, rh}, lv.y - off);
    float ry = lv.y - off;
    for (size_t i = 0; i < pl.size(); i++, ry += rh) {
        auto& s = pl[i];
        const Rect b{0, ry, q.x + q.w + 10, rh};
        const auto l = ui.tone(b, int(i) == si);
        const Color team = s.team == TEAM_RED ? Color{255, 120, 104, 255} : s.team == TEAM_BLUE ? blue : hi;
        face({q.x, ry + 7, 40, 40}, s.steam, s.model, false);
        ui.textFit(Font::Strong, kText, q.x + 56, ry + 13, cs - q.x - 170, l.on ? stripColors(s.name) : s.name, l.on ? hi : s.team == TEAM_SPEC ? mute : team);
        ui.text(Font::Strong, kText, cs, ry + 13, s.team == TEAM_SPEC ? "watching" : std::to_string(s.score), s.team == TEAM_SPEC ? l.c : l.a, 2);
        if (s.ping >= 0) ui.text(Font::Strong, kText, cp, ry + 13, std::to_string(s.ping), l.on ? hi : pingColor(s.ping, dim), 2);
        if (ui.clicked(b)) {
            if (l.on && ui.doubleClick && !s.self) { ui.unclip(); say(strf("follow %d", s.client)); return; }
            person_ = s.client;
        }
    }
    ui.unclip();
    keys({{"Esc", "Back"}});
    if (page != People) return;
    for (auto& s : pl)
        if (s.client == person_) { profilePane({side.x, 160, side.w, side.h + kHead - 160}, {s.steam, s.real, s.model, s.self ? -1 : s.client, ""}); break; }
}

void Menu::votePage() {   // the one that is on, what most votes are about, and every map
    head("Vote", {}, -1);
    auto say = [&](const std::string& c) { voteMap_.clear(); sh.live->command(c); sh.resume(); };
    const auto& gs = sh.game->gamestate();
    const float x = edge(), w = 460;
    float y = 172;
    auto in = ui.enter(40, -30, 0);
    if (!gs.cs[CS_VOTE_STRING].empty() && atoi(gs.cs[CS_VOTE_TIME].c_str()) > 0) {
        y = nameOf({x, y, ui.W * 0.6f, 0}, gs.cs[CS_VOTE_STRING], 34) + 16;
        if (ui.button({x, y, 220, 64}, "Yes " + gs.cs[CS_VOTE_YES], Ui::Primary)) { say("vote yes"); return; }
        if (ui.button({x + 240, y, 220, 64}, "No " + gs.cs[CS_VOTE_NO])) { say("vote no"); return; }
        y += 108;
    }
    static const std::pair<const char*, const char*> all[] = {{"Next map", "callvote nextmap"}, {"Restart map", "callvote map_restart"}, {"Shuffle teams", "callvote shuffle"}};
    for (auto& [l, c] : all) {
        if (ui.button({x, y, w, 60}, l)) { say(c); return; }
        y += 72;
    }
    if (maps_.empty()) {
        for (auto& f : sh.fs->list("maps/", ".bsp")) maps_.push_back(f.substr(5, f.size() - 9));
        std::sort(maps_.begin(), maps_.end());
    }
    const float mx = x + w + 110, mw = std::min(ui.W - mx - edge(), 560.0f);
    const bool enter = ui.field({mx, 172, mw, 54}, voteMap_, "Change map");
    std::vector<const std::string*> v;
    for (auto& m : maps_) if (m.find(lower(voteMap_)) != m.npos) v.push_back(&m);
    const Rect lv{mx, 240, mw, ui.H - 240 - kFoot};
    const float rh = 44, off = ui.scroll(lv, float(v.size()) * rh, 508);
    ui.clip(lv);
    std::string pickMap = enter ? v.empty() ? voteMap_ : *v[0] : "";
    for (size_t i = size_t(std::max(off / rh, 0.0f)); i < v.size(); i++) {
        const Rect b{mx, lv.y + float(i) * rh - off, mw - 14, rh};
        if (b.y > lv.y + lv.h) break;
        const auto l = ui.row(b, ui.hot(b));
        ui.textFit(Font::Strong, kText, mx + 14, b.y + 9, mw - 40, *v[i], l.b);
        if (ui.clicked(b)) pickMap = *v[i];
    }
    ui.unclip();
    if (!pickMap.empty()) { say("callvote map " + pickMap); return; }
    keys({{"Esc", "Back"}});
}

// ---- demos -------------------------------------------------------------------------------------------------------
void Menu::demosPage() {
    if (nowNs() - demosAt_ > 5000000000LL) {
        demosAt_ = nowNs();
        demos_.clear();
        std::error_code ec;
        auto add = [&](const stdfs::path& p) {
            for (auto& e : stdfs::directory_iterator(p, ec)) {
                if (e.path().extension() != ".dm_91") continue;
                DemoFile d;
                d.path = e.path().string();
                d.name = e.path().stem().string();
                d.time = std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::file_clock::to_sys(e.last_write_time(ec)).time_since_epoch()).count();
                d.mb = double(e.file_size(ec)) / 1048576;
                const std::string low = lower(d.name);   // names look like CA-campgrounds-2026_12_16
                std::string after;
                for (size_t p0 = 0; p0 < low.size();) {
                    size_t e0 = low.find('-', p0);
                    if (e0 == low.npos) e0 = low.size();
                    const std::string t = low.substr(p0, e0 - p0);
                    if (t.size() > 1 && t.size() >= d.map.size() && sh.fs->exists("maps/" + t + ".bsp")) d.map = t;
                    if (!d.mode.empty() && after.empty()) after = t;
                    for (auto k : {"ffa", "duel", "ca", "tdm", "ctf", "ad", "dom", "ft", "har", "race", "rr",
                        "oneflag"})
                        if (d.mode.empty() && t == k) d.mode = Console::upper(t);
                    p0 = e0 + 1;
                }
                d.installed = !d.map.empty();
                if (!d.installed) d.map = after.empty() ? d.name : after;
                demos_.push_back(std::move(d));
            }
        };
        add(sh.home + "/demos");
        for (auto& e : stdfs::directory_iterator(sh.ql, ec)) if (e.is_directory(ec)) add(e.path() / "baseq3" / "demos");
        std::sort(demos_.begin(), demos_.end(), [](auto& x, auto& y) { return x.time > y.time; });
    }
    head("Demos", {}, -1);
    const bool rec = var("cl_autoRecordDemo") == "1";
    const Rect p = aside(), q{edge(), 168, std::min(p.x - 70 - edge(), 1100.0f), ui.H - 168 - kFoot};
    {
        auto in = ui.enter(40, 40, 0);
        const float w = ui.wordsWidth({"Off", "On"});
        ui.text(Font::Body, kText, p.x + p.w - w - 30, 72, "Record every match", dim, 2);
        if (const int c = ui.words(p.x + p.w, 85, {"Off", "On"}, rec, false, 2); c >= 0) set("cl_autoRecordDemo", std::to_string(c));
    }
    if (demos_.empty()) {
        ui.text(Font::Body, kText, q.x, q.y, "No demos yet.", dim);
        keys({{"Esc", "Back"}});
        return;
    }
    auto in = ui.enter(40, -30, 0);
    const float cm = q.x, cs = q.x + q.w - 24, ct = q.x + q.w * 0.42f, cw = q.x + q.w * 0.58f;
    ui.text(Font::Body, kNote, cm, q.y, "Map", mute);
    ui.text(Font::Body, kNote, ct, q.y, "Mode", mute);
    ui.text(Font::Body, kNote, cw, q.y, "Played", mute);
    ui.text(Font::Body, kNote, cs, q.y, "Size", mute, 2);
    const Rect lv{0, q.y + 34, q.x + q.w, q.h - 34};
    const float rh = 48;
    int si = 0;
    for (size_t i = 0; i < demos_.size(); i++) if (demos_[i].path == demoSel_) si = int(i);
    if (listKeys(si, int(demos_.size()), 504, rh, lv.h) || demoSel_.empty()) demoSel_ = demos_[size_t(si)].path;
    const float off = ui.scroll({q.x, lv.y, q.w + 12, lv.h}, float(demos_.size()) * rh, 504);
    ui.clip({0, lv.y, lv.w + 40, lv.h});
    ui.bar(9410, {0, float(si) * rh, q.x + q.w + 10, rh}, lv.y - off);
    bool plays = false;
    for (size_t i = size_t(std::max(off / rh, 0.0f)); i < demos_.size(); i++) {
        const float ry = lv.y + float(i) * rh - off;
        if (ry > lv.y + lv.h) break;
        auto& d = demos_[i];
        const Rect b{0, ry, q.x + q.w + 10, rh};
        const auto l = ui.tone(b, int(i) == si);
        ui.textFit(Font::Strong, kText, cm, ry + 10, ct - cm - 16, d.map, l.a);
        ui.text(Font::Body, kText, ct, ry + 10, d.mode, l.b);
        ui.text(Font::Body, kText, cw, ry + 10, ago(d.time), l.b);
        ui.text(Font::Body, kText, cs, ry + 10, d.mb < 1 ? strf("%.0f KB", d.mb * 1024) : strf("%.1f MB", d.mb), l.b, 2);
        if (ui.clicked(b)) {
            plays = demoSel_ == d.path && ui.doubleClick;
            demoSel_ = d.path;
        }
    }
    ui.unclip();
    if (plays) { sh.playDemo(demoSel_); return; }
    const DemoFile d = demos_[size_t(si)];
    if (d.installed) picture_ = d.map;
    keys({{"Esc", "Back"}, {"O", "Open folder"}});
    if (page != Demos) return;
    if (ui.key == "O" && !ui.editing) sh.openFolder(stdfs::path(d.path).parent_path().string());
    pool(p.x, ui.H * 0.6f);
    auto in2 = ui.enter(110, 50, 0, 280);
    const float by = ui.H - 52 - 84;
    if (primary({p.x, by, p.w, 84}, "Watch", "Enter") || (ui.key == "ENTER" && !ui.editing && !ask_.go)) { sh.playDemo(d.path); return; }
    // the keys that count while it plays
    static const std::pair<const char*, const char*> k[] = {{"Space", "Pause"}, {"N", "Next frag"}, {"E", "Their view"}, {"P", "Last frag"},
        {"\u2190 \u2192", "5 seconds"}, {"\u2191 \u2193", "Speed"}};
    float ty = by - 30 - 3 * 38;
    for (size_t i = 0; i < std::size(k); i++) {
        const float kx = p.x + float(i % 2) * (p.w / 2), ky = ty + float(i / 2) * 38;
        const float w = ui.cap(kx, ky + 12, k[i].first);
        ui.text(Font::Body, 20, kx + w + 12, ky, k[i].second, dim);
    }
    if (!d.installed) { ty -= 40; ui.textFit(Font::Body, 20, p.x, ty, p.w, "Steam downloads the map first.", warn); }
    nameOf({p.x, ty - 84, p.w, 0}, d.map, 40);
}
