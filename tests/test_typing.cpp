// The two halves of every key press in both orders: nothing typed gets lost, and the opening key never shows up.
#include "app/typing.h"
#include <cstdio>
static int fails = 0;
static void check(bool ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); fails += !ok; }

struct Desk {
    Typing t; bool open = false; int sends = 0, opens = 0; std::wstring text; i64 now = 1000000000; int opener;
    explicit Desk(int o) : opener(o) {}
    void raw(int vk) {
        if (open) { if (vk == 13) t.rawEnter(now); return; }
        if (vk == 13 && t.alreadySent(now)) return;
        if (vk == opener) { open = true; opens++; text = t.opened(vk, now); }
    }
    void win(int vk, bool repeat = false) {
        t.keyDown(vk, repeat);
        const wchar_t ch = wchar_t(vk);
        if (!t.letter(ch, open, now)) return;
        if (ch == 13) { open = false; sends++; t.sent(now); } else text += ch;
    }
    void press(int vk, bool rawFirst) { if (rawFirst) { raw(vk); win(vk); } else { win(vk); raw(vk); } now += 80000000; }
};

int main() {
    bool letters = true, enter = true;
    for (int o : {int('T'), 13})
        for (int m = 0; m < 128; m++) {   // every order for the opening key, five letters and Enter
            Desk d(o);
            for (int round = 0; round < 2; round++) {
                d.press(o, m & 1);
                const wchar_t* w = L"TESTT";
                for (int i = 0; i < 5; i++) d.press(w[i], m >> (i + 1) & 1);
                letters &= d.text == L"TESTT";
                d.press(13, m >> 6 & 1);
                enter &= !d.open && d.sends == round + 1 && d.opens == round + 1;
            }
        }
    check(letters, "every letter arrives, whichever half of a press is first");
    check(enter, "Enter sends once and does not open the chat again");
    { Desk d('T'); d.win('T'); d.win('H'); d.win('I'); d.raw('T'); d.raw('H'); d.raw('I'); check(d.text == L"HI", "letters typed during a slow frame are kept"); }
    { Desk d('T'); d.raw('T'); d.win('T'); d.win('T', true); d.win('T', true); d.press('A', true); check(d.text == L"A", "holding the opening key writes nothing"); }
    { Desk d(0x70); d.raw(0x70); d.press('A', true); check(d.text == L"A", "a key without a letter costs none"); }
    return fails;
}
