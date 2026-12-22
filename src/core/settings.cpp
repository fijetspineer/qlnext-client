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
        "r_renderscale"}) || n.starts_with("cl_"))
        return PART_SYSTEM;
    if (n.starts_with("s_") || among(n, {"cg_hitbeep", "cg_killbeep", "cg_hitsound", "cg_hitvolume", "cg_hitpitch",
        "cg_hittune", "cg_killsound", "cg_killvolume", "cg_killtune"}))
        return PART_SOUND;
    if (n.starts_with("r_") || among(n, {"ui_look", "ui_preset", "ui_presetparts"})) return PART_VIDEO;
    if (n.starts_with("cg_") || n.starts_with("w_") || n == "ui_hud") return PART_GAME;
    return 0;
}

bool fromQuakeLive(const std::string& n0) {
    const std::string n = lower(n0);
    const int part = settingPart(n);
    return part && !(part & (PART_SYSTEM | PART_STATE)) && !among(n, {"r_gamma", "r_contrast", "cg_playerlean",
        "cg_speedometer", "cg_projectilenudge", "cg_autoprojectilenudge", "ui_preset", "ui_presetparts"});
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
        for (auto n : {"r_sharpen", "cg_enemyglow", "r_bloom"}) v[n] = "0";
    for (auto n : {"cg_straferesponse"}) v.erase(n);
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
    if (!readConfig(path, was)) {   // unreadable: put aside, never written over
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
