#include "core/fs.h"
#include <windows.h>
#include <objbase.h>
#include <filesystem>
#include <fstream>
namespace stdfs = std::filesystem;

// ---- DEFLATE ----------------------------------------------------------------------------
namespace {
    struct Huff {
        static constexpr int kFast = 10;
        u16 fast[1 << kFast];
        u16 count[16], symbol[288];

        bool build(const u8* len, int n) {
            memset(count, 0, sizeof count);
            for (int i = 0; i < n; i++) count[len[i]]++;
            count[0] = 0;
            int left = 1;
            for (int i = 1; i < 16; i++) {
                left = left * 2 - count[i];
                if (left < 0) return false;
            }
            u16 offs[16];
            offs[1] = 0;
            for (int i = 1; i < 15; i++) offs[i + 1] = u16(offs[i] + count[i]);
            for (int i = 0; i < n; i++) if (len[i]) symbol[offs[len[i]]++] = u16(i);
            memset(fast, 0, sizeof fast);
            int code = 0, idx = 0;
            for (int l = 1; l <= kFast; l++) {
                for (int k = 0; k < count[l]; k++, code++, idx++) {
                    int rev = 0;
                    for (int b = 0; b < l; b++) if (code & (1 << b)) rev |= 1 << (l - 1 - b);
                    for (int j = rev; j < (1 << kFast); j += 1 << l) fast[j] = u16((symbol[idx] << 4) | l);
                }
                code <<= 1;
            }
            return true;
        }
    };
    struct BitIn {
        const u8 *p, *e;
        u64 buf = 0;
        int n = 0;
        bool bad = false;

        void refill() {
            if (e - p >= 8) {
                u64 v;
                memcpy(&v, p, 8);
                buf |= v << n;
                int k = (63 - n) >> 3;
                p += k;
                n += k * 8;
            } else
                while (n <= 56 && p < e) { buf |= u64(*p++) << n; n += 8; }
        }

        u32 get(int c) {
            if (n < c) {
                refill();
                if (n < c) { bad = true; return 0; }
            }
            u32 v = u32(buf & ((1ull << c) - 1));
            buf >>= c;
            n -= c;
            return v;
        }

        int sym(const Huff& h) {
            if (n < 15) refill();
            if (u16 f = h.fast[buf & ((1 << Huff::kFast) - 1)]) {
                int l = f & 15;
                if (l > n) { bad = true; return 0; }
                buf >>= l;
                n -= l;
                return f >> 4;
            }
            int code = 0, first = 0, index = 0;
            for (int l = 1; l < 16; l++) {
                if (n < 1) { bad = true; return 0; }
                code |= int(buf & 1);
                buf >>= 1;
                n--;
                int c = h.count[l];
                if (code - c < first) return h.symbol[index + (code - first)];
                index += c;
                first = (first + c) << 1;
                code <<= 1;
            }
            bad = true;
            return 0;
        }
    };
    const u16 kLenBase[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    const u8 kLenExtra[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    const u16 kDistBase[] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097,
        6145, 8193, 12289, 16385, 24577
    };
    const u8 kDistExtra[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
}

bool inflateRaw(const u8* in, size_t inSize, u8* out, size_t outSize) {
    BitIn b{in, in + inSize};
    u8 *o = out, *oe = out + outSize;
    Huff lit, dist;
    for (int last = 0; !last;) {
        last = int(b.get(1));
        int type = int(b.get(2));
        if (b.bad) return false;
        if (type == 0) {
            b.get(b.n & 7);
            u32 len = b.get(16), inv = b.get(16);
            if (b.bad || (len ^ 0xffff) != inv || o + len > oe) return false;
            while (len && b.n >= 8) { *o++ = u8(b.get(8)); len--; }
            if (len) {
                b.buf = 0;
                b.n = 0;
                if (b.p + len > b.e) return false;
                memcpy(o, b.p, len);
                o += len;
                b.p += len;
            }
            continue;
        }
        if (type == 3) return false;
        u8 lens[320] = {};
        if (type == 1) {
            int i = 0;
            for (; i < 144; i++) lens[i] = 8;
            for (; i < 256; i++) lens[i] = 9;
            for (; i < 280; i++) lens[i] = 7;
            for (; i < 288; i++) lens[i] = 8;
            lit.build(lens, 288);
            for (i = 0; i < 30; i++) lens[i] = 5;
            dist.build(lens, 30);
        } else {
            int nl = int(b.get(5)) + 257, nd = int(b.get(5)) + 1, nc = int(b.get(4)) + 4;
            static const u8 order[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            u8 cl[19] = {};
            for (int i = 0; i < nc; i++) cl[order[i]] = u8(b.get(3));
            Huff ch;
            if (!ch.build(cl, 19)) return false;
            for (int i = 0; i < nl + nd;) {
                int s = b.sym(ch);
                if (b.bad) return false;
                if (s < 16) { lens[i++] = u8(s); continue; }
                int rep, v = 0;
                if (s == 16) {
                    if (!i) return false;
                    v = lens[i - 1];
                    rep = 3 + int(b.get(2));
                } else
                    rep = s == 17 ? 3 + int(b.get(3)) : 11 + int(b.get(7));
                if (i + rep > nl + nd) return false;
                while (rep--) lens[i++] = u8(v);
            }
            if (!lit.build(lens, nl) || !dist.build(lens + nl, nd)) return false;
        }
        for (;;) {
            int s = b.sym(lit);
            if (b.bad) return false;
            if (s < 256) {
                if (o >= oe) return false;
                *o++ = u8(s);
                continue;
            }
            if (s == 256) break;
            s -= 257;
            if (s >= 29) return false;
            u32 len = kLenBase[s] + b.get(kLenExtra[s]);
            int ds = b.sym(dist);
            if (b.bad || ds >= 30) return false;
            u32 d = kDistBase[ds] + b.get(kDistExtra[ds]);
            if (b.bad || d > size_t(o - out) || o + len > oe) return false;
            const u8* src = o - d;
            if (d >= 8 && oe - o >= i64(len) + 8) {
                u8* end = o + len;
                do {
                    memcpy(o, src, 8);
                    o += 8;
                    src += 8;
                } while (o < end);
                o = end;
            } else
                while (len--) *o++ = *src++;
        }
    }
    return o == oe;
}

// ---- pk3 ------------------------------------------------------------------------------------
template <class T> static T rd(const u8* p) {
    T v;
    memcpy(&v, p, sizeof v);
    return v;
}

bool Vfs::openPak(const std::string& path, Pak& k, std::vector<std::pair<std::string, Entry>>& files) {
    k.path = path;
    HANDLE f = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
        FILE_FLAG_RANDOM_ACCESS, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz;
    GetFileSizeEx(f, &sz);
    k.size = size_t(sz.QuadPart);
    k.file = f;
    if (k.size >= 22) k.mapping = CreateFileMappingA(f, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (k.mapping) k.base = static_cast<const u8*>(MapViewOfFile(k.mapping, FILE_MAP_READ, 0, 0, 0));
    auto close = [&] {
        if (k.base) UnmapViewOfFile(k.base);
        if (k.mapping) CloseHandle(k.mapping);
        CloseHandle(f);
        return false;
    };
    if (!k.base) return close();
    size_t e = k.size - 22, lo = k.size > 66000 ? k.size - 66000 : 0;
    while (rd<u32>(k.base + e) != 0x06054b50) {
        if (e == lo) return close();
        e--;
    }
    int n = rd<u16>(k.base + e + 10);
    size_t c = rd<u32>(k.base + e + 16);
    for (int i = 0; i < n; i++) {
        if (c + 46 > k.size || rd<u32>(k.base + c) != 0x02014b50) break;
        const u8* h = k.base + c;
        size_t nl = rd<u16>(h + 28);
        if (c + 46 + nl > k.size) break;
        std::string name = lower({reinterpret_cast<const char*>(h + 46), nl});
        std::replace(name.begin(), name.end(), '\\', '/');
        if (!name.empty() && name.back() != '/')
            files.push_back({std::move(name), {0, rd<u32>(h + 42), rd<u32>(h + 20), rd<u32>(h + 24), rd<u16>(h + 10)}});
        c += 46 + nl + rd<u16>(h + 30) + rd<u16>(h + 32);
    }
    return true;
}

bool Vfs::mountPk3(const std::string& path) {
    Pak k;
    std::vector<std::pair<std::string, Entry>> f;
    if (!openPak(path, k, f)) return false;
    std::unique_lock l(m_);
    for (auto& [name, e] : f) { e.pak = int(paks_.size()); files_[std::move(name)] = e; }
    paks_.push_back(std::move(k));
    return true;
}

static std::vector<std::string> packsIn(const std::string& dir) {
    std::error_code ec;
    std::vector<std::string> pk;
    for (auto& e : stdfs::directory_iterator(dir, ec))
        if (e.is_regular_file(ec) && iequals(e.path().extension().string(), ".pk3")) pk.push_back(e.path().string());
    std::sort(pk.begin(), pk.end(), [](auto& a, auto& b) { return lower(a) < lower(b); });
    return pk;
}

int Vfs::mountDir(const std::string& dir) {
    int n = 0;
    for (auto& p : packsIn(dir)) n += mountPk3(p);
    return n;
}

bool Vfs::mountMore(const std::string& dir) {
    bool any = false;
    for (auto& p : packsIn(dir)) {
        std::error_code ec;
        bool have = false;
        {
            std::shared_lock l(m_);
            const auto name = stdfs::path(p).filename().string();   // asking the disk about every pack would take a while
            for (auto& k : paks_) have |= iequals(stdfs::path(k.path).filename().string(), name) && stdfs::equivalent(k.path, p, ec);
        }
        Pak k;
        std::vector<std::pair<std::string, Entry>> f;
        if (have || !openPak(p, k, f)) continue;
        std::unique_lock l(m_);
        for (auto& [name, e] : f) { e.pak = int(paks_.size()); files_.try_emplace(std::move(name), e); }
        paks_.push_back(std::move(k));
        any = true;
    }
    return any;
}

void Vfs::mountGame(const std::string& install) {
    std::error_code ec;
    std::vector<std::string> d;
    for (auto& e : stdfs::directory_iterator(install + "/../../workshop/content/282440", ec))
        if (e.is_directory(ec)) d.push_back(e.path().string());
    std::sort(d.begin(), d.end());
    for (auto& p : d) mountDir(p);
    mountDir(install + "/baseq3");
}

std::vector<Bytes> Vfs::packCrcs() const {
    std::shared_lock l(m_);
    std::vector<Bytes> r;
    for (auto& k : paks_) {
        Bytes c;
        size_t e = k.size - 22;
        while (e && rd<u32>(k.base + e) != 0x06054b50) e--;
        int n = rd<u16>(k.base + e + 10);
        size_t p = rd<u32>(k.base + e + 16);
        for (int i = 0; i < n && p + 46 <= k.size; i++) {
            const u8* h = k.base + p;
            if (rd<u32>(h + 24)) c.insert(c.end(), h + 16, h + 20);
            p += 46 + size_t(rd<u16>(h + 28)) + rd<u16>(h + 30) + rd<u16>(h + 32);
        }
        if (lower(k.path).ends_with("bin.pk3"))
            r.insert(r.begin(), std::move(c));
        else
            r.push_back(std::move(c));
    }
    return r;
}

bool Vfs::exists(std::string_view name) const { std::shared_lock l(m_); return files_.count(lower(name)) != 0; }

bool Vfs::read(std::string_view name, Bytes& out) const {
    std::shared_lock l(m_);
    auto it = files_.find(lower(name));
    if (it == files_.end()) return false;
    const Entry& e = it->second;
    const Pak& k = paks_[size_t(e.pak)];
    if (size_t(e.headerOfs) + 30 > k.size) return false;
    const u8* h = k.base + e.headerOfs;
    size_t data = size_t(e.headerOfs) + 30 + rd<u16>(h + 26) + rd<u16>(h + 28);
    if (rd<u32>(h) != 0x04034b50 || data + e.compSize > k.size) return false;
    out.resize(e.size);
    if (e.method == 0) {
        if (e.compSize != e.size) return false;
        memcpy(out.data(), k.base + data, e.size);
        return true;
    }
    return e.method == 8 && inflateRaw(k.base + data, e.compSize, out.data(), e.size);
}

std::string Vfs::readText(std::string_view name) const {
    Bytes b;
    return read(name, b) ? std::string(b.begin(), b.end()) : std::string();
}

std::vector<std::string> Vfs::list(std::string_view prefix, std::string_view ext) const {
    std::shared_lock l(m_);
    std::vector<std::string> r;
    for (auto& [k, v] : files_) if (k.starts_with(prefix) && k.ends_with(ext)) r.push_back(k);
    std::sort(r.begin(), r.end());
    return r;
}

Vfs::~Vfs() {
    for (auto& k : paks_) {
        UnmapViewOfFile(k.base);
        CloseHandle(k.mapping);
        CloseHandle(k.file);
    }
}

// ---- jobs ------------------------------------------------------------------------------------
JobPool::JobPool(int n) {
    if (n <= 0) n = std::clamp(int(std::thread::hardware_concurrency()) - 1, 1, 15);
    for (int i = 0; i < n; i++)
        workers_.emplace_back([this] { CoInitializeEx(nullptr, COINIT_MULTITHREADED); work(); });
}

JobPool::~JobPool() {
    { std::lock_guard l(m_); quit_ = true; }
    cv_.notify_all();
    for (auto& t : workers_) t.join();
}

void JobPool::work() {
    u64 seen = 0;
    std::unique_lock l(m_);
    for (;;) {
        cv_.wait(l, [&] { return quit_ || generation_ != seen; });
        if (quit_) return;
        seen = generation_;
        if (!fn_) continue;
        auto* fn = fn_;
        int n = count_;
        active_++;
        l.unlock();
        for (int i; (i = next_.fetch_add(1)) < n;) (*fn)(i);
        l.lock();
        if (--active_ == 0) done_.notify_all();
    }
}

void JobPool::parallelFor(int n, const std::function<void(int)>& fn) {
    if (n <= 0) return;
    static std::mutex serial;
    std::lock_guard s(serial);
    {
        std::lock_guard l(m_);
        fn_ = &fn;
        count_ = n;
        next_ = 0;
        generation_++;
    }
    cv_.notify_all();
    for (int i; (i = next_.fetch_add(1)) < n;) fn(i);
    std::unique_lock l(m_);
    fn_ = nullptr;
    done_.wait(l, [&] { return active_ == 0; });
}

JobPool& jobs() { static JobPool p; return p; }

// ---- install discovery -------------------------------------------------------------------------
std::string findSteam() {
    char buf[MAX_PATH];
    DWORD n = sizeof buf;
    if (RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ, nullptr, buf, &n)
        == ERROR_SUCCESS)
        return buf;
    return {};
}

std::string findQuakeLive() {
    std::string s = findSteam();
    if (s.empty()) return {};
    std::vector<std::string> libs{s};
    std::ifstream f(s + "/steamapps/libraryfolders.vdf");
    std::string text((std::istreambuf_iterator<char>(f)), {});
    Lexer lx(text);
    std::string t;
    while (lx.next(t))
        if (t == "path" && lx.next(t)) {
            std::string r;
            for (size_t i = 0; i < t.size(); i++) {
                r += t[i];
                if (t[i] == '\\' && i + 1 < t.size() && t[i + 1] == '\\') i++;
            }
            libs.push_back(r);
        }
    std::error_code ec;
    for (auto& l : libs)
        if (stdfs::exists(l + "/steamapps/common/Quake Live/baseq3/pak00.pk3", ec))
            return l + "/steamapps/common/Quake Live";
    return {};
}
