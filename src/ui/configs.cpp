// Reading, importing and finding Quake Live configs, and telling lightning servers apart.
#include "ui/menu.h"
#include <chrono>
#include <cctype>
#include <filesystem>
#include <fstream>
namespace stdfs = std::filesystem;

int configPart(const std::string& n0) {
    const std::string n = lower(n0);
    auto in = [&](std::initializer_list<const char*> l) {
        for (auto s : l) if (n == s) return true;
        return false;
    };
    // Settings that belong to the old engine's limits, to the machine, or to servers are left alone.
    if (in({
        "com_maxfps", "cl_packetdup", "r_vsync", "r_swapinterval", "r_gamma", "r_contrast", "r_mode", "r_fullscreen",
        "r_width", "r_height", "r_msaa", "r_renderscale", "ui_recent", "cl_cmdrate", "password", "rate",
        "cg_playerlean", "cg_speedometer", "cg_projectilenudge", "cg_autoprojectilenudge"
    }) || n.find("password") != n.npos || n.find("rcon") != n.npos)
        return 0;
    if (n == "sensitivity" || n.starts_with("m_") || n.starts_with("cl_mouse") || n.starts_with("cg_zoomsens"))
        return PART_MOUSE;
    if (in({"name", "model", "headmodel", "color1", "color2", "country", "handicap"})) return PART_PLAYER;
    if (n == "ui_hud" || n.starts_with("w_")) return PART_GAME;
    if (n.starts_with("r_") || n == "ui_look") return PART_VIDEO;
    if (n.starts_with("s_") || n == "cg_hitbeep" || n == "cg_killbeep") return PART_SOUND;
    if (n.starts_with("cg_")) return PART_GAME;
    return 0;
}

bool loadConfig(const std::string& path, const Console& con, ConfigFile& o) {
    std::error_code ec;
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    o = {};
    o.path = path;
    if (stdfs::file_size(path, ec) > 4u << 20) return false;
    o.name = stdfs::path(path).stem().string();
    o.time = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::file_clock::to_sys(stdfs::last_write_time(path, ec)).time_since_epoch()).count();
    std::string l;
    while (std::getline(f, l)) {
        auto a = Console::split(l);
        if (a.size() < 2) continue;
        std::string k = lower(a[0]);
        std::string v;
        for (size_t i = 2; i < a.size(); i++) v += (i > 2 ? " " : "") + a[i];
        if (k == "set" || k == "seta" || k == "setu" || k == "sets")
            o.vars[lower(a[1])] = v;
        else if (k == "bind")
            o.binds[Console::upper(a[1])] = v;
        else if (configPart(k)) { v = a[1]; o.vars[k] = v; }
    }
    for (auto& [k, v] : o.vars)
        if (configPart(k))
            (const_cast<Console&>(con).find(k) && const_cast<Console&>(con).find(k)->known ? o.used : o.unused)++;
    return !o.vars.empty() || !o.binds.empty();
}

std::vector<ConfigFile> findConfigs(const std::string& ql, const std::string& home, const Console& con) {
    std::vector<ConfigFile> r;
    std::error_code ec;
    auto scan = [&](const stdfs::path& d, const std::string& owner) {
        for (auto& e : stdfs::directory_iterator(d, ec))
            if (e.is_regular_file(ec) && iequals(e.path().extension().string(), ".cfg")
                && lower(e.path().filename().string()) != "server.cfg") {
                ConfigFile c;
                if (loadConfig(e.path().string(), con, c) && c.used + int(c.binds.size()) > 3) {
                    c.owner = owner;
                    r.push_back(std::move(c));
                }
            }
    };
    for (auto& e : stdfs::directory_iterator(ql, ec)) {
        const std::string id = e.path().filename().string();
        if (e.is_directory(ec) && std::all_of(id.begin(), id.end(), [](char c) { return isdigit(u8(c)); }))
            scan(e.path() / "baseq3", "Quake Live");
    }
    scan(stdfs::path(ql) / "baseq3", "Quake Live");
    scan(stdfs::path(home) / "configs", "qlnext");
    std::sort(r.begin(), r.end(), [](auto& a, auto& b) { return a.time > b.time; });
    // The game keeps its current settings in two halves; show them as the one thing they are.
    auto half = [&](const char* n) {
        return std::find_if(r.begin(), r.end(), [&](auto& c) { return c.owner == "Quake Live" && iequals(c.name, n); });
    };
    if (auto rep = half("repconfig"), qz = half("qzconfig"); rep != r.end() && qz != r.end()) {
        ConfigFile m = *rep;
        m.vars.insert(qz->vars.begin(), qz->vars.end());
        m.binds.insert(qz->binds.begin(), qz->binds.end());
        m.time = std::max(m.time, qz->time);
        m.used += qz->used;
        m.unused += qz->unused;
        m.name = "Your current settings";
        std::erase_if(r, [](auto& c) {
            return c.owner == "Quake Live" && (iequals(c.name, "repconfig") || iequals(c.name, "qzconfig"));
        });
        r.insert(r.begin(), std::move(m));
    }
    return r;
}

std::string importConfig(const ConfigFile& c, int parts, Console& con) {
    // unknown ones wait until the game registers them; only known settings are ever saved
    int n = 0, b = 0;
    for (auto& [k, v] : c.vars) {
        if (!(configPart(k) & parts)) continue;
        con.set(k, v);
        n += con.find(k)->known;
    }
    if (parts & PART_VIDEO) {
        if (auto v = c.get("r_enablebloom"); !v.empty())
            con.set("r_bloom", c.get("r_enablepostprocess", "1") == "0" ? "0" : v);
    }
    if (parts & PART_VIDEO && c.get("r_fastsky") == "1") {
        con.set("r_sky", "1");
        if (auto v = c.get("r_fastskycolor"); !v.empty()) con.set("r_skyColor", v);
    }
    if (parts & (PART_VIDEO | PART_GAME)) con.set("ui_preset", "");   // an imported look is your own
    if (parts & PART_BINDS && !c.binds.empty()) {
        for (auto& [k, v] : c.binds) { con.bind(k, v); b++; }
        if (con.binding("ESCAPE").empty()) con.bind("ESCAPE", "togglemenu");
    }
    return strf("Imported %s: %d settings and %d binds", c.name.c_str(), n, b);
}

bool isLgServer(const ServerInfo& s) {
    auto word = [](std::string t) {
        t = " " + lower(t) + " ";
        for (char& c : t) if (!isalnum(u8(c))) c = ' ';
        return t.find(" lg ") != t.npos || t.find(" x76 ") != t.npos || t.find(" lightning ") != t.npos;
    };
    return word(s.tags) || word(stripColors(s.name));
}
