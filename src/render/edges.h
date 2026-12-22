// The corners of a map, for drawing it with outlines.
#pragma once
#include "map/bsp.h"

struct MapEdge {   // the layout the shader reads
    Vec3 a;
    float pad0;
    Vec3 b;
    float pad1;
};
// extras are lights, signs and other layers: they never get lines, but a wall that goes on behind one has no corner there
std::vector<MapEdge> findEdges(const Map& m, const std::vector<int>& surfaces, const std::vector<int>& extras);
