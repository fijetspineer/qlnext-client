// The crosshair: one shape, one size, one colour. Shapes made of lines also have a thickness and a gap.
#pragma once
#include "core/cvar.h"
#include "render/renderer.h"

// Values of cg_drawCrosshair. 1 to 29 are the game's own pictures, the ones after that are drawn to whole pixels.
enum CrosshairShape {
    CROSS_NONE = 0, CROSS_PICTURES = 29,
    CROSS_DOT = 30, CROSS_SQUARE, CROSS_PLUS, CROSS_T, CROSS_X, CROSS_CIRCLE, CROSS_BOX, CROSS_CORNERS, CROSS_DIAMOND, CROSS_END
};

struct Crosshair {
    int shape = 2;
    float size = 32;   // means about the same for every shape, so trying another one keeps it
    float thick = 2, gap = 4;
    bool dot = false, outline = true;
    Color color{255, 255, 255, 255};
    // what happens on a hit
    bool hitColored = false, hitPulse = false;
    Color hit{255, 60, 60, 255};
    float hitTime = 200;
    int marker = 0;   // four short lines: 0 never, 1 hits and kills, 2 kills
};
struct CrosshairState {
    double t = 0, hitAt = -1e9, killAt = -1e9;
    bool live = false;   // false: at rest
};

Crosshair crosshairFromSettings(Console& c);
const char* crosshairName(int shape);
void drawCrosshairAt(Renderer& r, const Crosshair& x, const CrosshairState& s, float cx, float cy, float zoom = 1);
Color crosshairWheel(int index);
