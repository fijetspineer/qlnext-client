// Frame, play, match and demos.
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

[[maybe_unused]] static Color pingColor(int p, Color normal) { return p < 90 ? normal : p < 130 ? warn : bad; }   // only trouble gets a colour

static const char* modeName(int gt) {
    static const char* n[] = {"Free for All", "Duel", "Race", "Team Deathmatch", "Clan Arena", "Capture the Flag", "One Flag", "Overload", "Harvester",
        "Freeze Tag", "Domination", "Attack and Defend", "Red Rover"};
    return gt >= 0 && gt < 13 ? n[gt] : "";
}

// ---- frame -------------------------------------------------------------------------------------------------------
void Menu::open(Page p) {
    if (page != p) ui.age = 0;
    page = p;
    ui.editing = nullptr;
    capture_.clear();
    find_.clear();
    colorVar_.clear();
    practice_ = placing_ = callVote_ = onlyChanged_ = false;
    name_.clear();
    spin_ = 0;
}

bool Menu::escape() {   // one step back, whatever is open
    if (ask_.go) { ask_ = {}; ui.editing = nullptr; return true; }
    if (ui.editing) { ui.editing = nullptr; return true; }
    if (placing_) { placing_ = false; return true; }
    if (!colorVar_.empty()) { colorVar_.clear(); return true; }
    if (!find_.empty()) { find_.clear(); return true; }
    if (callVote_) { callVote_ = false; return true; }
    if (practice_) { practice_ = false; return true; }
    if (!sh.inGame && page != Home) { open(Home); return true; }
    return false;
}

Rect Menu::side() const {
    const float w = std::round(std::clamp(ui.W * 0.27f, 360.0f, 520.0f));
    return {ui.W - w - kEdge, kTop, w, ui.H - kTop - kFoot};
}

Rect Menu::middle(bool withColumn, bool withSide) const {
    const float x = withColumn ? kEdge + kColumn + 28 : kEdge;
    return {x, kTop, (withSide ? side().x - 72 : ui.W - kEdge) - x, ui.H - kTop - kFoot};
}

float Menu::title(Rect q, const std::string& t, const std::string& note, float room) {
    const std::string big = Ui::upper(t);
    float size = kTitle;
    while (size > 40 && ui.width(Font::Display, size, big) > q.w - room) size -= 4;
    ui.textFit(Font::Display, size, q.x - 2, q.y - 14 + (kTitle - size) * 0.8f, q.w - room, big, hi);
    if (note.empty()) return q.y + 76;
    ui.textFit(Font::Body, kText, q.x, q.y + 62, q.w, note, dim);
    return q.y + 108;
}

void Menu::draw() {
    if (!stateRead_) {
        stateRead_ = true;
        Lexer lx(var("ui_favorites"));
        std::string t;
        while (lx.next(t)) favs_.insert(t);
        int f = 0, s = 0, d = 0, bots = 0, skill = 0, lg = 0;
        if (sscanf(var("ui_servers").c_str(), "%d %d %d", &f, &s, &d) == 3) {
            filter_ = std::clamp(f, 0, 6);
            sort_ = std::clamp(s, 0, 4);
            sortDown_ = d;
        }
        char map[64];
        if (sscanf(var("ui_practice").c_str(), "%63s %d %d %d", map, &bots, &skill, &lg) == 4) {
            practiceMap_ = map;
            practiceBots_ = std::clamp(bots, 1, 7);
            practiceSkill_ = std::clamp(skill, 0, 4);
            lgOnly_ = lg;
        }
    }
    if (page == Match && !sh.isLive) page = Play;
    if (page == Home && sh.inGame) page = sh.isLive ? Match : Settings;
    if (placing_) { ui.blocked = false; hudEditor(); return; }
    ui.blocked = bool(ask_.go);
    if (page == Play || page == Home) readServers();
    if (sh.inGame && window().w <= 0) ui.box({0, 0, ui.W, ui.H}, {4, 5, 8, 96});   // the game goes on behind it
    if (page == Home) topShade();
    const Rect bar{0, ui.H - 64, ui.W, 64};   // the message lies on top of the page and takes its own clicks
    const bool over = !notice.empty() && ui.hot(bar), was = ui.pressed;
    if (over) ui.pressed = false;
    const Page now = page;
    switch (page) {
    case Home: homePage(); break;
    case Play:
        frost(practice_ ? ui.W * 0.62f + 40 : side().x + 40);
        lowLight({0, ui.H * 0.28f, ui.W, ui.H * 0.72f}, 242);
        playPage();
        break;
    case Match: frost(ui.W, 0); matchPage(middle(false, true)); break;
    case Stats: frost(ui.W, 0); statsPage(middle(true, true)); break;
    case Demos:
        frost(side().x + 40);
        if (!demos_.empty()) lowLight({0, ui.H * 0.28f, ui.W, ui.H * 0.72f}, 242);
        demosPage(middle(false, true));
        break;
    case Profile: profilePage(middle(false, true)); break;
    default: settingsPage({}); break;
    }
    if (page == now) topBar();
    if (!notice.empty()) {
        ui.pressed = was;
        ui.box(bar, noticeBad ? bad : hi);
        ui.textFit(Font::Strong, 23, kEdge, bar.y + 18, bar.w - 300, notice, ink);
        const Rect x{ui.W - kEdge - 110, bar.y + 12, 110, 40};
        ui.box(x, ui.hot(x) ? ink : a(ink, 34));
        ui.text(Font::Strong, 20, x.x + 55, x.y + 8, "Close", ui.hot(x) ? hi : ink, 1);
        if (ui.clicked(x)) notice.clear();
    }
    if (ask_.go) question();
}

// What the open page has to choose from.
std::vector<Menu::Item> Menu::pageItems(int& sel) {
    std::vector<Item> v;
    sel = -1;
    if (page == Play) {
        static const char* names[7] = {"Lightning", "Duel", "Clan Arena", "Free for All", "Team Games", "Favourites", "All Servers"};
        for (int i = 0; i < 7; i++) v.push_back({names[i], counts_[i] ? std::to_string(counts_[i]) : ""});
        v.push_back({"Against Bots", "", true});
        sel = practice_ ? 7 : filter_;
    } else if (page == Stats) {
        v = {{"Fights", ""}, {"Opponents", ""}};
        sel = byOpponent_;
    } else if (page == Settings)
        v = settingsItems(sel);
    return v;
}

void Menu::openItem(int i) {
    if (page == Play) {
        if (practice_ != (i == 7)) ui.age = 60;
        practice_ = i == 7;
        if (i < 7) { filter_ = i; selected_.clear(); keepPlace(); }
        ui.age = std::min(ui.age, 120.0f);
    } else if (page == Stats)
        byOpponent_ = i;
    else if (page == Settings)
        openSettings(i);
}

void Menu::question() {
    ui.blocked = false;
    const float k = ease(ui.anim(8800, 1, 60));
    ui.glass({0, 0, ui.W, ui.H}, {5, 6, 9, 130});
    const Rect d{std::round(ui.W / 2 - 360), std::round(ui.H / 2 - 150 + (1 - k) * 20), 720, 300};
    ui.shadow({d.x, d.y + 16, d.w, d.h}, 60, 170);
    ui.plate(d, {24, 27, 34, 255}, 24);
    const float x = d.x + 44, w = d.w - 88;
    ui.textFit(Font::Display, 48, x, d.y + 30, w, Ui::upper(ask_.title), hi);
    if (ask_.field) ui.field({x, d.y + 104, w, 52}, *ask_.field, ask_.title);
    else ui.paragraph(Font::Body, kText, x, d.y + 100, w, ask_.text, dim);
    const float bw = (w - 14) / 2;
    const bool yes = ui.button({x, d.y + d.h - 102, bw, 62}, ask_.yes, Ui::Primary, true, "Enter") || ui.key == "ENTER",
        no = ui.button({x + bw + 14, d.y + d.h - 102, bw, 62}, "Cancel", Ui::Secondary, true, "Esc");
    ui.key.clear();
    if (no || yes) ui.editing = nullptr;
    if (no)
        ask_ = {};
    else if (yes) {
        auto go = std::move(ask_.go);
        ask_ = {};
        go();
    }
}

bool Menu::listKeys(int& i, int n, int scrollId, float rowH, float viewH) {
    if (ui.editing || n <= 0 || ask_.go) return false;
    const int was = i;
    if (ui.key == "UPARROW") i--;
    if (ui.key == "DOWNARROW") i++;
    if (ui.key == "PGUP") i -= int(viewH / rowH);
    if (ui.key == "PGDN") i += int(viewH / rowH);
    if (ui.key == "HOME") i = 0;
    if (ui.key == "END") i = n - 1;
    i = std::clamp(i, 0, n - 1);
    if (i == was) return false;
    ui.reveal(scrollId, float(i) * rowH, float(i + 1) * rowH, viewH);
    return true;
}

// ---- play --------------------------------------------------------------------------------------------------------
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

void Menu::playPage() {
    int at = -1;
    const auto items = pageItems(at);
    columnItems(items, at);
    if (page != Play) return;
    if (practice_) { practicePage(middle(true, false)); return; }
    const Rect q = middle(true, true);
    std::vector<const ServerInfo*> v;
    int empty = 0, people = 0;   // nobody on them: out of the way until you ask
    const std::string f = lower(search_);
    std::string last;   // where you were last
    { Lexer lx(var("ui_recent")); lx.next(last); }
    for (size_t k = 0; k < list_.size() && k < group_.size(); k++) {
        auto& s = list_[k];
        const bool in = filter_ == 5 ? favs_.count(s.address) > 0 : (group_[k] >> filter_ & 1) != 0;
        if (!in && f.empty()) continue;   // searching looks through all of them
        if (!f.empty() && lower(stripColors(s.name) + " " + s.map + " " + s.tags + " " + s.address).find(f) == std::string::npos) continue;
        if (!showEmpty_ && !s.humans() && f.empty() && filter_ != 5) { empty++; continue; }
        people += s.humans();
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
    auto in = ui.enter(50, -24, 0);
    const std::string note = !f.empty() ? strf("%d found on all servers", int(v.size())) : list_.empty() ? "Looking for servers"
        : strf("%d server%s with %d %s", int(v.size()), v.size() == 1 ? "" : "s", people, people == 1 ? "person" : "people");
    float y = title(q, f.empty() ? items[size_t(filter_)].name : "Search", note, 330);
    if (float x = q.x + ui.width(Font::Body, kText, note) + 22; f.empty() && (empty || showEmpty_) && filter_ != 5)
        if (ui.link(x, q.y + 63, showEmpty_ ? "Hide empty ones" : strf("Show %d empty", empty))) showEmpty_ = !showEmpty_;
    const bool enter = ui.field({q.x + q.w - 300, q.y + 2, 300, 46}, search_, "Search or address");
    if (enter && !search_.empty()) {
        const std::string t = search_;
        if (t.find('.') != t.npos && t.find(' ') == t.npos && v.empty()) { search_.clear(); sh.connect(t); return; }
        if (!v.empty()) { sh.connect(v[0]->address); return; }
    }
    const bool mode = !f.empty() || filter_ > 3;   // elsewhere they are all the same
    const float cn = q.x + 16, cl = q.x + q.w - 24, cp = cl - 76, cm = q.x + q.w * (mode ? 0.46f : q.w < 760 ? 0.50f : 0.58f), cg = q.x + q.w * 0.65f;
    auto head = [&](int id, float x, const char* l, int align) {
        const bool on = id && sort_ == id;
        const std::string t = std::string(l) + (on ? sortDown_ ? "  \u25BC" : "  \u25B2" : "");
        const float w = ui.width(Font::Body, kNote, t);
        const Rect h{align ? x - w - 6 : x - 6, y - 6, w + 12, 32};
        ui.text(Font::Body, kNote, x, y, t, on || (id && ui.hot(h)) ? hi : mute, align);
        if (id && ui.clicked(h)) {   // up, down, back to the usual order
            if (sort_ != id) {
                sort_ = id;
                sortDown_ = false;
            } else if (!sortDown_)
                sortDown_ = true;
            else
                sort_ = 0;
            keepPlace();
        }
    };
    y += 14;
    head(2, cn, "Server", 0);
    head(3, cm, "Map", 0);
    if (mode) head(0, cg, "Mode", 0);
    head(4, cp, "Players", 2);
    head(1, cl, "Ping", 2);
    y += 34;
    const Rect lv{q.x, y, q.w, q.y + q.h - y};
    const float rh = 50;
    // the first one with room is where Enter goes
    if (selected_.empty())
        for (auto s : v)
            if (s->humans() && s->humans() < s->maxPlayers && !s->password) { selected_ = s->address; break; }
    int si = -1;
    for (size_t i = 0; i < v.size(); i++) if (v[i]->address == selected_) si = int(i);
    if (int k = si; listKeys(k, int(v.size()), 501, rh, lv.h)) { si = k; selected_ = v[size_t(k)]->address; }
    const float off = ui.scroll(lv, float(v.size()) * rh, 501);
    ui.clip(lv);
    bool joins = false;
    auto show = [&](bool on) { for (size_t i = size_t(std::max(off / rh, 0.0f)); i < v.size(); i++) {
        const float ry = lv.y + float(i) * rh - off;
        if (ry > lv.y + lv.h) break;
        auto& s = *v[i];
        const Rect b{q.x, ry, q.w - 10, rh - 2};
        const bool nobody = s.humans() == 0, full = s.humans() >= s.maxPlayers;
        const auto l = ui.tone(b, on);
        const Color c1 = nobody ? l.c : l.a;
        float right = cm - 16;
        if (s.password || favs_.count(s.address)) { right -= 20; ui.icon(s.password ? "\uE72E" : "\uE735", 15, right + 8, ry + 24, l.c); }
        if (s.address == last && ui.width(Font::Strong, kText, stripColors(s.name)) + 130 < right - cn) {
            const float w = ui.text(Font::Body, kNote, right - 8, ry + 13, "last played", l.c, 2);
            right -= w + 20;
        }
        ui.textFit(Font::Strong, kText, cn, ry + 11, right - cn - 8, stripColors(s.name), c1);
        ui.textFit(Font::Body, kText, cm, ry + 11, (mode ? cg : cp - 70) - cm - 16, s.map, nobody ? l.c : l.b);
        if (mode) ui.textFit(Font::Body, kText, cg, ry + 11, cp - cg - 80, isLgServer(s) ? "Lightning" : s.game, nobody ? l.c : l.b);
        const float w = ui.text(Font::Body, kText, cp, ry + 11, strf(" / %d", s.maxPlayers), l.c, 2);
        ui.text(Font::Strong, kText, cp - w, ry + 11, std::to_string(s.humans()), l.on ? l.a : full ? warn : c1, 2);
        ui.text(Font::Strong, kText, cl, ry + 11, std::to_string(s.ping), l.on ? l.a : pingColor(s.ping, nobody ? l.c : l.b), 2);
        if (!on && ui.clicked(b)) {
            joins = lastClick_ == s.address && ui.doubleClick;
            selected_ = lastClick_ = s.address;
        }
    } };
    show(false);
    if (si >= 0) {
        Rect m = ui.glide(9400, {q.x, float(si) * rh, q.w - 10, rh - 2});
        m.y += lv.y - off;
        ui.mark(m, show);
    }
    ui.unclip();
    if (joins) { sh.connect(selected_); return; }
    if (v.empty())
        ui.text(Font::Body, kText, cn, lv.y + 12, sh.browser->busy() ? "Asking the servers" : !f.empty() ? "No server has that in its name, map or address." : filter_ == 5
            ? "No favourites yet. Press F on a server to keep it here." : empty ? "Everybody is somewhere else right now." : "No servers of this kind right now.", mute);
    const ServerInfo* sel = si >= 0 && si < int(v.size()) ? v[size_t(si)] : nullptr;
    if (sel && asked_ != sel->address) { asked_ = sel->address; sh.browser->askPlayers(asked_); }
    if (!ui.editing && !ask_.go) {
        if (ui.key == "ENTER" && sel) { sh.connect(sel->address); return; }
        if (ui.key == "F" && sel) favourite(sel->address);
        if (ui.key == "R" && !sh.browser->busy()) { asked_.clear(); sh.exec("findservers"); }
        if (ui.key == "/") ui.editing = &search_;
        if (ui.key == "B") practice_ = true;
        if (ui.key == "W" && sel) sh.waitFor(sh.waiting == sel->address ? "" : sel->address);
        if (ui.key == "LEFTARROW") openItem((filter_ + 6) % 7);
        if (ui.key == "RIGHTARROW") openItem((filter_ + 1) % 7);
    }
    if (sel) picture_ = sel->map;
    serverDetails(side(), sel);
}

// The one you picked. Its arena is what you see behind it; its name, who is there and one large button lie on that.
void Menu::serverDetails(Rect q, const ServerInfo* s) {
    if (!s) return;
    auto in = ui.enter(110, 40, 0, 320);
    const float x = q.x, w = q.w, by = q.y + q.h - 72;
    const auto pl = sh.browser->players(s->address);
    const bool full = s->humans() >= s->maxPlayers, waits = sh.waiting == s->address;
    if (full || waits) {
        if (primary({x, by, w, 72}, waits ? "Stop waiting" : "Join when free", "W")) sh.waitFor(waits ? "" : s->address);
    } else if (primary({x, by, w, 72}, "Join", "Enter")) {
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
    float y = by - 50, lx = x;
    if (ui.link(lx, y, favs_.count(s->address) ? "Remove favourite" : "Add to favourites")) favourite(s->address);
    if (ui.link(lx, y, "Copy address")) { sh.copy(s->address); ui.toast("Address copied"); }
    if (lx + 70 < x + w && ui.link(lx, y, sh.browser->busy() ? "Searching" : "Refresh") && !sh.browser->busy()) { asked_.clear(); sh.exec("findservers"); }
    // who is there, in two columns, up to twelve
    const size_t show = std::min(pl.size(), size_t(12)), rows = (show + 1) / 2;
    y -= 30 + float(rows) * 34;
    const float top = y, cw = (w - 28) / 2;
    for (size_t i = 0; i < show; i++) {
        const float px = x + float(i % 2) * (cw + 28), py = top + float(i / 2) * 34;
        if (i + 1 == show && pl.size() > show) { ui.text(Font::Body, 20, px, py, strf("and %d more", int(pl.size() - show + 1)), dim); break; }
        ui.textFit(Font::Strong, 20, px, py, cw - 52, pl[i].name.empty() ? "connecting" : pl[i].name, pl[i].name.empty() ? mute : hi);
        ui.text(Font::Strong, 20, px + cw, py, std::to_string(pl[i].score), dim, 2);
    }
    if (pl.empty() && !s->humans()) { y -= 34; ui.text(Font::Body, 20, x, y, "Nobody is here.", dim); }
    place({x, y - 230, w, 206}, stripColors(s->name), s->map + ", " + (isLgServer(*s) ? "Lightning" : s->game) + strf(", %d of %d players, %d ms", s->humans(), s->maxPlayers, s->ping));
}

void Menu::practicePage(Rect q) {   // a private game on this PC
    static std::vector<std::string> maps;
    if (maps.empty())
        for (std::string m : {"thunderstruck", "campgrounds", "aerowalk", "bloodrun", "toxicity", "furiousheights"})
            if (sh.fs->exists("maps/" + m + ".bsp")) maps.push_back(m);
    if (std::find(maps.begin(), maps.end(), practiceMap_) == maps.end() && !maps.empty()) practiceMap_ = maps[0];
    picture_ = practiceMap_;
    auto in = ui.enter(50, -24, 0);
    q.w = ui.W * 0.62f - q.x - 90;
    float y = title(q, "Against Bots", "Private, on this PC. Hitboxes can be shown, and it stays out of your stats.") + 16;
    // maps by their picture
    const float gap = 14, cw = (q.w - gap * 2) / 3, ch = std::round(cw * 0.5f);
    int mi = 0;
    for (size_t i = 0; i < maps.size(); i++) if (maps[i] == practiceMap_) mi = int(i);
    if (!ui.editing && !ask_.go && !maps.empty()) {
        int to = mi + (ui.key == "RIGHTARROW") - (ui.key == "LEFTARROW") + 3 * ((ui.key == "DOWNARROW") - (ui.key == "UPARROW"));
        if (to >= 0 && to < int(maps.size()) && to != mi) { mi = to; practiceMap_ = maps[size_t(to)]; keepPlace(); }
    }
    for (size_t i = 0; i < maps.size(); i++) {
        const Rect b{q.x + float(i % 3) * (cw + gap), y + float(i / 3) * (ch + 46 + gap), cw, ch}, all{b.x, b.y, cw, ch + 46};
        const bool on = int(i) == mi, warm = ui.hot(all);
        const int m = ui.r.smallPicture(maps[i]), shade = int(lerp(150.0f, 255.0f, ui.anim(9500 + int(i), on || warm ? 1.0f : 0.0f, 50)));
        const float crop = 0.5f - 0.5f * (ch / cw) * (16.0f / 9);
        ui.box(b, bg);
        if (m >= 0) ui.image(b, m, {u8(shade), u8(shade), u8(shade), 255}, 0, crop, 1, 1 - crop);
        ui.box({b.x, b.y + ch, cw, 46}, on ? hi : warm ? hover : panel);
        ui.text(Font::Strong, kText, b.x + 14, b.y + ch + 10, maps[i], on ? ink : hi);
        if (ui.clicked(all)) { practiceMap_ = maps[i]; keepPlace(); }
    }
    y += std::ceil(float(maps.size()) / 3) * (ch + 46 + gap) + 26;
    auto row = [&](const char* l, const std::vector<std::string>& o, int now) {
        ui.text(Font::Strong, kText, q.x, y + 7, l, dim);
        const int c = ui.choice(q.x + 140, y, o, now, q.w - 140, 40);
        y += 56;
        return c;
    };
    if (const int c = row("Bots", {"1", "2", "3", "4", "5", "6", "7"}, practiceBots_ - 1); c >= 0) { practiceBots_ = c + 1; keepPlace(); }
    if (const int c = row("Skill", {"Easy", "Medium", "Hard", "Expert", "Brutal"}, practiceSkill_); c >= 0) { practiceSkill_ = c; keepPlace(); }
    if (const int c = row("Weapons", {"Lightning only", "All"}, lgOnly_ ? 0 : 1); c >= 0) { lgOnly_ = !c; keepPlace(); }
    const Rect p = side();
    place({p.x, p.y + p.h - 72 - 30 - 200, p.w, 200}, practiceMap_, strf("%d bot%s, %s", practiceBots_, practiceBots_ == 1 ? "" : "s", lgOnly_ ? "lightning only" : "all weapons"));
    const bool go = primary({p.x, p.y + p.h - 72, p.w, 72}, "Start", "Enter", !maps.empty());
    if (go || (ui.key == "ENTER" && !maps.empty() && !ask_.go)) {
        practice_ = false;
        sh.practice(practiceMap_, practiceBots_, practiceSkill_ + 1, lgOnly_);
    }
}

// ---- match -------------------------------------------------------------------------------------------------------
void Menu::matchPage(Rect q) {
    const auto& gs = sh.game->gamestate();
    const int gt = atoi(infoValue(gs.cs[0], "g_gametype").c_str());
    const bool teams = gt >= 3 && gt != 12;
    auto say = [&](const std::string& c) { sh.live->command(c); sh.resume(); };
    auto keyFor = [&](const char* cmd) {
        for (auto& [k, v] : sh.con->binds) if (iequals(v, cmd)) return k;
        return std::string();
    };
    const PlayerState* ps = sh.game->playerState();
    const bool watching = !ps || ps->pm_type == PM_SPECTATOR || (ps->pm_flags & PMF_FOLLOW);
    auto pl = sh.game->roster();
    const std::string map = gs.cs[3].empty() ? sh.game->mapName : gs.cs[3];
    auto in = ui.enter(30, -24, 0);
    float y = title(q, map, stripColors(infoValue(gs.cs[0], "sv_hostname")) + ", " + modeName(gt) + strf(", %d here", int(pl.size()))) + 14;
    // what you can do now
    float x = q.x;
    auto act = [&](const std::string& l, const char* bound, bool main) {
        const std::string k = bound ? keyFor(bound) : "";
        const float w = std::max(ui.capsWidth(Font::Title, 24, l, 0.03f) + (k.empty() ? 52.0f : 60 + 30 + ui.width(Font::Strong, 16, k)), 140.0f);
        const bool go = ui.button({x, y, w, 58}, l, main ? Ui::Primary : Ui::Secondary, true, k);
        x += w + 10;
        return go;
    };
    const std::string& wu = gs.cs[CS_WARMUP];
    const bool ready = !watching && atoi(infoValue(wu, "time").empty() ? wu.c_str() : infoValue(wu, "time").c_str()) < 0;
    if (watching && act("Join", nullptr, true)) say(teams ? "team a" : "team f");
    if (watching && teams && act("Join Red", nullptr, false)) say("team r");
    if (watching && teams && act("Join Blue", nullptr, false)) say("team b");
    if (ready && act("Ready", "readyup", true)) say("readyup");
    if (!watching && act("Spectate", nullptr, false)) say("team s");
    if (act(callVote_ ? "Back to the Players" : "Call a Vote", nullptr, false)) callVote_ = !callVote_;
    y += 58 + 24;
    if (!gs.cs[CS_VOTE_STRING].empty() && atoi(gs.cs[CS_VOTE_TIME].c_str()) > 0) {   // only while there is something to vote on
        const Rect b{q.x, y, q.w, 64};
        ui.box(b, panel);
        ui.textFit(Font::Strong, kText, b.x + 18, y + 19, b.w - 360, "Vote: " + gs.cs[CS_VOTE_STRING], hi);
        if (ui.button({b.x + b.w - 330, y + 9, 155, 46}, "Yes  " + gs.cs[CS_VOTE_YES], Ui::Secondary, true, keyFor("vote yes"))) say("vote yes");
        if (ui.button({b.x + b.w - 165, y + 9, 155, 46}, "No  " + gs.cs[CS_VOTE_NO], Ui::Secondary, true, keyFor("vote no"))) say("vote no");
        y += 86;
    }
    // everybody here, by team; a click opens their profile, a double click follows them
    if (std::none_of(pl.begin(), pl.end(), [&](auto& s) { return s.client == person_; }))
        for (auto& s : pl) if (person_ < 0 || !s.self) { person_ = s.client; if (!s.self) break; }
    const float cp = q.x + q.w - 24, cs = cp - 90;
    ui.text(Font::Body, kNote, q.x + 16, y, "Player", mute);
    ui.text(Font::Body, kNote, cs, y, "Score", mute, 2);
    ui.text(Font::Body, kNote, cp, y, "Ping", mute, 2);
    y += 34;
    const Rect lv{q.x, y, q.w, q.y + q.h - y};
    const float rh = 50, off = ui.scroll(lv, float(pl.size()) * rh, 502);
    ui.clip(lv);
    float ry = lv.y - off;
    for (auto& s : pl) {
        const Rect b{lv.x, ry, q.w - 10, rh - 2};
        const auto l = ui.row(b, s.client == person_);
        const Color team = s.team == TEAM_RED ? bad : s.team == TEAM_BLUE ? blue : hi;
        face({b.x + 8, ry + 6, 36, 36}, s.steam, s.model, false);
        ui.textFit(Font::Strong, kText, b.x + 60, ry + 11, cs - b.x - 160, l.on ? stripColors(s.name) : s.name,
            l.on ? ink : s.team == TEAM_SPEC ? mute : s.self ? accent : team);
        ui.text(Font::Strong, kText, cs, ry + 11, s.team == TEAM_SPEC ? "watching" : std::to_string(s.score), s.team == TEAM_SPEC ? l.c : l.a, 2);
        if (s.ping >= 0) ui.text(Font::Strong, kText, cp, ry + 11, std::to_string(s.ping), l.on ? ink : pingColor(s.ping, dim), 2);
        if (ui.clicked(b)) {
            if (l.on && ui.doubleClick && !s.self) {
                ui.unclip();
                say(strf("follow %d", s.client));
                return;
            }
            person_ = s.client;
        }
        ry += rh;
    }
    ui.unclip();
    if (callVote_) { votePane(side()); return; }
    for (auto& s : pl)
        if (s.client == person_) { profilePane(side(), {s.steam, s.name, s.model, s.self ? -1 : s.client, ""}); break; }
}

void Menu::votePane(Rect q) {   // what most votes are about, and every map
    const float x = q.x, w = q.w;
    auto in = ui.enter(0, 30, 0);
    auto say = [&](const std::string& c) { callVote_ = false; voteMap_.clear(); sh.live->command(c); sh.resume(); };
    float y = title(q, "Vote", "") + 4;
    auto act = [&](const char* l, const char* c) {
        const bool go = ui.button({x, y, w, 52}, l);
        y += 60;
        if (go) say(c);
        return go;
    };
    if (act("Next map", "callvote nextmap") || act("Restart map", "callvote map_restart") || act("Shuffle teams", "callvote shuffle")) return;
    y += 12;
    if (maps_.empty()) {
        for (auto& f : sh.fs->list("maps/", ".bsp")) maps_.push_back(f.substr(5, f.size() - 9));
        std::sort(maps_.begin(), maps_.end());
    }
    const bool enter = ui.field({x, y, w, 48}, voteMap_, "Change the map to");
    y += 62;
    std::vector<const std::string*> v;
    for (auto& m : maps_) if (m.find(lower(voteMap_)) != m.npos) v.push_back(&m);
    const Rect lv{x, y, w, q.y + q.h - y};
    const float off = ui.scroll(lv, float(v.size()) * 40, 508);
    ui.clip(lv);
    std::string pickMap = enter ? v.empty() ? voteMap_ : *v[0] : "";
    for (size_t i = size_t(std::max(off / 40, 0.0f)); i < v.size(); i++) {
        const Rect b{x, y + float(i) * 40 - off, w - 10, 38};
        if (b.y > lv.y + lv.h) break;
        const auto l = ui.row(b, false);
        ui.textFit(Font::Strong, 20, x + 14, b.y + 7, w - 40, *v[i], l.a);
        if (ui.clicked(b)) pickMap = *v[i];
    }
    ui.unclip();
    if (!pickMap.empty()) say("callvote map " + pickMap);
}

// ---- demos -------------------------------------------------------------------------------------------------------
void Menu::demosPage(Rect q) {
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
    double mb = 0;
    for (auto& d : demos_) mb += d.mb;
    const bool rec = var("cl_autoRecordDemo") == "1";
    auto in = ui.enter(30, -24, 0);
    float y = title(q, "Demos", demos_.empty() ? "Watch a match again, from your view or your opponent's."
        : strf("%d recording%s, %.0f MB", int(demos_.size()), demos_.size() == 1 ? "" : "s", mb), 330) + 14;
    ui.text(Font::Strong, kText, q.x + q.w - 70, q.y + 12, "Record every match", hi, 2);
    if (ui.toggle(q.x + q.w, q.y + 12, rec)) set("cl_autoRecordDemo", rec ? "0" : "1");
    const Rect p = side();
    const float x = p.x, w = p.w;
    if (demos_.empty()) {
        ui.paragraph(Font::Body, kText, q.x, y, std::min(q.w, 640.0f),
            "Nothing here yet. Switch on \"Record every match\", or keep single matches with the key for Save Match Demo.", dim);
        return;
    }
    const float cm = q.x + 16, cs = q.x + q.w - 24, ct = q.x + q.w * 0.42f, cw = q.x + q.w * 0.58f;
    ui.text(Font::Body, kNote, cm, y, "Map", mute);
    ui.text(Font::Body, kNote, ct, y, "Mode", mute);
    ui.text(Font::Body, kNote, cw, y, "Played", mute);
    ui.text(Font::Body, kNote, cs, y, "Size", mute, 2);
    y += 34;
    const Rect lv{q.x, y, q.w, q.y + q.h - y};
    const float rh = 50;
    int si = 0;
    for (size_t i = 0; i < demos_.size(); i++) if (demos_[i].path == demoSel_) si = int(i);
    if (listKeys(si, int(demos_.size()), 504, rh, lv.h) || demoSel_.empty()) demoSel_ = demos_[size_t(si)].path;
    const float off = ui.scroll(lv, float(demos_.size()) * rh, 504);
    ui.clip(lv);
    bool plays = false;
    auto show = [&](bool on) { for (size_t i = size_t(std::max(off / rh, 0.0f)); i < demos_.size(); i++) {
        const float ry = lv.y + float(i) * rh - off;
        if (ry > lv.y + lv.h) break;
        auto& d = demos_[i];
        const Rect b{q.x, ry, q.w - 10, rh - 2};
        const auto l = ui.tone(b, on);
        ui.textFit(Font::Strong, kText, cm, ry + 11, ct - cm - 16, d.map, l.a);
        ui.text(Font::Body, kText, ct, ry + 11, d.mode, l.b);
        ui.text(Font::Body, kText, cw, ry + 11, ago(d.time), l.b);
        ui.text(Font::Body, kText, cs, ry + 11, d.mb < 1 ? strf("%.0f KB", d.mb * 1024) : strf("%.1f MB", d.mb), l.b, 2);
        if (!on && ui.clicked(b)) {
            plays = demoSel_ == d.path && ui.doubleClick;
            demoSel_ = d.path;
        }
    } };
    show(false);
    Rect m = ui.glide(9410, {q.x, float(si) * rh, q.w - 10, rh - 2});
    m.y += lv.y - off;
    ui.mark(m, show);
    ui.unclip();
    if (plays) { sh.playDemo(demoSel_); return; }
    const auto& d = demos_[size_t(si)];
    if (d.installed) picture_ = d.map;
    auto in2 = ui.enter(110, 40, 0, 320);
    const float by = p.y + p.h - 72;
    if (primary({x, by, w, 72}, "Watch", "Enter") || (ui.key == "ENTER" && !ui.editing && !ask_.go)) { sh.playDemo(d.path); return; }
    float lx = x, ty = by - 50;
    if (ui.link(lx, ty, "Open folder")) sh.openFolder(stdfs::path(d.path).parent_path().string());
    // the keys that count while it plays
    static const std::pair<const char*, const char*> keys[] = {{"Space", "Pause"}, {"N", "Next frag"}, {"E", "Your opponent's view"}, {"P", "Last frag"},
        {"\u2190 \u2192", "5 seconds"}, {"\u2191 \u2193", "Speed"}};
    ty -= 24 + 3 * 40;
    for (size_t i = 0; i < std::size(keys); i++) {
        const float cw2 = (w - 28) / 2, kx = x + float(i % 2) * (cw2 + 28), ky = ty + float(i / 2) * 40;
        ui.textFit(Font::Body, 20, kx, ky, cw2 - 56, keys[i].second, dim);
        ui.cap(kx + cw2, ky + 12, keys[i].first, hi, theme::hair);
    }
    if (!d.installed) { ty -= 66; ui.paragraph(Font::Body, 20, x, ty, w, "This map is not on your PC. Steam fetches it when you press Watch.", warn); }
    place({x, ty - 230, w, 206}, d.map, d.name);
}
