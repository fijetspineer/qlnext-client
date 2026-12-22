// Finding configs and taking them over, and telling lightning servers apart.
#include "ui/menu.h"
#include <cctype>
#include <windows.h>
#include <filesystem>
#include <fstream>
namespace stdfs = std::filesystem;

bool loadConfig(const std::string& path, const Console& con, ConfigFile& o) {
    if (!readConfig(path, o)) return false;
    for (auto& [k, v] : o.data.vars) {
        if (o.version ? !(settingPart(k) & PART_ALL) : !settingPart(k)) continue;
        const Cvar* c = con.find(k);
        (c && c->known && (o.version || fromQuakeLive(k)) ? o.used : o.unused)++;
    }
    return true;
}

std::vector<ConfigFile> findConfigs(const std::string& ql, const std::string& home, const std::string& exeDir,
    const Console& con) {
    std::vector<ConfigFile> r;
    std::error_code ec;
    auto scan = [&](const stdfs::path& d, const std::string& owner) {
        for (auto& e : stdfs::directory_iterator(d, ec))
            if (e.is_regular_file(ec) && iequals(e.path().extension().string(), ".cfg")
                && lower(e.path().filename().string()) != "server.cfg") {
                ConfigFile c;
                if (loadConfig(e.path().string(), con, c) && c.used + int(c.data.binds.size()) > 3) {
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
    scan(stdfs::path(home) / "configs", "Saved by you");
    if (ConfigFile c; !exeDir.empty() && !stdfs::equivalent(exeDir, home, ec)
        && loadConfig(exeDir + "/qlnext.cfg", con, c)) {   // versions before 0.13 kept everything next to the program
        c.owner = "Older version";
        c.name = "Settings next to the program";
        r.push_back(std::move(c));
    }
    std::sort(r.begin(), r.end(), [](auto& a, auto& b) {   // yours first, then the newest
        const bool x = a.owner == "Saved by you", y = b.owner == "Saved by you";
        return x != y ? x : a.time > b.time;
    });
    // The game keeps its current settings in two halves; show them as the one thing they are.
    auto half = [&](const char* n) {
        return std::find_if(r.begin(), r.end(), [&](auto& c) { return c.owner == "Quake Live" && iequals(c.name, n); });
    };
    if (auto rep = half("repconfig"), qz = half("qzconfig"); rep != r.end() && qz != r.end()) {
        ConfigFile m = *rep;
        m.data.vars.insert(qz->data.vars.begin(), qz->data.vars.end());
        m.data.binds.insert(qz->data.binds.begin(), qz->data.binds.end());
        m.time = std::max(m.time, qz->time);
        m.used += qz->used;
        m.unused += qz->unused;
        m.name = "Your Quake Live settings";
        std::erase_if(r, [](auto& c) {
            return c.owner == "Quake Live" && (iequals(c.name, "repconfig") || iequals(c.name, "qzconfig"));
        });
        r.insert(std::find_if(r.begin(), r.end(), [](auto& c) { return c.owner != "Saved by you"; }), std::move(m));
    }
    return r;
}

std::string importConfig(ConfigFile c, int parts, Console& con) {
    int n = 0;
    const bool ours = c.version > 0;
    const std::set<std::string> theirs = ours ? std::set<std::string>{} : [&] {   // what the translation adds is wanted too
        std::set<std::string> before, added;
        for (auto& [k, v] : c.data.vars) if (!onlyHere(k)) before.insert(k);
        const bool foreign = translateConfig(c);
        for (auto& [k, v] : c.data.vars) if (!before.count(k) || !foreign) added.insert(k);
        // a look of its own: what only this client has goes back to normal first
        if (foreign && c.data.vars.size() > 60)
            for (auto& [k, name] : con.names())
                if (onlyHere(k) && (settingPart(k) & parts & (PART_VIDEO | PART_GAME)) && (k.starts_with("r_") || k.starts_with("cg_enemy")
                    || k.starts_with("cg_team") || k.starts_with("cg_beam") || k.starts_with("cg_ch") || k.starts_with("cg_crosshair")
                    || k.starts_with("cg_gun")))
                    con.set(k, con.find(k)->def);
        return added;
    }();
    auto wanted = [&](const std::string& k) { return (settingPart(k) & parts) && (ours || fromQuakeLive(k) || theirs.count(k)); };
    if (ours) {
        if (c.version < 7)   // these left out what was at its default
            for (auto& [k, name] : con.names()) if (wanted(k)) c.data.vars.try_emplace(k, con.find(k)->def);
        upgradeConfig(c, float(GetSystemMetrics(SM_CYSCREEN)) / float(std::max(GetSystemMetrics(SM_CXSCREEN), 1)));
    }
    const int look = PART_VIDEO | PART_GAME;
    for (auto& [k, v] : c.data.vars) {
        const Cvar* x = con.find(k);
        if (!x || !x->known || !wanted(k)) continue;
        con.set(k, v);
        n++;
    }
    if (!ours && parts & PART_VIDEO) {
        if (c.get("r_fastsky") == "1") {
            con.set("r_sky", "1");
            if (auto v = c.get("r_fastskycolor"); !v.empty()) con.set("r_skyColor", v);
        }
    }
    if (ours && (parts & look) == look && !c.data.vars.count("ui_preset"))
        con.set("ui_preset", "");
    else if (ours && (parts & look) == look)
        con.own = c.data.own;
    else if (parts & look)
        con.set("ui_preset", "");   // an imported look is your own
    if (parts & PART_BINDS && !c.data.binds.empty()) {
        if (ours)
            con.setBinds(c.data.binds);
        else
            for (auto& [k, v] : c.data.binds) con.bind(k, v);
        if (con.binding("ESCAPE").empty()) con.bind("ESCAPE", "togglemenu");
    }
    return strf("Loaded %s: %d settings and %d keys", c.name.c_str(), n,
        parts & PART_BINDS ? int(c.data.binds.size()) : 0);
}

bool isLgServer(const ServerInfo& s) {
    auto word = [](std::string t) {
        t = " " + lower(t) + " ";
        for (char& c : t) if (!isalnum(u8(c))) c = ' ';
        return t.find(" lg ") != t.npos || t.find(" x76 ") != t.npos || t.find(" lightning ") != t.npos;
    };
    return word(s.tags) || word(stripColors(s.name));
}
