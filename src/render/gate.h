// The set of the menu: a hall with a wet stone floor and a gate in it. The gate is the Q of the program's name, as high as a
// house, and what can be seen through it is the arena you are about to enter.
#pragma once
#include "core/base.h"
#include <vector>

struct GateVert { Vec3 pos, nrm; Vec2 uv; };   // uv: how far along a part, and which band of its section, see showroom.hlsl
struct GateMesh {
    struct Part { u32 first = 0, count = 0; };
    std::vector<GateVert> verts;
    std::vector<u32> idx;
    Part body, line, hole, hall, floor;
    Vec3 at, front, right;   // the middle of its opening, towards the camera, to its right
    float wide = 0, high = 0;   // half of its opening
};
GateMesh buildGate(Vec3 at, float turn, float half, float floor);   // half: of its height; turn: to the left, in degrees
