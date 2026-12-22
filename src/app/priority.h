// Asks Windows to let the game go first while a match is on. All of it applies to this program only and ends with it.
#pragma once
#include "core/base.h"
#include <windows.h>

class Priority {
public:
    void start() {
        // once: never slow this program down to save power, and keep its timers exact even when covered by another
        // window
        struct { ULONG version, control, state; } t{1, 1 | 4, 0};
        SetProcessInformation(GetCurrentProcess(), PROCESS_INFORMATION_CLASS(4) /*ProcessPowerThrottling*/, &t,
            sizeof t);
        // The graphics card is shared too: with a video or a browser on a second screen, their drawing should wait and
        // not ours.
        if (HMODULE g = GetModuleHandleW(L"gdi32.dll"))
            if (auto f = reinterpret_cast<LONG (*)(HANDLE,
                int)>(reinterpret_cast<void*>(GetProcAddress(g, "D3DKMTSetProcessSchedulingPriorityClass"))))
                for (int c : {4, 3}) if (f(GetCurrentProcess(), c) == 0) { gpu = c; break; }
        logf("priority: graphics %s", gpu == 4 ? "high" : gpu == 3 ? "above normal" : "normal");
    }

    void playing(bool on) {
        if (on == on_) return;
        on_ = on;
        SetPriorityClass(GetCurrentProcess(), on ? HIGH_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);
    }

    int gpu = 2;
private:
    bool on_ = false;
};
