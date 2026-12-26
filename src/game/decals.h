// Pictures lying on the map: what shots leave on walls, and the shadow under a player.
#pragma once
#include "map/bsp.h"
#include "render/renderer.h"

class Decals {
public:
    void build(const Map& m);   // after a map was loaded
    // A square of twice this size on a surface with this normal, cut to the shape of the map there. Adds triangles.
    void lay(Vec3 at, Vec3 normal, float size, float turn, Color c, std::vector<PolyVert>& out) const;
private:
    struct Tri { Vec3 lo, hi, n, p[3]; bool flat; };   // flat: part of a wall, not of a curve
    std::vector<Tri> tris_;
    std::vector<u32> first_, in_;   // the triangles in each cell of a grid
    mutable std::vector<u32> seen_;   // so one that reaches into several cells counts once
    mutable u32 turn_ = 0;
    Vec3 lo_;
    float cell_ = 128;
    int n_[3] = {};
};
