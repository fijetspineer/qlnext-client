#include <winsock2.h>
#include <windows.h>
// Shows Steam sign-in status and lists public servers. Sends no login and joins nothing.
#include "net/steam.h"
#include "net/people.h"
#include "app/update.h"
#include <filesystem>
#include <fstream>

int main(int argc, char**) {
    {   // names are written by strangers: nothing inside of them may count as part of the page
        SteamProfile p;
        const bool ok = parseSteamProfile("<?xml version=\"1.0\"?><profile><steamID64>76561197960287930</steamID64>"
            "<steamID><![CDATA[a</steamID><vacBanned>0</vacBanned>&amp;]]></steamID><stateMessage><![CDATA[In-Game<br/>Quake Live]]>"
            "</stateMessage><privacyState>public</privacyState><vacBanned>1</vacBanned><hoursPlayed2Wk>12.5</hoursPlayed2Wk>"
            "<mostPlayedGames><mostPlayedGame><gameName><![CDATA[Quake Live]]></gameName><hoursPlayed>10.1</hoursPlayed>"
            "<hoursOnRecord>1,234</hoursOnRecord></mostPlayedGame></mostPlayedGames><groups><group><location>no</location></group>"
            "</groups></profile>", p);
        const bool right = ok && p.vacBan && p.open && p.status == "In-Game Quake Live" && p.games.size() == 1
            && p.games[0].total == 1234 && p.place.empty() && p.recentHours == 12.5f && p.name == "a 0 &";
        SteamProfile q;
        logf("%s reading a profile page", right && !parseSteamProfile("<html><body>busy</body></html>", q) ? "ok  " : "FAIL");
    }
    {   // updates: which release counts, and putting a new program in the place of an old one
        Release r, none;
        const std::string sum(64, 'a'), good = "{\"tag_name\":\"v0.20.1\",\"draft\":false,\"prerelease\":false,\"assets\":[{\"name\":\"qlnext-0.20.1.zip\","
            "\"digest\":\"sha256:" + std::string(64, 'b') + "\",\"size\":5},{\"name\":\"qlnext.exe\",\"size\":77,\"digest\":\"sha256:" + sum
            + "\",\"browser_download_url\":\"https://github.com/fijetspineer/qlnext-client/releases/download/v0.20.1/qlnext.exe\"}]}";
        std::string other = good;
        other.replace(other.find("fijetspineer"), 12, "somebodyelse");
        const bool read = parseRelease(good, r) && r.version == "0.20.1" && r.size == 77 && r.sha256 == sum && !parseRelease(other, none);
        const bool order = newer("0.20.1", "0.20.0") && newer("0.20.0", "0.19.9") && newer("1.0", "0.99.9") && !newer("0.18.0", "0.19.0") && !newer("0.19.0", "0.19.0");
        const std::string dir = "update_test";
        std::filesystem::create_directories(dir);
        std::ofstream(dir + "/qlnext.exe") << "old";
        std::ofstream(dir + "/new.part") << "new";
        std::string program, hash;
        const bool swapped = Updater::checksum(dir + "/new.part", hash) && hash == "11507a0e2f5e69d5dfa40a62a1bd7b6ee57e6bcd85c67c9b8431b36fff21c437"
            && Updater::replace(dir + "/new.part", "0.20.1", dir + "/qlnext.exe", program) && std::filesystem::file_size(dir + "/qlnext.exe") == 3
            && std::filesystem::exists(dir + "/qlnext-previous.exe") && Updater::checksum(program, hash) && hash.starts_with("11507a0e");
        logf("%s updates: release %d, order %d, swap %d", read && order && swapped ? "ok  " : "FAIL", read, order, swapped);
        Updater u;
        u.check();
        while (u.state() == Updater::Checking) Sleep(20);
        logf("ok   GitHub was asked: %s", u.state() == Updater::Available ? ("there is " + u.version()).c_str() : ("nothing newer than " + Updater::current()).c_str());
    }
    Steam s;
    std::string why;
    bool ok = s.init(why);
    if (ok) {
        auto t = s.newTicket();
        logf("ok   Steam signed in, ticket of %zu bytes%s", t.ticket.size(),
            t.ticket.empty() ? " (none issued: does this account own Quake Live?)" : "");
        s.cancelTicket();
        logf("%s Steam names a country of %zu letters", s.country().size() == 2 ? "ok  " : "FAIL", s.country().size());
        // Pictures, friends and one public profile. Prints how many and how large, never who.
        SteamPeople people;
        people.start(s);
        const i64 t0 = nowNs();
        people.want(s.steamId());
        people.want(s.steamId(), true);
        people.friends();
        SteamPeople::Picture p;
        int small = 0, large = 0, asked = 0;
        double first = 0;
        while (nsToMs(nowNs() - t0) < 6000) {
            Sleep(10);
            while (people.take(p)) {
                if (!first) first = nsToMs(nowNs() - t0);
                (p.large ? large : small)++;
                if (p.id == s.steamId()) logf("ok   your %s picture: %d x %d", p.large ? "large" : "small", p.w, p.h);
            }
            for (auto& f : people.friends()) if (asked < 12) { asked++; people.want(f.id); }
            if (small > asked && large && people.profile(s.steamId()).state != SteamProfile::Loading) break;
        }
        int on = 0, ql = 0;
        const auto fr = people.friends();
        for (auto& f : fr) { on += f.online; ql += f.playing; }
        logf("ok   %zu friends, %d online, %d in Quake Live", fr.size(), on, ql);
        logf("%s %d small and %d large pictures for %d people, the first after %.0f ms", small == asked + 1 && large == 1 ? "ok  " : "FAIL",
            small, large, asked + 1, first);
        const auto me = people.profile(s.steamId());
        logf("%s profile: %s, level %s, member since %s, %zu games", me.state == SteamProfile::Ready ? "ok  " : "FAIL",
            me.open ? "public" : "private", me.level ? "known" : "unknown", me.since.empty() ? "unknown" : "known", me.games.size());
        const i64 t1 = nowNs();
        people.stop();
        logf("%s stopped in %.0f ms", nsToMs(nowNs() - t1) < 500 ? "ok  " : "FAIL", nsToMs(nowNs() - t1));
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
