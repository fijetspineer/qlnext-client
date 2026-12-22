#include <winsock2.h>
#include <windows.h>
// Shows Steam sign-in status and lists public servers. Sends no login and joins nothing.
#include "net/steam.h"

int main(int argc, char**) {
    Steam s;
    std::string why;
    bool ok = s.init(why);
    if (ok) {
        auto t = s.newTicket();
        logf("ok   Steam signed in, ticket of %zu bytes%s", t.ticket.size(),
            t.ticket.empty() ? " (none issued: does this account own Quake Live?)" : "");
        s.cancelTicket();
    } else
        logf("note %s", why.c_str());
    if (argc > 1) return 0;
    ServerBrowser b;
    b.steam = &s;
    b.refresh({});
    i64 t0 = nowNs();
    double first = 0;
    while (b.busy()) {
        Sleep(20);
        if (first == 0 && !b.list().empty()) first = nsToMs(nowNs() - t0);
    }
    logf("first server after %.0f ms, finished after %.1f s", first, nsToMs(nowNs() - t0) / 1000);
    auto l = b.list();
    std::sort(l.begin(), l.end(), [](auto& x, auto& y) { return x.humans() > y.humans(); });
    logf("browser: %s", b.status().c_str());
    int secure = 0;
    for (auto& x : l) secure += x.secure;
    logf("%d of %zu servers report VAC protection", secure, l.size());
    for (size_t i = 0; i < l.size() && i < 14; i++)
        logf("  %3d ms %2d/%-2d %-22s %-16s %s", l[i].ping, l[i].humans(), l[i].maxPlayers, l[i].address.c_str(),
            l[i].map.c_str(), stripColors(l[i].name).substr(0, 60).c_str());
}
