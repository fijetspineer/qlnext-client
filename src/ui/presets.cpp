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
// materials on the walls, floors and ceilings and a painted sky; bright is how light the map is
#define LAID(wall, floor, ceiling, sky, bright, colour) "r_picmip 10;r_vertexLight 0;r_bloom 0;r_mapOverBrightCap 215;r_wallMaterial " wall \
    ";r_floorMaterial " floor ";r_ceilingMaterial " ceiling ";r_sky " sky ";r_worldBrightness " bright ";r_worldSaturation " colour ";"
#define TINT(amount, wall, floor, ceiling) "r_wallTint " amount ";r_floorTint " amount ";r_ceilingTint " amount ";r_wallColor 0x" wall \
    "ff;r_floorColor 0x" floor "ff;r_ceilingColor 0x" ceiling "ff;"
#define OF(style) "cg_enemyStyle " style ";"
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
        "r_worldSaturation 0.55;r_corners 0.35", "", 0xffffff, 0xa8ff1e, 0x3f6fd8, 0xffffff, 0xff5a1e},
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
        "", 0xffffff, 0xffe600, 0x7d8db0, 0xffffff, 0x1f66ff},
    {"Blueprint", "White lines on blue, white enemy",
        "A plan of the map: every corner drawn, a fine grid, and one solid figure.",
        PLAIN("2458b0", "1b458c", "173a78", "0f2a5c") EDGES("e4f0ff", "0.95", "1.75")
        PATTERN("1", "0", "cfe2ff", "0.13", "64") "r_corners 0.2", FLAT, 0xffb01e, 0xffffff, 0x6fbcff, 0xffe14a,
        0xff1414},
    {"Deep sea", "Teal into darkness, orange enemy",
        "The map gets darker with distance and the enemy stays bright. Orange is the opposite of teal.",
        PLAIN("1f6470", "154852", "0f343c", "03121a") FADE("03121a", "0.85", "1500")
        PATTERN("2", "0", "7fd0d8", "0.12", "64") "r_corners 0.4", "", 0xffe0b0, 0xff7a1a, 0x8fb3ff,
        0xffffff, 0x1f2cff},
    {"Forest", "Green haze, pink enemy",
        "Pink is the furthest thing from green there is, and the haze lifts far targets off the walls.",
        PLAIN("28503a", "1c3a29", "16301f", "8fc2a0") FADE("7fb494", "0.55", "2600") "r_corners 0.6",
        OUTLINE("3a0420", "1.5"), 0xffc0e0, 0xff3d9a, 0x9fd0ff, 0xffffff, 0xe6ff2a},
    {"Plum", "Purple walls, cyan enemy",
        "Cyan is the enemy colour in four of x76's twelve configs. Here it comes without the glare of white walls.",
        PLAIN("5a3a64", "3e2848", "2e1d37", "2c0a24") PATTERN("2", "0", "c79ad6", "0.12", "64") "r_corners 0.4",
        "", 0xd0f7ff, 0x00d5ff, 0xb58cff, 0xffffff, 0xff2a2a},
    {"Sunset", "Dusk into orange, turquoise enemy",
        "Dark walls close by, a burning horizon far away. The enemy is the only cold colour.",
        PLAIN("54294a", "3a1c38", "30162f", "ff9a5a") FADE("ff8a4a", "0.7", "2400") "r_corners 0.5",
        OUTLINE("062a30", "1.5"), 0xd8fffa, 0x25f0dc, 0xd89ad0, 0xffffff, 0xff1f3d},
    {"Vapor", "Violet and pink, white enemy",
        "Cyan floor lines running into a pink horizon.",
        PLAIN("33226e", "1f1450", "281a5c", "ff74b4") FADE("ff5fa2", "0.65", "2200")
        PATTERN("2", "0", "35e0ff", "0.6", "64") "r_corners 0.4", FLAT OUTLINE("12c4f0", "2"), 0xffffff, 0xf4f4ff,
        0xa08cff, 0xffe14a, 0xff1f3d},
    {"Blackout", "Nearly black, mint enemy",
        "For OLED screens and dark rooms. Thin grey lines are all you see of the map.",
        PLAIN("1a1c20", "111215", "0c0d0f", "000000") EDGES("aab4c4", "0.7", "1.5") "r_corners 0.4", "",
        0xffffff, 0x46ffb4, 0x7a6cff, 0xffffff, 0xff1f3d},
    {"Ember", "Ember lines, ice enemy",
        "Warm lines on cold dark walls, and an enemy in the opposite colour.",
        PLAIN("26282d", "191a1e", "141518", "0b0c0e") EDGES("ff7030", "1", "2") "r_corners 0.5", "",
        0xffffff, 0x8fe3ff, 0xb0a090, 0xffffff, 0xff1f1f},
    {"Gold", "Black and gold",
        "Fine gold lines and an enemy made of polished metal.",
        PLAIN("1b1e27", "12141b", "0f1117", "07080c") EDGES("e6b04a", "0.9", "1.5") "r_corners 0.5",
        METAL OUTLINE("ffe6a0", "1"), 0xffe9b0, 0xffb81e, 0x9aa4b8, 0xffffff, 0xff1f3d},
    {"Eclipse", "Dark red, burning outline",
        "The enemy is a dark figure with a burning edge, so you always see exactly where the body ends.",
        PLAIN("3a171b", "270f12", "1f0c0e", "0c0405") FADE("0c0405", "0.7", "1600") "r_corners 0.5",
        RIM OUTLINE("ffb45a", "2"), 0xff9a3c, 0xff7a1e, 0xa08088, 0xffffff, 0x00e5ff},
    {"Wireframe", "Green lines, amber enemy",
        "Nothing left of the map but its corners.",
        PLAIN("060807", "050606", "040505", "000000") EDGES("39ff88", "1", "1.75"), FLAT, 0xffe2a0,
        0xffb000, 0x3fa0ff, 0xffffff, 0xff1f1f},
    {"Neon", "Bright cyan lines, pink enemy",
        "Bright lines on black, and an enemy you cannot overlook.",
        PLAIN("180e30", "100a20", "0c0718", "1b0636") EDGES("00d8ff", "1", "2.5")
        PATTERN("2", "0", "00c8ff", "0.35", "128"), "", 0xffe0f8, 0xff2bd6,
        0x3c7bff, 0xffffff, 0x2bff5a},
    {"Noir", "Black and white map, red enemy",
        "Every texture stays, but only the players have colour.",
        "r_textureQuality 1;r_bloom 0;r_worldSaturation 0;r_worldBrightness 0.6;r_contrast 1.1",
        OUTLINE("000000", "2.5"), 0xff9c8c, 0xff2a1e, 0x9aa0a8, 0xffffff, 0x00e5ff},
    {"Relic", "Old stone in teal, gold enemy",
        "The original textures, graded like a film: cold stone, warm players.",
        "r_textureQuality 1;r_bloom 0;r_worldSaturation 0.5;r_worldBrightness 0.75;r_wallTint 0.4;"
        "r_wallColor 0x2a7a88ff;r_floorTint 0.4;r_floorColor 0x1c5a68ff;r_ceilingTint 0.4;r_ceilingColor 0x1c5a68ff;"
        "r_sky 1;r_skyColor 0x0c2a34ff", MATTE OUTLINE("140a00", "2") "cg_enemyDetail 0.35", 0xffe2a0, 0xffb020,
        0x8fb0c0, 0xffffff, 0x1f2cff},
    {"Event Horizon", "Dark steel, black hole, cyan enemy",
        "Bare dark metal under a black hole. Cyan is the one colour that is nowhere else.",
        LAID("17", "19", "12", "11", "0.8", "0.4") TINT("0.75", "4a4e58", "3a3d46", "3a3d46") "r_materialRelief 0.8",
        OF("2"), 0xe8ffff, 0x18e0ff, 0x9a90b8, 0xffffff, 0xff2a2a},
    {"Glacier", "Ice under northern lights, crimson enemy",
        "Cold walls and a green sky. Red is as far away from both as it gets.",
        LAID("15", "15", "15", "8", "1.15", "1.1"), OF("12") OUTLINE("2a0408", "1.5"), 0xff4a52, 0xe0142c, 0x5f9ab0, 0x0c1a24, 0xffe600},
    {"Monastery", "Old stone at golden hour, violet enemy",
        "Cut stone, cobbles and a low sun behind warm clouds.",
        LAID("4", "5", "10", "3", "1.05", "0.85"), OF("9") OUTLINE("f4e8ff", "1.5"), 0xa060ff, 0x7a22f0, 0x8a9a78, 0x1a1020, 0x00f0ff},
    {"Orbit", "White panels, ringed planet, orange enemy",
        "A clean station high over a gas giant.",
        LAID("17", "7", "17", "10", "0.95", "0.4") TINT("0.8", "b8bec8", "9aa2b0", "a8afba") "r_materialRelief 0.7", OF("18") OUTLINE("1a0a00", "2"),
        0xff9a3c, 0xff5a0a, 0x5a7ab8, 0x141820, 0x00c8ff},
    {"Observatory", "Dark marble under the Milky Way, gold enemy",
        "Black stone with fine veins and a quiet night sky.",
        LAID("8", "8", "8", "7", "0.95", "0.7") TINT("0.85", "3c4458", "2e3444", "2e3444"), OF("3") OUTLINE("ffe6a0", "1"), 0xffe9b0, 0xffb81e,
        0x8a94b0, 0xffffff, 0xff1f3d},
    {"Red Dust", "Sandstone, red planet, turquoise enemy",
        "Everything is warm here except for the one you are looking for.",
        LAID("16", "22", "16", "13", "0.95", "0.9"), OF("13"), 0xc8fff4, 0x18e8d0, 0xd0a080, 0xffffff, 0xff1f5a},
    {"Foundry", "Bolted plates in a storm, yellow enemy",
        "Plates, rivets and heavy clouds. The enemy is painted like a warning sign.",
        LAID("11", "19", "14", "4", "0.95", "0.4"), OF("7") OUTLINE("0a0a0a", "2"), 0xfff04a, 0xffc400, 0x7890a8, 0xffffff, 0xff2a2a},
    {"Supernova", "Slate in front of a nebula, lime enemy",
        "The sky has all the colour, the room has none, and the enemy glows out of it.",
        LAID("22", "22", "1", "9", "1", "0.4"), OF("2"), 0xf4ffd0, 0xa8ff1e, 0x9a80d8, 0xffffff, 0xff3a1e},
    {"Totality", "Black slate, solar eclipse, white enemy",
        "The moon covers the sun, and the enemy is what still shines.",
        LAID("1", "22", "1", "12", "0.9", "0.5") TINT("0.7", "3a3440", "2c2832", "2c2832"), OF("22") OUTLINE("0a0608", "1.5"), 0xffb060, 0xff7a20,
        0x807898, 0xffffff, 0x00e5ff},
    {"Survey", "Map lines, studio light, red enemy",
        "Quiet lines on paper that show your speed, and a drawing of an enemy.",
        LAID("20", "20", "2", "14", "0.95", "0.6") "r_skyColor 0xb8c0c8ff;r_corners 0.3;r_materialSize 2.2", OF("15"), 0xff4030, 0xf01810, 0x7a8a98, 0x101418, 0x00b8ff}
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
            for (auto part : {"Arms", "Hands", "Feet"}) v["cg_" + who + part + "Color"] = "";   // like body and legs
            v["cg_" + who + "HeadColor"] = hex(en ? p.head : p.team);
            v["cg_" + who + "UpperColor"] = v["cg_" + who + "LowerColor"] = hex(en ? p.body : p.team);
            for (auto n : {"Outline", "OutlineColor", "Detail"})
                v["cg_" + who + n] = cvar("cg_" + who + n)->def;
        }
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
        v["cg_crosshairHitRGB"] = hex(p.hit);
    }
    return v;
}

static const Preset* presetNamed(const std::string& n) {
    for (auto& p : kPresets) if (n == p.name) return &p;
    return nullptr;
}

// ---- the player's own look, which presets never overwrite --------------------------------------------------------
void Menu::keepOwnLook(int parts) {
    for (auto& [k, v] : presetValues(kPresets[0], parts, *sh.con)) sh.con->own[lower(k)] = var(k);
    sh.con->revision++;
}

void Menu::restoreOwnLook(int parts) {
    auto& own = sh.con->own;
    for (auto& [k, v] : presetValues(kPresets[0], parts, *sh.con)) {
        auto i = own.find(lower(k));
        sh.con->set(k, i != own.end() ? i->second : sh.con->find(k)->def);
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
// What a look is made of, as four strips: walls, floor, the enemy, the crosshair on a hit.
struct Strips { Color c[4]; };

template <class Get> static Strips stripsOf(Get get) {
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
    Strips s;
    s.c[0] = surface("r_wallTint", "r_wallColor", {134, 110, 86, 255}, {212, 212, 210, 255});
    s.c[1] = surface("r_floorTint", "r_floorColor", {94, 80, 66, 255}, {178, 178, 176, 255});
    if (atoi(get("r_wallMaterial").c_str())) { s.c[0] = rgb("r_wallColor"); s.c[1] = rgb("r_floorColor"); }
    s.c[2] = rgb("cg_enemyUpperColor");
    if (get("cg_enemyStyle") == "6") s.c[2] = mix(s.c[2], {0, 0, 0, 255}, 0.85f);
    s.c[3] = rgb("cg_crosshairHitRGB", {255, 60, 40, 255});
    return s;
}

void Menu::presetsTab(Rect q) {
    const Preset* now = presetNamed(var("ui_preset"));
    const int parts = sh.con->find("ui_presetParts")->i & PRESET_ALL;
    if (advanced()) {   // choosing single parts is for those who asked for everything
        static const std::pair<int, const char*> kParts[] = {{PRESET_MAP, "Map"}, {PRESET_ENEMY, "Players"}, {PRESET_BEAM, "No beams"},
            {PRESET_CROSS, "Crosshair"}};
        float x = q.x + ui.text(Font::Body, kText, q.x, q.y, "Take over", dim) + 34;
        for (auto& [bit, label] : kParts) {
            const float w = ui.width(Font::Strong, kText, label);
            const Rect b{x - 12, q.y - 10, w + 24, 46};
            const bool on = parts & bit;
            ui.text(Font::Strong, kText, x, q.y, label, on || ui.hot(b) ? hi : mute);
            if (on) ui.box({x, q.y + 28, w, 3}, red);
            if (ui.clicked(b)) { togglePresetPart(bit); return; }
            x += w + 28;
        }
        q.y += 60;
        q.h -= 60;
    }
    bool edited = false;
    if (now) for (auto& [k, v] : presetValues(*now, parts, *sh.con)) edited |= !iequals(var(k), v);
    // your own look first, then the presets
    const int n = int(kPresets.size()) + 1;
    const bool gone = !now && !var("ui_preset").empty();   // a preset that no longer exists
    int sel = now ? int(now - kPresets.data()) + 1 : gone ? -1 : 0, to = sel;
    auto use = [&](int i) { usePreset(i ? &kPresets[size_t(i - 1)] : nullptr); };
    if (!ui.editing && !ask_.go) {
        const int from = std::max(sel, 0);
        if (ui.key == "RIGHTARROW" || ui.key == "DOWNARROW") to = from + 1;
        if (ui.key == "LEFTARROW" || ui.key == "UPARROW") to = from - 1;
        if (ui.key == "HOME") to = 0;
        if (ui.key == "END") to = n - 1;
    }
    if (edited || gone) q.h -= 84;
    const float rh = 56;
    if (to != sel) {
        to = std::clamp(to, 0, n - 1);
        if (to == sel) return;
        ui.reveal(506, float(to) * rh, float(to + 1) * rh, q.h);
        use(to);
        return;
    }
    static std::vector<Strips> strips;
    if (strips.empty())
        for (auto& p : kPresets) {
            const auto v = presetValues(p, PRESET_ALL, *sh.con);
            strips.push_back(stripsOf([&](const std::string& k) {
                auto i = v.find(k);
                return i == v.end() ? std::string() : i->second;
            }));
        }
    const float off = ui.scroll(q, float(n) * rh, 506);
    ui.clip({0, q.y, q.x + q.w + 60, q.h});
    if (sel >= 0) ui.bar(9450, {0, float(sel) * rh, q.x + q.w + 26, rh}, q.y - off);
    int hit = -1;
    for (int i = 0; i < n; i++) {
        const Rect b{0, q.y + float(i) * rh - off, q.x + q.w, rh};
        if (b.y > q.y + q.h || b.y + rh < q.y) continue;
        const bool on = i == sel;
        const float k = ui.anim(9700 + i, on ? 1.0f : ui.hot(b) ? 0.7f : 0.0f, 30), cy = b.y + rh / 2;
        ui.wordIn(Font::Title, 32, q.x + 6 * k, cy, i ? kPresets[size_t(i - 1)].name : "Your look", mix(a(hi, 170), hi, k));
        if (on && edited) ui.text(Font::Body, kNote, q.x + q.w - 190, cy - 11, "changed", hi, 2);
        const Strips own = i ? strips[size_t(i - 1)] : stripsOf([&](const std::string& key) {
            auto o = sh.con->own.find(lower(key));
            return (now || gone) && o != sh.con->own.end() ? o->second : var(key);
        });
        static constexpr float w[4] = {52, 34, 34, 16};
        float x = q.x + q.w - 22 - 136;
        for (int c = 0; c < 4; c++) { ui.lean({x, cy - 13, w[c] + 1, 26}, own.c[c], -26 * kSlope); x += w[c]; }
        if (ui.clicked(b) && !on) hit = i;
    }
    ui.unclip();
    if (hit >= 0) { use(hit); return; }
    const float y = q.y + q.h + 20;
    if (gone) ui.text(Font::Body, 20, q.x, y + 14, var("ui_preset") + " no longer exists.", dim);
    if (edited) {
        if (ui.button({q.x, y, 360, 56}, "Save as your look", Ui::Primary)) {
            keepOwnLook(parts);
            set("ui_preset", "");
            ui.toast("Saved");
        }
        if (ui.button({q.x + 384, y, 190, 56}, "Reset")) usePreset(now);
    }
}
