#include "app/input.h"

std::string Input::keyName(int vk, bool ext, int scan) {
    static const char* rows[] = {"1234567890-=", "QWERTYUIOP[]", "ASDFGHJKL;'`", "\\ZXCVBNM,./"};
    static const int first[] = {0x02, 0x10, 0x1e, 0x2b};
    if (!ext) for (int i = 0; i < 4; i++) if (scan >= first[i] && scan < first[i] + 12 - (i == 3)) return std::string(1, rows[i][scan - first[i]]);
    if (vk >= 'A' && vk <= 'Z') return std::string(1, char(vk));
    if (vk >= '0' && vk <= '9') return std::string(1, char(vk));
    if (vk >= VK_F1 && vk <= VK_F12) return "F" + std::to_string(vk - VK_F1 + 1);
    static const std::pair<int, const char*> pad[] = {
        {VK_HOME, "HOME"},
        {VK_UP, "UPARROW"},
        {VK_PRIOR, "PGUP"},
        {VK_LEFT, "LEFTARROW"},
        {VK_CLEAR, "5"},
        {VK_RIGHT, "RIGHTARROW"},
        {VK_END, "END"},
        {VK_DOWN, "DOWNARROW"},
        {VK_NEXT, "PGDN"},
        {VK_INSERT, "INS"},
        {VK_DELETE, "DEL"}
    };
    static const int num[] = {VK_INSERT, VK_END, VK_DOWN, VK_NEXT, VK_LEFT, VK_CLEAR, VK_RIGHT, VK_HOME, VK_UP,
        VK_PRIOR};
    bool kp = false;
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) { vk = num[vk - VK_NUMPAD0]; kp = true; }
    for (auto& [k, n] : pad) if (k == vk) return kp || !ext ? "KP_" + std::string(n) : n;
    switch (vk) {
    case VK_TAB: return "TAB";
    case VK_RETURN: return ext ? "KP_ENTER" : "ENTER";
    case VK_ESCAPE: return "ESCAPE";
    case VK_SPACE: return "SPACE";
    case VK_BACK: return "BACKSPACE";
    case VK_CAPITAL: return "CAPSLOCK";
    case VK_PAUSE: return "PAUSE";
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT: return "SHIFT";
    case VK_CONTROL:
    case VK_LCONTROL:
    case VK_RCONTROL: return "CTRL";
    case VK_MENU:
    case VK_LMENU:
    case VK_RMENU: return "ALT";
    case VK_DIVIDE: return "KP_SLASH";
    case VK_MULTIPLY: return "KP_STAR";
    case VK_SUBTRACT: return "KP_MINUS";
    case VK_ADD: return "KP_PLUS";
    case VK_DECIMAL: return "KP_DEL";
    case VK_OEM_3: return "`";
    case VK_OEM_MINUS: return "-";
    case VK_OEM_PLUS: return "=";
    case VK_OEM_4: return "[";
    case VK_OEM_6: return "]";
    case VK_OEM_5: return "\\";
    case VK_OEM_1: return ";";
    case VK_OEM_7: return "'";
    case VK_OEM_COMMA: return ",";
    case VK_OEM_PERIOD: return ".";
    case VK_OEM_2: return "/";
    default: return "";
    }
}

void Input::rebind() {
    static const std::pair<const char*, Action> t[] = {
        {"+forward", ACT_FORWARD},
        {"+back", ACT_BACK},
        {"+moveleft", ACT_LEFT},
        {"+moveright", ACT_RIGHT},
        {"+moveup", ACT_UP},
        {"+movedown", ACT_DOWN},
        {"+speed", ACT_WALK},
        {"+attack", ACT_ATTACK},
        {"+zoom", ACT_ZOOM},
        {"+button2", ACT_USE},
        {"+button3", ACT_GESTURE},
        {"+scores", ACT_SCORES},
        {"+chat", ACT_CHAT},
        {"+left", ACT_TURNLEFT},
        {"+right", ACT_TURNRIGHT},
        {"+lookup", ACT_LOOKUP},
        {"+lookdown", ACT_LOOKDOWN},
        {"+acc", ACT_ACC},
        {"+pee", ACT_PEE}
    };
    std::lock_guard l(m_);
    act_.clear();
    for (auto& [k, c] : con_->binds)
        for (size_t i = 0; i < c.size();) {
            const size_t e = std::min(c.find(';', i), c.size());
            const std::string part = c.substr(i, e - i);
            i = e + 1;
            const size_t from = part.find_first_not_of(' ');
            if (from == part.npos) continue;
            const std::string word = lower(part.substr(from, part.find(' ', from) - from));
            for (auto& [n, a] : t) if (word == n) act_[k].push_back(a);
        }
}

void Input::key(const std::string& n, bool down, int vk) {   // m_ held
    if (n.empty()) return;
    // keyboard auto-repeat never reaches the game
    Pressed& d = down_[n];
    if (d.on == down) return;
    d = {down, vk};
    auto it = act_.find(n);
    if (it != act_.end()) {
        for (const Action a : it->second)
            if (down) {
                if (captured_) { tapped_[a] = true; held_[a] = 1; }
            } else {   // another key for the same thing may still be pressed
                bool other = false;
                for (auto& [k, p] : down_)
                    if (auto o = act_.find(k); p.really() && o != act_.end())
                        other |= std::find(o->second.begin(), o->second.end(), a) != o->second.end();
                if (!other) held_[a] = 0;
            }
        if (onChange && captured_) onChange();
    }
    ev_.push_back({n, down, vk});
    if (ev_.size() > 256) ev_.erase(ev_.begin());
    hasEvents_.store(true, std::memory_order_release);
}

void Input::moved(float x, float y, i64 now) {
    const Feel& f = feel_;
    const bool cm = f.cpi > 0;
    if (cm) { x *= 2.54f / f.cpi; y *= 2.54f / f.cpi; }
    float s = f.sens;
    if (f.accel != 0) {
        // The original takes what moved since its last frame, 4 ms at its highest frame rate. A fast mouse reports far more
        // often than that, and one report alone says little about the speed, so the last 4 ms count here as well.
        recent_[++recentAt_ % recent_.size()] = {now, x, y};
        float dx = 0, dy = 0;
        size_t n = 0;
        for (; n < recent_.size(); n++) {
            const Motion& m = recent_[(recentAt_ - n) % recent_.size()];
            if (now - m.at >= 4000000) break;
            dx += m.x;
            dy += m.y;
        }
        const double over = n > 1 ? 4 : std::clamp(double(now - lastMove_) / 1e6, 4.0, 10.0);   // slow mice report every 8 ms
        const float speed = float(std::hypot(double(dx), double(dy)) / over) * (cm ? 1000 : 1) - f.offset;
        if (speed > 0) {
            const float more = std::pow(std::fabs(f.accel) * speed, std::max(f.power - 1, 0.0f));
            s += f.accel > 0 ? more : -more;
        }
        if (f.cap > 0) s = std::min(s, f.cap);
    }
    s *= f.scale * (cm ? 45.454545f : 1);
    ang_.y -= x * s * f.yaw;
    ang_.x = limitPitch(ang_.x + y * s * f.pitch, pitchDelta_);
    if (ang_.y > 360)
        ang_.y -= 360;
    else if (ang_.y < -360)
        ang_.y += 360;
    lastMove_ = now;
}

void Input::turn() {   // 140 degrees a second, half as much again while walking, like the original
    const i64 now = nowNs();
    const float ms = float(std::clamp(double(now - turnedAt_) / 1e6, 0.0, 100.0));
    turnedAt_ = now;
    const int y = (held_[ACT_TURNLEFT] > 0) - (held_[ACT_TURNRIGHT] > 0), p = (held_[ACT_LOOKDOWN] > 0) - (held_[ACT_LOOKUP] > 0);
    if (!y && !p) return;
    const float k = 0.14f * ms * (held_[ACT_WALK] > 0 ? 1.5f : 1);
    ang_.y = std::remainder(ang_.y + float(y) * k, 360.0f);
    ang_.x = limitPitch(ang_.x + float(p) * k, pitchDelta_);
}

void Input::start(HWND game, Console* con) {
    game_ = game;
    con_ = con;
    rebind();
    th_ = std::thread([this] { run(); });
}

void Input::stop() {
    if (th_.joinable()) {
        while (!tid_) Sleep(1);
        PostThreadMessageW(tid_, WM_QUIT, 0, 0);
        th_.join();
    }
}

void Input::run() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"qlnext_input";
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
    RAWINPUTDEVICE d[2] = {{1, 2, RIDEV_INPUTSINK, w}, {1, 6, RIDEV_INPUTSINK, w}};
    RegisterRawInputDevices(d, 2, sizeof d[0]);
    tid_ = GetCurrentThreadId();
    alignas(8) static thread_local u8 buf[65536];
    int count = 0;
    i64 window = nowNs();
    auto flushMotion = [&](LONG dx, LONG dy) {
        if (!dx && !dy) return;
        if (focused_.load(std::memory_order_relaxed) && captured_.load(std::memory_order_relaxed)) {
            std::lock_guard l(m_);
            moved(float(dx), float(dy), nowNs());
        }
    };
    auto handle = [&](const RAWINPUT& r, LONG& accX, LONG& accY) {
        const bool focus = focused_.load(std::memory_order_relaxed);
        if (r.header.dwType == RIM_TYPEMOUSE) {
            const RAWMOUSE& m = r.data.mouse;
            if (!(m.usFlags & MOUSE_MOVE_ABSOLUTE) && (m.lLastX || m.lLastY)) {
                count++;
                accX += m.lLastX;
                accY += m.lLastY;
            }
            if (m.usButtonFlags) {
                flushMotion(accX, accY);
                accX = accY = 0;
                std::lock_guard l(m_);
                static const struct {
                    u16 dn, up;
                    const char* n;
                    int vk;
                } b[] = {
                    {RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_LEFT_BUTTON_UP, "MOUSE1", VK_LBUTTON},
                    {RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_UP, "MOUSE2", VK_RBUTTON},
                    {RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP, "MOUSE3", VK_MBUTTON},
                    {RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP, "MOUSE4", VK_XBUTTON1},
                    {RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP, "MOUSE5", VK_XBUTTON2}
                };
                for (auto& q : b) {
                    if ((m.usButtonFlags & q.dn) && focus) key(q.n, true, q.vk);
                    if (m.usButtonFlags & q.up) key(q.n, false, q.vk);
                }
                if ((m.usButtonFlags & RI_MOUSE_WHEEL) && focus) {
                    // fine wheels report parts of a notch
                    static int turned = 0;
                    const int by = i16(m.usButtonData);
                    if ((by > 0) != (turned > 0)) turned = 0;
                    for (turned += by; std::abs(turned) >= 120; turned -= turned > 0 ? 120 : -120) {
                        const char* n = turned > 0 ? "MWHEELUP" : "MWHEELDOWN";
                        key(n, true, 0);
                        key(n, false, 0);
                    }
                }
            }
        } else if (r.header.dwType == RIM_TYPEKEYBOARD) {
            const RAWKEYBOARD& k = r.data.keyboard;
            if (k.VKey == 255) return;
            bool up = k.Flags & RI_KEY_BREAK;
            if (!up && !focus) return;
            flushMotion(accX, accY);
            accX = accY = 0;
            std::lock_guard l(m_);
            key(keyName(k.VKey, k.Flags & RI_KEY_E0, k.MakeCode), !up, k.VKey);
        }
    };
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        LONG accX = 0, accY = 0;
        if (msg.message == WM_INPUT) {
            UINT n = sizeof buf;
            if (GetRawInputData(HRAWINPUT(msg.lParam), RID_INPUT, buf, &n, sizeof(RAWINPUTHEADER)) != UINT(-1))
                handle(*reinterpret_cast<RAWINPUT*>(buf), accX, accY);
        }
        DefWindowProcW(msg.hwnd, msg.message, msg.wParam, msg.lParam);
        // drain high-rate mice in batches, merging motion into one mutex lock per burst
        for (;;) {
            UINT n = sizeof buf;
            UINT c = GetRawInputBuffer(reinterpret_cast<RAWINPUT*>(buf), &n, sizeof(RAWINPUTHEADER));
            if (c == 0 || c == UINT(-1)) break;
            auto* r = reinterpret_cast<RAWINPUT*>(buf);
            using QWORD = u64;
            for (UINT i = 0; i < c; i++) { handle(*r, accX, accY); r = NEXTRAWINPUTBLOCK(r); }
        }
        flushMotion(accX, accY);
        if (i64 now = nowNs(); now - window > 1000000000LL) {
            rate_ = int(count * 1000000000LL / (now - window));
            count = 0;
            window = now;
        }
    }
    DestroyWindow(w);
}
