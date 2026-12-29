// Steam login and server discovery. Talks to the Steam client that is already running and signed
// in on this PC; it never sees a password, and works only for accounts that own Quake Live.
#pragma once
#include "net/live.h"
#include <condition_variable>
#include <map>

class Steam {
public:
    ~Steam();
    bool init(std::string& why);   // false with a readable reason when Steam is not usable
    bool ready() const { return user_ != nullptr; }
    bool again(std::string& why);   // Steam was closed and started again, and what we hold belongs to the old one
    AuthTicket newTicket();   // a fresh single-use ticket for one connection
    void cancelTicket();
    std::string personaName() const;
    std::string country() const;
    u64 steamId() const { return id_; }
    void* client() const { return client_; }
    // Every public Quake Live server Steam knows about, handed over in batches as Steam finds them. Blocks until
    // Steam is done or `stop` is set; safe on any thread. `query` is where the server answers status requests.
    struct Address { u32 ip; u16 port, query; };
    void findServers(const std::atomic<bool>& stop,
        const std::function<void(const std::vector<Address>&)>& found) const;

    // Maps and sounds a server uses come from the Workshop. Steam downloads them itself, exactly as it does for Quake Live,
    // and puts them where that finds them, too. Main thread only.
    struct Item { bool here = false, busy = false; u64 done = 0, total = 0; };
    Item item(u64 id) const;
    bool fetchItem(u64 id) const;
    std::string itemFolder(u64 id) const;   // empty until it is there
private:
    void* workshop() const;
    mutable void* workshop_ = nullptr;
    void *client_ = nullptr, *user_ = nullptr, *friends_ = nullptr;
    int pipe_ = 0, huser_ = 0;
    u32 ticket_ = 0;
    u64 id_ = 0;
};

// some servers advertise more players than they have slots
struct ServerInfo {
    std::string address, name, map, game, tags;
    int players = 0, bots = 0, maxPlayers = 0, ping = -1;
    bool password = false, secure = false;
    int humans() const { return std::clamp(players - bots, 0, std::max(maxPlayers, 0)); }
};

struct ServerPlayer {
    std::string name;
    int score = 0;
    float seconds = 0;
};

class ServerBrowser {   // asks Valve's public server directory, then each server directly
public:
    ~ServerBrowser() { stop(); stopAsking(); }
    const Steam* steam = nullptr;
    void refresh(std::vector<std::string> extra);
    void stop();
    // start from a known list
    void seed(std::vector<ServerInfo> known, std::map<std::string, std::vector<ServerPlayer>> players = {});
    std::vector<ServerInfo> list();
    bool busy() const { return busy_; }
    std::string status();
    void askPlayers(const std::string& address);
    std::vector<ServerPlayer> players(const std::string& address);
    i64 answeredAt(const std::string& address);   // when it last said who is on it, 0 never
    void stopAsking();   // who is on one server
private:
    void run(std::vector<std::string> extra);
    std::thread t_;
    std::atomic<bool> stop_{false}, busy_{false};
    std::mutex m_;
    std::vector<ServerInfo> list_;
    std::string status_;
    std::map<std::string, u16> queryPort_;
    std::thread ask_;
    std::atomic<bool> askStop_{false};
    std::condition_variable askCv_;
    std::string askFor_;
    std::map<std::string, std::vector<ServerPlayer>> players_;
    std::map<std::string, i64> answered_;
};
