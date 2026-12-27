// People by their Steam account: the names they were seen with on servers, and the alias you gave them. Kept in a text file that
// can be read and changed by hand. The game's thread only passes on what is new; another one writes the file.
#pragma once
#include "core/cvar.h"
#include <condition_variable>
#include <map>
#include <mutex>
#include <thread>

class Names {
public:
    struct Name { std::string text; i64 first = 0, last = 0; };   // when they were seen with it, in seconds since 1970
    struct Person { std::string alias; std::vector<Name> names; };   // the latest name first
    ~Names() { stop(); }
    bool open(const std::string& path);   // false when there was no file yet
    void stop();   // writes what is left
    void seen(u64 id, const std::string& name, i64 when);
    void setAlias(u64 id, const std::string& alias);   // empty takes it away; several accounts may have the same
    const Person* find(u64 id) const;
    std::string alias(u64 id) const { const Person* p = find(id); return p ? p->alias : ""; }
    std::vector<u64> alike(u64 id) const;   // the other accounts with the same alias, the one seen last first
    // What to show for somebody: the alias if there is one and cg_aliases is on
    std::string called(u64 id, const std::string& name) const;
    std::string key(u64 id, const std::string& name) const;   // the same for everything that is one person
    bool changed(u32& seen) const;   // true once after an alias or cg_aliases changed
    u64 self = 0;   // you: no alias, no history
    const Cvar* show = nullptr;   // cg_aliases
private:
    void pass(u64 id);
    void write();
    std::map<u64, Person> people_;
    u32 edits_ = 1;
    // what the writing thread works with
    std::string path_;
    std::map<u64, Person> kept_, fresh_;
    std::thread thread_;
    std::mutex m_;
    std::condition_variable wake_;
    bool quit_ = false;
};
