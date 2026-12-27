// Live connection to a Quake Live server. Three independent clocks:
//   receive thread - decodes packets the moment they arrive, so acknowledgements never wait for a frame
//   command thread - samples input and sends commands at a fixed rate, whatever the frame rate is
//   render thread  - only reads results
#pragma once
#include "net/protocol.h"
#include "core/fs.h"
#include <deque>

enum class LinkState { Off, Challenging, Connecting, AwaitingGamestate, Loading, Active };

struct AuthTicket { u64 steamId = 0; Bytes ticket; };

// What the command thread asks for on every tick.
struct InputSample {
    Vec3 angles;
    i8 forward = 0, right = 0, up = 0;
    int buttons = 0;
    u8 weapon = 0, fov = 100;
};

struct LinkStats {
    int ping = 0;
    float loss = 0, jitter = 0, delay = 0, ahead = 0, rewind = 0, keyMs = 0, kbpsIn = 0, kbpsOut = 0;
    int packetsOut = 0, packetsIn = 0, commands = 0;
};

class LiveClient {
public:
    std::function<InputSample(i64 now)> sampleInput;   // called on the command thread
    int commandRate = 250, packetRate = 125, packetDup = 1;
    float extraDelay = 0, viewAhead = -1;
    std::atomic<i64> patience{15000000000LL};   // how long to knock at a server that does not answer
    std::string recordDir;   // every match goes there as a .dm_91.tmp
    bool recordAll = false;   // and stays; otherwise only after keepDemo
    bool keepDemo(const std::string& name = "");   // from joining on, not only from now
    std::string stopDemo();   // ends and keeps it now; returns its name

    LiveClient();
    ~LiveClient();
    bool connect(const std::string& address, const std::string& userinfo, AuthTicket ticket);
    void disconnect(const std::string& why = "");
    void identity(const std::string& userinfo) { std::lock_guard l(m_); userinfo_ = userinfo; }   // for the next attempt to get in
    void command(const std::string& reliable);   // "say hi", "team s", ...
    // central-directory CRCs per pk3, used to answer sv_pure. The answer goes out with loaded(), so packs that had to be
    // fetched first are in it.
    void setPaks(std::vector<Bytes> pakCrcs) { std::lock_guard l(m_); pakCrcs_ = std::move(pakCrcs); }

    // Render thread: hands over everything received since the last call, in order.
    void drain(MessageSink& sink, Gamestate& gsOut);
    void loaded();   // the map is ready; start sending movement
    void wake();   // a key or button changed: send it now instead of at the next tick
    double serverTime(i64 now);   // smooth, monotonic time to render at
    void commandsAfter(int serverTime, std::vector<Usercmd>& out, double* msSinceLast = nullptr);   // both from the same instant
    std::vector<Usercmd> commandsAfter(int serverTime, double* msSinceLast = nullptr);
    int commandSeq() const { return cmdSeq_.load(std::memory_order_acquire); }
    double subCommandMs(i64 now) const {
        const i64 at = lastCmdAt_.load(std::memory_order_relaxed);
        return at ? double(now - at) / 1e6 : 0.0;
    }

    LinkState state() const { return state_; }
    bool cutOff() const { return cut_; }   // the server or the way to it went away; nobody threw you out
    std::string message() const;

    std::string recording() const {
        std::lock_guard l(demoM_);
        return demo_ ? demoPath_.substr(demoPath_.find_last_of("\\/") + 1) : std::string();
    }

    LinkStats stats();
    std::string address;
private:
    struct Event {
        int kind;
        std::string text;
        Snapshot snap;
        std::shared_ptr<Gamestate> gs;
        int seq = 0;
    };
    void rxLoop();
    void txLoop();
    void onPacket(u8* d, int n, i64 at);
    void onConnectionless(const u8* d, int n);
    void onMessage(Bytes& data, int seq, i64 at);
    void sendConnect(i64 now);
    void writePacket(i64 now);
    void transmit(Bytes data);
    void sendRaw(const Bytes& b);
    void fail(std::string why, bool cut = false);
    std::string refused_;   // what the server said instead of letting us in
    double flood_ = 0;
    i64 floodAt_ = 0;
    std::deque<std::string> later_;   // commands the server would count as flooding right now
    bool roomFor(i64 now);
    void sendPure();
    void addReliable(const std::string& s);
    void clockSample(i64 at, int serverTime);

    std::atomic<LinkState> state_{LinkState::Off};
    std::atomic<bool> cut_{false};
    std::atomic<bool> hasEvents_{false};
    std::atomic<int> cmdSeq_{0};
    mutable std::mutex m_, demoM_;
    std::thread rx_, tx_;
    std::atomic<bool> run_{false};
    u64 sock_ = ~0ull;
    u8 addr_[16] = {};
    std::string userinfo_, msg_;
    AuthTicket ticket_;
    int challenge_ = 0;
    u16 qport_ = 0;
    i64 lastSend_ = 0, lastRecv_ = 0;
    int outSeq_ = 1, inSeq_ = 0, fragSeq_ = 0;
    Bytes frag_;
    ServerMessageParser parser_;
    std::array<std::string, kMaxReliable> reliable_;
    int reliableSeq_ = 0, reliableAck_ = 0, serverId_ = 0, checksumFeed_ = 0;
    bool snapValid_ = false;
    int lastSnapMsg_ = -1, lastSnapTime_ = 0;
    std::array<Usercmd, kCmdBackup> cmds_;
    int cmdNum_ = 0;
    struct Out { int cmdNum = 0, serverTime = 0; i64 at = 0; };
    std::array<Out, kPacketBackup> outs_;
    std::vector<Event> events_;
    std::vector<Bytes> pakCrcs_;
    std::deque<std::pair<i64, double>> offsets_;
    double base_ = 0, jitter_ = 0;
    bool clockOk_ = false;
    double lastTime_ = 0;
    i64 lastTimeAt_ = 0;
    double snapMs_ = 25;
    std::deque<int> gaps_;
    std::deque<std::pair<i64, int>> lossWin_;
    i64 bytesIn_ = 0, bytesOut_ = 0, rateAt_ = 0;
    LinkStats st_;
    std::atomic<i64> lastCmdAt_{0};
    std::array<i64, kCmdBackup> cmdAt_{};
    std::deque<float> ages_;
    double lead_ = 5;
    std::atomic<bool> woke_{false};
    std::atomic<i64> wokeAt_{0};
    void* wakeEv_ = nullptr;
    void viewSample(const Snapshot& s);
    struct DemoRec { int seq = 0; Bytes data; bool gs = false; std::string map; };
    std::vector<DemoRec> pendingDemo_;
    FILE* demo_ = nullptr;
    bool keep_ = false;
    std::string demoPath_, demoName_;   // the name somebody gave it
    void demoWrite(int seq, const u8* d, int n, bool gs, const std::string& mapName);
    void flushDemo(std::vector<DemoRec>& recs);
    void demoClose();
    friend struct ParserSink;
};

// "1.2.3.4:27960", "/connect 1.2.3.4:27960; password x" and "steam://connect/1.2.3.4:27960/x". False when there is no address.
bool serverLink(const std::string& text, std::string& address, std::string& password);
int pakChecksum(const Bytes& crcs);   // same value the server lists in sv_paks
int pakPureChecksum(const Bytes& crcs, int feed);
