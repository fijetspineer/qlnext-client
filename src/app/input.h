// Raw mouse and keyboard on a dedicated thread. Movement lands in the view angles the moment the
// mouse reports it (up to 8000 Hz), independent of rendering. No smoothing, no acceleration unless asked.
#pragma once
#include "core/cvar.h"
#include <windows.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <thread>

enum Action : u8 {
    ACT_NONE, ACT_FORWARD, ACT_BACK, ACT_LEFT, ACT_RIGHT, ACT_UP, ACT_DOWN, ACT_WALK, ACT_ATTACK, ACT_ZOOM, ACT_USE,
    ACT_GESTURE, ACT_SCORES, ACT_CHAT, ACT_TURNLEFT, ACT_TURNRIGHT, ACT_LOOKUP, ACT_LOOKDOWN, ACT_COUNT
};

class Input {
public:
    struct KeyEvent {
        std::string key;
        bool down;
        int vk;
    };
    std::function<void()> onChange;   // a bound key or button went down or up
    void start(HWND game, Console* con);
    void stop();
    void rebind();   // call after bindings change

    // off while a menu, the console or another window has focus
    void capture(bool on) {
        captured_ = on;
        if (!on) {
            for (auto& a : held_) a = 0;
            for (auto& a : tapped_) a = false;
        }
    }
    bool captured() const { return captured_; }
    Vec3 angles() { std::lock_guard l(m_); return ang_; }
    void setAngles(Vec3 a) { std::lock_guard l(m_); ang_ = a; }

    void setView(float pitchDelta, float sens, float yaw, float pitch, float accel) {
        std::lock_guard l(m_);
        pitchDelta_ = pitchDelta;
        sens_ = sens;
        yaw_ = yaw;
        pitch_ = pitch;
        accel_ = accel;
    }

    bool held(Action a) const { return held_[a] > 0; }
    // for commands: also true for a tap that is already over, such as a wheel notch
    bool take(Action a) { return tapped_[a].exchange(false) || held_[a] > 0; }

    std::vector<KeyEvent> events() {
        std::lock_guard l(m_);
        auto e = std::move(ev_);
        ev_.clear();
        return e;
    }

    int reportRate() const { return rate_; }
    i64 lastMotion() const { return lastMove_; }
    static std::string keyName(int vk, bool ext);
private:
    void run();
    void key(const std::string& name, bool down, int vk);
    std::thread th_;
    std::atomic<DWORD> tid_{0};
    std::atomic<bool> captured_{false};
    std::atomic<int> held_[ACT_COUNT] = {};
    std::atomic<bool> tapped_[ACT_COUNT] = {};
    std::atomic<int> rate_{0};
    std::atomic<i64> lastMove_{0};
    std::mutex m_;
    Vec3 ang_;
    float pitchDelta_ = 0, sens_ = 1, yaw_ = 0.022f, pitch_ = 0.022f, accel_ = 0;
    std::vector<KeyEvent> ev_;
    std::map<std::string, Action> act_;
    std::map<std::string, bool> down_;
    Console* con_ = nullptr;
    HWND game_ = nullptr;
};
