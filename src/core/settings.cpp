#include "core/settings.h"
#include <windows.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
namespace stdfs = std::filesystem;

const std::vector<PartName> kSettingParts = {
    {PART_MOUSE, "Mouse", "sensitivity, acceleration"},
    {PART_VIDEO, "Look", "walls, colours, brightness"},
    {PART_GAME, "Game and HUD", "field of view, enemies, crosshair"},
    {PART_SOUND, "Sound", "volume, hit sounds"},
    {PART_BINDS, "Keys", "every bind"},
    {PART_PLAYER, "Player", "name, model, rail colours"},
    {PART_SYSTEM, "Display and network", "fullscreen, fps limit"}
};

static bool among(const std::string& n, std::initializer_list<const char*> l) {
    for (auto s : l) if (n == s) return true;
    return false;
}

int settingPart(const std::string& n0) {
    const std::string n = lower(n0);
    if (n.find("password") != n.npos || n.find("rcon") != n.npos) return 0;
    if (among(n, {"ui_recent", "ui_favorites", "ui_backdrop", "ui_servers", "ui_practice", "ui_window", "r_width",
        "r_height"}))
        return PART_STATE;
    if (n == "sensitivity" || n == "ui_dpi" || n.starts_with("m_") || n.starts_with("cl_mouse")
        || n.starts_with("cg_zoomsens"))
        return PART_MOUSE;
    if (among(n, {"name", "model", "headmodel", "color1", "color2", "country", "handicap"})) return PART_PLAYER;
    if (among(n, {"com_maxfps", "rate", "r_fullscreen", "r_vsync", "r_swapinterval", "r_mode", "r_msaa",
        "r_renderscale", "r_lowlatency"}) || n.starts_with("cl_"))
        return PART_SYSTEM;
    if (n == "ui_advanced") return PART_STATE;
    if (n.starts_with("s_") || n == "ui_sound" || n == "ui_sounds" || n.starts_with("cg_announcer") || among(n, {"cg_hitbeep", "cg_hitinterval", "cg_killbeep", "cg_hitsound", "cg_hitvolume", "cg_hitpitch",
        "cg_hittune", "cg_killsound", "cg_killvolume", "cg_killtune", "cg_buzzersound", "cg_isolate",
        "cg_lowammowarningsound", "cg_lowammowarningpercentile", "cg_chatbeep", "cg_teamchatbeep"}))
        return PART_SOUND;
    if (n.starts_with("r_") || among(n, {"ui_look", "ui_preset", "ui_presetparts"})) return PART_VIDEO;
    if (n.starts_with("cg_") || n.starts_with("w_") || n == "ui_hud") return PART_GAME;
    return 0;
}

// Settings the original does not have. Old configs contain some of these names from other mods, with another meaning.
static const std::set<std::string> kOnlyHere = {
    "cg_isolate", "cg_beam", "cg_beamcolor", "cg_beamhit", "cg_beamhitcolor", "cg_beamopacity", "cg_beamstart", "cg_beamwidth",
    "cg_brightitems", "cg_crosshairdot", "cg_crosshairfile", "cg_crosshairgap", "cg_crosshairhitrgb", "cg_crosshairoutline", "cg_crosshairrgb",
    "cg_crosshairthickness", "cg_damagedirection",
    "cg_damageplumcolor", "cg_damageplummode", "cg_damageplumsize", "cg_deadbodies", "cg_drawclock", "cg_enemybeam",
    "cg_enemybeamcolor", "cg_enemybeamwidth", "cg_enemydetail", "cg_enemyarmscolor", "cg_enemyfeetcolor", "cg_enemygun", "cg_enemyhandscolor", "cg_enemyhitflash", "cg_enemyoutline",
    "cg_enemyoutlinecolor",
    "cg_enemystyle", "cg_explosionsize", "cg_gibs", "cg_gunbob", "cg_gunsize", "cg_hitboxcolor", "cg_hitmarker",
    "cg_hitinterval", "cg_hitpitch", "cg_hitsound", "cg_hittiming", "cg_hittune",
    "cg_hitvolume", "cg_hudaccent", "cg_hudarmorcolor", "cg_hudchat", "cg_hudcolor", "cg_hudhealthcolor",
    "cg_hudkillfeed", "cg_hudopacity", "cg_hudplaces", "cg_hudplacessimple", "cg_hudrise", "cg_hudscale", "cg_hudstyle", "cg_hudtop", "cg_hudvitals", "cg_killsound",
    "cg_killtune", "cg_killvolume", "cg_lgpanel", "cg_lgrecap", "cg_predictweapons", "cg_projectilecolor",
    "cg_peecamera", "cg_peecolor", "cg_peepower", "cg_peepuddles", "cg_peesound", "cg_railwidth", "cg_showhitbox", "cg_streakcounter", "cg_teamarmscolor", "cg_teamdetail", "cg_teamfeetcolor", "cg_teamgun", "cg_teamhandscolor", "cg_teamoutline",
    "cg_teamoutlinecolor", "cg_teamstyle", "cg_weaponlight", "r_aspect", "r_bloom",
    "r_bloomstrength", "r_brightness", "r_bump", "r_ceilingcolor", "r_ceilingtint", "r_corners", "r_edgecolor",
    "r_edges", "r_edgewidth", "r_fade", "r_fadecolor", "r_fadedistance", "r_floorcolor", "r_floortint", "r_grid",
    "r_gridcolor", "r_gridsize", "r_gridstrength", "r_gridstyle", "r_gridwidth", "r_lowlatency", "r_megaatlas", "r_ceilingmaterial", "r_floormaterial", "r_materialrelief", "r_materialsize", "r_wallmaterial",
    "cg_hittone", "cg_replaytiming", "r_skybrightness", "r_skyclouds", "r_skydetail", "r_skyfile", "r_skyseed", "r_skysun", "r_skyturn", "r_saturation", "r_shadowlift",
    "r_sharpen", "r_sky", "r_skycolor", "r_specular", "r_texturequality", "r_wallcolor", "r_walltint",
    "r_worldbrightness", "r_worldsaturation", "s_beamhum", "s_enemyweapons", "s_headphones", "s_items", "s_other",
    "s_steps", "s_voices", "s_weapons", "ui_dpi", "ui_hud", "ui_advanced", "ui_look", "ui_preset", "ui_presetparts", "ui_sound", "ui_sounds"
};
bool onlyHere(const std::string& n) { return kOnlyHere.count(lower(n)) || lower(n).starts_with("w_"); }

bool fromQuakeLive(const std::string& n0) {
    const std::string n = lower(n0);
    const int part = settingPart(n);
    return part && !(part & (PART_SYSTEM | PART_STATE)) && !onlyHere(n) && !among(n, {"r_gamma", "r_contrast", "cg_playerlean",
        "cg_speedometer", "cg_projectilenudge", "cg_autoprojectilenudge"});
}

const char* wheelColor(int i) {
    static const char* c[] = {"ffffff", "ff0000", "ff4600", "ff8000", "ffbb00", "ffff00", "bbff00", "80ff00", "46ff00", "00ff00",
        "00ff46", "00ff80", "00ffbb", "00ffff", "00bbff", "0080ff", "0046ff", "0000ff", "4600ff", "8000ff", "bb00ff", "ff00ff",
        "ff00bb", "ff0080", "ff0046", "ffffff", "808080"};
    return c[i < 1 || i > 26 ? 0 : i];
}

bool translateConfig(ConfigFile& c) {
    auto& v = c.data.vars;
    if (c.version || std::any_of(v.begin(), v.end(), [](auto& x) { return x.first.starts_with("r_") && onlyHere(x.first); }))
        return false;   // written for this client
    auto num = [&](const char* n, int none) { auto i = v.find(n); return i == v.end() ? none : atoi(i->second.c_str()); };
    std::erase_if(v, [](auto& x) { return onlyHere(x.first); });
    if (num("cg_specnames", 0) > 1) v["cg_specnames"] = "1";
    if (const int s = num("cg_crosshairhitstyle", -1); s >= 0) {
        v["cg_crosshairhitstyle"] = std::to_string((s % 3 ? 1 : 0) | (s >= 3 ? 2 : 0));   // three with a colour, twice more with a pulse
    }
    if (auto b = v.find("cg_crosshairbrightness"); b != v.end() && atof(b->second.c_str()) < 0.995) {
        const u32 k = u32(strtoul(wheelColor(num("cg_crosshaircolor", 25)), nullptr, 16));
        const float f = std::clamp(float(atof(b->second.c_str())), 0.0f, 1.0f);
        v["cg_crosshairrgb"] = strf("0x%02x%02x%02xff", int(float(k >> 16 & 255) * f), int(float(k >> 8 & 255) * f), int(float(k & 255) * f));
    }
    if (num("cg_railstyle", 0) > 0) v["cg_railstyle"] = "0";
    if (const int b = num("cg_weaponbar", 0); b > 0) v["cg_weaponbar"] = b == 1 ? "2" : b == 2 ? "3" : "1";
    if (num("cg_drawgun", 0) > 1) { v["cg_drawgun"] = "1"; v["cg_gunbob"] = "0"; }
    if (auto k = v.find("s_killbeepvolume"); k != v.end()) v["cg_killvolume"] = strf("%.2f", std::clamp(atof(k->second.c_str()), 0.0, 3.0));
    return true;
}

// ---- reading and writing -----------------------------------------------------------------------------------------
bool readConfig(const std::string& path, ConfigFile& o) {
    std::error_code ec;
    if (stdfs::file_size(path, ec) > 4u << 20 || ec) return false;
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    o = {};
    o.path = path;
    o.name = stdfs::path(path).stem().string();
    o.time = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::file_clock::to_sys(stdfs::last_write_time(path, ec)).time_since_epoch()).count();
    std::string l;
    while (std::getline(f, l)) {
        const auto a = Console::split(l);
        if (a.size() < 2) continue;
        const std::string k = lower(a[0]);
        std::string v;
        for (size_t i = 2; i < a.size(); i++) v += (i > 2 ? " " : "") + a[i];
        if (k == "set" || k == "seta" || k == "setu" || k == "sets")
            o.data.vars[lower(a[1])] = v;
        else if (k == "bind")
            o.data.binds[Console::upper(a[1])] = v;
        else if (k == "own")
            o.data.own[lower(a[1])] = v;
        else if (settingPart(k))
            o.data.vars[k] = a[1];
    }
    std::erase_if(o.data.vars, [](auto& x) { return x.first.find("password") != x.first.npos
        || x.first.find("rcon") != x.first.npos; });
    o.version = atoi(o.get("cfg_version", "0").c_str());
    return !o.data.vars.empty() || !o.data.binds.empty();
}

std::string configText(const Console::State& s, const std::map<std::string, std::string>& names, bool everything) {
    std::string t = everything
        ? "// Your qlnext settings, saved whenever you change something. You can also edit them here: the game\n"
        "// takes them over when you go back to its window.\n"
        : "// A qlnext config. Load it under Settings, Configs, or drop it onto the window.\n";
    auto line = [&](const char* cmd, const std::string& k, std::string v) {
        for (char& c : v) if (c == '"') c = '\''; else if (c == '\n' || c == '\r') c = ' ';
        auto n = names.find(k);
        t += std::string(cmd) + " " + (n == names.end() ? k : n->second) + " \"" + v + "\"\n";
    };
    line("seta", "cfg_version", std::to_string(kConfigVersion));
    auto section = [&](int part, const char* title) {
        bool any = false;
        for (auto& [k, v] : s.vars) {
            if (k == "cfg_version" || settingPart(k) != part) continue;
            if (!any) t += std::string("\n// ") + title + "\n";
            any = true;
            line("seta", k, v);
        }
    };
    for (auto& p : kSettingParts) {
        if (p.part != PART_BINDS) { section(p.part, p.title); continue; }
        t += std::string("\n// ") + p.title + "\nunbindall\n";
        for (auto& [k, v] : s.binds) line("bind", k, v);
    }
    if (everything) {
        section(PART_STATE, "Where you left off");
        section(0, "Not known to this version");
    }
    if (!s.own.empty()) {
        t += "\n// Your own look, kept while a preset is in use\n";
        for (auto& [k, v] : s.own) line("own", k, v);
    }
    return t;
}

bool writeWhole(const std::string& path, const std::string& text) {
    const std::string part = path + "." + std::to_string(GetCurrentProcessId()) + ".tmp";
    HANDLE f = CreateFileA(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    const bool whole = WriteFile(f, text.data(), DWORD(text.size()), &n, nullptr) && n == text.size() && FlushFileBuffers(f);
    CloseHandle(f);
    for (int i = 0; whole && i < 5; i++) {   // an editor or virus scanner may hold the old one for a moment
        if (MoveFileExA(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
        Sleep(40);
    }
    DeleteFileA(part.c_str());
    return false;
}

bool saveConfig(const Console& con, const std::string& path) {
    Console::State s = con.state();
    std::erase_if(s.vars, [](auto& x) { return !(settingPart(x.first) & PART_ALL); });
    return writeWhole(path, configText(s, con.names(), false));
}

// Until 0.18 a crosshair of your own was put together from thirteen numbers. It becomes the shape it looked like, as large as
// it was.
static void simplerCrosshair(ConfigFile& c) {
    struct Old { float length = 8, gap = 4, thick = 2, dot = 1, circle = 0, rotate = 0, square = 0, open = 0, outline = 1; bool top = true; };
    auto shapeOf = [](const Old& o, float& size) {
        const float box = o.square > 0 ? o.square * 2 + o.thick : 0;
        const bool turned = o.rotate > 20 && o.rotate < 70;
        float wide = 0, each = 1;
        int s = 0;
        auto is = [&](int shape, float w, float e) { s = shape; wide = w; each = e; };
        if (o.length <= 0 && o.circle <= 0 && o.dot > 0 && o.dot >= box - 1) is(box > 0 ? 31 : 30, std::max(o.dot, box), 0.2f);
        else if (o.length > 0) is(turned ? 34 : o.top ? 32 : 33, (o.gap + o.length) * 2, 0.75f);
        else if (box > 0) { if (turned) is(38, box * 1.4142f, 0.6f); else if (o.open > 0) is(37, box, 0.75f); else is(36, box, 0.5f); }
        else if (o.circle > 0) is(35, o.circle * 2 + o.thick, 0.9f);
        size = std::clamp(std::round(wide / each), 4.0f, 100.0f);
        return s;
    };
    auto& v = c.data.vars;
    auto num = [&](const char* n, float none) { auto i = v.find(n); return i == v.end() ? none : float(atof(i->second.c_str())); };
    float size = 0;
    if (num("cg_crosshairtype", 0) != 0) {
        const Old o{num("cg_chlength", 8), num("cg_chgap", 4), num("cg_chthickness", 2), num("cg_chdot", 1), num("cg_chcircle", 0),
            num("cg_chrotate", 0), num("cg_chsquare", 0), num("cg_chsquareopen", 0), num("cg_choutline", 1), num("cg_chtop", 1) != 0};
        const int s = shapeOf(o, size);
        v["cg_drawcrosshair"] = std::to_string(s);
        if (s) v["cg_crosshairsize"] = strf("%.0f", double(size));
        v["cg_crosshairthickness"] = strf("%.0f", double(std::clamp(o.thick, 1.0f, 8.0f)));
        v["cg_crosshairgap"] = strf("%.0f", double(std::clamp(o.gap, 0.0f, 20.0f)));
        v["cg_crosshairdot"] = s > 31 && o.dot > 0 ? "1" : "0";
        v["cg_crosshairoutline"] = o.outline > 0 ? "1" : "0";
    }
    for (auto& [k, code] : v) {   // weapons had theirs written like "QX1 L8 G4 T2"
        if (!k.starts_with("w_") || !k.ends_with("_crosshair") || !code.starts_with("QX1")) continue;
        Old o;
        int picture = 0;
        for (auto& p : Console::split(code)) {
            const float x = float(atof(p.c_str() + 1));
            switch (p[0]) {
            case 'I': picture = std::clamp(int(x), 0, 29); break;
            case 'L': o.length = x; break;
            case 'G': o.gap = x; break;
            case 'T': o.thick = x; break;
            case 'D': o.dot = x; break;
            case 'C': o.circle = x; break;
            case 'R': o.rotate = x; break;
            case 'U': o.top = x != 0; break;
            case 'Q': if (p != "QX1") o.square = x; break;
            case 'K': o.open = x; break;
            default: break;
            }
        }
        code = std::to_string(picture ? picture : shapeOf(o, size));
    }
    const bool pulse = num("cg_crosshairpulse", 0) > 0;
    for (auto* m : {&v, &c.data.own}) {
        if (auto i = m->find("cg_crosshairhitstyle"); i != m->end())
            i->second = std::to_string((atoi(i->second.c_str()) ? 1 : 0) | (pulse ? 2 : 0));
        for (auto n : {"cg_crosshairtype", "cg_crosshairopacity", "cg_crosshairpulse", "cg_crosshairhitrgb2", "cg_crosshairhitfade",
            "cg_crosshairhitpart", "cg_crosshairkillrgb", "cg_hitmarkercolor", "cg_hitmarkersize", "cg_chlength", "cg_chgap",
            "cg_chthickness", "cg_chdot", "cg_chcircle", "cg_choutline", "cg_chtop", "cg_chrotate", "cg_chsquare", "cg_chsquareopen",
            "cg_chdotrgb", "cg_choutlinergb"})
            m->erase(n);
    }
}

void upgradeConfig(ConfigFile& c, float shape) {
    if (c.version <= 0 || c.version >= kConfigVersion) return;
    auto& v = c.data.vars;
    auto fix = [&](const char* n, int least, int most, const char* to) {
        if (auto i = v.find(n); i != v.end())
            if (const int x = atoi(i->second.c_str()); x >= least && x <= most) i->second = to;
    };
    if (c.version < 4) {   // styles that no longer exist become the nearest one that does
        fix("cg_enemystyle", 4, 99, "1");
        fix("cg_teamstyle", 4, 99, "1");
        fix("cg_beam", 2, 6, "1");
        fix("cg_enemybeam", 2, 99, "1");
        fix("cg_railstyle", 1, 2, "0");
        fix("cg_crosshairhitstyle", 4, 99, "1");
        fix("r_sky", 2, 99, "0");
        const std::string l = c.get("ui_look");
        v["ui_look"] = l == "Clean white" ? "White" : l == "Graphite" ? "Dark" : l == "Reworked" ? "Sharpened"
            : l == "Original" ? l : "";
    }
    // Until 0.11 the game's crosshair pictures were drawn smaller than in Quake Live. The size on screen stays.
    if (auto z = v.find("cg_crosshairsize"); z != v.end() && c.version < 5)
        z->second = strf("%.0f", double(std::clamp(float(atof(z->second.c_str())) * shape * 2 / 3, 4.0f, 100.0f)));
    if (c.version < 6)   // came with older presets and configs; both are off now unless you want them
        for (auto n : {"r_sharpen", "r_bloom"}) v[n] = "0";
    for (auto n : {"cg_straferesponse", "cg_enemyglow", "cg_enemyglowcolor", "cg_enemyglowsize", "cg_teamglow",
        "cg_teamglowcolor"}) {
        v.erase(n);
        c.data.own.erase(n);
    }
    if (c.version < 8) {
        fix("cg_crosshaircolor", 26, 26, "25");   // white, which was in the wrong place
        fix("rate", 25000, 25000, "50000");
        if (const int d = atoi(c.get("cg_drawgun").c_str()); d > 1) { v["cg_drawgun"] = "1"; v["cg_gunbob"] = "0"; }
        // came along from old Quake Live configs, where these mean nothing
        for (auto* x : {&v, &c.data.own})
            std::erase_if(*x, [](auto& q) {
                return ((q.first == "cg_gunsize" || q.first == "cg_railwidth" || q.first == "cg_hudcolor") && q.second == "0")
                    || (q.first == "cg_crosshairrgb" && !q.second.empty() && q.second.size() < 6);
            });
        if (c.data.vars.count("cg_railstyle")) fix("cg_railstyle", 2, 9, "0");
    }
    if (c.version < 9) simplerCrosshair(c);
    if (c.version < 10) {   // was how long the colour took to fade
        v.erase("cg_crosshairhittime");
        c.data.own.erase("cg_crosshairhittime");
    }
    c.version = kConfigVersion;
    v["cfg_version"] = std::to_string(kConfigVersion);
}

// ---- keeping it up to date ---------------------------------------------------------------------------------------
static SettingsStore::Stamp stampOf(const std::string& path) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a)) return {};
    return {i64(a.ftLastWriteTime.dwHighDateTime) << 32 | a.ftLastWriteTime.dwLowDateTime,
        i64(a.nFileSizeHigh) << 32 | a.nFileSizeLow};
}

Console::State SettingsStore::merge(const Console::State& base, const Console::State& mine, const Console::State& theirs) {
    using Map = std::map<std::string, std::string>;
    auto one = [](const Map& b, const Map& m, const Map& t, bool settings) {
        Map r;
        auto at = [](const Map& x, const std::string& k) {
            auto i = x.find(k);
            return i == x.end() ? nullptr : &i->second;
        };
        auto same = [](const std::string* x, const std::string* y) { return x == y || (x && y && *x == *y); };
        std::set<std::string> keys;
        for (auto* x : {&m, &t}) for (auto& [k, v] : *x) keys.insert(k);
        for (auto& k : keys) {
            const std::string *was = at(b, k), *here = at(m, k), *there = at(t, k);
            const std::string* v = same(here, was) ? there : here;
            if (settings && !here) v = there;   // a setting only another version knows
            if (settings && !v) v = here;   // a line taken out of the file does not unset anything
            if (v) r[k] = *v;
        }
        return r;
    };
    return {one(base.vars, mine.vars, theirs.vars, true), one(base.binds, mine.binds, theirs.binds, false),
        one(base.own, mine.own, theirs.own, false)};
}

SettingsStore::Job SettingsStore::start(const Console& con) const {
    Job j;
    j.mine = con.state();
    j.base = base_;
    j.stamp = stamp_;
    return j;
}

SettingsStore::Job SettingsStore::run(Job j, std::string path, std::map<std::string, std::string> names) {
    Console::State theirs = j.base;
    const Stamp now = stampOf(path);
    if (now != j.stamp && now.size >= 0)
        if (ConfigFile c; readConfig(path, c)) theirs = c.data;
    j.result = merge(j.base, j.mine, theirs);
    j.ok = true;
    if (now.size < 0 || j.result.vars != theirs.vars || j.result.binds != theirs.binds || j.result.own != theirs.own)
        j.ok = writeWhole(path, configText(j.result, names, true));
    j.stamp = stampOf(path);
    return j;
}

bool SettingsStore::finish(Console& con, Job j) {
    failed_ = !j.ok;
    if (!j.ok) { retry_ = nowNs() + 5000000000LL; first_ = first_ ? first_ : 1; return false; }
    bool in = false;
    const Console::State now = con.state();
    for (auto& [k, v] : j.result.vars)   // unless it was changed again while the file was written
        if (auto m = j.mine.vars.find(k); m != j.mine.vars.end() && m->second != v && now.vars.at(k) == m->second) {
            con.set(k, v);
            in = true;
        }
    if (j.result.binds != j.mine.binds && now.binds == j.mine.binds) { con.setBinds(j.result.binds); in = true; }
    if (j.result.own != j.mine.own && now.own == j.mine.own) { con.own = j.result.own; in = true; }
    base_ = std::move(j.result);
    stamp_ = j.stamp;
    return in;
}

bool SettingsStore::load(Console& con, ConfigFile& was) {
    names_ = con.names();
    const Stamp s = stampOf(path);
    if (s.size < 0) return false;
    bool read = readConfig(path, was);
    for (int i = 0; !read && i < 20; i++) { Sleep(50); read = readConfig(path, was); }   // somebody else may have it open
    if (!read) {   // unreadable: put aside, never written over
        MoveFileExA(path.c_str(), (path + ".broken").c_str(), MOVEFILE_REPLACE_EXISTING);
        return false;
    }
    base_ = was.data;
    stamp_ = s;
    return true;
}

bool SettingsStore::tick(Console& con, i64 now) {
    if (job_.valid()) {
        if (job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
        return finish(con, job_.get());
    }
    if (con.revision != seen_) {
        seen_ = con.revision;
        last_ = now;
        if (!first_) first_ = now;
    }
    // once you pause, and every three seconds while a slider keeps moving
    const bool due = first_ && now > retry_ && (now - last_ > 400000000LL || now - first_ > 3000000000LL);
    if (!due && !look_) return false;
    first_ = 0;
    look_ = false;
    job_ = std::async(std::launch::async, run, start(con), path, names_);
    return false;
}

bool SettingsStore::flush(Console& con) {
    if (path.empty()) return true;
    if (job_.valid()) finish(con, job_.get());
    Job j = run(start(con), path, names_);
    const bool ok = j.ok;
    finish(con, std::move(j));
    first_ = 0;
    seen_ = con.revision;
    return ok;
}
