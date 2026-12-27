// Which processor core draws. After every picture the graphics driver works for a while on one core, and always the same one: on a
// Ryzen 5 7600X at 8,000 pictures a second that is two thirds of its time. Windows still puts the game there now and then, or a
// thread of ours next to it, and then both have to wait. So in a match the drawing thread stays on one quiet core, everything else
// we have stays off that one and off the driver's, and nothing is changed for other programs. Where the driver works differs from
// computer to computer, so it is measured.
#pragma once
#include "core/base.h"
#include <windows.h>
#include <array>
#include <vector>

class Cores {
public:
    ~Cores() { release(); }

    void frame(bool playing) {   // from the drawing thread, once a frame
        if (!playing) { if (state_ != Off) release(); return; }
        const i64 now = nowNs();
        if (state_ == Off) {
            if (cpus_.empty() && !topology()) { state_ = Never; return; }
            state_ = Looking;
            since_ = now;
            visits_.fill(0);
            sample(before_);
            return;
        }
        if (state_ == Never) return;
        if (state_ == Looking) visits_[GetCurrentProcessorNumber() & 63]++;
        if (now - since_ < (state_ == Looking ? 1500000000LL : 5000000000LL)) return;
        std::vector<Times> after;
        sample(after);
        const double wall = double(now - since_) / 100;   // in the units of Windows, 100 ns
        std::vector<double> busy(cores_, 0.0);   // with interrupts, by core
        for (size_t i = 0; i < cpus_.size() && i < after.size() && i < before_.size(); i++)
            busy[cpus_[i].core] += double(after[i].dpc.QuadPart - before_[i].dpc.QuadPart + after[i].interrupt.QuadPart - before_[i].interrupt.QuadPart) / wall;
        before_ = after;
        since_ = now;
        size_t most = 0;
        for (size_t c = 1; c < cores_; c++) if (busy[c] > busy[most]) most = c;
        if (state_ == Settled) {   // look again when the driver has moved to where we are
            if (busy[mine] > 0.04) release();
            return;
        }
        if (busy[most] < 0.04) { visits_.fill(0); return; }   // too few pictures for it to matter, or to tell
        std::vector<int> been(cores_, 0);
        for (size_t i = 0; i < cpus_.size(); i++) been[cpus_[i].core] += visits_[i];
        int best = -1;
        for (size_t c = 0; c < cores_; c++)   // where Windows liked to put us: it knows which cores are fast
            if (c != most && busy[c] < 0.04 && fast_[c] && (best < 0 || been[c] > been[size_t(best)])) best = int(c);
        if (best < 0) return;
        mine = size_t(best);
        std::vector<ULONG> us, rest;
        for (auto& c : cpus_) if (c.core == mine) us.push_back(c.id); else if (c.core != most) rest.push_back(c.id);
        SetThreadSelectedCpuSets(GetCurrentThread(), us.data(), ULONG(us.size()));
        SetProcessDefaultCpuSets(GetCurrentProcess(), rest.data(), ULONG(rest.size()));
        thread_ = GetCurrentThreadId();
        state_ = Settled;
        logf("cores: drawing on %zu, the graphics driver keeps %zu busy (%.0f%%)", mine, most, busy[most] * 100);
    }

    void release() {
        if (state_ == Settled) {
            if (HANDLE t = thread_ == GetCurrentThreadId() ? GetCurrentThread() : nullptr) SetThreadSelectedCpuSets(t, nullptr, 0);
            SetProcessDefaultCpuSets(GetCurrentProcess(), nullptr, 0);
        }
        if (state_ != Never) state_ = Off;
    }

    size_t mine = 0;
private:
    struct Cpu { ULONG id; size_t core; };
    struct Times { LARGE_INTEGER idle, kernel, user, dpc, interrupt; ULONG interrupts; };
    enum { Off, Looking, Settled, Never } state_ = Off;
    std::vector<Cpu> cpus_;   // by the number of the logical processor
    std::vector<bool> fast_;   // by core
    size_t cores_ = 0;
    std::vector<Times> before_;
    std::array<int, 64> visits_{};
    i64 since_ = 0;
    DWORD thread_ = 0;

    bool topology() {
        ULONG n = 0;
        GetSystemCpuSetInformation(nullptr, 0, &n, GetCurrentProcess(), 0);
        std::vector<u8> b(n);
        if (!n || !GetSystemCpuSetInformation(reinterpret_cast<SYSTEM_CPU_SET_INFORMATION*>(b.data()), n, &n, GetCurrentProcess(), 0)) return false;
        std::vector<SYSTEM_CPU_SET_INFORMATION> all;
        for (ULONG i = 0; i + sizeof(SYSTEM_CPU_SET_INFORMATION) <= n;) {
            all.push_back(*reinterpret_cast<SYSTEM_CPU_SET_INFORMATION*>(&b[i]));
            i += std::max(all.back().Size, ULONG(8));
        }
        if (all.size() > 64) return false;
        std::vector<int> names;
        int top = 0;
        cpus_.resize(all.size());
        for (auto& q : all) {
            if (q.CpuSet.Group || q.CpuSet.LogicalProcessorIndex >= all.size()) { cpus_.clear(); return false; }
            size_t c = 0;
            while (c < names.size() && names[c] != q.CpuSet.CoreIndex) c++;
            if (c == names.size()) names.push_back(q.CpuSet.CoreIndex);
            cpus_[q.CpuSet.LogicalProcessorIndex] = {q.CpuSet.Id, c};
            top = std::max(top, int(q.CpuSet.EfficiencyClass));
        }
        cores_ = names.size();
        fast_.assign(cores_, false);
        for (auto& q : all) if (q.CpuSet.EfficiencyClass == top) fast_[cpus_[q.CpuSet.LogicalProcessorIndex].core] = true;
        if (cores_ >= 4) return true;   // two of them for the rest of the program
        cpus_.clear();
        return false;
    }

    void sample(std::vector<Times>& to) const {
        static const auto ask = reinterpret_cast<LONG (WINAPI*)(int, void*, ULONG, ULONG*)>(reinterpret_cast<void*>(
            GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation")));
        to.assign(cpus_.size(), {});
        ULONG got = 0;
        if (!ask || ask(8 /*times of every processor*/, to.data(), ULONG(to.size() * sizeof(Times)), &got)) to.clear();
    }
};
