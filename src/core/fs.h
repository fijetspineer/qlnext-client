// Read-only virtual file system over the user's own Quake Live install, plus a job pool.
#pragma once
#include "core/base.h"
#include <unordered_map>
#include <mutex>
#include <shared_mutex>
#include <condition_variable>
#include <thread>
#include <atomic>

using Bytes = std::vector<u8>;

// Raw DEFLATE. Returns false on corrupt input; `out` must already have the final size.
bool inflateRaw(const u8* in, size_t inSize, u8* out, size_t outSize);

class Vfs {
public:
    // Mounts every pk3 in a directory. Later mounts and later pk3 names win.
    int mountDir(const std::string& dir);
    // While others are reading: packs that arrived later only add what was missing. False when there was nothing new.
    bool mountMore(const std::string& dir);
    bool mountPk3(const std::string& path);
    bool exists(std::string_view name) const;
    bool read(std::string_view name, Bytes& out) const;
    std::string readText(std::string_view name) const;
    std::vector<std::string> list(std::string_view prefix, std::string_view ext) const;

    // later mounts rank higher
    int priority(const std::string& name) const {
        std::shared_lock l(m_);
        auto it = files_.find(name);
        return it == files_.end() ? -1 : it->second.pak;
    }
    // The whole install in the right order: Workshop packs only fill gaps, the base game and the user's own packs win.
    void mountGame(const std::string& install);
    size_t fileCount() const { return files_.size(); }
    std::vector<Bytes> packCrcs() const;   // per pack, module pack first: file CRCs in archive order
    ~Vfs();
private:
    struct Pak {
        void *file = nullptr, *mapping = nullptr;
        const u8* base = nullptr;
        size_t size = 0;
        std::string path;
    };
    struct Entry {
        int pak;
        u32 headerOfs, compSize, size;
        u16 method;
    };
    static bool openPak(const std::string& path, Pak& out, std::vector<std::pair<std::string, Entry>>& files);
    std::vector<Pak> paks_;
    std::unordered_map<std::string, Entry> files_;
    mutable std::shared_mutex m_;   // packs are only ever added
};

class JobPool {
public:
    explicit JobPool(int threads = 0);
    ~JobPool();
    // Runs fn(0..n-1) across the pool and the calling thread, and returns when all are done.
    void parallelFor(int n, const std::function<void(int)>& fn);
    int threads() const { return int(workers_.size()) + 1; }
private:
    void work();
    std::vector<std::thread> workers_;
    std::mutex m_;
    std::condition_variable cv_, done_;
    const std::function<void(int)>* fn_ = nullptr;
    std::atomic<int> next_{0};
    int count_ = 0, active_ = 0;
    u64 generation_ = 0;
    bool quit_ = false;
};
JobPool& jobs();

std::string findQuakeLive();   // install directory from Steam's own library list, or empty
std::string findSteam();
