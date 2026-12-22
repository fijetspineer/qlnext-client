#include "app/home.h"
#include "core/base.h"
#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <initguid.h>
#include <knownfolders.h>
namespace stdfs = std::filesystem;

std::string findHome(const std::string& exeDir) {
    std::error_code ec;
    for (const KNOWNFOLDERID* id : {&FOLDERID_SavedGames, &FOLDERID_LocalAppData}) {
        PWSTR p = nullptr;
        if (SHGetKnownFolderPath(*id, KF_FLAG_CREATE, nullptr, &p) != S_OK) continue;
        const stdfs::path d = stdfs::path(p) / "qlnext";
        CoTaskMemFree(p);
        stdfs::create_directories(d, ec);
        if (stdfs::is_directory(d, ec)) return d.string();
    }
    return exeDir;
}

bool takeOver(const std::string& exeDir, const std::string& home) {
    const stdfs::path from = exeDir, to = home;
    std::error_code ec;
    if (!stdfs::exists(from / "qlnext.cfg", ec) || stdfs::equivalent(from, to, ec)) return false;
    if (!stdfs::copy_file(from / "qlnext.cfg", to / "qlnext.cfg", stdfs::copy_options::skip_existing, ec)) return false;
    stdfs::copy_file(from / "lg_history.csv", to / "lg_history.csv", stdfs::copy_options::skip_existing, ec);
    auto folder = [&](const char* name, std::initializer_list<const char*> types) {
        for (auto& e : stdfs::directory_iterator(from / name, ec)) {
            const std::string x = lower(e.path().extension().string());
            if (std::none_of(types.begin(), types.end(), [&](auto t) { return x == t; })) continue;
            std::error_code no;
            stdfs::create_directories(to / name, no);
            const stdfs::path f = to / name / e.path().filename();
            // recordings are large, so both folders share them where Windows can do that
            if (x == ".dm_91") {
                stdfs::create_hard_link(e.path(), f, no);
                if (!no) continue;
            }
            stdfs::copy_file(e.path(), f, stdfs::copy_options::skip_existing, no);
        }
    };
    folder("configs", {".cfg"});
    folder("sounds", {".wav", ".ogg", ".mp3", ".flac", ".m4a", ".wma"});
    folder("demos", {".dm_91"});
    return true;
}
