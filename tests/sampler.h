// A sampling profiler for the tests: looks a few thousand times a second at what one thread is doing and counts the
// places. Addresses are written to a file; addr2line turns them into function names (see docs/ANALYSIS.md).
#pragma once
#include "core/base.h"
#include <windows.h>
#include <atomic>
#include <map>
#include <thread>

class Sampler {
public:
    void start() {
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &main_, 0, FALSE,
            DUPLICATE_SAME_ACCESS);
        run_ = true;
        th_ = std::thread([this] {
            while (run_) {
                sleepUntilNs(nowNs() + 150000);
                if (!on) continue;
                CONTEXT c{};
                c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
                if (SuspendThread(main_) == DWORD(-1)) continue;
                const bool ok = GetThreadContext(main_, &c);
                u64 back = 0;
                if (ok && !own(c.Rip)) back = caller(c);
                ResumeThread(main_);
                if (ok) {
                    total++;
                    if (own(c.Rip))
                        at_[c.Rip]++;
                    else {
                        outside_++;
                        if (back) from_[back]++;
                    }
                }
            }
        });
    }

    void stop(const std::string& path) {
        run_ = false;
        th_.join();
        if (FILE* f = fopen(path.c_str(), "w")) {
            fprintf(f, "total %d outside %d base %llx\n", total, outside_, (unsigned long long)base());
            for (auto& [a, n] : at_) fprintf(f, "I %llx %d\n", (unsigned long long)a, n);
            for (auto& [a, n] : from_) fprintf(f, "O %llx %d\n", (unsigned long long)a, n);
            fclose(f);
        }
    }

    std::atomic<bool> on{false};
    int total = 0;
private:
    static u64 base() { return reinterpret_cast<u64>(GetModuleHandleW(nullptr)); }

    static bool own(u64 a) {
        static const u64 b = base(),
            e = b + reinterpret_cast<IMAGE_NT_HEADERS*>(b
            + reinterpret_cast<IMAGE_DOS_HEADER*>(b)->e_lfanew)->OptionalHeader.SizeOfImage;
        return a >= b && a < e;
    }

    static u64 caller(CONTEXT c) {   // inside the driver or Windows: which of our calls led there
        for (int i = 0; i < 48 && c.Rip; i++) {
            DWORD64 b = 0;
            PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &b, nullptr);
            if (!f) {
                c.Rip = *reinterpret_cast<u64*>(c.Rsp);
                c.Rsp += 8;
            } else {
                void* h = nullptr;
                DWORD64 e = 0;
                RtlVirtualUnwind(0, b, c.Rip, f, &c, &h, &e, nullptr);
            }
            if (own(c.Rip)) return c.Rip;
        }
        return 0;
    }

    HANDLE main_ = nullptr;
    std::thread th_;
    std::atomic<bool> run_{false};
    std::map<u64, int> at_, from_;
    int outside_ = 0;
};
