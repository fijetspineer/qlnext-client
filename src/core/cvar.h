// Settings, commands and key bindings; the file they are kept in is core/settings.h. Names match Quake Live's, so an existing
// config carries over unchanged.
#pragma once
#include "core/base.h"
#include <atomic>
#include <map>
#include <memory>
#include <mutex>

struct Cvar {
    std::string name, value, def, help;
    float f = 0;
    int i = 0;
    bool archive = true, known = false, changed = false;
    u32 edits = 0;   // how often it was set
};

class Console {
public:
    using Args = std::vector<std::string>;
    // registers or returns
    Cvar* cvar(const std::string& name, const std::string& def, const std::string& help = "", bool archive = true);
    Cvar* find(std::string_view name) const;
    Cvar* find(const std::string& name) const { return find(std::string_view(name)); }

    // For names written in the program, and only those: the text always lies at the same place in memory, so the place is
    // enough to recognise it. Called a few hundred times a frame.
    Cvar* find(const char* name) const {
        const size_t at = size_t(reinterpret_cast<uintptr_t>(name) * 0x9e3779b97f4a7c15ull >> 52);
        for (size_t i = at, n = 0; n < 32; i = (i + 1) & 4095, n++) {
            const char* k = near_[i].name.load(std::memory_order_acquire);
            if (k == name) return near_[i].var;
            if (!k) break;
        }
        return remember(name, at);
    }
    void set(const std::string& name, const std::string& value);
    void command(const std::string& name, const std::string& help, std::function<void(const Args&)> fn);
    void exec(const std::string& text);   // one or more commands, separated by ; or newlines
    bool execFile(const std::string& path);   // runs every line, commands too
    struct State { std::map<std::string, std::string> vars, binds, own; };   // names in small letters, keys in capitals
    State state() const;   // everything that is kept
    std::map<std::string, std::string> names() const;   // how each setting is spelled
    void restore(const State& s);   // for undo
    std::vector<std::string> complete(const std::string& prefix) const;
    std::string helpFor(const std::string& name) const;
    void bind(const std::string& key, const std::string& cmd) { binds[upper(key)] = cmd; revision++; }
    void unbindCommand(const std::string& cmd) {
        std::erase_if(binds, [&](auto& b) {   // "weapon 6; ..." belongs to weapon 6, like on the Keys page
            const std::string first = b.second.substr(0, b.second.find(';'));
            return iequals(first.substr(0, first.find_last_not_of(' ') + 1), cmd);
        });
        revision++;
    }
    void setBinds(std::map<std::string, std::string> b) { binds = std::move(b); revision++; }

    std::string binding(const std::string& key) const {
        auto it = binds.find(upper(key));
        return it == binds.end() ? "" : it->second;
    }

    std::map<std::string, std::string> binds;   // change them only through the functions above
    std::map<std::string, std::string> own;   // your own look, kept while a preset is in use
    u64 revision = 1;   // goes up with every change that has to be saved
    std::function<void(const std::string&)> unknown;   // commands we do not own go to the server
    std::function<std::string(const std::string&)> locate;   // where "exec name" finds its file

    static std::string upper(std::string s) {
        for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32;
        return s == "SEMICOLON" ? ";" : s;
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
    Cvar* remember(const char* name, size_t at) const;
    struct Near { std::atomic<const char*> name{nullptr}; Cvar* var = nullptr; };
    mutable std::unique_ptr<Near[]> near_{new Near[4096]};   // only ever added to, so other threads can read it
    mutable std::mutex nearM_;
};
u32 parseColor(const std::string& s, u32 def);   // "0xRRGGBBAA"
