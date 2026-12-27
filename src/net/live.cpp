#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <avrt.h>
#include "net/live.h"

// ---- pure-server checksums (MD4 folded to 32 bits, as the server computes them) ------------------------
static int blockChecksum(const Bytes& in) {
    Bytes b = in;
    u64 bits = u64(in.size()) * 8;
    b.push_back(0x80);
    while (b.size() % 64 != 56) b.push_back(0);
    for (int i = 0; i < 8; i++) b.push_back(u8(bits >> (i * 8)));
    u32 s[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    auto rol = [](u32 x, int n) { return x << n | x >> (32 - n); };
    for (size_t p = 0; p < b.size(); p += 64) {
        u32 x[16];
        memcpy(x, &b[p], 64);
        u32 a = s[0], B = s[1], c = s[2], d = s[3];
        auto F = [&](u32& w, u32 q, u32 r, u32 t, int k, int n) { w = rol(w + ((q & r) | (~q & t)) + x[k], n); };
        auto G = [&](u32& w, u32 q, u32 r, u32 t, int k, int n) {
            w = rol(w + ((q & r) | (q & t) | (r & t)) + x[k] + 0x5a827999, n);
        };
        auto H = [&](u32& w, u32 q, u32 r, u32 t, int k, int n) { w = rol(w + (q ^ r ^ t) + x[k] + 0x6ed9eba1, n); };
        for (int i = 0; i < 16; i += 4) {
            F(a, B, c, d, i, 3);
            F(d, a, B, c, i + 1, 7);
            F(c, d, a, B, i + 2, 11);
            F(B, c, d, a, i + 3, 19);
        }
        for (int i = 0; i < 4; i++) {
            G(a, B, c, d, i, 3);
            G(d, a, B, c, i + 4, 5);
            G(c, d, a, B, i + 8, 9);
            G(B, c, d, a, i + 12, 13);
        }
        for (int i : {0, 2, 1, 3}) {
            H(a, B, c, d, i, 3);
            H(d, a, B, c, i + 8, 9);
            H(c, d, a, B, i + 4, 11);
            H(B, c, d, a, i + 12, 15);
        }
        s[0] += a;
        s[1] += B;
        s[2] += c;
        s[3] += d;
    }
    return int(s[0] ^ s[1] ^ s[2] ^ s[3]);
}

int pakChecksum(const Bytes& c) { return blockChecksum(c); }

int pakPureChecksum(const Bytes& c, int feed) {
    Bytes b(4);
    memcpy(b.data(), &feed, 4);
    b.insert(b.end(), c.begin(), c.end());
    return blockChecksum(b);
}

// ---- what people paste to each other ---------------------------------------------------------------------
bool serverLink(const std::string& text, std::string& address, std::string& password) {
    auto trim = [](std::string s) {
        const char* no = " \t\r\n\"'`<>";
        const size_t a = s.find_first_not_of(no), b = s.find_last_not_of(no);
        return a == s.npos ? std::string() : s.substr(a, b - a + 1);
    };
    auto good = [&](const std::string& s) {   // a number or a name, and maybe a port
        const size_t c = s.find(':');
        const std::string host = s.substr(0, c), port = c == s.npos ? "" : s.substr(c + 1);
        auto only = [](const std::string& x, const char* more) {
            return !x.empty() && std::all_of(x.begin(), x.end(), [&](char k) { return isdigit(u8(k)) || (more && (isalpha(u8(k)) || strchr(more, k))); });
        };
        return (host.find('.') != host.npos || host == "localhost") && only(host, "-.") && (c == s.npos || only(port, nullptr));
    };
    std::string at, pw;
    const std::string all = trim(text);
    if (const size_t i = lower(all).find("steam://connect/"); i != all.npos) {
        at = all.substr(i + 16);
        at = at.substr(0, at.find_first_of(" \t\r\n"));
        if (const size_t s = at.find('/'); s != at.npos) { pw = at.substr(s + 1); at.resize(s); }
    } else if (all.find_first_of(" ;") == all.npos)
        at = all;
    else {
        std::string word, before;
        for (size_t i = 0; i <= all.size(); i++) {
            if (i < all.size() && !strchr(" \t\r\n;", all[i])) { word += all[i]; continue; }
            word = trim(word);
            if (word.empty()) continue;
            if (before == "connect") at = word;
            else if (before == "password") pw = word;
            before = lower(word);
            if (before[0] == '/' || before[0] == '\\') before.erase(0, 1);
            word.clear();
        }
    }
    if (!good(at)) return false;
    address = at;
    password = pw;
    return true;
}

// ---- lifetime --------------------------------------------------------------------------------------------
LiveClient::LiveClient() {
    wakeEv_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    huffmanInit();
}

LiveClient::~LiveClient() {
    disconnect();
    WSACleanup();
    CloseHandle(wakeEv_);
}

void LiveClient::wake() {
    wokeAt_ = nowNs();
    woke_ = true;
    SetEvent(wakeEv_);
}

std::string LiveClient::message() const { std::lock_guard l(m_); return msg_; }

bool LiveClient::connect(const std::string& a, const std::string& ui, AuthTicket t) {
    disconnect();
    address = a;
    std::string host = a, port = "27960";
    if (size_t c = a.rfind(':'); c != a.npos) { host = a.substr(0, c); port = a.substr(c + 1); }
    addrinfo hint{}, *res = nullptr;
    hint.ai_family = AF_INET;
    hint.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host.c_str(), port.c_str(), &hint, &res) || !res) {
        std::lock_guard l(m_);
        msg_ = "Cannot find server " + a;
        return false;
    }
    memcpy(addr_, res->ai_addr, sizeof addr_);
    freeaddrinfo(res);
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    int big = 1 << 20;
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<char*>(&big), 4);
    setsockopt(s, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<char*>(&big), 4);
    DWORD to = 100;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&to), 4);
    // ignore ICMP "port unreachable" resets
    BOOL off = FALSE;
    DWORD got = 0;
    WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, nullptr, 0, &got, nullptr, nullptr);
    sockaddr_in any{};
    any.sin_family = AF_INET;
    bind(s, reinterpret_cast<sockaddr*>(&any), sizeof any);
    sock_ = s;
    {
        std::lock_guard l(m_);
        userinfo_ = ui;
        ticket_ = std::move(t);
        msg_ = "Contacting " + a;
        challenge_ = 0;
        qport_ = u16(nowNs() / 1000);
        lastSend_ = 0;
        lastRecv_ = nowNs();
        outSeq_ = 1;
        inSeq_ = 0;
        fragSeq_ = 0;
        frag_.clear();
        parser_.reset();
        for (auto& r : reliable_) r.clear();
        reliableSeq_ = reliableAck_ = serverId_ = checksumFeed_ = 0;
        snapValid_ = false;
        lastSnapMsg_ = -1;
        lastSnapTime_ = 0;
        cmdNum_ = 0;
        cmds_.fill({});
        outs_.fill({});
        events_.clear();
        hasEvents_.store(false, std::memory_order_relaxed);
        cmdSeq_.store(0, std::memory_order_relaxed);
        pendingDemo_.clear();
        offsets_.clear();
        ages_.clear();
        gaps_.clear();
        snapMs_ = 25;
        later_.clear();
        flood_ = 0;
        lead_ = 5;
        clockOk_ = false;
        lastTime_ = 0;
        lossWin_.clear();
        st_ = {};
        bytesIn_ = bytesOut_ = 0;
        rateAt_ = nowNs();
        refused_.clear();
        cut_ = false;
        state_ = LinkState::Challenging;
    }
    run_ = true;
    rx_ = std::thread([this] { rxLoop(); });
    tx_ = std::thread([this] { txLoop(); });
    return true;
}

void LiveClient::disconnect(const std::string& why) {
    if (run_) {
        {
            std::lock_guard l(m_);
            if (state_ >= LinkState::AwaitingGamestate) {
                addReliable("disconnect");
                for (int i = 0; i < 3; i++) writePacket(nowNs());
            }
            if (!why.empty()) msg_ = why;
        }
        run_ = false;
    }
    if (rx_.joinable()) rx_.join();
    if (tx_.joinable()) tx_.join();
    if (sock_ != ~0ull) { closesocket(SOCKET(sock_)); sock_ = ~0ull; }
    state_ = LinkState::Off;
    demoClose();
}

void LiveClient::fail(std::string why, bool cut) { msg_ = std::move(why); cut_ = cut; state_ = LinkState::Off; }

void LiveClient::sendRaw(const Bytes& b) {
    sendto(SOCKET(sock_), reinterpret_cast<const char*>(b.data()), int(b.size()), 0, reinterpret_cast<sockaddr*>(addr_),
        sizeof(sockaddr_in));
    bytesOut_ += i64(b.size());
    st_.packetsOut++;
}

// ---- handshake ----------------------------------------------------------------------------------------------
void LiveClient::sendConnect(i64 now) {
    if (now - lastSend_ < 1000000000LL) return;
    lastSend_ = now;
    Bytes b(4, 0xff);
    auto put = [&](std::string_view s) { b.insert(b.end(), s.begin(), s.end()); };
    if (state_ == LinkState::Challenging) {
        put("getchallenge ");
        for (int i = 0; i < 8; i++) b.push_back(u8(ticket_.steamId >> (i * 8)));
        b.insert(b.end(), ticket_.ticket.begin(), ticket_.ticket.end());
        sendRaw(b);
        return;
    }
    // The connect string travels Huffman-compressed with the same adaptive coder family; the server decodes from byte
    // 12.
    std::string body = "connect \"" + userinfo_ + "\\protocol\\91\\qport\\" + std::to_string(qport_) + "\\challenge\\"
        + std::to_string(challenge_) + "\"";
    put(body);
    huffmanAdaptiveCompress(b, 12);
    sendRaw(b);
}

void LiveClient::onConnectionless(const u8* d, int n) {
    std::string s(reinterpret_cast<const char*>(d + 4), size_t(n - 4));
    if (size_t z = s.find('\0'); z != s.npos) s.resize(z);
    size_t nl = s.find('\n');
    std::string line = s.substr(0, nl), rest = nl == s.npos ? "" : s.substr(nl + 1);
    if (line.starts_with("challengeResponse") && state_ == LinkState::Challenging) {
        challenge_ = atoi(line.c_str() + 17);
        state_ = LinkState::Connecting;
        lastSend_ = 0;
        msg_ = "Connecting";
    } else if (line.starts_with("connectResponse") && state_ == LinkState::Connecting) {
        state_ = LinkState::AwaitingGamestate;
        msg_ = "Waiting for game state";
        lastSend_ = 0;
    } else if (line == "print") {
        while (!rest.empty() && u8(rest.back()) <= 32) rest.pop_back();
        logf("server: %s", stripColors(rest).c_str());
        if (state_ >= LinkState::AwaitingGamestate || state_ == LinkState::Off) return;
        // It says the same to every attempt: a wrong password or a ban does not get better by asking for 15 seconds. Only
        // a challenge it no longer knows is worth another try, with a new one.
        const std::string low = lower(rest);
        const bool again = low.find("challenge") != low.npos;
        if (low.find("server is full") != low.npos || (!again && rest == refused_ && state_ == LinkState::Connecting)) { fail(rest); return; }
        msg_ = refused_ = rest;
        if (again) { state_ = LinkState::Challenging; lastSend_ = 0; }
    } else if (line.starts_with("disconnect") && state_ >= LinkState::AwaitingGamestate && nowNs() - lastRecv_ > 3000000000LL)
        fail("Server disconnected", true);
}

// ---- receive ---------------------------------------------------------------------------------------------------
void LiveClient::rxLoop() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    std::vector<u8> buf(65536);
    while (run_) {
        sockaddr_in from;
        int fl = sizeof from;
        int n = recvfrom(SOCKET(sock_), reinterpret_cast<char*>(buf.data()), int(buf.size()), 0,
            reinterpret_cast<sockaddr*>(&from), &fl);
        if (n < 4) continue;
        i64 at = nowNs();
        const auto* a = reinterpret_cast<sockaddr_in*>(addr_);
        if (from.sin_addr.s_addr != a->sin_addr.s_addr || from.sin_port != a->sin_port) continue;
        std::vector<DemoRec> recs;
        {
            std::lock_guard l(m_);
            bytesIn_ += n;
            st_.packetsIn++;
            onPacket(buf.data(), n, at);
            if (!pendingDemo_.empty()) recs.swap(pendingDemo_);
        }
        // Perform demo disk writes strictly outside m_ so NTFS flushes never stall the render thread.
        if (!recs.empty()) flushDemo(recs);
    }
}

void LiveClient::onPacket(u8* d, int n, i64 at) {
    u32 seq;
    memcpy(&seq, d, 4);
    if (seq == 0xffffffff) { onConnectionless(d, n); return; }
    if (state_ < LinkState::AwaitingGamestate) return;
    bool fr = seq & 0x80000000u;
    seq &= 0x7fffffff;
    int hdr = 4;
    u16 fs = 0, fl = 0;
    if (fr) {
        if (n < 8) return;
        memcpy(&fs, d + 4, 2);
        memcpy(&fl, d + 6, 2);
        hdr = 8;
    }
    if (int(seq) <= inSeq_) return;   // duplicate or late
    lastRecv_ = at;
    if (fr) {
        if (int(seq) != fragSeq_) { fragSeq_ = int(seq); frag_.clear(); }
        if (fs != frag_.size() || hdr + fl > n) return;
        frag_.insert(frag_.end(), d + hdr, d + hdr + fl);
        if (fl == 1300) return;
        lossWin_.push_back({at, int(seq) - inSeq_ - 1});
        inSeq_ = int(seq);
        Bytes full(4);
        memcpy(full.data(), &seq, 4);
        full.insert(full.end(), frag_.begin(), frag_.end());
        frag_.clear();
        fragSeq_ = 0;
        onMessage(full, int(seq), at);
        return;
    }
    lossWin_.push_back({at, int(seq) - inSeq_ - 1});
    inSeq_ = int(seq);
    Bytes full(d, d + n);
    onMessage(full, int(seq), at);
}

static void scramble(Bytes& b, size_t from, u8 key, const std::string& s) {
    size_t k = 0;
    for (size_t i = from; i < b.size(); i++) {
        if (k >= s.size()) k = 0;
        u8 c = s.empty() ? 0 : u8(s[k]);
        if (c > 127 || c == '%') c = '.';
        k++;
        key ^= u8(c << (i & 1));
        b[i] ^= key;
    }
}

struct ParserSink : MessageSink {
    LiveClient* c;
    bool sawSnap = false;
    Snapshot snap;
    bool gs = false;
    void onGamestate() override { gs = true; }

    void onServerCommand(int seq, const std::string& s) override {
        LiveClient::Event e;
        e.kind = 1;
        e.text = s;
        e.seq = seq;
        c->events_.push_back(std::move(e));
        c->hasEvents_.store(true, std::memory_order_release);
        if (s.starts_with("cs 1 ")) {
            std::string v = infoValue(s.substr(5 + (s.size() > 5 && s[5] == '"')), "sv_serverid");
            if (!v.empty()) c->serverId_ = atoi(v.c_str());
        }
        if (s.starts_with("disconnect")) {
            std::string why = s.size() > 11 ? s.substr(11) : "";
            std::erase(why, '"');
            const std::string low = lower(why);   // "Server quit", "Server crashed: ...", "timed out"; anything else means you
            c->fail(why.empty() ? "Server disconnected" : why, why.empty() || low.starts_with("server ") || low.find("timed out") != low.npos);
        }
    }

    void onSnapshot(const Snapshot& s) override { sawSnap = true; snap = s; }
};

void LiveClient::onMessage(Bytes& b, int seq, i64 at) {
    size_t real = b.size();
    b.resize(real + 16);
    Msg m;
    m.beginRead(b.data() + 4, int(real) - 4);
    int ack = m.readLong();
    b.resize(real);
    scramble(b, 8, u8(u8(challenge_) ^ b[0]), reliable_[size_t(ack & (kMaxReliable - 1))]);
    // Bits are addressed relative to the start of the datagram on the wire, so keep the 4-byte sequence in front.
    b.resize(real + 16);
    m.beginRead(b.data() + 4, int(real) - 4);
    ParserSink s;
    s.c = this;
    if (!parser_.parse(m, seq, s)) {
        const std::string why = "Bad data from server: " + parser_.error;
        addReliable("disconnect");   // or it would keep our place for minutes
        for (int i = 0; i < 3; i++) writePacket(at);
        fail(why);
        return;
    }
    if (!recordDir.empty() || demo_) {
        DemoRec dr;
        dr.seq = seq;
        dr.data.assign(b.data() + 4, b.data() + real);
        dr.gs = s.gs;
        if (s.gs) dr.map = infoValue(parser_.gs.cs[0], "mapname");
        pendingDemo_.push_back(std::move(dr));
    }
    reliableAck_ = std::max(reliableAck_, std::min(parser_.reliableAcknowledge, reliableSeq_));
    if (s.gs) {
        Event e;
        e.kind = 0;
        e.gs = std::make_shared<Gamestate>(parser_.gs);
        events_.clear();
        events_.push_back(std::move(e));
        hasEvents_.store(true, std::memory_order_release);
        serverId_ = atoi(infoValue(parser_.gs.cs[1], "sv_serverid").c_str());
        checksumFeed_ = parser_.gs.checksumFeed;
        state_ = LinkState::Loading;
        msg_ = "Loading map";
        snapValid_ = false;
        clockOk_ = false;
        offsets_.clear();
        ages_.clear();
        lead_ = 5;
        lastTime_ = 0;
        cmdNum_ = 0;
        cmds_.fill({});
        for (auto& o : outs_) o.cmdNum = 0;
    }
    if (s.sawSnap) {
        if (lastSnapTime_) {
            int dt = s.snap.serverTime - lastSnapTime_;
            if (dt > 0 && dt < 200) {
                gaps_.push_back(dt);
                if (gaps_.size() > 15) gaps_.pop_front();
                auto v = gaps_;
                std::nth_element(v.begin(), v.begin() + long(v.size() / 2), v.end());
                snapMs_ = v[v.size() / 2];
            }
        }
        lastSnapTime_ = s.snap.serverTime;
        lastSnapMsg_ = seq;
        snapValid_ = true;
        clockSample(at, s.snap.serverTime);
        viewSample(s.snap);
        for (int i = 0; i < kPacketBackup; i++) {
            auto& o = outs_[size_t((outSeq_ - 1 - i) & (kPacketBackup - 1))];
            if (o.at && s.snap.ps.commandTime >= o.serverTime) { st_.ping = int(double(at - o.at) / 1e6); break; }
        }
        s.snap.ping = st_.ping;
        Event e;
        e.kind = 2;
        e.snap = std::move(s.snap);
        events_.push_back(std::move(e));
        hasEvents_.store(true, std::memory_order_release);
    }
}

// Recordings use the game's own format, so they play here and in Quake Live alike.
void LiveClient::demoWrite(int seq, const u8* d, int n, bool gs, const std::string& mapName) {
    if (gs) {
        demoClose();
        if (!recordDir.empty()) {
            SYSTEMTIME t;
            GetLocalTime(&t);
            std::string map = lower(mapName);
            std::erase_if(map, [](char c) { return !isalnum(u8(c)) && c != '_' && c != '-'; });
            CreateDirectoryA(recordDir.c_str(), nullptr);
            demoPath_ = recordDir + strf("\\%s-%04d_%02d_%02d-%02d_%02d_%02d.dm_91", map.c_str(), t.wYear, t.wMonth,
                t.wDay, t.wHour, t.wMinute, t.wSecond);
            demo_ = fopen((demoPath_ + ".tmp").c_str(), "wb");
            if (demo_) setvbuf(demo_, nullptr, _IOFBF, 256 * 1024);
            keep_ = false;
            demoName_.clear();
        }
    }
    if (demo_) {
        fwrite(&seq, 4, 1, demo_);
        fwrite(&n, 4, 1, demo_);
        fwrite(d, 1, size_t(n), demo_);
    }
}

void LiveClient::flushDemo(std::vector<DemoRec>& recs) {
    std::lock_guard l(demoM_);
    for (auto& r : recs) demoWrite(r.seq, r.data.data(), int(r.data.size()), r.gs, r.map);
}

void LiveClient::demoClose() {
    if (demo_) {
        int e[2] = {-1, -1};
        fwrite(e, 4, 2, demo_);
        fclose(demo_);
        demo_ = nullptr;
        const std::string part = demoPath_ + ".tmp";
        if (!demoName_.empty()) {   // never over an older one
            std::string to = recordDir + "\\" + demoName_;
            for (int i = 2; GetFileAttributesA((to + ".dm_91").c_str()) != INVALID_FILE_ATTRIBUTES && i < 1000; i++)
                to = recordDir + "\\" + demoName_ + strf("-%d", i);
            demoPath_ = to + ".dm_91";
        }
        if (recordAll || keep_) MoveFileExA(part.c_str(), demoPath_.c_str(), MOVEFILE_REPLACE_EXISTING);
        else DeleteFileA(part.c_str());
    }
}

bool LiveClient::keepDemo(const std::string& name) {
    std::lock_guard l(demoM_);
    if (!demo_) return false;
    keep_ = true;
    if (!name.empty()) {
        demoName_ = name.substr(0, name.rfind(".dm_") == name.npos ? 80 : std::min(name.rfind(".dm_"), size_t(80)));
        for (char& c : demoName_) if (strchr("\\/:*?\"<>|", c) || u8(c) < 32) c = '_';
    }
    return true;
}

std::string LiveClient::stopDemo() {
    std::lock_guard l(demoM_);
    if (!demo_) return "";
    keep_ = true;
    demoClose();
    return demoPath_.substr(demoPath_.find_last_of("\\/") + 1);
}

void LiveClient::drain(MessageSink& sink, Gamestate& gs) {
    if (!hasEvents_.load(std::memory_order_acquire)) return;
    std::vector<Event> ev;
    {
        std::lock_guard l(m_);
        hasEvents_.store(false, std::memory_order_relaxed);
        ev.swap(events_);
    }
    for (auto& e : ev) {
        if (e.kind == 0) {
            gs = *e.gs;
            sink.onGamestate();
        } else if (e.kind == 1)
            sink.onServerCommand(e.seq, e.text);
        else
            sink.onSnapshot(e.snap);
    }
}

void LiveClient::loaded() {
    std::lock_guard l(m_);
    if (state_ != LinkState::Loading) return;
    if (atoi(infoValue(parser_.gs.cs[1], "sv_pure").c_str())) sendPure();   // before the first movement, or it starts over
    state_ = LinkState::Active;
    msg_.clear();
}

// ---- clock: render just behind the newest data, by exactly as much as this connection's jitter needs ---------------
void LiveClient::clockSample(i64 at, int st) {
    offsets_.push_back({at, double(at) / 1e6 - st});
    // If ten snapshots in a row all sit well above the old floor, the server's clock moved (it stalled, or the
    // route changed). That is not jitter: forget the old timing instead of adding delay to hide it.
    if (offsets_.size() > 10 && clockOk_) {
        double lo = 1e18;
        for (size_t i = offsets_.size() - 10; i < offsets_.size(); i++) lo = std::min(lo, offsets_[i].second);
        if (lo > base_ + 12) offsets_.erase(offsets_.begin(), offsets_.end() - 10);
    }
    while (!offsets_.empty() && at - offsets_.front().first > 3000000000LL) offsets_.pop_front();
    std::vector<double> v;
    v.reserve(offsets_.size());
    for (auto& o : offsets_) v.push_back(o.second);
    std::sort(v.begin(), v.end());
    base_ = v.front();
    jitter_ = v[size_t(double(v.size() - 1) * 0.95)] - v.front();
    clockOk_ = true;
}

// How far enemies are drawn ahead of the usual "one update behind". The server judges a shot against where everybody
// was at the moment on the player's screen, but it remembers only its last four positions, 75 ms. With a longer way
// there it uses the oldest one it has, and shots land beside what was aimed at. So the picture moves forward by what is
// missing, at the price of a small, measured prediction error (test_view). It never passes the server's own present:
// there it would not look back at all.
void LiveClient::viewSample(const Snapshot& s) {
    constexpr int kFollow = 4096;
    constexpr double kMemory = 75;
    if (s.ps.pm_type == 0 && !(s.ps.pm_flags & kFollow) && clockOk_)
        for (int i = cmdNum_; i > std::max(cmdNum_ - kCmdBackup, 0); i--)
            if (auto& c = cmds_[size_t(i & (kCmdBackup - 1))]; c.serverTime == s.ps.commandTime) {
                ages_.push_back(
                    float(s.serverTime - (double(cmdAt_[size_t(i & (kCmdBackup - 1))]) / 1e6 - base_ - snapMs_)));
                if (ages_.size() > 80) ages_.pop_front();
                break;
            }
    double want = viewAhead < 0 ? 5 : double(viewAhead);
    if (ages_.size() >= 20) {
        std::vector<float> v(ages_.begin(), ages_.end());
        std::sort(v.begin(), v.end());
        const double late = double(v[v.size() * 3 / 4]), soon = double(v[v.size() / 10]);
        if (viewAhead < 0) want = std::max(want, late - kMemory);
        want = std::min(want, soon - snapMs_);
        st_.rewind = float(late - lead_);
    }
    want = std::clamp(want, 0.0, 45.0);
    lead_ += std::clamp(want - lead_, -0.25, 0.25);
    st_.ahead = float(lead_);
}

double LiveClient::serverTime(i64 now) {
    std::lock_guard l(m_);
    if (!clockOk_) return 0;
    now = std::max(now, lastTimeAt_);   // two threads ask, and whoever is let in second may have read the clock first
    // a late update is bridged by prediction; only what is beyond that costs delay
    const double room = std::clamp(lead_ + 5, 12.0, 50.0);
    double delay = snapMs_ - lead_ + std::clamp(jitter_ + lead_ - room, 0.0, 60.0) + double(extraDelay),
        want = double(now) / 1e6 - base_ - delay;
    st_.delay = float(delay);
    st_.jitter = float(jitter_);
    const double off = want - lastTime_ - double(now - lastTimeAt_) / 1e6;
    if (off < -150 && off > -3000 && lastTime_ > 0) {
        // The server is behind what we thought, after a lag spike. Going back would send no commands until that time is
        // reached again, and everybody would see you freeze. So time runs at half speed until it fits.
        lastTime_ += double(now - lastTimeAt_) / 2e6;
        lastTimeAt_ = now;
        return lastTime_;
    }
    if (lastTime_ == 0 || std::fabs(off) > 150) {
        lastTime_ = want;
        lastTimeAt_ = now;
        return want;
    }
    // never jumps: at most 2% faster or slower
    double dt = double(now - lastTimeAt_) / 1e6, t = lastTime_ + dt, err = want - t;
    t += std::clamp(err, -0.02 * dt, 0.02 * dt);
    lastTime_ = std::max(t, lastTime_);
    lastTimeAt_ = now;
    return lastTime_;
}

void LiveClient::commandsAfter(int t, std::vector<Usercmd>& r, double* ms) {
    std::lock_guard l(m_);
    if (ms) *ms = lastCmdAt_ ? double(nowNs() - lastCmdAt_) / 1e6 : 0;
    r.clear();
    for (int i = std::max(cmdNum_ - kCmdBackup + 1, 1); i <= cmdNum_; i++) {
        auto& c = cmds_[size_t(i & (kCmdBackup - 1))];
        if (c.serverTime > t) r.push_back(c);
    }
}

std::vector<Usercmd> LiveClient::commandsAfter(int t, double* ms) {
    std::vector<Usercmd> r;
    commandsAfter(t, r, ms);
    return r;
}

LinkStats LiveClient::stats() {
    std::lock_guard l(m_);
    i64 now = nowNs();
    while (!lossWin_.empty() && now - lossWin_.front().first > 5000000000LL) lossWin_.pop_front();
    int lost = 0;
    for (auto& x : lossWin_) lost += x.second;
    st_.loss = lossWin_.empty() ? 0 : 100.0f * float(lost) / float(lost + int(lossWin_.size()));
    if (now - rateAt_ > 1000000000LL) {
        double s = double(now - rateAt_) / 1e9;
        st_.kbpsIn = float(double(bytesIn_) / 128 / s);
        st_.kbpsOut = float(double(bytesOut_) / 128 / s);
        bytesIn_ = bytesOut_ = 0;
        rateAt_ = now;
    }
    return st_;
}

// ---- send
// --------------------------------------------------------------------------------------------------------------
void LiveClient::addReliable(const std::string& s) {
    if (reliableSeq_ - reliableAck_ >= kMaxReliable - 1) return;
    reliableSeq_++;
    reliable_[size_t(reliableSeq_ & (kMaxReliable - 1))] = s.substr(0, 1000);
}

void LiveClient::command(const std::string& s) {
    std::lock_guard l(m_);
    if (state_ < LinkState::AwaitingGamestate) return;
    if (later_.empty() && roomFor(nowNs())) { addReliable(s); return; }
    if (later_.size() < 32) later_.push_back(s);
    else logf("too many commands at once, left out: %s", s.c_str());
}

// The server counts too, one off per second, and drops whoever reaches ten. What does not fit waits its turn.
bool LiveClient::roomFor(i64 now) {
    flood_ = std::max(flood_ - double(now - floodAt_) / 1e9, 0.0);
    floodAt_ = now;
    if (flood_ >= 8) return false;
    flood_ += 1;
    return true;
}

void LiveClient::sendPure() {
    // Reply to sv_pure with the packs we actually read: the module pack, "@", every pack the server also has, then a
    // combined check value.
    std::vector<int> have;
    Lexer lx(parser_.gs.cs[1]);
    std::string list = infoValue(parser_.gs.cs[1], "sv_paks");
    std::vector<int> want;
    {
        Lexer w(list);
        std::string t;
        while (w.next(t)) want.push_back(int(strtol(t.c_str(), nullptr, 10)));
    }
    int bin = 0;
    // Identical packs can exist both in the game folder and the Workshop folder; the server refuses duplicates.
    for (auto& p : pakCrcs_) {
        int c = pakChecksum(p);
        for (int w : want)
            if (w == c) {
                int pure = pakPureChecksum(p, checksumFeed_);
                if (std::find(have.begin(), have.end(), pure) == have.end()) have.push_back(pure);
                if (&p == &pakCrcs_[0]) bin = pure;
                break;
            }
    }
    std::string s = strf("cp %d %d @ ", serverId_, bin);
    int x = checksumFeed_, n = 0;
    for (int v : have) {
        s += std::to_string(v) + " ";
        x ^= v;
        n++;
    }
    s += std::to_string(x ^ n) + " ";
    addReliable(s);
}

void LiveClient::transmit(Bytes data) {   // data starts after the 6-byte header (sequence, qport)
    auto head = [&](u32 seq, Bytes& p) {
        p.resize(6);
        memcpy(p.data(), &seq, 4);
        memcpy(p.data() + 4, &qport_, 2);
    };
    if (data.size() < 1300) {
        Bytes p;
        head(u32(outSeq_), p);
        p.insert(p.end(), data.begin(), data.end());
        outSeq_++;
        sendRaw(p);
        return;
    }
    for (size_t o = 0;; ) {
        size_t n = std::min(data.size() - o, size_t(1300));
        Bytes p;
        head(u32(outSeq_) | 0x80000000u, p);
        u16 a = u16(o), l = u16(n);
        p.resize(10);
        memcpy(p.data() + 6, &a, 2);
        memcpy(p.data() + 8, &l, 2);
        p.insert(p.end(), data.begin() + long(o), data.begin() + long(o + n));
        sendRaw(p);
        o += n;
        if (n != 1300) break;
    }
    outSeq_++;
}

void LiveClient::writePacket(i64 now) {
    Msg m;
    m.beginWrite(16384);
    m.writeLong(serverId_);
    m.writeLong(inSeq_);
    m.writeLong(parser_.serverCommandSequence);
    // Retail reports a self-check status here (128 = original client, no tampering seen), masked with the
    // acknowledged command number. We are not the original client, so we say 0 rather than claim that.
    constexpr u8 kSelfCheckStatus = 0;
    m.writeByte(kSelfCheckStatus ^ u8(parser_.serverCommandSequence));
    for (int i = reliableAck_ + 1; i <= reliableSeq_ && m.curSize < 12000; i++) {   // the rest once these have arrived
        m.writeByte(clc_clientCommand);
        m.writeLong(i);
        m.writeString(reliable_[size_t(i & (kMaxReliable - 1))]);
    }
    const Out& old = outs_[size_t((outSeq_ - 1 - packetDup) & (kPacketBackup - 1))];
    int count = state_ == LinkState::Active ? std::min(cmdNum_ - old.cmdNum, kMaxPacketUsercmds) : 0;
    if (count >= 1) {
        m.writeByte(snapValid_ && lastSnapMsg_ == inSeq_ ? clc_move : clc_moveNoDelta);
        m.writeByte(count);
        u32 key = u32(checksumFeed_) ^ u32(inSeq_) ^ hashReliable(parser_.lastCommand(), 32);
        Usercmd from{};
        for (int i = 0; i < count; i++) {
            const Usercmd& c = cmds_[size_t((cmdNum_ - count + 1 + i) & (kCmdBackup - 1))];
            m.writeUsercmd(key, from, c);
            from = c;
        }
    }
    outs_[size_t(outSeq_ & (kPacketBackup - 1))] = {cmdNum_, cmds_[size_t(cmdNum_ & (kCmdBackup - 1))].serverTime, now};
    m.writeByte(clc_EOF);
    Bytes b(m.data, m.data + m.curSize);
    scramble(b, 12, u8(u8(challenge_) ^ u8(serverId_) ^ u8(inSeq_)), parser_.lastCommand());
    lastSend_ = now;
    transmit(std::move(b));
}

void LiveClient::txLoop() {
    DWORD t = 0;
    HANDLE h = AvSetMmThreadCharacteristicsW(L"Games", &t);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    i64 next = nowNs(), lastPacket = 0, refillAt = next;
    int lastMs = 0;
    float spare = 6;
    Usercmd before{};
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x2 /*HIGH_RESOLUTION*/, TIMER_ALL_ACCESS);
    auto waitUntil = [&](i64 deadline) {   // true when a key or button changed first
        for (;;) {
            if (woke_.exchange(false)) return true;
            const i64 left = deadline - nowNs();
            if (left <= 0) return false;
            if (left > 600000 && timer) {
                LARGE_INTEGER due;
                due.QuadPart = -((left - 600000) / 100);
                SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
                HANDLE h2[2] = {wakeEv_, timer};
                WaitForMultipleObjects(2, h2, FALSE, 50);
            } else
                _mm_pause();
        }
    };
    while (run_) {
        const i64 step = 1000000000LL / std::clamp(commandRate, 60, 500),
            gap = 1000000000LL / std::clamp(packetRate, 30, 125);
        next += step;
        i64 now = nowNs();
        if (now - next > 50000000LL) next = now;
        const bool keyed = waitUntil(next);
        now = nowNs();
        LinkState s = state_;
        if (keyed) next -= step;   // an extra command in between; the regular ones keep their rhythm
        spare = std::min(spare + float(double(now - refillAt) / 1e9) * 40, 6.0f);
        refillAt = now;
        // command times are whole milliseconds and must grow
        if (keyed && s == LinkState::Active) {
            const double st = serverTime(now);
            if (st > 0 && int(st) <= lastMs && lastMs - st < 4) {
                sleepUntilNs(now + i64((lastMs + 1 - st) * 1e6) + 30000);
                now = nowNs();
            }
        }
        if (s == LinkState::Challenging || s == LinkState::Connecting) {
            std::lock_guard l(m_);
            sendConnect(now);
            if (now - lastRecv_ > patience) fail(refused_.empty() ? "No reply from " + address : refused_);
            continue;
        }
        if (s < LinkState::AwaitingGamestate) continue;
        if (s == LinkState::Active && sampleInput) {
            double st = serverTime(now);
            InputSample in = sampleInput(now);
            std::lock_guard l(m_);
            Usercmd& prev = cmds_[size_t(cmdNum_ & (kCmdBackup - 1))];
            int ms = int(st);
            if (st > 0 && (cmdNum_ == 0 || ms > prev.serverTime)) {
                Usercmd c;
                c.serverTime = ms;
                for (int i = 0; i < 3; i++) c.angles[i] = angleToShort(in.angles[i]);
                c.buttons = in.buttons;
                c.weapon = in.weapon;
                c.fov = in.fov;
                c.forwardmove = in.forward;
                c.rightmove = in.right;
                c.upmove = in.up;
                cmdNum_++;
                cmds_[size_t(cmdNum_ & (kCmdBackup - 1))] = c;
                cmdAt_[size_t(cmdNum_ & (kCmdBackup - 1))] = now;
                cmdSeq_.store(cmdNum_, std::memory_order_release);
                lastMs = ms;
                st_.commands++;
                lastCmdAt_ = now - i64((st - ms) * 1e6);
                // A new direction or trigger pull goes out at once instead of waiting for the next packet slot. The
                // slots then move along, so this adds only a few packets a second; a budget keeps odd key mashing from
                // adding more.
                const bool changed = c.buttons != before.buttons || c.forwardmove != before.forwardmove
                    || c.rightmove != before.rightmove || c.upmove != before.upmove || c.weapon != before.weapon;
                const bool atOnce = changed && spare >= 1 && now - lastPacket > 1000000;
                if (now - lastPacket >= gap - step / 2 || atOnce) {
                    if (atOnce) spare -= 1;
                    writePacket(now);
                    lastPacket = now;
                }
                if (changed && keyed) st_.keyMs += (float(double(nowNs() - wokeAt_) / 1e6) - st_.keyMs) * 0.1f;
                before = c;
            }
        } else {
            std::lock_guard l(m_);
            if (now - lastSend_ > (reliableSeq_ > reliableAck_ ? 50000000LL : 500000000LL)) writePacket(now);
        }
        std::lock_guard l(m_);
        if (!later_.empty() && roomFor(now)) { addReliable(later_.front()); later_.pop_front(); }
        if (now - lastRecv_ > 40000000000LL) fail("Connection timed out", true);
    }
    if (timer) CloseHandle(timer);
    if (h) AvRevertMmThreadCharacteristics(h);
}
