#include "core/base.h"
#include <cstdarg>
#include <mutex>
#include <windows.h>
#include <immintrin.h>

void (*g_logSink)(const char*) = nullptr;

std::string strf(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    va_list b;
    va_copy(b, a);
    int n = vsnprintf(nullptr, 0, fmt, a);
    va_end(a);
    std::string s(n > 0 ? size_t(n) : 0, '\0');
    if (n > 0) vsnprintf(s.data(), size_t(n) + 1, fmt, b);
    va_end(b);
    return s;
}

void logf(const char* fmt, ...) {
    static std::mutex m;
    char buf[2048];
    va_list a;
    va_start(a, fmt);
    vsnprintf(buf, sizeof buf, fmt, a);
    va_end(a);
    std::lock_guard l(m);
    fputs(buf, stdout);
    fputc('\n', stdout);
    fflush(stdout);
    if (g_logSink) g_logSink(buf);
}

std::string lower(std::string_view s) {
    std::string r(s);
    for (char& c : r) if (c >= 'A' && c <= 'Z') c += 32;
    return r;
}

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return false;
    }
    return true;
}

std::string infoValue(std::string_view s, std::string_view key) {
    size_t i = !s.empty() && s[0] == '\\' ? 1 : 0;
    while (i < s.size()) {
        size_t k = s.find('\\', i);
        if (k == s.npos) break;
        size_t v = s.find('\\', k + 1);
        if (v == s.npos) v = s.size();
        if (iequals(s.substr(i, k - i), key)) return std::string(s.substr(k + 1, v - k - 1));
        i = v + 1;
    }
    return {};
}

std::string stripColors(std::string_view s) {
    std::string r;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '^' && i + 1 < s.size() && s[i + 1] >= '0' && s[i + 1] <= '7') { i++; continue; }
        if (u8(s[i]) >= 32 || s[i] == '\n') r += s[i];
    }
    return r;
}

bool Lexer::next(std::string& out, bool sameLine) {
    out.clear();
    newline = false;
    for (;;) {
        while (p < e && u8(*p) <= 32) {
            if (*p == '\n') {
                if (sameLine) return false;
                newline = true;
            }
            p++;
        }
        if (p >= e) return false;
        if (p + 1 < e && p[0] == '/' && p[1] == '/') { skipLine(); continue; }
        if (p + 1 < e && p[0] == '/' && p[1] == '*') {
            p += 2;
            while (p + 1 < e && !(p[0] == '*' && p[1] == '/')) p++;
            p = std::min(p + 2, e);
            continue;
        }
        break;
    }
    if (*p == '"') {
        p++;
        while (p < e && *p != '"') out += *p++;
        if (p < e) p++;
        return true;
    }
    while (p < e && u8(*p) > 32) out += *p++;
    return true;
}

void Lexer::skipBlock() {
    std::string t;
    int d = 1;
    while (d > 0 && next(t)) {
        if (t == "{")
            d++;
        else if (t == "}")
            d--;
    }
}

static i64 qpcFreq() {
    static const i64 f = [] {
        LARGE_INTEGER q;
        QueryPerformanceFrequency(&q);
        return i64(q.QuadPart);
    }();
    return f;
}

i64 nowNs() {
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    const i64 f = qpcFreq(), s = c.QuadPart / f, r = c.QuadPart % f;
    return s * 1000000000LL + r * 1000000000LL / f;
}

void sleepUntilNs(i64 deadline) {
    // One high-resolution timer per thread: no global timeBeginPeriod, no 1 ms quantisation.
    static thread_local HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x2 /*HIGH_RESOLUTION*/,
        TIMER_ALL_ACCESS);
    constexpr i64 spin = 600000;   // leave the last 0.6 ms to a spin, the timer wakes up to ~0.5 ms late
    i64 left = deadline - nowNs();
    if (left > spin && timer) {
        LARGE_INTEGER due;
        due.QuadPart = -((left - spin) / 100);
        if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, INFINITE);
    }
    while (nowNs() < deadline) _mm_pause();
}
