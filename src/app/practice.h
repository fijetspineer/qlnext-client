// A private game against bots: starts the player's own Quake Live as a server that only this PC can reach.
#pragma once
#include "core/base.h"

class PracticeServer {
public:
    ~PracticeServer() { stop(); }
    static constexpr const char* kAddress = "127.0.0.1:27990";
    bool start(const std::string& quakeLive, const std::string& home, const std::string& map, int bots, int skill,
        bool lgOnly, std::string& why);
    void stop();
    bool running() const;
private:
    void *process_ = nullptr, *job_ = nullptr;   // the job ends the server when this program ends, however it ends
};
