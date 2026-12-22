// Complete looks: map, players and crosshair colours that were picked to go together. None of them has a beam.
//
// What they have in common: the enemy stands apart from the walls in brightness, because that is what the eye follows
// when something moves, and nothing covers them. The hit colour is picked against the enemy and not the map, because
// that is what is behind the crosshair when you hit.
#include "ui/menu.h"
#include "game/looks.h"
#include <fstream>
using namespace theme;

// plain surfaces in three colours, lit softly
#define PLAIN(wall, floor, ceiling, sky) "r_picmip 10;r_vertexLight 1;r_bloom 0;r_mapOverBrightBits 1;" \
    "r_mapOverBrightCap 200;r_wallTint 1;r_floorTint 1;r_ceilingTint 1;r_sky 1;r_wallColor 0x" wall "ff;" \
    "r_floorColor 0x" floor "ff;r_ceilingColor 0x" ceiling "ff;r_skyColor 0x" sky "ff;"
#define EDGES(colour, strength, width) "r_edges " strength ";r_edgeColor 0x" colour "ff;r_edgeWidth " width ";"
#define FADE(colour, strength, distance) "r_fade " strength ";r_fadeColor 0x" colour "ff;r_fadeDistance " distance ";"
#define PATTERN(where, shape, colour, strength, size) "r_grid " where ";r_gridStyle " shape ";r_gridColor 0x" colour \
    "ff;r_gridStrength " strength ";r_gridSize " size ";"
#define OUTLINE(colour, width) "cg_enemyOutline " width ";cg_enemyOutlineColor 0x" colour "ff;"
#define GLOW(strength) "cg_enemyGlow " strength ";"
#define FLAT "cg_enemyStyle 1;"
#define MATTE "cg_enemyStyle 4;"
#define COMIC "cg_enemyStyle 5;"
#define RIM "cg_enemyStyle 6;"
#define METAL "cg_enemyStyle 3;"

// name, short, why, map, players, head, body, team, crosshair, hit
const std::vector<Preset> kPresets = {
    {"Night", "Slate walls, lime enemy",
        "Dark and even, so a bright enemy stands out. The faint floor lines let you feel your own speed.",
        PLAIN("56627e", "39415a", "2a3046", "141a2c") PATTERN("2", "0", "7f93c0", "0.16", "64")
        "r_worldSaturation 0.55;r_corners 0.35", GLOW("0.3"), 0xffffff, 0xa8ff1e, 0x3f6fd8, 0xffffff, 0xff5a1e},
    {"Ink", "White paper, black enemy",
        "After x76's beamless config, with every corner drawn in. Black on white is the strongest contrast there is.",
        PLAIN("e2e2e0", "c9c9c7", "d6d6d4", "f4f4f2") EDGES("101012", "0.85", "1.75") "r_corners 0.3;r_mapOverBrightCap 235;r_worldBrightness 1.15", FLAT, 0x0c0c0e,
        0x0c0c0e, 0x8f96a0, 0xff2a2a, 0x00c8ff},
    {"Sketch", "Pencil lines, vermilion enemy",
        "A drawing on warm paper. The lines show the room, and the only strong colour is the enemy.",
        PLAIN("efe6d4", "ddd2bb", "e6dcc8", "f6f0e2") EDGES("3a322a", "0.8", "1.5") "r_corners 0.25;r_mapOverBrightCap 235;r_worldBrightness 1.2",
        COMIC OUTLINE("1a1210", "2.5"), 0xff6a3a, 0xf0380f, 0x7f8c9a, 0x1a1a1a, 0x00e5ff},
    {"Comic", "Yellow with dots, blue enemy",
        "Printed dots, thick lines and three clean tones on the enemy.",
        PLAIN("f0c23c", "e8ad2c", "f4cf5e", "fbe9a8") EDGES("1a1408", "1", "2.5")
        PATTERN("1", "2", "d98a1a", "0.6", "24") "r_gridWidth 2.5;r_corners 0.2;r_mapOverBrightCap 235;r_worldBrightness 1.25", COMIC OUTLINE("08080c", "3.5"),
        0x5a78ff, 0x1f3bff, 0x9c8a5a, 0x141414, 0xffffff},
    {"Arctic", "Ice and mist, crimson enemy",
        "The map sinks into white mist with distance. Players do not, so far targets are easy to find.",
        PLAIN("c9dce8", "aac3d2", "bfd4e0", "eef6fa") FADE("eef6fa", "0.8", "1500") "r_corners 0.6;r_worldBrightness 1.15",
        MATTE OUTLINE("4a0814", "1.5"), 0xe8203c, 0xc4122f, 0x5f87a0, 0x10222e, 0xffe600},
    {"Candy", "Pink and mint, violet enemy",
        "Light and soft without glare. A deep violet stays dark against all of it.",
        PLAIN("f2bcd2", "bfe6d2", "f6d3e0", "d4ecff") "r_corners 0.45;r_mapOverBrightCap 235;r_worldBrightness 1.2", COMIC OUTLINE("ffffff", "2.5"), 0x7a3cf0,
        0x5a1fd0, 0x8f9fb0, 0x2a1040, 0xffe600},
    {"Sand", "Desert daylight, indigo enemy",
        "Bright like white walls, but softer. Distance turns into sky, corners stay clear.",
        PLAIN("d8bf94", "b4966a", "c9b08a", "a9cbdc") FADE("c4d6dc", "0.45", "2200") "r_corners 0.7",
        OUTLINE("0c0c3a", "1.5"), 0x1a1c8c, 0x2b2fd0, 0x5f8f3a, 0x1a1208, 0xffd21e},
    {"Clay", "Terracotta, deep teal enemy",
        "Looks like a clay model: soft light, no texture, and a shape you can read at once.",
        PLAIN("d08a62", "b06c48", "c07c56", "f0cdb0") FADE("f0cdb0", "0.35", "2600") "r_corners 0.8;r_worldBrightness 1.25", MATTE, 0x0a7f88,
        0x005a66, 0x8a6a58, 0x20120a, 0xffe600},
    {"Trainer", "Grey range, yellow enemy",
        "Like an aim trainer. Small crosses on every surface show distance and speed and stay out of the way.",
        PLAIN("6d7480", "4e545f", "5d636e", "7f8794") PATTERN("1", "1", "c4ccd8", "0.5", "64")
        "r_gridWidth 1.5;r_corners 0.6", FLAT OUTLINE("000000", "2"), 0xffe95a, 0xffc800, 0x8fa0b8, 0xffffff,
        0xff1f1f},
    {"Checkers", "Chequered floor, orange enemy",
        "The squares run past under you, so you always feel how fast you are.",
        PLAIN("596070", "8a90a0", "4a5060", "39404e") PATTERN("2", "3", "3c4250", "0.7", "64")
        "r_corners 0.5", OUTLINE("180a04", "2"), 0xffd0a0, 0xff5a1e, 0x9fb4d8, 0xffffff, 0x1f2cff},
    {"Signal", "Navy walls, yellow enemy",
        "Made for colour-blind players too: enemy, walls and hits also differ in how bright they are.",
        PLAIN("2a3f70", "1c2b4f", "141f3b", "0b1124") PATTERN("2", "0", "8fa8e0", "0.14", "64") "r_corners 0.5",
        GLOW("0.2"), 0xffffff, 0xffe600, 0x7d8db0, 0xffffff, 0x1f66ff},
    {"Blueprint", "White lines on blue, white enemy",
        "A plan of the map: every corner drawn, a fine grid, and one solid figure.",
        PLAIN("2458b0", "1b458c", "173a78", "0f2a5c") EDGES("e4f0ff", "0.95", "1.75")
        PATTERN("1", "0", "cfe2ff", "0.13", "64") "r_corners 0.2", FLAT, 0xffb01e, 0xffffff, 0x6fbcff, 0xffe14a,
        0xff1414},
    {"Deep sea", "Teal into darkness, orange enemy",
        "The map gets darker with distance and the enemy keeps glowing. Orange is the opposite of teal.",
        PLAIN("1f6470", "154852", "0f343c", "03121a") FADE("03121a", "0.85", "1500")
        PATTERN("2", "0", "7fd0d8", "0.12", "64") "r_corners 0.4", GLOW("0.35"), 0xffe0b0, 0xff7a1a, 0x8fb3ff,
        0xffffff, 0x1f2cff},
    {"Forest", "Green haze, pink enemy",
        "Pink is the furthest thing from green there is, and the haze lifts far targets off the walls.",
        PLAIN("28503a", "1c3a29", "16301f", "8fc2a0") FADE("7fb494", "0.55", "2600") "r_corners 0.6",
        OUTLINE("3a0420", "1.5"), 0xffc0e0, 0xff3d9a, 0x9fd0ff, 0xffffff, 0xe6ff2a},
    {"Plum", "Purple walls, cyan enemy",
        "Cyan is the enemy colour in four of x76's twelve configs. Here it comes without the glare of white walls.",
        PLAIN("5a3a64", "3e2848", "2e1d37", "2c0a24") PATTERN("2", "0", "c79ad6", "0.12", "64") "r_corners 0.4",
        GLOW("0.3"), 0xd0f7ff, 0x00d5ff, 0xb58cff, 0xffffff, 0xff2a2a},
    {"Sunset", "Dusk into orange, turquoise enemy",
        "Dark walls close by, a burning horizon far away. The enemy is the only cold colour.",
        PLAIN("54294a", "3a1c38", "30162f", "ff9a5a") FADE("ff8a4a", "0.7", "2400") "r_corners 0.5",
        OUTLINE("062a30", "1.5") GLOW("0.15"), 0xd8fffa, 0x25f0dc, 0xd89ad0, 0xffffff, 0xff1f3d},
    {"Vapor", "Violet and pink, white enemy",
        "Cyan floor lines running into a pink horizon.",
        PLAIN("33226e", "1f1450", "281a5c", "ff74b4") FADE("ff5fa2", "0.65", "2200")
        PATTERN("2", "0", "35e0ff", "0.6", "64") "r_corners 0.4", FLAT OUTLINE("12c4f0", "2"), 0xffffff, 0xf4f4ff,
        0xa08cff, 0xffe14a, 0xff1f3d},
    {"Blackout", "Nearly black, mint enemy",
        "For OLED screens and dark rooms. Thin grey lines are all you see of the map.",
        PLAIN("1a1c20", "111215", "0c0d0f", "000000") EDGES("aab4c4", "0.7", "1.5") "r_corners 0.4", GLOW("0.25"),
        0xffffff, 0x46ffb4, 0x7a6cff, 0xffffff, 0xff1f3d},
    {"Ember", "Ember lines, ice enemy",
        "Warm lines on cold dark walls, and an enemy in the opposite colour.",
        PLAIN("26282d", "191a1e", "141518", "0b0c0e") EDGES("ff7030", "1", "2") "r_corners 0.5", GLOW("0.3"),
        0xffffff, 0x8fe3ff, 0xb0a090, 0xffffff, 0xff1f1f},
    {"Gold", "Black and gold",
        "Fine gold lines and an enemy made of polished metal.",
        PLAIN("1b1e27", "12141b", "0f1117", "07080c") EDGES("e6b04a", "0.9", "1.5") "r_corners 0.5",
        METAL OUTLINE("ffe6a0", "1") GLOW("0.3"), 0xffe9b0, 0xffb81e, 0x9aa4b8, 0xffffff, 0xff1f3d},
    {"Eclipse", "Dark red, burning outline",
        "The enemy is a dark figure with a burning edge, so you always see exactly where the body ends.",
        PLAIN("3a171b", "270f12", "1f0c0e", "0c0405") FADE("0c0405", "0.7", "1600") "r_corners 0.5",
        RIM OUTLINE("ffb45a", "2") GLOW("0.6"), 0xff9a3c, 0xff7a1e, 0xa08088, 0xffffff, 0x00e5ff},
    {"Wireframe", "Green lines, amber enemy",
        "Nothing left of the map but its corners.",
        PLAIN("060807", "050606", "040505", "000000") EDGES("39ff88", "1", "1.75"), FLAT GLOW("0.3"), 0xffe2a0,
        0xffb000, 0x3fa0ff, 0xffffff, 0xff1f1f},
    {"Neon", "Glowing lines, pink enemy",
        "The showy one. Its bloom costs some fps.",
        PLAIN("180e30", "100a20", "0c0718", "1b0636") EDGES("00d8ff", "1", "2.5")
        PATTERN("2", "0", "00c8ff", "0.35", "128") "r_bloom 1;r_bloomStrength 0.7", GLOW("0.6"), 0xffe0f8, 0xff2bd6,
        0x3c7bff, 0xffffff, 0x2bff5a},
    {"Noir", "Black and white map, red enemy",
        "Every texture stays, but only the players have colour.",
        "r_textureQuality 2;r_bloom 0;r_worldSaturation 0;r_worldBrightness 0.6;r_contrast 1.1",
        OUTLINE("000000", "2.5"), 0xff9c8c, 0xff2a1e, 0x9aa0a8, 0xffffff, 0x00e5ff},
    {"Relic", "Old stone in teal, gold enemy",
        "The original textures, graded like a film: cold stone, warm players.",
        "r_textureQuality 2;r_bloom 0;r_worldSaturation 0.5;r_worldBrightness 0.75;r_wallTint 0.4;"
        "r_wallColor 0x2a7a88ff;r_floorTint 0.4;r_floorColor 0x1c5a68ff;r_ceilingTint 0.4;r_ceilingColor 0x1c5a68ff;"
        "r_sky 1;r_skyColor 0x0c2a34ff", MATTE OUTLINE("140a00", "2") "cg_enemyDetail 0.35", 0xffe2a0, 0xffb020,
        0x8fb0c0, 0xffffff, 0x1f2cff}
};

using Values = std::map<std::string, std::string>;

static std::string hex(u32 c) { return strf("0x%06xff", c); }

static void readCommands(const std::string& t, Values& v) {   // "name value;name value"
    for (size_t p = 0; p < t.size();) {
        const size_t e = std::min(t.find(';', p), t.size());
        if (auto a = Console::split(t.substr(p, e - p)); a.size() > 1) v[a[0]] = a[1];
        p = e + 1;
    }
}

// Every setting these parts of a preset stand for. All presets have the same ones, so nothing is left over from the
// last one.
Values presetValues(const Preset& p, int parts, const Console& con) {
    auto cvar = [&](const std::string& n) { return const_cast<Console&>(con).find(n); };
    Values v;
    if (parts & PRESET_MAP) {
        for (auto& n : lookVars()) v[n] = cvar(n)->def;
        v["ui_look"] = "";
        readCommands(p.map, v);
    }
    if (parts & PRESET_ENEMY) {
        for (std::string who : {"enemy", "team"}) {
            const bool en = who == "enemy";
            const std::string Who = en ? "Enemy" : "Team";
            // a model you picked stays; most people on x76 use Keel, so that is what the others get
            const std::string own = cvar("cg_force" + Who + "Model")->value;
            v["cg_force" + Who + "Model"] = own.empty() ? "keel" : own;
            v["cg_force" + Who + "Skin"] = "bright";
            v["cg_force" + Who + "WeaponColor"] = "1";
            v["cg_" + who + "Style"] = "2";
            v["cg_" + who + "HeadColor"] = hex(en ? p.head : p.team);
            v["cg_" + who + "UpperColor"] = v["cg_" + who + "LowerColor"] = hex(en ? p.body : p.team);
            v["cg_" + who + "GlowColor"] = "";
            for (auto n : {"Outline", "OutlineColor", "Glow", "Detail"})
                v["cg_" + who + n] = cvar("cg_" + who + n)->def;
        }
        v["cg_enemyGlowSize"] = "0.7";
        readCommands(p.players, v);
    }
    if (parts & PRESET_BEAM) {
        v["cg_beam"] = "7";
        v["cg_enemyBeam"] = "-1";
        v["cg_lightningImpact"] = "0";
    }
    if (parts & PRESET_CROSS) {
        v["cg_crosshairRGB"] = hex(p.cross);
        v["cg_crosshairHitStyle"] = "1";   // without a beam this is how you see a hit
        v["cg_crosshairHitRGB"] = v["cg_crosshairHitRGB2"] = hex(p.hit);
    }
    return v;
}

static const Preset* presetNamed(const std::string& n) {
    for (auto& p : kPresets) if (n == p.name) return &p;
    return nullptr;
}

// ---- the player's own look, which presets never overwrite --------------------------------------------------------
void Menu::readOwnLook() {
    if (ownRead_) return;
    ownRead_ = true;
    ConfigFile c;
    if (loadConfig(sh.home + "/own-look.cfg", *sh.con, c)) own_ = c.vars;
}

void Menu::keepOwnLook(int parts) {
    readOwnLook();
    for (auto& [k, v] : presetValues(kPresets[0], parts, *sh.con)) own_[lower(k)] = var(k);
    std::ofstream f(sh.home + "/own-look.cfg", std::ios::binary);
    f << "// How the game looked before a preset was picked. \"Your own look\" under Presets brings it back.\n";
    for (auto& [k, v] : own_) f << "seta " << k << " \"" << v << "\"\n";
    if (!f.flush()) ui.toast("Your own look could not be saved to disk", bad);
}

void Menu::restoreOwnLook(int parts) {
    readOwnLook();
    for (auto& [k, v] : presetValues(kPresets[0], parts, *sh.con)) {
        auto i = own_.find(lower(k));
        sh.con->set(k, i != own_.end() ? i->second : sh.con->find(k)->def);
    }
}

void Menu::usePreset(const Preset* p) {
    const int parts = sh.con->find("ui_presetParts")->i & PRESET_ALL;
    const bool own = var("ui_preset").empty();   // not when an older version left a name that is gone now
    if (p) {
        if (own) keepOwnLook(PRESET_ALL);
        for (auto& [k, v] : presetValues(*p, parts, *sh.con)) sh.con->set(k, v);
    } else if (!own)
        restoreOwnLook(parts);
    set("ui_preset", p ? p->name : "");
}

void Menu::togglePresetPart(int part) {
    const int now = sh.con->find("ui_presetParts")->i & PRESET_ALL;
    if (const Preset* p = presetNamed(var("ui_preset"))) {
        if (now & part)
            restoreOwnLook(part);
        else {
            keepOwnLook(part);
            for (auto& [k, v] : presetValues(*p, part, *sh.con)) sh.con->set(k, v);
        }
    }
    set("ui_presetParts", std::to_string(now ^ part));
}

// ---- page --------------------------------------------------------------------------------------------------------
// A look in the size of a stamp.
struct Stamp { Color wall, floor, line, head, body, rim, cross; };

template <class Get> static Stamp stampOf(Get get) {
    auto num = [&](const char* k) { return std::clamp(float(atof(get(k).c_str())), 0.0f, 4.0f); };
    auto rgb = [&](const char* k, Color none = {128, 128, 128, 255}) { return toColor(get(k), none); };
    auto surface = [&](const char* tint, const char* colour, Color art, Color white) {
        Color c = get("r_fullbright") == "1" ? white : art;
        c = mix(c, rgb(colour), std::min(num(tint), 1.0f));
        const u8 grey = u8(float(c.r) * 0.3f + float(c.g) * 0.59f + float(c.b) * 0.11f);
        c = mix({grey, grey, grey, 255}, c, std::min(num("r_worldSaturation"), 1.0f));
        const float b = std::min(num("r_worldBrightness"), 1.0f);
        return Color{u8(float(c.r) * b), u8(float(c.g) * b), u8(float(c.b) * b), 255};
    };
    Stamp s;
    s.wall = surface("r_wallTint", "r_wallColor", {134, 110, 86, 255}, {212, 212, 210, 255});
    s.floor = surface("r_floorTint", "r_floorColor", {94, 80, 66, 255}, {178, 178, 176, 255});
    if (const float f = num("r_fade"); f > 0) s.wall = mix(s.wall, rgb("r_fadeColor"), f * 0.45f);
    s.line = mix(s.wall, rgb("r_edgeColor"), num("r_edges"));
    s.head = rgb("cg_enemyHeadColor");
    s.body = rgb("cg_enemyUpperColor");
    if (get("cg_enemyStyle") == "6") s.head = s.body = mix(s.body, {0, 0, 0, 255}, 0.85f);
    s.rim = num("cg_enemyOutline") > 0 ? rgb("cg_enemyOutlineColor") : clear;
    s.cross = rgb("cg_crosshairRGB", {255, 255, 255, 255});
    return s;
}

static void stamp(Ui& ui, Rect q, const Stamp& p) {
    const float floor = q.y + q.h * 0.66f, x = q.x + q.w * 0.58f;
    ui.box({q.x, q.y, q.w, floor - q.y}, p.wall);
    ui.box({q.x, floor, q.w, q.y + q.h - floor}, p.floor);
    ui.box({q.x, floor - 1, q.w, 1.5f}, p.line);
    ui.box({q.x + q.w * 0.8f, q.y, 1.5f, floor - q.y}, p.line);
    auto figure = [&](float g, Color head, Color body) {   // g: grown by this much
        ui.box({x - 5 - g, q.y + 13 - g, 10 + g * 2, 13 + g * 2}, body, 2);
        ui.box({x - 5 - g, q.y + 25 - g, 4 + g * 2, 10 + g * 2}, body, 1);
        ui.box({x + 1 - g, q.y + 25 - g, 4 + g * 2, 10 + g * 2}, body, 1);
        ui.box({x - 3 - g, q.y + 6 - g, 6 + g * 2, 6 + g * 2}, head, 3 + g);
    };
    if (p.rim.a) figure(1.5f, p.rim, p.rim);
    figure(0, p.head, p.body);
    const float cx = q.x + q.w * 0.27f, cy = q.y + 17;
    ui.box({cx - 5, cy - 1, 10, 2}, p.cross);
    ui.box({cx - 1, cy - 5, 2, 10}, p.cross);
}

void Menu::presetsTab(Rect q, Rect help) {
    const Preset* now = presetNamed(var("ui_preset"));
    const int parts = sh.con->find("ui_presetParts")->i & PRESET_ALL;
    readOwnLook();
    // which parts to take over
    float x = q.x + 12 + ui.text(Font::Body, 18, q.x + 12, q.y + 6, "Take over", dim) + 16;
    static const std::pair<int, const char*> kParts[] = {
        {PRESET_MAP, "Map"},
        {PRESET_ENEMY, "Players"},
        {PRESET_BEAM, "No beams"},
        {PRESET_CROSS, "Crosshair colours"}
    };
    for (auto& [bit, label] : kParts) {
        const Rect b{x, q.y, ui.width(Font::Strong, 18, label) + 28, 32};
        const bool on = parts & bit;
        ui.box(b, on ? hi : ui.hot(b) ? hover : panel);
        ui.text(Font::Strong, 18, b.x + b.w / 2, b.y + 6, label, on ? ink : dim, 1);
        if (ui.hot(b)) ui.tooltip(on ? "Comes from the preset" : "Stays as you set it up");
        if (ui.clicked(b)) { togglePresetPart(bit); return; }
        x += b.w + 6;
    }
    bool edited = false;
    if (now) for (auto& [k, v] : presetValues(*now, parts, *sh.con)) edited |= !iequals(var(k), v);
    // your own look first, then the presets, in two columns
    const int n = int(kPresets.size()) + 1;
    const bool gone = !now && !var("ui_preset").empty();   // a preset that no longer exists
    int sel = now ? int(now - kPresets.data()) + 1 : gone ? -1 : 0, to = sel;
    auto pick = [&](int i) { usePreset(i ? &kPresets[size_t(i - 1)] : nullptr); };
    if (!ui.editing && !ask_.go) {
        const int from = std::max(sel, 0);
        if (ui.key == "RIGHTARROW") to = from + 1;
        if (ui.key == "LEFTARROW") to = from - 1;
        if (ui.key == "DOWNARROW" && from + 2 < n) to = from + 2;
        if (ui.key == "UPARROW" && from > 1) to = from - 2;
        if (ui.key == "HOME") to = 0;
        if (ui.key == "END") to = n - 1;
    }
    const float rh = 58, cw = std::floor((q.w - 14) / 2);
    const Rect lv{q.x, q.y + 46, q.w, q.h - 46};
    const float total = float((n + 1) / 2) * rh;
    if (to != sel) {
        to = std::clamp(to, 0, n - 1);
        if (to == sel) return;
        ui.reveal(506, float(to / 2) * rh, float(to / 2 + 1) * rh, lv.h);
        pick(to);
        return;
    }
    static std::vector<Stamp> stamps;
    if (stamps.empty())
        for (auto& p : kPresets) {
            const auto v = presetValues(p, PRESET_ALL, *sh.con);
            stamps.push_back(stampOf([&](const std::string& k) {
                auto i = v.find(k);
                return i == v.end() ? std::string() : i->second;
            }));
        }
    const float off = ui.scroll(lv, total, 506);
    ui.clip(lv);
    int hit = -1;
    for (int i = 0; i < n; i++) {
        const Rect b{q.x + float(i & 1) * (cw + 4), lv.y + float(i / 2) * rh - off, cw, rh - 4};
        if (b.y > lv.y + lv.h || b.y + rh < lv.y) continue;
        const bool on = i == sel;
        if (on || ui.hot(b)) ui.box(b, on ? hi : panel);
        stamp(ui, {b.x + 7, b.y + 6, 92, 42}, i ? stamps[size_t(i - 1)] : stampOf([&](const std::string& k) {
            auto o = own_.find(lower(k));
            return (now || gone) && o != own_.end() ? o->second : var(k);
        }));
        const Preset* p = i ? &kPresets[size_t(i - 1)] : nullptr;
        ui.text(Font::Strong, 19, b.x + 110, b.y + 6, p ? p->name : "Your own look", on ? ink : hi);
        ui.textFit(Font::Body, 16, b.x + 110, b.y + 28, b.w - 118,
            on && edited ? "Changed by you" : p ? p->about : "Everything as you set it up", on ? ink : mute);
        if (ui.clicked(b) && !on) hit = i;
    }
    ui.unclip();
    if (hit >= 0) { pick(hit); return; }
    // what is picked, in a sentence
    ui.box(help, bg);
    ui.rule(help.x, help.y, help.w);
    ui.text(Font::Title, 20, help.x + 20, help.y + 14, now ? now->name : gone ? "Pick a look" : "Your own look", hi);
    std::string t = now ? now->why : "Pick a preset to try it. This look is kept and one click brings it back.";
    if (gone) t = var("ui_preset") + " is no longer in the list. Pick another one, or go back to your own look.";
    if (edited) t = "You changed this preset. Picking another one drops the changes, unless you keep them.";
    if (now && !parts) t = "Nothing is taken over. Switch on a part above the list.";
    ui.paragraph(Font::Body, 17, help.x + 20, help.y + 44, help.w - 40, t, dim);
    if (edited) {
        float lx = help.x + help.w - 20;
        if (ui.link(lx, help.y + 14, "Reset", true)) usePreset(now);
        if (ui.link(lx, help.y + 14, "Keep as my own look", true)) {
            keepOwnLook(parts);
            set("ui_preset", "");
            ui.toast("This is your own look now");
        }
    }
}
