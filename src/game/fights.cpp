#include "game/fights.h"
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>

static constexpr int kQuietMs = 3000, kMinShots = 15;

static const char* kHead =
    "time,map,opponent,shots,hits,dealt,taken,streak,mirror,anti,seconds,won,aimed,behind,high,react,demo,at,theirhits,theirshots,turns,strafe,evenness,follow,steam\n";

static std::string row(const LgFight& x) {
    return strf("%lld,%s,%s,%d,%d,%d,%d,%d,%.3f,%.3f,%.1f,%d,%d,%.1f,%.1f,%d,%s,%d,%d,%.0f,%d,%d,%.2f,%.2f,%llu\n", static_cast<long long>(x.when),
        x.map.c_str(), x.opponent.c_str(), x.shots, x.hits, x.dealt, x.taken, x.streak, double(x.mirror),
        double(x.anti), double(x.seconds), x.won, int(x.aimed), double(x.behind), double(x.high), x.react,
        x.demo.c_str(), x.at, x.theirHits, double(x.theirShots), x.turns, x.strafe, double(x.evenness), double(x.follow),
        static_cast<unsigned long long>(x.steam));
}

void FightTracker::rewrite() {   // written next to the old file first, so a crash cannot lose anything
    saved();
    if (path.empty()) return;
    const std::string tmp = path + ".new";
    {
        std::ofstream f(tmp, std::ios::binary);
        f << kHead;
        for (auto& x : log_) f << row(x);
        if (!f) return;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
}

void FightTracker::remove(size_t i) {
    if (i < log_.size()) { log_.erase(log_.begin() + long(i)); rewrite(); }
}

void FightTracker::clear() { log_.clear(); rewrite(); }
void FightTracker::restore(std::vector<LgFight> all) { log_ = std::move(all); rewrite(); }

void FightTracker::load() {
    saved();
    log_.clear();
    std::ifstream f(path, std::ios::binary);
    std::string l;
    while (std::getline(f, l)) {
        std::vector<std::string> c;
        size_t i = 0;
        while (i <= l.size()) {
            size_t e = l.find(',', i);
            if (e == l.npos) e = l.size();
            c.push_back(l.substr(i, e - i));
            i = e + 1;
        }
        if (c.size() < 12 || c[0].empty() || c[0][0] < '0' || c[0][0] > '9') continue;
        LgFight x;
        x.when = atoll(c[0].c_str());
        x.map = c[1];
        x.opponent = c[2];
        x.shots = atoi(c[3].c_str());
        x.hits = atoi(c[4].c_str());
        x.dealt = atoi(c[5].c_str());
        x.taken = atoi(c[6].c_str());
        x.streak = atoi(c[7].c_str());
        x.mirror = float(atof(c[8].c_str()));
        x.anti = float(atof(c[9].c_str()));
        x.seconds = float(atof(c[10].c_str()));
        x.won = atoi(c[11].c_str());
        if (c.size() >= 18) {
            x.aimed = c[12] == "1";
            x.behind = float(atof(c[13].c_str()));
            x.high = float(atof(c[14].c_str()));
            x.react = atoi(c[15].c_str());
            x.demo = c[16];
            x.at = atoi(c[17].c_str());
        }
        if (c.size() >= 24) {
            x.theirHits = atoi(c[18].c_str());
            x.theirShots = float(atof(c[19].c_str()));
            x.turns = atoi(c[20].c_str());
            x.strafe = atoi(c[21].c_str());
            x.evenness = float(atof(c[22].c_str()));
            x.follow = float(atof(c[23].c_str()));
        }
        if (c.size() >= 25) x.steam = strtoull(c[24].c_str(), nullptr, 10);
        if (x.shots > 0 && x.hits >= 0 && x.hits <= x.shots) log_.push_back(x);
    }
}

void FightTracker::reset() {
    opponent_ = other_ = -1;
    now = last = {};
    lastEnd = -1000000;
    totalShots = totalHits = streak = 0;
    recent.clear();
    result_ = spray_ = otherHits_ = 0;
    mine_ = theirs_ = {};
    turnsSeen_ = answers_ = 0;
}

// Who it is gets noted at the start: by the end they may have left, and somebody else may have their place.
void FightTracker::meet(int client) {
    opponent_ = client;
    foeName_ = nameOf ? nameOf(client) : "";
    foe_ = steamOf ? steamOf(client) : 0;
}

std::vector<u64> FightTracker::accounts() const {
    std::map<std::string, u64> known;   // 1: several accounts had this name
    for (auto& x : log_)
        if (x.steam) {
            u64& k = known[lower(stripColors(x.opponent))];
            k = !k || k == x.steam ? x.steam : 1;
        }
    std::vector<u64> v;
    v.reserve(log_.size());
    for (auto& x : log_) {
        const auto k = x.steam ? known.end() : known.find(lower(stripColors(x.opponent)));
        v.push_back(x.steam ? x.steam : k != known.end() && k->second != 1 ? k->second : 0);
    }
    return v;
}

void FightTracker::death(int victim, int killer, int me) {
    if (victim == me) {
        if (opponent_ < 0 && killer >= 0 && killer != me) meet(killer);
        result_ = -1;
    } else if (killer == me && (victim == opponent_ || opponent_ < 0)) {
        if (opponent_ != victim) meet(victim);
        result_ = 1;
    } else if (victim == opponent_)
        result_ = 2;   // somebody else finished them
}

static int middle(std::vector<int> v) {
    if (v.empty()) return 0;
    std::nth_element(v.begin(), v.begin() + long(v.size() / 2), v.end());
    return v[v.size() / 2];
}

void FightTracker::dodging() {
    now.turns = int(mine_.gaps.size());
    now.strafe = middle(mine_.gaps);
    if (now.turns >= 4) {
        double sum = 0, sq = 0;
        for (int g : mine_.gaps) { sum += g; sq += double(g) * g; }
        const double n = double(now.turns), mean = sum / n;
        now.evenness = float(std::sqrt(std::max(sq / n - mean * mean, 0.0)) / mean);
        // turning at random falls into that window too, all the more often the more the other one turns
        const double chance = std::min(270.0 / std::max(middle(theirs_.gaps), 300), 0.9), share = turnsSeen_ ? double(answers_) / turnsSeen_ : 0;
        now.follow = float(std::clamp((share - chance) / (1 - chance), 0.0, 1.0));
    }
    mine_ = theirs_ = {};
    turnsSeen_ = answers_ = 0;
}

std::vector<std::string> dodgeAdvice(const LgFight& f) {
    std::vector<std::string> v;
    if (f.turns < 6) return v;
    if (f.strafe < 230)
        v.push_back(strf("You turn every %d ms. Strafes that short hardly move you, so the beam can stay where it is.", f.strafe));
    else if (f.strafe > 800)
        v.push_back(strf("You go the same way for %d ms at a time. That is long enough to track.", f.strafe));
    else
        v.push_back(strf("You turn every %d ms, a good length.", f.strafe));
    if (f.evenness < 0.35f)
        v.push_back("Your rhythm is even, so it can be learned. Mix short and long strafes.");
    else
        v.push_back("Your rhythm is hard to predict.");
    if (f.follow > 0.35f)
        v.push_back(strf("%.0f%% of your turns only answer your opponent's. Start more of them yourself.", 100 * double(f.follow)));
    return v;
}

void FightTracker::finish(int time, int result, bool record) {
    dodging();
    now.won = result == 2 ? 0 : result;
    now.seconds = float(time - start_) / 1000;
    now.when = i64(::time(nullptr));
    now.map = map;
    now.opponent = foeName_;
    now.steam = foe_;
    now.mirror = moveN_ ? float(mirrorN_) / float(moveN_) : 0;
    now.anti = moveN_ ? float(antiN_) / float(moveN_) : 0;
    now.demo = demo;
    now.at = start_;
    if (extra) extra(now);
    if (now.shots >= kMinShots) {
        last = now;
        lastEnd = time;
        if (record) {
            for (char& c : now.opponent) if (c == ',' || c == '\n' || c == '\r') c = ' ';
            log_.push_back(now);
            if (!path.empty()) {
                // Offload CSV disk append off the render thread so ending a fight never causes a 1-8 ms I/O hitch.
                saved();   // the one before; long done
                saving_ = std::async(std::launch::async, [p = path, line = row(now)] {
                    const bool fresh = !std::ifstream(p).good();
                    std::ofstream f(p, std::ios::app | std::ios::binary);
                    if (fresh) f << kHead;
                    f << line;
                });
            }
        }
    }
    opponent_ = other_ = -1;
    otherHits_ = 0;
    now = {};
    mirrorN_ = antiN_ = moveN_ = 0;
    streak = 0;
}

void FightTracker::step(const Step& s, bool record) {
    const int hits = std::min(s.hits, std::max(s.shots, 0));
    totalShots += s.shots;
    totalHits += hits;
    int best = 0;
    for (int i = 0; i < s.shots; i++) {
        const bool hit = i < hits;
        recent.push_back(hit);
        if (recent.size() > 40) recent.pop_front();
        streak = hit ? streak + 1 : 0;
        best = std::max(best, streak);
    }
    if (s.shots) {
        if (s.time - sprayAt_ > 500) spray_ = 0;
        if (opponent_ < 0) spray_ += s.shots;
        sprayAt_ = s.time;
    }

    // A fight starts with the first contact and belongs to one opponent; hitting somebody else for a while means it
    // moved on.
    const int contact = hits > 0 && s.target >= 0 ? s.target : s.taken > 0 ? s.attacker : -1;
    if (opponent_ >= 0 && hits > 0 && s.target >= 0 && s.target != opponent_) {
        otherHits_ = s.target == other_ ? otherHits_ + hits : hits;
        other_ = s.target;
        if (otherHits_ >= 4 && !result_) {
            int next = other_;
            finish(s.time, 0, record);
            meet(next);
            start_ = touch_ = s.time;
            spray_ = 0;
        }
    } else if (hits > 0)
        otherHits_ = 0;
    if (opponent_ < 0 && contact >= 0) {
        meet(contact);
        start_ = touch_ = s.time;
        now = {};
        now.shots = std::max(spray_ - s.shots, 0);
        spray_ = 0;
    }
    if (opponent_ < 0) { result_ = 0; return; }

    now.shots += s.shots;
    now.hits += hits;
    now.dealt += s.damage;
    now.taken += s.taken;
    now.theirHits += s.theirHits;
    now.theirShots += s.theirShots;
    now.streak = std::max(now.streak, best);
    if (s.shots || s.taken) touch_ = s.time;
    if (!start_) start_ = s.time;
    if (s.targetSeen && s.alive) {   // who moves with whom, seen across the line between the two players
        Vec3 d = s.targetPos - s.pos;
        d.z = 0;
        const float dist = normalizeInPlace(d);
        const Vec3 side{-d.y, d.x, 0};
        const float a = dot(s.vel, side), b = dot(s.targetVel, side);
        if (dist > 1 && dist < 900) {
            moveN_++;
            auto turn = [&](Side& w, float speed) {
                const int dir = speed > 110 ? 1 : speed < -110 ? -1 : 0;
                if (!dir || dir == w.dir) return false;
                const bool turned = w.dir != 0 && s.time - w.at < 4000;
                if (turned) w.gaps.push_back(s.time - w.at);
                w.dir = dir;
                w.at = s.time;
                return turned;
            };
            turn(theirs_, b);
            if (turn(mine_, a)) {
                turnsSeen_++;
                if (const int after = s.time - theirs_.at; after >= 80 && after <= 350) answers_++;
            }
            if (std::fabs(a) > 90 && std::fabs(b) > 90) (a > 0) == (b > 0) ? mirrorN_++ : antiN_++;
        }
    }
    if (result_) {
        int r = result_;
        result_ = 0;
        finish(s.time, r, record);
    } else if (s.time - touch_ > kQuietMs)
        finish(touch_, 0, record);
}
