// The server's weapon rules (the same movement code) behind a delay, against both ways of choosing: it must never end with
// empty hands and a trigger that does nothing.
#include "game/weapon_choice.h"
#include <cstdio>
#include <deque>

static int oldRule(const PlayerState& p, int chosen, bool fresh) { return fresh || !chosen ? p.weapon : chosen; }

// Weapons are taken and given without a spawn, or with one, at a random moment. Returns how many runs end unable to fire.
template <class Rule> static int stuck(Rule rule, int* wrongGun) {
    int bad = 0;
    for (u32 seed = 1; seed <= 4000; seed++) {
        u32 rng = seed * 2654435761u;
        auto pick = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 16) % u32(n)); };
        PmoveSettings base{};
        Pmove pm;
        PlayerState s{};
        s.stats[STAT_HEALTH] = 100;
        s.stats[STAT_WEAPONS] = 1 << 1 | 1 << 8 | 1 << 6;
        s.weapon = 8;
        for (auto& a : s.ammo) a = -1;
        s.commandTime = 1000;
        s.gravity = 800;
        s.speed = 320;
        s.persistant[PERS_SPAWN_COUNT] = 1;
        std::deque<PlayerState> down;
        std::deque<int> up;
        const int delay = 2 + pick(12), takeAt = 40 + pick(60), swapAt = takeAt - pick(30), spawn = pick(2);
        int chosen = 0, last = -1, shots = 0;
        for (int i = 0; i < 400; i++) {
            down.push_back(s);
            if (int(down.size()) > delay) {
                const PlayerState& p = down.front();
                chosen = rule(p, chosen, p.persistant[PERS_SPAWN_COUNT] != last);
                last = p.persistant[PERS_SPAWN_COUNT];
                if (i == swapAt && hasWeapon(p, 6)) chosen = 6;   // the player changes weapon just before
                down.pop_front();
            }
            up.push_back(chosen);
            if (i == takeAt) {
                s.stats[STAT_WEAPONS] = 1 << 1 | 1 << 2;
                s.weapon = 2;   // the server picks one itself both times; a change that is under way goes on without a spawn
                if (spawn) { s.persistant[PERS_SPAWN_COUNT]++; s.weaponstate = s.weaponTime = 0; }
            }
            if (int(up.size()) <= delay) continue;
            pm.ps = &s;
            pm.base = &base;
            pm.trace = [](Trace& t, Vec3, Vec3 b, Vec3, Vec3, int, u32) { t = Trace{}; t.fraction = 1; t.endpos = b; };
            pm.contents = [](Vec3) { return 0; };
            pm.cmd = Usercmd{};
            pm.cmd.serverTime = s.commandTime + 8;
            pm.cmd.weapon = u8(up.front());
            pm.cmd.buttons = i % 100 < 90 ? BUTTON_ATTACK : 0;
            up.pop_front();
            pm.numEvents = 0;
            pm.run();
            if (i > 300) for (int k = 0; k < pm.numEvents; k++) shots += pm.events[size_t(k)] == EV_FIRE;
        }
        bad += !shots;
        *wrongGun += chosen != s.weapon;
    }
    return bad;
}

int main() {
    int a = 0, b = 0;
    const int was = stuck(oldRule, &a), now = stuck(settleWeapon, &b);
    printf("     the old rule cannot fire in %d of 4000 runs, and shows no shots in %d\n", was, a);
    printf("%s the new rule cannot fire in %d\n", now ? "FAIL" : "ok  ", now);
    printf("%s what is asked for and what is in the hand agree in the end\n", b ? "FAIL" : "ok  ");
    printf("%s the test reproduces the bug\n", was ? "ok  " : "FAIL");
    return now || b || !was;
}
