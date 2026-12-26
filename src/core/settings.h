// The settings file. What you play with and what you save under a name have the same format, and are written and read
// here and nowhere else. Quake Live's own configs are read by the same code.
#pragma once
#include "core/cvar.h"
#include <future>

enum SettingPart {
    PART_MOUSE = 1, PART_VIDEO = 2, PART_GAME = 4, PART_SOUND = 8, PART_BINDS = 16, PART_PLAYER = 32,
    PART_SYSTEM = 64,    // depends on the computer and the connection
    PART_STATE = 128,    // where you left off: favourites, last servers, window. Never part of a saved config
    PART_ALL = 127
};
struct PartName { int part; const char *title, *about; };
extern const std::vector<PartName> kSettingParts;   // in the order of the file and of the menu
int settingPart(const std::string& name);   // 0 for passwords and anything unknown
bool fromQuakeLive(const std::string& name);   // false where the old engine means something else by it
bool onlyHere(const std::string& name);   // settings the original does not have
const char* wheelColor(int index);   // the original's 26 colours, "rrggbb"

constexpr int kConfigVersion = 11;

struct ConfigFile {
    std::string path, name, owner;
    i64 time = 0;
    Console::State data;
    int version = 0;   // 0: not written by this program
    int used = 0, unused = 0;

    std::string get(const std::string& k, const std::string& d = "") const {
        auto i = data.vars.find(k);
        return i == data.vars.end() ? d : i->second;
    }
};
bool readConfig(const std::string& path, ConfigFile& out);
// names: how each setting is spelled. A config to keep under a name leaves out PART_STATE.
std::string configText(const Console::State& s, const std::map<std::string, std::string>& names, bool everything);
bool writeWhole(const std::string& path, const std::string& text);   // the old file stays until the new one is complete
bool saveConfig(const Console& con, const std::string& path);
bool translateConfig(ConfigFile& c);   // Quake Live's values into ours; false when the file was written for this client
void upgradeConfig(ConfigFile& c, float screenShape);   // files of older versions; screenShape: height / width

// Keeps the settings file up to date while the program runs.
class SettingsStore {
public:
    std::string path;
    bool load(Console& con, ConfigFile& was);   // was: the file as found; false when there is none
    bool tick(Console& con, i64 now);   // every frame; true when somebody else's changes to the file came in
    void reread() { look_ = true; }   // the file may have been edited
    bool flush(Console& con);   // at the end
    bool failed() const { return failed_; }
    struct Stamp {
        i64 time = 0, size = -1;
        bool operator==(const Stamp&) const = default;
    };
    // Changes made here win; changes made to the file since it was last read are kept as well.
    static Console::State merge(const Console::State& base, const Console::State& mine, const Console::State& theirs);
private:
    struct Job {
        Console::State mine, base, result;
        Stamp stamp;
        bool ok = false;
    };
    Job start(const Console& con) const;
    static Job run(Job j, std::string path, std::map<std::string, std::string> names);
    bool finish(Console& con, Job j);

    std::map<std::string, std::string> names_;
    Console::State base_;   // the file as last read or written
    Stamp stamp_;
    std::future<Job> job_;
    u64 seen_ = 0;
    i64 first_ = 0, last_ = 0, retry_ = 0;
    bool look_ = false, failed_ = false;
};
