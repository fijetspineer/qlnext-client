// The client side of the game: turns snapshots into a picture, sound and a HUD.
#pragma once
#include "game/pmove.h"
#include "render/renderer.h"
#include "audio/audio.h"
#include "core/cvar.h"
#include "game/fights.h"
#include "game/vitals.h"
#include "game/looks.h"
#include "game/crosshair.h"
#include "game/aim.h"
#include "game/decals.h"
#include "game/names.h"
#include "game/predict.h"
#include "ui/ui.h"
#include <utility>
#include <deque>
#include <map>
#include <set>

enum EntType {
    ET_GENERAL, ET_PLAYER, ET_ITEM, ET_MISSILE, ET_MOVER, ET_BEAM, ET_PORTAL, ET_SPEAKER, ET_PUSH_TRIGGER,
    ET_TELEPORT_TRIGGER, ET_INVISIBLE, ET_GRAPPLE, ET_TEAM, ET_EVENTS
};
enum Weapon {
    WP_NONE, WP_GAUNTLET, WP_MACHINEGUN, WP_SHOTGUN, WP_GRENADE, WP_ROCKET, WP_LIGHTNING, WP_RAILGUN, WP_PLASMA, WP_BFG,
    WP_GRAPPLE, WP_NAILGUN, WP_PROX, WP_CHAINGUN, WP_HMG, WP_COUNT
};
enum Team { TEAM_FREE, TEAM_RED, TEAM_BLUE, TEAM_SPEC };
enum ConfigIndex { CS_SERVERINFO = 0, CS_SYSTEMINFO = 1, CS_WARMUP = 5, CS_SCORES1 = 6, CS_SCORES2 = 7, CS_VOTE_TIME = 8, CS_VOTE_STRING, CS_VOTE_YES, CS_VOTE_NO,
    CS_LEVEL_START = 13, CS_MESSAGE = 3, CS_MODELS = 17, CS_SOUNDS = 273, CS_PLAYERS = 529, CS_LOCATIONS = 593, CS_FIRST = 659, CS_SECOND, CS_ROUND,
    CS_PMOVE = 681 };
constexpr u32 EF_DEAD = 1, EF_TELEPORT = 4, EF_NODRAW = 0x80, EF_FIRING = 0x100;
// what a player wears, as bits of EntityState::powerups
enum Worn : u32 { PW_SPAWN = 1, PW_REDFLAG = 2, PW_BLUEFLAG = 4, PW_NEUTRALFLAG = 8, PW_FLAGS = 14, PW_QUAD = 0x10, PW_SUIT = 0x20,
    PW_HASTE = 0x40, PW_INVIS = 0x80, PW_REGEN = 0x100, PW_FLIGHT = 0x200, PW_FROZEN = 0x8000 };

enum {   // a model's animations, in the order of its animation.cfg
    ANIM_DEATH1 = 0, ANIM_GESTURE = 6, ANIM_ATTACK, ANIM_ATTACK2, ANIM_DROP, ANIM_RAISE, ANIM_STAND, ANIM_STAND2,
    ANIM_WALKCR, ANIM_WALK, ANIM_RUN, ANIM_BACK, ANIM_SWIM, ANIM_JUMP, ANIM_LAND, ANIM_JUMPB, ANIM_LANDB, ANIM_IDLE,
    ANIM_IDLECR, ANIM_TURN, ANIM_TALK, ANIM_BACKCR = 32, ANIM_BACKWALK
};

struct ItemDef { const char *cls, *model, *model2, *icon, *name; int type, tag; };
extern const ItemDef kItems[];
extern const int kNumItems;
extern const char* const kWeaponNames[WP_COUNT];
extern const char* const kWeaponKeys[WP_COUNT];   // lg, rl, ... as in cg_weaponConfig_lg

struct RosterLine {
    int client = 0;
    std::string name;
    int team = 0, score = 0, ping = -1;
    bool self = false;
    int handicap = 100;
    u64 steam = 0;
    std::string model, real;   // real: the name they go by here, when name is your alias for them
};
struct ScoreLine {
    int client = -1, score = 0, ping = 0, time = 0, kills = 0, deaths = 0, accuracy = 0, damage = 0;
    bool alive = true;
};

void registerGameVars(Console& con);   // before the settings are read
std::string raceTime(int ms);
// A line cut at its spaces into as many as it needs, each in the colour the one before ended with.
std::vector<std::string> textRows(const Ui& u, Font f, float size, const std::string& s, float width);

// The parts of the HUD that can be moved. Names and order in hud_layout.cpp.
enum HudPart {
    HUD_HEALTH, HUD_ARMOR, HUD_DAMAGE, HUD_ACCURACY, HUD_WEAPON, HUD_WEAPONS, HUD_SPEED, HUD_KEYS, HUD_MATCH, HUD_PERF, HUD_NET,
    HUD_TEAM, HUD_CHAT, HUD_FEED, HUD_STREAK, HUD_SUMMARY, HUD_NAME, HUD_ATTACKER, HUD_CENTER, HUD_NOTICE, HUD_VOTE, HUD_MEDALS,
    HUD_PICKUP, HUD_POWERUPS, HUD_ITEM, HUD_WEAPON_ACC, HUD_WATCH, HUD_PARTS
};
struct HudPartInfo { const char *key, *name; bool brief; };   // brief: only there for a moment
extern const HudPartInfo kHudParts[HUD_PARTS];

class ClientGame {
public:
    ClientGame(Renderer& r, Audio& a, Console& c, const Vfs& fs, const MaterialLib& lib);
    // feed, in stream order
    void setGamestate(const Gamestate& gs);
    void serverCommand(const std::string& cmd);
    void addSnapshot(const Snapshot& s);
    // Live play only: every command we generated, oldest first. Empty means "just interpolate" (demos, spectating).
    // live: what the keys say right now, for the part of a tick not yet sent
    struct Input {
        // mouse angles before the server's own offset
        std::vector<Usercmd> cmds;
        Vec3 rawAngles;
        bool predict = false;
        double subMs = 0;
        Usercmd live;
    } input;
    void render(double serverTime, double frameMs);   // builds and submits the 3D view and HUD
    bool ready() const { return mapLoaded_ && !snaps_.empty(); }
    double newestTime() const { return snaps_.empty() ? 0 : snaps_.back().serverTime; }
    double oldestTime() const { return snaps_.empty() ? 0 : snaps_.front().serverTime; }
    int doneCommand() const { return snaps_.empty() ? 0 : snaps_.back().ps.commandTime; }   // the server has used it
    const PlayerState* playerState() const { return haveState_ ? &pred_ : nullptr; }   // stays valid between frames
    bool showScores = false, showChat = false;
    int chatBack = 0;   // lines of the chat to go back, while it is open
    int weaponSelect = 0;
    float zoom = 0;
    bool zooming = false;
    bool peeing = false;   // the key is held, see fun.cpp
    std::string mapName, mapError;
    // ownServer: a server on this PC or home network
    struct NetInfo {
        int ping = 0;
        float lead = 0;   // ms from what is drawn to the moment the server runs what is being pressed
        float loss = 0, jitter = 0, interp = 0, kbps = 0;
        double inputMs = 0;
        bool live = false, ownServer = false;
        std::vector<float> frames;
    } net;
    void print(const std::string& s, bool chat = false);
    const Gamestate& gamestate() const { return gs_; }
    const View& view() const { return view_; }   // what was actually drawn last
    // The room behind the main menu: the last map played, optionally with an enemy strafing at a chosen spot of the
    // screen (0-1).
    struct Pose {
        Vec3 legs, torso, head;
        int legsFrame = 0, legsOld = 0, torsoFrame = 0;
        float legsBack = 0;
    };
    // one step of a player's animation without drawing it, for the tests; numbers of the model's own animations in anims
    Pose posePlayer(const EntityState& e, Vec3 angles, double t, bool hurt, std::vector<std::array<int, 5>>* anims);
    enum class Preview { None, Beam, Enemy, Fight, Sky, Gun, Fun };   // Fight: both sides fire. Beam, Gun: with your own weapon
    int previewGun = 6;   // the weapon of those two
    // gameTime: during a match, shown instead of it while the menu has a preview
    void renderBackdrop(double ms, Preview p, float sx, float sy, double gameTime = -1);
    // for the scene behind the menu: "model/skin" with a weapon, either aiming or holding it to the side
    void pose(Scene& s, const std::string& who, int weapon, double t, bool aims, float yaw, Vec2 look);
    static std::string weaponPath(int w);
    // instant hits: agreed with the server, not confirmed, not foreseen
    struct { int right = 0, wrong = 0, missed = 0; double lead = 0; } guessStats;
    bool showAcc = false;
    bool eyes = false, eyesSeen = true, eyesHealth = false;   // a replay as the opponent saw it: are they in the recording right now, is their health known
    int lateMost = 80;   // the server looks back no further than this
    int underBeam() const { return shotTarget(aimEye_, aimDir_, 768); }   // whom a lightning beam would touch in this picture
    int facing() const;   // who the player is fighting or looking at, -1 nobody
    bool hidden = false;   // keep playing, but let the preview draw this frame
    Names* names = nullptr;   // the aliases you gave people
    std::function<int(u64 steam, bool large)> pictureOf;   // a material with somebody's Steam picture, below 0 while there is none
    bool attention = false;   // a match is starting, it is your turn, or somebody said your name
    int wantWeapon = 0;   // just picked up, and cg_autoswitch asks for it
    std::function<void(const Console::Args&)> appCommand;   // from the server, for the program and not the game
    int watchable() const;   // whom you fly up to: a shot follows that one instead of the next in the list. -1 nobody
    int lookingAt() const { return crossClient_ >= 0 && now_ >= crossTime_ && now_ - crossTime_ < 1000 ? crossClient_ : -1; }
    int lastAttacker() const;
    std::string nameOf(int client) const { return client >= 0 && client < 64 ? clients_[size_t(client)].name : ""; }
    bool mutes(int client) const { return client >= 0 && client < 64 && muted_.count(chatKey(client)); }
    std::string toggleMute(int client);   // hides what somebody writes, or shows it again; returns what it did
    bool mapVoteOpen() const;   // at the end of a match, for the next one
    int mapPick = 0;   // what you voted for, 1 to 3
    void loadBackdrop(const std::string& map);
    bool hasMap() const { return mapLoaded_; }
    size_t marks() const { return marks_.size(); }
    void leaveGame();
    void forgetMissing();   // looks again for models that were not there, after new files came in
    std::vector<RosterLine> roster() const;
    FightTracker fights;
    AimRecorder aim;
    AimReport lastAim;
    // distance to the hitbox the server uses, negative for a miss
    static float rayPlayer(Vec3 start, Vec3 dir, float range, Vec3 origin, float top);
    std::string soundDir;

    int weaponIcon(int w) const { return weaponIcons_[w]; }
    void hudPreview(Rect pixels) { hudSample(pixels, 1, con_.find("ui_hud")->i == 2); }   // the HUD with made-up values, for its settings page
    // The whole screen with every part that is switched on, to move them around. at: where it is, home: where it
    // would be without being moved, both in pixels.
    struct HudSpot { int part; Rect at, home; };
    std::vector<HudSpot> hudEditor(bool classic);
    Vec2& hudMove(int part) { return moves_[size_t(part)]; }   // from its usual place, in 1080ths of the height
    void hudKeep();   // puts the moves into the settings
    Vec2 hudShift(int part) const;   // the same in pixels, never beyond the edge of the screen

    void previewSound(bool kill) {
        mixer();
        audio_.stopAll();
        if (kill)
            playKill();
        else if (con_.find("cg_hitTone")->i)
            previewHits();
        else
            playHit(6);
    }
    void previewHits() {   // a second of shots, most of them hits
        toneTry_ = nsToMs(nowNs());
        toneAt_ = -1;
        soundStreak_ = 0;
    }

    void forgetSounds() { extra_.clear(); }   // after the sounds folder changed
    int stepErrors = 0;
    float lastError = 0;
    // where client and server disagreed
    struct {
        int checked = 0, weapon = 0, steps = 0, ammo = 0, padUsed = 0, padHeard = 0, shots = 0, taken = 0, rails = 0;
        float off = 0, ahead = 0;
    } predictStats;
    // What the player set for the weapon in hand.
    struct WeaponTune { float sens = 1, fov = 0, zoomFov = 0; std::string crosshair; };
    WeaponTune tune() const;
    int weaponInHand() const { return net.live && weaponSelect && !(pred_.pm_flags & PMF_FOLLOW) ? weaponSelect : pred_.weapon; }   // or theirs, while you watch
private:
    struct Lerp {
        int anim = -1;
        int frame = 0, old = 0;
        double frameTime = 0, oldTime = 0, start = 0;
        float back = 0;
        float yaw = 0, pitch = 0;
        bool yawing = false, pitching = false;
    };
    struct CEnt {
        bool posed = false, painSide = false;
        double posedAt = 0, turnedAt = 0;
        Vec3 vel;
        EntityState cur{}, next{};
        bool valid = false, hasNext = false;
        int prevEvent = 0;
        Vec3 origin, angles;
        double hitAt = -1e9;
        Vec3 befAt, befVel, drift, drawn;
        float befGap = 0;
        double drawnAt = -1e9, driftAt = -1e9, drawnFor = 0;
        bool ran = false;
        Lerp legs, torso;   // as of the last step; what is drawn lies a little further
        double trail = 0, fireTime = -1e9, painTime = -1e9, spawn = 0, lastSeen = -1e9;
        int teleBit = 0;
        float nudge = 0;   // projectiles: ms drawn ahead, shrinking from nudgeAt on when it is the player's own
        double nudgeAt = -1;
        double soundAt = 0;   // map speakers with a pause: when the next one is due
        double puffAt = 0;    // haste
        double takenAt = -1e9;   // an item you just ran into, before the server says so
        std::vector<PolyVert> shade;   // their shadow, as it was at shadeAt
        Vec3 shadeAt;
        i64 shadeTurn = -1;
        double wetAt = -1e9;   // see fun.cpp
        float wet = 0;
        double sightTime = -1e9;
        bool inSight = false;
    };
    struct Anim { int first = 0, num = 1, loop = 0, ms = 50; bool reversed = false; };
    struct PlayerModel {
        bool ok = false, tried = false;
        int legs = -1, torso = -1, head = -1, skinL = -1, skinU = -1, skinH = -1;
        std::array<Anim, 34> anims;
        bool fixedLegs = false, fixedTorso = false;
        bool isOrbb = false;
        float bbScale = 1;
        std::string steps = "step";   // what its feet sound like
    };
    struct Client {
        bool valid = false;
        std::string name, real, clan, model, head;   // name: what is shown, real: what the server says
        bool called = false, ready = false;   // called: shown by your alias. ready: for the match to begin
        int team = 0, c1 = 7, c2 = 7;
        int handicap = 100;
        u64 steam = 0;
        std::string country;   // of the flag
    };
    struct Fx {
        int mat;
        Vec3 pos, vel;
        double start, end;
        float r0, r1, grav, rot, spin;
        Color c0, c1;
        bool additive;
    };
    struct Beam {
        int mat;
        Vec3 a, b;
        double start, end;
        float w0, w1;
        Color c;
        bool line = false;   // drawn like the plain beam instead of with a game texture
    };
    struct Plum {
        Vec3 pos, vel;
        double start;
        int value;
        Color c;
        int target = -1;
    };
    struct Obit {
        std::string a, b;
        int weapon;
        double t;
        Color ca, cb;
        bool self;
        bool won;
    };
    struct Line {
        std::string s;
        double t;
        bool chat;
    };

    void loadMap();
    void parseClient(int n);
    void parsePmove();
    void processEntityEvents(CEnt& c, double t);
    void fireEvent(int ev, const EntityState& es, Vec3 pos, double t);
    void obituary(const EntityState& e, double t);
    void transition(const Snapshot& s);
    void transitionOthers(const Snapshot& s);
    void lerpEntity(CEnt& c, double t, float f);
    void predict(double t);
    void addEntities(double t);
    void addPlayer(CEnt& c, int num, double t, bool self);
    void addItem(CEnt& c, double t);
    void addMissile(CEnt& c, double t);
    void addHook(CEnt& c, double t);
    void addMover(CEnt& c, double t);
    PlayerModel& modelFor(int client, bool self, std::string* skin = nullptr);
    void runAnim(const PlayerModel& m, Lerp& l, int anim, double t, float speed);
    void poseAngles(CEnt& c, const PlayerModel& m, double t, bool self, Vec3& legs, Vec3& torso, Vec3& head, Lerp& low,
        Lerp& up);
    PlayerModel& playerModel(const std::string& model, const std::string& head, const std::string& skin);
    void addFx(double t);
    void explode(int weapon, Vec3 p, Vec3 n, double t, bool quiet = false, Color tint = {});
    // fun.cpp
    struct Drop { Vec3 p, v; double at; bool gone; };
    struct Pool { Vec3 at, n; float size, laid, turn; double fed; std::vector<PolyVert> v; };
    std::deque<Drop> drops_;
    std::vector<Pool> pools_;
    double streamAt_ = -1e9, dropAt_ = 0, peeFrom_ = -1e9, peeEnd_ = -1e9, heardAt_ = -1e9;
    float third_ = 0, peePose_ = 0;   // third_: how far the camera is behind you; peePose_: whoever is drawn right now does it
    bool peeOn_ = false, peeOver_ = false;
    Vec3 heardOf_, streamFrom_, streamDir_;
    int mDrop_, mPuddle_;
    CEnt fun_;
    void peeView(Vec3& org, Vec3& ang, double t, double ms);
    bool inPlainSight(const CEnt& c) const;
    void splash(Vec3 p, Vec3 n, Color c);
    void stream(Vec3 from, Vec3 dir, Vec3 carry, float force, double t, const std::vector<CEnt*>& others);
    void soak(Vec3 at, double t);
    void addPools(double t);
    void addPee(double t);
    void peePose(const PlayerModel& m, Vec3& legs, Vec3& torso, Vec3& head, Lerp& up, double t) const;
    // signs.cpp: what is on the map and on players besides their models
    Decals decals_;
    struct Mark { int mat; double start, end; bool clear; std::vector<PolyVert> v; };   // clear: fades out by turning transparent
    std::deque<Mark> marks_;
    void leaveMark(int weapon, Vec3 p, Vec3 n, double t, Color tint);
    void addMarks(double t);
    void addShadow(CEnt& c, Vec3 at, float yaw, double t);
    void addSign(const EntityState& e, Vec3 at);
    void addCarried(CEnt& c, double t);   // flags, and the smoke behind somebody with haste
    static EntityState asEntity(const PlayerState& p);   // the watched player as others see them
    int mSpawn_[2], mQuad_, mSuit_, mUnseen_, mRegen_, mIce_[3], mMarks_[4], mSigns_[8], mMates_[4], mFlags_[3];
    void railTrail(int client, Vec3 from, Vec3 to, double t);
    // Shots the player has fired that the server has not shown yet.
    struct Shot {
        int weapon;
        Vec3 from, vel;
        double at;
        bool gravity;
    };
    std::deque<Shot> shots_;
    std::deque<double> rails_;
    Vec3 shotAt(const Shot& s, double t) const;
    void addShots(double t);
    void drawMissile(int weapon, int num, Vec3 p, Vec3 dir, Vec3 angles, double t);
    void touchPads(PlayerState& ps, const Pmove& pm) const;
    void touchItems(PlayerState& ps, int cmdTime, bool count, double t);
    struct Foreseen { int item; double at; };
    std::deque<Foreseen> foreseen_;   // pickups already heard
    bool foreseeing_ = false, tiered_ = false, weaponsGo_ = false;   // the server's rules for armour and for weapons picked up
    Vec3 carried(const PlayerState& ps, double from, double to) const;   // by the lift they stand on
    void ownEvents(const Pmove& pm, int cmdTime, double t);
    std::array<double, 64> padHeard_ = [] { std::array<double, 64> a; a.fill(-1e9); return a; }();
    int eventCmd_ = 0;
    void puff(int mat, Vec3 p, Vec3 v, float ms, float r0, float r1, Color a, Color b, float grav = 0);
    void beamPoly(int mat, Vec3 a, Vec3 b, float w, Color c, float texScale);
    void sprite(int mat, Vec3 p, float r, Color c, float rot = 0, double time = 0);
    Color weaponColor(int client);
    int csModel(int index), csSound(int index);   // from the server's lists
    std::array<int, 256> csModels_{}, csSounds_{};   // 0 not looked up yet, otherwise one more than the number
    std::vector<int> pieces_;   // the same for the parts of the map that move
    bool isEnemy(int client) const;
    int asIf_ = -1;   // while loading: every model as an enemy (1) and as a teammate (0)
    void face(Rect q, int client);
    void predictFire(double t);
    void viewWeapon(double t);
    void beamOnWall(Vec3 p, double t);
    double crackleAt_[2] = {-1e9, -1e9};
    void lightning(int client, Vec3 muzzle, Vec3 dir, double t);
    void gunInHand(const RefEntity& hand, int weapon, const Axis& eye, Vec3 lit, Color colour, bool flash, double t);
    void trackFight(const Snapshot& s, bool same);
    bool plumOn() const;
    void lineBeam(Vec3 a, Vec3 b, float w, Color c);
    void softLoop(int mat, const std::vector<Vec3>& p, const std::vector<Vec3>& side, float w, Color c);
    void softLine(int mat, Vec3 a, Vec3 b, float w, Color c);
    int shotTarget(Vec3 eye, Vec3 dir, float range) const;
    void hitFeedback(int damage, double t, int who);
    void guessHit(double t);
    void recordAim(double t);
    Vec3 muzzle_{};
    double muzzleAt_ = -1;
    void hitArrival(const Snapshot& s);
    bool hitsAtArrival(const PlayerState& p) const;
    // During a fight nobody else is heard, except who hurts you.
    struct Rival {
        int who = -1, other = -1;
        double until = 0, otherUntil = 0;
    } rival_;
    int fightAt_ = 0;
    void findRival(const Snapshot& s, int attacker, bool hurt);
    bool alone() const { return rival_.who >= 0 && now_ < rival_.until; }
    bool muted(int client) const {
        return alone() && !previewing_ && client >= 0 && client < 64 && client != rival_.who && client != pred_.clientNum
            && !(client == rival_.other && now_ < rival_.otherUntil);
    }
    struct Guess { double at; bool played; };
    bool instantHits() const { return guessing_ && con_.find("cg_hitTiming")->i; }
    bool lit_ = false;   // the last shot hit: the crosshair keeps its hit colour until one misses
    void missed() { lit_ = false; audio_.release(); }
    bool crossLit(double t) const;
    std::deque<Guess> guesses_;
    float trust_ = 0.9f;
    bool guessing_ = true;
    int pendingShot_ = 0, guessStreak_ = 0, soundStreak_ = 0, arrivedHits_ = 0, arrivedClient_ = -1, arrivedSeq_ = 0;
    std::set<int> trimmed_;
    void hitbox(Vec3 o, float top, Color c);
    void mixer();
    void playHit(int damage);
    void playKill();
    int feedbackSound(const char* var, const char* original);
    Color col(const char* var, Color d = {}) const { return toColor(con_.find(var)->value, d); }
    int sound(const std::string& n) { return audio_.load(n); }
    std::vector<std::string> voiceOf(int client);   // everything a player can say
    std::array<int, 16> acc_{};
    double accAt_ = -1e9;
    int hudGametype_ = 0, hudWarmup_ = 0, hudLevelStart_ = 0;
    void syncHudCs();
    void hudAccuracy(double t);
    struct LagPoint { int ping; float loss; };
    std::deque<LagPoint> lag_;
    double lagAt_ = 0;
    std::string playerSound(int client, const char* n);
    int random(int n) { rng_ = rng_ * 1664525u + 1013904223u; return int((rng_ >> 16) % u32(std::max(n, 1))); }
    float frnd() { return float(random(65536)) / 65536; }
    void hud(double t, double ms);
    void hudCrosshair(double t);
    void hudVitals(double t);
    void hudMatch(double t);
    void hudFight(double t);
    void hudScores(double t);
    void hudMessages(double t);
    void hudPerf();
    void hudSpeed(double t);
    void hudColors();
    void hudName(double t);
    // what is drawn from here on belongs to this part; HUD_PARTS: to none, it stays where it is
    void part(HudPart p);
    void layHud(int canvas, Vec2 unit);
    Vec2 moveOf(int part) const;
    void hudSample(Rect px, int canvas, bool classic);
    std::array<Vec2, HUD_PARTS> moves_{};
    std::array<Rect, HUD_PARTS> boxes_[3]{};   // what each covers at its usual place: in the game, on the settings page, in the editor
    std::array<bool, HUD_PARTS> seen_{};
    int canvas_ = 0, part_ = 0;
    bool watching_ = false;
    double watchingAt_ = 0;
    std::string watchHint(double t), handicapLine() const;   // empty when there is nothing to say
    Vec2 origin_, unit_{1, 1};   // unit: pixels for a move by one
    Rect extent_;
    u64 movesRev_ = 0;
    void perfStep(double ms);
    void hudPlums(double t);
    void hudSimple(double t, bool playing);
    void hudSimpleName(double t);
    void hudSimpleMessages(double t);
    std::string noticeLine(double t), voteLine(double t);
    std::string scoreText(int score) const;   // in a race it is a time
    std::string placed(int configstring, const char* otherwise) const;   // who is first or second, as the server says
    // hud_extra.cpp
    void hudExtra(double t, bool playing);   // low ammunition, race times, the damage flash
    void hudMapVote(double t);
    std::string flagState(int team) const;   // the picture for a team's flag, empty where there are none
    struct Race { bool on = false; int start = 0, last = 0, split = 0; double splitAt = -1e9; } race_;
    bool mapVoteHidden_ = false;
    std::set<u64> muted_;   // by Steam account, or by number for those without
    u64 chatKey(int client) const { const u64 s = clients_[size_t(client & 63)].steam; return s ? s : u64(client & 63) + 1; }
    void followKiller(double t);
    double killerAt_ = -1;
    int killer_ = -1;
    double fps_ = 0, hurtByAt_ = -1e9;
    int hurtBy_ = -1, hurtEvent_ = 0, hurtOf_ = -1, hudLimit_ = 0;
    void hudNames(double t);
    void hudTeam(double t);
    void hudItems(double t);
    // announcer.cpp
    struct Match {
        bool known = false, over = false;
        PlayerState last{};
        int lastTime = 0, gametype = 0, timelimit = 0, fraglimit = 0, overtime = 0, roundlimit = 0;
        int warmup = 0, roundWarm = 0, round = 0, warm = 0, pause = 0, resume = 0;   // warm: when it starts, -1 waits for players
        int second = -1, timeSaid = 0, fragsSaid = 0, low = 0, lowOf = 0, wearing = -1;
        double fightAt = -1e9, sayAt = 0;
        std::deque<std::string> queue;
        struct Medal { int icon, count; double at; };
        std::deque<Medal> medals;
        int warmConfig() const;
    } match_;
    std::string voice(const std::string& line) const, keyFor(const char* cmd) const;
    void say(const std::string& line);
    void sayNow(const std::string& line);
    void loadVoices();
    void resetMatch(bool whole);
    void readMatch();
    void matchChanged(int configstring, const std::string& was);
    void matchStep(const PlayerState& p, int time);
    void matchFrame(double t);
    int matchClock(double t) const;   // stands still while the match is paused
    void fight();
    void countdown(int seconds);
    void reward(const char* medal, const std::string& line, int count);
    void awardEvent(int kind, int count);
    void teamEvent(int kind);
    void gameOver();
    void hudNotices(double t);
    bool project(Vec3 p, float& x, float& y, float& depth) const;
    void parseScores(const Console::Args& a);
    Cvar* cv(const char* n, const char* def, const char* help = "") { return con_.cvar(n, def, help); }

    Renderer& r_;
    Audio& audio_;
    Console& con_;
    const Vfs& fs_;
    const MaterialLib& lib_;
    Map map_;
    bool mapLoaded_ = false;
    Gamestate gs_;
    PmoveSettings pm_;
    std::vector<Client> clients_ = std::vector<Client>(64);
    std::deque<Snapshot> snaps_;
    const Snapshot* cur_ = nullptr;
    const Snapshot* nxt_ = nullptr;
    int processed_ = -1, processedOthers_ = -1;
    // Everybody else runs on a clock of their own: in recordings it is late by what the player's screen was late
    const Snapshot *others_ = nullptr, *othersNext_ = nullptr;
    double late_ = 0, toneTry_ = 0;
    int toneAt_ = -1;
    int lateFor_ = -1;
    void findLate(const Snapshot& s);
    std::vector<CEnt> ents_ = std::vector<CEnt>(1024);
    CEnt self_;
    PlayerState pred_{};
    bool haveState_ = false;
    int psEventSeq_ = -1, psClient_ = -1, psExternal_ = 0;
    int lastHits_ = 0, lastTeamHits_ = 0, lastWeapon_ = 0, lastHealth_ = 0, lastDamageEvent_ = 0;
    struct PredState { PlayerState ps; int cmdTime = 0; };
    PlayerState base_{};
    int baseTime_ = -1;
    Vec3 errOffset_;
    double errTime_ = 0;
    Vec3 lastPredOrg_;
    int lastPredTime_ = 0;
    double stepTime_ = 0;
    int lastShot_ = 0, shotDue_ = 0;   // command time of the last own shot, and the weapon of one not shown yet
    void noteShot(const Pmove& pm, int cmdTime);
    bool firing_ = false;
    int firedEvents_ = 0;
    double lastFireSound_ = -1e9;
    float modelScale_ = 1.1f, headScale_ = 1.0f, headScaleOffset_ = 1.0f;
    int reload_[16] = {};
    float stepAmount_ = 0, liveStep_ = 0;
    // how the view moves by itself
    void offsetView(Vec3& org, Vec3& ang, double t);
    bool behind_ = false;   // dead: seen from behind, like in the original
    int duckTo_ = 26;
    float duckChange_ = 0, landChange_ = 0, land_ = 0, kickPitch_ = 0, kickRoll_ = 0, speed_ = 0, bobSin_ = 0, zoomFrom_ = 0;
    double duckAt_ = -1e9, landAt_ = -1e9, kickAt_ = -1e9, zoomAt_ = -1e9;
    bool bobOdd_ = false, zoomed_ = false;
    Vec3 viewAngles_, aimEye_, aimDir_{1, 0, 0};   // the last two: where shots really start and go
    std::vector<const EntityState*> solids_;
    View view_;
    double now_ = 0;
    std::vector<Fx> fx_;
    std::vector<Beam> beams_;
    std::vector<Plum> plums_;
    std::deque<Obit> obits_;
    std::deque<Line> lines_;
    std::string center_;
    double centerTime_ = -1e9;
    std::string pickup_;
    int pickupIcon_ = -1;
    double pickupTime_ = -1e9, hitTime_ = -1e9;
    int hitDamage_ = 0;
    std::vector<ScoreLine> scores_;
    int crossClient_ = -1;
    double crossTime_ = -1e9;
    u32 hitboxEdits_ = 0, nameEdits_ = 0;
    void nameClient(Client& c);
    std::string withAlias(std::string s, int who) const;
    float hudScale_ = 1;
    std::vector<float> speeds_;   // of the last five seconds
    double speedAt_ = 0;
    std::unordered_map<std::string, PlayerModel> models_;
    struct Worn {   // what modelFor found last time, and for whom
        PlayerModel* m = nullptr;
        std::string model, head, skin;
        int team = 0;
        u32 edits = 0;
        bool en = false, self = false;
    };
    std::array<Worn, 64> worn_;
    u32 rng_ = 1;
    int itemModels_[64][2], itemIcons_[64], weaponModels_[WP_COUNT], flashModels_[WP_COUNT], handModels_[WP_COUNT],
        weaponIcons_[WP_COUNT];
    int mBeamCore_, mBeamGlow_;
    double killAt_ = -1e9, streakAt_ = -1e9;
    float hurtYaw_ = 0;
    double hurtDirAt_ = -1e9;
    std::map<std::string, int> extra_;
    int mRocket_, mGrenade_, matPuff_, matShot_, matRocketEx_, matGrenEx_, matPlasmaEx_, matRailEx_, matBulletEx_,
        matBfgEx_, matBolt_, matRail_, matPlasma_, matBlood_, matFlare_, matShadow_;
    int mNail_, mProx_[2], mBfg_;
    Ui u_{r_};
    bool lgHud_ = false;
    float rise_ = 0;
    int boltStyle_ = 0, shotsSeen_ = 0, damageSeen_ = 0, totalHp_ = 0, damageTick_ = 0;
    Vital health_, armor_, pvHealth_, pvArmor_;   // pv: in the settings
    int vitalsOf_ = -1;   // whose they are
    bool armorSeen_ = false;   // on this map
    float hurt_ = 0;
    double hurtAt_ = -1e9;   // interface state
    bool previewing_ = false, lastFun_ = false;
    CEnt pv_;
    struct Spot { Vec3 eye, stand; float yaw = 0, score = 0; };   // where the preview looks from, and where the enemy strafes
    Spot cam_, skyCam_;
    void previewPee(const Spot& at, double t);
    std::vector<Spot> spots_;
    float skySeen_ = -1;   // how much sky skyCam_ sees, below 0 not looked for yet
    Vec3 pvPos_, pvVel_, pvAim_;
    int pvDir_ = 1;
    double pvFlip_ = 0;
    void findCamera();
    bool findSky();   // false when no spot of this map sees any
};
