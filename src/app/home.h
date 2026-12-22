// The folder with everything of yours: settings, saved configs, stats, demos, sounds. It is the same one wherever the
// program is started from.
#pragma once
#include <string>

std::string findHome(const std::string& exeDir);   // creates it
// Versions before 0.13 kept everything next to the program. Copies what is there, never moves or deletes it.
bool takeOver(const std::string& exeDir, const std::string& home);
