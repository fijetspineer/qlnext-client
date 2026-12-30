#include <winsock2.h>
#include "app/input.h"
#include "game/cgame.h"
#include "game/eyes.h"
#include "game/health_log.h"
#include "net/demo.h"
#include "app/update.h"
#include "net/people.h"
#include "net/steam.h"
#include "ui/menu.h"
#include "app/typing.h"
#include "game/weapon_choice.h"
#include "app/priority.h"
#include "app/practice.h"
#include "app/cores.h"
#include "app/home.h"
#include "game/looks.h"
#include <windowsx.h>
#include <shellapi.h>
#include <commdlg.h>
#include <filesystem>
#include <csignal>
namespace stdfs = std::filesystem;

static struct App* g_app = nullptr;
static std::deque<std::string> g_log;
static std::mutex g_logM;

struct App : MessageSink {
    // ---- parts ----
    HWND wnd = nullptr;
    Console con;
    Vfs fs;
    MaterialLib lib;
    Renderer r;
    Audio audio;
    Input input;
    std::unique_ptr<ClientGame> game;
    LiveClient live;
    Steam steam;
    SteamPeople people;   // after steam, so it ends first
    Names names;
    Updater updater;
    std::string startNext, startArgs;   // the new version, once this one has ended; or this one again
    std::unordered_map<u64, int> faces[2];   // materials of the pictures that have arrived, small and large
    ServerBrowser browser;
    DemoReader demo;
    Gamestate liveGs;
    PracticeServer practice;
    Priority priority;
    Cores cores;
    bool full = false;
    RECT windowed{};
    int hz = 60;
    std::string sentInfo;
    u64 sentInfoRev = 0;
    i64 infoAt = 0, statsAt = 0;
    LinkStats cachedStats{};
    int lastCmdSeq = -1, lastDoneCmd = -1;
    bool joinOwn = false;   // against bots you want to play, not watch
    std::string ql, home, exeDir;
    SettingsStore store;
    bool keep = false;   // the settings file is written
    bool quit = false, active = true, noGrab = false, measuring = false;
    i64 focusSeen = 0;
    enum Mode { Menu, Live, Demo } mode = Menu;
    enum Overlay { None, MenuOv, ConsoleOv, ChatOv } overlay = MenuOv;
    std::string typed, chatCmd = "say", whisperTo;
    bool chatHistory = false;
    std::vector<std::string> history;
    size_t histPos = 0;
    int conScroll = 0;
    double demoTime = 0, demoSpeed = 1;
    bool demoPaused = false;
    Shell sh;
    Ui ui{r};
    ::Menu pages{ui, sh};
    Vec2 mouse;
    bool click = false, dbl = false, mouseDown = false, hand = false;
    int wheel = 0;
    std::string uiKey;
    i64 ignoreClick = 0;
    std::function<void()> pending;
    std::vector<std::string> recent;
    int weapon = 0, lastSpawn = -1, weaponBefore = 0, lastWatched = -1;
    i64 firedAt = 0;   // for a line in the console when the trigger does nothing
    bool saidStuck = false;
    std::map<std::string, int> heldWeapon;   // key -> the weapon to go back to when it is let go
    bool zoomOn = false;   // for cg_zoomToggle
    i64 waitAsked = 0;
    bool goingBack = false, playedThere = false;   // to a server that went away while you were on it, and whether you played
    i64 wentBack = 0;
    // demo timeline: every frag of the watched player, found by reading the file once in the background
    struct Mark { int time; bool frag; };
    std::vector<Mark> marks;
    std::map<int, int> lates;   // how late everybody saw the one who recorded, under marksM like the marks
    Eyes eyes;
    std::shared_ptr<const HealthLog> healths;   // and everybody's health, the same way
    std::mutex marksM;
    std::thread marker;
    std::atomic<bool> markStop{false};
    i64 mouseMovedAt = 0;
    std::atomic<int> cmdWeapon{0}, cmdFov{100};
    std::atomic<bool> cmdTalk{false};
    std::atomic<bool> noFire{false};   // while watching: this shot picks whom you look at, the server would take the next in its list
    std::string pickKey;
    float frameMs[240] = {};
    int frameMsN = 0, frameMsPos = 0;
    int lastCursor = -1;
    HCURSOR arrows[2] = {};   // bone, and red over what can be pressed

    // Our own arrow, drawn at the size it is shown and still moved by the hardware, so it costs no time at all.
    void makeCursors() {
        const int n = std::clamp(int(std::round(float(r.height()) / 1080 * 30)), 24, 64);
        const Vec2 shape[] = {{0.06f, 0.03f}, {0.06f, 0.86f}, {0.28f, 0.66f}, {0.66f, 0.66f}};
        constexpr int count = 4;
        auto far1 = [&](Vec2 p) {   // to its edge, below 0 inside
            float d = 1e9f;
            bool in = false;
            for (int i = 0, j = count - 1; i < count; j = i++) {
                const Vec2 a = shape[i], b = shape[j], e{b.x - a.x, b.y - a.y}, w{p.x - a.x, p.y - a.y};
                const float k = std::clamp((w.x * e.x + w.y * e.y) / (e.x * e.x + e.y * e.y), 0.0f, 1.0f);
                d = std::min(d, std::hypot(w.x - e.x * k, w.y - e.y * k));
                if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) in = !in;
            }
            return in ? -d : d;
        };
        for (int c = 0; c < 2; c++) {
            if (arrows[c]) DestroyCursor(arrows[c]);
            BITMAPINFO bi{};
            bi.bmiHeader = {sizeof(BITMAPINFOHEADER), n, -n, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
            void* px = nullptr;
            HBITMAP col = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &px, nullptr, 0), mask = CreateBitmap(n, n, 1, 1, nullptr);
            if (!col || !mask) return;
            const Color in = c ? Color{255, 52, 38, 255} : theme::hi;
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++) {
                    const float d = far1({(float(x) + 0.5f) / float(n), (float(y) + 0.5f) / float(n)}) * float(n), line = float(n) / 15;
                    const float body = std::clamp(0.5f - d - line * 0.35f, 0.0f, 1.0f), all = std::clamp(0.5f - d + line * 0.65f, 0.0f, 1.0f);
                    auto ch = [&](u8 v) { return u32(float(v) * body + 10 * (all - body) + 0.5f); };
                    static_cast<u32*>(px)[y * n + x] = u32(all * 255 + 0.5f) << 24 | std::min(ch(in.r), 255u) << 16 | std::min(ch(in.g), 255u) << 8 | std::min(ch(in.b), 255u);
                }
            ICONINFO ii{FALSE, DWORD(float(n) * 0.06f), DWORD(float(n) * 0.04f), mask, col};
            arrows[c] = CreateIconIndirect(&ii);
            DeleteObject(col);
            DeleteObject(mask);
        }
    }
    HCURSOR cursorFor(int want) {   // 0 nothing, 1 something to press, 2 writing
        if (want == 2) return LoadCursor(nullptr, IDC_IBEAM);
        if (cursorAt != r.height()) { cursorAt = r.height(); makeCursors(); }
        return arrows[want] ? arrows[want] : LoadCursor(nullptr, want ? IDC_HAND : IDC_ARROW);
    }
    int cursorAt = 0;
    std::string autoShot;
    double autoQuit = 0;
    Cvar *maxfps, *sens, *mYaw, *mPitch, *mAccel, *mPower, *mOffset, *mCap, *mCpi, *zoomSens, *vol, *name, *rate, *cmdrate, *dup,
        *nudge, *viewAhead, *autorec;
    Cvar* cv(const char* n, const char* d, const char* h) { return con.cvar(n, d, h); }
    int I(const char* n) { return con.find(n)->i; }
    float F(const char* n) { return con.find(n)->f; }

    // ---- settings ----
    void registerCvars() {
        registerLookVars(con);
        maxfps = cv("com_maxfps", "0", "frame cap; 0 = twice the monitor refresh, -1 = unlimited");
        sens = cv("sensitivity", "3", "mouse sensitivity, same scale as Quake Live");
        mYaw = cv("m_yaw", "0.022", "");
        mPitch = cv("m_pitch", "0.022", "negative inverts");
        mAccel = cv("cl_mouseAccel", "0", "how much faster the view turns when the mouse moves fast; below 0 slower");
        mPower = cv("cl_mouseAccelPower", "2", "2 grows evenly with the speed, higher values late and steeply");
        mOffset = cv("cl_mouseAccelOffset", "0", "acceleration starts above this speed, in counts per ms");
        mCap = cv("cl_mouseSensCap", "0", "acceleration never goes beyond this sensitivity, 0 is no limit");
        mCpi = cv("m_cpi", "0", "your mouse's DPI: sensitivity then means degrees per centimetre and is the same for every mouse");
        zoomSens = cv("cg_zoomSensitivity", "1", "0 like Quake 3, above 0 scales with the view, -1 unchanged");
        vol = cv("s_volume", "0.5", "");
        name = cv("name", "", "player name; empty uses your Steam name");
        rate = cv("rate", "50000", "bytes per second");
        cmdrate = cv("cl_cmdrate", "250", "movement commands per second, 60-500; independent of frame rate");
        dup = cv("cl_packetdup", "1", "repeat recent commands to survive packet loss, 0-5");
        nudge = cv("cl_extraDelay", "0", "extra ms of smoothing on bad connections");
        viewAhead = cv("cl_viewAhead", "-1",
            "show enemies this many ms earlier, 0-25; -1 = as much as your ping needs");
        autorec = cv("cl_autoRecordDemo", "0", "record every match");
        for (auto [n, d, h] : std::initializer_list<std::array<const char*, 3>>{
            {"r_fullscreen", "1", "borderless fullscreen"},
            {"r_width", "1600", "window size"},
            {"r_height", "900", ""},
            {"r_vsync", "0", ""},
            {"r_lowLatency", "2", "frame pacing: 0=max FPS (pipelined), 1=strict 1-frame sync, 2=auto"},
            {"cl_checkUpdates", "1", "look for a new version on GitHub at the start"},
            {"r_msaa", "4", "anti-aliasing: 0=CMAA2 (fast 1x), 1=off, 2/4/8=MSAA"},
            {"r_megaAtlas", "1", "bake static textured/bump world into a 1-draw GPU Mega-Atlas"},
            {"r_renderScale", "1", "0.5 - 2"},
            {"r_textureQuality", "1", "0 original, 1 filtered, 2 sharpened with relief"},
            {"r_picmip", "0", "flatten textures; 10 = plain colours"},
            {"r_vertexLight", "0", "smooth per-vertex light instead of light maps"},
            {"r_bloom", "0", ""},
            {"r_bump", "1", "surface relief strength"},
            {"r_specular", "1", "surface shine strength"},
            {"r_brightness", "1", "overall brightness"},
            {"r_gamma", "1", ""},
            {"r_saturation", "1.05", ""},
            {"r_contrast", "1", ""},
            {"r_sharpen", "0", "0 - 1"},
            {"r_fullbright", "0", "plain white walls that keep their lighting"},
            {"r_mapOverBrightBits", "2", "world light strength, 0-4"},
            {"r_mapOverBrightCap", "255", "limits how bright walls get, 0-255"},
            {"ui_dpi", "800", "your mouse's DPI, used to show cm per turn"},
            {"ui_favorites", "", ""},
            {"ui_backdrop", "", "map shown behind the menu"},
            {"cfg_version", "0", ""},
            {"model", "sarge", ""},
            {"headmodel", "sarge", ""},
            {"color1", "7", "weapon colour"},
            {"color2", "25", ""},
            {"handicap", "100", ""},
            {"country", "", "the flag next to your name: de, us, ... Empty takes the one Steam says, none shows no flag"},
            {"cg_autoHop", "1", "hold jump to keep hopping"},
            {"cg_autoAction", "0", ""},
            {"cg_switchOnEmpty", "1", "change weapon when out of ammo"},
            {"cg_zoomToggle", "0", "1: press once to zoom in, again to zoom out"},
            {"s_headphones", "0", "1: sound placed around you for headphones"},
            {"password", "", "server password (not saved)"},
            {"ui_recent", "", ""},
            {"ui_servers", "", "server list: filter, sorted by, downwards"},
            {"ui_practice", "", "practice: map, bots, skill, lightning only"},
            {"ui_window", "", "window: left, top, maximised"},
            {"cl_showHitches", "0", "log frames slower than 6 ms and why"}
        })
            con.cvar(n, d, h, std::string(n) != "password");
        con.cvar("cl_freezeDemo", "0", "pauses a demo", false);
        con.cvar("timescale", "1", "how fast a demo plays", false);
        registerGameVars(con);
    }

    void applyRender(bool first = false) {
        RenderSettings o = r.set;
        auto& s = r.set;
        const int aa = I("r_msaa");
        s.cmaa = aa == 0;
        s.msaa = aa == 0 ? 1 : std::clamp(aa, 1, 8);
        s.megaAtlas = I("r_megaAtlas") != 0;
        s.renderScale = std::clamp(F("r_renderScale"), 0.5f, 2.0f);
        s.skyFolder = home + "/skies";
        applyLook(con, s);
        s.vsync = I("r_vsync");
        s.lowLatency = std::clamp(I("r_lowLatency"), 0, 2);
        s.maxFrameLatency = s.lowLatency == 1 ? 1 : 3;
        s.bump = F("r_bump");
        s.specular = F("r_specular");
        s.exposure = std::max(F("r_brightness"), 0.1f);
        s.gamma = F("r_gamma");
        if (first) return;
        if (bool(I("r_fullscreen")) != full) setFullscreen(I("r_fullscreen"));
        if (o.msaa != s.msaa || o.renderScale != s.renderScale || o.maxFrameLatency != s.maxFrameLatency) r.applySettings();
        if (o.textureQuality != s.textureQuality || o.picmip != s.picmip) r.reloadTextures();
    }

    // ---- window ----
    void readRefresh() {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof mi;
        GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST), &mi);
        DEVMODEW dm{};
        dm.dmSize = sizeof dm;
        if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm))
            hz = std::max(int(dm.dmDisplayFrequency), 60);
    }

    void setFullscreen(bool on) {
        // covers the monitor the window is on; Windows then shows frames directly, without its own compositing
        con.set("r_fullscreen", on ? "1" : "0");
        if (on == full || !wnd) return;
        MONITORINFO mi{};
        mi.cbSize = sizeof mi;
        GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST), &mi);
        const RECT &m = mi.rcMonitor, &w = mi.rcWork;
        full = on;
        const bool held = input.captured();
        if (held) ClipCursor(nullptr);
        if (on) {
            GetWindowRect(wnd, &windowed);
            SetWindowLongPtrW(wnd, GWL_STYLE, LONG_PTR(WS_POPUP | WS_VISIBLE));
            SetWindowPos(wnd, HWND_TOP, m.left, m.top, m.right - m.left, m.bottom - m.top,
                SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
        } else {
            RECT r0 = windowed;
            if (r0.right <= r0.left) {
                r0 = {0, 0, std::max(I("r_width"), 640), std::max(I("r_height"), 360)};
                AdjustWindowRect(&r0, WS_OVERLAPPEDWINDOW, FALSE);
                const LONG rw = std::min(r0.right - r0.left, w.right - w.left),
                    rh = std::min(r0.bottom - r0.top, w.bottom - w.top);
                r0 = {w.left + (w.right - w.left - rw) / 2, w.top + (w.bottom - w.top - rh) / 2, 0, 0};
                r0.right = r0.left + rw;
                r0.bottom = r0.top + rh;
            }
            SetWindowLongPtrW(wnd, GWL_STYLE, LONG_PTR(WS_OVERLAPPEDWINDOW | WS_VISIBLE));
            SetWindowPos(wnd, HWND_NOTOPMOST, r0.left, r0.top, r0.right - r0.left, r0.bottom - r0.top,
                SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
        }
        if (held) {
            RECT c;
            GetClientRect(wnd, &c);
            MapWindowPoints(wnd, nullptr, reinterpret_cast<POINT*>(&c), 2);
            ClipCursor(&c);
        }
        readRefresh();
    }

    std::string gameConfig() {
        std::error_code ec;
        stdfs::path best;
        stdfs::file_time_type t{};
        for (auto& e : stdfs::directory_iterator(ql, ec))
            if (e.is_directory(ec))
                for (auto n : {"repconfig.cfg", "qzconfig.cfg"}) {
                    auto p = e.path() / "baseq3" / n;
                    if (stdfs::exists(p, ec)) {
                        auto w = stdfs::last_write_time(p, ec);
                        if (best.empty() || w > t) { best = p; t = w; }
                    }
                }
        return best.empty() ? "" : best.parent_path().string();
    }

    void importQuakeLive(const std::set<std::string>* only = nullptr) {
        // carries over the player's own binds and settings; `only` limits it to settings that are new in this version
        const std::string dir = gameConfig();
        if (dir.empty()) {
            if (!only) defaults();
            return;
        }
        int n = 0, b = 0;
        for (auto f : {"/qzconfig.cfg", "/repconfig.cfg"}) {
            ConfigFile c;
            if (!loadConfig(dir + f, con, c)) continue;
            if (only) {
                translateConfig(c);
                for (auto& [k, v] : c.data.vars) if (only->count(k)) con.set(k, v);
            } else {
                importConfig(c, PART_ALL, con);
                n += c.used;
                b += int(c.data.binds.size());
            }
        }
        if (only) return;
        if (con.binds.empty()) defaults();
        logf("took over %d settings and %d binds from your Quake Live config", n, b);
        if (n) tell("Took over your Quake Live settings.", false);
    }

    void defaults() {
        con.exec(
            "bind w +forward;bind s +back;bind a +moveleft;bind d +moveright;bind SPACE +moveup;bind CTRL " "+movedown;bind SHIFT +speed;bind MOUSE1 +attack;bind MOUSE2 +zoom;bind TAB +scores;bind ENTER " "messagemode;bind t messagemode2;bind ` toggleconsole;bind ESCAPE togglemenu;bind MWHEELUP " "weapnext;bind MWHEELDOWN weapprev;bind 1 \"weapon 1\";bind 2 \"weapon 2\";bind 3 \"weapon " "3\";bind 4 \"weapon 4\";bind 5 \"weapon 5\";bind 6 \"weapon 6\";bind 7 \"weapon 7\";bind 8 " "\"weapon 8\";bind 9 \"weapon 9\";bind F1 \"vote yes\";bind F2 \"vote no\";bind F3 readyup");
    }

    void registerCommands() {
        auto C = [&](const char* n, const char* h, std::function<void(const Console::Args&)> f) {
            con.command(n, h, std::move(f));
        };
        C("quit", "leave the program", [&](auto&) { quit = true; });
        C("connect", "connect <address>", [&](auto& a) {
            if (a.size() > 1) connectTo(a[1]);
        });
        C("disconnect", "leave the server or demo", [&](auto&) { leave(""); });
        C("reconnect", "join the last server again", [&](auto&) {
            if (!live.address.empty()) connectTo(live.address);
        });
        C("demo", "demo <file>", [&](auto& a) {
            if (a.size() > 1) playDemo(a[1]);
        });
        C("toggleconsole", "", [&](auto&) {
            overlay = overlay == ConsoleOv ? (mode == Menu ? MenuOv : None) : ConsoleOv;
            typed.clear();
        });
        C("togglemenu", "", [&](auto&) {
            overlay = overlay == MenuOv && mode != Menu ? None : MenuOv;
            ui.editing = nullptr;
            if (mode != Menu && overlay == MenuOv) pages.open(::Menu::Match);
            if (mode == Live && overlay == MenuOv) live.command("score");
        });
        C("togglefullscreen", "same as Alt+Enter", [&](auto&) { setFullscreen(!full); });
        C("practice", "practice <map> [bots] [skill] [lg|all]", [&](auto& a) {
            startPractice(a.size() > 1 ? a[1] : "thunderstruck", a.size() > 2 ? atoi(a[2].c_str()) : 3,
                a.size() > 3 ? atoi(a[3].c_str()) : 3, a.size() < 5 || a[4] != "all");
        });
        C("ui_page", "ui_page <home|servers|match|stats|demos|settings> [section]", [&](auto& a) {
            static const char* n[] = {"servers", "match", "stats", "demos", "settings"};
            if (a.size() > 1 && iequals(a[1], "home") && mode == Menu) { overlay = MenuOv; pages.open(::Menu::Home); }
            for (int i = 0; i < ::Menu::PageCount; i++)
                if (a.size() > 1 && iequals(a[1], n[i])) {
                    overlay = MenuOv;
                    pages.open(::Menu::Page(i));
                    if (a.size() > 2) pages.tab = std::clamp(atoi(a[2].c_str()), 0, int(::Menu::TabCount) - 1);
                }
        });
        C("messagemode", "chat to everyone", [&](auto&) {
            if (mode == Live) {
                overlay = ChatOv;
                chatCmd = "say";
                typed.clear();
            }
        });
        C("messagemode2", "chat to your team", [&](auto&) {
            if (mode == Live) {
                overlay = ChatOv;
                chatCmd = "say_team";
                typed.clear();
            }
        });
        C("weapon", "weapon <n> [n...]: the first of these you have and have ammo for", [&](auto& a) {
            pickWeapon(a);
        });
        C("weapnext", "", [&](auto&) { cycleWeapon(1); });
        C("weapprev", "", [&](auto&) { cycleWeapon(-1); });
        C("weaplast", "previous weapon", [&](auto&) {
            if (weaponBefore) selectWeapon(weaponBefore);
        });
        C("savedemo", "keep the recording of this match, from when you joined", [&](auto&) {
            if (mode == Live && live.keepDemo()) ui.toast("This match will be saved", theme::good);
            else tell("No match to save.");
        });
        C("record", "record [name]: the same, as in Quake Live", [&](auto& a) {
            if (mode == Live && live.keepDemo(a.size() > 1 ? a[1] : "")) ui.toast("This match will be saved", theme::good);
            else logf("only a running match can be recorded");
        });
        C("stoprecord", "ends the recording here and keeps it", [&](auto&) {
            const std::string f = mode == Live ? live.stopDemo() : "";
            if (!f.empty()) ui.toast("Saved as " + f, theme::good);
            else logf("nothing is being recorded");
        });
        C("next_frag", "jump to the next frag in a demo", [&](auto&) { seekFrag(1); });
        C("prev_frag", "", [&](auto&) { seekFrag(-1); });
        C("screenshot", "save a PNG", [&](auto&) {
            SYSTEMTIME t;
            GetLocalTime(&t);
            std::error_code ec;
            stdfs::create_directories(home + "/screenshots", ec);
            autoShot = home + strf("/screenshots/%04d%02d%02d-%02d%02d%02d-%03d.png", t.wYear, t.wMonth, t.wDay,
                t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        });
        C("messagemode3", "chat to the player you look at", [&](auto&) { whisper(game->lookingAt()); });
        C("messagemode4", "chat to whoever hurt you last", [&](auto&) { whisper(game->lastAttacker()); });
        for (bool target : {true, false})
            C(target ? "tell_target" : "tell_attacker", target ? "tell_target <text>: to the player you look at"
                : "tell_attacker <text>: to whoever hurt you last", [this, target](auto& a) {
                const int who = target ? game->lookingAt() : game->lastAttacker();
                std::string s;
                for (size_t i = 1; i < a.size(); i++) s += (i > 1 ? " " : "") + a[i];
                if (who >= 0 && !s.empty() && mode == Live) live.command(strf("tell %d \"%s\"", who, s.c_str()));
            });
        C("togglechathistory", "the last messages, until you press it again", [&](auto&) { chatHistory = !chatHistory; });
        C("clientmute", "clientmute <number>: hides what somebody writes, or shows it again", [&](auto& a) {
            if (a.size() > 1) logf("%s", game->toggleMute(atoi(a[1].c_str())).c_str());
        });
        for (bool enemy : {true, false})
            C(enemy ? "setenemycolor" : "setteamcolor", "1 to 26, or a colour as 0xRRGGBB", [this, enemy](auto& a) {
                if (a.size() < 2) return;
                const Color c = a[1].size() < 3 ? crosshairWheel(atoi(a[1].c_str())) : toColor(a[1], {255, 255, 255, 255});
                for (auto part : {"HeadColor", "UpperColor", "LowerColor"}) con.set(std::string(enemy ? "cg_enemy" : "cg_team") + part, toHex(c));
            });
        C("play", "play <sound>: one of the game's sounds", [&](auto& a) {
            if (a.size() > 1) audio.playLater(a[1].substr(0, a[1].rfind('.') == a[1].npos ? a[1].size() : a[1].rfind('.')), 1, SND_OTHER);
        });
        C("viewpos", "where you are and look", [&](auto&) {
            if (const PlayerState* p = game->playerState())
                logf("(%.0f %.0f %.0f) : %.0f", double(p->origin.x), double(p->origin.y), double(p->origin.z), double(p->viewangles.y));
        });
        C("clear", "empties the console", [&](auto&) { std::lock_guard l(g_logM); g_log.clear(); });
        C("condump", "condump <file>: writes the console into the settings folder", [&](auto& a) {
            const std::string f = home + "/" + stdfs::path(a.size() > 1 ? a[1] : "console").stem().string() + ".txt";
            std::string t;
            { std::lock_guard l(g_logM); for (auto& s : g_log) t += s + "\n"; }
            logf(writeWhole(f, t) ? "wrote %s" : "could not write %s", f.c_str());
        });
        C("bindlist", "every key and what it does", [&](auto&) {
            for (auto& [k, v] : con.binds) logf("%-12s \"%s\"", k.c_str(), v.c_str());
        });
        C("cmdlist", "every command", [&](auto& a) {
            for (auto& n : con.complete(""))
                if (!con.find(n) && (a.size() < 2 || lower(n).find(lower(a[1])) != n.npos)) logf("%-22s %s", n.c_str(), con.helpFor(n).c_str());
        });
        // these mean something to the old engine only
        for (auto n : {"wait", "snd_restart", "in_restart", "cvar_restart", "postprocess_restart", "loadhud", "loaddeferred", "sizeup", "sizedown",
            "imagelist", "modelist", "shaderlist", "music", "startorbit", "web_showbrowser", "web_hidebrowser", "web_reload"})
            C(n, "", [](auto&) {});
        C("screenshotjpeg", "same as screenshot", [&](auto&) { con.exec("screenshot"); });
        C("vid_restart", "", [&](auto&) { r.applySettings(); r.reloadTextures(); });
        C("findservers", "refresh the server list", [&](auto&) {
            std::string why;
            steam.init(why);
            if (!steam.ready()) tell(why);
            browser.steam = &steam;
            browser.refresh(recent);
        });
        C("exec", "exec <name>: run a config from this folder's configs, or import one from Quake Live", [&](auto& a) {
            if (a.size() < 2) return;
            const std::string f = con.locate ? con.locate(a[1]) : a[1];
            std::error_code ec;
            if (!stdfs::exists(f, ec)) { logf("cannot find a config called %s", a[1].c_str()); return; }
            // whole configs, ours or Quake Live's, are loaded like in the menu; anything else is a list of commands
            ConfigFile c;
            if (loadConfig(f, con, c) && (c.version || lower(f).starts_with(lower(ql))))
                logf("%s", importConfig(c, PART_ALL, con).c_str());
            else
                con.execFile(f);
            if (game) { applyRender(); input.rebind(); }
        });
        C("writeconfig", "writeconfig [name]: save now, or keep these settings under a name", [&](auto& a) {
            if (a.size() < 2) { save(); return; }
            std::error_code ec;
            stdfs::create_directories(home + "/configs", ec);
            const std::string n = stdfs::path(a[1]).stem().string();
            logf(saveConfig(con, home + "/configs/" + n + ".cfg") ? "saved as %s" : "could not save %s", n.c_str());
        });
        C("importconfig", "take over your Quake Live settings again", [&](auto&) {
            importQuakeLive();
            input.rebind();
        });
        C("cvarlist", "search settings", [&](auto& a) {
            for (auto& n : con.complete(""))
                if (a.size() < 2 || lower(n).find(lower(a[1])) != n.npos)
                    logf("%-28s %s", n.c_str(), con.helpFor(n).c_str());
        });
        C("demo_seek", "demo_seek <seconds>", [&](auto& a) {
            if (a.size() > 1) seekDemo(demoTime + atof(a[1].c_str()) * 1000);
        });
        C("demo_eyes", "a replay through the eyes of your opponent and back", [&](auto&) { switchEyes(); });
        C("demo_pause", "", [&](auto&) { demoPaused = !demoPaused; });
        C("demo_speed", "", [&](auto& a) {
            if (a.size() > 1) demoSpeed = std::clamp(atof(a[1].c_str()), 0.05, 16.0);
        });
        for (auto n : {
            "+forward", "+back", "+moveleft", "+moveright", "+moveup", "+movedown", "+speed", "+attack", "+zoom",
            "+scores", "+button2", "+button3", "+chat", "+left", "+right", "+lookup", "+lookdown", "+mlook", "+strafe",
            "+acc", "+pee", "+pstats", "+weapon", "+voice"
        })
            C(n, "", [](auto&) {});
        con.unknown = [&](const std::string& s) {
            // settings of the old engine are no business of the server, which kicks for too many unknown commands
            const std::string n = lower(s.substr(0, s.find(' ')));
            bool setting = n == "centerview" || n == "net_restart";
            for (auto p : {"+", "-", "cg_", "r_", "cl_", "s_", "m_", "com_", "ui_", "in_", "web_", "g_", "sv_", "net_"}) setting |= n.starts_with(p);
            if (mode == Live && !setting)
                live.command(s);
            else
                logf("unknown command \"%s\"", s.c_str());
        };
    }

    void whisper(int client) {
        if (mode != Live || client < 0) return;
        overlay = ChatOv;
        chatCmd = strf("tell %d", client);
        whisperTo = game->nameOf(client);
        typed.clear();
    }

    void save() {
        if (keep && !store.flush(con)) logf("could not save the settings to %s", store.path.c_str());
    }

    void setRecent(std::vector<std::string> r) {
        recent = std::move(r);
        std::string l;
        for (auto& s : recent) l += (l.empty() ? "" : " ") + s;
        con.set("ui_recent", l);
    }

    // Everything you change is written within a second, by another thread.
    void autosave() {
        if (!keep) return;
        const bool before = store.failed();
        if (store.tick(con, nowNs())) {   // the file was edited, or another qlnext wrote to it
            applyRender();
            input.rebind();
            infoAt = 0;
        }
        if (store.failed() && !before) tell("Cannot save your settings in " + home + ".");
    }

    // The size and place of the window, for the next start.
    void windowMoved() {
        if (full || !wnd || IsIconic(wnd)) return;
        RECT w, c;
        GetWindowRect(wnd, &w);
        GetClientRect(wnd, &c);
        const bool most = IsZoomed(wnd);
        if (!most) {
            con.set("r_width", std::to_string(c.right));
            con.set("r_height", std::to_string(c.bottom));
            con.set("ui_window", strf("%ld %ld 0", w.left, w.top));
        } else if (const std::string s = con.find("ui_window")->value; !s.empty())
            con.set("ui_window", s.substr(0, s.rfind(' ')) + " 1");
        else
            con.set("ui_window", "0 0 1");
    }

    // ---- maps from the Workshop ----
    // What a server uses and this PC does not have yet. It is fetched before you go in, as in Quake Live, so nothing is
    // downloaded in the middle of a fight. If only the map is there already, Enter goes in without the rest.
    struct Fetch {
        std::vector<u64> items;
        std::string map, text;
        std::function<void()> then;   // once the map is here; empty while there is nothing to wait for
        i64 looked = 0, moved = 0;
        u64 done = 0;
        double share = 0;   // of the download that is here
        bool added = false;   // something came in that nobody has read yet
    } fetch;
    std::set<u64> mounted, given;   // given: did not come last time, not worth waiting for again

    bool hasMap(const std::string& m) const { return fs.exists("maps/" + m + ".bsp"); }

    // False: there is nothing to wait for, carry on.
    bool fetchItems(const std::string& list, const std::string& map, std::function<void()> then) {
        fetch = {.map = map, .added = fetch.added};
        Lexer lx(list);
        std::string t, why;
        while (lx.next(t)) {
            const u64 id = strtoull(t.c_str(), nullptr, 10);
            if (!id || mounted.count(id)) continue;
            if (!steam.init(why)) break;
            if (steam.item(id).here)
                mountItem(id);
            else if (steam.fetchItem(id) && !(given.count(id) && hasMap(map)))
                fetch.items.push_back(id);
        }
        takeIn();
        if (fetch.items.empty()) return false;
        fetch.then = std::move(then);
        fetch.moved = nowNs();
        return true;
    }

    void mountItem(u64 id) {
        const std::string at = steam.itemFolder(id);
        if (at.empty()) return;
        mounted.insert(id);
        fetch.added |= fs.mountMore(at);
    }

    void takeIn() {
        if (!fetch.added) return;
        fetch.added = false;
        lib.loadScripts(fs);
        r.forgetMissing();
        audio.forgetMissing();
        game->forgetMissing();
        live.setPaks(fs.packCrcs());
        pages.newMaps();
    }

    void goIn() {
        for (u64 id : fetch.items) given.insert(id);
        auto then = std::exchange(fetch.then, nullptr);
        fetch.items.clear();
        fetch.text.clear();
        fetch.share = 0;
        takeIn();
        then();
    }

    // Four times a second while something is on its way. False when the map will not come.
    bool fetchStep() {
        const i64 now = nowNs();
        if (now - fetch.looked < 250000000LL) return true;
        fetch.looked = now;
        u64 done = 0, total = 0;
        for (size_t i = 0; i < fetch.items.size();) {
            const Steam::Item it = steam.item(fetch.items[i]);
            if (it.here) {
                mountItem(fetch.items[i]);
                fetch.items.erase(fetch.items.begin() + long(i));
                fetch.moved = now;
                continue;
            }
            done += it.done;
            total += it.total;
            i++;
        }
        if (done != fetch.done) { fetch.done = done; fetch.moved = now; }
        const double mb = 1048576;
        const bool map = hasMap(fetch.map);
        fetch.share = total ? double(done) / double(total) : 0;
        fetch.text = (total ? strf("Downloading, %.0f of %.0f MB", double(done) / mb, double(total) / mb) : "Downloading")
            + (map && mode == Live ? ". Enter skips it." : "");
        const i64 still = now - fetch.moved;
        if (map && (fetch.items.empty() || still > 12000000000LL)) { goIn(); return true; }
        return !fetch.items.empty() && still < 45000000000LL;
    }

    // ---- sessions ----
    std::vector<std::string> heldBack;   // what the server said while the map was on its way

    void onGamestate() override {
        if (mode != Live) { game->setGamestate(demo.parser.gs); return; }
        heldBack.clear();
        if (!fetchItems(liveGs.cs[715], lower(infoValue(liveGs.cs[0], "mapname")), [this] { enter(); })) enter();
    }

    // Who goes by which name today. Only from servers: a recording says nothing about now.
    void noteName(int client) {
        if (mode != Live || client < 0 || client > 63) return;
        const std::string& s = game->gamestate().cs[size_t(CS_PLAYERS + client)];
        names.seen(strtoull(infoValue(s, "st").c_str(), nullptr, 10), infoValue(s, "n"), i64(::time(nullptr)));
    }

    void enter() {
        game->setGamestate(liveGs);
        if (!game->mapError.empty()) {
            live.disconnect();
            const std::string map = game->mapName;
            game->loadBackdrop(con.find("ui_backdrop")->value);
            leave("You do not have the map " + map + ", and the server offers no download.");
            return;
        }
        r.freshText();
        live.loaded();
        lastSpawn = -1;
        lastCmdSeq = lastDoneCmd = -1;
        joinOwn = game->net.ownServer || (goingBack && playedThere);
        game->fights.demo = live.recording();
        con.set("ui_backdrop", game->mapName);
        for (auto& s : heldBack) game->serverCommand(s);
        heldBack.clear();
        for (int i = 0; i < 64; i++) noteName(i);
        if (goingBack) { goingBack = false; wentBack = nowNs(); callUser(); }
    }

    void onServerCommand(int, const std::string& s) override {
        if (mode == Live && fetch.then) { heldBack.push_back(s); return; }
        game->serverCommand(s);
        if (s.starts_with("cs ")) noteName(atoi(s.c_str() + 3) - CS_PLAYERS);
    }
    void onSnapshot(const Snapshot& s) override { if (mode != Live || !fetch.then) showSnapshot(s); }

    void showSnapshot(const Snapshot& s) {
        if (mode != Demo || eyes.who() < 0) { game->addSnapshot(s); return; }
        if (!eyes.health) {   // it may still have been reading when you changed over
            std::lock_guard l(marksM);
            eyes.health = healths;
        }
        game->addSnapshot(eyes.through(s));
        game->eyesSeen = eyes.seen();
        game->eyesHealth = eyes.hurtKnown();
    }

    // Between your view and that of whoever you are fighting.
    void switchEyes() {
        if (mode != Demo) return;
        int who = -1;
        if (eyes.who() < 0 && (who = game->facing()) < 0) { ui.toast("No opponent in view", theme::dim); return; }
        int late = 60;
        {
            std::lock_guard l(marksM);
            if (auto i = lates.find(who); i != lates.end()) late = i->second;
        }
        eyes.watch(who, late);
        game->eyes = who >= 0;
        game->lateMost = who >= 0 ? 200 : 80;
        seekDemo(demoTime, true);
    }

    std::string userinfo() {
        std::string n = name->value.empty() ? steam.personaName() : name->value;
        if (n.empty()) n = "UnnamedPlayer";
        std::string u;
        auto P = [&](const char* k, std::string v) {
            std::erase_if(v, [](char c) { return c == '\\' || c == '"' || c == ';'; });
            u += std::string("\\") + k + "\\" + v;
        };
        P("name", n);
        P("rate", rate->value);
        P("snaps", "40");
        for (auto k : {"model", "headmodel", "color1", "color2", "handicap", "cg_autoHop", "cg_autoAction",
            "cg_predictItems"})
            P(k, con.find(k)->value);
        P("country", con.find("country")->value.empty() ? steam.country() : lower(con.find("country")->value));
        P("sex", "male");
        if (!con.find("password")->value.empty()) P("password", con.find("password")->value);
        return u;
    }

    static bool ownAddress(const std::string& a) {
        return a.starts_with("127.") || a.starts_with("localhost") || a.starts_with("192.168.") || a.starts_with("10.");
    }

    void startPractice(const std::string& map, int bots, int skill, bool lg) {
        leave("");
        std::string why;
        if (!practice.start(ql, home, map, bots, skill, lg, why)) { tell(why); return; }
        const auto keep = recent;
        connectTo(PracticeServer::kAddress, true);
        if (mode != Live) practice.stop();
        setRecent(keep);
    }

    void sendIdentity() {
        if (mode != Live || live.state() != LinkState::Active) return;
        const std::string u = userinfo();
        if (u == sentInfo) return;
        sentInfo = u;
        live.command("userinfo \"" + u + "\"");
    }

    void connectTo(std::string a, bool ownServer = false) {
        if (!ownServer) leave("");   // leaving also ends the practice server, which has only just started
        std::string why;
        if (std::string at, pw; serverLink(a, at, pw)) {
            a = at;
            if (!pw.empty()) con.set("password", pw);
        }
        const bool local = a.starts_with("127.") || a.starts_with("localhost");
        if (!steam.init(why) && !local) {
            tell(why);
            overlay = MenuOv;
            return;
        }
        if (a.find(':') == a.npos) a += ":27960";
        auto last = recent;
        std::erase(last, a);
        last.insert(last.begin(), a);
        if (last.size() > 8) last.pop_back();
        setRecent(std::move(last));
        AuthTicket t = steam.newTicket();
        if (steam.ready() && t.ticket.empty()) {   // most likely Steam itself was restarted in the meantime
            people.stop();   // starts again by itself, see takeFaces
            if (steam.again(why)) t = steam.newTicket();
            else if (!local) { tell(why); return; }
        }
        if (!steam.ready()) {
            t.steamId = 76561197960265729ull;
            t.ticket.assign(64, 0);
        } else if (t.ticket.empty()) { tell("Steam refused the login. Does this account own Quake Live?"); return; }
        live.recordDir = home + "/demos";
        live.recordAll = autorec->i;
        live.patience = 15000000000LL;
        live.setPaks(fs.packCrcs());
        sentInfo = userinfo();
        game->net.ownServer = ownAddress(a);
        if (!live.connect(a, sentInfo, std::move(t))) { tell(live.message()); return; }
        mode = Live;
        overlay = None;
        pages.notice.clear();
        weapon = 0;
    }

    void leave(const std::string& why) {
        goingBack = false;
        if (mode == Live) { live.disconnect(); steam.cancelTicket(); }
        fetch.then = nullptr;
        fetch.text.clear();
        fetch.share = 0;
        heldBack.clear();
        chatHistory = false;
        // a full server keeps us waiting for a slot; anything else ends the wait
        if (!sh.waiting.empty() && mode == Live && live.address == sh.waiting && lower(why).find("full") == why.npos) sh.waiting.clear();
        stopMarks();
        heldWeapon.clear();
        zoomOn = false;
        if (mode == Live || practice.running()) practice.stop();
        audio.stopAll();
        if (mode != Menu) {
            overlay = MenuOv;
            game->leaveGame();
            if (pages.page == ::Menu::Match) pages.open(::Menu::Home);
        }
        mode = Menu;
        eyes.watch(-1, 0);
        game->eyes = false;
        game->lateMost = 80;
        tell(why, why != "Demo finished.");
    }

    void playDemo(const std::string& f) {
        leave("");
        std::string p = f;
        std::error_code ec;
        if (!stdfs::exists(p, ec))
            for (auto& d : demoFiles())
                if (stdfs::path(d).filename().string() == f || stdfs::path(d).stem().string() == f) p = d;
        if (!demo.open(p)) { tell("Cannot open that demo."); return; }
        if (!hasMap(demo.map)) {
            if (fetchItems(demo.items, demo.map, [this, p] { playDemo(p); })) {
                ui.toast("Downloading " + demo.map);
                return;
            }
            if (!hasMap(demo.map)) { tell("You do not have the map " + demo.map + ", and the demo offers no download."); return; }
        }
        mode = Demo;
        overlay = None;
        demoTime = demo.first;
        demoPaused = false;
        demoSpeed = 1;
        eyes.watch(-1, 0);
        game->eyes = false;
        game->lateMost = 80;
        pages.notice.clear();
        findMarks(p);
    }

    void stopMarks() {
        markStop = true;
        if (marker.joinable()) marker.join();
        std::lock_guard l(marksM);
        marks.clear();
        lates.clear();
        healths.reset();
    }

    void findMarks(const std::string& file) {
        stopMarks();
        markStop = false;
        marker = std::thread([this, file] {
            DemoReader d;
            if (!d.open(file)) return;
            struct Find : MessageSink {
                ServerMessageParser* parser;
                std::shared_ptr<HealthLog> health = std::make_shared<HealthLog>();
                std::map<int, int> seen;   // an event stays in several updates; it counts once
                std::vector<Mark> out;
                LateFinder late;

                void onGamestate() override { health->gamestate(parser->gs); }
                void onServerCommand(int, const std::string& c) override { health->command(c); }
                void onSnapshot(const Snapshot& s) override {
                    late.add(s);
                    health->add(s);
                    for (auto& e : s.entities) {
                        if (e.eType != ET_EVENTS + 58) continue;
                        const auto it = seen.find(e.number);
                        const bool fresh = it == seen.end() || s.serverTime - it->second > 120;
                        seen[e.number] = s.serverTime;
                        const int who = e.otherEntityNum, by = e.otherEntityNum2, me = s.ps.clientNum;
                        if (fresh && (who == me || by == me)) out.push_back({s.serverTime, who != me});
                    }
                }
            } f;
            f.parser = &d.parser;
            while (!markStop && d.next(f)) {}
            auto late = f.late.find();
            f.health->finish();
            std::lock_guard l(marksM);
            if (!markStop) { marks = std::move(f.out); lates = std::move(late); healths = f.health; }
        });
    }

    void seekFrag(int dir) {   // two and a half seconds before it, so you see it happen
        if (mode != Demo) return;
        int to = -1;
        {
            std::lock_guard l(marksM);
            for (auto& m : marks) {
                if (!m.frag) continue;
                const double at = m.time - 2500;
                if (dir > 0 && at > demoTime + 200) { to = int(at); break; }
                if (dir < 0 && at < demoTime - 1500) to = int(at);
            }
        }
        if (to >= 0) seekDemo(to);
    }

    void seekDemo(double t, bool again = false) {   // again: even if it is right here
        if (mode != Demo) return;
        t = std::max(std::min(t, double(demo.last) - 100), double(demo.first));
        if (again || t < demoTime || t > demoTime + 2000) {
            demo.rewind();
            struct Skip : MessageSink {
                App* a;
                double upTo;
                bool gs = false;
                void onGamestate() override { a->game->setGamestate(a->demo.parser.gs); }

                void onServerCommand(int, const std::string& s) override {
                    if (s.starts_with("cs ") || s.starts_with("scores") || s.starts_with("smscores"))
                        a->game->serverCommand(s);
                }

                void onSnapshot(const Snapshot& s) override {
                    if (s.serverTime >= upTo - 400) a->showSnapshot(s);
                    last = s.serverTime;
                }

                int last = 0;
            } k;
            k.a = this;
            k.upTo = t;
            while (k.last < t && demo.next(k)) {}
        }
        demoTime = t;
    }

    std::vector<std::string> demoFiles() {
        std::vector<std::string> v;
        std::error_code ec;
        auto add = [&](const stdfs::path& p) {
            for (auto& e : stdfs::directory_iterator(p, ec))
                if (e.path().extension() == ".dm_91") v.push_back(e.path().string());
        };
        add(home + "/demos");
        for (auto& e : stdfs::directory_iterator(ql, ec)) if (e.is_directory(ec)) add(e.path() / "baseq3" / "demos");
        std::sort(v.begin(), v.end(), [](auto& a, auto& b) {
            std::error_code e;
            return stdfs::last_write_time(a, e) > stdfs::last_write_time(b, e);
        });
        return v;
    }

    // ---- weapons ----
    i64 slotTried = 0;

    void selectWeapon(int w) {
        const PlayerState* p = game->playerState();
        if (!p || w < 1 || w >= WP_COUNT) return;
        if (!(p->stats[STAT_WEAPONS] & (1 << w)) || w == weapon) return;
        if (!p->ammo[w] && w != WP_GAUNTLET && w != WP_GRAPPLE && !I("cg_switchToEmpty")) return;
        weaponBefore = weapon;
        weapon = w;
        cmdWeapon = w;
        if (mode == Live) live.wake();   // the change leaves now, not with the next tick
        weaponChanged();
    }

    // Two seconds on the trigger without a shot, alive and with ammo, should not happen. If it does, the console says why.
    void watchTrigger(const PlayerState& p) {
        const i64 now = nowNs();
        const bool want = input.held(ACT_ATTACK) && p.pm_type == PM_NORMAL && p.stats[STAT_HEALTH] > 0 && !(p.pm_flags & (PMF_FOLLOW | PMF_NO_ATTACK))
            && p.weapon != WP_GAUNTLET && (p.weapon <= 0 || p.weapon >= WP_COUNT || p.ammo[p.weapon]);
        if (!want || p.weaponstate == 3) { firedAt = now; saidStuck = false; return; }
        if (saidStuck || now - firedAt < 2000000000LL) return;
        saidStuck = true;
        logf("The trigger does nothing: weapon %d, asked for %d, have %x, state %d, wait %d, flags %x, talking %d", p.weapon, cmdWeapon.load(),
            unsigned(p.stats[STAT_WEAPONS]), p.weaponstate, p.weaponTime, unsigned(p.pm_flags), int(cmdTalk.load()));
    }

    // Quake Live's per-weapon commands
    void weaponChanged() {
        for (const std::string& n : {std::string("cg_weaponConfig"),
            std::string("cg_weaponConfig_") + kWeaponKeys[weapon]})
            if (const Cvar* c = con.find(n); c && !c->value.empty()) con.exec(std::string(c->value));
    }

    // "6 8 3 5": the first one that is there and loaded
    void pickWeapon(const Console::Args& a) {
        const PlayerState* p = game->playerState();
        if (!p) return;
        if (a.size() > 1 && lower(a[1]) == "toggle") { if (weaponBefore) selectWeapon(weaponBefore); return; }
        for (size_t i = 1; i < a.size(); i++) {
            const int w = atoi(a[i].c_str());
            if (w < 1 || w >= WP_COUNT || !(p->stats[STAT_WEAPONS] & (1 << w))) continue;
            if (a.size() > 2 && w != WP_GAUNTLET && p->ammo[w] == 0) continue;
            selectWeapon(w);
            return;
        }
    }

    void cycleWeapon(int d) {
        const PlayerState* p = game->playerState();
        if (!p) return;
        int w = weapon ? weapon : p->weapon;
        for (int i = 0; i < WP_COUNT; i++) {
            w = (w + d + WP_COUNT) % WP_COUNT;
            if (w > WP_GAUNTLET && w != WP_GRAPPLE && (p->stats[STAT_WEAPONS] & (1 << w)) && p->ammo[w] != 0) {
                selectWeapon(w);
                return;
            }
        }
    }

    InputSample sample(i64 at, const Vec3* knownAngles = nullptr) {   // command thread, which also passes the time; it alone uses up short taps
        InputSample s;
        s.angles = knownAngles ? *knownAngles : input.angles();
        s.weapon = u8(cmdWeapon.load());
        s.fov = u8(std::clamp(cmdFov.load(), 10, 130));
        auto h = [&](Action a) { return at ? input.take(a) : input.held(a); };
        int m = h(ACT_WALK) ? 64 : 127;
        s.forward = i8(m * (h(ACT_FORWARD) - h(ACT_BACK)));
        s.right = i8(m * (h(ACT_RIGHT) - h(ACT_LEFT)));
        const bool jump = h(ACT_UP);
        s.up = i8(127 * (jump - h(ACT_DOWN)));
        if (jump) s.buttons |= BUTTON_JUMP;
        if (h(ACT_ATTACK) && !noFire) s.buttons |= BUTTON_ATTACK;
        if (h(ACT_USE)) s.buttons |= BUTTON_USE_HOLDABLE;
        if (h(ACT_GESTURE)) s.buttons |= BUTTON_GESTURE;
        if (h(ACT_WALK) && (s.forward || s.right)) s.buttons |= BUTTON_WALKING;
        if (cmdTalk) s.buttons |= BUTTON_TALK;
        if (s.buttons || s.forward || s.right || s.up) s.buttons |= BUTTON_ANY;
        return s;
    }

    // ---- frame ----
    void updateCapture() {
        bool want = active && !noGrab && overlay == None && mode == Live;   // demos keep the mouse for the timeline
        cmdTalk = overlay == ConsoleOv || overlay == ChatOv;
        if (want != input.captured()) {
            input.capture(want);
            if (want) {
                RECT c;
                GetClientRect(wnd, &c);
                MapWindowPoints(wnd, nullptr, reinterpret_cast<POINT*>(&c), 2);
                ClipCursor(&c);
                while (ShowCursor(FALSE) >= 0) {}
            } else {
                ClipCursor(nullptr);
                while (ShowCursor(TRUE) < 0) {}
            }
        }
    }

    void focus(bool on) {
        active = on;
        input.setFocus(on);
        if (game) updateCapture();
        if (on) store.reread();
    }

    // Windows does not always say when the window comes to the front, for one after an update started it: the menu took
    // clicks, but no key and no mouse movement reached the game. So look for ourselves as well.
    void watchFocus() {
        if (noGrab || nowNs() - focusSeen < 50000000LL) return;
        focusSeen = nowNs();
        const bool front = GetForegroundWindow() == wnd;
        if (front != active || front != input.focused()) focus(front);
    }

    void handleKeys() {
        for (auto& e : input.events()) {
            if (noGrab) continue;
            if (!e.down) {   // "+weapon n" goes back when its key is let go
                if (e.key == pickKey) pickKey.clear();
                if (auto h = heldWeapon.find(e.key); h != heldWeapon.end()) {
                    const int to = h->second;
                    heldWeapon.erase(h);
                    if (to) selectWeapon(to);
                }
                continue;
            }
            if (!active) continue;
            if (overlay == MenuOv && pages.wantsKey()) {
                pages.giveKey(e.key);
                if (e.key.starts_with("MOUSE")) ignoreClick = nowNs() + 200000000LL;
                continue;
            }
            std::string b = con.binding(e.key);
            std::string cmd = lower(b.substr(0, b.find_first_of(" ;")));
            // Alt+Enter is handled by the window
            if (e.key == "ENTER" && (GetAsyncKeyState(VK_MENU) & 0x8000)) continue;
            if (e.key == "ENTER" && mode == Live && fetch.then && hasMap(fetch.map)) { goIn(); continue; }
            if (e.key == "ESCAPE" && overlay == MenuOv && pages.escape()) continue;
            if (e.key == "ESCAPE") {
                if (overlay == ConsoleOv || overlay == ChatOv)
                    overlay = mode == Menu ? MenuOv : None;
                else if (ui.editing)
                    ui.editing = nullptr;
                else if (mode == Live && live.state() != LinkState::Active)
                    leave("");
                else
                    con.exec("togglemenu");
                continue;
            }
            if ((cmd == "toggleconsole" || e.key == "`") && overlay != ChatOv && !(overlay == MenuOv && ui.editing)) {
                con.exec("toggleconsole");
                fieldOpened(e.vk);
                continue;
            }
            if (overlay == None && mode == Live && e.key.size() == 1 && e.key[0] >= '1' && e.key[0] <= '3' && game->mapVoteOpen()) {
                live.command("vote " + e.key);   // the three maps at the end of a match
                game->mapPick = e.key[0] - '0';
                continue;
            }
            if (e.vk == VK_RETURN && overlay == ChatOv) typing.rawEnter(nowNs());
            if (e.vk == VK_RETURN && overlay == None && typing.alreadySent(nowNs())) continue;
            if (overlay != None) {
                if (e.key == "MWHEELUP") wheel++;
                if (e.key == "MWHEELDOWN") wheel--;
                if (overlay == MenuOv && !e.key.starts_with("MOUSE"))
                    uiKey = e.key.starts_with("MWHEEL") ? (GetKeyState(VK_CONTROL) & 0x8000 ? "CTRLWHEEL" : uiKey)
                        : e.key;
                continue;
            }
            if (mode == Demo) {
                if (e.key == "SPACE") { demoPaused = !demoPaused; continue; }
                if (e.key == "RIGHTARROW") { seekDemo(demoTime + 5000); continue; }
                if (e.key == "LEFTARROW") { seekDemo(demoTime - 5000); continue; }
                if (e.key == "N") { seekFrag(1); continue; }
                if (e.key == "P") { seekFrag(-1); continue; }
                if (e.key == "E") { switchEyes(); continue; }
                if (e.key == "UPARROW") { demoSpeed = std::min(demoSpeed * 2, 16.0); continue; }
                if (e.key == "DOWNARROW") { demoSpeed = std::max(demoSpeed / 2, 0.0625); continue; }
            }
            if (cmd == "+weapon" && mode == Live) {
                const int was = weapon;
                pickWeapon(Console::split(b));
                heldWeapon[e.key] = weapon != was ? was : 0;
            }
            if (cmd == "+attack")
                if (const int who = game->watchable(); who >= 0) { live.command(strf("follow %d", who)); pickKey = e.key; }
            if (cmd == "+zoom") zoomOn = !zoomOn;
            if (!b.empty() && b[0] != '+')
                con.exec(b);
            else if (b.find(';') != b.npos) {   // "+attack; weapon 6": the rest runs when the key goes down
                for (size_t i = b.find(';') + 1; i < b.size();) {
                    const size_t end = std::min(b.find(';', i), b.size());
                    const std::string part = b.substr(i, end - i);
                    i = end + 1;
                    if (const size_t from = part.find_first_not_of(' '); from != part.npos && part[from] != '+') con.exec(part);
                }
            }
            if (cmd.starts_with("messagemode") && overlay == ChatOv) fieldOpened(e.vk);
        }
    }

    Typing typing;

    std::string* field() { return overlay == ConsoleOv || overlay == ChatOv ? &typed : overlay == MenuOv ? ui.editing : nullptr; }
    void fieldOpened(int vk) {
        for (wchar_t c : typing.opened(vk, nowNs())) if (field()) write(c);
    }

    void onChar(wchar_t ch) { if (typing.letter(ch, field() != nullptr, nowNs())) write(ch); }

    void write(wchar_t ch) {
        std::string* t = field();
        const size_t most = overlay == ChatOv ? 149 : 250;   // the server cuts chat there (qagame 0x100414d4)
        if (ch == 8) {
            while (!t->empty() && (u8(t->back()) & 0xc0) == 0x80) t->pop_back();
            if (!t->empty()) t->pop_back();
            return;
        }
        if (ch == 22) {
            if (OpenClipboard(wnd)) {
                if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
                    if (auto* s = static_cast<const wchar_t*>(GlobalLock(h))) {
                        char all[1024] = {};
                        WideCharToMultiByte(CP_UTF8, 0, s, int(std::min(wcslen(s), size_t(250))), all, sizeof all - 1, nullptr, nullptr);
                        for (const char* c = all; *c && t->size() < most; c++) if (u8(*c) >= 32) *t += *c;
                        GlobalUnlock(h);
                    }
                }
                CloseClipboard();
            }
            return;
        }
        if (ch == 9 && overlay == ConsoleOv) {
            auto c = con.complete(typed);
            if (c.size() == 1)
                typed = c[0] + " ";
            else if (!c.empty()) {
                std::string p = c[0];
                for (auto& s : c) {
                    size_t k = 0;
                    while (k < p.size() && k < s.size() && tolower(p[k]) == tolower(s[k])) k++;
                    p.resize(k);
                }
                if (p.size() > typed.size()) typed = p;
                for (size_t i = 0; i < c.size() && i < 24; i++)
                    logf("  %-28s %s", c[i].c_str(), con.helpFor(c[i]).c_str());
            }
            return;
        }
        if (ch == 13) {
            for (char& c : typed) if (overlay == ChatOv && c == '"') c = '\'';   // it would end the message
            if (overlay == ConsoleOv) {
                std::string s = typed;
                typed.clear();
                conScroll = 0;
                if (!s.empty()) {
                    history.push_back(s);
                    histPos = history.size();
                    logf("] %s", s.c_str());
                    if (s[0] == '/' || s[0] == '\\') s = s.substr(1);
                    con.exec(s);
                    input.rebind();
                    applyRender();
                }
            } else if (overlay == ChatOv) {
                if (!typed.empty()) live.command(chatCmd + " \"" + typed + "\"");
                typed.clear();
                overlay = None;
                typing.sent(nowNs());
            }
            return;
        }
        if (ch >= 32) {
            char b[8];
            int n = WideCharToMultiByte(CP_UTF8, 0, &ch, 1, b, 8, nullptr, nullptr);
            if (t->size() + size_t(n) <= most) t->append(b, size_t(n));
        }
    }

    void frame(double ms) {
        {
            const int q = r.set.textureQuality, p = r.set.picmip;
            applyLook(con, r.set);
            if (q != r.set.textureQuality || p != r.set.picmip) r.reloadTextures();
        }
        if (nowNs() - infoAt > 700000000LL) {
            infoAt = nowNs();
            if (con.revision != sentInfoRev) {
                sentInfoRev = con.revision;
                sendIdentity();
            }
            if (mode == Live && game->fights.demo.empty()) game->fights.demo = live.recording();
        }
        i64 now = nowNs();
        audio.volume = vol->f;
        audio.headphones = I("s_headphones");
        handleKeys();
        updateCapture();
        const PlayerState* seen = game->playerState();
        if (!seen || seen->stats[STAT_HEALTH] <= 0) zoomOn = false;
        noFire = seen && (seen->pm_type == PM_SPECTATOR || (seen->pm_flags & PMF_FOLLOW)) && (!pickKey.empty() || game->watchable() >= 0);
        const bool zoomed = I("cg_zoomToggle") ? zoomOn : input.held(ACT_ZOOM);
        game->zooming = zoomed && mode == Live;
        game->showScores = input.held(ACT_SCORES);
        game->showAcc = input.held(ACT_ACC);
        game->peeing = input.held(ACT_PEE);
        if (static i64 asked = 0; game->showAcc && mode == Live && nowNs() - asked > 1000000000LL) { asked = nowNs(); live.command("acc"); }
        game->showChat = overlay == ChatOv || input.held(ACT_CHAT) || chatHistory;
        if (!game->showChat) game->chatBack = 0;
        game->net.live = mode == Live;
        priority.playing((active && mode == Live) || measuring);
        cores.frame((active || measuring) && game->ready() && ((mode == Live && live.state() == LinkState::Active) || mode == Demo));
        waitForSlot();
        if (game->attention) {   // something needs you while another window is in front
            game->attention = false;
            callUser();
        }
        if (mode == Live) {
            live.drain(*this, liveGs);
            if (mode != Live) { drawIdle(ms); return; }
            if (live.state() == LinkState::Off) {
                std::string m = live.message();
                std::erase(m, '"');
                // The server restarted, or the way to it was gone for too long: knock until it opens, on the usual way in, where
                // Escape ends it. Not twice in a row, or a server that breaks down again and again would never let you go.
                const bool cut = live.cutOff() && !game->net.ownServer && nowNs() - wentBack > 20000000000LL,
                    full = goingBack && lower(m).find("full") != m.npos;
                const std::string at = live.address;
                playedThere = false;
                for (auto& l : game->roster()) playedThere |= l.self && l.team == 0;   // teams are the server's to choose
                leave(cut ? "" : m.empty() ? "Connection closed." : m);
                if (cut) {
                    connectTo(at);
                    live.patience = 180000000000LL;
                    goingBack = mode == Live;
                    wentBack = nowNs();
                } else if (full) {   // the others were faster
                    sh.waiting = at;
                    waitAsked = 0;
                }
                drawIdle(ms);
                return;
            }
            // "connect <address>; password <x>": the second half comes after the first has started
            if (live.state() < LinkState::AwaitingGamestate)
                if (std::string u = userinfo(); u != sentInfo) { sentInfo = std::move(u); live.identity(sentInfo); }
            if (live.state() != LinkState::Active || !game->ready()) {
                if (fetch.then && !fetchStep()) {
                    leave("Could not download the map " + fetch.map + ".");
                    drawIdle(ms);
                    return;
                }
                drawConnecting(ms);
                shot();
                return;
            }
            sceneOver();
            live.commandRate = std::clamp(cmdrate->i, 60, 500);
            live.packetDup = std::clamp(dup->i, 0, 5);
            live.recordAll = autorec->i;
            live.extraDelay = std::clamp(nudge->f, 0.0f, 100.0f);
            live.viewAhead = viewAhead->f;
            const PlayerState* p = game->playerState();
            if (joinOwn && p) {
                live.command("team f");
                joinOwn = false;
            }
            Vec3 delta;
            if (p) {
                for (int i = 0; i < 3; i++) delta[i] = shortToAngle(i16(p->delta_angles[i]));
                int sp = p->persistant[PERS_SPAWN_COUNT];
                const int watched = p->pm_flags & PMF_FOLLOW ? p->clientNum : -1;   // everybody counts their own lives
                const int w = settleWeapon(*p, weapon, sp != lastSpawn || watched != lastWatched);
                lastSpawn = sp;
                lastWatched = watched;
                if (w != weapon) {
                    weapon = w;
                    cmdWeapon = w;
                    if (w > 0 && w < WP_COUNT) weaponChanged();
                }
                watchTrigger(*p);
                if (const int w = std::exchange(game->wantWeapon, 0)) selectWeapon(w);
                if (I("cg_switchOnEmpty") && weapon == p->weapon && weapon > WP_GAUNTLET && weapon < WP_COUNT
                    && p->ammo[weapon] == 0 && p->weaponTime <= 0) {
                    for (int w : {WP_ROCKET, WP_LIGHTNING, WP_RAILGUN, WP_PLASMA, WP_HMG, WP_SHOTGUN, WP_CHAINGUN,
                        WP_NAILGUN, WP_GRENADE, WP_MACHINEGUN, WP_GAUNTLET})
                        if ((p->stats[STAT_WEAPONS] & (1 << w)) && p->ammo[w] != 0) { selectWeapon(w); break; }
                }
            }
            // the original's rule (cgame 0x1004d88a): the height of the zoomed view against 75 degrees, or against the normal view
            float zs = 1;
            if (zoomed && zoomSens->f >= 0) {
                auto tall = [](float fov, float shape) { return 2 * rad2deg(std::atan(shape * std::tan(deg2rad(std::clamp(fov, 1.0f, 170.0f)) / 2))); };
                const float now = tall(game->zoom, 0.75f);
                zs = zoomSens->f == 0 ? now / 75
                    : zoomSens->f * now / tall(baseFov(), float(r.height()) / float(std::max(r.width(), 1)));
            }
            game->weaponSelect = weapon;
            const auto tune = game->tune();
            cmdFov = int(F("cg_fov"));
            if (game->showScores || (overlay == MenuOv && (pages.page == ::Menu::Match || pages.page == ::Menu::People))
                || (p && p->pm_type == PM_INTERMISSION))
                if (static i64 asked = 0; now - asked > 2000000000LL) { asked = now; live.command("score"); }
            if (now - statsAt > 50000000LL) {
                statsAt = now;
                cachedStats = live.stats();
            }
            const auto& st = cachedStats;
            auto& n = game->net;
            n.ping = st.ping;
            n.loss = st.loss;
            n.jitter = st.jitter;
            n.interp = st.delay;
            n.lead = st.rewind;
            // read the mouse last: this is the freshest aim possible, in a single lock with view settings
            const i64 sampleAt = nowNs();
            double t = live.serverTime(sampleAt);
            const int curCmdSeq = live.commandSeq(), curDoneCmd = game->doneCommand();
            if (curCmdSeq != lastCmdSeq || curDoneCmd != lastDoneCmd) {
                lastCmdSeq = curCmdSeq;
                lastDoneCmd = curDoneCmd;
                live.commandsAfter(curDoneCmd - 100, game->input.cmds, &game->input.subMs);
            } else {
                game->input.subMs = live.subCommandMs(sampleAt);
            }
            game->input.predict = true;
            game->input.rawAngles = input.updateView(delta.x, {sens->f * tune.sens, zs, mYaw->f, mPitch->f, mAccel->f, mPower->f,
                mOffset->f, mCap->f, mCpi->f});
            {
                InputSample s = sample(0, &game->input.rawAngles);
                auto& c = game->input.live;
                c.forwardmove = s.forward;
                c.rightmove = s.right;
                c.upmove = s.up;
                c.buttons = s.buttons;
                c.weapon = s.weapon;
            }
            game->hidden = overlay == MenuOv && pages.window().w > 0;
            game->render(t, ms);
            if (game->hidden) preview(ms, t);
        } else if (mode == Demo) {
            sceneOver();
            game->input.predict = false;
            // the original's settings for the same
            if (static u32 seen = 0; con.find("cl_freezeDemo")->edits != seen) { seen = con.find("cl_freezeDemo")->edits; demoPaused = I("cl_freezeDemo"); }
            if (static u32 seen = 0; con.find("timescale")->edits != seen) { seen = con.find("timescale")->edits; demoSpeed = std::clamp(double(F("timescale")), 0.05, 16.0); }
            if (!demoPaused) demoTime += ms * demoSpeed;
            while (game->newestTime() < demoTime + 60 && demo.next(*this)) {}
            if (demoTime >= demo.last) {
                leave("Demo finished.");
                drawIdle(ms);
                return;
            }
            game->hidden = overlay == MenuOv && pages.window().w > 0;
            game->render(demoTime, ms);
            if (game->hidden) preview(ms, demoTime);
            if (overlay == None) demoBar(ms);
        } else {
            if (fetch.then && !fetchStep()) {
                fetch.then = nullptr;
                tell("Could not download the map " + fetch.map + ".");
            }
            drawIdle(ms);
            return;
        }
        overlayUi(ms);
        r.endFrame();
        shot();
        (void)now;
    }

    float baseFov() {   // the unzoomed view with the weapon in hand
        const auto t = game->tune();
        return t.fov > 0 ? t.fov : F("cg_fov");
    }

    // The chosen server is asked every few seconds; the moment a slot is free we join it.
    void waitForSlot() {
        if (sh.waiting.empty() || (mode == Live && live.state() != LinkState::Off && live.address == sh.waiting))
            return;
        const i64 now = nowNs();
        if (now - waitAsked > 3000000000LL) { waitAsked = now; browser.askPlayers(sh.waiting); }
        int slots = 0;
        for (auto& s : browser.list()) if (s.address == sh.waiting) slots = s.maxPlayers;
        const i64 at = browser.answeredAt(sh.waiting);
        if (!slots || at < waitAsked - 2500000000LL || at == 0) return;
        if (int(browser.players(sh.waiting).size()) >= slots) return;
        if (now - slotTried < 5000000000LL) return;
        slotTried = now;
        const std::string a = sh.waiting;
        callUser();
        connectTo(a);
        sh.waiting = a;   // until we are really on it
    }

    void callUser() {
        if (active || !wnd) return;
        FLASHWINFO f{sizeof f, wnd, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0};
        FlashWindowEx(&f);
        audio.playLocal(audio.load("sound/feedback/prepare"), 1, SND_FEEDBACK);
    }

    void shot() {
        if (autoShot.empty()) return;
        r.captureNext(autoShot);
        autoShot.clear();
    }

    void preview(double ms, double gameTime) {
        ui.begin(0, 1);
        ui.mouse = mouse;
        sh.inGame = mode != Menu;
        sh.isLive = mode == Live;
        const Rect o = pages.window();
        if (gameTime < 0 && mode == Menu)
            if (const Scene* s = pages.stage(float(ms))) {   // the scene of the menu; the rest is for the sound
                game->renderBackdrop(ms, ClientGame::Preview::None, 0.5f, 0.5f);
                r.renderScene(*s);
                sceneUp = true;
                return;
            }
        if (!game->hasMap() && gameTime < 0)   // the live preview of the settings needs a room
            for (std::string m : {con.find("ui_backdrop")->value, std::string("thunderstruck"), std::string("campgrounds")})
                if (!m.empty() && fs.exists("maps/" + m + ".bsp")) { game->loadBackdrop(m); break; }
        game->renderBackdrop(ms, overlay == MenuOv ? pages.preview() : ClientGame::Preview::None,
            (o.x + o.w / 2) / ui.W, (o.y + o.h * 0.52f) / ui.H, gameTime);
    }

    bool sceneUp = false;
    void sceneOver() { if (std::exchange(sceneUp, false)) r.endScenes(); }   // the match gets the card for itself

    int idle = 0;

    void drawIdle(double ms) {
        idle++;   // the window is already up by now
        // sign in early so the name and joining are ready; problems are reported when joining
        if (idle == 3) { std::string why; steam.init(why); if (I("cl_checkUpdates")) updater.check(); }
        preview(ms, -1);
        overlayUi(ms);
        r.endFrame();
        shot();
    }

    int faceOf(u64 id, bool large) {
        if (!SteamPeople::valid(id)) return -1;
        auto i = faces[large].find(id);
        if (i != faces[large].end()) return i->second;
        people.want(id, large);
        return -1;
    }

    void takeFaces() {   // one a frame, so a full server never costs a frame
        names.self = steam.steamId();
        if (!people.running()) { if (steam.ready()) people.start(steam); return; }
        SteamPeople::Picture p;
        if (people.take(p)) faces[p.large][p.id] = r.addPicture(p.w, p.h, p.rgba.data());
    }

    // ---- interface ----
    void tell(std::string s, bool bad = true) {
        if (!bad) {
            if (!s.empty()) ui.toast(std::move(s), theme::good);
            return;
        }
        pages.notice = std::move(s);
        pages.noticeBad = bad;
    }

    void linkShell() {
        sh.con = &con;
        ui.noise = [this](Ui::Noise n) { menuNoise(n); };
        sh.game = game.get();
        sh.live = &live;
        sh.browser = &browser;
        sh.steam = &steam;
        sh.people = &people;
        sh.names = game->names = &names;
        names.show = con.find("cg_aliases");
        sh.picture = [&](u64 id, bool large) { return faceOf(id, large); };
        game->pictureOf = sh.picture;
        sh.update = [&](std::string& label, bool pressed) {   // the button on top: get it, then start it
            switch (updater.state()) {
            case Updater::Available: label = "Update to " + updater.version(); if (pressed) updater.load(); return true;
            case Updater::Loading: label = strf("Downloading %d%%", updater.percent()); return false;
            case Updater::Ready:
                label = "Restart to Update";
                if (pressed) { startNext = updater.program(); quit = true; }
                return true;
            case Updater::Failed:
                label = "Update Failed, Retry";
                if (pressed) updater.load();
                return true;
            default: label.clear(); return false;
            }
        };
        sh.steamPage = [&](u64 id, bool add) {
            ShellExecuteA(wnd, "open", ((add ? "steam://friends/add/" : "steam://url/SteamIDPage/") + std::to_string(id)).c_str(), nullptr,
                nullptr, SW_SHOWNORMAL);
        };
        sh.fs = &fs;
        sh.ql = ql;
        sh.home = home;
        sh.exeDir = exeDir;
        sh.connect = [&](auto& s) { pending = [this, s] { if (sh.waiting == s) sh.waiting.clear(); connectTo(s); }; };
        sh.waitFor = [&](auto& s) {
            sh.waiting = s;
            waitAsked = 0;
            if (!s.empty()) ui.toast("You join as soon as a slot is free.");
        };
        sh.playDemo = [&](auto& s) { pending = [this, s] { playDemo(s); }; };
        sh.exec = [&](auto& s) { con.exec(s); };
        sh.leave = [&] { pending = [this] { leave(""); }; };
        sh.quit = [&] { quit = true; };
        sh.resume = [&] { overlay = None; };
        sh.apply = [&] { applyRender(); };
        sh.rebind = [&] { input.rebind(); };
        sh.pickFile = [&] {
            wchar_t f[1024] = {};
            std::wstring dir;
            std::error_code ec;
            for (auto& e : stdfs::directory_iterator(ql, ec))
                if (e.is_directory(ec) && stdfs::exists(e.path() / "baseq3" / "repconfig.cfg", ec))
                    dir = (e.path() / "baseq3").wstring();
            OPENFILENAMEW o{};
            o.lStructSize = sizeof o;
            o.hwndOwner = wnd;
            o.lpstrFilter = L"Quake Live config\0*.cfg\0All files\0*.*\0";
            o.lpstrFile = f;
            o.nMaxFile = 1024;
            o.lpstrInitialDir = dir.empty() ? nullptr : dir.c_str();
            o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
            return GetOpenFileNameW(&o) ? stdfs::path(f).string() : std::string();
        };
        sh.pickSound = [&] {
            wchar_t f[1024] = {};
            OPENFILENAMEW o{};
            o.lStructSize = sizeof o;
            o.hwndOwner = wnd;
            o.lpstrFilter = L"Sounds\0*.wav;*.ogg;*.mp3;*.flac;*.m4a;*.wma\0All files\0*.*\0";
            o.lpstrFile = f;
            o.nMaxFile = 1024;
            o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
            return GetOpenFileNameW(&o) ? stdfs::path(f).string() : std::string();
        };
        sh.pickPicture = [&](bool crosshair) {
            wchar_t f[1024] = {};
            OPENFILENAMEW o{};
            o.lStructSize = sizeof o;
            o.hwndOwner = wnd;
            o.lpstrFilter = crosshair ? L"Pictures\0*.png;*.tga;*.jpg;*.jpeg;*.bmp;*.gif;*.webp\0All files\0*.*\0" : L"Panoramas\0*.jpg;*.jpeg;*.png;*.hdr\0All files\0*.*\0";
            o.lpstrFile = f;
            o.nMaxFile = 1024;
            o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
            return GetOpenFileNameW(&o) ? stdfs::path(f).string() : std::string();
        };
        sh.openFolder = [&](auto& d) {
            std::error_code ec;
            stdfs::create_directories(d, ec);
            ShellExecuteA(wnd, "open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        };
        sh.identity = [&] { infoAt = 0; };
        sh.watch = [&](auto& f, int at) {
            const std::string ff = f;
            pending = [this, ff, at] {
                playDemo(ff);
                if (mode == Demo) seekDemo(at - 2500);
            };
        };
        sh.delays = [&] {
            DelayInfo d;
            const auto st = live.stats();
            d.match = mode == Live && live.state() == LinkState::Active;
            d.mouseRate = input.reportRate();
            d.hz = hz;
            static i64 at = 0;
            static int path = -1;
            if (nowNs() - at > 1000000000LL) { at = nowNs(); path = r.presentPath(); }
            d.path = path;
            d.vsync = r.set.vsync;
            for (int i = 0; i < frameMsN; i++) d.frame += frameMs[i] / float(frameMsN);
            d.gpu = float(r.stats.gpuMs);
            d.draw = float(std::clamp(r.stats.delayMs, 0.0, 100.0));
            d.sound = float(audio.latencyMs());
            d.block = float(audio.blockMs());
            d.ping = float(st.ping);
            d.key = st.keyMs;
            d.view = st.delay;
            d.rewind = st.rewind;
            return d;
        };
        game->appCommand = [&](const Console::Args& a) {   // what a server asks for when cg_autoAction says so
            if (a[0] == "screenshot") con.exec("screenshot");
            if (a[0] == "record") live.keepDemo();
            if (a[0] == "follow" && mode == Live) live.command("follow " + a[1]);
        };
        sh.practice = [&](auto& m, int b, int k, bool l) {
            const std::string mm = m;
            pending = [this, mm, b, k, l] { startPractice(mm, b, k, l); };
        };
        sh.openUrl = [&](auto& u) {
            if (u.starts_with("https://")) ShellExecuteA(wnd, "open", u.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        };
        sh.copy = [&](auto& t) {
            if (!OpenClipboard(wnd)) return;
            EmptyClipboard();
            if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, t.size() + 1)) {
                memcpy(GlobalLock(h), t.c_str(), t.size() + 1);
                GlobalUnlock(h);
                SetClipboardData(CF_TEXT, h);
            }
            CloseClipboard();
        };
    }

    void menuNoise(Ui::Noise n) {
        if (!I("ui_sounds")) return;
        static const struct { const char* name; float volume; } kinds[] = {{"ui_tick", 0.07f}, {"ui_press", 0.20f}, {"ui_go", 0.30f}, {"ui_back", 0.18f}};
        static int ids[4] = {-1, -1, -1, -1};
        if (ids[n] < 0) {
            Pcm p;
            if (!makeTone(kinds[n].name, p)) return;
            ids[n] = audio.loadExtra(kinds[n].name, p);
        }
        audio.playLocal(ids[n], kinds[n].volume, SND_OTHER);
    }

    void overlayUi(double ms) {
        takeFaces();
        ui.begin(float(ms), 1);
        ui.mouse = mouse;
        ui.active = active || noGrab;
        ui.pressed = click && nowNs() > ignoreClick;
        ui.down = mouseDown;
        ui.doubleClick = dbl;
        ui.wheel = float(wheel);
        ui.key = uiKey;
        sh.inGame = mode != Menu;
        sh.isLive = mode == Live;
        if (overlay == MenuOv) {
            pages.draw();
            ui.drawToasts();
            ui.drawTooltip();
        }
        if (overlay == ChatOv) {
            game->chatBack = std::clamp(game->chatBack + wheel, 0, 190);
            const Vec2 to = game->hudShift(HUD_CHAT);   // stays with the messages
            const float w = 860, h = 50, y = std::clamp(ui.H - 136 + to.y / ui.s, 0.0f, ui.H - h);
            ui.ox = std::clamp(to.x, 0.0f, (ui.W - w) * ui.s);
            ui.slab({0, y, w + 26, h}, {13, 12, 14, 236});
            // who will read it, before you send it
            const bool all = chatCmd == "say", team = chatCmd == "say_team";
            const std::string who = all ? "Everyone" : team ? "Team" : "To " + stripColors(whisperTo);
            const float l = ui.width(Font::Strong, 21, who) + 48;
            ui.slab({0, y, l + 8, h}, all ? theme::hi : team ? theme::good : theme::red);
            ui.text(Font::Strong, 21, 16, y + 12, who, all || team ? theme::ink : theme::hi);
            ui.clip({l + 14, y, w - l - 24, h});
            const float tw = ui.width(Font::Body, 22, typed), off = std::max(tw - (w - l - 50), 0.0f);
            ui.text(Font::Body, 22, l + 16 - off, y + 11, typed, theme::hi);
            if ((nowNs() / 530000000) % 2 == 0) ui.box({l + 18 + tw - off, y + 12, 2, 26}, theme::hi);
            ui.unclip();
            ui.ox = 0;
        }
        if (overlay == ConsoleOv) console();
        if (overlay != None) {
            const int want = ui.editing && ui.cursorHand ? 2 : ui.cursorHand ? 1 : 0;
            if (want != lastCursor) {
                lastCursor = want;
                SetCursor(cursorFor(want));
            }
        } else {
            lastCursor = -1;
        }
        hand = ui.cursorHand;
        ui.end();
        click = dbl = false;
        wheel = 0;
        uiKey.clear();
        // actions that replace the session run after drawing
        if (pending) {
            auto f = std::move(pending);
            pending = nullptr;
            f();
        }
    }

    void console() {
        const float h = std::round(ui.H * 0.6f), bar = 56;
        ui.box({0, 0, ui.W, h}, {13, 12, 14, 240});
        conScroll = std::max(0, conScroll + wheel * 3);
        std::vector<std::string> l;
        { std::lock_guard k(g_logM); l.assign(g_log.begin(), g_log.end()); }
        conScroll = std::min(conScroll, std::max(int(l.size()) - 5, 0));
        ui.clip({0, 0, ui.W, h - bar});
        float y = h - bar - 36;
        for (int i = int(l.size()) - 1 - conScroll; i >= 0 && y > -26; i--) {
            const bool in = l[size_t(i)].starts_with("] ");   // what you typed stands out from what came back
            ui.text(Font::Mono, 18, 24, y, l[size_t(i)], in ? theme::hi : theme::dim);
            y -= 25;
        }
        ui.unclip();
        ui.box({0, h - bar, ui.W, bar}, theme::panel);
        ui.box({0, h - 4, ui.W, 4}, theme::red);
        const float w = ui.text(Font::Mono, 20, 24, h - bar + 16, typed, theme::hi);
        if ((nowNs() / 530000000) % 2 == 0) ui.box({26 + w, h - bar + 14, 2, 28}, theme::hi);
        // what it could become; Tab takes the first
        if (typed.size() < 2 || typed.find(' ') != typed.npos) return;
        const auto may = con.complete(typed);
        float sy = h;
        for (size_t i = 0; i < std::min(may.size(), size_t(8)); i++) {
            const Cvar* c = con.find(may[i]);
            ui.box({0, sy, 900, 34}, i ? Color{13, 12, 14, 236} : theme::deepRed);
            ui.textFit(Font::Mono, 18, 24, sy + 6, 380, may[i], theme::hi);
            ui.textFit(Font::Body, 19, 420, sy + 5, 460, c ? c->value.empty() ? "empty" : c->value : con.helpFor(may[i]), theme::dim);
            sy += 34;
        }
    }

    // The whole demo as a line: frags stand above it, deaths below. Click to go anywhere. It hides while the mouse
    // rests.
    void demoBar(double ms) {
        ui.begin(float(ms), 1);
        ui.mouse = mouse;
        ui.active = active || noGrab;
        const bool busy = demoPaused || demoSpeed != 1 || mouseDown || nowNs() - mouseMovedAt < 2500000000LL;
        const float k = ui.anim(7700, busy ? 1.0f : 0.0f, 80);
        if (k < 0.02f) return;
        const double len = std::max(demo.last - demo.first, 1);
        const float bh = 84, x = 190, w = ui.W - 190 - 520, y = ui.H - bh * k, cy = y + bh / 2;
        ui.box({0, y, ui.W, bh}, {13, 12, 14, 236});
        auto tm = [](double s) { return strf("%d:%02d", int(s) / 60, int(s) % 60); };
        ui.pressed = click;
        // pause, and where you are
        const Rect play{0, y, 76, bh};
        const bool warm = ui.hot(play);
        if (warm) ui.slab({0, y, 76 + 20, bh}, theme::red);
        ui.icon(demoPaused ? "\uE768" : "\uE769", 24, 38, cy, theme::hi);
        if (warm && click) { demoPaused = !demoPaused; click = false; }
        ui.wordIn(Font::Title, 24, 172, cy, tm((demoTime - demo.first) / 1000), theme::hi, 2);
        auto X = [&](double t) { return x + w * float(std::clamp((t - demo.first) / len, 0.0, 1.0)); };
        ui.box({x, cy - 3, w, 6}, theme::hair);
        ui.box({x, cy - 3, X(demoTime) - x, 6}, theme::hi);
        {   // your frags above the line, your deaths below
            std::lock_guard l(marksM);
            for (auto& m : marks) ui.lean({X(m.time) - 2.5f, m.frag ? cy - 27 : cy + 10, 5, 17}, m.frag ? theme::red : theme::mute, -17 * theme::kSlope);
        }
        ui.lean({X(demoTime) - 6, cy - 16, 12, 32}, theme::hi, -32 * theme::kSlope);
        ui.wordIn(Font::Title, 24, x + w + 18, cy, tm(len / 1000), theme::dim);
        if (const int s = ui.stepper(ui.W - 270, cy, 150, strf("%.3gx", demoSpeed)); s) {
            demoSpeed = std::clamp(demoSpeed * (s > 0 ? 2 : 0.5), 0.125, 8.0);
            click = false;
        }
        if (const int v = ui.words(ui.W - 40, cy, {"You", "Opponent"}, eyes.who() >= 0, false, 2); v >= 0 && (v == 1) != (eyes.who() >= 0)) {
            click = false;
            switchEyes();
            return;
        }
        const Rect line{x - 8, y, w + 16, bh};
        if (ui.hot(line)) {
            const double at = demo.first + len * double(std::clamp((ui.at().x - x) / w, 0.0f, 1.0f));
            const std::string l = tm((at - demo.first) / 1000);
            const float lw = ui.width(Font::Title, 20, l) + 24;
            ui.box({ui.at().x - lw / 2, y - 38, lw, 34}, theme::hi);
            ui.wordIn(Font::Title, 20, ui.at().x, y - 21, l, theme::ink, 1);
            if (click) seekDemo(at);
        }
        click = false;
    }

    void drawConnecting(double ms) {
        ServerInfo s;
        for (auto& i : browser.list()) if (i.address == live.address) s = i;
        const std::string map = game->hasMap() && !live.message().empty() && live.state() == LinkState::Active ? game->mapName : lower(s.map);
        ui.begin(float(ms), 1);
        ui.mouse = mouse;
        r.beginFrame();
        r.renderScene(pages.travel(map, float(ms)));
        sceneUp = true;
        // the arena, and at the bottom where you are going and how far it is
        const float x = std::round(std::clamp(ui.W * 0.05f, 52.0f, 120.0f)), w = ui.W - x * 2, in = theme::ease((pages.onTheWay() - 480) / 300);
        const std::string name = s.name.empty() ? live.address : stripColors(s.name), arena = s.map.empty() ? map : s.map;
        ui.fade = in;
        ui.ox = std::round((1 - in) * -60 * ui.s);
        if (!arena.empty()) {
            float size = 150;
            while (size > 56 && ui.width(Font::Display, size, arena) > w) size -= 6;
            ui.word(Font::Display, size, x - 6, ui.H - 178, arena, theme::hi);
        }
        const std::string what = !fetch.text.empty() ? fetch.text : live.message().empty() || live.message().find(live.address) != std::string::npos
            ? "Connecting" : live.message();
        const float nw = std::min(ui.width(Font::Strong, 28, name), w * 0.5f);
        ui.textFit(Font::Strong, 28, x, ui.H - 148, w * 0.5f, name, theme::hi);
        ui.textFit(Font::Body, 24, x + nw + 30, ui.H - 145, w - nw - 200, what, theme::dim);
        ui.fade = 1;
        ui.ox = 0;
        ui.active = active || noGrab;
        float kx = x;
        ui.pressed = false;
        ui.prompt(kx, ui.H - 58, "Esc", "Cancel");
        // how much of a download is here; otherwise something that moves as long as the program is alive
        const float ly = ui.H - 6;
        if (fetch.share > 0) ui.box({0, ly, ui.W * float(fetch.share), 6}, theme::red);
        else {
            const float k = float(double(nowNs() % 1300000000LL) / 1.3e9), a0 = std::max(k * 1.35f - 0.35f, 0.0f), a1 = std::min(k * 1.35f, 1.0f);
            ui.box({ui.W * a0, ly, ui.W * (a1 - a0), 6}, theme::red);
        }
        overlayUi(ms);
        r.endFrame();
    }
};

static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    App* a = g_app;
    if (!a) return DefWindowProcW(h, m, w, l);
    // automated runs ignore whoever is using the computer
    if (a->noGrab && m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) return 0;
    switch (m) {
    case WM_CLOSE: a->quit = true; return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SYSCOMMAND:
        if ((w & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_SIZE:
        if (w != SIZE_MINIMIZED && a->game) a->r.resize(LOWORD(l), HIWORD(l));
        if (a->keep && a->game && (w == SIZE_MAXIMIZED || w == SIZE_RESTORED)) a->windowMoved();
        return 0;
    case WM_ACTIVATE:
        a->focus(LOWORD(w) != WA_INACTIVE);
        return 0;
    case WM_ENDSESSION:
        if (w) { a->save(); a->names.stop(); }
        return 0;
    case WM_MOUSEMOVE: a->mouse = {float(GET_X_LPARAM(l)), float(GET_Y_LPARAM(l))}; a->mouseMovedAt = nowNs(); return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        a->mouse = {float(GET_X_LPARAM(l)), float(GET_Y_LPARAM(l))};
        a->click = a->mouseDown = true;
        a->dbl = m == WM_LBUTTONDBLCLK;
        if (a->overlay == App::MenuOv) SetCapture(h);
        return 0;
    case WM_LBUTTONUP: a->mouseDown = false; ReleaseCapture(); return 0;
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) { SetCursor(a->cursorFor(a->hand)); return TRUE; }
        break;
    case WM_DROPFILES: {
        wchar_t f[1024];
        if (DragQueryFileW(HDROP(w), 0, f, 1024)) {
            std::string p = stdfs::path(f).string();
            if (lower(p).ends_with(".dm_91"))
                a->playDemo(p);
            else {
                a->overlay = App::MenuOv;
                a->pages.offerConfig(p);
            }
        }
        DragFinish(HDROP(w));
        return 0;
    }
    case WM_CHAR: a->onChar(wchar_t(w)); return 0;
    case WM_DEADCHAR:   // ^ on a German keyboard opens the console; it must not turn the next letter into an accent
        if (!a->typing.letter(0, a->field() != nullptr, nowNs())) {
            wchar_t b[8];
            BYTE ks[256] = {};
            ToUnicode(VK_SPACE, 0x39, ks, b, 8, 0);
        }
        return 0;
    case WM_SYSKEYDOWN:
        if (w == VK_RETURN && !(l & (1 << 30))) { a->setFullscreen(!a->full); return 0; }
        break;
    case WM_SYSCHAR: return 0;
    case WM_DISPLAYCHANGE:
        if (a->full) {
            MONITORINFO mi{};
            mi.cbSize = sizeof mi;
            GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
            const RECT& o = mi.rcMonitor;
            SetWindowPos(h, nullptr, o.left, o.top, o.right - o.left, o.bottom - o.top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        a->readRefresh();
        break;
    case WM_EXITSIZEMOVE: a->readRefresh(); if (a->keep) a->windowMoved(); break;
    case WM_KEYDOWN:
        a->typing.keyDown(int(w), l & (1 << 30));
        if ((l & (1 << 30)) && a->overlay == App::MenuOv && !a->ui.editing)   // a held arrow keeps going
            for (auto& [vk, n] : {std::pair<int, const char*>{VK_LEFT, "LEFTARROW"}, {VK_RIGHT, "RIGHTARROW"}, {VK_UP, "UPARROW"},
                {VK_DOWN, "DOWNARROW"}})
                if (int(w) == vk) a->uiKey = n;
        if (w == VK_F11 && !(l & (1 << 30)) && a->con.binding("F11").empty()) { a->setFullscreen(!a->full); return 0; }
        if (a->overlay == App::ConsoleOv && !a->history.empty()) {
            if (w == VK_UP && a->histPos > 0)
                a->typed = a->history[--a->histPos];
            else if (w == VK_DOWN)
                a->typed = ++a->histPos < a->history.size() ? a->history[a->histPos]
                    : (a->histPos = a->history.size(), "");
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) == FILE_TYPE_UNKNOWN && AttachConsole(ATTACH_PARENT_PROCESS)) {
        freopen("CONOUT$", "w", stdout);
    }
    static App a;
    g_app = &a;
    g_logSink = [](const char* s) {
        std::lock_guard l(g_logM);
        g_log.push_back(s);
        if (g_log.size() > 2000) g_log.pop_front();
    };
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    a.exeDir = stdfs::path(p).parent_path().string();
    int argc;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::string> args;
    for (int i = 1; i < argc; i++) {
        char b[1024];
        WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, b, 1024, nullptr, nullptr);
        args.push_back(b);
    }
    bool bench = false;
    for (size_t i = 0; i + 1 < args.size(); i++) {
        if (args[i] == "--home") a.home = args[i + 1];
        if (args[i] == "--bench") bench = true;
    }
    a.keep = !bench || !a.home.empty();   // measuring never touches your own settings
    if (a.home.empty()) a.home = findHome(a.exeDir);
    auto die = [&](const wchar_t* m) { MessageBoxW(nullptr, m, L"qlnext", MB_ICONERROR); return 1; };
    a.ql = findQuakeLive();
    if (a.ql.empty())
        return
            die(
            L"Quake Live was not found.\n\nInstall it through Steam first.");
    a.registerCvars();
    a.registerCommands();
    huffmanInit();
    a.fs.mountGame(a.ql);
    a.lib.loadScripts(a.fs);
    WNDCLASSW wc{};
    wc.style = CS_OWNDC | CS_DBLCLKS;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"qlnext";
    RegisterClassW(&wc);
    {
        std::error_code ec;
        a.store.path = a.home + "/qlnext.cfg";
        const bool moved = !stdfs::exists(a.store.path, ec) && takeOver(a.exeDir, a.home);
        ConfigFile was;
        if (a.store.load(a.con, was)) {
            const int version = was.version;
            const float shape = float(GetSystemMetrics(SM_CYSCREEN)) / float(std::max(GetSystemMetrics(SM_CXSCREEN), 1));
            upgradeConfig(was, shape);
            for (auto& [k, v] : was.data.vars) if (const Cvar* c = a.con.find(k); c && c->known) a.con.set(k, v);
            a.con.setBinds(was.data.binds);
            a.con.own = was.data.own;
            // settings that did nothing until then: take yours from Quake Live, once
            static const std::pair<int, std::set<std::string>> fresh[] = {
                {6, {"cg_bob", "cg_kickscale"}},
                {8, {"cg_announcer", "s_announcervolume", "cg_announcerleadsvo", "cg_announcertiesvo", "cg_announcerrewardsvo",
                    "cg_announcerlaststandingvo", "cg_buzzersound", "cg_drawrewards", "cg_drawpregamemessages",
                    "cg_lowammowarningsound", "cg_lowammowarningpercentile", "cg_chatbeep", "cg_teamchatbeep", "cg_killbeep",
                    "cg_killvolume", "cg_muzzleflash", "cg_leveltimerdirection"}},
                {11, {"cl_mouseaccelpower", "cl_mouseacceloffset", "cl_mousesenscap", "m_cpi", "cg_marks", "cg_impactmarktime", "cg_shadows",
                    "cg_drawsprites", "cg_teammatepois", "cg_autoswitch", "cg_switchtoempty", "cg_crosshairhealth", "cg_crosshairpulse",
                    "cg_crosshairx", "cg_crosshairy", "cg_drawammowarning", "cg_followkiller", "cg_specnames", "cg_teamchatsonly", "cg_racebeep"}}
            };
            for (auto& [since, names] : fresh) if (version < since) a.importQuakeLive(&names);
            if (ConfigFile own; version < 7 && readConfig(a.exeDir + "/own-look.cfg", own)) a.con.own = own.data.vars;
            if (moved) a.tell("Settings, stats and demos are now in " + a.home, false);
        } else
            a.importQuakeLive();
        a.con.set("cfg_version", std::to_string(kConfigVersion));
        a.con.locate = [](const std::string& n) {
            std::error_code e;
            std::vector<stdfs::path> at = {n, stdfs::path(g_app->home) / "configs" / n};
            if (std::string d = g_app->gameConfig(); !d.empty()) at.push_back(stdfs::path(d) / n);
            at.push_back(stdfs::path(g_app->ql) / "baseq3" / n);
            for (auto& p : at)
                for (auto x : {"", ".cfg"}) if (auto q = p.string() + x; stdfs::is_regular_file(q, e)) return q;
            return n;
        };
        if (std::string au = a.home + "/configs/autoexec.cfg"; stdfs::exists(au, ec)) a.con.exec("exec \"" + au + "\"");
        // Left behind by a crash or a power cut. What is in there plays up to that moment, so it stays if every match should.
        std::vector<stdfs::path> parts;
        for (auto& e : stdfs::directory_iterator(a.home + "/demos", ec)) if (e.path().string().ends_with(".dm_91.tmp")) parts.push_back(e.path());
        for (auto& p : parts) {
            std::error_code no;
            stdfs::path whole = p;
            whole.replace_extension();
            if (a.autorec->i && stdfs::file_size(p, no) > 100000 && !stdfs::exists(whole, no)) stdfs::rename(p, whole, no);
            else stdfs::remove(p, no);
        }
    }
    double benchSecs = 0;   // measures in fullscreen like in a match; --window: in a small one that leaves you alone
    bool benchWindow = false;
    std::string run;
    for (size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--bench" && i + 1 < args.size()) {
            benchSecs = atof(args[++i].c_str());
            a.noGrab = a.measuring = true;
        } else if (args[i] == "--window")
            benchWindow = true;
        else if (args[i] == "--passes")
            a.r.stats.passes = true;
        else if (args[i] == "--shot" && i + 1 < args.size())
            run = args[++i];
        else if (args[i] == "--home")
            i++;
        else if (args[i][0] == '+') {
            std::string c = args[i].substr(1);
            while (i + 1 < args.size() && args[i + 1][0] != '+' && !args[i + 1].starts_with("--"))
                c += " \"" + args[++i] + "\"";
            if (c.starts_with("set ")) a.con.exec(c);
        }
    }
    HMONITOR mon = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(mon, &mi);
    DEVMODEW dm{};
    dm.dmSize = sizeof dm;
    EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm);
    a.hz = std::max(int(dm.dmDisplayFrequency), 60);
    int w = mi.rcMonitor.right - mi.rcMonitor.left, h = mi.rcMonitor.bottom - mi.rcMonitor.top;
    DWORD st = WS_POPUP | WS_VISIBLE;
    int x = mi.rcMonitor.left, y = mi.rcMonitor.top;
    if (benchSecs > 0) a.con.set("r_fullscreen", benchWindow ? "0" : "1");
    a.full = a.I("r_fullscreen");
    if (!a.full) {
        st = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
        RECT rc{0, 0, std::max(a.I("r_width"), 640), std::max(a.I("r_height"), 360)};
        AdjustWindowRect(&rc, st, FALSE);
        x = y = CW_USEDEFAULT;
        w = rc.right - rc.left;
        h = rc.bottom - rc.top;
        long wx = 0, wy = 0;
        int most = 0;
        if (sscanf(a.con.find("ui_window")->value.c_str(), "%ld %ld %d", &wx, &wy, &most) == 3) {
            const RECT at{wx, wy, wx + w, wy + h};
            if (MonitorFromRect(&at, MONITOR_DEFAULTTONULL)) { x = int(wx); y = int(wy); }   // unless that screen is gone
            if (most) st |= WS_MAXIMIZE;
        }
    }
    const bool quiet = benchSecs > 0 && benchWindow;
    if (quiet) st &= ~DWORD(WS_VISIBLE);
    a.wnd = CreateWindowExW(quiet ? WS_EX_NOACTIVATE : benchSecs > 0 ? WS_EX_TOPMOST : 0, L"qlnext", L"qlnext", st, x, y, w, h, nullptr,
        nullptr, inst, nullptr);
    if (quiet) ShowWindow(a.wnd, SW_SHOWNOACTIVATE);
    if (!quiet) SetForegroundWindow(a.wnd);   // does nothing unless whoever started us may give it away
    RECT c;
    GetClientRect(a.wnd, &c);
    a.applyRender(true);
    if (!a.r.init(a.wnd, c.right, c.bottom, &a.fs, &a.lib))
        return die(L"Could not start Direct3D 11. Update your graphics driver.");
    if (!a.audio.init(&a.fs)) { logf("no sound device; continuing without sound"); a.audio.init(&a.fs, true); }
    a.game = std::make_unique<ClientGame>(a.r, a.audio, a.con, a.fs, a.lib);
    a.game->fights.path = benchSecs > 0 ? "" : a.home + "/lg_history.csv";
    a.game->fights.load();
    if (benchSecs <= 0 && !a.names.open(a.home + "/names.txt"))   // the first time: whoever you fought already
        for (auto& f : a.game->fights.log()) a.names.seen(f.steam, f.opponent, f.when);
    a.game->soundDir = a.home + "/sounds";
    crosshairFolder = a.home + "/crosshairs";
    a.linkShell();
    DragAcceptFiles(a.wnd, TRUE);
    a.live.sampleInput = [](i64 t) { return g_app->sample(t); };
    a.input.onChange = [] { g_app->live.wake(); };
    a.input.setFocus(GetForegroundWindow() == a.wnd);
    a.input.start(a.wnd, &a.con);
    {
        Lexer lx(a.con.find("ui_recent")->value);
        std::string s;
        while (lx.next(s)) a.recent.push_back(s);
    }
    for (size_t i = 0; i < args.size(); i++)
        if (args[i][0] == '+' && args[i] != "+set") {
            std::string cc = args[i].substr(1);
            while (i + 1 < args.size() && args[i + 1][0] != '+' && !args[i + 1].starts_with("--"))
                cc += " \"" + args[++i] + "\"";
            a.con.exec(cc);
        }
    logf("%s, %d Hz display", a.r.adapterName.c_str(), a.hz);
    a.priority.start();
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    i64 last = nowNs(), next = last, start = last;
    std::vector<double> ft;
    double spent[5] = {}, card = 0, hand = 0;   // game, building the picture, handing it over, waiting, everything else; hand: see delayMs
    std::vector<float> cards;
    double parts[7] = {};   // --passes: what the card spends its time on
    bool shot = false;
    while (!a.quit) {
        const i64 loopAt = nowNs();
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) a.quit = true;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        a.watchFocus();
        const i64 pumped = nowNs();
        a.r.waitForFrame();
        const i64 waited = nowNs();
        int cap = a.maxfps->i == 0 ? a.hz * 2 : a.maxfps->i;
        if ((!a.active && !a.noGrab) || a.mode == App::Menu) cap = cap < 0 ? a.hz : std::min(cap, a.hz);
        // absolute schedule in nanoseconds: 240 really means 240
        if (cap > 0) {
            i64 step = 1000000000LL / std::clamp(cap, 30, 5000);
            next += step;
            i64 n = nowNs();
            if (next < n - step)
                next = n;
            else
                sleepUntilNs(next);
        }
        a.r.frameBegins();
        i64 now = nowNs();
        double ms = std::min(double(now - last) / 1e6, 200.0);
        last = now;
        a.frameMs[a.frameMsPos] = float(ms);
        a.frameMsPos = (a.frameMsPos + 1) % 240;
        if (a.frameMsN < 240) a.frameMsN++;
        a.frame(ms);
        a.autosave();
        if (a.r.lost && !a.quit) {   // the graphics driver was restarted: start again, and back to where you were
            a.save();
            ClipCursor(nullptr);
            if (now - start > 60000000000LL && !a.noGrab) {
                a.startNext = stdfs::path(p).string();
                for (size_t i = 0; i + 1 < args.size(); i++) if (args[i] == "--home") a.startArgs = "--home \"" + args[i + 1] + "\" ";
                if (a.mode == App::Live && !a.game->net.ownServer) a.startArgs += "+connect " + a.live.address;
            } else   // again so soon: it would only go round in circles
                MessageBoxW(nullptr, L"The graphics driver restarted. Start qlnext again.", L"qlnext", MB_ICONWARNING);
            a.quit = true;
        }
        if (now - loopAt > 30000000 && a.I("cl_showHitches"))
            logf(
                "hitch before the frame at %.1f s: windows messages %.1f ms, waiting for the display %.1f ms, " "frame cap %.1f ms", double(now - start) / 1e9, nsToMs(pumped - loopAt), nsToMs(waited - pumped), nsToMs(now - waited));
        if (double took = nsToMs(nowNs() - now); took > 6 && a.mode != App::Menu && a.I("cl_showHitches"))
            logf("hitch %.1f ms at %.1f s: game %.1f, submit %.1f, present %.1f, gpu wait %.1f, loading %s", took,
                double(now - start) / 1e9, a.r.stats.gameMs, a.r.stats.cpuMs - a.r.stats.gameMs, took - a.r.stats.cpuMs,
                a.r.stats.presentMs, a.r.stats.lastLoad.c_str());
        static const double spikeThr = getenv("QLNEXT_LOG_SPIKES") ? atof(getenv("QLNEXT_LOG_SPIKES")) : 0.0;
        static int spikeLogs = 0;
        static i64 lastSpikeAt = 0;
        const double thisFrameMs = nsToMs(nowNs() - loopAt);
        if (spikeThr > 0 && spikeLogs < 30 && nsToMs(now - start) > 2000.0 && thisFrameMs >= spikeThr) {
            const double gap = lastSpikeAt ? nsToMs(now - lastSpikeAt) : 0.0;
            lastSpikeAt = now;
            spikeLogs++;
            logf("SPIKE #%02d +%6.1fms | dt=%.3f | peek=%.3f wait=%.3f game=%.3f vis=%.3f cpu=%.3f flip=%.3f gpu=%.3f",
                spikeLogs, gap, thisFrameMs, nsToMs(pumped - loopAt), nsToMs(waited - pumped),
                a.r.stats.gameMs, a.r.stats.visMs, a.r.stats.cpuMs, a.r.stats.flipMs, a.r.stats.gpuMs);
        }
        if (benchSecs > 0) {
            double t = double(now - start) / 1e9;
            if (t > 3) {
                hand += a.r.stats.delayMs;
                ft.push_back(ms);
                const auto& q = a.r.stats;
                spent[0] += q.gameMs;
                spent[1] += q.cpuMs - q.gameMs;
                spent[2] += q.flipMs;
                spent[3] += q.presentMs;
                spent[4] += ms;
                card += q.gpuMs;
                if (ft.size() % 16 == 0) cards.push_back(float(q.gpuMs));
                for (int i = 0; i < 7; i++) parts[i] += double(q.part[i]);
            }
            if (const size_t at = run.find('#'); at != run.npos) {   // a series, one every second
                static int taken = 0;
                if (t > 6 + taken && taken < 40) { a.autoShot = run; a.autoShot.replace(at, 1, std::to_string(taken++)); }
            } else if (!run.empty() && !shot && t > benchSecs * 0.7) { shot = true; a.autoShot = run; }
            if (t > benchSecs) a.quit = true;
        }
    }
    if (ft.size() > 50) {
        double sum = 0;
        for (double v : ft) sum += v;
        std::sort(ft.begin(), ft.end());
        auto q = [&](double k) { return ft[size_t(double(ft.size() - 1) * k)]; };
        auto low = [&](double part) {   // fps of the slowest part of all frames
            const size_t n = std::max(size_t(double(ft.size()) * part), size_t(1));
            double s = 0;
            for (size_t i = ft.size() - n; i < ft.size(); i++) s += ft[i];
            return 1000.0 * double(n) / s;
        };
        const double n = double(ft.size());
        std::sort(cards.begin(), cards.end());
        logf("bench: %dx%d %s, sound %s", a.r.width(), a.r.height(), benchWindow ? "in a window" : "fullscreen", a.audio.timing().c_str());
        logf("bench: %.0f fps average, 1%% low %.0f, 0.1%% low %.0f; frame time p50 %.4f p99 %.3f p99.9 %.3f max %.2f ms in %zu frames",
            1000.0 * n / sum, low(0.01), low(0.001), q(0.5), q(0.99), q(0.999), ft.back(), ft.size());
        logf("bench: a frame: game %.4f, building %.4f, handing over %.4f, waiting %.4f, rest %.4f ms; the card drew for %.4f ms (p99 %.3f)",
            spent[0] / n, spent[1] / n, spent[2] / n, spent[3] / n, (spent[4] - spent[0] - spent[1] - spent[2] - spent[3]) / n, card / n,
            cards.empty() ? 0.0 : double(cards[size_t(double(cards.size() - 1) * 0.99)]));
        logf("bench: from reading your hand to the finished picture %.3f ms", hand / n);
        if (a.r.stats.passes)
            logf("bench: on the card: depth %.4f, map %.4f, players and effects %.4f, silhouettes %.4f, outlines %.4f, final picture %.4f, interface %.4f ms; %d draws",
                parts[0] / n, parts[1] / n, parts[2] / n, parts[3] / n, parts[4] / n, parts[5] / n, parts[6] / n, a.r.stats.draws);
    }
    ClipCursor(nullptr);
    a.stopMarks();
    a.r.finishCapture();
    a.live.disconnect();
    a.browser.stop();
    a.browser.stopAsking();
    a.practice.stop();
    a.input.stop();
    a.audio.shutdown();
    a.save();
    a.names.stop();   // nothing is cleaned up after this, so what is still on its way to the disk has to arrive now
    a.game->fights.saved();
    g_app = nullptr;
    g_logSink = nullptr;
    if (!a.startNext.empty()) {   // settings are written, so the new version finds them
        STARTUPINFOA si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        std::string line = "\"" + a.startNext + "\" " + a.startArgs;
        if (CreateProcessA(a.startNext.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, a.exeDir.c_str(), &si, &pi)) {
            // This window stays until the new one is up, or Windows brings some other program to the front in between.
            AllowSetForegroundWindow(pi.dwProcessId);
            const i64 till = nowNs() + 8000000000LL;
            auto up = [&] {
                HWND w = nullptr;
                while ((w = FindWindowExW(nullptr, w, L"qlnext", nullptr))) {
                    DWORD id = 0;
                    GetWindowThreadProcessId(w, &id);
                    if (id == pi.dwProcessId) return bool(IsWindowVisible(w));
                }
                return false;
            };
            while (nowNs() < till && WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT && !up()) {
                MSG m;
                while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
                Sleep(5);
            }
            Sleep(100);   // for its SetForegroundWindow
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}
