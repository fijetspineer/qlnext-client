// Where the parts of the HUD stand. Every part is drawn at its usual place and moved as a whole, so none of the drawing has
// to know about it. A move counts in 1080ths of the screen height and means the same at every resolution and HUD scale.
#include "game/cgame.h"
#include <tuple>
using namespace theme;

const HudPartInfo kHudParts[HUD_PARTS] = {
    {"health", "Health", false},
    {"armor", "Armour", false},
    {"damage", "Damage", false},
    {"accuracy", "Accuracy", false},
    {"weapon", "Ammo", false},
    {"weapons", "Weapon Bar", false},
    {"speed", "Speedometer", false},
    {"keys", "Key Overlay", false},
    {"match", "Scoreboard Bar", false},
    {"perf", "FPS Counter", false},
    {"net", "Network Graph", false},
    {"team", "Team Overlay", true},
    {"chat", "Chat", true},
    {"feed", "Kill Feed", true},
    {"streak", "Hit Streak", true},
    {"summary", "Fight Summary", true},
    {"name", "Player Name", true},
    {"attacker", "Last Attacker", true},
    {"center", "Frag Message", true},
    {"notice", "Match Message", true},
    {"vote", "Vote", true},
    {"medals", "Medals", true},
    {"pickup", "Item Pickup", true},
    {"powerups", "Power-ups", true},
    {"item", "Held Item", true},
    {"weaponacc", "Weapon Accuracy", true},
    {"watch", "Spectator Note", true}
};

static const char* movesOf(const Console& con) { return con.find("cg_hudStyle")->i ? "cg_hudPlaces" : "cg_hudPlacesSimple"; }

void ClientGame::layHud(int canvas, Vec2 unit) {
    canvas_ = canvas;
    unit_ = unit;
    origin_ = {u_.ox, u_.oy};
    u_.extent = nullptr;
    if (movesRev_ == con_.revision) return;
    movesRev_ = con_.revision;
    moves_ = {};
    const auto a = Console::split(con_.find(movesOf(con_))->value);   // name x y name x y
    for (size_t i = 0; i + 2 < a.size(); i += 3)
        for (size_t p = 0; p < HUD_PARTS; p++)
            if (a[i] == kHudParts[p].key)
                moves_[p] = {std::clamp(float(atof(a[i + 1].c_str())), -8000.0f, 8000.0f),
                    std::clamp(float(atof(a[i + 2].c_str())), -8000.0f, 8000.0f)};
}

void ClientGame::hudKeep() {
    std::string s;
    for (size_t p = 0; p < HUD_PARTS; p++)
        if (const Vec2 m = moves_[p]; m.x || m.y)
            s += (s.empty() ? "" : " ") + std::string(kHudParts[p].key) + " " + trimmed(m.x, 1) + " " + trimmed(m.y, 1);
    con_.set(movesOf(con_), s);
}

// On the full HUD armour is the other half of the health bar and goes with it until it gets a place of its own.
Vec2 ClientGame::moveOf(int part) const {
    const Vec2 m = moves_[size_t(part)];
    return part == HUD_ARMOR && !m.x && !m.y && con_.find("cg_hudStyle")->i ? moves_[HUD_HEALTH] : m;
}

Vec2 ClientGame::hudShift(int part) const {
    const Vec2 m = moveOf(part);
    if (!m.x && !m.y) return {};
    const Rect& b = boxes_[canvas_][size_t(part)];
    auto keep = [&](float d, float from, float size, float all) {   // what it covered last time stays on the screen
        return std::round(size <= 0 || size > all ? d : std::clamp(d, -from * u_.s, (all - from - size) * u_.s));
    };
    return {keep(m.x * unit_.x, b.x, b.w, u_.W), keep(m.y * unit_.y, b.y, b.h, u_.H)};
}

void ClientGame::part(HudPart p) {
    if (u_.extent) {
        if (extent_.w > 0) {
            boxes_[canvas_][size_t(part_)] = extent_;
            seen_[size_t(part_)] = true;
        }
        u_.extent = nullptr;
    }
    u_.ox = origin_.x;
    u_.oy = origin_.y;
    if (p == HUD_PARTS) return;
    const Vec2 m = moveOf(p);
    if (!m.x && !m.y && canvas_ != 2) return;
    part_ = p;
    extent_ = {0, 0, -1, -1};
    u_.extent = &extent_;
    const Vec2 d = hudShift(p);
    u_.ox += d.x;
    u_.oy += d.y;
}

std::vector<ClientGame::HudSpot> ClientGame::hudEditor(bool classic) {
    seen_ = {};
    hudSample({0, 0, float(r_.width()), float(r_.height())}, 2, classic);
    std::vector<HudSpot> v;
    for (int p = 0; p < HUD_PARTS; p++) {
        if (!seen_[size_t(p)]) continue;
        const Rect& b = boxes_[2][size_t(p)];
        const Vec2 d = hudShift(p);
        const Rect home{b.x * u_.s, b.y * u_.s, b.w * u_.s, b.h * u_.s};
        v.push_back({p, {home.x + d.x, home.y + d.y, home.w, home.h}, home});
    }
    return v;
}

// Everything listed keeps its value beyond the life of this.
template <class... T> struct Borrow {
    std::tuple<T...> was;
    std::tuple<T&...> at;
    explicit Borrow(T&... v) : was(v...), at(v...) {}
    ~Borrow() { at = std::move(was); }
};

// Made-up values, so every part can be judged while it is being set up. canvas 1: into a part of the screen, where a short
// fight goes on. 2: the whole screen, standing still, and also what is only there for a moment.
void ClientGame::hudSample(Rect px, int canvas, bool classic) {
    const bool simple = !con_.find("cg_hudStyle")->i, whole = canvas == 2;
    Borrow keep(pred_, fights.now, fights.last, fights.recent, fights.lastEnd, fights.streak, obits_, hurtAt_, hurtDirAt_, hurtYaw_,
        lgHud_, net, health_, armor_, vitalsOf_, armorSeen_, clients_[0], clients_[1], match_, lag_, lines_, plums_, center_,
        centerTime_, pickup_, pickupIcon_, pickupTime_, acc_, accAt_, showAcc, showChat, crossClient_, crossTime_, speeds_, hurtBy_,
        hurtByAt_, hurtEvent_, hurtOf_, streakAt_, asIf_, gs_.cs[CS_VOTE_TIME], gs_.cs[CS_VOTE_STRING], gs_.cs[CS_VOTE_YES], gs_.cs[CS_VOTE_NO]);
    const double t = now_;
    pred_ = {};
    pred_.pm_type = PM_NORMAL;
    // a short fight over and over: a beam, two pickups, a rocket
    const int mode = con_.find("ui_hud")->i;
    const double at = whole ? 2400 : std::fmod(t, 8000.0);
    const bool plates = whole ? classic || simple : mode == 2 || (mode == 0 && std::fmod(t, 16000.0) >= 8000);
    int hits = 0;
    for (int i = 0; i < 44 && 1200 + i * 50 < at; i++) hits += i % 5 != 2 && i % 7 != 3;
    int hp = plates ? 125 - hits * 2 : 200 - hits * 6, ar = plates ? std::max(150 - hits * 4, 0) : 0;
    if (at > 4400) hp += 25;
    if (at > 5000) hp += 50;
    if (at > 6200) { hp -= plates ? 90 : 80; ar = std::max(ar - 40, 0); }
    pred_.stats[STAT_HEALTH] = std::max(hp, 18);
    pred_.stats[STAT_ARMOR] = ar;
    health_ = pvHealth_;
    armor_ = pvArmor_;
    vitalsOf_ = pred_.clientNum;
    armorSeen_ = plates;
    pred_.stats[STAT_WEAPONS] = 1 << WP_GAUNTLET | 1 << WP_MACHINEGUN | 1 << WP_LIGHTNING | 1 << WP_ROCKET | 1 << WP_RAILGUN;
    pred_.weapon = WP_LIGHTNING;
    pred_.ammo[WP_LIGHTNING] = 96;
    pred_.ammo[WP_ROCKET] = 12;
    pred_.ammo[WP_RAILGUN] = 5;
    pred_.ammo[WP_MACHINEGUN] = 100;
    pred_.velocity = {320, 60, 0};
    pred_.speed = 320;
    pred_.rightmove = 127;
    pred_.persistant[PERS_SCORE] = 7;
    clients_[0].valid = true;
    clients_[0].name = con_.find("name") && !con_.find("name")->value.empty() ? con_.find("name")->value : "You";
    clients_[1] = clients_[0];
    clients_[1].name = "Rival";
    asIf_ = 1;
    fights.last = LgFight{};
    fights.last.opponent = "^2Rival";
    fights.last.shots = 118;
    fights.last.hits = 56;
    fights.last.dealt = 336;
    fights.last.taken = 210;
    fights.last.streak = 14;
    fights.last.won = 1;
    fights.lastEnd = int(t) - 1000;
    fights.streak = 9;
    streakAt_ = t;
    fights.recent.clear();
    for (int i = 0; i < 40; i++) fights.recent.push_back(i % 5 != 2 && i % 7 != 3);
    obits_ = {
        {"^2Rival", clients_[0].name, WP_ROCKET, t - 1500, hi, hi, true, false},
        {clients_[0].name, "^2Rival", WP_LIGHTNING, t - 1000, hi, hi, true, true}
    };
    hurtAt_ = -1e9;
    hurtYaw_ = 60;
    hurtDirAt_ = t - 100;
    hurtBy_ = 1;
    hurtOf_ = pred_.clientNum;
    hurtByAt_ = t;
    hurtEvent_ = pred_.damageEvent;
    net.live = true;
    net.ping = 42;
    net.loss = 0;
    lag_.clear();
    for (int i = 0; i < 118; i++) lag_.push_back({48 + int(24 * std::sin(float(i) * 0.12f)), 0});
    speeds_.clear();
    for (int i = 0; i < 200; i++) speeds_.push_back(320 + 60 * std::sin(float(i) * 0.09f) + 90 * std::sin(float(i) * 0.031f));
    match_.fraglimit = 50;
    match_.timelimit = 0;
    match_.pause = match_.warm = 0;
    match_.medals.clear();
    lines_ = {{"^2Rival^7: gg", t - 1000, true}};
    plums_.clear();
    center_.clear();
    pickupTime_ = -1e9;
    showChat = showAcc = false;
    gs_.cs[CS_VOTE_STRING].clear();
    if (whole) {
        pred_.pm_flags |= PMF_FOLLOW;
        center_ = "You fragged Rival";
        centerTime_ = t - 500;
        match_.warm = int(t) + 4900;
        match_.medals.push_back({r_.registerMaterial("menu/medals/medal_impressive", Surface::Ui), 1, t - 500});
        crossClient_ = 1;
        crossTime_ = t;
        gs_.cs[CS_VOTE_TIME] = std::to_string(int(t));
        gs_.cs[CS_VOTE_STRING] = "map thunderstruck";
        gs_.cs[CS_VOTE_YES] = "3";
        gs_.cs[CS_VOTE_NO] = "1";
        showAcc = true;
        accAt_ = t;
        acc_ = {};
        acc_[WP_LIGHTNING] = 47;
        acc_[WP_ROCKET] = 35;
        if (plates && !simple) {
            pred_.powerups[4] = int(t) + 20000;
            for (int i = 1; i < kNumItems; i++) {
                const std::string n = kItems[i].cls;
                if (n == "holdable_medkit") pred_.stats[STAT_HOLDABLE_ITEM] = i;
                if (n == "item_health_mega") { pickup_ = kItems[i].name; pickupIcon_ = itemIcons_[i]; }
            }
            pickupTime_ = t - 500;
        }
    }
    hudColors();
    lgHud_ = whole ? !plates : mode != 2;
    const float scale = std::clamp(con_.find("cg_hudScale")->f, 0.5f, 2.0f), tall = float(r_.height());
    u_.begin(16, whole ? scale : 1);
    u_.r.clip(px.x, px.y, px.w, px.h);
    // the whole width of a screen has to fit into this part of it
    if (!whole) u_.window(px, px.w / 1240 * scale);
    layHud(canvas, {px.w / float(r_.width()) * tall / 1080, px.h / 1080});
    if (whole) hudCrosshair(t);
    if (simple) {
        if (whole) hudSimpleName(t);
        hudSimple(t, true);
        hudSimpleMessages(t);
    } else {
        if (whole) hudName(t);
        if (con_.find("cg_hudVitals")->i < 3) hudVitals(t);
        if (con_.find("cg_hudTop")->i) hudMatch(t);
        hudFight(t);
        part(HUD_PARTS);
        if (whole) hudNotices(t);
        hudMessages(t);
        hudPerf();
        if (!whole && con_.find("cg_streakCounter")->i)
            u_.text(Font::Number, 28, u_.W / 2 + 40, u_.H / 2 - 16, "9", mix(col("cg_hudColor", hi), col("cg_hudAccent", accent), 0.5f));
    }
    hudSpeed(t);
    if (whole) {
        hudTeam(t);
        hudAccuracy(t);
        part(HUD_PARTS);
    }
    u_.r.unclip();
    if (!whole) u_.window({0, 0, float(r_.width()), tall}, u_.s);
    pvHealth_ = health_;
    pvArmor_ = armor_;
}
