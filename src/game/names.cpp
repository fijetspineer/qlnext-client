#include "game/names.h"
#include "game/cgame.h"
#include <ctime>
#include <filesystem>
#include <fstream>

static constexpr size_t kNames = 24, kPeople = 4000, kNameLength = 64, kAliasLength = 32;   // kPeople: without an alias

static bool person(u64 id) { return id >> 32 == 0x01100001; }   // not a bot, a group or a server

static std::string tidy(std::string s, size_t most) {   // one line without spaces around it
    for (char& c : s) if (u8(c) < 32) c = ' ';
    const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    s = a == s.npos ? "" : s.substr(a, b - a + 1);
    if (s.size() > most) {   // never through the middle of a letter
        while (most > 0 && (u8(s[most]) & 0xc0) == 0x80) most--;
        s.resize(most);
    }
    return s;
}

static std::string dayText(i64 t) {
    const time_t v = time_t(t);
    const tm* d = localtime(&v);
    return d ? strf("%04d-%02d-%02d", d->tm_year + 1900, d->tm_mon + 1, d->tm_mday) : "1970-01-02";
}

static i64 dayOf(const std::string& s) {
    tm d{};
    if (sscanf(s.c_str(), "%d-%d-%d", &d.tm_year, &d.tm_mon, &d.tm_mday) != 3) return 0;
    d.tm_year -= 1900;
    d.tm_mon--;
    d.tm_hour = 12;
    d.tm_isdst = -1;
    return std::max(i64(mktime(&d)), i64(0));
}

static void order(std::vector<Names::Name>& v) {
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.last > b.last; });
    if (v.size() > kNames) v.resize(kNames);
}

static i64 lastSeen(const Names::Person& p) { return p.names.empty() ? 0 : p.names[0].last; }

static bool read(const std::string& path, std::map<u64, Names::Person>& all) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::string l;
    while (std::getline(f, l)) {
        char* at = nullptr;
        const u64 id = strtoull(l.c_str(), &at, 10);
        if (!person(id)) continue;
        auto word = [&] {
            while (*at == ' ' || *at == '\t') at++;
            const char* a = at;
            while (*at && u8(*at) > 32) at++;
            return std::string(a, size_t(at - a));
        };
        const std::string a = word();
        if (a == "alias") { all[id].alias = tidy(at, kAliasLength); continue; }
        const std::string b = word();
        Names::Name n{tidy(at, kNameLength), dayOf(a), dayOf(b)};
        if (n.last && !n.text.empty()) all[id].names.push_back(std::move(n));
    }
    std::vector<std::pair<i64, u64>> strangers;
    for (auto& [id, p] : all) {
        order(p.names);
        if (p.alias.empty()) strangers.push_back({lastSeen(p), id});
    }
    if (strangers.size() > kPeople) {   // whoever was not met for the longest time goes
        std::sort(strangers.begin(), strangers.end());
        strangers.resize(strangers.size() - kPeople);
        for (auto& s : strangers) all.erase(s.second);
    }
    return true;
}

static void save(const std::string& path, const std::map<u64, Names::Person>& all) {   // next to the old file first
    std::vector<std::pair<i64, u64>> v;
    for (auto& [id, p] : all) v.push_back({-lastSeen(p), id});
    std::sort(v.begin(), v.end());
    const std::string tmp = path + ".new";
    {
        std::ofstream f(tmp, std::ios::binary);
        f << "# People you met, by Steam account: first seen, last seen, name. An alias is what you call them.\n";
        for (auto& [t, id] : v) {
            const Names::Person& p = all.at(id);
            if (!p.alias.empty()) f << id << "\talias\t" << p.alias << '\n';
            for (auto& n : p.names) f << id << '\t' << dayText(n.first) << '\t' << dayText(n.last) << '\t' << n.text << '\n';
        }
        f.flush();
        if (!f) return;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
}

bool Names::open(const std::string& path) {
    stop();
    people_.clear();
    edits_++;
    path_ = path;
    const bool there = read(path, people_);
    kept_ = people_;
    quit_ = false;
    thread_ = std::thread([this] { write(); });
    return there;
}

void Names::stop() {
    if (!thread_.joinable()) return;
    { std::lock_guard l(m_); quit_ = true; }
    wake_.notify_one();
    thread_.join();
}

void Names::write() {
    std::unique_lock l(m_);
    for (;;) {
        wake_.wait(l, [&] { return quit_ || !fresh_.empty(); });
        if (fresh_.empty()) return;
        if (!quit_) wake_.wait_for(l, std::chrono::seconds(3), [&] { return quit_; });   // a whole server comes at once
        auto now = std::exchange(fresh_, {});
        l.unlock();
        for (auto& [id, p] : now)
            if (p.names.empty() && p.alias.empty()) kept_.erase(id);
            else kept_[id] = std::move(p);
        save(path_, kept_);
        l.lock();
    }
}

void Names::pass(u64 id) {
    if (!thread_.joinable()) return;
    { std::lock_guard l(m_); fresh_[id] = people_[id]; }
    wake_.notify_one();
}

void Names::seen(u64 id, const std::string& raw, i64 when) {
    const std::string name = tidy(raw, kNameLength), plain = stripColors(name);
    if (!person(id) || id == self || plain.empty()) return;
    auto& v = people_[id].names;
    const auto i = std::find_if(v.begin(), v.end(), [&](auto& n) { return stripColors(n.text) == plain; });   // other colours are no other name
    bool news = i == v.end() || i != v.begin();
    if (i == v.end()) v.push_back({name, when, when});
    else {
        i->first = std::min(i->first, when);
        if (when >= i->last) {
            news |= i->text != name || dayText(i->last) != dayText(when);
            i->text = name;
            i->last = when;
        }
    }
    if (!news) return;
    order(v);
    pass(id);
}

void Names::setAlias(u64 id, const std::string& raw) {
    std::string a = tidy(raw, kAliasLength);
    if (stripColors(a).empty()) a.clear();
    if (!person(id) || id == self || alias(id) == a) return;
    people_[id].alias = a;
    edits_++;
    pass(id);
}

const Names::Person* Names::find(u64 id) const {
    const auto i = people_.find(id);
    return i == people_.end() ? nullptr : &i->second;
}

static std::string plainAlias(const Names::Person& p) { return p.alias.empty() ? "" : lower(stripColors(p.alias)); }

std::vector<u64> Names::alike(u64 id) const {
    std::vector<u64> v;
    const Person* me = find(id);
    if (!me || me->alias.empty()) return v;
    const std::string a = plainAlias(*me);
    for (auto& [other, p] : people_) if (other != id && plainAlias(p) == a) v.push_back(other);
    std::stable_sort(v.begin(), v.end(), [&](u64 x, u64 y) { return lastSeen(*find(x)) > lastSeen(*find(y)); });
    return v;
}

std::string Names::called(u64 id, const std::string& name) const {
    if (!id || id == self || (show && !show->i)) return name;
    const Person* p = find(id);
    return p && !p->alias.empty() ? p->alias : name;
}

std::string Names::key(u64 id, const std::string& name) const {
    const Person* p = id && id != self ? find(id) : nullptr;
    if (p && !p->alias.empty()) return "=" + plainAlias(*p);
    return id ? "#" + std::to_string(id) : lower(stripColors(name));
}

bool Names::changed(u32& seen) const {
    const u32 now = edits_ + (show ? show->edits : 0);
    return std::exchange(seen, now) != now;
}

// ---- in the game -----------------------------------------------------------------------------------------------------
// The clan stands in front of the name, as in the original (cgame 0x1003e6da). Your alias for somebody replaces both.
void ClientGame::nameClient(Client& c) {
    const std::string full = c.clan.empty() ? c.real : c.clan + "^7 " + c.real;
    c.name = names ? names->called(c.steam, full) : full;
    c.called = c.name != full;
}

// A line that begins with somebody's name, with their alias in its place. who: whose line it is, -1 when nobody says.
std::string ClientGame::withAlias(std::string s, int who) const {
    for (int i = std::max(who, 0); i < (who < 0 ? 64 : std::min(who + 1, 64)); i++) {
        const Client& c = clients_[size_t(i)];
        if (!c.valid || !c.called || c.real.empty()) continue;
        const size_t at = s.find(c.real), end = at + c.real.size();
        if (at == s.npos) continue;
        // chat has signs in front of it, "(name)" for a team; other lines may begin with the same letters by accident
        if (who < 0 ? at != 0 || (end < s.size() && isalnum(u8(s[end]))) : at > s.find(": ")) continue;
        return s.replace(at, c.real.size(), c.name);
    }
    return s;
}
