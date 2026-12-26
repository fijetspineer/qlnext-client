#include "game/looks.h"
#include "render/styles.h"

struct LookVar { const char *name, *def, *help; };
static const LookVar kVars[] = {
    {"r_fullbright", "0", "plain white walls that keep their lighting"},
    {"r_picmip", "0", "flatten textures; 10 = plain colours"},
    {"r_vertexLight", "0", "smooth per-vertex light instead of light maps"},
    {"r_textureQuality", "1", "0 original, 1 filtered, 2 sharpened with relief"},
    {"r_mapOverBrightBits", "2", "world light strength, 0-4"},
    {"r_mapOverBrightCap", "255", "limits how bright walls get, 0-255"},
    {"r_bloom", "0", "glow around bright things"},
    {"r_bloomStrength", "0.45", "0-1.5"},
    {"r_wallColor", "0xffffffff", "wall colour"},
    {"r_wallTint", "0", "how much the wall colour replaces the texture, 0-1"},
    {"r_floorColor", "0xffffffff", "floor colour"},
    {"r_floorTint", "0", "0-1"},
    {"r_ceilingColor", "0xffffffff", "ceiling colour"},
    {"r_ceilingTint", "0", "0-1"},
    {"r_worldSaturation", "1", "0 grey, 1 normal, 2 vivid"},
    {"r_worldBrightness", "1", "brightness of the map only"},
    {"r_grid", "0", "lines on the surfaces: 0 off, 1 everywhere, 2 floors and ceilings, 3 walls"},
    {"r_gridColor", "0x6b7c98ff", ""},
    {"r_gridStrength", "0.45", "0-1"},
    {"r_gridSize", "64", "units between lines; a player is 30 wide"},
    {"r_gridStyle", "0", "0 lines, 1 crosses, 2 dots, 3 squares"},
    {"r_gridWidth", "1", "0.5-6"},
    {"r_edges", "0", "lines on the corners of the map, 0-1"},
    {"r_edgeColor", "0x000000ff", ""},
    {"r_edgeWidth", "1.5", "pixels"},
    {"r_corners", "0", "walls get lighter or darker by direction, 0-1"},
    {"r_fade", "0", "the map fades into one colour far away, players do not, 0-1"},
    {"r_fadeColor", "0x8a93a0ff", ""},
    {"r_fadeDistance", "1500", "units"},
    {"r_sky", "0", "0 the map's own, 1 one colour, 2 to 14 painted skies, 15 a picture of yours"},
    {"r_skyColor", "0x23262dff", ""},
    {"r_skyFile", "", "the picture for r_sky 15, from the skies folder"},
    {"r_skySeed", "1", "every number is another version of the same sky, 1-999"},
    {"r_skyTurn", "0", "degrees"},
    {"r_skyBrightness", "1", "0.1-2"},
    {"r_skySun", "0", "height of the sun in degrees, 0 leaves it to the sky"},
    {"r_skyClouds", "0", "how much of the sky they cover, 0-1, 0 leaves it to the sky"},
    {"r_wallMaterial", "0", "0 the map's own, 1 to 22 another one"},
    {"r_floorMaterial", "0", ""},
    {"r_ceilingMaterial", "0", ""},
    {"r_materialSize", "1", "0.25-4"},
    {"r_materialRelief", "1", "how deep joints and grain look, 0-2"},
    {"r_saturation", "1.05", "whole picture"},
    {"r_contrast", "1", ""},
    {"r_sharpen", "0", "0-1"},
    {"r_shadowLift", "0", "brightens only the dark parts, 0-1"}
};

const std::vector<MapStyle> kMapStyles = {
    {"Original", "How Quake Live ships.", "r_textureQuality 0;r_bloom 0"},
    {"Sharpened", "The original art with more detail and relief.", "r_textureQuality 2"},
    {"Plain", "Every texture becomes one colour. The usual competitive setup.",
        "r_picmip 10;r_vertexLight 1;r_bloom 0"},
    {"White", "White walls with soft light. Nothing competes with the enemy.",
        "r_fullbright 1;r_vertexLight 1;r_picmip 10;r_bloom 0;r_mapOverBrightBits 1;r_mapOverBrightCap 190"},
    {"Dark", "Even dark grey. Bright enemies stand out most here.",
        "r_wallTint 1;r_wallColor 0x5a616eff;r_floorTint 1;r_floorColor 0x3d434eff;r_ceilingTint 1;" "r_ceilingColor 0x3d434eff;r_vertexLight 1;r_picmip 10;r_bloom 0;r_mapOverBrightBits 1;" "r_mapOverBrightCap 200;r_sky 1;r_skyColor 0x23262dff"}
};

// Every one names the same settings, so nothing is left over from the last. Hit and kill sounds stay as you picked them.
const std::vector<MapStyle> kSoundStyles = {
    {"Standard", "Everything at its normal volume.",
        "s_weapons 1;s_enemyWeapons 1;s_beamHum 1;s_steps 1;s_voices 1;s_items 1;s_ambient 1;s_other 1;cg_announcer 1;cg_isolate 1;"
        "cg_lowAmmoWarningSound 1;cg_buzzerSound 1"},
    {"LG Focus", "Only footsteps, pain voices and your hit sound.",
        "s_weapons 0;s_enemyWeapons 0;s_beamHum 0;s_steps 1.3;s_voices 1;s_items 0;s_ambient 0;s_other 0;cg_announcer 0;cg_isolate 1;"
        "cg_lowAmmoWarningSound 0;cg_buzzerSound 0"},
    {"LG Duel", "Your opponent's steps, voice and a quiet beam. Nobody else.",
        "s_weapons 0.2;s_enemyWeapons 0.45;s_beamHum 0.1;s_steps 1.5;s_voices 1;s_items 0;s_ambient 0;s_other 0.3;cg_announcer 0;cg_isolate 2;"
        "cg_lowAmmoWarningSound 0;cg_buzzerSound 1"},
    {"Footsteps First", "Steps twice as loud, weapons and items turned down.",
        "s_weapons 0.4;s_enemyWeapons 0.6;s_beamHum 0.2;s_steps 2;s_voices 0.8;s_items 0.7;s_ambient 0;s_other 0.7;cg_announcer 1;cg_isolate 0;"
        "cg_lowAmmoWarningSound 0;cg_buzzerSound 1"},
    {"Quiet Beams", "The whole game, but no lightning gun drowns it out.",
        "s_weapons 0.35;s_enemyWeapons 0.35;s_beamHum 0;s_steps 1;s_voices 1;s_items 1;s_ambient 0.5;s_other 1;cg_announcer 1;cg_isolate 0;"
        "cg_lowAmmoWarningSound 1;cg_buzzerSound 1"},
    {"Hits Only", "Nothing but your hit and kill sounds.",
        "s_weapons 0;s_enemyWeapons 0;s_beamHum 0;s_steps 0;s_voices 0;s_items 0;s_ambient 0;s_other 0;cg_announcer 0;cg_isolate 1;"
        "cg_lowAmmoWarningSound 0;cg_buzzerSound 0"}
};

void registerLookVars(Console& con) {
    con.cvar("ui_sound", "", "the audio preset in use");
    con.cvar("ui_sounds", "1", "sounds of the menu");
    con.cvar("ui_advanced", "0", "settings menu: 0 the ones that matter most, 1 all of them");
    for (auto& v : kVars) con.cvar(v.name, v.def, v.help);
    con.cvar("ui_look", "", "the map style in use");
    con.cvar("r_skyDetail", "2048", "pixels a side of a painted sky: 1024, 2048 or 4096");
    con.cvar("ui_preset", "", "the preset in use, empty for your own look");
    con.cvar("ui_presetParts", "15", "1 map, 2 players, 4 no beams, 8 crosshair colours");
}

std::vector<std::string> lookVars() {
    std::vector<std::string> r;
    for (auto& v : kVars) r.push_back(v.name);
    return r;
}

Color toColor(const std::string& h, Color fb) {
    const u32 a = parseColor(h, 0x01020304);
    if (a == 0x01020304 && parseColor(h, 0x04030201) != a) return fb;   // not a colour
    return {u8(a >> 24), u8(a >> 16), u8(a >> 8), 255};
}

std::string toHex(Color c) { return strf("0x%02x%02x%02xff", c.r, c.g, c.b); }

void applyLook(Console& con, RenderSettings& s) {
    static Console* lastCon = nullptr;
    static RenderSettings* lastSet = nullptr;
    static u64 lastRev = 0;
    if (lastCon == &con && lastSet == &s && lastRev == con.revision) return;
    lastCon = &con;
    lastSet = &s;
    lastRev = con.revision;
    auto V = [&](const char* n) { return con.find(n); };
    auto F = [&](const char* n, float lo, float hi) { return std::clamp(V(n)->f, lo, hi); };
    auto C = [&](const char* n, float* o) {
        const Color c = toColor(V(n)->value);
        o[0] = c.r / 255.0f;
        o[1] = c.g / 255.0f;
        o[2] = c.b / 255.0f;
    };
    s.textureQuality = std::clamp(V("r_textureQuality")->i, 0, 2);
    s.picmip = std::clamp(V("r_picmip")->i, 0, 16);
    s.vertexLight = V("r_vertexLight")->i;
    s.whiteWalls = V("r_fullbright")->i;
    s.bloom = V("r_bloom")->i;
    const int cap = std::clamp(V("r_mapOverBrightCap")->i, 0, 255), grid = V("r_grid")->i;
    s.lightScale = float(1 << std::clamp(V("r_mapOverBrightBits")->i, 0, 4));
    s.lightCap = cap < 255 || s.picmip > 4 ? float(cap) / 255 : 4;
    s.saturation = F("r_saturation", 0, 3);
    s.contrast = F("r_contrast", 0.3f, 3);
    s.sharpen = F("r_sharpen", 0, 2);
    Look& l = s.look;
    C("r_wallColor", l.wall);
    l.wall[3] = F("r_wallTint", 0, 1);
    C("r_floorColor", l.floor);
    l.floor[3] = F("r_floorTint", 0, 1);
    C("r_ceilingColor", l.ceiling);
    l.ceiling[3] = F("r_ceilingTint", 0, 1);
    l.saturation = F("r_worldSaturation", 0, 3);
    l.brightness = F("r_worldBrightness", 0.05f, 4);
    C("r_gridColor", l.grid);
    l.grid[3] = grid > 0 ? F("r_gridStrength", 0, 1) : 0;
    l.gridWhere = std::clamp(grid - 1, 0, 2);
    l.gridSize = F("r_gridSize", 8, 2048);
    l.gridWidth = F("r_gridWidth", 0.5f, 8);
    l.gridStyle = std::clamp(V("r_gridStyle")->i, 0, 3);
    C("r_edgeColor", l.edge);
    l.edge[3] = F("r_edges", 0, 1);
    l.edgeWidth = F("r_edgeWidth", 0.5f, 6);
    l.corners = F("r_corners", 0, 1);
    C("r_fadeColor", l.fade);
    l.fade[3] = F("r_fade", 0, 1);
    l.fadeDistance = F("r_fadeDistance", 200, 8000);
    s.shadowLift = F("r_shadowLift", 0, 1);
    l.sky = std::clamp(V("r_sky")->i, 0, int(SKY_PICTURE));
    C("r_skyColor", l.skyColor);
    l.skySeed = std::clamp(V("r_skySeed")->i, 1, 999);
    l.skyTurn = V("r_skyTurn")->f;
    l.skyLight = F("r_skyBrightness", 0.05f, 3);
    l.skySun = F("r_skySun", 0, 89);
    l.skyClouds = F("r_skyClouds", 0, 1);
    const std::string& f = V("r_skyFile")->value;   // only a name: nothing outside of that folder
    l.skyFile = f.empty() || f.find_first_of("/\\:") != f.npos ? "" : s.skyFolder + "/" + f;
    if (const Cvar* d = con.find("r_skyDetail")) s.skyPixels = d->i >= 4096 ? 4096 : d->i && d->i <= 1024 ? 1024 : 2048;
    for (int i = 0; i < 3; i++) {
        const int m = V(i == 0 ? "r_wallMaterial" : i == 1 ? "r_floorMaterial" : "r_ceilingMaterial")->i;
        l.material[i] = m > 0 && m < kSurfaceIds ? m : 0;
    }
    l.materialSize = F("r_materialSize", 0.25f, 4);
    l.materialRelief = F("r_materialRelief", 0, 2);
    l.bloom = F("r_bloomStrength", 0, 2);
}

void useStyle(Console& con, const std::string& cmds) {
    for (auto& v : kVars) con.set(v.name, v.def);
    con.exec(cmds);
}
