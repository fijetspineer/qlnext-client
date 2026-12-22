// Frame, play, match and demos.
#include "ui/menu.h"
#include <chrono>
#include <filesystem>
namespace stdfs = std::filesystem;
using namespace theme;

static constexpr float kLeft = 48, kTop = 92, kFoot = 52;

static std::string ago(i64 t) {
    const i64 d = i64(::time(nullptr)) - t;
    return d < 90 ? "just now" : d < 5400 ? strf("%d min ago", int(d / 60)) : d < 129600
        ? strf("%d h ago", int(d / 3600)) : strf("%d days ago", int(d / 86400));
}

static Color pingColor(int p) { return p < 60 ? hi : p < 100 ? warn : bad; }   // only trouble gets a colour

// ---- frame -------------------------------------------------------------------------------------------------------
void Menu::open(Page p) {
    page = p;
    ui.editing = nullptr;
    capture_.clear();
    find_.clear();
    colorVar_.clear();
    practice_ = false;
    name_.clear();
}

bool Menu::escape() {
    if (ask_.go) { ask_ = {}; ui.editing = nullptr; return true; }
    if (ui.editing) { ui.editing = nullptr; return true; }
    if (!colorVar_.empty()) { colorVar_.clear(); return true; }
    if (practice_) { practice_ = false; return true; }
    return false;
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
    ui.blocked = bool(ask_.go);
    // During a match the match page lets you see what is going on. Everything else is opaque.
    const Color back = a(bg, sh.inGame && page == Match ? 226 : 255);
    if (const Rect o = window(); o.w > 0) {
        ui.box({0, 0, o.x, ui.H}, back);
        ui.box({o.x, 0, ui.W - o.x, o.y}, back);
        ui.box({o.x, o.y + o.h, ui.W - o.x, ui.H - o.y - o.h}, back);
    } else
        ui.box({0, 0, ui.W, ui.H}, back);
    topBar();
    const Rect q{kLeft, kTop, ui.W - kLeft * 2, ui.H - kTop - kFoot};
    const Rect bar{0, ui.H - 44 - 52, ui.W, 52};   // the message lies on top of the page and takes its own clicks
    const bool over = !notice.empty() && ui.hot(bar), was = ui.pressed;
    if (over) ui.pressed = false;
    switch (page) {
    case Play: playPage(q); break;
    case Match: matchPage(q); break;
    case Stats: statsPage(q); break;
    case Demos: demosPage(q); break;
    default: settingsPage(q); break;
    }
    if (!notice.empty()) {
        ui.pressed = was;
        ui.box(bar, noticeBad ? bad : hi);
        ui.textFit(Font::Strong, 20, kLeft, bar.y + 15, ui.W - 200, notice, ink);
        const Rect x{ui.W - kLeft - 90, bar.y + 10, 90, 32};
        ui.box(x, ui.hot(x) ? Color{255, 255, 255, 255} : a(ink, 40));
        ui.text(Font::Strong, 18, x.x + 45, x.y + 6, "Close", ink, 1);
        if (ui.clicked(x)) notice.clear();
    }
    if (ask_.go) question();
}

void Menu::topBar() {
    ui.box({0, 0, ui.W, 64}, a(bg, 255));
    ui.rule(0, 64, ui.W);
    ui.text(Font::Display, 34, kLeft, 12, "qlnext", hi);
    if (ui.key == "TAB" && !ui.editing && !ask_.go && capture_.empty()) {
        int to = (page + 1) % PageCount;
        if (to == Match && !sh.isLive) to++;
        ui.key.clear();
        open(Page(to));
    }
    float x = 190;
    static const char* names[PageCount] = {"Play", "Match", "Stats", "Demos", "Settings"};
    for (int i = 0; i < PageCount; i++) {
        if (i == Match && !sh.isLive) continue;
        const float w = ui.width(Font::Title, 24, names[i]);
        const Rect q{x - 14, 0, w + 28, 64};
        const bool on = page == i;
        ui.text(Font::Title, 24, x, 18, names[i], on || ui.hot(q) ? hi : mute);
        if (on) ui.box({x, 61, w, 3}, hi);
        if (ui.clicked(q)) {
            open(Page(i));
            if (!noticeBad) notice.clear();
        }
        x += w + 34;
    }
    float r = ui.W - kLeft;
    if (sh.inGame) {
        if (ui.button({r - 150, 14, 150, 36}, "Back to game", Ui::Primary)) sh.resume();
        r -= 150 + 26;
        if (ui.link(r, 22, sh.isLive ? "Leave server" : "Stop demo", true)) sh.leave();
    }
    if (ui.link(r, 22, "Quit", true)) sh.quit();
    std::string nm = var("name").empty() ? sh.steam->personaName() : var("name");
    if (nm.empty()) nm = "Player";
    r -= 8;
    const float w = std::min(ui.width(Font::Strong, 19, nm), 260.0f);
    ui.textFit(Font::Strong, 19, r - w, 21, 260, nm, hi);
    const Rect me{r - w - 8, 10, w + 16, 44};
    if (ui.hot(me)) ui.tooltip("Name, model and colours");
    if (ui.clicked(me)) { open(Settings); tab = Player; }
    if (!sh.steam->ready() && !sh.waiting.size())
        ui.text(Font::Body, 17, r - w - 24, 23, "Not connected to Steam", warn, 2);
    if (!sh.waiting.empty()) ui.text(Font::Body, 17, r - w - 24, 23, "Waiting for a free slot", accent, 2);
}

void Menu::hints(std::initializer_list<Hint> h) {
    float x = kLeft;
    const float y = ui.H - 38;
    for (auto& k : h) {
        if (!k.key.empty()) {
            const float w = ui.width(Font::Strong, 16, k.key);
            ui.box({x, y - 3, w + 14, 25}, panel);
            ui.text(Font::Strong, 16, x + 7, y, k.key, dim);
            x += w + 22;
        }
        x += ui.text(Font::Body, 16, x, y, k.what, mute) + 26;
    }
}

void Menu::question() {
    ui.blocked = false;
    ui.box({0, 0, ui.W, ui.H}, a(bg, 190));
    const Rect d{0, ui.H / 2 - 96, ui.W, 192};
    ui.box(d, panel);
    const float x = std::max(ui.W / 2 - 340, kLeft);
    ui.text(Font::Title, 30, x, d.y + 28, ask_.title, hi);
    if (ask_.field) ui.field({x, d.y + 68, 356, 38}, *ask_.field, ask_.title);
    else ui.text(Font::Body, 19, x, d.y + 70, ask_.text, dim);
    const bool yes = ui.button({x, d.y + 116, 200, 44}, ask_.yes, Ui::Primary) || ui.key == "ENTER",
        no = ui.button({x + 216, d.y + 116, 140, 44}, "Cancel");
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

int Menu::levelshot(const std::string& m) {
    auto [i, fresh] = shots_.try_emplace(m, -1);
    if (fresh)
        for (std::string p : {"levelshots/preview/" + m, "levelshots/" + m})
            if (!resolveImage(*sh.fs, p).empty()) { i->second = ui.r.registerMaterial(p, Surface::Ui); break; }
    return i->second;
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

void Menu::playPage(Rect q) {
    if (!scanned_) { scanned_ = true; sh.exec("findservers"); }
    if (nowNs() - listAt_ > 250000000LL) {   // sorted into groups a few times a second, not every frame
        listAt_ = nowNs();
        list_ = sh.browser->list();
        group_.clear();
        for (auto& s : list_) {
            const std::string g = lower(s.game);
            const bool lg = isLgServer(s);
            group_.push_back(u8(lg | (g == "duel") << 1 | (g == "clan arena") << 2 | (g == "free for all" && !lg) << 3
                | (g == "capture the flag" || g == "team deathmatch" || g == "freeze tag") << 4 | 64));
        }
    }
    int counts[7] = {};
    auto match = [&](size_t i, int f) {
        return f == 5 ? favs_.count(list_[i].address) > 0 : (group_[i] >> f & 1) != 0;
    };
    for (size_t k = 0; k < list_.size(); k++) for (int i = 0; i < 7; i++) counts[i] += match(k, i);
    static const char* names[7] = {"LG", "Duel", "Clan Arena", "FFA", "Team", "Favourites", "All"};
    const float pw = 420, lw = q.w - pw - 40;
    std::vector<std::string> tabs;
    for (int i = 0; i < 7; i++) tabs.push_back(strf("%s  %d", names[i], counts[i]));
    if (const int c = ui.choice(q.x, q.y, tabs, filter_, lw - 300, 36); c >= 0) { filter_ = c; keepPlace(); }
    const bool enter = ui.field({q.x + lw - 280, q.y, 280, 36}, search_, "Search, or an address to join");
    if (enter && search_.find('.') != search_.npos && search_.find(' ') == search_.npos) {
        const std::string t = search_;
        search_.clear();
        sh.connect(t);
        return;
    }
    std::vector<const ServerInfo*> v;
    const std::string f = lower(search_);
    for (size_t k = 0; k < list_.size(); k++) {
        auto& s = list_[k];
        if (match(k, filter_)
            && (f.empty() || lower(stripColors(s.name) + " " + s.map + " " + s.tags + " " + s.address).find(f)
            != std::string::npos))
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
            if (x->ping / 40 != y->ping / 40) return x->ping / 40 < y->ping / 40;
            if (p != r) return p > r;
        }
        return x->address < y->address;
    });
    if (enter && !search_.empty() && !v.empty()) { sh.connect(v[0]->address); return; }
    const float cp = q.x + 12, cn = q.x + 76, cm = q.x + lw - 330, cl = q.x + lw - 20;
    float y = q.y + 54;
    auto head = [&](int id, float x, const char* l, int align) {
        const std::string t = std::string(l) + (sort_ == id ? sortDown_ ? "  \u25BC" : "  \u25B2" : "");
        const float w = ui.width(Font::Body, 16, t);
        const Rect h{align ? x - w - 6 : x - 6, y - 6, w + 12, 28};
        ui.text(Font::Body, 16, x, y, t, sort_ == id || ui.hot(h) ? hi : mute, align);
        if (ui.clicked(h)) {   // up, down, back to the usual order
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
    head(1, cp, "Ping", 0);
    head(2, cn, "Server", 0);
    head(3, cm, "Map", 0);
    head(4, cl, "Players", 2);
    y += 28;
    ui.rule(q.x, y, lw);
    const Rect lv{q.x, y + 1, lw, q.y + q.h - y - 1};
    const float rh = 34;
    // the first one with room is where Enter goes
    if (selected_.empty())
        for (auto s : v)
            if (s->humans() && s->humans() < s->maxPlayers && !s->password) { selected_ = s->address; break; }
    int si = -1;
    for (size_t i = 0; i < v.size(); i++) if (v[i]->address == selected_) si = int(i);
    if (int k = si; listKeys(k, int(v.size()), 501, rh, lv.h)) {
        si = k;
        selected_ = v[size_t(k)]->address;
        practice_ = false;
    }
    const float off = ui.scroll(lv, float(v.size()) * rh, 501);
    ui.clip(lv);
    for (size_t i = size_t(std::max(off / rh, 0.0f)); i < v.size(); i++) {
        const float ry = lv.y + float(i) * rh - off;
        if (ry > lv.y + lv.h) break;
        auto& s = *v[i];
        const Rect b{q.x, ry, lw - 10, rh};
        const bool on = int(i) == si, empty = s.humans() == 0, full = s.humans() >= s.maxPlayers;
        if (on || ui.hot(b)) ui.box(b, on ? hi : panel);
        const Color c1 = on ? ink : empty ? mute : hi, c2 = on ? ink : empty ? mute : dim;
        ui.text(Font::Number, 18, cp + 30, ry + 7, std::to_string(s.ping), on ? ink : pingColor(s.ping), 2);
        ui.textFit(Font::Strong, 18, cn, ry + 7, cm - cn - 90, on || empty ? stripColors(s.name) : s.name, c1);
        if (s.password || favs_.count(s.address))
            ui.text(Font::Body, 16, cm - 18, ry + 8, s.password ? "locked" : "\u2605", on ? ink : mute, 2);
        ui.textFit(Font::Body, 18, cm, ry + 7, 210, s.map, c2);
        ui.text(Font::Number, 18, cl, ry + 7, strf("%d / %d", s.humans(), s.maxPlayers), on ? ink : full ? warn : c1,
            2);
        if (ui.clicked(b)) {
            if (lastClick_ == s.address && ui.doubleClick) {
                ui.unclip();
                sh.connect(s.address);
                return;
            }
            selected_ = lastClick_ = s.address;
            practice_ = false;
        }
    }
    if (v.empty())
        ui.text(Font::Body, 19, q.x + 12, lv.y + 20, sh.browser->busy() ? "Asking the servers..." : filter_ == 5
            ? "No favourites yet. Press F on a server to keep it here."
            : "Nothing here. Try another list or press R to look again.", mute);
    ui.unclip();
    const ServerInfo* sel = si >= 0 && si < int(v.size()) ? v[size_t(si)] : nullptr;
    if (sel && asked_ != sel->address) { asked_ = sel->address; sh.browser->askPlayers(asked_); }
    if (!ui.editing && !ask_.go) {
        if (ui.key == "ENTER" && sel && !practice_) { sh.connect(sel->address); return; }
        if (ui.key == "F" && sel) favourite(sel->address);
        if (ui.key == "R" && !sh.browser->busy()) { asked_.clear(); sh.exec("findservers"); }
        if (ui.key == "/") ui.editing = &search_;
        if (ui.key == "B") practice_ = !practice_;
        if (ui.key == "W" && sel) sh.waitFor(sh.waiting == sel->address ? "" : sel->address);
    }
    const Rect right{q.x + q.w - pw, q.y, pw, q.h};
    if (practice_)
        practicePane(right);
    else
        serverDetails(right, sel);
    hints({
        {"Enter", "join"},
        {"F", "favourite"},
        {"W", "wait for a slot"},
        {"R", "look again"},
        {"/", "search"},
        {"B", "play against bots"}
    });
    ui.text(Font::Body, 16, q.x + lw, ui.H - 38, sh.browser->busy() ? "Asking the servers..." : sh.browser->status(),
        mute, 2);
}

void Menu::serverDetails(Rect q, const ServerInfo* s) {
    if (!s) { ui.text(Font::Body, 19, q.x, q.y + 6, "Pick a server to see who is on it.", mute); return; }
    const float ih = std::round(q.w * 9 / 16);
    const int m = levelshot(lower(s->map));
    ui.box({q.x, q.y, q.w, ih}, panel);
    if (ui.r.imageReady(m))
        ui.image({q.x, q.y, q.w, ih}, m, {255, 255, 255, 255});
    else
        ui.text(Font::Body, 18, q.x + q.w / 2, q.y + ih / 2 - 10, "No picture of " + s->map, mute, 1);
    float y = q.y + ih + 16;
    ui.textFit(Font::Title, 26, q.x, y, q.w, s->name, hi);
    y += 40;
    auto fact = [&](float x, const char* l, const std::string& v, Color c) {
        ui.text(Font::Body, 16, x, y, l, mute);
        ui.textFit(Font::Strong, 19, x, y + 20, q.w / 4 - 8, v, c);
    };
    fact(q.x, "Map", s->map, hi);
    fact(q.x + q.w * 0.40f, "Mode", isLgServer(*s) ? "LG" : s->game, hi);
    fact(q.x + q.w * 0.70f, "Ping", std::to_string(s->ping), pingColor(s->ping));
    fact(q.x + q.w * 0.86f, "On it", strf("%d/%d", s->humans(), s->maxPlayers), hi);
    y += 60;
    auto pl = sh.browser->players(s->address);
    const float bottom = q.y + q.h - 100;
    const bool scored = std::any_of(pl.begin(), pl.end(), [](auto& p) { return p.score != 0; });
    ui.rule(q.x, y - 6, q.w);
    for (auto& p : pl) {
        if (y + 26 > bottom) break;
        ui.textFit(Font::Body, 18, q.x, y + 3, q.w - 110, p.name.empty() ? "connecting" : p.name,
            p.name.empty() ? mute : hi);
        ui.text(Font::Number, 18, q.x + q.w, y + 3, scored ? std::to_string(p.score) : p.seconds < 60 ? "new"
            : strf("%d min", int(p.seconds / 60)), dim, 2);
        y += 27;
    }
    if (pl.empty())
        ui.text(Font::Body, 18, q.x, y + 3, s->humans() ? "Asking who is on it..." : "Nobody is playing here.", mute);
    const bool full = s->humans() >= s->maxPlayers, waits = sh.waiting == s->address;
    if (full || waits) {
        if (ui.button({q.x, bottom + 8, q.w, 50}, waits ? "Stop waiting" : "Join when a slot is free",
            waits ? Ui::Secondary : Ui::Primary))
            sh.waitFor(waits ? "" : s->address);
    } else if (ui.button({q.x, bottom + 8, q.w, 50}, s->password ? "Join with password" : "Join server", Ui::Primary)) {
        if (s->password) {
            password_.clear();
            const std::string to = s->address;
            ask_ = {"Password", "", "Join", [this, to] { sh.con->set("password", password_); sh.connect(to); }, &password_};
            ui.editing = &password_;
            ui.pressed = false;
        } else
            sh.connect(s->address);
    }
    float x = q.x;
    const float ly = bottom + 74;
    if (ui.link(x, ly, favs_.count(s->address) ? "Remove favourite" : "Add to favourites")) favourite(s->address);
    if (ui.link(x, ly, "Copy address")) { sh.copy(s->address); ui.toast("Address copied"); }
    if (full && ui.link(x, ly, "Try anyway")) sh.connect(s->address);
}

void Menu::practicePane(Rect q) {   // a private game on this PC
    static std::vector<std::string> maps;
    if (maps.empty())
        for (std::string m : {"thunderstruck", "campgrounds", "aerowalk", "bloodrun", "toxicity"})
            if (sh.fs->exists("maps/" + m + ".bsp")) maps.push_back(m);
    if (std::find(maps.begin(), maps.end(), practiceMap_) == maps.end() && !maps.empty()) practiceMap_ = maps[0];
    ui.text(Font::Title, 26, q.x, q.y, "Play against bots", hi);
    float y = ui.paragraph(Font::Body, 17, q.x, q.y + 40, q.w,
        "A private game on this PC. Hitboxes can be shown here, and results stay out of your stats.", dim) + 18;
    auto row = [&](const char* l) { ui.text(Font::Body, 17, q.x, y, l, mute); y += 26; };
    row("Map");
    for (size_t i = 0; i < maps.size(); i++) {
        const Rect b{q.x, y, q.w, 32};
        const bool on = maps[i] == practiceMap_;
        if (on || ui.hot(b)) ui.box(b, on ? hi : panel);
        ui.text(Font::Strong, 18, q.x + 12, y + 6, maps[i], on ? ink : hi);
        if (ui.clicked(b)) { practiceMap_ = maps[i]; keepPlace(); }
        y += 32;
    }
    y += 20;
    row("Bots");
    if (const int c = ui.choice(q.x, y, {"1", "2", "3", "4", "5", "6", "7"}, practiceBots_ - 1, q.w); c >= 0) {
        practiceBots_ = c + 1;
        keepPlace();
    }
    y += 52;
    row("Skill");
    if (const int c = ui.choice(q.x, y, {"Easy", "Medium", "Hard", "Expert", "Brutal"}, practiceSkill_, q.w); c >= 0) {
        practiceSkill_ = c;
        keepPlace();
    }
    y += 52;
    row("Weapons");
    if (const int c = ui.choice(q.x, y, {"Lightning only", "All"}, lgOnly_ ? 0 : 1, q.w); c >= 0) {
        lgOnly_ = !c;
        keepPlace();
    }
    const bool go = ui.button({q.x, q.y + q.h - 92, q.w, 50}, "Start", Ui::Primary, !maps.empty());
    if (go || (ui.key == "ENTER" && !maps.empty())) {
        practice_ = false;
        sh.practice(practiceMap_, practiceBots_, practiceSkill_ + 1,
            lgOnly_);
    }
    float x = q.x;
    if (ui.link(x, q.y + q.h - 26, "Back to the server")) practice_ = false;
}

// ---- match -------------------------------------------------------------------------------------------------------
void Menu::matchPage(Rect q) {
    const auto& gs = sh.game->gamestate();
    const int gt = atoi(infoValue(gs.cs[0], "g_gametype").c_str());
    const bool teams = gt >= 3;
    auto say = [&](const std::string& c) { sh.live->command(c); sh.resume(); };
    auto keyFor = [&](const char* cmd) {
        for (auto& [k, v] : sh.con->binds) if (iequals(v, cmd)) return k;
        return std::string();
    };
    ui.textFit(Font::Title, 28, q.x, q.y, q.w - 20, infoValue(gs.cs[0], "sv_hostname"), hi);
    const float lw = 420;
    float y = q.y + 56;
    auto act = [&](const char* l, const std::string& cmd, const char* bound = nullptr, bool main = false) {
        const Rect b{q.x, y, lw, 42};
        const bool h = ui.hot(b);
        ui.box(b, main ? h ? mix(accent, {255, 255, 255, 255}, 0.25f) : accent : h ? hover : panel);
        ui.text(Font::Title, 20, q.x + 16, y + 10, l, main ? ink : hi);
        if (bound)
            if (const std::string k = keyFor(bound); !k.empty())
                ui.text(Font::Strong, 16, q.x + lw - 16, y + 12, k, main ? ink : mute, 2);
        y += 46;
        if (ui.clicked(b)) say(cmd);
    };
    auto title = [&](const char* l) { ui.text(Font::Body, 17, q.x, y, l, mute); y += 28; };
    title("Take part");
    if (teams) {
        act("Join, any team", "team a", nullptr, true);
        act("Join red", "team r");
        act("Join blue", "team b");
    } else
        act("Join the game", "team f", nullptr, true);
    act("Only watch", "team s");
    act("Ready", "readyup", "readyup");
    y += 18;
    title("Vote");
    {
        const float w = (lw - 8) / 2;
        if (ui.button({q.x, y, w, 42}, "Yes")) say("vote yes");
        if (ui.button({q.x + w + 8, y, w, 42}, "No")) say("vote no");
        y += 64;
    }
    title("Call a vote");
    act("Next map", "callvote nextmap");
    act("Restart this map", "callvote map_restart");
    if (teams) act("Shuffle the teams", "callvote shuffle");
    if (maps_.empty()) {
        for (auto& f : sh.fs->list("maps/", ".bsp")) maps_.push_back(f.substr(5, f.size() - 9));
        std::sort(maps_.begin(), maps_.end());
    }
    const bool enter = ui.field({q.x, y, lw, 42}, voteMap_, "Another map: type its name");
    y += 46;
    if (!voteMap_.empty()) {
        int n = 0;
        std::string first;
        for (auto& m : maps_)
            if (m.find(lower(voteMap_)) != m.npos && y + 32 < q.y + q.h && n < 8) {
                const Rect b{q.x, y, lw, 32};
                if (!n++) first = m;
                if (ui.hot(b)) ui.box(b, panel);
                ui.text(Font::Strong, 18, q.x + 16, y + 6, m, hi);
                if (ui.clicked(b)) {
                    voteMap_.clear();
                    say("callvote map " + m);
                    return;
                }
                y += 32;
            }
        if (enter) {
            const std::string m = first.empty() ? voteMap_ : first;
            voteMap_.clear();
            say("callvote map " + m);
            return;
        }
    }
    // everybody here, by team; a click follows them
    const float x0 = q.x + lw + 60, w = q.w - lw - 60;
    auto pl = sh.game->roster();
    ui.text(Font::Body, 16, x0 + 12, q.y + 62, strf("%d players", int(pl.size())), mute);
    ui.text(Font::Body, 16, x0 + w - 110, q.y + 62, "Score", mute, 2);
    ui.text(Font::Body, 16, x0 + w - 16, q.y + 62, "Ping", mute, 2);
    ui.rule(x0, q.y + 88, w);
    const Rect lv{x0, q.y + 90, w, q.h - 90};
    const float off = ui.scroll(lv, float(pl.size()) * 34, 502);
    ui.clip(lv);
    float ry = lv.y - off;
    for (auto& s : pl) {
        const Rect b{lv.x, ry, w - 10, 34};
        if (ui.hot(b) && !s.self) { ui.box(b, panel); ui.tooltip("Follow"); }
        const Color team = s.team == TEAM_RED ? bad : s.team == TEAM_BLUE ? blue : hi;
        ui.textFit(Font::Strong, 18, b.x + 12, ry + 7, w - 260, s.name,
            s.team == TEAM_SPEC ? mute : s.self ? accent : team);
        ui.text(Font::Number, 18, x0 + w - 110, ry + 7, s.team == TEAM_SPEC ? "watching" : std::to_string(s.score),
            s.team == TEAM_SPEC ? mute : hi, 2);
        if (s.ping >= 0) ui.text(Font::Number, 18, x0 + w - 16, ry + 7, std::to_string(s.ping), pingColor(s.ping), 2);
        if (!s.self && ui.clicked(b)) {
            ui.unclip();
            say(strf("follow %d", s.client));
            return;
        }
        ry += 34;
    }
    ui.unclip();
    hints({{"Esc", "back to the game"}});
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
    const float pw = 420, lw = q.w - pw - 40;
    const bool rec = var("cl_autoRecordDemo") == "1";
    ui.text(Font::Body, 18, q.x, q.y + 7, "Record every match", hi);
    if (ui.choice(q.x + 190, q.y, {"Off", "On"}, rec, 200, 34) >= 0) set("cl_autoRecordDemo", rec ? "0" : "1");
    float y = q.y + 54;
    if (demos_.empty()) {
        ui.text(Font::Body, 19, q.x, y + 10, "No recordings yet. Switch recording on and your matches appear here.",
            mute);
        return;
    }
    const float cm = q.x + 12, ct = q.x + lw * 0.40f, cw = q.x + lw * 0.55f, cs = q.x + lw - 20;
    ui.text(Font::Body, 16, cm, y, "Map", mute);
    ui.text(Font::Body, 16, ct, y, "Mode", mute);
    ui.text(Font::Body, 16, cw, y, "When", mute);
    ui.text(Font::Body, 16, cs, y, "Size", mute, 2);
    y += 28;
    ui.rule(q.x, y, lw);
    const Rect lv{q.x, y + 1, lw, q.y + q.h - y - 1};
    int si = 0;
    for (size_t i = 0; i < demos_.size(); i++) if (demos_[i].path == demoSel_) si = int(i);
    if (listKeys(si, int(demos_.size()), 504, 34, lv.h) || demoSel_.empty()) demoSel_ = demos_[size_t(si)].path;
    const float off = ui.scroll(lv, float(demos_.size()) * 34, 504);
    ui.clip(lv);
    for (size_t i = size_t(std::max(off / 34, 0.0f)); i < demos_.size(); i++) {
        const float ry = lv.y + float(i) * 34 - off;
        if (ry > lv.y + lv.h) break;
        auto& d = demos_[i];
        const Rect b{q.x, ry, lw - 10, 34};
        const bool on = int(i) == si;
        if (on || ui.hot(b)) ui.box(b, on ? hi : panel);
        ui.textFit(Font::Strong, 18, cm, ry + 7, ct - cm - 16, d.map, on ? ink : hi);
        ui.text(Font::Body, 18, ct, ry + 7, d.mode, on ? ink : dim);
        ui.text(Font::Body, 18, cw, ry + 7, ago(d.time), on ? ink : dim);
        ui.text(Font::Number, 18, cs, ry + 7, d.mb < 1 ? strf("%.0f KB", d.mb * 1024) : strf("%.1f MB", d.mb),
            on ? ink : dim, 2);
        if (ui.clicked(b)) {
            if (demoSel_ == d.path && ui.doubleClick) {
                ui.unclip();
                sh.playDemo(d.path);
                return;
            }
            demoSel_ = d.path;
        }
    }
    ui.unclip();
    const auto& d = demos_[size_t(si)];
    const Rect p{q.x + q.w - pw, q.y, pw, q.h};
    const float ih = std::round(pw * 9 / 16);
    const int m = d.installed ? levelshot(d.map) : -1;
    ui.box({p.x, p.y, pw, ih}, panel);
    if (ui.r.imageReady(m)) ui.image({p.x, p.y, pw, ih}, m, {255, 255, 255, 255});
    ui.textFit(Font::Title, 26, p.x, p.y + ih + 16, pw, d.map, hi);
    float ty = ui.paragraph(Font::Body, 17, p.x, p.y + ih + 54, pw, d.name, dim);
    if (!d.installed)
        ui.paragraph(Font::Body, 17, p.x, ty + 8, pw,
            "This map is not installed. Join it once with Quake Live so Steam downloads it.", warn);
    if (ui.button({p.x, p.y + p.h - 92, pw, 50}, "Watch", Ui::Primary) || (ui.key == "ENTER" && !ui.editing)) {
        sh.playDemo(d.path);
        return;
    }
    float lx = p.x;
    if (ui.link(lx, p.y + p.h - 26, "Open folder")) sh.openFolder(stdfs::path(d.path).parent_path().string());
    hints({
        {"Enter", "watch"},
        {"Space", "pause while watching"},
        {"N", "next frag"},
        {"P", "previous frag"},
        {"\u2190 \u2192", "5 seconds"},
        {"\u2191 \u2193", "speed"}
    });
}
