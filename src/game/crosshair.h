// Crosshairs: one description used by the game, the settings page, the ready-made designs and share codes.
#pragma once
#include "core/cvar.h"
#include "render/renderer.h"

struct Crosshair {
    int type = 1, image = 2;
    float size = 32;
    Color color{255, 255, 255, 255};
    float opacity = 1;   // type 0: one of the game's pictures, 1: drawn from the parts below
    float length = 8, gap = 4, thick = 2, outline = 1, dot = 1, circle = 0, rotate = 0;
    bool top = true;
    float square = 0, open = 0;   // half its side, and how much of each side is missing
    Color dotColor{0, 0, 0, 0}, dark{0, 0, 0, 255};   // no alpha: like the rest
};
struct CrosshairReaction {
    enum Mode { None, One, Damage, Streak, Each } mode = One;
    enum Part { All, Dot, Lines, Outline } part = All;
    Color hit{255, 60, 60, 255}, strong{255, 255, 60, 255}, kill{255, 60, 60, 255}, marker{255, 255, 255, 255};
    bool killColor = false, fade = true;
    float time = 200, grow = 0, markerSize = 1;
    int markers = 0;
};
// live false: resting
struct CrosshairState {
    double t = 0, hitAt = -1e9, killAt = -1e9;
    int damage = 0, streak = 0;
    bool live = false;
};

Crosshair crosshairFromSettings(Console& c);
void crosshairToSettings(Console& c, const Crosshair& x);
CrosshairReaction reactionFromSettings(Console& c);
std::string crosshairCode(const Crosshair& x);
bool crosshairFromCode(const std::string& s, Crosshair& out);
void drawCrosshairAt(Renderer& r, const Crosshair& x, const CrosshairReaction& re, const CrosshairState& s, float cx,
    float cy, float zoom = 1);
extern const std::vector<std::pair<const char*, Crosshair>> kCrosshairs;
Color crosshairWheel(int index);
