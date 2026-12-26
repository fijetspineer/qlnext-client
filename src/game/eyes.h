// Replays as the opponent had them on the screen. Every update of a recording is turned round: they become the player,
// and whoever recorded it becomes somebody they look at. What they saw was older than what the server knew; by how much
// follows from their hits.
#pragma once
#include "net/protocol.h"
#include <map>

// Finds out how late everybody saw the one who recorded, by trying which delay puts their beam on the target whenever it
// hit and next to it whenever it did not.
class LateFinder {
public:
    void add(const Snapshot& s);
    std::map<int, int> find() const;   // ms by client number, only where there were enough hits
private:
    struct Look { int time; Vec3 eye; float yaw, pitch; bool hit; };
    std::map<int, std::vector<Look>> looks_;
    std::vector<std::pair<int, Vec3>> path_;   // where the one who recorded was
    int hurt_ = -1, by_ = -1;
};

class Eyes {
public:
    void watch(int who, int late) { *this = {}; who_ = who; late_ = late; }   // -1: back to the recording
    int who() const { return who_; }
    bool seen() const { return seen_; }   // false while they are not in the recording
    Snapshot through(const Snapshot& s);
private:
    int who_ = -1, late_ = 0, event_ = 0, hurt_ = -1, damage_ = 0, mySeq_ = -1, myEvent_ = 0, myEventParm_ = 0, myEventAt_ = 0;
    bool seen_ = false;
    PlayerState ps_{};
};
