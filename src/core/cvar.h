// Settings, commands, key bindings and config files. Names match Quake Live's, so an existing
// config carries over unchanged.
#pragma once
#include "core/base.h"
#include <map>

struct Cvar {
    std::string name, value, def, help;
    float f = 0;
    int i = 0;
    bool archive = true, known = false, changed = false;
};

class Console {
public:
    using Args = std::vector<std::string>;
    // registers or returns
    Cvar* cvar(const std::string& name, const std::string& def, const std::string& help = "", bool archive = true);
    Cvar* find(std::string_view name) const;
    void set(const std::string& name, const std::string& value);
    void command(const std::string& name, const std::string& help, std::function<void(const Args&)> fn);
    void exec(const std::string& text);   // one or more commands, separated by ; or newlines
    // configOnly takes settings and binds, never actions; returns lines used
    int execFile(const std::string& path, bool configOnly = false);
    bool save(const std::string& path);
    struct State { std::map<std::string, std::string> vars, binds; };
    State state() const;
    void restore(const State& s);   // for undo
    std::vector<std::string> complete(const std::string& prefix) const;
    std::string helpFor(const std::string& name) const;
    void bind(const std::string& key, const std::string& cmd) { binds[upper(key)] = cmd; }

    std::string binding(const std::string& key) const {
        auto it = binds.find(upper(key));
        return it == binds.end() ? "" : it->second;
    }

    std::map<std::string, std::string> binds;
    std::function<void(const std::string&)> unknown;   // commands we do not own go to the server
    std::function<std::string(const std::string&)> locate;   // where "exec name" finds its file

    static std::string upper(std::string s) {
        for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32;
        return s;
    }

    static Args split(const std::string& line);
private:
    void run(const Args& a);
    std::map<std::string, std::unique_ptr<Cvar>> vars_;
    struct Cmd { std::string help; std::function<void(const Args&)> fn; };
    std::map<std::string, Cmd> cmds_;
    int depth_ = 0;
    mutable std::vector<std::pair<u32, Cvar*>> index_;
    mutable size_t indexed_ = 0;
};
u32 parseColor(const std::string& s, u32 def);   // "0xRRGGBBAA"
