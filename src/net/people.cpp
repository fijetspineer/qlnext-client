#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>
#include "net/people.h"
#include "net/steam.h"
#include "net/steam_call.h"

// ---- the public profile page -------------------------------------------------------------------------------------
static std::string plainText(const std::string& s) {   // entities, tags and line breaks out
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '<') {
            const size_t e = s.find('>', i);
            if (e == s.npos) break;
            if (!o.empty() && o.back() != ' ') o += ' ';
            i = e;
        } else if (s[i] == '&') {
            const size_t e = s.find(';', i);
            if (e == s.npos || e - i > 8) { o += '&'; continue; }
            const std::string n = s.substr(i + 1, e - i - 1);
            if (n == "amp") o += '&';
            else if (n == "lt") o += '<';
            else if (n == "gt") o += '>';
            else if (n == "quot") o += '"';
            else if (n == "apos" || n == "#39") o += '\'';
            else if (n == "nbsp") o += ' ';
            i = e;
        } else if (u8(s[i]) < 32) {
            if (!o.empty() && o.back() != ' ') o += ' ';
        } else
            o += s[i];
    }
    while (!o.empty() && o.back() == ' ') o.pop_back();
    return o;
}

// Walks the document element by element. Names and texts are written by strangers, so nothing inside them may pass for an
// element of the page: only what is outside of CDATA counts, and only at the place where it belongs.
bool parseSteamProfile(const std::string& x, SteamProfile& o) {
    std::vector<std::string> path;
    std::string text;
    bool any = false;
    auto number = [](std::string s) { std::erase(s, ','); return float(atof(s.c_str())); };
    for (size_t i = 0; i < x.size();) {
        if (x[i] != '<') { text += x[i++]; continue; }
        if (x.compare(i, 9, "<![CDATA[") == 0) {
            const size_t e = x.find("]]>", i);
            if (e == x.npos) break;
            text.append(x, i + 9, e - i - 9);
            i = e + 3;
            continue;
        }
        const size_t e = x.find('>', i);
        if (e == x.npos) break;
        std::string tag = x.substr(i + 1, e - i - 1);
        i = e + 1;
        if (tag.empty() || tag[0] == '?' || tag[0] == '!') continue;
        if (tag[0] != '/') {
            const bool closed = tag.back() == '/';
            tag = tag.substr(0, tag.find_first_of(" \t\r\n/"));
            text.clear();
            if (closed) continue;
            path.push_back(tag);
            if (path.size() > 16) return false;
            if (path.size() == 3 && path[1] == "mostPlayedGames" && tag == "mostPlayedGame") o.games.emplace_back();
            continue;
        }
        if (path.empty() || path.back() != tag.substr(1)) return any;
        if (path[0] == "profile") {
            const std::string& n = path.back();
            if (path.size() == 2) {
                const std::string v = plainText(text);
                if (n == "steamID64") { o.id = strtoull(v.c_str(), nullptr, 10); any = o.id != 0; }
                else if (n == "steamID") o.name = v;
                else if (n == "stateMessage") o.status = v;
                else if (n == "privacyState") o.open = v == "public";
                else if (n == "vacBanned") o.vacBan = atoi(v.c_str()) != 0;
                else if (n == "tradeBanState") o.tradeBan = !v.empty() && v != "None";
                else if (n == "isLimitedAccount") o.limited = atoi(v.c_str()) != 0;
                else if (n == "memberSince") o.since = v;
                else if (n == "hoursPlayed2Wk") o.recentHours = v.empty() ? -1 : number(v);
                else if (n == "location") o.place = v;
                else if (n == "realname") o.realName = v;
            } else if (path.size() == 4 && path[1] == "mostPlayedGames" && !o.games.empty()) {
                auto& g = o.games.back();
                if (n == "gameName") g.name = plainText(text);
                else if (n == "hoursPlayed") g.recent = number(text);
                else if (n == "hoursOnRecord") g.total = number(text);
            }
        }
        text.clear();
        path.pop_back();
    }
    std::erase_if(o.games, [](auto& g) { return g.name.empty(); });
    return any;
}

void SteamPeople::webLoop() {
    const HINTERNET net = WinHttpOpen(L"qlnext", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (net) WinHttpSetTimeouts(net, 5000, 5000, 5000, 8000);
    const HINTERNET host = net ? WinHttpConnect(net, L"steamcommunity.com", INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    while (run_) {
        u64 id = 0;
        {
            std::unique_lock l(m_);
            webWake_.wait(l, [&] { return !run_ || !toLoad_.empty(); });
            if (!run_) break;
            id = toLoad_.back();   // what was clicked last is what is being looked at
            toLoad_.pop_back();
        }
        std::string body;
        // only the number of the profile is sent, no cookies and nothing about you
        const std::wstring path = L"/profiles/" + std::to_wstring(id) + L"/?xml=1&l=english";
        HINTERNET q = host ? WinHttpOpenRequest(host, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
        if (q) {
            DWORD off = WINHTTP_DISABLE_COOKIES;
            WinHttpSetOption(q, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
            { std::lock_guard l(m_); request_ = q; }
            DWORD code = 0, n = sizeof code;
            if (run_ && WinHttpSendRequest(q, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
                && WinHttpReceiveResponse(q, nullptr)
                && WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                    &code, &n, WINHTTP_NO_HEADER_INDEX) && code == 200) {
                char b[8192];
                DWORD got = 0;
                while (run_ && body.size() < 512 * 1024 && WinHttpReadData(q, b, sizeof b, &got) && got) body.append(b, got);
            }
            std::lock_guard l(m_);
            if (request_) WinHttpCloseHandle(q);   // otherwise stop() already did
            request_ = nullptr;
        }
        SteamProfile p;
        p.state = parseSteamProfile(body, p) && p.id == id ? SteamProfile::Ready : SteamProfile::Failed;
        std::lock_guard l(m_);
        auto& page = pages_[id];
        if (p.state == SteamProfile::Ready || page.p.state != SteamProfile::Ready) page.p = std::move(p);
        page.p.id = id;
        page.at = nowNs();
        page.queued = false;
    }
    if (host) WinHttpCloseHandle(host);
    if (net) WinHttpCloseHandle(net);
}

// ---- the Steam client --------------------------------------------------------------------------------------------
void SteamPeople::steamLoop() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    void* client = steam_->client();
    const int pipe = vcall<int>(client, 0), user = pipe ? vcall<int>(client, 2, pipe) : 0;   // a pipe belongs to one thread
    void* fr = user ? vcall<void*>(client, 8, user, pipe, "SteamFriends015") : nullptr;
    void* utils = user ? vcall<void*>(client, 9, pipe, "SteamUtils007") : nullptr;
    const HMODULE m = GetModuleHandleA("steamclient64.dll");
    auto next = reinterpret_cast<bool (*)(int, void*)>(reinterpret_cast<void*>(GetProcAddress(m, "Steam_BGetCallback")));
    auto drop = reinterpret_cast<void (*)(int)>(reinterpret_cast<void*>(GetProcAddress(m, "Steam_FreeLastCallback")));
    struct Wait { Key k; i64 since, again; };
    std::vector<Wait> open;
    i64 friendsAt = 0;
    while (run_ && fr && utils) {
        bool list = false;
        std::vector<u64> levels;
        {
            std::unique_lock l(m_);
            const bool busy = !open.empty() || !levelsWanted_.empty();
            steamWake_.wait_for(l, std::chrono::milliseconds(busy ? 60 : 500), [&] { return !run_ || !wanted_.empty(); });
            if (!run_) break;
            const i64 now = nowNs();
            for (auto& k : wanted_) open.push_back({k, now, 0});
            wanted_.clear();
            levels.assign(levelsWanted_.begin(), levelsWanted_.end());
            list = now - friendsAskedAt_ < 3000000000LL && now - friendsAt > 2000000000LL;
        }
        alignas(16) u8 cb[64];
        while (next && drop && next(pipe, cb)) drop(pipe);
        for (size_t i = 0; i < open.size() && run_;) {
            auto& w = open[i];
            const i64 now = nowNs();
            if (now < w.again) { i++; continue; }
            if (!w.again) vcall<bool>(fr, 37, w.k.id, false);   // have Steam look up somebody it does not know yet
            const int pic = vcall<int>(fr, w.k.large ? 36 : 35, w.k.id);
            u32 pw = 0, ph = 0;
            if (pic > 0 && vcall<bool>(utils, 5, pic, &pw, &ph) && pw > 0 && ph > 0 && pw <= 512 && ph <= 512) {
                Picture p{w.k.id, w.k.large, int(pw), int(ph), Bytes(size_t(pw) * ph * 4)};
                if (vcall<bool>(utils, 6, pic, p.rgba.data(), int(p.rgba.size()))) {
                    for (size_t a = 3; a < p.rgba.size(); a += 4) p.rgba[a] = 255;
                    std::lock_guard l(m_);
                    pictures_.push_back(std::move(p));
                    arrived_ = true;
                    open.erase(open.begin() + long(i));
                    continue;
                }
            }
            const i64 age = now - w.since;   // often at first, then ever more rarely; Steam may be busy or the person has none
            if (age > 60000000000LL) { open.erase(open.begin() + long(i)); continue; }
            w.again = now + std::clamp(age / 4, i64(60000000), i64(5000000000));
            i++;
        }
        for (u64 id : levels) {
            const int lv = vcall<int>(fr, 10, id);
            std::lock_guard l(m_);
            auto& page = pages_[id];
            if (lv > 0) levels_[id] = lv;
            if (lv > 0 || (page.at && nowNs() - page.at > 10000000000LL)) levelsWanted_.erase(id);
        }
        if (list) {
            friendsAt = nowNs();
            std::vector<SteamFriend> v;
            const int n = std::min(vcall<int>(fr, 3, 4), 2000);
            for (int i = 0; i < n && run_; i++) {
                SteamFriend f;
                vcall<u64*>(fr, 4, &f.id, i, 4);
                if (!valid(f.id)) continue;
                if (const char* s = vcall<const char*>(fr, 7, f.id)) f.name = s;
                f.online = vcall<int>(fr, 6, f.id) > 0;
                struct Game { u64 id; u32 ip; u16 port, query; u64 lobby; } g{};
                if (f.online && vcall<bool>(fr, 8, f.id, &g) && g.id) {
                    f.playing = (g.id & 0xffffff) == 282440;
                    f.elsewhere = !f.playing;
                    if (f.playing && g.ip && g.port)
                        f.server = strf("%u.%u.%u.%u:%u", g.ip >> 24, g.ip >> 16 & 255, g.ip >> 8 & 255, g.ip & 255, g.port);
                }
                v.push_back(std::move(f));
            }
            auto rank = [](const SteamFriend& f) { return f.playing ? 0 : f.elsewhere ? 1 : f.online ? 2 : 3; };
            std::sort(v.begin(), v.end(), [&](auto& a, auto& b) {
                if (rank(a) != rank(b)) return rank(a) < rank(b);
                const int c = lower(a.name).compare(lower(b.name));
                return c ? c < 0 : a.id < b.id;
            });
            std::lock_guard l(m_);
            friends_ = std::move(v);
        }
    }
    if (user) vcall<void>(client, 4, pipe, user);
    if (pipe) vcall<bool>(client, 1, pipe);
}

void SteamPeople::start(const Steam& s) {
    if (run_ || !s.ready()) return;
    steam_ = &s;
    run_ = true;
    steamThread_ = std::thread([this] { steamLoop(); });
    webThread_ = std::thread([this] { webLoop(); });
}

void SteamPeople::seed(std::vector<SteamProfile> k, std::vector<SteamFriend> f) {
    seeded_ = true;
    for (auto& p : k) pages_[p.id].p = p;
    friends_ = std::move(f);
}

void SteamPeople::stop() {
    if (!run_) return;
    {
        std::lock_guard l(m_);
        run_ = false;
        if (request_) { WinHttpCloseHandle(request_); request_ = nullptr; }
    }
    steamWake_.notify_all();
    webWake_.notify_all();
    if (steamThread_.joinable()) steamThread_.join();
    if (webThread_.joinable()) webThread_.join();
}

void SteamPeople::want(u64 id, bool large) {
    if (!run_ || !valid(id)) return;
    {
        std::lock_guard l(m_);
        if (!asked_.insert({id, large}).second) return;
        wanted_.push_back({id, large});
    }
    steamWake_.notify_one();
}

bool SteamPeople::take(Picture& o) {
    if (!arrived_.load(std::memory_order_acquire)) return false;
    std::lock_guard l(m_);
    if (pictures_.empty()) { arrived_ = false; return false; }
    o = std::move(pictures_.back());
    pictures_.pop_back();
    return true;
}

std::vector<SteamFriend> SteamPeople::friends() {
    std::lock_guard l(m_);
    friendsAskedAt_ = nowNs();
    return friends_;
}

bool SteamPeople::isFriend(u64 id) {
    std::lock_guard l(m_);
    friendsAskedAt_ = nowNs();
    return std::any_of(friends_.begin(), friends_.end(), [&](auto& f) { return f.id == id; });
}

SteamProfile SteamPeople::profile(u64 id) {
    SteamProfile r;
    r.id = id;
    if (seeded_) {
        if (auto i = pages_.find(id); i != pages_.end()) return i->second.p;
        r.state = SteamProfile::Failed;
        return r;
    }
    if (!run_ || !valid(id)) { r.state = SteamProfile::Failed; return r; }
    {
        std::lock_guard l(m_);
        auto& page = pages_[id];
        const i64 old = nowNs() - page.at, good = page.p.state == SteamProfile::Failed ? 20000000000LL : 300000000000LL;
        if (!page.queued && (!page.at || old > good)) {
            page.queued = true;
            toLoad_.push_back(id);
            if (!levels_.count(id)) levelsWanted_.insert(id);
        }
        r = page.p;
        if (auto i = levels_.find(id); i != levels_.end()) r.level = i->second;
        if (!page.queued) return r;
    }
    webWake_.notify_one();
    return r;
}
