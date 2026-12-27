// When to read your hand for the next picture. While the card draws one picture the next is being prepared, and the driver lets
// finished ones pile up: then what you see is a whole picture older than it has to be. So the next one starts only as early as it
// must to arrive before the card gets free. After a picture is done the driver takes nothing new for a while, so "before" matters:
// one that comes a moment too late costs far more than one that waits a little. All times are milliseconds on our clock.
#pragma once
#include "core/base.h"
#include <algorithm>

struct Pacer {
    double card = 0;   // what a picture takes on the card
    double lately[4] = {};   // the same for the last ones
    double lead = 0.15;   // how long before the card gets free, as far as we can tell, the next one is sent
    double between = 0.02;   // what the card needs from one picture to the next at best
    double before = 0.01;   // from reading your hand to sending the first part of a picture
    double end = 0;   // when the last picture that is known to be finished was
    u32 last = 0;   // and which one that is

    static constexpr double kNeed = 0.1;   // with this much left the driver has passed it on; 0.08 on an RTX 4070 SUPER
    bool always = false;   // or else only where a picture takes long enough for it to matter; measuring costs a little as well
    bool long_ = false;
    bool on() const { return always || long_; }

    // Picture n was drawn from a to b, its first part had been sent at `sent`. waited: we held it back.
    void finished(u32 n, double a, double b, double sent, bool waited) {
        const double took = b - a;
        card = card <= 0 || took > card * 4 ? took : card + (took - card) * 0.1;
        lately[n & 3] = took;
        long_ = card > (long_ ? 0.16 : 0.2);
        if (last && n == last + 1) {
            const double still = std::max(a - end, 0.0), step = 0.01 + 0.03 * card;
            between = still < between ? still : between + (still - between) * 0.002;
            // How long the card stood still says little: every refresh of the screen gets in its way too. But whoever was sent
            // early enough was not the reason, and all but about one in a hundred shall be.
            if (end - sent >= kNeed) lead -= step * 0.01;
            else if (waited) lead += step;
            lead = std::clamp(lead, 0.05, std::max(card, 0.2));
        }
        end = b;
        last = n;
    }

    // The earliest time that makes sense for picture n, the one before it having been sent at `sent`; 0: at once.
    double start(u32 n, double sent) const {
        const int queued = int(n - 1 - last);
        if (!on() || !last || queued <= 0 || queued > 3) return 0;   // the card has nothing to do, or it is not known well enough
        const double least = std::min({card, lately[0], lately[1], lately[2], lately[3]});
        return std::max(end + queued * (least + between), sent + least) - lead - before;
    }
};
