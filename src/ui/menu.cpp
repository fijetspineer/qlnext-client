// The frame of every page, and the front page.
#include "ui/menu.h"
using namespace theme;

// ---- where to go -------------------------------------------------------------------------------------------------
void Menu::open(Page p) {
    if (page != p) ui.age = 0;
    if (page != p && (p == Home || p == Match)) front_ = -1;   // the front page starts at its first line again
    page = p;
    ui.editing = nullptr;
    capture_.clear();
    find_.clear();
    colorVar_.clear();
    wears_.clear();
    placing_ = onlyChanged_ = false;
    name_.clear();
    spin_ = 0;
}

bool Menu::escape() {   // one step back, whatever is open
    if (ask_.go) { ask_ = {}; ui.editing = nullptr; return true; }
    if (ui.editing) { ui.editing = nullptr; return true; }
    if (placing_) { placing_ = false; return true; }
    if (!colorVar_.empty()) { colorVar_.clear(); return true; }
    if (!find_.empty()) { find_.clear(); return true; }
    if (sh.inGame ? page != Match : page != Home) { open(sh.inGame ? Match : Home); return true; }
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
    if (page == Match && !sh.inGame) page = Home;   // the front page is another one during a match
    if (page == Home && sh.inGame) page = Match;
    if ((page == People || page == Vote) && !sh.isLive) page = sh.inGame ? Match : Home;
    if (placing_) { ui.blocked = false; hudEditor(); return; }
    ui.blocked = bool(ask_.go);
    if (page == Play || page == Home) readServers();
    if (sh.inGame && window().w <= 0) {   // the game goes on behind it
        ui.box({0, 0, ui.W, ui.H}, {10, 9, 11, page == Match ? u8(120) : u8(196)});
        ui.grad({0, 0, ui.W * 0.6f, ui.H}, {10, 9, 11, 225}, {10, 9, 11, 0}, true);
    }
    const Rect bar{0, ui.H - 64, ui.W, 64};   // the message lies on top of the page and takes its own clicks
    const bool over = !notice.empty() && ui.hot(bar), was = ui.pressed;
    if (over) ui.pressed = false;
    switch (page) {
    case Play: playPage(); break;
    case Practice: practicePage(); break;
    case People: peoplePage(); break;
    case Vote: votePage(); break;
    case Stats: statsPage(); break;
    case Demos: demosPage(); break;
    case Profile: profilePage(); break;
    case Settings: settingsPage(); break;
    default: frontPage();
    }
    if (!notice.empty()) {
        ui.pressed = was;
        noticeBar();
    }
    if (ask_.go) question();
}

// ---- what every page has -------------------------------------------------------------------------------------------
int Menu::head(const std::string& name, const std::vector<std::string>& parts, int sel) {
    if (!sh.inGame && window().w <= 0) ui.grad({0, 0, ui.W, 220}, {10, 9, 11, 205}, {10, 9, 11, 0}, false);
    auto in = ui.enter(0, -34, 0);
    const float x = edge();
    ui.word(Font::Display, kTitle, x - 2, 108, name, hi);
    return parts.empty() ? -1 : ui.tabs(x, 140, parts, sel, kText, 34, ui.W - x * 2);
}

void Menu::keys(std::initializer_list<Key> l) {
    auto in = ui.enter(60, 0, 20);
    float x = edge();
    for (auto& k : l) if (k.can && *k.label && ui.prompt(x, ui.H - 62, k.key, k.label)) {
        const std::string n = k.key;
        ui.key = n == "Esc" ? "ESCAPE" : n == "Enter" ? "ENTER" : n == "Del" ? "DEL" : n;
        ui.pressed = false;
        if (n == "Esc") { ui.key.clear(); if (!escape() && sh.inGame) sh.resume(); }
    }
}

void Menu::pool(float x, float y) {
    for (int i = 0; i < 12; i++)   // fades to the left as well
        ui.grad({x - 180 + float(i) * 15, y, 15, ui.H - y}, {10, 9, 11, 0}, {10, 9, 11, u8(235 * (i + 1) / 13)}, false);
    ui.grad({x, y, ui.W - x, ui.H - y}, {10, 9, 11, 0}, {10, 9, 11, 235}, false);
}

void Menu::wing(float x) {
    ui.grad({x - 150, 0, 150, ui.H}, {13, 12, 14, 0}, {13, 12, 14, 226}, true);
    ui.box({x, 0, ui.W - x, ui.H}, {13, 12, 14, 226});
}

Rect Menu::aside() const {
    const float w = std::round(std::clamp(ui.W * 0.285f, 380.0f, 560.0f));
    return {ui.W - w - edge(), kHead, w, ui.H - kHead - kFoot};
}

bool Menu::primary(Rect q, const std::string& label, const std::string& key, bool enabled) {
    if (enabled && ui.hot(q)) charging_ = true;
    return ui.button(q, label, Ui::Primary, enabled, key);
}

float Menu::nameOf(Rect q, const std::string& name, float size) {
    std::string a = name, b;
    if (ui.width(Font::Strong, size, name) > q.w) {   // two lines, broken at a space
        size_t cut = a.npos;
        for (size_t i = a.find(' '); i != a.npos; i = a.find(' ', i + 1)) if (ui.width(Font::Strong, size, a.substr(0, i)) <= q.w) cut = i;
        if (cut != a.npos) { b = a.substr(cut + 1); a.resize(cut); }
    }
    float y = q.y;
    for (auto* l : {&a, &b}) if (!l->empty()) { ui.textFit(Font::Strong, size, q.x, y, q.w, *l, hi); y += size * 1.12f; }
    return y;
}

void Menu::logo(float x, float base, float size) {   // the Q in two colours, like the gate
    ui.word(Font::Display, size, x, base, "\uE001", red);
    ui.word(Font::Display, size, x, base, "\uE000" "LNEXT", hi);
}

void Menu::you() {
    auto in = ui.enter(80, 40, 0);
    const bool steam = sh.steam->ready();
    std::string nm = var("name").empty() ? sh.steam->personaName() : var("name");
    if (nm.empty()) nm = "Player";
    int playing = 0;
    if (sh.people) for (auto& f : sh.people->friends()) playing += f.playing;
    const std::string sub = !steam ? "Not on Steam" : playing ? strf("%d friend%s playing", playing, playing == 1 ? "" : "s") : "Friends";
    const float right = ui.W - edge(), y = 58, pic = 56, tw = std::min(std::max(ui.width(Font::Strong, kText, nm), ui.width(Font::Body, kNote, sub)), 280.0f);
    const Rect me{right - tw - pic - 34, y - 8, tw + pic + 42, pic + 16};
    const float t = ui.anim(9130, ui.hot(me) ? 1.0f : 0.0f, 30);
    if (t > 0.01f) ui.lean({me.x, me.y, me.w + 60, me.h}, a(red, int(255 * t)), -me.h * kSlope);
    face({right - pic, y, pic, pic}, steam ? sh.steam->steamId() : 0, model(), false);
    ui.textFit(Font::Strong, kText, right - pic - 16, y + 3, tw + 4, nm, hi, 2);
    ui.textFit(Font::Body, kNote, right - pic - 16, y + 31, tw + 4, sub, mix(playing ? good : dim, hi, t), 2);
    if (ui.clicked(me)) {
        open(steam ? Profile : Settings);
        if (steam) friend_ = 0;
        else tab = Player;
    }
}

void Menu::noticeBar() {
    const Rect bar{0, ui.H - 64, ui.W, 64};
    ui.box(bar, noticeBad ? red : hi);
    ui.textFit(Font::Strong, kText, edge(), bar.y + 18, bar.w - edge() * 2 - 160, notice, noticeBad ? hi : ink);
    const Rect x{ui.W - edge() - 110, bar.y + 12, 110, 40};
    const bool h = ui.hot(x);
    ui.text(Font::Strong, 20, x.x + 110, x.y + 8, "Close", noticeBad ? hi : ink, 2);
    if (h) ui.box({x.x + 110 - ui.width(Font::Strong, 20, "Close"), x.y + 34, ui.width(Font::Strong, 20, "Close"), 3}, noticeBad ? hi : red);
    if (ui.clicked(x)) notice.clear();
}

void Menu::question() {   // a band across the whole screen
    ui.blocked = false;
    const float k = ease(ui.anim(8800, 1, 40));
    ui.box({0, 0, ui.W, ui.H}, {6, 5, 7, u8(170 * k)});
    const bool more = ask_.field || !ask_.text.empty();
    const float h = more ? 340 : 270, y = std::round(ui.H * 0.5f - h / 2), x = edge(), w = std::min(ui.W - x * 2, 900.0f);
    ui.box({0, y, ui.W, h}, ink);
    ui.box({0, y, ui.W, 4}, red);
    float size = kTitle;
    while (size > 34 && ui.width(Font::Strong, size, ask_.title) > ui.W - x * 2) size -= 4;
    ui.textFit(Font::Strong, size * 0.8f, x, y + 48, ui.W - x * 2, ask_.title, hi);
    if (ask_.field) ui.field({x, y + 122, w, 54}, *ask_.field, "");
    else if (more) ui.paragraph(Font::Body, kText, x, y + 122, w, ask_.text, dim);
    const float by = y + h - 104;
    const bool yes = ui.button({x, by, 300, 64}, ask_.yes, Ui::Primary, true, "Enter") || ui.key == "ENTER", no = ui.button({x + 324, by, 260, 64}, "Cancel", Ui::Secondary, true, "Esc");
    ui.key.clear();
    if (no || yes) ui.editing = nullptr;
    if (no) ask_ = {};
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

// ---- the front page -------------------------------------------------------------------------------------------------
// Where you would most likely want to go: the server you were on last, then your favourites, then the best one for lightning.
const ServerInfo* Menu::bestServer() {
    auto fits = [&](const ServerInfo& s) { return s.humans() > 0 && s.humans() < s.maxPlayers && !s.password; };
    const ServerInfo* now = nullptr;
    for (auto& s : list_) if (s.address == best_ && fits(s)) now = &s;
    if (now && nowNs() - bestAt_ < 20000000000LL) return now;   // it does not change under your hand
    std::string last;
    { Lexer lx(var("ui_recent")); lx.next(last); }
    int least = 1 << 30;
    for (size_t k = 0; k < list_.size() && k < group_.size(); k++) {
        auto& s = list_[k];
        if (!fits(s)) continue;
        const int cost = (s.address == last ? 0 : favs_.count(s.address) ? 1000 : group_[k] & 1 ? 2000 : 9000) + s.ping / 30 * 400 - std::min(s.humans(), 12) * 40;
        if (cost < least) { least = cost; now = &s; }
    }
    best_ = now ? now->address : "";
    bestAt_ = nowNs();
    return now;
}

std::vector<Menu::Step> Menu::steps() {
    std::vector<Step> v;
    auto page1 = [this](Page p) { return [this, p] { open(p); }; };
    if (!sh.inGame) {
        if (const ServerInfo* s = bestServer())
            v.push_back({"Join", stripColors(s->name) + "\t" + s->map + "\t" + strf("%d / %d", s->humans(), s->maxPlayers) + "\t" + strf("%d ms", s->ping),
                [this, to = s->address] { sh.connect(to); }, s->map, 1});
        v.push_back({"Servers", "", page1(Play), v.empty() ? "" : v[0].picture, 1});
        v.push_back({"Practice", "", page1(Practice), practiceMap_, 1});
        v.push_back({"Stats", "", page1(Stats), "", 2});
        v.push_back({"Demos", "", page1(Demos), demos_.empty() ? "" : demos_[0].map, 1});
        v.push_back({"Settings", "", page1(Settings), "", 2});
        v.push_back({"Quit", "", [this] { sh.quit(); }, "", 3});
        return v;
    }
    v.push_back({"Resume", "", [this] { sh.resume(); }});
    if (!sh.isLive) {
        v.push_back({"Demos", "", page1(Demos)});
        v.push_back({"Settings", "", page1(Settings)});
        v.push_back({"Stop", "", [this] { sh.leave(); }});
        return v;
    }
    const auto& gs = sh.game->gamestate();
    const int gt = atoi(infoValue(gs.cs[0], "g_gametype").c_str());
    const bool teams = gt >= 3 && gt != 12;
    const PlayerState* ps = sh.game->playerState();
    const bool watching = !ps || ps->pm_type == PM_SPECTATOR || (ps->pm_flags & PMF_FOLLOW);
    const std::string& wu = gs.cs[CS_WARMUP];
    const bool ready = !watching && atoi(infoValue(wu, "time").empty() ? wu.c_str() : infoValue(wu, "time").c_str()) < 0;
    auto say = [this](const std::string& c) { return [this, c] { sh.live->command(c); sh.resume(); }; };
    if (ready) v.push_back({"Ready", "", say("readyup")});
    if (watching) v.push_back({"Play", "", say(teams ? "team a" : "team f")});
    if (watching && teams) { v.push_back({"Join Red", "", say("team r")}); v.push_back({"Join Blue", "", say("team b")}); }
    if (!watching) v.push_back({"Spectate", "", say("team s")});
    v.push_back({"Players", "", page1(People)});
    v.push_back({"Vote", "", page1(Vote)});
    v.push_back({"Settings", "", page1(Settings)});
    v.push_back({"Servers", "", page1(Play)});
    v.push_back({"Stats", "", page1(Stats)});
    v.push_back({"Leave", "", [this] { sh.leave(); }});
    return v;
}

// Large words, one below the other. The red bar comes in from the edge of the screen and lies under the one you are at, and
// the camera turns to what it is about.
void Menu::frontPage() {
    auto v = steps();
    const int n = int(v.size());
    const float x = edge(), size = n > 8 ? 46.0f : 54.0f, step = std::min(size * 1.40f, (ui.H - 330) / float(n + 1)), tall = 112;
    float y = ui.H - 128 - step * float(n);
    for (auto& s : v) if (!s.note.empty()) y -= tall - step + 14;
    if (front_ < 0 || front_ >= n) front_ = 0;
    if (!ui.editing && !ask_.go) {
        if (ui.key == "UPARROW") front_ = (front_ + n - 1) % n;
        if (ui.key == "DOWNARROW") front_ = (front_ + 1) % n;
        if (ui.key == "R" && !sh.inGame && !sh.browser->busy()) { best_.clear(); sh.exec("findservers"); }
    }
    if (!sh.inGame) logo(x - 3, 134, 92);
    else if (sh.isLive) {   // where you are
        auto in = ui.enter(0, -34, 0);
        const auto& gs = sh.game->gamestate();
        nameOf({x, 60, ui.W * 0.6f, 0}, stripColors(infoValue(gs.cs[0], "sv_hostname")), 40);
        ui.text(Font::Body, kText, x, 112, sh.game->mapName, dim);
    }
    auto facts = [&](const std::string& note) {   // which one, and what is going on there
        std::vector<std::string> f;
        for (size_t p = 0; p < note.size();) { const size_t e = std::min(note.find('\t', p), note.size()); f.push_back(note.substr(p, e - p)); p = e + 1; }
        if (!f.empty()) f[0] = ui.r.ellipsize(Font::Strong, kText * ui.s, f[0], std::min(ui.W * 0.24f, 420.0f) * ui.s);
        return f;
    };
    std::vector<Rect> at;
    float yy = y;
    for (auto& s : v) {
        const float h = s.note.empty() ? step : tall;
        at.push_back({0, yy, ui.W * 0.42f, h});
        yy += h + (s.note.empty() ? 0.0f : 14.0f);
    }
    for (int i = 0; i < n; i++) if (ui.moved && ui.hot(at[size_t(i)])) front_ = i;
    const Step& cur = v[size_t(front_)];
    shot_ = cur.shot;
    if (!cur.picture.empty()) picture_ = cur.picture;
    if (front_ == 0 && !cur.note.empty() && !sh.inGame) charging_ = ui.hot(at[0]);
    {   // the bar
        const Rect& q = at[size_t(front_)];
        float w = ui.width(Font::Display, size, cur.name), note = -22;
        for (auto& f : facts(cur.note)) note += ui.width(note < 0 ? Font::Strong : Font::Body, kText, f) + 22;
        if (!cur.note.empty()) w = std::max(w, note + 2);
        const float in = ease((ui.age - 40) / 260);
        Rect m = ui.glide(9000, {0, q.y + (cur.note.empty() ? 4.0f : 0.0f), (x + w + 54), q.h - (cur.note.empty() ? 8.0f : 0.0f)}, 24);
        m.w *= in;
        if (m.w > 4) ui.slab(m, ui.down && ui.hot(q) ? deepRed : red);
    }
    int go = -1;
    for (int i = 0; i < n; i++) {
        auto in = ui.enter(30 + 22 * float(i), -60, 0, 260);
        const Rect& q = at[size_t(i)];
        const Step& s = v[size_t(i)];
        const float k = ui.anim(9010 + i, i == front_ ? 1.0f : 0.0f, 30);
        ui.word(Font::Display, size, x + 8 * k, q.y + (s.note.empty() ? step * 0.5f + size * 0.35f : 58.0f), s.name, mix(a(hi, 205), hi, k));
        if (!s.note.empty()) {
            float px = x + 8 * k + 2;
            const auto f = facts(s.note);
            for (size_t c = 0; c < f.size(); c++) px += ui.text(c ? Font::Body : Font::Strong, kText, px, q.y + 71, f[c], mix(c ? dim : hi, hi, k)) + 22;
        }
        if (ui.clicked(q)) go = i;
    }
    if (ui.key == "ENTER" && !ask_.go) { ui.key.clear(); go = front_; }
    if (!sh.inGame) {
        you();
        if (std::string label; sh.update) {   // only while there is something new
            const bool can = sh.update(label, false);
            if (!label.empty()) {
                const float w = ui.width(Font::Title, 24, label) + 70;
                if (ui.button({ui.W - edge() - w, ui.H - 104, w, 52}, label, Ui::Primary, can)) sh.update(label, true);
            }
        }
        if (!sh.waiting.empty()) ui.text(Font::Strong, kText, ui.W - edge(), 150, "Waiting for a slot", hi, 2);
    }
    if (go >= 0) { ui.pressed = false; const auto f = v[size_t(go)].go; f(); }
}
