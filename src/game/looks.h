// Map and picture styling: the settings, how they reach the renderer, and ready-made map styles.
#pragma once
#include "core/cvar.h"
#include "render/renderer.h"

struct MapStyle { const char *name, *about, *commands; };
extern const std::vector<MapStyle> kMapStyles;
extern const std::vector<MapStyle> kSoundStyles;   // what you hear; your hit and kill sounds stay

void registerLookVars(Console& con);
std::vector<std::string> lookVars();   // the names of all map and picture settings
void applyLook(Console& con, RenderSettings& s);   // cheap; call every frame
void useStyle(Console& con, const std::string& commands);   // back to neutral, then these commands
Color toColor(const std::string& hex, Color fallback = {});
std::string toHex(Color c);
