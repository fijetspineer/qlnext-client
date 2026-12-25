// Looks for a newer release on GitHub and, when you ask for it, puts it in the place of this program. Only releases of
// this project's own repository are taken, over https, and only when the file has the checksum GitHub lists for it.
#pragma once
#include "core/base.h"
#include <atomic>
#include <mutex>
#include <thread>

struct Release { std::string version, url, sha256; i64 size = 0; };
bool parseRelease(const std::string& json, Release& out);   // the latest release, as GitHub's API describes it
bool newer(const std::string& a, const std::string& b);   // is version a above version b

class Updater {
public:
    enum State { Idle, Checking, Available, Loading, Ready, Failed };
    ~Updater() { stop(); }
    void check();   // in the background
    void load();   // likewise; Ready once the new program lies in place
    void stop();
    State state() const { return state_; }
    int percent() const { return percent_; }
    std::string version() { std::lock_guard l(m_); return release_.version; }
    std::string program() { std::lock_guard l(m_); return program_; }   // what to start after Ready
    static std::string current();
    static bool checksum(const std::string& path, std::string& hex);
    static bool replace(const std::string& fresh, const std::string& version, const std::string& running, std::string& program);
private:
    bool fetch(const std::string& url, const std::function<bool(const char*, size_t)>& take);
    std::thread t_;
    std::atomic<State> state_{Idle};
    std::atomic<int> percent_{0};
    std::atomic<bool> stop_{false};
    std::mutex m_;
    Release release_;
    std::string program_;
};
