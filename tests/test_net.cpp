// Decodes real retail demos end to end, and round-trips the encoder.
//   test_net <demo-folder> [--cs]      --cs also prints the non-empty configstrings of the first demo
#include "net/protocol.h"
#include <filesystem>
#include <fstream>
#include <map>
namespace fs = std::filesystem;

struct Sink : MessageSink {
    ServerMessageParser* p;
    int gamestates = 0, commands = 0, snaps = 0, ents = 0, badTime = 0, badPos = 0, lastTime = 0;
    std::map<int, int> dt;
    void onGamestate() override { gamestates++; lastTime = 0; }
    void onServerCommand(int, const std::string&) override { commands++; }

    void onSnapshot(const Snapshot& s) override {
        snaps++;
        ents += int(s.entities.size());
        if (lastTime) {
            if (s.serverTime < lastTime)
                badTime++;
            else
                dt[s.serverTime - lastTime]++;
        }
        lastTime = s.serverTime;
        for (int i = 0; i < 3; i++) if (!(std::fabs(s.ps.origin[i]) < 65536)) { badPos++; break; }
        for (size_t i = 1; i < s.entities.size(); i++) if (s.entities[i].number <= s.entities[i - 1].number) badPos++;
    }
};

int main(int argc, char** argv) {
    if (argc < 2) { puts("usage: test_net <demo-folder> [--cs]"); return 2; }
    i64 t0 = nowNs();
    huffmanInit();
    logf("huffman tables built in %.1f ms", nsToMs(nowNs() - t0));
    int fails = 0, totalMsgs = 0;
    i64 parseNs = 0;
    bool dump = argc > 2;
    for (auto& f : fs::directory_iterator(argv[1])) {
        if (f.path().extension() != ".dm_91") continue;
        std::ifstream in(f.path(), std::ios::binary);
        std::vector<u8> d((std::istreambuf_iterator<char>(in)), {});
        d.resize(d.size() + 8);
        ServerMessageParser p;
        Sink s;
        s.p = &p;
        size_t o = 0;
        int n = 0, slack = 0;
        std::string err;
        i64 a = nowNs();
        while (o + 8 <= d.size() - 8) {
            i32 seq, len;
            memcpy(&seq, &d[o], 4);
            memcpy(&len, &d[o + 4], 4);
            o += 8;
            if (len == -1) break;
            Msg m;
            m.beginRead(&d[o], len);
            if (!p.parse(m, seq, s)) { err = strf("message %d (seq %d): %s", n, seq, p.error.c_str()); break; }
            slack = std::max(slack, len - ((m.bit + 7) >> 3));   // unread bytes left after svc_EOF
            o += size_t(len);
            n++;
        }
        parseNs += nowNs() - a;
        totalMsgs += n;
        std::string hist;
        for (auto& [k, v] : s.dt) if (v > s.snaps / 50) hist += strf(" %dms:%d", k, v);
        bool ok = err.empty() && !s.badTime && !s.badPos && slack <= 1;
        fails += !ok;
        logf("%s %-34.34s msgs=%-6d snaps=%-6d cmds=%-5d ents/snap=%-3d slack=%d intervals:%s %s", ok ? "ok  " : "FAIL",
            f.path().filename().string().c_str(), n, s.snaps, s.commands, s.snaps ? s.ents / s.snaps : 0, slack,
            hist.c_str(), err.c_str());
        if (dump) {
            dump = false;
            for (int i = 0; i < kMaxConfigstrings; i++)
                if (!p.gs.cs[size_t(i)].empty()) logf("  cs %4d %.220s", i, p.gs.cs[size_t(i)].c_str());
        }
    }
    logf("%d messages in %.1f ms = %.2f us each", totalMsgs, nsToMs(parseNs),
        totalMsgs ? double(parseNs) / 1000 / totalMsgs : 0);

    // Encoder round trip through our own reader.
    Msg w;
    w.beginWrite(4096);
    u32 rng = 12345;
    std::vector<std::pair<int, int>> v;
    auto rnd = [&] {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    };
    for (int i = 0; i < 900; i++) {
        int bits = int(rnd() % 32) + 1;
        int x = int(rnd()) & (bits == 32 ? -1 : (1 << bits) - 1);
        v.push_back({bits, x});
        w.writeBits(x, bits);
    }
    Msg r;
    r.beginRead(w.data, w.curSize);
    int bad = 0;
    for (auto [b, x] : v) if (r.readBits(b) != x) bad++;
    logf("%s encoder round trip: %d mismatches", bad ? "FAIL" : "ok  ", bad);
    fails += bad != 0;

    // Reliable-command hash must match retail QL MSG_HashKey (0x4c9160) on UTF-8 bytes and negative signed shifts.
    const std::string utf8Cmd = "print \"^6\xe2\x97\x84\xe2\x96\xa0\xe2\x96\xa0\xe2\x96\xa0\xe2\x96\xa0\xe2\x96\xa0\xe2\x96\xa0\xe2\x96\xa0\xe2\x96\xa0";
    const u32 gotUtf8 = hashReliable(utf8Cmd, 32), wantUtf8 = 0xfffda57cu;
    const u32 gotAscii = hashReliable("print \"^4sudarik007^7 connected\n\"", 32), wantAscii = 0x0005c368u;
    const bool hashOk = gotUtf8 == wantUtf8 && gotAscii == wantAscii;
    logf("%s hashReliable: utf8=%08x (want %08x) ascii=%08x (want %08x)", hashOk ? "ok  " : "FAIL",
        gotUtf8, wantUtf8, gotAscii, wantAscii);
    fails += !hashOk;
    logf(fails ? "NET: %d FAILED" : "NET: all passed", fails);
    return fails != 0;
}
