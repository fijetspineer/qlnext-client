#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <tlhelp32.h>
#include "net/steam.h"
#include "net/steam_call.h"
#include <map>

static bool steamRunning() {
    // cannot tell: let Steam itself answer
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return true;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    bool found = false;
    for (BOOL ok = Process32FirstW(s, &e); ok && !found; ok = Process32NextW(s, &e))
        found = !_wcsicmp(e.szExeFile, L"steam.exe");
    CloseHandle(s);
    return found;
}

bool Steam::init(std::string& why) {
    if (user_) return true;
    // The process id Steam publishes in the registry can be stale, so look for the running program itself.
    if (!steamRunning()) { why = "Steam is not running. Start Steam and sign in, then try again."; return false; }
    std::string dll = findSteam() + "/steamclient64.dll";
    std::replace(dll.begin(), dll.end(), '/', '\\');
    if (GetFileAttributesA(dll.c_str()) == INVALID_FILE_ATTRIBUTES) {
        why = "Steam's client library was not found in its install folder.";
        return false;
    }
    SetEnvironmentVariableA("SteamAppId", "282440");
    SetEnvironmentVariableA("SteamGameId", "282440");
    HMODULE m = LoadLibraryExA(dll.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m) { why = strf("Could not load Steam's client library (error %lu).", GetLastError()); return false; }
    auto make = reinterpret_cast<void* (*)(const char*,
        int*)>(reinterpret_cast<void*>(GetProcAddress(m, "CreateInterface")));
    int rc = 0;
    client_ = make ? make("SteamClient017", &rc) : nullptr;
    if (!client_) { why = "This Steam version does not offer the interface Quake Live uses."; return false; }
    pipe_ = vcall<int>(client_, 0);
    huser_ = pipe_ ? vcall<int>(client_, 2, pipe_) : 0;
    if (!huser_) {
        why = "Steam is running but nobody is signed in.";
        if (pipe_) vcall<bool>(client_, 1, pipe_);
        pipe_ = 0;
        return false;
    }
    user_ = vcall<void*>(client_, 5, huser_, pipe_, "SteamUser018");
    friends_ = vcall<void*>(client_, 8, huser_, pipe_, "SteamFriends015");
    if (!user_) { why = "Steam did not grant access to the signed-in user."; return false; }
    if (!vcall<bool>(user_, 1)) {
        why = "Steam is offline. Go online in Steam to join servers.";
        user_ = nullptr;
        return false;
    }
    vcall<u64*>(user_, 2, &id_);
    return true;
}

bool Steam::again(std::string& why) {
    if (client_ && pipe_) vcall<bool>(client_, 1, pipe_);
    user_ = friends_ = workshop_ = nullptr;
    pipe_ = huser_ = 0;
    ticket_ = 0;
    return init(why);
}

Steam::~Steam() {
    cancelTicket();
    if (client_ && pipe_) {
        if (huser_) vcall<void>(client_, 4, pipe_, huser_);
        vcall<bool>(client_, 1, pipe_);
    }
}

AuthTicket Steam::newTicket() {
    AuthTicket t;
    if (!user_) return t;
    cancelTicket();
    Bytes b(4096);
    u32 len = 0;
    ticket_ = vcall<u32>(user_, 13, static_cast<void*>(b.data()), 4096, &len);
    b.resize(ticket_ ? len : 0);
    t.steamId = id_;
    t.ticket = std::move(b);
    return t;
}

void Steam::cancelTicket() {
    if (user_ && ticket_) vcall<void>(user_, 16, ticket_);
    ticket_ = 0;
}

std::string Steam::personaName() const {
    const char* s = friends_ ? vcall<const char*>(friends_, 0) : nullptr;
    return s ? s : "";
}

std::string Steam::country() const {   // two letters, from where Steam sees you; the original asks the same (0x460690)
    void* utils = user_ ? vcall<void*>(client_, 9, pipe_, "SteamUtils007") : nullptr;
    const char* s = utils ? vcall<const char*>(utils, 4) : nullptr;
    return s ? s : "";
}

// ---- Workshop -----------------------------------------------------------------------------------------------------------
void* Steam::workshop() const {
    if (!workshop_ && user_) workshop_ = vcall<void*>(client_, 26, huser_, pipe_, "STEAMUGC_INTERFACE_VERSION007");
    return workshop_;
}

Steam::Item Steam::item(u64 id) const {
    Item i;
    void* w = workshop();
    if (!w) return i;
    const u32 s = vcall<u32>(w, 52, id);   // 4 installed, 8 out of date, 16 downloading, 32 about to
    i.busy = s & (16 | 32);
    i.here = (s & 4) && !(s & 8) && !i.busy;
    if (i.busy) vcall<bool>(w, 54, id, &i.done, &i.total);
    return i;
}

bool Steam::fetchItem(u64 id) const { void* w = workshop(); return w && vcall<bool>(w, 55, id, true); }

std::string Steam::itemFolder(u64 id) const {
    void* w = workshop();
    char at[1024] = {};
    u64 size = 0;
    u32 when = 0;
    return w && vcall<bool>(w, 53, id, &size, at, u32(sizeof at), &when) ? at : "";
}

void Steam::findServers(const std::atomic<bool>& stop,
    const std::function<void(const std::vector<Address>&)>& found) const {
    if (!client_) return;
    // own pipe: Steam pipes belong to one thread
    int pipe = vcall<int>(client_, 0), user = pipe ? vcall<int>(client_, 2, pipe) : 0;
    if (!user) return;
    struct Response {
        virtual void responded(void*, int) {}
        virtual void failed(void*, int) {}
        virtual void complete(void*, int) { done = true; }
        bool done = false;
    } resp;
    // start of gameserveritem_t; the rest comes from asking each server directly
    struct Item {
        u16 port, queryPort;
        u32 ip;
        int ping;
    };
    HMODULE m = GetModuleHandleA("steamclient64.dll");
    auto next = reinterpret_cast<bool (*)(int,
        void*)>(reinterpret_cast<void*>(GetProcAddress(m, "Steam_BGetCallback")));
    auto drop = reinterpret_cast<void (*)(int)>(reinterpret_cast<void*>(GetProcAddress(m, "Steam_FreeLastCallback")));
    void* mm = vcall<void*>(client_, 11, user, pipe, "SteamMatchMakingServers002");
    void* req = mm ? vcall<void*>(mm, 0, 282440u, static_cast<void*>(nullptr), 0u, static_cast<void*>(&resp)) : nullptr;
    int taken = 0;
    auto take = [&] {
        std::vector<Address> v;
        for (int n = vcall<int>(mm, 11, req); taken < n; taken++)
            if (auto* it = vcall<Item*>(mm, 7, req, taken); it && it->ip)
                v.push_back({it->ip, it->port, it->queryPort});
        if (!v.empty()) found(v);
    };
    for (int i = 0; req && i < 100 && !stop && !resp.done; i++) {
        u8 cb[64];
        while (next && drop && next(pipe, cb)) drop(pipe);
        vcall<void>(client_, 19);
        take();
        if (i > 10 && !vcall<bool>(mm, 10, req)) break;
        Sleep(100);
    }
    if (req) take();
    if (req) vcall<void>(mm, 6, req);
    vcall<void>(client_, 4, pipe, user);
    vcall<bool>(client_, 1, pipe);
}

// ---- server browser ------------------------------------------------------------------------------------------
void ServerBrowser::stop() {
    stop_ = true;
    if (t_.joinable()) t_.join();
}

void ServerBrowser::refresh(std::vector<std::string> extra) {
    stop();
    stop_ = false;
    busy_ = true;
    {
        std::lock_guard l(m_);
        list_.clear();
        status_ = "Asking for servers";
    }
    t_ = std::thread([this, extra] { run(extra); busy_ = false; });
}

std::vector<ServerInfo> ServerBrowser::list() { std::lock_guard l(m_); return list_; }

void ServerBrowser::seed(std::vector<ServerInfo> k, std::map<std::string, std::vector<ServerPlayer>> p) {
    std::lock_guard l(m_);
    list_ = std::move(k);
    players_ = std::move(p);
    status_ = strf("%zu servers", list_.size());
}

std::string ServerBrowser::status() { std::lock_guard l(m_); return status_; }

void ServerBrowser::run(std::vector<std::string> extra) {
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    DWORD to = 50;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&to), 4);
    int big = 1 << 20;
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<char*>(&big), 4);
    BOOL off = FALSE;
    DWORD got = 0;
    WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, nullptr, 0, &got, nullptr, nullptr);
    std::mutex fm;
    std::vector<Steam::Address> fresh;
    std::atomic<bool> feeding{steam && steam->ready()};
    std::thread feeder;
    if (feeding)
        feeder = std::thread([&] {
            steam->findServers(stop_, [&](auto& v) {
                std::lock_guard l(fm);
                fresh.insert(fresh.end(), v.begin(), v.end());
            });
            feeding = false;
        });
    struct Q {
        std::string addr;
        i64 sent = 0, first = 0;
        int tries = 0;
        bool done = false;
        Bytes challenge;
    };
    std::map<u64, Q> q;
    auto key = [](const sockaddr_in& a) { return u64(a.sin_addr.s_addr) << 16 | a.sin_port; };
    auto name = [](const sockaddr_in& a) {
        char b[32];
        inet_ntop(AF_INET, &a.sin_addr, b, 32);
        return strf("%s:%d", b, ntohs(a.sin_port));
    };
    auto resolve = [](const std::string& h, sockaddr_in& a) {
        size_t c = h.rfind(':');
        addrinfo hint{}, *r = nullptr;
        hint.ai_family = AF_INET;
        hint.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(h.substr(0, c).c_str(), c == h.npos ? "27960" : h.substr(c + 1).c_str(), &hint, &r) || !r)
            return false;
        memcpy(&a, r->ai_addr, sizeof a);
        freeaddrinfo(r);
        return true;
    };
    for (auto& e : extra) {
        sockaddr_in a;
        if (resolve(e, a)) q[key(a)].addr = name(a);
    }
    sockaddr_in master{};
    bool haveMaster = !feeding && resolve("hl2master.steampowered.com:27011", master);
    std::string last = "0.0.0.0:0";
    i64 masterSent = 0;
    int masterTries = 0;
    bool masterDone = !haveMaster;
    std::vector<char> buf(8192);
    const i64 t0 = nowNs();
    int answered = 0;
    while (!stop_ && nsToMs(nowNs() - t0) < 14000) {
        i64 now = nowNs();
        {
            std::lock_guard l(fm);
            for (auto& a : fresh) {
                sockaddr_in x{};
                x.sin_family = AF_INET;
                x.sin_addr.s_addr = htonl(a.ip);
                x.sin_port = htons(a.query ? a.query : a.port);
                auto& e = q[key(x)];
                x.sin_port = htons(a.port);
                e.addr = name(x);
            }
            fresh.clear();
        }
        if (!masterDone && now - masterSent > 1200000000LL) {
            if (masterTries++ > 2)
                masterDone = true;
            else {
                std::string f = "\\appid\\282440";
                Bytes b{0x31, 0xff};
                b.insert(b.end(), last.begin(), last.end());
                b.push_back(0);
                b.insert(b.end(), f.begin(), f.end());
                b.push_back(0);
                sendto(s, reinterpret_cast<char*>(b.data()), int(b.size()), 0, reinterpret_cast<sockaddr*>(&master),
                    sizeof master);
                masterSent = now;
            }
        }
        int burst = 0, open = 0;
        for (auto& [k, e] : q) {
            if (e.done || e.tries >= 3) continue;
            open++;
            if (now - e.sent < 900000000LL || burst >= 40) continue;
            Bytes b{0xff, 0xff, 0xff, 0xff, 'T'};
            for (char c : std::string("Source Engine Query")) b.push_back(u8(c));
            b.push_back(0);
            b.insert(b.end(), e.challenge.begin(), e.challenge.end());
            sockaddr_in a{};
            a.sin_family = AF_INET;
            a.sin_addr.s_addr = u32(k >> 16);
            a.sin_port = u16(k);
            sendto(s, reinterpret_cast<char*>(b.data()), int(b.size()), 0, reinterpret_cast<sockaddr*>(&a), sizeof a);
            e.sent = nowNs();
            e.tries++;
            burst++;
        }
        if (masterDone && !open && !feeding) break;
        for (int i = 0; i < 64; i++) {
            sockaddr_in a;
            int al = sizeof a, n = recvfrom(s, buf.data(), int(buf.size()), 0, reinterpret_cast<sockaddr*>(&a), &al);
            if (n <= 0) break;
            i64 at = nowNs();
            const u8* d = reinterpret_cast<u8*>(buf.data());
            if (haveMaster && key(a) == key(master)) {
                if (n < 6 || d[4] != 0x66) continue;
                masterTries = 0;
                for (int p = 6; p + 6 <= n; p += 6) {
                    sockaddr_in x{};
                    memcpy(&x.sin_addr, d + p, 4);
                    memcpy(&x.sin_port, d + p + 4, 2);
                    last = name(x);
                    if (last == "0.0.0.0:0") { masterDone = true; break; }
                    if (q.size() < 1500) q[key(x)].addr = last;
                }
                masterSent = masterDone ? at : 0;
                continue;
            }
            auto it = q.find(key(a));
            if (it == q.end() || it->second.done || n < 6) continue;
            Q& e = it->second;
            if (d[4] == 'A' && n >= 9) {
                e.challenge.assign(d + 5, d + 9);
                e.sent = 0;
                e.tries = std::max(0, e.tries - 1);
                continue;
            }
            if (d[4] != 'I') continue;
            ServerInfo v;
            v.address = e.addr;
            v.ping = int(double(at - e.sent) / 1e6);
            int p = 6;
            auto str = [&] {
                std::string r;
                while (p < n && d[p]) r += char(d[p++]);
                p++;
                return r;
            };
            v.name = str();
            v.map = str();
            str();
            v.game = str();
            p += 2;
            if (p + 7 > n) continue;
            v.players = d[p];
            v.maxPlayers = d[p + 1];
            v.bots = d[p + 2];
            v.password = d[p + 5];
            v.secure = d[p + 6];
            p += 7;
            str();
            if (p < n) {
                u8 f = d[p++];
                if (f & 0x80) p += 2;
                if (f & 0x10) p += 8;
                if (f & 0x40) { p += 2; str(); }
                if (f & 0x20) v.tags = str();
            }
            e.done = true;
            answered++;
            std::lock_guard l(m_);
            queryPort_[v.address] = ntohs(a.sin_port);
            list_.push_back(std::move(v));
        }
        { std::lock_guard l(m_); status_ = strf("%d of %zu servers answered", answered, q.size()); }
    }
    if (feeder.joinable()) {
        const bool was = stop_;
        stop_ = true;
        feeder.join();
        stop_ = was;
    }
    closesocket(s);
    WSACleanup();
    std::lock_guard l(m_);
    if (q.empty())
        status_ = "The server directory did not answer. You can still connect by address.";
    else
        status_ = strf("%d servers", answered);
}

// ---- players on one server --------------------------------------------------------------------------------------
std::vector<ServerPlayer> ServerBrowser::players(const std::string& a) {
    std::lock_guard l(m_);
    auto i = players_.find(a);
    return i == players_.end() ? std::vector<ServerPlayer>{} : i->second;
}

i64 ServerBrowser::answeredAt(const std::string& a) {
    std::lock_guard l(m_);
    auto i = answered_.find(a);
    return i == answered_.end() ? 0 : i->second;
}

void ServerBrowser::stopAsking() {
    { std::lock_guard l(m_); askStop_ = true; }
    askCv_.notify_all();
    if (ask_.joinable()) ask_.join();
}

void ServerBrowser::askPlayers(const std::string& a) {
    { std::lock_guard l(m_); askFor_ = a; }
    askCv_.notify_all();
    if (ask_.joinable()) return;
    ask_ = std::thread([this] {
        WSADATA w;
        WSAStartup(MAKEWORD(2, 2), &w);
        std::vector<u8> buf(8192);
        while (!askStop_) {
            std::string a;
            u16 port = 0;
            {
                std::unique_lock l(m_);
                askCv_.wait(l, [&] { return askStop_ || !askFor_.empty(); });
                if (askStop_) break;
                a.swap(askFor_);
                if (auto i = queryPort_.find(a); i != queryPort_.end()) port = i->second;
            }
            const size_t c = a.rfind(':');
            sockaddr_in to{};
            to.sin_family = AF_INET;
            if (c == a.npos || inet_pton(AF_INET, a.substr(0, c).c_str(), &to.sin_addr) != 1) continue;
            to.sin_port = htons(port ? port : u16(atoi(a.c_str() + c + 1)));
            SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            DWORD ms = 400;
            setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&ms), 4);
            connect(s, reinterpret_cast<sockaddr*>(&to), sizeof to);
            u8 q[9] = {0xff, 0xff, 0xff, 0xff, 'U', 0xff, 0xff, 0xff, 0xff};
            for (int tries = 0; tries < 5 && !askStop_; tries++) {
                send(s, reinterpret_cast<char*>(q), 9, 0);
                const int n = recv(s, reinterpret_cast<char*>(buf.data()), int(buf.size()), 0);
                if (n < 6) continue;
                if (buf[4] == 'A' && n >= 9) { memcpy(q + 5, buf.data() + 5, 4); continue; }
                if (buf[4] != 'D') continue;
                std::vector<ServerPlayer> v;
                int p = 6;
                while (p < n && v.size() < 64) {
                    p++;
                    ServerPlayer x;
                    while (p < n && buf[size_t(p)]) x.name += char(buf[size_t(p++)]);
                    p++;
                    if (p + 8 > n) break;
                    memcpy(&x.score, &buf[size_t(p)], 4);
                    memcpy(&x.seconds, &buf[size_t(p) + 4], 4);
                    p += 8;
                    v.push_back(std::move(x));
                }
                std::sort(v.begin(), v.end(), [](auto& x, auto& y) { return x.score > y.score; });
                std::lock_guard l(m_);
                players_[a] = std::move(v);
                answered_[a] = nowNs();
                break;
            }
            closesocket(s);
        }
        WSACleanup();
    });
}
