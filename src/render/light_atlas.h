// Light for maps that wear a material. What falls on a wall and where it comes from never changes, so it is worked out once.
// For that every piece of the map needs an area of its own in a few large pictures: the map's light maps will not do, because
// many surfaces share one point of them. This file cuts the map into pieces and finds a place for each. The renderer paints them.
#pragma once
#include "map/bsp.h"

// Which way a material's pattern runs: 0 to 7 a wall, by the nearest of eight directions, 8 a floor, 9 a ceiling.
u8 facingOf(Vec3 normal);
Vec3 acrossOf(int facing);
Vec3 downOf(int facing);

// A whole triangle takes its facing from its first corner. Where triangles that share a corner disagree, the corner is doubled.
struct FacingCorners {
    std::vector<u32> from;     // the map's own corner for every one of ours; the first ones are the same
    std::vector<u8> facing;
};
FacingCorners splitByFacing(const Map& m, std::vector<u32>& tris);   // tris point to the new corners afterwards

struct LightAtlas {
    static constexpr int kSide = 1024;   // of a page, in points
    struct Place { float x = 0, y = 0; u32 page = 0; };   // of a corner; 0 to 1
    struct Corner {   // of what is painted into a page
        float x, y;   // in points
        Vec3 pos, normal;
        float lm[3];   // in the map's own light maps
        u32 facing;
    };
    int pages = 0, pieces = 0;
    std::vector<Place> places;   // for every corner in FacingCorners
    std::vector<Corner> corners;   // three for each triangle to paint, in this order
    std::vector<u32> first;   // where each page starts in corners, and the end of the last

    // use: which surfaces to take. False when there is nothing to do.
    bool build(const Map& m, const std::vector<u32>& tris, const FacingCorners& c, const std::vector<u8>& use);
};
