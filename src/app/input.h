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
    ACT_GESTURE, ACT_SCORES, ACT_CHAT, ACT_TURNLEFT, ACT_TURNRIGHT, ACT_LOOKUP, ACT_LOOKDOWN, ACT_ACC, ACT_PEE, ACT_COUNT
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
        if (on) {   // whatever is still pressed goes on, except mouse buttons: that was a click in the menu
            std::lock_guard l(m_);
            for (auto& [k, d] : down_)
                if (auto a = act_.find(k); d.really() && a != act_.end() && !k.starts_with("MOUSE")) for (Action x : a->second) held_[x] = 1;
        } else {
            for (auto& a : held_) a = 0;
            for (auto& a : tapped_) a = false;
        }
    }
    void setFocus(bool on) { focused_.store(on, std::memory_order_relaxed); }
    bool focused() const { return focused_.load(std::memory_order_relaxed); }
    bool captured() const { return captured_; }
    Vec3 angles() { std::lock_guard l(m_); turn(); return ang_; }

    // How far a movement of the mouse turns the view. The same settings and the same sums as in Quake Live (0x4b5800):
    // acceleration adds (accel * (speed - offset)) ^ (power - 1) to the sensitivity, the speed being in counts per ms, and
    // scale, for the zoom, comes after that. With cpi set, distances count in centimetres instead.
    struct Feel {
        float sens = 1, scale = 1, yaw = 0.022f, pitch = 0.022f;
        float accel = 0, power = 2, offset = 0, cap = 0, cpi = 0;
    };
    Vec3 updateView(float pitchDelta, const Feel& f) {
        std::lock_guard l(m_);
        pitchDelta_ = pitchDelta;
        feel_ = f;
        turn();
        return ang_;
    }

    bool held(Action a) const { return held_[a] > 0; }
    // for commands: also true for a tap that is already over, such as a wheel notch
    bool take(Action a) { return tapped_[a].exchange(false) || held_[a] > 0; }

    std::vector<KeyEvent> events() {
        if (!hasEvents_.load(std::memory_order_acquire)) return {};
        std::lock_guard l(m_);
        hasEvents_.store(false, std::memory_order_relaxed);
        auto e = std::move(ev_);
        ev_.clear();
        return e;
    }

    int reportRate() const { return rate_; }
    static std::string keyName(int vk, bool ext, int scan = 0);   // letters and signs by their place, like the original
private:
    void run();
    void key(const std::string& name, bool down, int vk);
    void turn();   // +left, +right, +lookup and +lookdown; m_ held
    void moved(float x, float y, i64 now);   // the mouse; m_ held
    std::thread th_;
    std::atomic<DWORD> tid_{0};
    std::atomic<bool> captured_{false};
    std::atomic<bool> focused_{true};
    std::atomic<bool> hasEvents_{false};
    std::atomic<int> held_[ACT_COUNT] = {};
    std::atomic<bool> tapped_[ACT_COUNT] = {};
    std::atomic<int> rate_{0};
    std::mutex m_;
    Vec3 ang_;
    float pitchDelta_ = 0;
    Feel feel_;
    i64 lastMove_ = 0, turnedAt_ = 0;
    struct Motion { i64 at = 0; float x = 0, y = 0; };
    std::array<Motion, 64> recent_;   // the last few ms, to tell how fast it goes
    u32 recentAt_ = 0;
    std::vector<KeyEvent> ev_;
    std::map<std::string, std::vector<Action>> act_;   // a key can hold several: "+attack; +zoom"
    struct Pressed {
        bool on = false;
        int vk = 0;
        // a release can get lost, to an overlay or the lock screen; then the key must not stay pressed for ever
        bool really() const { return on && (!vk || GetAsyncKeyState(vk) & 0x8000); }
    };
    std::map<std::string, Pressed> down_;
    Console* con_ = nullptr;
    HWND game_ = nullptr;
};
