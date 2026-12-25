#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include "app/update.h"
#include <filesystem>
#include <fstream>
namespace stdfs = std::filesystem;

static const std::string kRepo = "fijetspineer/qlnext-client";

std::string Updater::current() { return QLNEXT_VERSION; }

bool newer(const std::string& a, const std::string& b) {
    int x[3] = {}, y[3] = {};
    if (sscanf(a.c_str(), "%d.%d.%d", &x[0], &x[1], &x[2]) < 2) return false;
    sscanf(b.c_str(), "%d.%d.%d", &y[0], &y[1], &y[2]);
    for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i];
    return false;
}

// The value of a key after `from`: a string without its quotes, or a number.
static std::string valueOf(const std::string& j, const char* key, size_t from, size_t to = std::string::npos) {
    size_t i = j.find(std::string("\"") + key + "\"", from);
    if (i == j.npos || i > to) return "";
    i = j.find(':', i);
    if (i == j.npos) return "";
    i++;
    while (i < j.size() && isspace(u8(j[i]))) i++;
    if (i < j.size() && j[i] == '"') {
        const size_t e = j.find('"', i + 1);
        return e == j.npos ? "" : j.substr(i + 1, e - i - 1);
    }
    size_t e = i;
    while (e < j.size() && (isalnum(u8(j[e])) || j[e] == '-')) e++;
    return j.substr(i, e - i);
}

bool parseRelease(const std::string& j, Release& o) {
    std::string v = valueOf(j, "tag_name", 0);
    if (v.empty() || valueOf(j, "draft", 0) == "true" || valueOf(j, "prerelease", 0) == "true") return false;
    if (v[0] == 'v') v = v.substr(1);
    const size_t list = j.find("\"assets\"");
    if (list == j.npos) return false;
    for (size_t i = list; (i = j.find("\"name\"", i)) != j.npos; i++) {
        if (valueOf(j, "name", i) != "qlnext.exe") continue;
        const size_t end = std::min(j.find("\"name\"", i + 6), j.size());
        const std::string sum = valueOf(j, "digest", i, end), url = valueOf(j, "browser_download_url", i, end);
        if (!sum.starts_with("sha256:") || sum.size() != 71 || !url.starts_with("https://github.com/" + kRepo + "/releases/download/")) return false;
        o = {v, url, lower(sum.substr(7)), atoll(valueOf(j, "size", i, end).c_str())};
        return o.size > 0;
    }
    return false;
}

bool Updater::fetch(const std::string& url, const std::function<bool(const char*, size_t)>& take) {
    const std::wstring w(url.begin(), url.end());
    URL_COMPONENTS u{};
    u.dwStructSize = sizeof u;
    u.dwHostNameLength = u.dwUrlPathLength = u.dwExtraInfoLength = DWORD(-1);
    if (!WinHttpCrackUrl(w.c_str(), 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) return false;
    const std::wstring host(u.lpszHostName, u.dwHostNameLength), path(u.lpszUrlPath, u.dwUrlPathLength + u.dwExtraInfoLength);
    bool ok = false;
    HINTERNET net = WinHttpOpen(L"qlnext", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (net) WinHttpSetTimeouts(net, 6000, 6000, 8000, 15000);
    HINTERNET c = net ? WinHttpConnect(net, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    HINTERNET q = c ? WinHttpOpenRequest(c, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    DWORD code = 0, n = sizeof code;
    if (q && WinHttpSendRequest(q, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(q, nullptr)
        && WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &n,
            WINHTTP_NO_HEADER_INDEX) && code == 200) {
        std::vector<char> b(65536);
        DWORD got = 0;
        for (;;) {
            if (stop_ || !WinHttpReadData(q, b.data(), DWORD(b.size()), &got)) break;
            if (!got) { ok = true; break; }
            if (!take(b.data(), got)) break;
        }
    }
    if (q) WinHttpCloseHandle(q);
    if (c) WinHttpCloseHandle(c);
    if (net) WinHttpCloseHandle(net);
    return ok;
}

bool Updater::checksum(const std::string& path, std::string& hex) {
    std::ifstream f(path, std::ios::binary);
    BCRYPT_ALG_HANDLE a = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    if (!f || BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) return false;
    bool ok = !BCryptCreateHash(a, &h, nullptr, 0, nullptr, 0, 0);
    std::vector<char> b(65536);
    while (ok && (f.read(b.data(), long(b.size())), f.gcount() > 0)) ok = !BCryptHashData(h, reinterpret_cast<PUCHAR>(b.data()), ULONG(f.gcount()), 0);
    u8 d[32];
    ok = ok && !BCryptFinishHash(h, d, sizeof d, 0);
    if (h) BCryptDestroyHash(h);
    BCryptCloseAlgorithmProvider(a, 0);
    hex.clear();
    for (u8 x : d) hex += strf("%02x", x);
    return ok;
}

// A running program cannot be overwritten, but it can be renamed. The old one stays next to it as a way back.
bool Updater::replace(const std::string& fresh, const std::string& version, const std::string& running, std::string& program) {
    std::error_code ec;
    const stdfs::path at = running, dir = at.parent_path();
    const std::string stem = at.stem().string();
    if (stem.starts_with("qlnext-") && stem.size() > 7 && isdigit(u8(stem[7]))) {   // the version is in its name: the new one gets its own
        program = (dir / ("qlnext-" + version + ".exe")).string();
        return MoveFileExA(fresh.c_str(), program.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    }
    const std::string old = (dir / (stem + "-previous.exe")).string();
    if (!MoveFileExA(running.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) return false;
    if (!MoveFileExA(fresh.c_str(), running.c_str(), MOVEFILE_WRITE_THROUGH)) {
        MoveFileExA(old.c_str(), running.c_str(), 0);
        return false;
    }
    program = running;
    return true;
}

void Updater::stop() {
    stop_ = true;
    if (t_.joinable()) t_.join();
    stop_ = false;
}

void Updater::check() {
    if (state_ != Idle && state_ != Failed) return;
    if (t_.joinable()) t_.join();
    state_ = Checking;
    t_ = std::thread([this] {
        std::string j;
        Release r;
        const bool ok = fetch("https://api.github.com/repos/" + kRepo + "/releases/latest",
            [&](const char* p, size_t n) { j.append(p, n); return j.size() < 1u << 20; }) && parseRelease(j, r) && newer(r.version, current());
        if (ok) { std::lock_guard l(m_); release_ = r; }
        state_ = ok ? Available : Idle;
    });
}

void Updater::load() {
    if (state_ != Available && state_ != Failed) return;
    if (t_.joinable()) t_.join();
    percent_ = 0;
    state_ = Loading;
    t_ = std::thread([this] {
        Release r;
        { std::lock_guard l(m_); r = release_; }
        char me[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, me, MAX_PATH);
        const std::string part = (stdfs::path(me).parent_path() / "qlnext-update.part").string();
        i64 have = 0;
        bool ok = false;
        {
            std::ofstream f(part, std::ios::binary | std::ios::trunc);
            ok = f && fetch(r.url, [&](const char* p, size_t n) {
                have += i64(n);
                percent_ = int(have * 100 / r.size);
                f.write(p, long(n));
                return f && have <= r.size;
            });
        }
        std::string sum, program;
        ok = ok && have == r.size && checksum(part, sum) && sum == r.sha256 && replace(part, r.version, me, program);
        if (!ok) DeleteFileA(part.c_str());
        else { std::lock_guard l(m_); program_ = program; }
        state_ = ok ? Ready : Failed;
    });
}
