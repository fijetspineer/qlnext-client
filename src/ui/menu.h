// Every full-screen page. Outside a match they all happen in one place, a hall with a gate, and the camera goes to where the
// page has something to show: your fighter, or the arena behind the gate. During a match the game itself is behind them.
#pragma once
#include "ui/ui.h"
#include "game/cgame.h"
#include "net/people.h"
#include "net/steam.h"
#include "core/settings.h"
#include <map>
#include <set>

// Live numbers for the network page, in milliseconds.
struct DelayInfo {
    int mouseRate = 0, hz = 60, path = -1;
    bool match = false, vsync = false;
    float frame = 0, gpu = 0, draw = 0, sound = 0, block = 0, ping = 0, key = 0, view = 0, rewind = 0;
};
// What the pages may ask the application to do.
struct Shell {
    std::function<void(const std::string&)> connect, playDemo, exec;
    // join this server as soon as a slot is free; empty stops waiting
    std::function<void(const std::string&)> waitFor;
    std::string waiting;
    std::function<void()> leave, quit, resume, apply, rebind;
    std::function<std::string()> pickFile, pickSound;
    std::function<std::string(bool crosshair)> pickPicture;   // or else a panorama
    std::function<void(const std::string&)> openFolder, openUrl, copy;
    std::function<void(const std::string& map, int bots, int skill, bool lgOnly)> practice;
    std::function<void()> identity;   // name, model or colour changed
    std::function<DelayInfo()> delays;
    std::function<void(const std::string& demo, int at)> watch;
    Console* con = nullptr;
    ClientGame* game = nullptr;
    LiveClient* live = nullptr;
    ServerBrowser* browser = nullptr;
    Steam* steam = nullptr;
    SteamPeople* people = nullptr;
    Names* names = nullptr;   // what people were called before, and your aliases for them
    std::function<int(u64 id, bool large)> picture;   // a material, below 0 while there is none
    std::function<void(u64 id, bool addFriend)> steamPage;
    // what the update button says, empty while there is nothing new; true when it can be pressed
    std::function<bool(std::string& label, bool pressed)> update;
    const Vfs* fs = nullptr;
    std::string ql, home, exeDir;   // home: settings, stats, demos
    bool inGame = false, isLive = false;
};

// used and unused are filled in with what this program knows
bool loadConfig(const std::string& path, const Console& con, ConfigFile& out);
std::vector<ConfigFile> findConfigs(const std::string& ql, const std::string& home, const std::string& exeDir,
    const Console& con);
std::string importConfig(ConfigFile c, int parts, Console& con);   // returns a one-line summary

bool isLgServer(const ServerInfo& s);

// A complete look. Colours are 0xRRGGBB, map and players are settings as "name value;name value".
struct Preset {
    const char *name, *about, *why, *map, *players;
    u32 head, body, team, cross, hit;
};
enum PresetPart { PRESET_MAP = 1, PRESET_ENEMY = 2, PRESET_BEAM = 4, PRESET_CROSS = 8, PRESET_ALL = 15 };
extern const std::vector<Preset> kPresets;
std::map<std::string, std::string> presetValues(const Preset& p, int parts, const Console& con);

class Menu {
public:
    enum Page { Play, Match, Stats, Demos, Settings, PageCount, Profile = PageCount, Home, Practice, People, Vote };   // Profile is behind your name
    enum Tab {
        Presets, Player, Mouse, Video, World, Enemies, Weapons, Crosshairs, Hud, Sound, Network, Fun, Keys, Configs, TabCount
    };
    Page page = Home;
    int tab = Mouse;
    std::string notice;
    bool noticeBad = false;
    Menu(Ui& u, Shell& s) : ui(u), sh(s) {}
    void draw();
    void open(Page p);
    void newMaps() { maps_.clear(); }   // some came in from the Workshop
    void unfold(const std::string& var) { colorVar_ = var; }   // opens what a setting has to choose from
    bool escape();   // one step back; false when there was nothing to close
    void offerConfig(const std::string& path);   // from the file picker, or dropped on the window
    bool wantsKey() const { return !capture_.empty(); }
    void giveKey(const std::string& k);
    ClientGame::Preview preview() const;
    Rect window() const;   // where the live picture shows through, in units
    const Scene* stage(float ms);   // what stands behind the page; null when the game or a live preview does
    const Scene& travel(const std::string& map, float ms);   // while a server is being joined: through the gate
    float onTheWay() const { return travel_; }   // for so many ms
private:
    struct Setting {
        enum T { Toggle, Slider, Choice, Colour, Style, Model, Shape, Picture, Header, Button, Tone, Turn, Convert, Key } type;   // Turn, Convert: only words about the mouse
        std::string label, help, var;
        std::vector<std::pair<std::string, std::string>> opt;
        float lo = 0, hi = 1, step = 1;
        const char* fmt = "%.0f";
        std::string need;   // "a&!b&c=3/5&d>4": only shown while every part holds
        bool clearable = false;
        std::vector<std::string> also;   // settings that follow this one
        int art = 0;   // Picture: 0 skies, 1 materials of the map, 2 of players
    };
    struct Ask { std::string title, text, yes; std::function<void()> go; std::string* field = nullptr; };

    // Where things are. The name of the page stands at the top left with its parts below it, the page itself below that, and
    // the keys that count here at the bottom left. What was picked is explained on the right.
    static constexpr float kHead = 206, kFoot = 118, kStrip = 190;   // room for the head and for the keys; the head on ink ends here
    float edge() const { return std::round(std::clamp(ui.W * 0.05f, 52.0f, 120.0f)); }
    Rect body(float w) const { return {edge(), kHead, w, ui.H - kHead - kFoot}; }
    Rect aside() const;   // the column on the right
    int head(const std::string& name, const std::vector<std::string>& parts, int sel);   // returns the part that was clicked, or -1
    struct Key { const char *key, *label; bool can = true; };
    void keys(std::initializer_list<Key> l);   // what can be done here; a click counts as the key
    void wing(float x);   // darker from there to the right, for writing on the picture
    void pool(float x, float y);   // and in the lower right corner, for what stands on the floor there
    bool primary(Rect q, const std::string& label, const std::string& key, bool enabled = true);   // the one thing to do on this page
    float nameOf(Rect q, const std::string& name, float size = 40);   // of a server or a player, in up to two lines; returns the new y
    void logo(float x, float base, float size);
    void you();   // your picture and name, top right
    void frontPage();
    struct Step { std::string name, note; std::function<void()> go; std::string picture; int shot = 0; bool gap = false; };
    std::vector<Step> steps();
    const ServerInfo* bestServer();
    std::string model() const { return var("model").empty() ? "sarge" : var("model"); }
    static std::vector<std::string> groups();
    void readServers();
    void playPage();
    void serverDetails(Rect q, const ServerInfo* s);
    void practicePage();
    void peoplePage();
    void votePage();
    void statsPage();
    void demosPage();
    void settingsPage();
    void hudEditor();   // the whole screen, to drag the parts of the HUD around
    void startPlacing() { placing_ = true; held_ = -1; dragging_ = false; undoPlaces_.clear(); }
    struct Person { u64 id = 0; std::string name, model; int client = -1; std::string server; };   // name: the real one
    void profilePage();
    void profilePane(Rect q, const Person& who);
    void face(Rect q, u64 id, const std::string& model, bool large);
    std::vector<std::pair<int, const char*>> settingsTabs() const;
    void openSettings(int i);
    float panelW() const;   // the settings stand on ink as wide as this; what is right of it belongs to the live picture
    Rect rowsArea() const;
    void helpText(Rect q);
    std::string usual(const Setting& s) const;   // its default, in words
    void rows(Rect q, const std::vector<const Setting*>& l, int scrollId);
    float settingRow(Rect q, const Setting& s);
    float rowHeight(const Setting& s) const;
    void adjust(const Setting& s, int dir);
    const std::vector<std::string>& playerModels();   // every one the game has installed
    void forceModel(const std::string& var, const std::string& model);
    bool shown(const Setting& s) const;
    bool changed(const Setting& s) const;
    const std::vector<Setting>& tabSettings(int t);
    const std::vector<Setting>& easySettings(int t);
    bool advanced() const { return var("ui_advanced") == "1"; }
    std::string styleNow(const Setting& s) const;   // the ready-made style in use, empty when it was changed
    void pickStyle(const Setting& s, int index);
    void put(const Setting& s, const std::string& v) { for (auto& n : s.also) sh.con->set(n, n.ends_with("ArmsColor") || n.ends_with("HandsColor") || n.ends_with("FeetColor") ? "" : v); set(s.var, v); }
    void playerTab(Rect q);
    std::vector<std::pair<std::string, std::string>> toneList() const;
    void pickTone(const Setting& s, const std::string& v);
    void findSounds();
    void picked(Rect q, bool on, const std::string& name);
    void networkPane(Rect q);
    void crosshairPane(Rect q);
    void crosshairGrid(Rect q);
    struct Art { int id = 0; std::string name, about, file; };
    std::vector<Art> artOf(const Setting& s) const;
    int artNow(const Setting& s, const std::vector<Art>& l) const;
    void pickArt(const Setting& s, const Art& a);
    void artImage(Rect q, const Setting& s, const Art& a);
    void artGrid(Rect q, const Setting& s);
    void addSky(const std::string& path);   // a picture of yours
    void findSkies();
    struct Cross { int shape; std::string file; };
    std::vector<Cross> crosshairs() const;   // everything there is to choose from, yours last
    int crosshairNow(const std::vector<Cross>& l) const;
    void pickCrosshair(const Cross& c);
    void addCrosshair(const std::string& path);   // a picture of yours
    void findCrosshairs();
    float weaponTop(Rect q);
    void keysTab(Rect q);
    void configsTab(Rect q);
    void presetsTab(Rect q);
    void usePreset(const Preset* p);   // null: back to the player's own look
    void togglePresetPart(int part);
    void keepOwnLook(int parts);
    void restoreOwnLook(int parts);
    void saveConfigRow(Rect q);
    void findAll() { configs_ = findConfigs(sh.ql, sh.home, sh.exeDir, *sh.con); }
    void keepPlace();   // list filter and practice settings
    void question();
    void noticeBar();
    bool listKeys(int& index, int count, int scrollId, float rowH, float viewH);
    std::string var(const std::string& n) const { Cvar* c = sh.con->find(n); return c ? c->value : ""; }
    void set(const std::string& n, const std::string& v) {
        sh.con->set(n, v);
        // the original texture takes no colour, a bright skin does
        for (std::string who : {"Enemy", "Team"})
            for (auto part : {"HeadColor", "UpperColor", "LowerColor", "ArmsColor", "HandsColor", "FeetColor"})
                if (n == "cg_" + lower(who) + part && var("cg_" + lower(who) + "Style") == "0" && var("cg_force" + who + "Skin").empty())
                    sh.con->set("cg_force" + who + "Skin", "bright");
        sh.apply();
    }
    void favourite(const std::string& address);

    Ui& ui;
    Shell& sh;
    Ask ask_;
    // the hall and the camera in it
    Scene scene_;
    struct Shot {
        Vec3 eye{-222, 34, 5}, look{0.4f, -4.6f, 0};   // forward, left, up; down, left
        float fov = 34, x = 0.24f, y = -0.25f, turn = 197;   // x, y: shifts the picture, in halves of the screen; turn: of your fighter
        float light = 1.9f, open = 1, line = 1, dark = 0, low = 0;   // the gate, and how dark it is on the left and at the bottom
    };
    struct Flow { float now = 0, speed = 0; };   // one number on its way to another, without a jolt
    std::array<Flow, 15> flow_;
    Shot shotNow() const;
    Shot shotFor() const;
    const Scene& film(const Shot& to, bool cut, std::string want, float ms);
    Vec2 onScreen(Vec3 p) const;   // where a point of the hall is, in units
    int shot_ = 0;   // what the line of the front page under the mouse wants to see
    float travel_ = 0;   // on the way for so many ms
    float dawn_ = 0;
    std::string worn_;   // the model that stands there now
    std::string picture_;   // what the page wants to see
    std::string wears_;   // somebody else than you, where the page is about them
    bool staged_ = false, charging_ = false;
    float charge_ = 0;
    float spin_ = 0;   // your fighter, turned by hand
    float shotTurn_ = 0;
    Vec2 lookAt_, gaze_;   // where the mouse is on the screen, and how far your fighter turns to see it, in degrees
    u32 dice_ = 77;
    float rnd();   // 0 to 1
    double nextSpark_ = 0, sparkEnd_ = 0;
    // front page
    int front_ = 0;
    std::string best_;   // the server the first line joins
    i64 bestAt_ = 0;
    // play
    std::vector<ServerInfo> list_;
    std::vector<u8> group_;
    i64 listAt_ = 0;
    std::string search_, selected_, lastClick_, asked_;
    int filter_ = 0, sort_ = 0, counts_[7] = {};
    bool sortDown_ = false, scanned_ = false, stateRead_ = false;
    std::set<std::string> favs_;
    bool lgOnly_ = true, showEmpty_ = false;
    std::string practiceMap_ = "thunderstruck";
    int practiceSkill_ = 2, practiceBots_ = 3;
    // match
    std::string voteMap_;
    int person_ = -1;   // whose profile is open next to the list
    std::vector<std::string> maps_;
    // profile
    u64 friend_ = 0, aliasOf_ = 0;
    std::string alias_;   // what is being typed for them
    // stats
    bool byOpponent_ = false;
    std::vector<LgFight> deleted_;
    int fightSel_ = -1;
    // demos
    struct DemoFile {
        std::string path, map, mode, name;
        i64 time = 0;
        double mb = 0;
        bool installed = false;
    };
    std::vector<DemoFile> demos_;
    i64 demosAt_ = 0;
    std::string demoSel_;
    // settings
    std::map<const Setting*, std::string> foundIn_;   // the page of each search result
    std::string password_;
    std::string find_, openShown_, colorVar_, hex_, hexVar_, focusVar_, capture_, name_, senseText_, saveName_,
        configSel_;
    const Setting* focus_ = nullptr;
    float turnFrom_ = 0;
    float rowsAt_ = 0;   // how far the settings are scrolled, to mark the section in the index
    bool onlyChanged_ = false;   // the page with everything that is not at its default
    std::vector<std::string> skies_, crosses_;   // pictures in the folders for skies and crosshairs
    i64 skiesAt_ = 0, crossesAt_ = 0;
    bool placing_ = false, dragging_ = false, placeClassic_ = false;
    int held_ = -1;   // the part that was clicked last
    Vec2 grabAt_, grabMove_;
    float barY_ = 330;
    std::vector<std::pair<std::string, std::string>> undoPlaces_;   // what "Reset All" took away
    int weapon_ = WP_LIGHTNING, senseGame_ = 0, parts_ = PART_ALL & ~PART_PLAYER, oursParts_ = PART_ALL & ~PART_PLAYER;
    bool zoomCross_ = false, configsRead_ = false, canUndo_ = false;
    i64 captureAt_ = 0, soundsAt_ = 0;
    std::vector<std::string> sounds_, models_;
    std::vector<ConfigFile> configs_;
    Console::State undo_;
};
