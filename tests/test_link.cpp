// What people type and paste: addresses with everything around them, and text in any language on its way to the server.
#include "net/live.h"
#include <cstdio>
static int fails = 0;
static void check(bool ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); fails += !ok; }

int main() {
    huffmanInit();
    struct { const char *text, *address, *password; } good[] = {
        {"1.2.3.4:27960", "1.2.3.4:27960", ""},
        {" 1.2.3.4 ", "1.2.3.4", ""},
        {"play.example.com:27961", "play.example.com:27961", ""},
        {"/connect 1.2.3.4:27960", "1.2.3.4:27960", ""},
        {"connect 1.2.3.4:27960; password Abc-1", "1.2.3.4:27960", "Abc-1"},
        {"/connect 1.2.3.4:27960;password \"x y\"", "1.2.3.4:27960", "x"},
        {"password abc;connect 1.2.3.4:27960", "1.2.3.4:27960", "abc"},
        {"`steam://connect/1.2.3.4:27960/abc`", "1.2.3.4:27960", "abc"},
        {"steam://connect/1.2.3.4:27960 come", "1.2.3.4:27960", ""}
    };
    for (auto& g : good) {
        std::string at, pw;
        check(serverLink(g.text, at, pw) && at == g.address && pw == g.password, g.text);
    }
    for (const char* bad : {"", "vampiric lg", "thunderstruck", "connect", "1.2.3.4:abc", "a;b.c"}) {
        std::string at, pw;
        check(!serverLink(bad, at, pw), *bad ? bad : "nothing");
    }
    const std::string said = "say \"sch\xc3\xb6n, \xd0\xbf\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82\"";
    Msg m;
    m.beginWrite(1024);
    m.writeString(said + " 5%");
    Msg r;
    r.beginReadCopy(m.data, m.curSize);
    check(r.readString() == said + " 5.", "text in other languages arrives as it was typed");
    return fails;
}
