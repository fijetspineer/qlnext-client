// Quake Live network protocol 91. Field order and bit widths were read out of the
// retail executable's own tables; see docs/ANALYSIS.md.
#pragma once
#include "core/base.h"

constexpr int kProtocol = 91;
constexpr int kMaxGentities = 1024, kEntNone = 1023, kEntWorld = 1022;
constexpr int kMaxClients = 64, kMaxConfigstrings = 1024;
constexpr int kMaxMsgLen = 49152;   // demos contain gamestates far above the UDP MTU
constexpr int kPacketBackup = 32, kCmdBackup = 256, kMaxReliable = 64;
constexpr int kMaxPacketUsercmds = 32;

enum SvcOp { svc_bad, svc_nop, svc_gamestate, svc_configstring, svc_baseline, svc_serverCommand, svc_download,
    svc_snapshot, svc_EOF };
enum ClcOp { clc_bad, clc_nop, clc_move, clc_moveNoDelta, clc_clientCommand, clc_EOF };

enum TrType { TR_STATIONARY, TR_INTERPOLATE, TR_LINEAR, TR_LINEAR_STOP, TR_SINE, TR_GRAVITY, TR_ACCELERATE };

struct Trajectory {
    i32 trType, trTime, trDuration;
    Vec3 trBase, trDelta;
    i32 gravity;
};

// Layouts match the retail structures so the extracted offset tables apply directly.
struct EntityState {
    i32 number, eType, eFlags;
    Trajectory pos, apos;
    i32 time, time2;
    Vec3 origin, origin2, angles, angles2;
    i32 otherEntityNum, otherEntityNum2, groundEntityNum, constantLight, loopSound;
    i32 modelindex, modelindex2, clientNum, frame, solid, event, eventParm, powerups;
    i32 health, armor, weapon, location, legsAnim, torsoAnim, generic1, jumpTime, doubleJumped;
};
static_assert(sizeof(EntityState) == 236);

struct PlayerState {
    i32 commandTime, pm_type, bobCycle, pm_flags, pm_time;
    Vec3 origin, velocity;
    i32 weaponTime, gravity, speed, delta_angles[3], groundEntityNum;
    i32 legsTimer, legsAnim, torsoTimer, torsoAnim, movementDir;
    Vec3 grapplePoint;
    i32 eFlags, eventSequence, events[2], eventParms[2], externalEvent, externalEventParm;
    i32 clientNum, location, weapon, weaponPrimary, weaponstate, fov;
    Vec3 viewangles;
    i32 viewheight, damageEvent, damageYaw, damagePitch, damageCount;
    i32 stats[16], persistant[16], powerups[16], ammo[16];
    i32 generic1, loopSound, jumppad_ent, jumpTime, doubleJumped, crouchTime, crouchSlideTime;
    i8 forwardmove, rightmove, upmove, pad_;
};
static_assert(offsetof(PlayerState, externalEvent) == 128 && offsetof(PlayerState, clientNum) == 136);
static_assert(offsetof(PlayerState, viewangles) == 160 && offsetof(PlayerState, stats) == 192);
static_assert(offsetof(PlayerState, generic1) == 448 && offsetof(PlayerState, forwardmove) == 476);

struct Usercmd {
    i32 serverTime = 0;
    i32 angles[3] = {};
    i32 buttons = 0;
    u8 weapon = 0, weaponPrimary = 0, fov = 0;
    i8 forwardmove = 0, rightmove = 0, upmove = 0;
};
enum Buttons { BUTTON_ATTACK = 1, BUTTON_TALK = 2, BUTTON_USE_HOLDABLE = 4, BUTTON_GESTURE = 8, BUTTON_WALKING = 16,
    BUTTON_JUMP = 2048,   // set for as long as jump is held (0x4b542f); the server lets go of whom you watch with it
    BUTTON_ANY = 4096 };

enum StatIndex { STAT_HEALTH, STAT_HOLDABLE_ITEM, STAT_RUNE, STAT_WEAPONS, STAT_ARMOR, STAT_BSKILL, STAT_CLIENTS_READY,
    STAT_MAX_HEALTH };
enum PersIndex { PERS_SCORE, PERS_HITS, PERS_RANK, PERS_TEAM, PERS_SPAWN_COUNT, PERS_PLAYEREVENTS, PERS_ATTACKER,
    PERS_ATTACKEE_ARMOR };

struct Snapshot {
    bool valid = false;
    int messageNum = -1, deltaNum = -1, serverTime = 0, snapFlags = 0, cmdNum = 0, ping = 0;
    u8 areamask[32] = {};
    PlayerState ps{};
    std::vector<EntityState> entities;   // sorted by number
};

// ---- bit stream -----------------------------------------------------------------
class Msg {
public:
    std::vector<u8> store;
    u8* data = nullptr;
    int maxSize = 0, curSize = 0, bit = 0;
    bool overflow = false;
    Msg() = default;

    void beginWrite(int cap) {
        store.assign(size_t(cap), 0);
        data = store.data();
        maxSize = cap;
        curSize = bit = 0;
        overflow = false;
    }

    void beginRead(const u8* d, int n) {
        data = const_cast<u8*>(d);
        maxSize = curSize = n;
        bit = 0;
        overflow = false;
    }

    void beginReadCopy(const u8* d, int n) {
        store.assign(d, d + n);
        store.resize(size_t(n) + 8);
        beginRead(store.data(), n);
    }

    void writeBits(i32 v, int bits);
    void writeByte(int v) { writeBits(v, 8); }
    void writeShort(int v) { writeBits(v, 16); }
    void writeLong(int v) { writeBits(v, 32); }
    void writeString(std::string_view s, int cap = 1024);
    void writeUsercmd(u32 key, const Usercmd& from, const Usercmd& to);

    i32 readBits(int bits);
    int readByte() { return u8(readBits(8)); }
    int readShort() { return i16(readBits(16)); }
    int readLong() { return readBits(32); }
    std::string readString(int cap = 8192);
    // Returns false when the entity was removed.
    bool readDeltaEntity(const EntityState& from, EntityState& to, int number);
    void readDeltaPlayer(const PlayerState* from, PlayerState& to);
private:
    void readFields(void* to, const void* fields, int count, int lc, bool entity);
};

void huffmanInit();   // builds the fixed code tables once; thread-safe
// connect packets only: a fresh adaptive tree per packet
void huffmanAdaptiveCompress(std::vector<u8>& data, size_t offset);
void huffmanAdaptiveDecompress(std::vector<u8>& data, size_t offset);
u32 hashReliable(std::string_view s, int maxlen);

struct NetField { const char* name; int offset, bits; };
extern const NetField kEntityFields[58];
extern const NetField kPlayerFields[58];

// ---- server message parsing, shared by live play and demos --------------------------
struct Gamestate {
    std::array<std::string, kMaxConfigstrings> cs;
    std::vector<EntityState> baselines = std::vector<EntityState>(kMaxGentities);
    int clientNum = 0, checksumFeed = 0, serverCommandSequence = 0;
};

struct MessageSink {
    virtual void onGamestate() {}
    virtual void onServerCommand(int seq, const std::string& cmd) {}
    virtual void onSnapshot(const Snapshot& s) {}
    virtual ~MessageSink() = default;
};

class ServerMessageParser {
public:
    Gamestate gs;
    std::array<Snapshot, kPacketBackup> snaps;
    int serverCommandSequence = 0, reliableAcknowledge = 0;
    std::string error;
    void reset();
    // exact text, part of the scrambling key
    const std::string& lastCommand() const { return raw_[size_t(serverCommandSequence & (kMaxReliable - 1))]; }
    // Parses one complete message. Returns false (with `error` set) on a malformed one.
    bool parse(Msg& m, int messageNum, MessageSink& sink);
private:
    bool parseGamestate(Msg& m, MessageSink& sink);
    bool parseSnapshot(Msg& m, int messageNum, MessageSink& sink);
    bool fail(std::string e) { error = std::move(e); return false; }
    std::array<std::string, kMaxReliable> raw_;
    std::string big_;   // big_ joins configstrings that were split across commands
};

void setWorldGravity(float g);   // for paths that fall; a server can change it
Vec3 evalTrajectory(const Trajectory& t, double atMs);
Vec3 evalTrajectoryDelta(const Trajectory& t, double atMs);
