// BSP v46/47 maps: geometry for rendering, and exact swept-box collision for prediction.
#pragma once
#include "core/fs.h"

enum Contents : u32 { CONTENTS_SOLID = 1, CONTENTS_LAVA = 8, CONTENTS_SLIME = 16, CONTENTS_WATER = 32,
    CONTENTS_FOG = 64, CONTENTS_PLAYERCLIP = 0x10000, CONTENTS_BODY = 0x2000000, CONTENTS_CORPSE = 0x4000000,
    CONTENTS_TRIGGER = 0x40000000 };
enum SurfFlags : u32 { SURF_NODAMAGE = 1, SURF_SLICK = 2, SURF_SKY = 4, SURF_LADDER = 8, SURF_NOIMPACT = 16,
    SURF_NODRAW = 128, SURF_METALSTEPS = 0x1000, SURF_NOSTEPS = 0x2000,
    SURF_SNOWSTEPS = 0x80000, SURF_WOODSTEPS = 0x100000 };
constexpr u32 MASK_PLAYERSOLID = CONTENTS_SOLID | CONTENTS_PLAYERCLIP | CONTENTS_BODY;
constexpr u32 MASK_SHOT = CONTENTS_SOLID | CONTENTS_BODY | CONTENTS_CORPSE;
constexpr u32 MASK_WATER = CONTENTS_WATER | CONTENTS_LAVA | CONTENTS_SLIME;

struct Plane {
    Vec3 n;
    float d = 0;
    u8 type = 3, signbits = 0;
};
inline Plane makePlane(Vec3 n, float d) {
    Plane p{n, d, 3, 0};
    for (int i = 0; i < 3; i++) {
        if (n[i] == 1.0f) p.type = u8(i);
        if (n[i] < 0) p.signbits |= u8(1 << i);
    }
    return p;
}

struct Trace {
    bool allsolid = false, startsolid = false;
    float fraction = 1;
    Vec3 endpos;
    Plane plane;
    u32 surfaceFlags = 0, contents = 0;
    int entityNum = 1023;
};

struct MapVertex {
    Vec3 pos;
    Vec2 uv, lm;
    Vec3 normal;
    u8 color[4];
};
struct MapSurface {
    int shader, fog, lightmap;
    u32 firstIndex, numIndexes;
    Vec3 mins, maxs;
    int type;
};
struct MapShader { std::string name; u32 surfaceFlags, contents; };
struct MapModel { Vec3 mins, maxs; int firstSurface, numSurfaces, firstBrush, numBrushes; };
struct MapFog {
    std::string shader;
    int brush, visibleSide;
    Vec3 mins, maxs;
};

class Map {
public:
    std::string name, entities;
    std::vector<MapShader> shaders;
    std::vector<MapVertex> verts;
    std::vector<u32> indexes;
    std::vector<MapSurface> surfaces;
    std::vector<MapModel> models;
    std::vector<MapFog> fogs;
    std::vector<Bytes> lightmaps;   // 128x128 RGB each
    // light grid
    Vec3 gridOrigin, gridSize{64, 64, 128};
    int gridBounds[3] = {};
    Bytes grid;
    std::string error;

    bool load(const Vfs& fs, const std::string& bspPath);

    int leafAt(Vec3 p) const;
    int leafCluster(int leaf) const { return leafs_[size_t(leaf)].cluster; }
    int leafArea(int leaf) const { return leafs_[size_t(leaf)].area; }
    // Marks every surface potentially visible from a cluster (areamask as sent by the server, may be null).
    void visibleSurfaces(int cluster, const u8* areamask, std::vector<u8>& out) const;
    // Walks the BSP tree front-to-back from origin with hierarchical frustum + PVS culling, outputting unique
    // visible surface indices in front-to-back order (and marking them in `mark`).
    void visibleSurfacesOrdered(Vec3 origin, const Vec3 frustumN[5], const float frustumD[5], int cluster,
        const u8* areamask, std::vector<u8>& mark, std::vector<int>& outOrder) const;
    bool clusterVisible(int from, int to) const;
    // Computes the union of PVS bitsets for all BSP leaves overlapping [mn, mx]. Returns false if PVS is absent.
    bool boxVisibleClusters(Vec3 mn, Vec3 mx, std::vector<u8>& visMask) const;

    // model 0 is the world. origin/angles place inline (brush) models.
    void trace(Trace& out, Vec3 start, Vec3 end, Vec3 mins, Vec3 maxs, u32 mask, int model = 0) const;
    u32 pointContents(Vec3 p, int model = 0) const;
    // Sweeps against an axis-aligned box standing in for another player.
    static void traceBox(Trace& out, Vec3 start, Vec3 end, Vec3 mins, Vec3 maxs, Vec3 boxMins, Vec3 boxMaxs,
        u32 contents);
private:
    struct Node { int plane, child[2]; Vec3 mins, maxs; };
    struct Leaf {
        int cluster, area, firstSurf, numSurfs, firstBrush, numBrushes, firstPatch = 0, numPatches = 0;
        Vec3 mins, maxs;
    };
    struct BrushSide { Plane p; u32 flags; };
    struct Brush {
        u32 contents, flags;
        int first, count;
        Vec3 mins, maxs;
    };
    struct Patch {
        u32 contents, flags;
        int firstFacet, numFacets, firstHull, numHulls;   // for lines, for players
        Vec3 mins, maxs;
    };
    struct Facet { int first, count; Vec3 mins, maxs; };
    struct Work;
    void tessellate(int surfIndex, const MapVertex* ctl, int w, int h, u32 contents, u32 flags);
    void addFacet(Vec3 a, Vec3 b, Vec3 c);
    void curveHull(const MapVertex* ctl, int w, int h, Patch& out);
    void traceSides(Work& w, const BrushSide* s, int n, u32 contents, u32 flags, bool facet) const;
    void traceLeaf(Work& w, const Leaf& l) const;
    void traceNode(Work& w, int num, float p1f, float p2f, Vec3 p1, Vec3 p2) const;

    std::vector<Plane> planes_;
    std::vector<Node> nodes_;
    std::vector<Leaf> leafs_;
    std::vector<int> leafSurfs_, leafBrushes_, leafPatches_;
    std::vector<Brush> brushes_;
    std::vector<BrushSide> sides_;
    std::vector<Patch> patches_;
    std::vector<Facet> facets_;
    std::vector<BrushSide> facetSides_;
    std::vector<int> surfPatch_;
    std::vector<Leaf> modelLeafs_;
    int numClusters_ = 0, clusterBytes_ = 0;
    Bytes vis_;
};
