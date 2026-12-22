#include "app/practice.h"
#include <windows.h>
#include <filesystem>
#include <fstream>
namespace stdfs = std::filesystem;

bool PracticeServer::running() const { return process_ && WaitForSingleObject(process_, 0) == WAIT_TIMEOUT; }

void PracticeServer::stop() {
    if (process_) {
        TerminateProcess(process_, 0);
        WaitForSingleObject(process_, 3000);
        CloseHandle(process_);
        process_ = nullptr;
    }
    if (job_) { CloseHandle(job_); job_ = nullptr; }
}

bool PracticeServer::start(const std::string& ql, const std::string& home, const std::string& map, int bots, int skill,
    bool lg, std::string& why) {
    // the game's own folder is only read
    stop();
    std::error_code ec;
    const std::string dir = home + "\\practice";
    stdfs::create_directories(dir + "\\baseq3\\scripts", ec);
    {
        std::ofstream f(dir + "\\baseq3\\scripts\\qlnext.factories");
        f
            << "[{\"id\":\"qlnext_lg\",\"title\":\"Lightning " "practice\",\"author\":\"qlnext\",\"description\":\"Lightning gun only, endless " "ammo\",\"basegt\":\"ffa\",\"cvars\":{\"g_startingWeapons\":\"32\",\"g_infiniteAmmo\":\"1\",\"g_startingHealth\":\"200\",\"g_startingHealthBonus\":\"0\",\"g_spawnItemWeapons\":\"0\",\"g_spawnItemAmmo\":\"0\",\"g_spawnItemHealth\":\"0\",\"g_spawnItemArmor\":\"0\",\"g_spawnItemPowerup\":\"0\",\"g_spawnItemHoldable\":\"0\",\"fraglimit\":\"0\",\"timelimit\":\"0\",\"g_selfDamage\":\"0\",\"dmflags\":\"0\"}}," "{\"id\":\"qlnext_all\",\"title\":\"All weapons\",\"author\":\"qlnext\",\"description\":\"Every " "weapon, " "endless " "ammo\",\"basegt\":\"ffa\",\"cvars\":{\"g_startingWeapons\":\"8447\",\"g_infiniteAmmo\":\"1\",\"fraglimit\":\"0\"," "\"timelimit\":\"0\"}}]\n";
        if (!f) { why = "Could not write the practice files next to qlnext.exe."; return false; }
    }
    std::string cmd = "\"" + ql + "\\quakelive_steam.exe\" +set fs_homepath \"" + dir
        + "\" +set dedicated 1 +set com_build 1 +set logfile 0 +set net_ip 127.0.0.1 +set net_port 27990 " "+set sv_master 0 +set sv_serverType 1 +set sv_hostname \"Practice\" +set sv_maxclients 9 +set " "sv_pure 1 +set zmq_stats_enable 0 +set zmq_rcon_enable 0 +set g_doWarmup 0 +set g_inactivity 0 " "+set sv_idleExit 0 +set bot_enable 1 +set bot_nochat 1 +set g_spSkill " + std::to_string(std::clamp(skill, 1, 5)) + " +set bot_minplayers " + std::to_string(std::clamp(bots, 1, 7) + 1) + " +set serverstartup \"map " + map + (lg ? " qlnext_lg" : " qlnext_all") + "\"";
    STARTUPINFOA si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    job_ = CreateJobObjectA(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job_) SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &li, sizeof li);
    if (!CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS,
        nullptr, ql.c_str(), &si, &pi)) {
        why = "Could not start Quake Live as a practice server.";
        stop();
        return false;
    }
    if (job_) AssignProcessToJobObject(job_, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    process_ = pi.hProcess;
    return true;
}
