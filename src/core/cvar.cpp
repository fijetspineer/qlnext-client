#include "core/cvar.h"
#include <fstream>

static void assign(Cvar& c, const std::string& v) {
    c.value = v;
    c.f = float(atof(v.c_str()));
    c.i = v.starts_with("0x") ? int(strtoul(v.c_str(), nullptr, 16)) : atoi(v.c_str());
    c.changed = true;
    c.edits++;
}

Cvar* Console::cvar(const std::string& n, const std::string& def, const std::string& help, bool archive) {
    auto& p = vars_[lower(n)];
    if (!p) { p = std::make_unique<Cvar>(); assign(*p, def); }
    if (!p->known) {
        p->name = n;
        p->def = def;
        p->help = help;
        p->archive = archive;
        p->known = true;
    }
    return p.get();
}

static inline u8 small(char c) { return u8(c >= 'A' && c <= 'Z' ? c + 32 : c); }

static u32 nameHash(std::string_view n) {
    u32 h = 2166136261u;
    for (char c : n) h = (h ^ small(c)) * 16777619u;
    return h;
}

Cvar* Console::remember(const char* n, size_t at) const {
    Cvar* v = find(std::string_view(n));
    if (!v) return v;
    std::lock_guard l(nearM_);
    for (size_t i = at, k = 0; k < 32; i = (i + 1) & 4095, k++) {
        if (near_[i].name == n) break;
        if (near_[i].name) continue;
        near_[i].var = v;
        near_[i].name.store(n, std::memory_order_release);
        break;
    }
    return v;
}

Cvar* Console::find(std::string_view n) const {   // called a few hundred times per frame
    if (indexed_ != vars_.size()) {
        size_t cap = 256;
        while (cap < vars_.size() * 4) cap *= 2;
        index_.assign(cap, {0, nullptr});
        for (auto& [k, p] : vars_)
            if (p) {
                const u32 h = nameHash(k);
                size_t i = h & (cap - 1);
                while (index_[i].second) i = (i + 1) & (cap - 1);
                index_[i] = {h, p.get()};
            }
        indexed_ = vars_.size();
    }
    const u32 h = nameHash(n);
    for (size_t i = h & (index_.size() - 1); index_[i].second; i = (i + 1) & (index_.size() - 1))
        if (index_[i].first == h) {
            const std::string& m = index_[i].second->name;
            if (m.size() == n.size() && std::equal(m.begin(), m.end(), n.begin(), [](char a, char b) {
                return small(a) == small(b);
            }))
                return index_[i].second;
        }
    return nullptr;
}

void Console::set(const std::string& n, const std::string& v) {
    auto& p = vars_[lower(n)];
    if (!p) { p = std::make_unique<Cvar>(); p->name = n; }
    if (p->value != v) assign(*p, v);
}

void Console::command(const std::string& n, const std::string& help, std::function<void(const Args&)> fn) {
    cmds_[lower(n)] = {help, std::move(fn)};
}

Console::Args Console::split(const std::string& l) {
    Args a;
    std::string t;
    size_t i = 0;
    while (i < l.size()) {
        while (i < l.size() && u8(l[i]) <= 32) i++;
        if (i >= l.size() || (l[i] == '/' && i + 1 < l.size() && l[i + 1] == '/')) break;
        t.clear();
        if (l[i] == '"') {
            i++;
            while (i < l.size() && l[i] != '"') t += l[i++];
            i++;
        } else
            while (i < l.size() && u8(l[i]) > 32 && l[i] != '"') t += l[i++];
        a.push_back(t);
    }
    return a;
}

void Console::run(const Args& a) {
    if (a.empty()) return;
    std::string n = lower(a[0]);
    if (auto it = cmds_.find(n); it != cmds_.end()) { it->second.fn(a); return; }
    if ((n == "set" || n == "seta" || n == "sets" || n == "setu") && a.size() >= 2) {
        std::string v;
        for (size_t i = 2; i < a.size(); i++) v += (i > 2 ? " " : "") + a[i];
        set(a[1], v);
        return;
    }
    if (n == "bind" && a.size() >= 2) {
        if (a.size() == 2)
            logf("\"%s\" = \"%s\"", a[1].c_str(), binding(a[1]).c_str());
        else {
            std::string v;
            for (size_t i = 2; i < a.size(); i++) v += (i > 2 ? " " : "") + a[i];
            bind(a[1], v);
        }
        return;
    }
    if (n == "unbind" && a.size() == 2) { binds.erase(upper(a[1])); return; }
    if (n == "unbindall") { binds.clear(); return; }
    if (n == "vstr" && a.size() == 2) {
        if (Cvar* c = find(a[1])) exec(c->value);
        return;
    }
    if (n == "toggle" && a.size() >= 2) {
        Cvar* c = find(a[1]);
        if (a.size() == 2)
            set(a[1], c && c->i ? "0" : "1");
        else {
            size_t k = 2;
            for (size_t i = 2; i < a.size(); i++) if (c && c->value == a[i]) k = i + 1 < a.size() ? i + 1 : 2;
            set(a[1], a[k]);
        }
        return;
    }
    if (n == "reset" && a.size() == 2) {
        if (Cvar* c = find(a[1])) set(a[1], c->def);
        return;
    }
    if (n == "exec" && a.size() == 2) { execFile(locate ? locate(a[1]) : a[1]); return; }
    if (n == "echo") {
        std::string v;
        for (size_t i = 1; i < a.size(); i++) v += a[i] + " ";
        logf("%s", v.c_str());
        return;
    }
    if (Cvar* c = find(n)) {
        if (a.size() == 1)
            logf("\"%s\" is \"%s\"  default \"%s\"%s%s", c->name.c_str(), c->value.c_str(), c->def.c_str(),
                c->help.empty() ? "" : "  - ", c->help.c_str());
        else {
            std::string v;
            for (size_t i = 1; i < a.size(); i++) v += (i > 1 ? " " : "") + a[i];
            set(n, v);
        }
        return;
    }
    if (unknown) {
        std::string v;
        for (auto& s : a) v += (v.empty() ? "" : " ") + (s.find(' ') != s.npos ? "\"" + s + "\"" : s);
        unknown(v);
    }
}

void Console::exec(const std::string& t) {
    if (++depth_ > 16) {
        depth_--;
        logf("command nesting too deep, stopped");
        return;
    }
    std::string cur;
    bool q = false;
    for (size_t i = 0; i <= t.size(); i++) {
        char c = i < t.size() ? t[i] : '\n';
        if (c == '"') q = !q;
        if ((c == ';' && !q) || c == '\n' || c == '\r') {
            if (c != ';') q = false;
            Args a = split(cur);
            cur.clear();
            run(a);
        } else
            cur += c;
    }
    depth_--;
}

int Console::execFile(const std::string& path, bool configOnly) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (!configOnly) logf("cannot open %s", path.c_str());
        return 0;
    }
    std::string l;
    int n = 0;
    while (std::getline(f, l)) {
        Args a = split(l);
        if (a.empty()) continue;
        std::string k = lower(a[0]);
        if (configOnly && !k.starts_with("set") && k != "bind") continue;
        if (configOnly && k.starts_with("set") && a.size() >= 2
            && (lower(a[1]).find("password") != std::string::npos || lower(a[1]).find("rcon") != std::string::npos))
            continue;
        if (configOnly)
            run(a);
        else
            exec(l);
        n++;
    }
    return n;
}

bool Console::save(const std::string& path) {
    std::ofstream f(path);
    if (!f) return false;
    f << "// written by qlnext; edit while it is closed\n";
    for (auto& [k, c] : vars_)
        if (c->archive && c->known && c->value != c->def) f << "seta " << c->name << " \"" << c->value << "\"\n";
    f << "unbindall\n";
    for (auto& [k, v] : binds) f << "bind " << k << " \"" << v << "\"\n";
    return bool(f);
}

Console::State Console::state() const {
    State s;
    for (auto& [k, c] : vars_) s.vars[k] = c->value;
    s.binds = binds;
    return s;
}

void Console::restore(const State& s) {
    for (auto& [k, v] : s.vars) set(k, v);
    binds = s.binds;
}

std::vector<std::string> Console::complete(const std::string& p) const {
    std::vector<std::string> r;
    std::string q = lower(p);
    for (auto& [k, c] : vars_) if (c->known && k.starts_with(q)) r.push_back(c->name);
    for (auto& [k, c] : cmds_) if (k.starts_with(q)) r.push_back(k);
    std::sort(r.begin(), r.end());
    return r;
}

std::string Console::helpFor(const std::string& n) const {
    std::string k = lower(n);
    if (auto i = vars_.find(k); i != vars_.end()) return "= " + i->second->value + "  " + i->second->help;
    if (auto i = cmds_.find(k); i != cmds_.end()) return i->second.help;
    return {};
}

u32 parseColor(const std::string& s, u32 def) {
    if (s.size() < 8) return def;
    const size_t from = s[0] == '0' && (s[1] == 'x' || s[1] == 'X') ? 2 : 0;
    u32 v = 0;
    size_t n = 0;
    for (size_t i = from; i < s.size() && n < 9; i++, n++) {
        const char k = s[i];
        if (k >= '0' && k <= '9')
            v = v << 4 | u32(k - '0');
        else if ((k | 32) >= 'a' && (k | 32) <= 'f')
            v = v << 4 | u32((k | 32) - 'a' + 10);
        else
            break;
    }
    return n == 8 ? v : n == 6 ? v << 8 | 255 : def;
}
