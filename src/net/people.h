// People on Steam: their pictures, your friends, and public profiles. Pictures and friends come from the Steam client
// that is already running, profiles from the public page everybody can open in a browser. Nothing here ever waits: ask
// for something, and it is there a moment later.
#pragma once
#include "core/fs.h"
#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <set>
#include <thread>

class Steam;

struct SteamProfile {
    enum State { Loading, Ready, Failed } state = Loading;
    u64 id = 0;
    std::string name, realName, status, since, place;
    float recentHours = -1;   // the last two weeks, below 0: not shown to you
    int level = 0;
    bool open = false, vacBan = false, tradeBan = false, limited = false;
    struct Game { std::string name; float recent = 0, total = 0; };
    std::vector<Game> games;   // what they played last
    struct Past { std::string name; i64 at = 0; };   // at: the day they took it, in seconds since 1970
    std::vector<Past> past;   // names they had before, as Steam shows them to everybody
};
bool parseSteamProfile(const std::string& xml, SteamProfile& out);   // false when it is not a profile
std::vector<SteamProfile::Past> parseSteamNames(const std::string& json, int year);   // year: the current one, Steam leaves it out

struct SteamFriend {
    u64 id = 0;
    std::string name;
    bool online = false, playing = false, elsewhere = false;   // playing: Quake Live, elsewhere: another game
    std::string server;   // the address they are on
    bool operator==(const SteamFriend&) const = default;
};

class SteamPeople {
public:
    ~SteamPeople() { stop(); }
    void start(const Steam& s);   // once Steam is signed in; calling it again does nothing
    void stop();
    bool running() const { return run_ || seeded_; }
    void seed(std::vector<SteamProfile> known, std::vector<SteamFriend> friends);   // without Steam, for tests

    struct Picture { u64 id = 0; bool large = false; int w = 0, h = 0; Bytes rgba; };
    void want(u64 id, bool large = false);
    bool take(Picture& out);   // one that has arrived since the last call

    std::vector<SteamFriend> friends();   // kept up to date while somebody asks
    bool isFriend(u64 id);
    SteamProfile profile(u64 id);   // loaded the first time it is asked for, and again after five minutes

    static bool valid(u64 id) { return id >> 32 == 0x01100001; }   // a person, not a bot, group or server
private:
    void steamLoop();
    void webLoop();
    std::string fetch(void* host, const std::wstring& path);   // empty when it did not work
    const Steam* steam_ = nullptr;
    std::thread steamThread_, webThread_;
    std::atomic<bool> run_{false}, arrived_{false};
    bool seeded_ = false;
    std::mutex m_;
    std::condition_variable steamWake_, webWake_;
    struct Key {
        u64 id;
        bool large;
        bool operator<(const Key& o) const { return id != o.id ? id < o.id : large < o.large; }
    };
    std::set<Key> asked_;
    std::vector<Key> wanted_;
    std::vector<Picture> pictures_;
    std::vector<SteamFriend> friends_;
    i64 friendsAskedAt_ = 0;
    struct Page { SteamProfile p; i64 at = 0; bool queued = false; };
    std::map<u64, Page> pages_;
    std::vector<u64> toLoad_, toName_;   // whose page, and whose earlier names are fetched next
    std::map<u64, int> levels_;
    std::set<u64> levelsWanted_;
    void* request_ = nullptr;   // the running download, so that quitting does not have to wait for it
};
