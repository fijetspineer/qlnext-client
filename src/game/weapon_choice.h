// Which weapon to ask the server for. It ignores a request for one you do not have, and when such a request is standing at the
// moment a change finishes, it leaves you with no weapon at all (qagame 0x10031920). It never gets out of that by itself: the
// trigger does nothing until the next spawn. It also hands out and takes away weapons without a spawn, at round starts for one.
// So the choice always has to be a weapon you really have.
#pragma once
#include "game/pmove.h"

inline bool hasWeapon(const PlayerState& p, int w) { return w > 0 && w < 16 && (p.stats[STAT_WEAPONS] & (1 << w)); }

// fresh: a new life, or somebody else's view just ended; then the server's own pick counts.
inline int settleWeapon(const PlayerState& p, int chosen, bool fresh) {
    const bool playing = p.pm_type == PM_NORMAL && p.stats[STAT_HEALTH] > 0 && !(p.pm_flags & PMF_FOLLOW);
    if (!playing) return fresh || !chosen ? p.weapon : chosen;
    if (fresh && hasWeapon(p, p.weapon)) return p.weapon;
    if (hasWeapon(p, chosen)) return chosen;
    if (hasWeapon(p, p.weapon)) return p.weapon;
    for (const bool loaded : {true, false})   // empty hands: the best there is
        for (int w : {6, 5, 7, 8, 14, 3, 13, 11, 4, 12, 9, 2, 10, 1})
            if (hasWeapon(p, w) && (!loaded || w == 1 || p.ammo[w])) return w;
    return p.weapon;
}
