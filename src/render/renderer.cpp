#include "render/edges.h"
#include "render/light_atlas.h"
#include "render/pacer.h"
#include "render/ref.h"
#include "render/scenery.h"
#include "render/showroom.h"
#include "render/renderer.h"
#include "render/texture_work.h"
#include "render/font.h"
#include "render/glyphs.h"
#include "shaders.gen.h"
#include <windows.h>
#include <d3d11_4.h>
#include <dxgi1_6.h>
#include <chrono>
#include <map>
#include <sstream>
#include <tuple>

Color colorCode(char c) {
    static const Color t[8] = {
        {90, 90, 96},
        {255, 60, 60},
        {70, 255, 70},
        {255, 240, 60},
        {80, 120, 255},
        {70, 240, 255},
        {255, 90, 255},
        {255, 255, 255}
    };
    return t[u8(c - '0') & 7];
}

namespace {
    struct FrameCb {
        Mat4 viewProj;
        Vec3 eye;
        float time;
        Vec3 gridOrigin;
        float bump;
        Vec3 gridInvSize;
        float spec;
        Vec3 gridInvDim;
        int numLights;
        float lightScale, fullbright, vertexLight, bicubic;
        float lightCap, lightPost, whiteWalls, gridWhere;
        float wall[4], floor[4], ceiling[4], pattern[4], patParm[4], world[4], sky[4], fade[4], edge[4], edgeParm[4], finalParm[4],
            finalMore[4], skyParm[4], mat[3][4], laid[12][4], laidMore[4], finalK[4],
            right[4], up[4], front[4];
        struct {
            Vec3 pos;
            float radius;
            Vec3 color;
            float pad;
        } lights[16];
    };
    struct ObjCb {
        float r0[4], r1[4], r2[4], entColor[4];
        Vec3 ambient;
        float lerp;
        Vec3 directed;
        u32 ofsNew;
        Vec3 lightDir;
        u32 ofsOld;
        float fog[4];
        Vec3 fogMin;
        float outline;
        Vec3 fogMax;
        float detail;
        u32 ofsUv, style;
        float flash;
        u32 halo;
        u32 partA, partB, ofsPart, pad;
    };
    static_assert(sizeof(ObjCb) == 192);
    struct StageData {
        float color[4], tc0[4], tc1[4], turb[4], vec0[4], vec1[4], deformWave[4], deformParm[4];
        u32 flags, deformType, waveFn, pad;
    };
    struct PostCb {
        float exposure, gammaInv, saturation, bloom, tx, ty, contrast, sharpen;
        float rimLine[2][4];
        float lift, inFog, pad[2];
    };
    struct WorldVert {
        Vec3 pos;
        Vec2 uv;
        Vec3 lm;
        i8 n[4];
        u8 col[4];
        i8 tan[4];
    };
    struct CandyVert {
        Vec3 pos;
        u8 col[4];
    };
    static_assert(sizeof(CandyVert) == 16);
    struct StillVert {   // for a material on all that never moves, see PsLaidStill
        Vec3 pos;
        float at[2];
        u8 info[4];   // page, facing
        u8 col[4];
        i8 n[4];
    };
    static_assert(sizeof(StillVert) == 32);
    struct UiItem {
        float x, y, hw, hh, dx, dy, sx, sy, u0, v0, u1, v1, sh[4];
        Color c, c2;
        float soft, mode;
        float more[4] = {};
    };
    enum : u32 { F_LIT = 4, F_VCOLOR = 8, F_VCOLOR_INV = 16, F_VALPHA = 32, F_DIFFUSE = 64, F_BUMP = 1024,
        F_LMONLY = 512, F_SPECALPHA = 2048, F_ENTCOLOR = 4096, F_VALPHA_INV = 8192, F_ADDITIVE = 16384, F_ADDS = 32768,
        F_TINTS = 65536, F_ENTCOLOR_INV = 131072, F_ENTALPHA = 262144, F_ENTALPHA_INV = 524288, F_DARKENS = 1048576 };

    struct Tex { Ref<ID3D11ShaderResourceView> srv, nrm; };
    struct GpuStage {
        std::vector<int> tex;
        StageData modelStage{};
        u64 modelHash = 0;
        u32 modelRingGen = 0, modelRingOfs = ~0u;
        bool modelStatic = false;
        int calm = -1;   // of a sky: the picture it shows most of the time
    };
    struct GpuMaterial {
        Material m;
        std::vector<GpuStage> stages;
        bool ready = false;
        Surface kind;
        int w = 0, h = 0;
    };
    struct ModelSurf {
        std::string name;
        int material;
        u32 vertBase, numVerts, firstIndex, numIndexes, uvOfs, partOfs = 0;   // partOfs: which corners belong to arms, hands or feet
    };
    // cpu: copies for ray tracing
    struct Model {
        std::string name;
        ModelInfo info;
        std::vector<ModelSurf> surfs;
        std::vector<std::string> tagNames;
        std::vector<Tag> tags;
        Ref<ID3D11ShaderResourceView> verts;
        Ref<ID3D11Buffer> ib;
        Vec3 mid;   // a ball around everything it does in any frame
        float reach = 0;
        std::vector<std::array<Vec3, 2>> size;   // the corners of the box around every frame
        int inlineModel = -1;
    };
    struct Group {
        int material, fog, inlineModel;
        bool cpuSprite;
        bool candySolid = false;
        bool candySolidConst = false;
        bool megaSolid = false;
        std::vector<int> surfs;
        std::vector<int> visSurfs;
        u32 first = 0, count = 0;
    };
    struct Item {
        float sort;
        int order;
        int material;
        const Model* model;
        int surf;
        u32 first, count;
        int base;
        u32 obj;
        int kind;
        bool viewModel;
        double time;
        Color color;
        float dist;
        bool styled = false, halo = false;
        int modelId = 0;
        int fog = -1;
        u32 stage = 0;
    };
    enum { K_WORLD, K_INLINE, K_MODEL, K_POLY };
}

struct Renderer::Impl {
    const Vfs* fs = nullptr;
    const MaterialLib* lib = nullptr;
    HWND hwnd = nullptr;
    int w = 0, h = 0, rw = 0, rh = 0;
    RenderSettings cur;
    Ref<ID3D11Device1> dev;
    Ref<ID3D11DeviceContext1> ctx;
    Ref<IDXGISwapChain2> swap;
    HANDLE waitable = nullptr;
    bool tearing = false;
    struct Target {
        Ref<ID3D11Texture2D> tex;
        Ref<ID3D11RenderTargetView> rtv;
        Ref<ID3D11ShaderResourceView> srv;
    };
    // What a frame is drawn into depends on what it needs. The shortest way goes straight into the back buffer.
    Target back, msFinal, flat, msLight, light, bloom[2], mask, maskMs, cmaaSrc;
    DXGI_FORMAT maskFmt = DXGI_FORMAT_UNKNOWN;
    bool bothOutlines = false;
    Ref<ID3D11DepthStencilView> dsv;
    Ref<ID3D11Texture2D> depthTex;
    bool direct = false, finish = false;   // colours are final while drawing; one more pass sharpens or scales them
    bool sceneDrawn = false;
    bool staged = false;   // the scene of the menu is up
    Showroom showroom;
    Ref<ID3D11VertexShader> vsLaid[2], vsLaidStill[4], vsLightBake, vsWorld, vsWorldStatic, vsMega[2], vsDepth, vsCandyBaked, vsModel, vsPoly, vsUi, vsFull, vsRects, vsEdge, vsMegaBake;
    Ref<ID3D11PixelShader> psStage[8], psPlayerStyled[2], psSolid[32], psCandyTrivial, psSky[2], psSkyView[4], psMaterial[8], psLaid[32], psSwatch, psEdge[2], psOutline[4],
        psMaskResolve, psUi, psPost, psPostMs, psFinish, psBright, psBrightMs, psBlur,
        psMegaBake[2], psMegaDilate, psLightPage, psLaidStill[16], psLightBake, psMegaSolid[4], psCmaaBlend;
    struct Waiting {   // a view that is worked out but not sent yet; begun: the map is on its way already, the rest is not
        bool any = false, begun = false, relit = false, world, lined, solidFast, plainPicture, skyOnly;
        Vec3 eye, r, u, f;
        float sx, sy;
        const Scenery::Packed* laid;
        size_t lead;   // so many draws of the map can go first
    } waiting;
    struct Midway { bool lines = false, mapDone = false; size_t mapAt = 0; } midway;   // how far the map got when it went ahead
    int lightsBefore = 0;   // how many the last frame had
    i64 frameLong = 0;   // from one frame to the next
    bool rimUsed = false;
    struct Part { float x0, y0, x1, y1; };
    std::vector<Part> rims;   // the parts of the screen around players with an outline, 0 to 1
    Ref<ID3D11ShaderResourceView> edges;
    Ref<ID3D11Buffer> edgeIb;
    struct EdgeChunk { u32 first, count; Vec3 mn, mx; std::vector<u8> pvs; };
    std::vector<EdgeChunk> edgeChunks;
    u32 numEdges = 0;
    bool edgesKnown = false;
    Ref<ID3D11InputLayout> ilWorld, ilDepth, ilCandy, ilStill, ilBake, ilModel, ilPoly, ilUi;
    Ref<ID3D11SamplerState> sWrap, sClamp, sLin;
    // When a ring starts over, what lies there is long gone from the card, as long as several frames fit into it. Asking
    // for a fresh buffer instead makes the driver allocate one in the middle of a frame.
    struct Lap {
        static inline u32 frame = 0;
        u64 total = 0, at[8] = {};   // written so far, now and at the start of the last frames
        u32 seen = 0;
        bool free(size_t bytes, size_t cap) {
            if (frame - seen > 8) seen = frame - 8;
            while (seen != frame) at[++seen & 7] = total;
            total += bytes;
            return total - at[(frame + 2) & 7] <= cap;   // six frames; the card is three behind at most
        }
    };
    struct RingBuf {
        Ref<ID3D11Buffer> buf;
        Lap lap;
        size_t cap = 0, cursor = 0;
        u32 gen = 1;
        UINT upload(ID3D11Device* dev, ID3D11DeviceContext* ctx, UINT bind, const void* data, size_t bytes,
            size_t align = 256, size_t minCap = 1u << 19) {
            if (!bytes) return 0;
            const size_t aligned = (bytes + align - 1) & ~(align - 1);
            if (!buf || aligned > cap) {
                cap = std::max(aligned * 4, minCap);
                cursor = 0;
                lap = {};
                gen++;
                D3D11_BUFFER_DESC b{};
                b.ByteWidth = UINT(cap);
                b.BindFlags = bind;
                b.Usage = D3D11_USAGE_DYNAMIC;
                b.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
                dev->CreateBuffer(&b, nullptr, &buf);
            }
            const bool wrap = cursor + aligned > cap, free = lap.free(aligned + (wrap ? cap - cursor : 0), cap);
            if (wrap) { cursor = 0; gen++; }
            D3D11_MAPPED_SUBRESOURCE m;
            if (SUCCEEDED(ctx->Map(buf.p, 0, wrap && !free ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE, 0, &m))) {
                memcpy(static_cast<u8*>(m.pData) + cursor, data, bytes);
                ctx->Unmap(buf.p, 0);
            }
            const UINT ofs = UINT(cursor);
            cursor += aligned;
            return ofs;
        }
    };
    struct DefaultRingBuf {
        Ref<ID3D11Buffer> buf;
        Lap lap;
        size_t cap = 0, cursor = 0;
        UINT upload(ID3D11Device* dev, ID3D11DeviceContext1* ctx, UINT bind, const void* data, size_t bytes,
            size_t align = 16, size_t minCap = 1u << 22) {
            if (!bytes) return 0;
            const size_t aligned = (bytes + align - 1) & ~(align - 1);
            if (!buf || aligned > cap) {
                cap = std::max(aligned * 4, minCap);
                cursor = 0;
                lap = {};
                D3D11_BUFFER_DESC b{};
                b.ByteWidth = UINT(cap);
                b.BindFlags = bind;
                b.Usage = D3D11_USAGE_DEFAULT;
                dev->CreateBuffer(&b, nullptr, &buf);
            }
            const bool wrap = cursor + aligned > cap, free = lap.free(aligned + (wrap ? cap - cursor : 0), cap);
            if (wrap) cursor = 0;
            const D3D11_BOX box{UINT(cursor), 0, 0, UINT(cursor + bytes), 1, 1};
            ctx->UpdateSubresource1(buf.p, 0, &box, data, 0, 0,
                wrap && !free ? D3D11_COPY_DISCARD : D3D11_COPY_NO_OVERWRITE);
            const UINT ofs = UINT(cursor);
            cursor += aligned;
            return ofs;
        }
    };
    RingBuf frameCbRing, instRing, polyRing, uiRing, postCbRing, rectCbRing;
    DefaultRingBuf worldIbRing;
    UINT frameCbOfs16 = 0, frameCbCnt16 = (sizeof(FrameCb) + 255) / 256 * 16;
    ID3D11Buffer* activeWorldIb = nullptr;
    UINT worldIbByteOfs = 0;
    Ref<ID3D11Buffer> worldVb, candyVb, inlineIb, objBuf;
    u64 candyVbKey = 0;
    bool candyVbReady = false;
    bool hasSky = false;
    Ref<ID3D11ShaderResourceView> objSrv;
    size_t objCap = 0, objCursor = 0;
    Lap objLap;
    Ref<ID3D11RasterizerState> raster[3][2], rasterUi;
    std::array<Ref<ID3D11BlendState>, 512> blends;
    Ref<ID3D11DepthStencilState> depth[2][2], depthOff;
    Ref<ID3D11ShaderResourceView> white, grey, nothing, flatNormal, lightmapSrv, gridSrv;
    Tex font;
    FontAtlas fontAtlas;
    std::vector<Tex> textures;
    std::unordered_map<std::string, int> texIndex;
    std::vector<GpuMaterial> mats;
    std::unordered_map<std::string, int> matIndex;
    std::vector<std::unique_ptr<Model>> models;
    std::unordered_map<std::string, int> modelIndex;
    std::vector<std::vector<std::pair<std::string, int>>> skins;
    std::unordered_map<std::string, int> skinIndex;
    const Map* map = nullptr;
    std::vector<u32> tris;   // the map's triangles, see turnTriangles
    FacingCorners split;   // their corners
    Ref<ID3D11Buffer> stillVb;   // for PsLaidStill, made when a material is first seen
    Ref<ID3D11ShaderResourceView> stillLight, stillFrom;
    bool stillTried = false;
    std::vector<Group> groups;
    std::vector<int> surfGroup;   // map surface index -> groups[] index (-1 for inline/sprite/nodraw)
    std::vector<u8> surfIsMega;
    struct MegaBakeDraw { int groupIdx; u32 first, count; };
    std::vector<std::vector<MegaBakeDraw>> megaBakePages;
    Ref<ID3D11Buffer> megaBakeIb;
    Ref<ID3D11Texture2D> megaTex;
    Ref<ID3D11ShaderResourceView> lightSrv;   // the light maps as they are drawn, see bakeLight
    u64 lightKey = 0;
    Ref<ID3D11ShaderResourceView> megaSrv;
    std::vector<Ref<ID3D11RenderTargetView>> megaSliceRtv;
    int megaRes = 0, megaPages = 0;
    u64 megaKey = 0;
    bool megaReady = false;
    std::vector<int> visOrder;
    std::vector<u32> worldIndices;
    u32 candyFirst = 0, candyCount = 0;
    int candyMaterial = -1;
    u32 megaFirst = 0, megaCount = 0;
    int megaMaterial = -1;
    int visCluster = -2;
    u8 visArea[32] = {};
    bool visDirty = true;
    bool visCandy = false;
    bool visTinted = false;
    bool visMega = false;
    bool visClusterFullPvs = false;
    struct ClusterCache {
        bool valid = false, tooBig = false;
        Ref<ID3D11Buffer> ib;
        bool candy = false, tinted = false, mega = false;
        u8 area[32] = {};
        u32 candyFirst = 0, candyCount = 0;
        u32 megaFirst = 0, megaCount = 0;
        struct Span { u32 group, first, count; };
        std::vector<Span> spans;
        std::vector<int> sprites;
    };
    std::vector<ClusterCache> clusterCache;
    Vec3 visOrigin{1e9f, 0, 0};
    Axis visAxis{};
    float visFovX = 0, visFovY = 0;
    float visGuardCos = 1.0f;
    std::vector<u8> visMark;
    std::vector<RefEntity> ents;
    std::vector<PolyVert> polys;
    struct PolyRun {
        int material;
        u32 first, count;
        double time;
    };
    std::vector<PolyRun> runs;
    int numLights = 0;
    FrameCb fcb{};
    std::vector<UiItem> ui;
    struct UiRun {
        int tex;
        u32 first, count;
        RECT clip;
    };
    std::vector<RECT> clips;
    GlyphCache glyphs;
    Ref<ID3D11Texture2D> glyphTex;
    Ref<ID3D11ShaderResourceView> glyphSrv;
    std::vector<UiRun> uiRuns;
    std::vector<Item> items;
    struct Key { u64 k; u32 i; };
    struct Standing { int material, fog; u32 first, count; int order; };   // a movable piece of the map that does not move
    std::vector<Standing> standing;
    struct Cmd {
        ID3D11ShaderResourceView *tex, *nrm;
        ID3D11SamplerState* sm;
        ID3D11BlendState* bs;
        ID3D11DepthStencilState* ds;
        ID3D11PixelShader* ps;
        u32 stage;   // where its constants are
        u8 fixed, solid, simpleVs, solidIdx;   // fixed: kept cbuffer; simpleVs: VsWorldStatic; solidIdx: 0..15 or one of these
    };
    enum : u8 { kSolidMaterial = 16, kSolidLaid = 64, kSolidMega = 0xfe, kSolidNone = 0xff };   // laid: + direct, 2 light maps, 4 fog
    static_assert(sizeof(Cmd) == 56);
    struct Draw {
        const Item* it;
        ID3D11RasterizerState* rs;
        u64 key;   // drawing order
        int kind;
        u32 first, count, cmd, cmds;
        u32 instFirst = 0, instCount = 1;
        int groupIdx = -2;   // -1: merged candySolid, >=0: groups[groupIdx], -2: non-world
    };
    std::vector<Key> order;
    std::vector<Cmd> cmds;
    std::vector<Draw> draws;
    std::vector<ObjCb> modelObjs;
    std::vector<u32> instIds;

    struct Constants {   // small blocks for the programs, collected here and sent in one go
        Bytes data;
        size_t used = 0, cap = 0, gpuCursor = 0;
        Lap lap;
        u32 gpuBase16 = 0;
        Ref<ID3D11Buffer> buf;
        std::array<std::pair<u64, u32>, 256> seen;
        u32 gen = 1;

        void clear() {
            used = 0;
            gpuBase16 = 0;
            seen.fill({0, ~0u});
            gen++;
        }

        u32 push(const void* p, size_t n) {   // returns the place in units of 16 bytes
            const size_t o = used, e = o + ((n + 255) & ~size_t(255));
            if (e > data.size()) data.resize(e * 2);
            memcpy(&data[o], p, n);
            used = e;
            return u32(o / 16);
        }

        static u64 hashStage(const StageData& s) {
            static_assert(sizeof(StageData) % 4 == 0);
            u32 w[sizeof(StageData) / 4];
            memcpy(w, &s, sizeof s);
            u64 h = 1469598103934665603ull;
            for (u32 x : w) h = (h ^ x) * 1099511628211ull;
            return h ^ (h >> 29);
        }

        u32 pushStageHashed(const StageData& s, u64 h) {
            auto& e = seen[h & 255];
            if (e.second != ~0u && e.first == h && !memcmp(&data[size_t(e.second) * 16], &s, sizeof s)) return e.second;
            e = {h, push(&s, sizeof s)};
            return e.second;
        }

        u32 pushStage(const StageData& s) {   // most of the world shares a handful of these
            return pushStageHashed(s, hashStage(s));
        }
    } ring, kept;

    // The map's part of a frame. It is put together once and used again until you see another part of the map, a texture
    // arrives or a setting changes.
    struct World {
        std::vector<Item> items;
        std::vector<Cmd> cmds;
        std::vector<Draw> draws;
        struct Moving { u32 cmd; const Item* it; size_t stage; };
        std::vector<Moving> moving;   // light that pulses, textures that scroll: these are renewed every frame
        struct Range { ID3D11RasterizerState* rs; u32 first, count, cmd; bool bent; };
        std::vector<Range> solid;   // for the depth pass
        u64 key = 0;
        u32 spanVer = 0, loaded = 0;
        bool skipPrepass = false;
    } wd;
    u32 seenVersion = 1, texVersion = 1;   // texVersion: goes up when a texture of the map changes
    std::vector<u8> onMap;   // which textures those are
    std::vector<std::vector<int>> inlineGroups;   // by movable piece of the map
    std::unordered_map<u64, std::vector<int>> skinFor;
    struct Fog {
        float c[4] = {};
        Vec3 mn, mx;
        bool read = false;
    };
    std::vector<Fog> fogs;
    std::vector<int> spriteGroups;
    struct Query {   // when the card began and finished a picture
        Ref<ID3D11Query> dis, a, b, mid[6];
        bool live = false, open = false, full = false, waited = false;
        i64 began = 0;
        double sent = 0;
        u32 frame = 0;
    } queries[8];
    u32 readAt = 1;   // the next picture whose times we want
    Pacer pacer;
    // The card's clock in terms of ours: the graphics system of Windows knows both. If it does not tell, by the moment we notice
    // that a picture is finished, the earliest of the last seconds.
    double clockGap = 1e18, clockAsked = -1e9;
    UINT clockCard = 0;
    LONG (WINAPI *clockAsk)(void*) = nullptr;
    bool clockTold = false;

    void clockStart(const LUID& card) {
        HMODULE m = GetModuleHandleW(L"gdi32.dll");
        auto open = m ? reinterpret_cast<LONG (WINAPI*)(void*)>(reinterpret_cast<void*>(GetProcAddress(m, "D3DKMTOpenAdapterFromLuid"))) : nullptr;
        struct { LUID card; UINT handle; } o{card, 0};
        if (!open || open(&o)) return;
        clockCard = o.handle;
        clockAsk = reinterpret_cast<LONG (WINAPI*)(void*)>(reinterpret_cast<void*>(GetProcAddress(m, "D3DKMTQueryClockCalibration")));
    }

    double ours(double card, double now) {
        if (clockAsk && now - clockAsked > 500) {
#pragma pack(push, 4)
            struct { UINT card, node, physical; UINT64 rate, card0, ours0; UINT flags, more[9]; } q{};
#pragma pack(pop)
            q.card = clockCard;
            LARGE_INTEGER t, f;
            clockAsked = now;
            if (clockAsk(&q) == 0 && q.rate) {
                QueryPerformanceCounter(&t);
                QueryPerformanceFrequency(&f);
                clockGap = nsToMs(nowNs()) - double(t.QuadPart - i64(q.ours0)) * 1000 / double(f.QuadPart) - double(q.card0) * 1000 / double(q.rate);
                clockTold = true;
            } else clockAsk = nullptr;
        }
        if (clockTold && std::fabs(card + clockGap - now) > 2000) { clockTold = false; clockAsk = nullptr; }   // these are two different clocks
        if (!clockTold) {
            if (now - card < clockGap || now - clockAsked > 2000) { clockGap = now - card; clockAsked = now; }
        }
        return card + clockGap;
    }
    bool passes = false;

    int marks = 0;

    // The times of all pictures the card has finished since the last call.
    void readTimes(FrameStats& stats) {
        for (; int(readAt) <= sent; readAt++) {
            auto& o = queries[readAt & 7];
            if (!o.live || o.frame != readAt) continue;   // this one was not measured
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj;
            UINT64 a = 0, b = 0;
            auto* c = ctx.p;
            const HRESULT hr = c->GetData(o.dis.p, &dj, sizeof dj, D3D11_ASYNC_GETDATA_DONOTFLUSH);
            if (hr == S_FALSE || (hr == S_OK && (c->GetData(o.a.p, &a, 8, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK
                || c->GetData(o.b.p, &b, 8, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK))) return;   // and none after it either
            o.live = false;
            if (FAILED(hr) || dj.Disjoint || b <= a || !dj.Frequency) continue;
            const double unit = 1000 / double(dj.Frequency), now = nsToMs(nowNs()), start = ours(double(a) * unit, now), end = ours(double(b) * unit, now);
            pacer.finished(readAt, start, end, o.sent, o.waited);
            gpuMs = end - start;
            stats.delayMs = end - nsToMs(o.began);
            if (o.full) {
                UINT64 t[8] = {a, 0, 0, 0, 0, 0, 0, b};
                bool ok = true;
                for (int i = 0; i < 6; i++)
                    ok &= c->GetData(o.mid[i].p, &t[i + 1], 8, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK;
                if (ok) {
                    auto ms = [&](int from, int to) { return float(double(t[to] - t[from]) * unit); };
                    for (int i = 0; i < 7; i++) stats.part[i] = ms(i, i + 1);
                    stats.pass[0] = ms(0, 4);
                    for (int i = 1; i < 4; i++) stats.pass[i] = ms(i + 3, i + 4);
                }
            }
        }
    }

    void mark(int i) {   // the card has finished part i; parts left out in between count as empty
        if (auto& q = queries[(sent + 1) & 7]; passes && q.open) while (marks <= i) ctx->End(q.mid[marks++].p);
    }

    // Has the driver send what it has so far. Asking for a marker makes its own thread do that; with Flush the game would
    // have to wait for that thread first.
    void sendOff() {
        if (!marker) {
            const D3D11_QUERY_DESC q{D3D11_QUERY_EVENT, 0};
            if (FAILED(dev->CreateQuery(&q, &marker))) { ctx->Flush(); return; }
        }
        ctx->End(marker.p);
        ctx->GetData(marker.p, nullptr, 0, 0);
    }

    Ref<ID3D11Query> marker;
    Ref<ID3D11Query> fences[8];
    int sent = 0;
    i64 sentAt = 0, beganAt = 0, beganFrame = 0;
    bool held = false;   // the picture in the making was started late on purpose
    i64 frameStart = 0;
    double gpuMs = 0;

    // A picture on its way to the disk. The card copies it, a few frames later it can be read, and another thread packs it.
    struct Shot {
        std::string path;
        Ref<ID3D11Texture2D> tex;
        D3D11_MAPPED_SUBRESOURCE at{};
        std::future<bool> writing;
        int age = 0;
    } shot;

    void shotStep(bool wait = false) {   // just before a frame is shown: afterwards the picture may be gone
        auto& s = shot;
        if (s.path.empty()) return;
        D3D11_TEXTURE2D_DESC t;
        if (!s.tex) {
            back.tex->GetDesc(&t);
            t.Usage = D3D11_USAGE_STAGING;
            t.BindFlags = 0;
            t.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            t.MiscFlags = 0;
            if (FAILED(dev->CreateTexture2D(&t, nullptr, &s.tex))) { s = {}; return; }
            ctx->CopyResource(s.tex.p, back.tex.p);
            s.age = 0;
            if (!wait) return;
        }
        if (!s.writing.valid()) {
            if (++s.age < 4 && !wait) return;
            const HRESULT hr = ctx->Map(s.tex.p, 0, D3D11_MAP_READ, wait ? 0u : UINT(D3D11_MAP_FLAG_DO_NOT_WAIT), &s.at);
            if (hr == DXGI_ERROR_WAS_STILL_DRAWING) return;
            if (FAILED(hr)) { s = {}; return; }
            s.tex->GetDesc(&t);
            s.writing = std::async(std::launch::async, [path = s.path, at = s.at, w = t.Width, h = t.Height] {
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
                Bytes px(size_t(w) * h * 4);
                for (UINT y = 0; y < h; y++) memcpy(&px[size_t(y) * w * 4], static_cast<const u8*>(at.pData) + size_t(y) * at.RowPitch, size_t(w) * 4);
                return savePng(path, int(w), int(h), px.data());
            });
            if (!wait) return;
        }
        if (!wait && s.writing.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        const bool ok = s.writing.get();
        ctx->Unmap(s.tex.p, 0);
        logf("%s %s", ok ? "saved" : "could not save", s.path.c_str());
        s = {};
    }

    // ---- device ----
    bool createDevice(Renderer& r) {
        D3D_FEATURE_LEVEL fl[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
        Ref<ID3D11Device> d0;
        Ref<ID3D11DeviceContext> c0;
        if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, fl,
            2, D3D11_SDK_VERSION, &d0, nullptr, &c0)))
            return false;
        if (FAILED(d0->QueryInterface(IID_PPV_ARGS(&dev))) || FAILED(c0->QueryInterface(IID_PPV_ARGS(&ctx))))
            return false;
        Ref<IDXGIDevice1> dx;
        dev->QueryInterface(IID_PPV_ARGS(&dx));
        const UINT lat = UINT(std::clamp(cur.maxFrameLatency, 1, 3));
        dx->SetMaximumFrameLatency(lat);
        dx->SetGPUThreadPriority(7);
        Ref<IDXGIAdapter> ad;
        dx->GetAdapter(&ad);
        DXGI_ADAPTER_DESC desc;
        ad->GetDesc(&desc);
        char nm[128];
        WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, nm, 128, nullptr, nullptr);
        r.adapterName = nm;
        clockStart(desc.AdapterLuid);
        if (hwnd) {
            Ref<IDXGIFactory5> f;
            if (FAILED(ad->GetParent(IID_PPV_ARGS(&f)))) return false;
            BOOL t = FALSE;
            f->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &t, sizeof t);
            tearing = t;
            DXGI_SWAP_CHAIN_DESC1 sd{};
            sd.Width = UINT(w);
            sd.Height = UINT(h);
            sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            sd.SampleDesc.Count = 1;
            sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            sd.BufferCount = 4;
            sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
            sd.Scaling = DXGI_SCALING_NONE;
            sd.Flags = swapFlags();
            Ref<IDXGISwapChain1> s1;
            if (FAILED(f->CreateSwapChainForHwnd(dev.p, hwnd, &sd, nullptr, nullptr, &s1))) return false;
            f->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
            s1->QueryInterface(IID_PPV_ARGS(&swap));
            swap->SetMaximumFrameLatency(lat);
            waitable = swap->GetFrameLatencyWaitableObject();
        }
        return true;
    }

    UINT swapFlags() const {
        return UINT(DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT)
            | (tearing ? UINT(DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING) : 0u);
    }

    Ref<ID3D11Buffer> buffer(UINT size, UINT bind, const void* data, bool dynamic, UINT misc = 0) {
        D3D11_BUFFER_DESC b{};
        b.ByteWidth = size;
        b.BindFlags = bind;
        b.Usage = dynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_IMMUTABLE;
        b.CPUAccessFlags = dynamic ? UINT(D3D11_CPU_ACCESS_WRITE) : 0u;
        b.MiscFlags = misc;
        D3D11_SUBRESOURCE_DATA s{data, 0, 0};
        Ref<ID3D11Buffer> r;
        dev->CreateBuffer(&b, data ? &s : nullptr, &r);
        return r;
    }

    void upload(ID3D11Buffer* b, const void* data, size_t n) {
        D3D11_MAPPED_SUBRESOURCE m;
        if (n && SUCCEEDED(ctx->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            memcpy(m.pData, data, n);
            ctx->Unmap(b, 0);
        }
    }

    void uploadGrow(Ref<ID3D11Buffer>& b, size_t& cap, UINT bind, const void* data, size_t n) {
        if (n > cap || !b) {
            cap = std::max(n * 3 / 2, size_t(1) << 18) & ~size_t(255);
            b = buffer(UINT(cap), bind, nullptr, true);
        }
        upload(b.p, data, n);
    }

    u32 uploadModelObjs() {
        if (modelObjs.empty()) return 0;
        const size_t need = modelObjs.size();
        if (need > objCap || !objBuf) {
            objCap = std::max(need * 4, size_t(16384));
            objCursor = 0;
            objLap = {};
            D3D11_BUFFER_DESC b{};
            b.ByteWidth = UINT(objCap * sizeof(ObjCb));
            b.Usage = D3D11_USAGE_DYNAMIC;
            b.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            b.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            b.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
            b.StructureByteStride = sizeof(ObjCb);
            objBuf = {};
            objSrv = {};
            if (SUCCEEDED(dev->CreateBuffer(&b, nullptr, &objBuf))) {
                D3D11_SHADER_RESOURCE_VIEW_DESC v{};
                v.Format = DXGI_FORMAT_UNKNOWN;
                v.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
                v.Buffer.NumElements = UINT(objCap);
                dev->CreateShaderResourceView(objBuf.p, &v, &objSrv);
            }
        }
        const bool wrap = objCursor + need > objCap, free = objLap.free(need + (wrap ? objCap - objCursor : 0), objCap);
        if (wrap) objCursor = 0;
        D3D11_MAPPED_SUBRESOURCE m;
        if (objBuf && SUCCEEDED(ctx->Map(objBuf.p, 0, wrap && !free ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE, 0, &m))) {
            memcpy(static_cast<u8*>(m.pData) + objCursor * sizeof(ObjCb), modelObjs.data(), need * sizeof(ObjCb));
            ctx->Unmap(objBuf.p, 0);
        }
        const u32 base = u32(objCursor);
        objCursor += need;
        return base;
    }

    Ref<ID3D11Texture2D> target(DXGI_FORMAT f, int tw, int th, UINT samples, UINT bind) {
        D3D11_TEXTURE2D_DESC t{};
        t.Width = UINT(tw);
        t.Height = UINT(th);
        t.MipLevels = t.ArraySize = 1;
        t.Format = f;
        t.SampleDesc.Count = samples;
        t.BindFlags = bind;
        Ref<ID3D11Texture2D> r;
        dev->CreateTexture2D(&t, nullptr, &r);
        return r;
    }

    Target& need(Target& t, DXGI_FORMAT f, int tw, int th, int samples = 1, bool read = true) {   // made on first use
        if (!t.tex) {
            t.tex = target(f, std::max(tw, 1), std::max(th, 1), UINT(samples), UINT(D3D11_BIND_RENDER_TARGET)
                | (read ? UINT(D3D11_BIND_SHADER_RESOURCE) : 0u));
            dev->CreateRenderTargetView(t.tex.p, nullptr, &t.rtv);
            if (read) dev->CreateShaderResourceView(t.tex.p, nullptr, &t.srv);
        }
        return t;
    }

    static constexpr DXGI_FORMAT kFinal = DXGI_FORMAT_R8G8B8A8_UNORM, kLight = DXGI_FORMAT_R10G10B10A2_UNORM;

    void createTargets() {
        rw = std::max(16, int(float(w) * cur.renderScale));
        rh = std::max(16, int(float(h) * cur.renderScale));
        if (swap)
            swap->GetBuffer(0, IID_PPV_ARGS(&back.tex));
        else
            back.tex = target(kFinal, w, h, 1, D3D11_BIND_RENDER_TARGET);
        dev->CreateRenderTargetView(back.tex.p, nullptr, &back.rtv);
        UINT ms = UINT(std::max(1, cur.msaa)), q = 0;
        while (ms > 1 && (FAILED(dev->CheckMultisampleQualityLevels(kLight, ms, &q)) || !q)) ms /= 2;
        cur.msaa = int(ms);
        depthTex = target(DXGI_FORMAT_D32_FLOAT, rw, rh, ms, D3D11_BIND_DEPTH_STENCIL);
        dev->CreateDepthStencilView(depthTex.p, nullptr, &dsv);
    }

    // Bloom needs the light as it is, brighter than white. Without it every colour is final the moment it is drawn, and
    // only sharpening, scaling, or CMAA2 need one more pass.
    // ---- skies and small pictures ----
    Scenery scenery;
    std::string mapBox;   // the names of the pictures this map has for its sky
    struct Sample { int material = -1, w = 0, h = 0; Ref<ID3D11RenderTargetView> to; ID3D11ShaderResourceView* srv = nullptr; u64 is = 0, want = 1; float c[4] = {}; };
    std::map<u32, Sample> samples;   // 0: skies, 1: map materials, 2: player materials
    int sampleSeed = 1;
    struct FileSample { int material = -1; std::future<Image> loading; bool tried = false; };
    std::map<std::string, FileSample> fileSamples;

    void updateSky(const RenderSettings& set) {
        SkyWish w;
        const Look& l = set.look;
        w.kind = l.sky;
        if (l.sky == SKY_MAP && !mapBox.empty()) {
            w.kind = SKY_SIDES;
            w.file = mapBox;
        } else if (l.sky == SKY_PICTURE) {
            w.file = l.skyFile;
        } else if (l.sky > SKY_COLOUR) {
            w.seed = l.skySeed;
            if (l.sky <= SKY_DUSK) { w.sun = l.sky == SKY_DUSK ? 0 : l.skySun; w.clouds = l.skyClouds; }
            if (l.sky == SKY_STUDIO) memcpy(w.tone, l.skyColor, sizeof w.tone);
        }
        if (w.kind > SKY_COLOUR && w.kind != SKY_SIDES) w.size = l.sky == SKY_STUDIO ? 512 : set.skyPixels;
        scenery.wantSky(w);
        scenery.work();
    }

    int sample(u32 id, int w, int h, u64 want, const float c[4]) {
        Sample& s = samples[id];
        s.want = want;
        if (c) memcpy(s.c, c, sizeof s.c);
        if (s.material >= 0) return s.material;
        D3D11_TEXTURE2D_DESC t{};
        t.Width = UINT(w);
        t.Height = UINT(h);
        t.ArraySize = 1;
        t.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        t.SampleDesc.Count = 1;
        t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        t.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        D3D11_RENDER_TARGET_VIEW_DESC r{};
        r.Format = t.Format;
        r.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        Ref<ID3D11Texture2D> x;
        Tex tex;
        if (FAILED(dev->CreateTexture2D(&t, nullptr, &x)) || FAILED(dev->CreateRenderTargetView(x.p, &r, &s.to))
            || FAILED(dev->CreateShaderResourceView(x.p, nullptr, &tex.srv))) return -1;
        s.w = w;
        s.h = h;
        s.srv = tex.srv.p;
        return s.material = pictureMaterial(std::move(tex));
    }

    int pictureMaterial(Tex t) {
        GpuMaterial g;
        g.kind = Surface::Ui;
        g.m.name = "picture";
        g.m.stages.emplace_back();
        GpuStage s;
        s.tex.push_back(int(textures.size()));
        textures.push_back(std::move(t));   // nothing in the world uses it, so nothing there has to be made again
        g.stages.push_back(std::move(s));
        mats.push_back(std::move(g));
        return int(mats.size()) - 1;
    }

    void paintSamples() {   // before a frame, a few at a time
        int n = 8;
        for (auto& [id, s] : samples) {
            if (s.is == s.want || !s.to) continue;
            if (!n--) return;
            s.is = s.want;
            const int k = int(id & 0xffff);
            if (id >> 16 == 0) {
                SkyWish w;
                w.kind = k;
                w.seed = sampleSeed;
                memcpy(w.tone, s.c, sizeof w.tone);
                scenery.paintSky(s.to.p, s.w, s.h, w);
            } else if (id >> 16 == 1)
                scenery.paintSurface(s.to.p, s.w, k, s.c);
            else {
                const float cb[8] = {s.c[0], s.c[1], s.c[2], float(k), float(s.w)};
                scenery.pass(psSwatch.p, {s.to.p}, s.w, s.h, cb, sizeof cb);
            }
            ctx->GenerateMips(s.srv);
        }
    }

    void choosePath(const RenderSettings& set) {
        direct = !(set.bloom && set.look.bloom > 0);
        finish = direct && (set.sharpen > 0 || rw != w || rh != h || (set.cmaa && cur.msaa == 1));
    }

    Target& sceneTarget() {   // where the scene ends up, with one colour a pixel
        return !direct ? need(light, kLight, rw, rh) : finish ? need(flat, kFinal, rw, rh) : back;
    }

    ID3D11RenderTargetView* drawTarget() {
        if (cur.msaa <= 1) return sceneTarget().rtv.p;
        return direct ? need(msFinal, kFinal, rw, rh, cur.msaa, false).rtv.p
            : need(msLight, kLight, rw, rh, cur.msaa, true).rtv.p;
    }

    void dropTargets() {
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        ctx->ClearState();
        for (Target* t : {&back, &msFinal, &flat, &msLight, &light, &bloom[0], &bloom[1], &mask, &maskMs, &cmaaSrc})
            *t = {};
        maskFmt = DXGI_FORMAT_UNKNOWN;
        showroom.drop();
        depthTex = {};
        dsv = {};
        ctx->Flush();
    }

    Ref<ID3D11ShaderResourceView> solid(u32 rgba) {
        MipChain m;
        m.w = m.h = 1;
        m.levels.push_back(Bytes(4));
        memcpy(m.levels[0].data(), &rgba, 4);
        return upload(m);
    }

    Ref<ID3D11ShaderResourceView> upload(const MipChain& m) {
        D3D11_TEXTURE2D_DESC t{};
        t.Width = UINT(m.w);
        t.Height = UINT(m.h);
        t.MipLevels = UINT(m.levels.size());
        t.ArraySize = 1;
        t.Format = m.bc7 ? DXGI_FORMAT_BC7_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
        t.SampleDesc.Count = 1;
        t.Usage = D3D11_USAGE_IMMUTABLE;
        t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        std::vector<D3D11_SUBRESOURCE_DATA> s;
        s.reserve(m.levels.size());
        for (size_t i = 0; i < m.levels.size(); i++) {
            const UINT mw = UINT(std::max(m.w >> i, 1));
            const UINT pitch = m.bc7 ? ((mw + 3u) / 4u) * 16u : mw * 4u;
            s.push_back({m.levels[i].data(), pitch, 0});
        }
        Ref<ID3D11Texture2D> x;
        Ref<ID3D11ShaderResourceView> v;
        if (SUCCEEDED(dev->CreateTexture2D(&t, s.data(), &x))) dev->CreateShaderResourceView(x.p, nullptr, &v);
        return v;
    }

    void createStates() {
        auto vs = [&](const ShaderCode& c, Ref<ID3D11VertexShader>& o) { dev->CreateVertexShader(c.p, c.n, nullptr, &o); };
        auto ps = [&](const ShaderCode& c, Ref<ID3D11PixelShader>& o) { dev->CreatePixelShader(c.p, c.n, nullptr, &o); };
        for (size_t i = 0; i < std::size(psSolid); i++) ps(kPsSolid[i], psSolid[i]);
        for (size_t i = 0; i < std::size(psStage); i++) ps(kPsStage[i], psStage[i]);
        for (size_t i = 0; i < std::size(psOutline); i++) ps(kPsOutline[i], psOutline[i]);
        for (size_t i = 0; i < 2; i++) {
            ps(kPsPlayerStyled[i], psPlayerStyled[i]);
            ps(kPsSky[i], psSky[i]);
            ps(kPsEdge[i], psEdge[i]);
        }
        vs(kVsWorld[0], vsWorld);
        vs(kVsWorldStatic[0], vsWorldStatic);
        for (size_t i = 0; i < 2; i++) vs(kVsMega[i], vsMega[i]);
        vs(kVsDepth[0], vsDepth);
        vs(kVsCandyBaked[0], vsCandyBaked);
        ps(kPsCandyTrivial[0], psCandyTrivial);
        for (size_t i = 0; i < std::size(psMaterial); i++) ps(kPsMaterial[i], psMaterial[i]);
        for (size_t i = 0; i < std::size(psLaid); i++) ps(kPsLaid[i], psLaid[i]);
        for (size_t i = 0; i < std::size(psSkyView); i++) ps(kPsSkyView[i], psSkyView[i]);
        for (size_t i = 0; i < std::size(vsLaid); i++) vs(kVsLaid[i], vsLaid[i]);
        ps(kPsSwatch[0], psSwatch);
        vs(kVsModel[0], vsModel);
        vs(kVsPoly[0], vsPoly);
        vs(kVsUi[0], vsUi);
        vs(kVsFull[0], vsFull);
        vs(kVsRects[0], vsRects);
        vs(kVsEdge[0], vsEdge);
        vs(kVsMegaBake[0], vsMegaBake);
        ps(kPsMaskResolve[0], psMaskResolve);
        ps(kPsUi[0], psUi);
        ps(kPsPost[0], psPost);
        ps(kPsPostMs[0], psPostMs);
        ps(kPsFinish[0], psFinish);
        ps(kPsBright[0], psBright);
        ps(kPsBrightMs[0], psBrightMs);
        ps(kPsBlur[0], psBlur);
        for (size_t i = 0; i < 2; i++) ps(kPsMegaBake[i], psMegaBake[i]);
        ps(kPsMegaDilate[0], psMegaDilate);
        ps(kPsLightPage[0], psLightPage);
        for (size_t i = 0; i < 4; i++) vs(kVsLaidStill[i], vsLaidStill[i]);
        for (size_t i = 0; i < 16; i++) ps(kPsLaidStill[i], psLaidStill[i]);
        vs(kVsLightBake[0], vsLightBake);
        ps(kPsLightBake[0], psLightBake);
        for (size_t i = 0; i < 4; i++) ps(kPsMegaSolid[i], psMegaSolid[i]);
        ps(kPsCmaaBlend[0], psCmaaBlend);
        auto E = [](const char* n, UINT i, DXGI_FORMAT f, UINT o) {
            return D3D11_INPUT_ELEMENT_DESC{n, i, f, 0, o, D3D11_INPUT_PER_VERTEX_DATA, 0};
        };
        D3D11_INPUT_ELEMENT_DESC a[] = {E("POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0),
            E("TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 12), E("TEXCOORD", 1, DXGI_FORMAT_R32G32B32_FLOAT, 20),
            E("NORMAL", 0, DXGI_FORMAT_R8G8B8A8_SNORM, 32), E("COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 36),
            E("TANGENT", 0, DXGI_FORMAT_R8G8B8A8_SNORM, 40)};
        dev->CreateInputLayout(a, 6, kVsWorld[0].p, kVsWorld[0].n, &ilWorld);
        dev->CreateInputLayout(a, 1, kVsDepth[0].p, kVsDepth[0].n, &ilDepth);
        D3D11_INPUT_ELEMENT_DESC cb[] = {E("POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0),
            E("COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 12)};
        dev->CreateInputLayout(cb, 2, kVsCandyBaked[0].p, kVsCandyBaked[0].n, &ilCandy);
        D3D11_INPUT_ELEMENT_DESC sl[] = {E("POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0), E("AT", 0, DXGI_FORMAT_R32G32_FLOAT, 12),
            E("INFO", 0, DXGI_FORMAT_R8G8B8A8_UINT, 20), E("COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 24), E("NORMAL", 0, DXGI_FORMAT_R8G8B8A8_SNORM, 28)};
        dev->CreateInputLayout(sl, 5, kVsLaidStill[0].p, kVsLaidStill[0].n, &ilStill);
        D3D11_INPUT_ELEMENT_DESC bl[] = {E("POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0), E("WHERE", 0, DXGI_FORMAT_R32G32B32_FLOAT, 8),
            E("NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 20), E("PAGE", 0, DXGI_FORMAT_R32G32B32_FLOAT, 32), E("FACING", 0, DXGI_FORMAT_R32_UINT, 44)};
        dev->CreateInputLayout(bl, 5, kVsLightBake[0].p, kVsLightBake[0].n, &ilBake);
        D3D11_INPUT_ELEMENT_DESC b[] = {E("POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0),
            E("TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 12), E("COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 20)};
        dev->CreateInputLayout(b, 3, kVsPoly[0].p, kVsPoly[0].n, &ilPoly);
        auto I = [](const char* n, UINT i, DXGI_FORMAT f, UINT o) {
            return D3D11_INPUT_ELEMENT_DESC{n, i, f, 0, o, D3D11_INPUT_PER_INSTANCE_DATA, 1};
        };
        D3D11_INPUT_ELEMENT_DESC md[] = {I("OBJID", 0, DXGI_FORMAT_R32_UINT, 0)};
        dev->CreateInputLayout(md, 1, kVsModel[0].p, kVsModel[0].n, &ilModel);
        const auto F4 = DXGI_FORMAT_R32G32B32A32_FLOAT;
        D3D11_INPUT_ELEMENT_DESC c[] = {I("PLACE", 0, F4, 0), I("TURN", 0, F4, 16), I("UV", 0, F4, 32),
            I("SHAPE", 0, F4, 48), I("COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 64),
            I("COLOR", 1, DXGI_FORMAT_R8G8B8A8_UNORM, 68), I("MISC", 0, DXGI_FORMAT_R32G32_FLOAT, 72), I("MORE", 0, F4, 80)};
        dev->CreateInputLayout(c, 8, kVsUi[0].p, kVsUi[0].n, &ilUi);
        auto samp = [&](bool wrap, bool aniso, Ref<ID3D11SamplerState>& out) {
            D3D11_SAMPLER_DESC s{};
            s.Filter = aniso ? D3D11_FILTER_ANISOTROPIC : D3D11_FILTER_MIN_MAG_MIP_LINEAR;
            s.MaxAnisotropy = 16;
            s.AddressU = s.AddressV = s.AddressW = wrap ? D3D11_TEXTURE_ADDRESS_WRAP : D3D11_TEXTURE_ADDRESS_CLAMP;
            s.MaxLOD = D3D11_FLOAT32_MAX;
            s.ComparisonFunc = D3D11_COMPARISON_NEVER;
            dev->CreateSamplerState(&s, &out);
        };
        samp(true, true, sWrap);
        samp(false, true, sClamp);
        samp(false, false, sLin);
        for (int c0 = 0; c0 < 3; c0++)
            for (int o = 0; o < 2; o++) {
                D3D11_RASTERIZER_DESC r{};
                r.FillMode = D3D11_FILL_SOLID;
                r.CullMode = c0 == 2 ? D3D11_CULL_NONE : c0 == 1 ? D3D11_CULL_FRONT : D3D11_CULL_BACK;
                r.MultisampleEnable = TRUE;
                r.DepthClipEnable = TRUE;
                if (o) { r.DepthBias = 64; r.SlopeScaledDepthBias = 1; }
                dev->CreateRasterizerState(&r, &raster[c0][o]);
            }
        for (int e = 0; e < 2; e++)
            for (int wr = 0; wr < 2; wr++) {
                D3D11_DEPTH_STENCIL_DESC z{};
                z.DepthEnable = TRUE;
                z.DepthFunc = e ? D3D11_COMPARISON_EQUAL : D3D11_COMPARISON_GREATER_EQUAL;
                z.DepthWriteMask = wr ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
                dev->CreateDepthStencilState(&z, &depth[e][wr]);
            }
        {
            D3D11_RASTERIZER_DESC r{};
            r.FillMode = D3D11_FILL_SOLID;
            r.CullMode = D3D11_CULL_NONE;
            r.ScissorEnable = TRUE;
            r.DepthClipEnable = TRUE;
            dev->CreateRasterizerState(&r, &rasterUi);
        }
        D3D11_DEPTH_STENCIL_DESC z{};
        z.DepthFunc = D3D11_COMPARISON_ALWAYS;
        z.FrontFace = z.BackFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP,
            D3D11_COMPARISON_ALWAYS};
        dev->CreateDepthStencilState(&z, &depthOff);
        // texture 0 is white
        white = solid(0xffffffff);
        grey = solid(0xff707070);
        nothing = solid(0);
        flatNormal = solid(0xff008080);
        lightmapSrv = {};
        textures.push_back({white, {}});
        fontAtlas.build();
        MipChain fm;
        fm.w = fontAtlas.size;
        fm.h = fontAtlas.size;
        Bytes px(size_t(fm.w) * size_t(fm.h) * 4, 255);
        for (size_t i = 0; i < fontAtlas.sdf.size(); i++) px[i * 4 + 3] = fontAtlas.sdf[i];
        fm.levels.push_back(px);
        font.srv = upload(fm);
        {
            D3D11_QUERY_DESC qd{D3D11_QUERY_EVENT, 0};
            for (auto& f : fences) dev->CreateQuery(&qd, &f);
        }
        for (auto& q : queries) {
            D3D11_QUERY_DESC qd{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
            dev->CreateQuery(&qd, &q.dis);
            qd.Query = D3D11_QUERY_TIMESTAMP;
            dev->CreateQuery(&qd, &q.a);
            dev->CreateQuery(&qd, &q.b);
            for (auto& m : q.mid) dev->CreateQuery(&qd, &m);
        }
    }

    ID3D11BlendState* blend(const Stage& s) {
        u32 key = !s.blended ? 0u : 1u + u32(s.src) * 16 + u32(s.dst);
        auto& b = blends[key & 511];
        if (!b) {
            static const D3D11_BLEND m[] = {D3D11_BLEND_ZERO, D3D11_BLEND_ONE, D3D11_BLEND_SRC_COLOR,
                D3D11_BLEND_INV_SRC_COLOR, D3D11_BLEND_DEST_COLOR, D3D11_BLEND_INV_DEST_COLOR, D3D11_BLEND_SRC_ALPHA,
                D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_DEST_ALPHA, D3D11_BLEND_INV_DEST_ALPHA,
                D3D11_BLEND_SRC_ALPHA_SAT};
            auto al = [](D3D11_BLEND x) {
                switch (x) {
                case D3D11_BLEND_SRC_COLOR: return D3D11_BLEND_SRC_ALPHA;
                case D3D11_BLEND_INV_SRC_COLOR: return D3D11_BLEND_INV_SRC_ALPHA;
                case D3D11_BLEND_DEST_COLOR: return D3D11_BLEND_DEST_ALPHA;
                case D3D11_BLEND_INV_DEST_COLOR: return D3D11_BLEND_INV_DEST_ALPHA;
                default: return x;
                }
            };
            D3D11_BLEND_DESC d{};
            d.IndependentBlendEnable = TRUE;
            auto& t = d.RenderTarget[0];
            t.BlendEnable = key != 0;
            t.SrcBlend = m[int(s.src)];
            t.DestBlend = m[int(s.dst)];
            t.SrcBlendAlpha = al(t.SrcBlend);
            t.DestBlendAlpha = al(t.DestBlend);
            t.BlendOp = t.BlendOpAlpha = D3D11_BLEND_OP_ADD;
            t.RenderTargetWriteMask = 15;
            d.RenderTarget[1].BlendEnable = FALSE;
            d.RenderTarget[1].RenderTargetWriteMask = key == 0 ? 15 : 0;
            dev->CreateBlendState(&d, &b);
        }
        return b.p;
    }

    // ---- textures and materials ----
    struct TexJob {
        std::string name;
        bool clamp, mips, bump, atest, rework, picmip;
        int slot;
    };
    std::vector<TexJob> allTextures;
    std::vector<TexJob> pending;

    int queueTexture(const std::string& name, const Stage& s, const Material& m, Surface kind) {
        std::string key = name + (s.clamp ? "|c" : "|w");
        auto it = texIndex.find(key);
        if (it != texIndex.end()) return it->second;
        int slot = int(textures.size());
        // Until it is loaded: nothing for layers that add light or lie on top, grey for a player's skin. White would make
        // somebody who joins with a new model light up for a moment.
        const bool over = s.blended && (s.dst == Blend::One || s.src == Blend::SrcAlpha);
        textures.push_back({over ? nothing : kind == Surface::Model ? grey : white, {}});
        texIndex[key] = slot;
        bool world = kind == Surface::Lightmapped || kind == Surface::VertexLit, solidArt = !s.blended || s.lit;
        pending.push_back({name, s.clamp, !m.noMips && kind != Surface::Ui,
            world && solidArt && s.lit && s.tcGen == TcGen::Base, s.alphaTest != AlphaTest::None,
            kind != Surface::Ui && solidArt, world && !m.noPicmip && !m.noMips, slot});
        allTextures.push_back(pending.back());
        return slot;
    }

    struct Done { int slot; Ref<ID3D11ShaderResourceView> srv, nrm; };
    std::mutex doneM;
    std::vector<Done> done;
    std::atomic<bool> hasDone{false};
    std::thread loader;
    std::atomic<bool> loading{false};

    struct Batch {   // whoever has time takes the next one
        std::vector<TexJob> jobs;
        std::atomic<size_t> next{0};
        int quality = 0, picmip = 0;
    };
    std::shared_ptr<Batch> batch;   // what the loader works on

    std::shared_ptr<Batch> newBatch() {
        auto b = std::make_shared<Batch>();
        b->jobs = std::exchange(pending, {});
        b->quality = cur.textureQuality;
        b->picmip = cur.picmip;
        return b;
    }

    void work(Batch& b) { for (size_t i; (i = b.next++) < b.jobs.size();) loadTexture(b.jobs[i], b.quality, b.picmip); }

    void takeTextures() {
        if (!hasDone.load(std::memory_order_acquire)) return;
        std::lock_guard l(doneM);
        hasDone.store(false, std::memory_order_relaxed);
        bool world = false;   // somebody who joins with a new model must not cost a rebuilt map
        for (auto& d : done) {
            textures[size_t(d.slot)].srv = d.srv;
            textures[size_t(d.slot)].nrm = d.nrm;
            world |= size_t(d.slot) < onMap.size() && onMap[size_t(d.slot)];
        }
        if (world) texVersion++;
        done.clear();
    }

    // Loading a map waits for its textures, with every core. Anything that turns up mid-match (a player joining with a new
    // model, say) is decoded on a background thread and swapped in when ready, so it can never cost a frame.
    void flushTextures(bool wait = false) {
        if (wait) {
            const int hands = int(std::max(std::thread::hardware_concurrency(), 2u));
            auto help = [&](Batch& b) { jobs().parallelFor(hands, [&](int) { work(b); }); };
            if (loader.joinable()) { help(*batch); loader.join(); }
            if (!pending.empty()) help(*newBatch());
        }
        takeTextures();
        if (pending.empty() || loading) return;
        if (loader.joinable()) loader.join();
        batch = newBatch();
        loading = true;
        loader = std::thread([this, b = batch] {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
            work(*b);
            loading = false;
        });
    }

    void loadTexture(const TexJob& j, int quality, int picmip) {
        {
            Image im;
            if (!loadImage(*fs, j.name, im)) return;
            Done d;
            d.slot = j.slot;
            const int drop = j.picmip ? picmip : 0;
            if (quality >= 2 && !drop && j.rework && im.w >= 32 && im.h >= 32 && im.w <= 1024 && im.h <= 1024)
                im = upscale2x(im, !j.clamp);
            MipChain m;
            if (j.mips)
                m = buildMips(im, !j.clamp, true, j.atest);
            else {
                m.w = im.w;
                m.h = im.h;
                m.levels.push_back(im.rgba);
            }
            for (int k = 0; k < drop && m.levels.size() > 1; k++) {
                m.levels.erase(m.levels.begin());
                m.w = std::max(m.w / 2, 1);
                m.h = std::max(m.h / 2, 1);
            }
            d.srv = upload(j.mips ? compressBC7(m, false) : m);
            if (quality >= 1 && !drop && j.bump && im.w >= 32 && im.h >= 32)
                d.nrm = upload(compressBC7(buildMips(deriveSurface(im), !j.clamp, false, false), true));
            std::lock_guard l(doneM);
            done.push_back(std::move(d));
            hasDone.store(true, std::memory_order_release);
        }
    }

    ~Impl() {
        if (loader.joinable()) loader.join();
    }

    int addMaterial(const std::string& name, Surface kind) {
        std::string key = lower(name) + char('0' + int(kind));
        auto it = matIndex.find(key);
        if (it != matIndex.end()) return it->second;
        GpuMaterial g;
        if (name[0] == '*') {   // drawn by the program itself: soft beams
            g.kind = kind;
            g.m.name = name;
            g.m.cull = Cull::None;
            g.m.sort = SORT_ADDITIVE;
            Stage s;
            s.blended = true;
            s.src = Blend::SrcAlpha;
            s.dst = name.ends_with("+") ? Blend::One : Blend::InvSrcAlpha;
            s.depthWrite = false;
            s.clamp = false;
            s.rgbGen = RgbGen::Vertex;
            g.m.stages.push_back(s);
            GpuStage gs;
            gs.tex.push_back(int(textures.size()));
            textures.push_back({drawTexture(name), {}});
            g.stages.push_back(gs);
            const int id = int(mats.size());
            mats.push_back(std::move(g));
            matIndex[key] = id;
            return id;
        }
        g.m = lib->compile(*fs, name, kind);
        g.kind = kind;
        for (auto& s : g.m.stages) {
            GpuStage gs;
            for (auto& i : s.images) {
                if (resolveImage(*fs, i).empty()) continue;
                gs.tex.push_back(queueTexture(i, s, g.m, kind));
            }
            if (gs.tex.empty()) gs.tex.push_back(0);
            g.stages.push_back(gs);
        }
        int id = int(mats.size());
        mats.push_back(std::move(g));
        matIndex[key] = id;
        return id;
    }

    Ref<ID3D11ShaderResourceView> drawTexture(const std::string& n) {
        constexpr int N = 64;
        MipChain m;
        m.w = m.h = N;
        Bytes px(N * N * 4, 255);
        for (int y = 0; y < N; y++)
            for (int x = 0; x < N; x++) {
                const float v = (float(y) + 0.5f) / N * 2 - 1;
                float k = 1;
                auto soft = [](float a, float b, float t) {
                    t = std::clamp((t - a) / (b - a), 0.0f, 1.0f);
                    return t * t * (3 - 2 * t);
                };
                if (n.starts_with("*beamcore"))
                    k = 1 - soft(0.55f, 0.95f, std::fabs(v));
                else if (n == "*drop") {
                    const float u = (float(x) + 0.5f) / N * 2 - 1;
                    k = 1 - soft(0.6f, 0.95f, std::hypot(u, v));
                } else if (n == "*puddle") {   // an uneven edge, and a shine on it
                    const float u = (float(x) + 0.5f) / N * 2 - 1, a = std::atan2(v, u), r = std::hypot(u, v);
                    const float edge = 0.80f + 0.07f * std::sin(a * 3 + 0.6f) + 0.05f * std::sin(a * 5 + 2) + 0.025f * std::sin(a * 9);
                    k = (1 - soft(edge - 0.07f, edge + 0.02f, r)) * (0.72f + 0.28f * soft(edge - 0.3f, edge - 0.05f, r));
                    const float shine = (1 - soft(0.02f, 0.2f, std::fabs(r - edge * 0.62f))) * (1 - soft(0.3f, 0.9f, std::fabs(a + 2.2f)));
                    for (size_t q = 0; q < 3; q++) px[size_t(y * N + x) * 4 + q] = u8(185 + 70 * shine);
                } else
                    k = std::pow(std::max(1 - std::fabs(v), 0.0f), 2.2f);
                px[size_t(y * N + x) * 4 + 3] = u8(std::clamp(k, 0.0f, 1.0f) * 255 + 0.5f);
            }
        m.levels.push_back(std::move(px));
        return upload(m);
    }

    // ---- models ----
    int loadModel(const std::string& name) {
        auto it = modelIndex.find(name);
        if (it != modelIndex.end()) return it->second;
        int id = -1;
        if (!name.empty() && name[0] == '*') {
            auto m = std::make_unique<Model>();
            m->name = name;
            m->inlineModel = atoi(name.c_str() + 1);
            if (map && size_t(m->inlineModel) < map->models.size()) {
                m->info.mins = map->models[size_t(m->inlineModel)].mins;
                m->info.maxs = map->models[size_t(m->inlineModel)].maxs;
                m->mid = (m->info.mins + m->info.maxs) * 0.5f;
                m->reach = length(m->info.maxs - m->info.mins) * 0.5f;
                id = int(models.size());
                models.push_back(std::move(m));
            }
        } else {
            Bytes b;
            std::string n = lower(name);
            if (fs->read(n, b)) {
                auto m = parseMd3(n, b);
                if (m) { id = int(models.size()); models.push_back(std::move(m)); }
            }
        }
        modelIndex[name] = id;
        return id;
    }

    // Which corners of a player are arms, hands or feet. No model says so, but the chest keeps its distance to the neck and the
    // belly keeps it to the hips in every frame, and arms do neither. Hands are their ends: the last part of the way along the skin.
    // Feet are what is low while it stands. Every corner gets two numbers,
    // and what is above the middle belongs to it, so the line between two colours runs smoothly across the triangles.
    // The frame of a model's legs in which it just stands there.
    int standFrame(const std::string& lower) const {
        Bytes b;
        if (!fs->read(lower.substr(0, lower.rfind('/')) + "/animation.cfg", b)) return -1;
        std::istringstream in(std::string(b.begin(), b.end()));
        std::vector<int> first;
        for (std::string l; std::getline(in, l) && first.size() < 23;) {
            const size_t at = l.find_first_not_of(" \t\r");
            if (at != l.npos && isdigit(u8(l[at]))) first.push_back(atoi(l.c_str() + at));
        }
        return first.size() < 23 ? -1 : first[22] - (first[13] - first[6]);   // those of the upper body are not in this file
    }

    static void findParts(Model& m, Bytes& vb, const std::vector<u32>& ib, bool upper, int stand) {
        if (stand < 0 || stand >= m.info.numFrames) return;
        const u32 nf = u32(m.info.numFrames);
        std::vector<int> at;   // corner -> place; corners of different surfaces at the same place are one
        std::vector<u32> from, step;
        std::map<std::array<i16, 3>, int> known;
        for (auto& s : m.surfs)
            for (u32 i = 0; i < s.numVerts; i++) {
                std::array<i16, 3> k;
                memcpy(k.data(), &vb[s.vertBase + i * 8], 6);
                auto [it, fresh] = known.try_emplace(k, int(from.size()));
                if (fresh) { from.push_back(s.vertBase + i * 8); step.push_back(s.numVerts * 8); }
                at.push_back(it->second);
            }
        const size_t n = from.size();
        if (n < 8) return;
        auto pos = [&](size_t v, u32 f) {
            i16 k[3];
            memcpy(k, &vb[from[v] + size_t(f) * step[v]], 6);
            return Vec3{float(k[0]), float(k[1]), float(k[2])} * (1.0f / 64);
        };
        std::vector<std::vector<std::pair<int, float>>> next(n);
        auto link = [&](int a, int b) {
            if (a == b) return;
            const float d = length(pos(size_t(a), 0) - pos(size_t(b), 0));
            next[size_t(a)].push_back({b, d});
            next[size_t(b)].push_back({a, d});
        };
        size_t base = 0;
        for (auto& s : m.surfs) {
            for (u32 i = 0; i + 2 < s.numIndexes; i += 3) {
                const int a = at[base + ib[s.firstIndex + i]], b = at[base + ib[s.firstIndex + i + 1]], c = at[base + ib[s.firstIndex + i + 2]];
                link(a, b);
                link(b, c);
                link(c, a);
            }
            base += s.numVerts;
        }
        std::vector<float> arm(n, 0), way(n, 1e9f);
        const size_t tags = m.tagNames.size(), neck = size_t(std::find(m.tagNames.begin(), m.tagNames.end(), "tag_head") - m.tagNames.begin());
        std::vector<float> end(n, 0);
        for (size_t v = 0; v < n && upper; v++) {
            auto varies = [&](auto&& to) {   // the distance to a place that moves along
                float mean = 0, d = 0;
                for (u32 f = 0; f < nf; f++) mean += length(pos(v, f) - to(f)) / float(nf);
                for (u32 f = 0; f < nf; f++) d += std::fabs(length(pos(v, f) - to(f)) - mean) / float(nf);
                return d;
            };
            arm[v] = varies([](u32) { return Vec3{}; });
            if (neck < tags) arm[v] = std::min(arm[v], varies([&](u32 f) { return m.tags[f * tags + neck].origin; }));
            arm[v] /= kArmMoves;
        }
        if (!upper) {
            float low = 1e9f, top = -1e9f;
            for (size_t v = 0; v < n; v++) { const float z = pos(v, u32(stand)).z; low = std::min(low, z); top = std::max(top, z); }
            const float ankle = std::max((top - low) * kAnkle, 1.0f);
            for (size_t v = 0; v < n; v++) arm[v] = 2 - (pos(v, u32(stand)).z - low) / ankle;
        } else {
            for (int k = 0; k < 3; k++) {   // evens it out, or single corners would stand out
                auto was = arm;
                for (size_t v = 0; v < n; v++) {
                    float sum = was[v] * 2, w = 2;
                    for (auto& [o, l] : next[v]) { sum += was[size_t(o)]; w++; }
                    arm[v] = sum / w;
                }
            }
            for (size_t v = 0; v < n; v++) if (arm[v] < 1) way[v] = 0;
        }
        std::vector<int> root(n, -1);
        auto walk = [&] {   // the shortest way along the skin
            std::set<std::pair<float, int>> q;
            for (size_t v = 0; v < n; v++) if (way[v] < 1e8f) q.insert({way[v], int(v)});
            while (!q.empty()) {
                const auto [d, v] = *q.begin();
                q.erase(q.begin());
                if (d > way[size_t(v)]) continue;
                for (auto [w, l] : next[size_t(v)]) if (d + l < way[size_t(w)]) { way[size_t(w)] = d + l; q.insert({d + l, w}); }
            }
        };
        if (upper) walk();
        for (int guard = 0; guard < 64 && upper; guard++) {   // pieces of their own, such as gloves, hang on what is nearest
            int a = -1, b = -1;
            float best = 1e9f;
            for (size_t v = 0; v < n; v++)
                if (way[v] > 1e8f)
                    for (size_t w = 0; w < n; w++)
                        if (way[w] < 1e8f)
                            if (const float d = length(pos(v, 0) - pos(w, 0)); d < best) { best = d; a = int(v); b = int(w); }
            if (a < 0 || b < 0) break;
            link(a, b);
            walk();
        }
        for (size_t v = 0; v < n && upper; v++) {   // every arm by itself, they are not equally long in every model
            if (root[v] >= 0 || arm[v] < 1) continue;
            std::vector<int> all{int(v)};
            root[v] = int(v);
            float most = 0;
            for (size_t i = 0; i < all.size(); i++) {
                most = std::max(most, way[size_t(all[i])]);
                for (auto [w, l] : next[size_t(all[i])]) if (arm[size_t(w)] >= 1 && root[size_t(w)] < 0) { root[size_t(w)] = int(v); all.push_back(w); }
            }
            if (most > 6) for (int w : all) end[size_t(w)] = way[size_t(w)] / most / kHandFrom;
        }
        base = 0;
        for (auto& s : m.surfs) {
            s.partOfs = u32(vb.size());
            for (u32 i = 0; i < s.numVerts; i++) {
                const size_t v = size_t(at[base + i]);
                auto put = [&](float k) { vb.push_back(u8(std::clamp(k * 127.5f, 0.0f, 255.0f))); };
                put(arm[v]);
                put(end[v]);
                vb.push_back(0);
                vb.push_back(0);
            }
            base += s.numVerts;
        }
    }
    static constexpr float kArmMoves = 0.45f, kHandFrom = 0.72f, kAnkle = 0.2f;

    std::unique_ptr<Model> parseMd3(const std::string& name, const Bytes& b) {
        auto I = [&](size_t o) {
            i32 v = 0;
            if (o + 4 <= b.size()) memcpy(&v, &b[o], 4);
            return v;
        };
        auto F = [&](size_t o) {
            float v = 0;
            if (o + 4 <= b.size()) memcpy(&v, &b[o], 4);
            return v;
        };
        if (b.size() < 108 || memcmp(b.data(), "IDP3", 4) || I(4) != 15) return nullptr;
        auto m = std::make_unique<Model>();
        m->name = name;
        int nf = I(76), nt = I(80), ns = I(84);
        size_t of = size_t(I(92)), ot = size_t(I(96)), os = size_t(I(100));
        if (nf < 1 || nf > 1024 || nt < 0 || nt > 16 || ns < 0 || ns > 32 || of + size_t(nf) * 56 > b.size()
            || ot + size_t(nf) * size_t(nt) * 112 > b.size())
            return nullptr;
        m->info.numFrames = nf;
        m->info.mins = {F(of), F(of + 4), F(of + 8)};
        m->info.maxs = {F(of + 12), F(of + 16), F(of + 20)};
        m->info.radius = F(of + 36);
        {
            Vec3 lo = m->info.mins, hi = m->info.maxs;
            for (int f = 0; f < nf; f++) {
                const size_t o = of + size_t(f) * 56;
                m->size.push_back({Vec3{F(o), F(o + 4), F(o + 8)}, Vec3{F(o + 12), F(o + 16), F(o + 20)}});
                for (int k = 0; k < 3; k++) {
                    lo[k] = std::min(lo[k], m->size.back()[0][k]);
                    hi[k] = std::max(hi[k], m->size.back()[1][k]);
                }
            }
            m->mid = (lo + hi) * 0.5f;
            m->reach = length(hi - lo) * 0.5f;
        }
        for (int f = 0; f < nf; f++)
            for (int t = 0; t < nt; t++) {
                size_t o = ot + size_t(f * nt + t) * 112;
                if (f == 0)
                    m->tagNames.push_back(std::string(reinterpret_cast<const char*>(&b[o]),
                        strnlen(reinterpret_cast<const char*>(&b[o]), 64)));
                Tag g;
                g.origin = {F(o + 64), F(o + 68), F(o + 72)};
                g.axis.f = {F(o + 76), F(o + 80), F(o + 84)};
                g.axis.l = {F(o + 88), F(o + 92), F(o + 96)};
                g.axis.u = {F(o + 100), F(o + 104), F(o + 108)};
                m->tags.push_back(g);
            }
        Bytes vb;
        std::vector<u32> ib;
        for (int s = 0; s < ns; s++) {
            if (os + 108 > b.size() || memcmp(&b[os], "IDP3", 4)) return nullptr;
            int sf = I(os + 72), nsh = I(os + 76), nv = I(os + 80), ntri = I(os + 84);
            size_t oTri = os + size_t(I(os + 88)), oSh = os + size_t(I(os + 92)), oSt = os + size_t(I(os + 96)),
                oXyz = os + size_t(I(os + 100)), oEnd = size_t(I(os + 104));
            if (sf != nf || nv < 0 || ntri < 0 || oXyz + size_t(nv) * size_t(nf) * 8 > b.size()
                || oSt + size_t(nv) * 8 > b.size() || oTri + size_t(ntri) * 12 > b.size())
                return nullptr;
            ModelSurf q;
            q.name = lower(std::string(reinterpret_cast<const char*>(&b[os + 4]),
                strnlen(reinterpret_cast<const char*>(&b[os + 4]), 64)));
            if (q.name.size() > 2 && q.name[q.name.size() - 2] == '_') q.name.resize(q.name.size() - 2);
            std::string sh;
            if (nsh > 0 && oSh + 64 <= b.size())
                sh = std::string(reinterpret_cast<const char*>(&b[oSh]),
                    strnlen(reinterpret_cast<const char*>(&b[oSh]), 64));
            q.material = sh.empty() ? -1 : addMaterial(sh, Surface::Model);
            q.vertBase = u32(vb.size());
            q.numVerts = u32(nv);
            q.firstIndex = u32(ib.size());
            q.numIndexes = u32(ntri) * 3;
            // Pre-decode MD3 (lng, lat) polar normals into 2x i8 octahedral normals so VsModel runs 0 sin/cos.
            const size_t nbytes = size_t(nv) * size_t(nf) * 8;
            const size_t v0 = vb.size();
            vb.insert(vb.end(), &b[oXyz], &b[oXyz] + nbytes);
            for (size_t k = 0; k < nbytes; k += 8) {
                const float lng = float(vb[v0 + k + 6]) * (2 * kPi / 256.0f);
                const float lat = float(vb[v0 + k + 7]) * (2 * kPi / 256.0f);
                const float sl = std::sin(lng);
                const float nx = std::cos(lat) * sl, ny = std::sin(lat) * sl, nz = std::cos(lng);
                const float inv = 1.0f / std::max(std::fabs(nx) + std::fabs(ny) + std::fabs(nz), 1e-6f);
                float ox = nx * inv, oy = ny * inv;
                if (nz < 0) {
                    const float tx = (1.0f - std::fabs(oy)) * (ox >= 0 ? 1.0f : -1.0f);
                    const float ty = (1.0f - std::fabs(ox)) * (oy >= 0 ? 1.0f : -1.0f);
                    ox = tx; oy = ty;
                }
                vb[v0 + k + 6] = u8(i8(std::clamp(std::round(ox * 127.0f), -127.0f, 127.0f)));
                vb[v0 + k + 7] = u8(i8(std::clamp(std::round(oy * 127.0f), -127.0f, 127.0f)));
            }
            q.uvOfs = u32(vb.size());
            vb.insert(vb.end(), &b[oSt], &b[oSt] + size_t(nv) * 8);
            for (int i = 0; i < ntri * 3; i++)
                ib.push_back(u32(std::clamp(I(oTri + size_t(i) * 4), 0, std::max(nv - 1, 0))));
            m->surfs.push_back(q);
            if (!oEnd) break;
            os += oEnd;
        }
        if (vb.empty() || ib.empty()) return m;   // tag-only models are valid
        if (const bool upper = name.ends_with("/upper.md3"); upper || name.ends_with("/lower.md3")) findParts(*m, vb, ib, upper, upper ? 0 : standFrame(name));
        auto buf = buffer(UINT(vb.size()), D3D11_BIND_SHADER_RESOURCE, vb.data(), false,
            D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS);
        D3D11_SHADER_RESOURCE_VIEW_DESC v{};
        v.Format = DXGI_FORMAT_R32_TYPELESS;
        v.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
        v.BufferEx.NumElements = UINT(vb.size() / 4);
        v.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW;
        dev->CreateShaderResourceView(buf.p, &v, &m->verts);
        m->ib = buffer(UINT(ib.size() * 4), D3D11_BIND_INDEX_BUFFER, ib.data(), false);
        return m;
    }

    // ---- world ----
    void buildMap(const Map* mp) {
        map = mp;
        mapBox.clear();
        groups.clear();
        fogs.clear();
        visCluster = -2;
        visDirty = true;
        wd = {};
        modelIndex.clear();
        for (auto& m : models) if (m->inlineModel < 0) modelIndex[m->name] = int(&m - &models[0]);
        std::vector<WorldVert> v(mp->verts.size());
        std::vector<float> layer(mp->verts.size(), 0);
        std::vector<int> inl(mp->surfaces.size(), 0);
        for (size_t i = 1; i < mp->models.size(); i++)
            for (int k = 0; k < mp->models[i].numSurfaces; k++) inl[size_t(mp->models[i].firstSurface + k)] = int(i);
        std::map<std::array<int, 3>, int> gi;
        for (size_t i = 0; i < mp->surfaces.size(); i++) {
            auto& s = mp->surfaces[i];
            if (!s.numIndexes || (mp->shaders[size_t(s.shader)].surfaceFlags & SURF_NODRAW)) continue;
            int m = addMaterial(mp->shaders[size_t(s.shader)].name,
                s.lightmap >= 0 ? Surface::Lightmapped : Surface::VertexLit);
            if (mats[size_t(m)].m.nodraw && !mats[size_t(m)].m.sky) continue;
            for (u32 k = 0; k < s.numIndexes; k++)
                layer[mp->indexes[s.firstIndex + k]] = float(std::max(s.lightmap, 0));
            auto [it, fresh] = gi.try_emplace({m, s.fog, inl[i]}, int(groups.size()));
            if (fresh) {
                bool sprite = false;
                for (auto& d : mats[size_t(m)].m.deforms)
                    sprite |= d.type == Deform::AutoSprite || d.type == Deform::AutoSprite2;
                groups.push_back({m, s.fog, inl[i], sprite, {}});
            }
            groups[size_t(it->second)].surfs.push_back(int(i));
        }
        // drawing order, so that pieces drawn together lie together; sky draws right after opaque walls so Early-Z
        // rejects occluded sky pixels even without a depth pre-pass.
        std::stable_sort(groups.begin(), groups.end(), [&](const Group& a, const Group& b) {
            auto effSort = [&](const Group& q) {
                const Material& m = mats[size_t(q.material)].m;
                return m.sky ? 3.01f : m.sort;
            };
            const float x = effSort(a), y = effSort(b);
            if (!a.inlineModel != !b.inlineModel) return !a.inlineModel;
            if (x != y) return x < y;
            auto solid = [&](const Group& q) {
                const Material& m = mats[size_t(q.material)].m;
                return m.stages.size() == 1 && !m.stages[0].blended && m.stages[0].alphaTest == AlphaTest::None;
            };
            const bool m = solid(a), n = solid(b);
            return m != n ? m : a.material < b.material;
        });
        spriteGroups.clear();
        surfGroup.assign(mp->surfaces.size(), -1);
        surfIsMega.assign(mp->surfaces.size(), 0);
        lightSrv = {};
        megaTex = {};
        megaSrv = {};
        megaSliceRtv.clear();
        megaBakePages.clear();
        megaBakeIb = {};
        megaRes = megaPages = 0;
        megaKey = 0;
        megaReady = false;
        candyVb = {};
        candyVbKey = 0;
        candyVbReady = false;
        hasSky = false;
        candyMaterial = -1;
        megaMaterial = -1;
        clusterCache.clear();
        visClusterFullPvs = false;
        activeWorldIb = nullptr;
        worldIbByteOfs = 0;
        inlineIb = {};
        turnTriangles(*mp);
        split = splitByFacing(*mp, tris);
        stillVb = {};
        stillLight = stillFrom = {};
        stillTried = false;
        std::vector<u32> inlineIndices;
        std::vector<int> movable;
        onMap.assign(textures.size(), 0);
        inlineGroups.assign(mp->models.size(), {});
        for (size_t i = 0; i < groups.size(); i++) {
            for (auto& s : mats[size_t(groups[i].material)].stages) for (int t : s.tex) onMap[size_t(t)] = 1;
            if (groups[i].inlineModel) inlineGroups[size_t(groups[i].inlineModel)].push_back(int(i));
        }
        texVersion++;
        worldIndices.clear();
        worldIndices.reserve(mp->indexes.size());
        const size_t numLmPages = mp->lightmaps.size();
        megaBakePages.resize(numLmPages);
        std::vector<std::vector<std::pair<int, int>>> pageGroupSurfs(numLmPages);
        for (size_t i = 0; i < groups.size(); i++) {
            auto& g = groups[i];
            if (g.cpuSprite && !g.inlineModel) {
                spriteGroups.push_back(int(i));
                continue;
            }
            if (g.inlineModel) { movable.push_back(int(i)); continue; }
            const Material& m = mats[size_t(g.material)].m;
            if (m.sky) {
                hasSky = true;
                if (!m.skyBox.empty()) mapBox = m.skyBox;
            }
            const bool oneOrDetail = m.stages.size() == 1 || (m.stages.size() == 2 && m.stages[1].detail);
            if (g.fog < 0 && !m.sky && m.deforms.empty() && m.sort == float(SORT_OPAQUE) && m.cull == Cull::Front
                && !m.polygonOffset && oneOrDetail) {
                const Stage& st = m.stages[0];
                const bool baseSolid = !st.blended && st.alphaTest == AlphaTest::None && st.lit && !st.lightmap
                    && st.depthWrite && !st.depthEqual
                    && (st.tcGen == TcGen::Base || st.tcGen == TcGen::Lightmap)
                    && st.alphaGen != AlphaGen::Vertex && st.alphaGen != AlphaGen::OneMinusVertex
                    && st.alphaGen != AlphaGen::LightingSpecular;
                g.candySolid = baseSolid && st.rgbGen == RgbGen::Identity;
                g.candySolidConst = baseSolid && st.rgbGen == RgbGen::Const;
                if ((g.candySolid || g.candySolidConst) && candyMaterial < 0) candyMaterial = g.material;
                if (m.stages.size() == 1 && baseSolid && numLmPages > 0
                    && (st.rgbGen == RgbGen::Identity || st.rgbGen == RgbGen::Const)
                    && !moves(st, mats[size_t(g.material)].stages[0].tex.size())) {
                    bool allLm = !g.surfs.empty();
                    for (int s : g.surfs) {
                        const int lm = mp->surfaces[size_t(s)].lightmap;
                        if (lm < 0 || size_t(lm) >= numLmPages) { allLm = false; break; }
                    }
                    if (allLm) {
                        g.megaSolid = true;
                        if (megaMaterial < 0) megaMaterial = g.material;
                        for (int s : g.surfs) {
                            surfIsMega[size_t(s)] = 1;
                            pageGroupSurfs[size_t(mp->surfaces[size_t(s)].lightmap)].push_back({int(i), s});
                        }
                    }
                }
            }
            for (int s : g.surfs) surfGroup[size_t(s)] = int(i);
        }
        // Pieces with the same material lie next to each other, so those that stand still can go in one draw.
        std::sort(movable.begin(), movable.end(), [&](int a, int b) {
            const Group &x = groups[size_t(a)], &y = groups[size_t(b)];
            return std::tie(x.material, x.fog, x.inlineModel) < std::tie(y.material, y.fog, y.inlineModel);
        });
        for (int i : movable) {
            auto& g = groups[size_t(i)];
            g.first = u32(inlineIndices.size());
            for (int s : g.surfs) {
                const auto& q = mp->surfaces[size_t(s)];
                inlineIndices.insert(inlineIndices.end(), &tris[q.firstIndex], &tris[q.firstIndex] + q.numIndexes);
            }
            g.count = u32(inlineIndices.size()) - g.first;
        }
        std::vector<u32> bakeIdx;
        bakeIdx.reserve(mp->indexes.size());
        for (size_t p = 0; p < numLmPages; p++) {
            auto& list = pageGroupSurfs[p];
            std::sort(list.begin(), list.end());
            for (size_t k = 0; k < list.size();) {
                const int gi0 = list[k].first;
                const u32 first = u32(bakeIdx.size());
                while (k < list.size() && list[k].first == gi0) {
                    const auto& q = mp->surfaces[size_t(list[k].second)];
                    bakeIdx.insert(bakeIdx.end(), &mp->indexes[q.firstIndex], &mp->indexes[q.firstIndex] + q.numIndexes);
                    k++;
                }
                const u32 cnt = u32(bakeIdx.size()) - first;
                if (cnt) megaBakePages[p].push_back({gi0, first, cnt});
            }
        }
        if (!bakeIdx.empty())
            megaBakeIb = buffer(UINT(bakeIdx.size() * 4), D3D11_BIND_INDEX_BUFFER, bakeIdx.data(), false);
        if (!inlineIndices.empty())
            inlineIb = buffer(UINT(inlineIndices.size() * 4), D3D11_BIND_INDEX_BUFFER, inlineIndices.data(), false);
        visOrigin = {1e9f, 0, 0};
        // Precompute static per-vertex tangents + handedness so PsSolid[RELIEF] skips per-pixel cotangent() derivatives.
        std::vector<Vec3> tanAcc(v.size()), bitanAcc(v.size());
        for (size_t i = 0; i + 2 < mp->indexes.size(); i += 3) {
            const u32 i0 = mp->indexes[i], i1 = mp->indexes[i + 1], i2 = mp->indexes[i + 2];
            if (i0 >= v.size() || i1 >= v.size() || i2 >= v.size()) continue;
            const auto &a = mp->verts[i0], &b = mp->verts[i1], &c = mp->verts[i2];
            const Vec3 e1 = b.pos - a.pos, e2 = c.pos - a.pos;
            const float du1 = b.uv.x - a.uv.x, dv1 = b.uv.y - a.uv.y;
            const float du2 = c.uv.x - a.uv.x, dv2 = c.uv.y - a.uv.y;
            const float det = du1 * dv2 - du2 * dv1;
            if (std::fabs(det) <= 1e-12f) continue;
            const float inv = 1.0f / det;
            const Vec3 T = (e1 * dv2 - e2 * dv1) * inv, B = (e2 * du1 - e1 * du2) * inv;
            tanAcc[i0] += T; tanAcc[i1] += T; tanAcc[i2] += T;
            bitanAcc[i0] += B; bitanAcc[i1] += B; bitanAcc[i2] += B;
        }
        for (size_t i = 0; i < v.size(); i++) {
            auto& a = mp->verts[i];
            auto& o = v[i];
            o.pos = a.pos;
            o.uv = a.uv;
            o.lm = {a.lm.x, a.lm.y, layer[i]};
            const Vec3 N = normalize(a.normal);
            for (int k = 0; k < 3; k++) o.n[k] = i8(std::clamp(N[k], -1.0f, 1.0f) * 127);
            o.n[3] = 0;
            memcpy(o.col, a.color, 4);
            Vec3 T = tanAcc[i] - N * dot(N, tanAcc[i]);
            if (dot(T, T) < 1e-10f) T = cross(N, std::fabs(N.z) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0});
            T = normalize(T);
            const float h = dot(cross(N, T), bitanAcc[i]) < 0 ? -1.0f : 1.0f;
            for (int k = 0; k < 3; k++) o.tan[k] = i8(std::clamp(T[k], -1.0f, 1.0f) * 127);
            o.tan[3] = i8(h > 0 ? 127 : -127);
        }
        for (size_t i = v.size(); i < split.from.size(); i++) v.push_back(v[split.from[i]]);
        worldVb = v.empty() ? Ref<ID3D11Buffer>() : buffer(UINT(v.size() * sizeof(WorldVert)), D3D11_BIND_VERTEX_BUFFER,
            v.data(), false);
        worldIndices.reserve(mp->indexes.size());
        // Lightmap pages become one texture array, so the whole world shares a single binding.
        size_t pages = std::max(mp->lightmaps.size(), size_t(1));
        std::vector<Bytes> lp(pages, Bytes(128 * 128 * 4, 255));
        std::vector<D3D11_SUBRESOURCE_DATA> sd;
        for (size_t i = 0; i < pages; i++) {
            if (i < mp->lightmaps.size())
                for (size_t k = 0; k < 128 * 128; k++) memcpy(&lp[i][k * 4], &mp->lightmaps[i][k * 3], 3);
            sd.push_back({lp[i].data(), 512, 0});
        }
        D3D11_TEXTURE2D_DESC t{};
        t.Width = t.Height = 128;
        t.MipLevels = 1;
        t.ArraySize = UINT(pages);
        t.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        t.SampleDesc.Count = 1;
        t.Usage = D3D11_USAGE_IMMUTABLE;
        t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        Ref<ID3D11Texture2D> lt;
        dev->CreateTexture2D(&t, sd.data(), &lt);
        D3D11_SHADER_RESOURCE_VIEW_DESC sv{};
        sv.Format = t.Format;
        sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        sv.Texture2DArray.MipLevels = 1;
        sv.Texture2DArray.ArraySize = UINT(pages);
        dev->CreateShaderResourceView(lt.p, &sv, &lightmapSrv);
        buildGrid();
        flushTextures(true);
    }

    void buildGrid() {
        // dominant light direction per grid cell, spread into walls so surfaces never sample an empty cell
        const int *b = map->gridBounds;
        size_t n = map->grid.size() / 8;
        gridSrv = {};
        if (!n) return;
        std::vector<Vec3> dir(n);
        std::vector<u8> ok(n);
        for (size_t i = 0; i < n; i++) {
            const u8* g = &map->grid[i * 8];
            float lng = float(g[6]) * 2 * kPi / 256, lat = float(g[7]) * 2 * kPi / 256;
            ok[i] = (g[0] | g[1] | g[2] | g[3] | g[4] | g[5]) != 0;
            dir[i] = Vec3{std::cos(lat) * std::sin(lng), std::sin(lat) * std::sin(lng), std::cos(lng)}
                * (0.2f + float(g[3] + g[4] + g[5]) / 765);
        }
        for (int pass = 0; pass < 2; pass++) {
            auto d2 = dir;
            auto o2 = ok;
            for (int z = 0; z < b[2]; z++)
                for (int y = 0; y < b[1]; y++)
                    for (int x = 0; x < b[0]; x++) {
                        size_t i = size_t(z * b[1] + y) * size_t(b[0]) + size_t(x);
                        if (ok[i]) continue;
                        Vec3 s;
                        int c = 0;
                        for (int dz = -1; dz <= 1; dz++)
                            for (int dy = -1; dy <= 1; dy++)
                                for (int dx = -1; dx <= 1; dx++) {
                                    int X = x + dx, Y = y + dy, Z = z + dz;
                                    if (X < 0 || Y < 0 || Z < 0 || X >= b[0] || Y >= b[1] || Z >= b[2]) continue;
                                    size_t j = size_t(Z * b[1] + Y) * size_t(b[0]) + size_t(X);
                                    if (ok[j]) { s += dir[j]; c++; }
                                }
                        if (c) { d2[i] = s * (1 / float(c)); o2[i] = 1; }
                    }
            dir = d2;
            ok = o2;
        }
        Bytes px(n * 4, 255);
        for (size_t i = 0; i < n; i++) {
            Vec3 q = ok[i] ? normalize(dir[i]) : Vec3{0, 0, 1};
            for (int k = 0; k < 3; k++) px[i * 4 + size_t(k)] = u8((q[k] * 0.5f + 0.5f) * 255);
        }
        D3D11_TEXTURE3D_DESC t{};
        t.Width = UINT(b[0]);
        t.Height = UINT(b[1]);
        t.Depth = UINT(b[2]);
        t.MipLevels = 1;
        t.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        t.Usage = D3D11_USAGE_IMMUTABLE;
        t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA s{px.data(), UINT(b[0]) * 4, UINT(b[0] * b[1]) * 4};
        Ref<ID3D11Texture3D> x;
        if (SUCCEEDED(dev->CreateTexture3D(&t, &s, &x))) dev->CreateShaderResourceView(x.p, nullptr, &gridSrv);
    }

    void buildEdges() {   // only once somebody wants to see them; takes a moment on big maps
        edgesKnown = true;
        edges = {};
        edgeIb = {};
        edgeChunks.clear();
        std::vector<int> s, extra;
        for (auto& gr : groups) {
            const Material& m = mats[size_t(gr.material)].m;
            if (gr.cpuSprite || gr.inlineModel || m.sky || m.nodraw) continue;
            for (int i : gr.surfs)
                if (!(map->shaders[size_t(map->surfaces[size_t(i)].shader)].contents & MASK_WATER))
                    (m.sort > 3 ? extra : s).push_back(i);
        }
        const i64 t = nowNs();
        std::vector<MapEdge> e = findEdges(*map, s, extra);
        numEdges = u32(e.size());
        logf("map outlines: %u lines in %.0f ms", numEdges, nsToMs(nowNs() - t));
        if (e.empty()) return;
        // Partition edges into up to 64 tight spatial chunks, each tagged with conservative BSP PVS visibility bits.
        auto split = [&](auto& self, size_t lo, size_t hi, int depth) -> void {
            Vec3 mn{1e9f, 1e9f, 1e9f}, mx{-1e9f, -1e9f, -1e9f};
            for (size_t i = lo; i < hi; i++)
                for (int k = 0; k < 3; k++) {
                    mn[k] = std::min({mn[k], e[i].a[k], e[i].b[k]});
                    mx[k] = std::max({mx[k], e[i].a[k], e[i].b[k]});
                }
            if (depth == 0 || hi - lo <= 48) {
                std::vector<u8> pvs;
                map->boxVisibleClusters(mn - Vec3{4, 4, 4}, mx + Vec3{4, 4, 4}, pvs);
                edgeChunks.push_back({u32(lo), u32(hi - lo), mn, mx, std::move(pvs)});
                return;
            }
            const Vec3 sz = mx - mn;
            const int ax = sz.x >= sz.y && sz.x >= sz.z ? 0 : sz.y >= sz.z ? 1 : 2;
            const size_t mid = lo + (hi - lo) / 2;
            std::nth_element(e.begin() + long(lo), e.begin() + long(mid), e.begin() + long(hi),
                [ax](const MapEdge& x, const MapEdge& y) { return (x.a[ax] + x.b[ax]) < (y.a[ax] + y.b[ax]); });
            self(self, lo, mid, depth - 1);
            self(self, mid, hi, depth - 1);
        };
        split(split, 0, e.size(), 6);
        D3D11_BUFFER_DESC b{};
        b.ByteWidth = UINT(e.size() * sizeof(MapEdge));
        b.Usage = D3D11_USAGE_IMMUTABLE;
        b.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        b.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        b.StructureByteStride = sizeof(MapEdge);
        D3D11_SUBRESOURCE_DATA d{e.data(), 0, 0};
        Ref<ID3D11Buffer> x;
        if (SUCCEEDED(dev->CreateBuffer(&b, &d, &x))) dev->CreateShaderResourceView(x.p, nullptr, &edges);
        std::vector<u32> idx;
        idx.reserve(e.size() * 6);
        for (u32 i = 0; i < numEdges; i++) {
            const u32 v0 = i * 4;
            idx.push_back(v0); idx.push_back(v0 + 1); idx.push_back(v0 + 2);
            idx.push_back(v0 + 2); idx.push_back(v0 + 1); idx.push_back(v0 + 3);
        }
        edgeIb = buffer(UINT(idx.size() * 4), D3D11_BIND_INDEX_BUFFER, idx.data(), false);
    }

    bool isCandyMerged(const RenderSettings& set) const {
        if (!mode.plain || set.fullbright > 0 || candyMaterial < 0) return false;
        return !mode.relief || mode.laid || cur.picmip > 0;
    }

    bool groupIsCandy(const Group& g) const {
        return g.candySolid || (mode.tinted && g.candySolidConst);
    }

    void bakeCandyVb(const RenderSettings& set) {
        if (!map || map->verts.empty()) return;
        u64 key = 1469598103934665603ull;
        auto mix = [&](u32 v) { key = (key ^ v) * 1099511628211ull; };
        mix(bits(set.lightScale));
        mix(bits(set.lightCap));
        mix(bits(set.lightPost));
        mix(bits(set.exposure));
        mix(bits(set.saturation));
        mix(bits(set.contrast));
        const Look& lk = set.look;
        for (float f : lk.wall) mix(bits(f));
        for (float f : lk.floor) mix(bits(f));
        for (float f : lk.ceiling) mix(bits(f));
        mix(bits(lk.corners));
        mix(bits(lk.saturation));
        mix(bits(lk.brightness));
        if (candyVbReady && candyVbKey == key) return;

        std::vector<CandyVert> cv(map->verts.size());
        for (size_t i = 0; i < map->verts.size(); i++) {
            const auto& v = map->verts[i];
            const Vec3 n = normalize(v.normal);
            const float* s = n.z > 0.7f ? lk.floor : n.z < -0.7f ? lk.ceiling : lk.wall;
            float c[3];
            for (int k = 0; k < 3; k++) c[k] = 1.0f + (s[k] - 1.0f) * s[3];
            if (lk.corners > 0.0f) {
                const float cf = 1.0f + lk.corners * (n.x * 0.42f + n.y * 0.24f + n.z * 0.3f - 0.12f);
                for (int k = 0; k < 3; k++) c[k] *= cf;
            }
            const float wl = c[0] * 0.299f + c[1] * 0.587f + c[2] * 0.114f;
            for (int k = 0; k < 3; k++) c[k] = std::max(wl + (c[k] - wl) * lk.saturation, 0.0f) * lk.brightness;

            float l[3] = {
                float(v.color[0]) * (1.0f / 255.0f) * set.lightScale,
                float(v.color[1]) * (1.0f / 255.0f) * set.lightScale,
                float(v.color[2]) * (1.0f / 255.0f) * set.lightScale
            };
            const float lm = std::max({l[0], l[1], l[2]});
            if (lm > set.lightCap) {
                const float sc = set.lightCap / lm;
                for (int k = 0; k < 3; k++) l[k] *= sc;
            }
            for (int k = 0; k < 3; k++) c[k] *= l[k] * set.lightPost * set.exposure;

            const float mx = std::max({c[0], c[1], c[2]});
            if (mx > 0.75f) {
                const float sc = (0.75f + 0.25f * (1.0f - std::exp(-(mx - 0.75f) / 0.25f * 0.6f))) / mx;
                for (int k = 0; k < 3; k++) c[k] *= sc;
            }
            const float fl = c[0] * 0.299f + c[1] * 0.587f + c[2] * 0.114f;
            cv[i].pos = v.pos;
            for (int k = 0; k < 3; k++) {
                float x = std::clamp(fl + (c[k] - fl) * set.saturation, 0.0f, 1.0f);
                x = std::clamp((x - 0.5f) * set.contrast + 0.5f, 0.0f, 1.0f);
                cv[i].col[k] = u8(x * 255.0f + 0.5f);
            }
            cv[i].col[3] = 255;
        }
        for (size_t i = cv.size(); i < split.from.size(); i++) cv.push_back(cv[split.from[i]]);
        candyVb = buffer(UINT(cv.size() * sizeof(CandyVert)), D3D11_BIND_VERTEX_BUFFER, cv.data(), false);
        candyVbKey = key;
        candyVbReady = bool(candyVb);
    }

    bool isMegaMerged(const RenderSettings& set) const {
        return set.megaAtlas && !mode.plain && !mode.laid && !set.vertexLight && !(set.fullbright > 0)
            && megaMaterial >= 0 && megaBakeIb && !megaBakePages.empty();
    }

    // The map's light, smooth and limited, for mapLight() in the shaders. Again only when the map or the limits change.
    void bakeLight(const RenderSettings& set) {
        if (!lightmapSrv || set.vertexLight) return;
        u64 key = 1469598103934665603ull;
        key ^= u64(set.bicubicLightmaps);
        if (lightSrv && lightKey == key) return;
        const int pages = std::max(int(map->lightmaps.size()), 1), res = 512;
        D3D11_TEXTURE2D_DESC t{};
        t.Width = t.Height = UINT(res);
        t.MipLevels = 1;
        t.ArraySize = UINT(pages);
        t.Format = pages > 48 ? kLight : DXGI_FORMAT_R16G16B16A16_UNORM;   // no difference in speed
        t.SampleDesc.Count = 1;
        t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        Ref<ID3D11Texture2D> x;
        D3D11_SHADER_RESOURCE_VIEW_DESC sv{};
        sv.Format = t.Format;
        sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        sv.Texture2DArray.MipLevels = 1;
        sv.Texture2DArray.ArraySize = t.ArraySize;
        lightSrv = {};
        if (FAILED(dev->CreateTexture2D(&t, nullptr, &x)) || FAILED(dev->CreateShaderResourceView(x.p, &sv, &lightSrv))) return;
        lightKey = key;
        auto* c = ctx.p;
        Ref<ID3D11Buffer> page = buffer(sizeof(StageData), D3D11_BIND_CONSTANT_BUFFER, nullptr, true);
        ID3D11ShaderResourceView* none = nullptr;
        c->PSSetShaderResources(1, 1, &none);
        const D3D11_VIEWPORT vp{0, 0, float(res), float(res), 0, 1};
        c->RSSetViewports(1, &vp);
        c->RSSetState(raster[2][0].p);
        c->OMSetDepthStencilState(depthOff.p, 0);
        c->OMSetBlendState(blend(Stage{}), nullptr, ~0u);
        c->IASetInputLayout(nullptr);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        frameCbOfs16 = frameCbRing.upload(dev.p, c, D3D11_BIND_CONSTANT_BUFFER, &fcb, sizeof fcb, 256, 1u << 20) / 16;
        c->PSSetConstantBuffers1(0, 1, &frameCbRing.buf.p, &frameCbOfs16, &frameCbCnt16);
        c->PSSetConstantBuffers(2, 1, &page.p);
        c->PSSetSamplers(2, 1, &sLin.p);
        c->VSSetShader(vsFull.p, nullptr, 0);
        c->PSSetShader(psLightPage.p, nullptr, 0);
        for (int p = 0; p < pages; p++) {
            D3D11_RENDER_TARGET_VIEW_DESC rv{};
            rv.Format = t.Format;
            rv.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
            rv.Texture2DArray.FirstArraySlice = UINT(p);
            rv.Texture2DArray.ArraySize = 1;
            Ref<ID3D11RenderTargetView> to;
            if (FAILED(dev->CreateRenderTargetView(x.p, &rv, &to))) continue;
            StageData sd{};
            sd.color[0] = float(p);
            upload(page.p, &sd, sizeof sd);
            c->OMSetRenderTargets(1, &to.p, nullptr);
            c->PSSetShaderResources(1, 1, &lightmapSrv.p);
            c->Draw(3, 0);
        }
        ID3D11RenderTargetView* nr = nullptr;
        c->OMSetRenderTargets(1, &nr, nullptr);
    }

    // Light for a material on all that stands still: where every piece of the map has its own area, and what is painted there.
    void buildStill() {
        if (stillTried || !lightmapSrv || !gridSrv) return;
        stillTried = true;
        std::vector<u8> use(map->surfaces.size(), 0);
        for (auto& g : groups)
            if (!g.inlineModel && !g.cpuSprite && (g.candySolid || g.candySolidConst)) for (int s : g.surfs) use[size_t(s)] = 1;
        LightAtlas a;
        if (!a.build(*map, tris, split, use)) return;
        Ref<ID3D11Texture2D> tex[2];
        const DXGI_FORMAT fmt[2] = {DXGI_FORMAT_R16G16B16A16_UNORM, DXGI_FORMAT_R8G8B8A8_SNORM};
        for (int i = 0; i < 2; i++) {
            D3D11_TEXTURE2D_DESC t{};
            t.Width = t.Height = UINT(LightAtlas::kSide);
            t.MipLevels = 1;
            t.ArraySize = UINT(a.pages);
            t.Format = fmt[i];
            t.SampleDesc.Count = 1;
            t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            D3D11_SHADER_RESOURCE_VIEW_DESC sv{};
            sv.Format = fmt[i];
            sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
            sv.Texture2DArray.MipLevels = 1;
            sv.Texture2DArray.ArraySize = t.ArraySize;
            if (FAILED(dev->CreateTexture2D(&t, nullptr, &tex[i])) || FAILED(dev->CreateShaderResourceView(tex[i].p, &sv, i ? &stillFrom : &stillLight))) return;
        }
        std::vector<StillVert> v(split.from.size());
        for (size_t i = 0; i < v.size(); i++) {
            const MapVertex& m = map->verts[split.from[i]];
            const Vec3 n = normalize(m.normal);
            StillVert& o = v[i];
            o = {m.pos, {a.places[i].x, a.places[i].y}, {u8(a.places[i].page), split.facing[i], 0, 0}, {}, {}};
            memcpy(o.col, m.color, 4);
            for (int k = 0; k < 3; k++) o.n[k] = i8(std::clamp(n[k], -1.0f, 1.0f) * 127);
        }
        auto* c = ctx.p;
        Ref<ID3D11Buffer> vb = buffer(UINT(a.corners.size() * sizeof(LightAtlas::Corner)), D3D11_BIND_VERTEX_BUFFER, a.corners.data(), false);
        ID3D11ShaderResourceView* none[2] = {};
        c->PSSetShaderResources(1, 2, none);
        const D3D11_VIEWPORT vp{0, 0, float(LightAtlas::kSide), float(LightAtlas::kSide), 0, 1};
        c->RSSetViewports(1, &vp);
        c->RSSetState(raster[2][0].p);
        c->OMSetDepthStencilState(depthOff.p, 0);
        c->OMSetBlendState(blend(Stage{}), nullptr, ~0u);
        const UINT st = sizeof(LightAtlas::Corner), of = 0;
        c->IASetInputLayout(ilBake.p);
        c->IASetVertexBuffers(0, 1, &vb.p, &st, &of);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        frameCbOfs16 = frameCbRing.upload(dev.p, c, D3D11_BIND_CONSTANT_BUFFER, &fcb, sizeof fcb, 256, 1u << 20) / 16;
        c->PSSetConstantBuffers1(0, 1, &frameCbRing.buf.p, &frameCbOfs16, &frameCbCnt16);
        c->PSSetSamplers(2, 1, &sLin.p);
        c->VSSetShader(vsLightBake.p, nullptr, 0);
        c->PSSetShader(psLightBake.p, nullptr, 0);
        for (int p = 0; p < a.pages; p++) {
            Ref<ID3D11RenderTargetView> to[2];
            for (int i = 0; i < 2; i++) {
                D3D11_RENDER_TARGET_VIEW_DESC rv{};
                rv.Format = fmt[i];
                rv.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
                rv.Texture2DArray.FirstArraySlice = UINT(p);
                rv.Texture2DArray.ArraySize = 1;
                if (FAILED(dev->CreateRenderTargetView(tex[i].p, &rv, &to[i]))) return;
            }
            ID3D11RenderTargetView* rt[2] = {to[0].p, to[1].p};
            const float black[4] = {};
            for (auto* r : rt) c->ClearRenderTargetView(r, black);
            c->OMSetRenderTargets(2, rt, nullptr);
            ID3D11ShaderResourceView* in[2] = {lightmapSrv.p, gridSrv.p};
            c->PSSetShaderResources(1, 2, in);
            c->Draw(a.first[size_t(p) + 1] - a.first[size_t(p)], a.first[size_t(p)]);
        }
        ID3D11RenderTargetView* nr[2] = {};
        c->OMSetRenderTargets(2, nr, nullptr);
        stillVb = buffer(UINT(v.size() * sizeof(StillVert)), D3D11_BIND_VERTEX_BUFFER, v.data(), false);
    }

    void bakeMegaAtlas(const RenderSettings& set) {
        u64 key = 1469598103934665603ull;
        auto mix = [&](u32 v) { key = (key ^ v) * 1099511628211ull; };
        mix(texVersion);
        mix(u32(set.textureQuality));
        mix(u32(set.picmip));
        mix(u32(set.bicubicLightmaps));
        mix(bits(mode.relief ? fcb.bump : 0.0f));
        mix(bits(set.lightScale));
        mix(bits(set.lightCap));
        mix(bits(set.lightPost));
        const Look& lk = set.look;
        for (float f : lk.wall) mix(bits(f));
        for (float f : lk.floor) mix(bits(f));
        for (float f : lk.ceiling) mix(bits(f));
        mix(bits(lk.corners));
        mix(bits(lk.saturation));
        mix(bits(lk.brightness));
        if (megaReady && megaKey == key) return;

        const int pages = int(megaBakePages.size());
        const int res = pages > 64 ? 512 : 1024;
        if (!megaTex || megaRes != res || megaPages != pages) {
            megaTex = {};
            megaSrv = {};
            megaSliceRtv.clear();
            D3D11_TEXTURE2D_DESC td{};
            td.Width = td.Height = UINT(res);
            td.MipLevels = 0;
            td.ArraySize = UINT(pages);
            td.Format = kLight;
            td.SampleDesc.Count = 1;
            td.Usage = D3D11_USAGE_DEFAULT;
            td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
            if (FAILED(dev->CreateTexture2D(&td, nullptr, &megaTex))) return;
            D3D11_SHADER_RESOURCE_VIEW_DESC sv{};
            sv.Format = kLight;
            sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
            sv.Texture2DArray.MostDetailedMip = 0;
            sv.Texture2DArray.MipLevels = UINT(-1);
            sv.Texture2DArray.FirstArraySlice = 0;
            sv.Texture2DArray.ArraySize = UINT(pages);
            if (FAILED(dev->CreateShaderResourceView(megaTex.p, &sv, &megaSrv))) { megaTex = {}; return; }
            megaSliceRtv.resize(size_t(pages));
            for (int p = 0; p < pages; p++) {
                D3D11_RENDER_TARGET_VIEW_DESC rv{};
                rv.Format = kLight;
                rv.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
                rv.Texture2DArray.MipSlice = 0;
                rv.Texture2DArray.FirstArraySlice = UINT(p);
                rv.Texture2DArray.ArraySize = 1;
                dev->CreateRenderTargetView(megaTex.p, &rv, &megaSliceRtv[size_t(p)]);
            }
            megaRes = res;
            megaPages = pages;
        }

        Target tmpBake, tmpDilate;
        need(tmpBake, kLight, res, res);
        need(tmpDilate, kLight, res, res);
        Ref<ID3D11Buffer> stageCb = buffer(sizeof(StageData), D3D11_BIND_CONSTANT_BUFFER, nullptr, true);

        auto* c = ctx.p;
        ID3D11RenderTargetView* nr = nullptr;
        ID3D11ShaderResourceView* nsr[4] = {};
        c->OMSetRenderTargets(1, &nr, nullptr);
        c->PSSetShaderResources(0, 4, nsr);

        const D3D11_VIEWPORT vp{0, 0, float(res), float(res), 0, 1};
        c->RSSetViewports(1, &vp);
        c->RSSetState(raster[2][0].p);
        c->OMSetDepthStencilState(depthOff.p, 0);
        Stage opaqueSt{};
        c->OMSetBlendState(blend(opaqueSt), nullptr, ~0u);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        // this frame's own constants: they only go to the card with the view, and that is still to come
        frameCbOfs16 = frameCbRing.upload(dev.p, c, D3D11_BIND_CONSTANT_BUFFER, &fcb, sizeof fcb, 256, 1u << 20) / 16;
        c->VSSetConstantBuffers1(0, 1, &frameCbRing.buf.p, &frameCbOfs16, &frameCbCnt16);
        c->PSSetConstantBuffers1(0, 1, &frameCbRing.buf.p, &frameCbOfs16, &frameCbCnt16);
        c->VSSetConstantBuffers(2, 1, &stageCb.p);
        c->PSSetConstantBuffers(2, 1, &stageCb.p);
        ID3D11SamplerState* ss[3] = {sWrap.p, sClamp.p, sLin.p};
        c->PSSetSamplers(0, 3, ss);
        ID3D11ShaderResourceView* baseSr[2] = {lightmapSrv.p, gridSrv.p};
        c->PSSetShaderResources(1, 2, baseSr);

        const float clearZero[4] = {0, 0, 0, 0};
        const float clearBlack[4] = {0, 0, 0, 1};
        const UINT vStride = sizeof(WorldVert), vOfs = 0;

        for (int p = 0; p < pages; p++) {
            const auto& drawsP = megaBakePages[size_t(p)];
            if (drawsP.empty()) {
                c->ClearRenderTargetView(megaSliceRtv[size_t(p)].p, clearBlack);
                continue;
            }
            ID3D11ShaderResourceView* null0 = nullptr;
            c->PSSetShaderResources(0, 1, &null0);
            c->ClearRenderTargetView(tmpBake.rtv.p, clearZero);
            c->OMSetRenderTargets(1, &tmpBake.rtv.p, nullptr);
            c->IASetInputLayout(ilWorld.p);
            c->IASetVertexBuffers(0, 1, &worldVb.p, &vStride, &vOfs);
            c->IASetIndexBuffer(megaBakeIb.p, DXGI_FORMAT_R32_UINT, 0);
            c->VSSetShader(vsMegaBake.p, nullptr, 0);

            for (const auto& d : drawsP) {
                const Group& gr = groups[size_t(d.groupIdx)];
                const GpuMaterial& mt = mats[size_t(gr.material)];
                const Stage& st = mt.m.stages[0];
                const Tex& tex = textures[size_t(mt.stages[0].tex[0])];
                Item dummy{};
                dummy.material = gr.material;
                dummy.kind = K_WORLD;
                dummy.color = {255, 255, 255, 255};
                StageData sd{};
                fillStage(mt.m, st, dummy, 0.0, sd);
                upload(stageCb.p, &sd, sizeof sd);
                ID3D11SamplerState* sm0 = st.clamp ? sClamp.p : sWrap.p;
                c->PSSetSamplers(0, 1, &sm0);
                ID3D11ShaderResourceView* t0 = tex.srv.p;
                ID3D11ShaderResourceView* t3 = (mode.relief && tex.nrm) ? tex.nrm.p : flatNormal.p;
                c->PSSetShaderResources(0, 1, &t0);
                c->PSSetShaderResources(3, 1, &t3);
                c->PSSetShader(psMegaBake[size_t(mode.relief && bool(tex.nrm))].p, nullptr, 0);
                c->DrawIndexed(d.count, d.first, 0);
            }

            // 2-texel dilation gutter eliminates UV-chart seams across mip levels.
            c->IASetInputLayout(nullptr);
            c->VSSetShader(vsFull.p, nullptr, 0);
            c->PSSetShader(psMegaDilate.p, nullptr, 0);
            c->PSSetShaderResources(0, 1, &null0);
            c->OMSetRenderTargets(1, &tmpDilate.rtv.p, nullptr);
            c->PSSetShaderResources(0, 1, &tmpBake.srv.p);
            c->Draw(3, 0);

            c->PSSetShaderResources(0, 1, &null0);
            c->OMSetRenderTargets(1, &megaSliceRtv[size_t(p)].p, nullptr);
            c->PSSetShaderResources(0, 1, &tmpDilate.srv.p);
            c->Draw(3, 0);
        }

        c->OMSetRenderTargets(1, &nr, nullptr);
        c->PSSetShaderResources(0, 4, nsr);
        c->GenerateMips(megaSrv.p);
        megaKey = key;
        megaReady = true;
    }

    // A whole triangle takes its material and the direction of the pattern from its first corner (VsLaid). On curves the
    // corners differ, and the two triangles of a piece have to agree, or the seam between two directions zigzags. So the
    // middle between the two corners that differ most decides, and a corner that faces the same way goes first.
    void turnTriangles(const Map& m) {
        auto facing = [](Vec3 n) {   // the same steps as in VsLaid
            const int a = int(std::lround(std::atan2(n.y, n.x) * 1.2732395f));
            return n.z > 0.7f ? 10 : n.z < -0.7f ? 11 : a == -4 ? 4 : a;
        };
        tris.assign(m.indexes.begin(), m.indexes.end());
        for (const auto& s : m.surfaces)
            for (u32 k = 0; k + 2 < s.numIndexes; k += 3) {
                u32* t = &tris[s.firstIndex + k];
                Vec3 n[3];
                for (size_t i = 0; i < 3; i++) n[i] = normalize(m.verts[t[i]].normal);
                const float d[3] = {dot(n[1], n[2]), dot(n[2], n[0]), dot(n[0], n[1])};   // each one is about the other two
                const size_t odd = d[0] < d[1] ? d[0] < d[2] ? 0 : 2 : d[1] < d[2] ? 1 : 2;
                if (d[odd] > 0.9999f) continue;   // flat
                const Vec3 mid = normalize(n[(odd + 1) % 3] + n[(odd + 2) % 3]);
                const int want = facing(mid);
                size_t first = 0;
                float best = -9;
                for (size_t i = 0; i < 3; i++)
                    if (const float q = dot(n[i], mid) + (facing(n[i]) == want ? 4.0f : 0.0f); q > best + 1e-4f) { best = q; first = i; }
                std::rotate(t, t + first, t + 3);
            }
    }

    void updateVisibility(const View& v, const RenderSettings& set) {
        const int c = map->leafCluster(map->leafAt(v.origin));
        const bool area = v.areamask && memcmp(visArea, v.areamask, 32);
        const bool candyMerged = isCandyMerged(set);
        const bool megaMerged = isMegaMerged(set) && megaReady;
        const bool sameState = !visDirty && c == visCluster && !area
            && candyMerged == visCandy && mode.tinted == visTinted && megaMerged == visMega;
        if (sameState) {
            if (visClusterFullPvs && activeWorldIb) return;
            const Vec3 dOrg = v.origin - visOrigin;
            if (dot(dOrg, dOrg) <= 64.0f * 64.0f
                && dot(v.axis.f, visAxis.f) >= visGuardCos
                && dot(v.axis.u, visAxis.u) >= visGuardCos
                && v.fovX <= visFovX + 0.5f && v.fovY <= visFovY + 0.5f)
                return;
        }
        // O(1) cluster full-PVS cache hit: immutable VRAM IB, 0 BSP walk, 0 GPU upload.
        const bool canClusterCache = (candyMerged || megaMerged) && c >= 0;
        if (canClusterCache) {
            if (size_t(c) >= clusterCache.size()) clusterCache.resize(size_t(c) + 1);
            const ClusterCache& cc = clusterCache[size_t(c)];
            if (cc.valid && cc.ib
                && cc.candy == candyMerged && cc.tinted == mode.tinted && cc.mega == megaMerged
                && (!v.areamask || !memcmp(cc.area, v.areamask, 32))) {
                visCluster = c;
                visDirty = false;
                visCandy = candyMerged;
                visTinted = mode.tinted;
                visMega = megaMerged;
                visClusterFullPvs = true;
                if (v.areamask) memcpy(visArea, v.areamask, 32);
                activeWorldIb = cc.ib.p;
                worldIbByteOfs = 0;
                candyFirst = cc.candyFirst;
                candyCount = cc.candyCount;
                megaFirst = cc.megaFirst;
                megaCount = cc.megaCount;
                for (auto& g : groups) {
                    if (g.inlineModel || g.cpuSprite) continue;
                    g.first = 0;
                    g.count = 0;
                }
                for (const auto& sp : cc.spans) {
                    groups[sp.group].first = sp.first;
                    groups[sp.group].count = sp.count;
                }
                if (!spriteGroups.empty()) {
                    for (int n : spriteGroups)
                        for (int s : groups[size_t(n)].surfs) visMark[size_t(s)] = 0;
                    for (int s : cc.sprites) visMark[size_t(s)] = 1;
                }
                seenVersion++;
                return;
            }
        }
        visCluster = c;
        visDirty = false;
        visCandy = candyMerged;
        visTinted = mode.tinted;
        visMega = megaMerged;
        visClusterFullPvs = false;
        visOrigin = v.origin;
        visAxis = v.axis;
        visFovX = v.fovX;
        visFovY = v.fovY;
        if (v.areamask) memcpy(visArea, v.areamask, 32);

        bool builtFullPvs = false;
        if (canClusterCache && !clusterCache[size_t(c)].tooBig) {
            map->visibleSurfacesOrdered(v.origin, nullptr, nullptr, c, v.areamask, visMark, visOrder);
            size_t totalIdx = 0;
            for (int s : visOrder)
                if (surfGroup[size_t(s)] >= 0) totalIdx += map->surfaces[size_t(s)].numIndexes;
            if (totalIdx <= 48000) {
                builtFullPvs = true;
            } else {
                clusterCache[size_t(c)].tooBig = true;
            }
        }
        if (!builtFullPvs) {
            // Conservative guard-band frustum (+28 deg FOV, +64 world units) eliminates per-mouse-move IB rebuilds with 0 pop-in.
            const float guardFovX = std::min(v.fovX + 28.0f, 162.0f);
            const float guardFovY = std::min(v.fovY + 28.0f, 154.0f);
            const float maxTurn = std::min(guardFovX - v.fovX, guardFovY - v.fovY) * 0.45f;
            visGuardCos = maxTurn > 0.5f ? std::cos(deg2rad(maxTurn)) : 1.0f;
            const Vec3 r = -v.axis.l, u = v.axis.u, f = v.axis.f;
            const float gsx = 1.0f / std::tan(deg2rad(guardFovX) * 0.5f);
            const float gsy = 1.0f / std::tan(deg2rad(guardFovY) * 0.5f);
            const Vec3 gpn[5] = {
                f,
                normalize(f + r * gsx),
                normalize(f - r * gsx),
                normalize(f + u * gsy),
                normalize(f - u * gsy)
            };
            const float gpd[5] = {
                -dot(gpn[0], v.origin) + 60.0f,
                -dot(gpn[1], v.origin) + 64.0f,
                -dot(gpn[2], v.origin) + 64.0f,
                -dot(gpn[3], v.origin) + 64.0f,
                -dot(gpn[4], v.origin) + 64.0f
            };
            map->visibleSurfacesOrdered(v.origin, gpn, gpd, c, v.areamask, visMark, visOrder);
        }
        worldIndices.clear();
        candyFirst = 0;
        candyCount = 0;
        megaFirst = 0;
        megaCount = 0;
        for (auto& g : groups) {
            if (g.inlineModel || g.cpuSprite) continue;
            g.visSurfs.clear();
            g.first = 0;
            g.count = 0;
        }
        if (candyMerged) {
            for (int s : visOrder) {
                const int gi = surfGroup[size_t(s)];
                if (gi < 0) continue;
                auto& g = groups[size_t(gi)];
                if (groupIsCandy(g)) {
                    const auto& q = map->surfaces[size_t(s)];
                    worldIndices.insert(worldIndices.end(), &tris[q.firstIndex], &tris[q.firstIndex] + q.numIndexes);
                } else {
                    g.visSurfs.push_back(s);
                }
            }
            candyCount = u32(worldIndices.size()) - candyFirst;
        } else if (megaMerged) {
            for (int s : visOrder) {
                const int gi = surfGroup[size_t(s)];
                if (gi < 0) continue;
                if (surfIsMega[size_t(s)]) {
                    const auto& q = map->surfaces[size_t(s)];
                    worldIndices.insert(worldIndices.end(), &tris[q.firstIndex], &tris[q.firstIndex] + q.numIndexes);
                } else {
                    groups[size_t(gi)].visSurfs.push_back(s);
                }
            }
            megaCount = u32(worldIndices.size()) - megaFirst;
        } else {
            for (int s : visOrder) {
                const int gi = surfGroup[size_t(s)];
                if (gi >= 0) groups[size_t(gi)].visSurfs.push_back(s);
            }
        }
        for (auto& g : groups) {
            if (g.inlineModel || g.cpuSprite || g.visSurfs.empty()) continue;
            g.first = u32(worldIndices.size());
            for (int s : g.visSurfs) {
                const auto& q = map->surfaces[size_t(s)];
                worldIndices.insert(worldIndices.end(), &tris[q.firstIndex], &tris[q.firstIndex] + q.numIndexes);
            }
            g.count = u32(worldIndices.size()) - g.first;
        }
        if (builtFullPvs && !worldIndices.empty()) {
            ClusterCache& cc = clusterCache[size_t(c)];
            cc.ib = buffer(UINT(worldIndices.size() * 4), D3D11_BIND_INDEX_BUFFER, worldIndices.data(), false);
            cc.valid = bool(cc.ib);
            cc.candy = candyMerged;
            cc.tinted = mode.tinted;
            cc.mega = megaMerged;
            if (v.areamask) memcpy(cc.area, v.areamask, 32);
            else memset(cc.area, 0, 32);
            cc.candyFirst = candyFirst;
            cc.candyCount = candyCount;
            cc.megaFirst = megaFirst;
            cc.megaCount = megaCount;
            cc.spans.clear();
            for (size_t gi = 0; gi < groups.size(); gi++) {
                const auto& g = groups[gi];
                if (!g.inlineModel && !g.cpuSprite && g.count)
                    cc.spans.push_back({u32(gi), g.first, g.count});
            }
            cc.sprites.clear();
            for (int n : spriteGroups)
                for (int s : groups[size_t(n)].surfs)
                    if (visMark[size_t(s)]) cc.sprites.push_back(s);
            activeWorldIb = cc.ib.p;
            worldIbByteOfs = 0;
            visClusterFullPvs = cc.valid;
        } else if (!worldIndices.empty()) {
            worldIbByteOfs = worldIbRing.upload(dev.p, ctx.p, D3D11_BIND_INDEX_BUFFER, worldIndices.data(),
                worldIndices.size() * 4, 16, 1u << 22);   // 4 MB DEFAULT ring updated by tight byte-range UpdateSubresource1
            activeWorldIb = worldIbRing.buf.p;
        } else {
            activeWorldIb = nullptr;
            worldIbByteOfs = 0;
        }
        seenVersion++;
    }

    // ---- constants ----
    // Outlined players, as tight 1-pixel-snapped rectangles on screen. Overlapping ones are joined.
    void gatherRims(const RenderSettings& set) {
        rimUsed = false;
        if (rims.empty()) return;
        float line = 0;
        for (auto& r : set.rim) line = std::max(line, r.line[3]);
        if (line <= 0) { rims.clear(); return; }
        const float pad = std::ceil(std::max(line * float(rh) / 1440, 1.0f)) + 2.0f;
        const float fw = float(rw), fh = float(rh);
        std::vector<Part> out;
        out.reserve(rims.size());
        for (Part p : rims) {
            p.x0 = std::max(std::floor(p.x0 * fw - pad) / fw, 0.0f);
            p.y0 = std::max(std::floor(p.y0 * fh - pad) / fh, 0.0f);
            p.x1 = std::min(std::ceil(p.x1 * fw + pad) / fw, 1.0f);
            p.y1 = std::min(std::ceil(p.y1 * fh + pad) / fh, 1.0f);
            if (p.x1 <= p.x0 || p.y1 <= p.y0) continue;
            for (size_t i = 0; i < out.size();) {
                const Part& q = out[i];
                if (q.x0 > p.x1 || q.x1 < p.x0 || q.y0 > p.y1 || q.y1 < p.y0) { i++; continue; }
                p = {std::min(p.x0, q.x0), std::min(p.y0, q.y0), std::max(p.x1, q.x1), std::max(p.y1, q.y1)};
                out.erase(out.begin() + long(i));
                i = 0;
            }
            out.push_back(p);
        }
        auto area = [](const Part& p) { return (p.x1 - p.x0) * (p.y1 - p.y0); };
        while (out.size() > 32) {   // merge the pair with smallest added area
            size_t bi = 0, bj = 1;
            float best = 1e9f;
            for (size_t i = 0; i < out.size(); i++)
                for (size_t j = i + 1; j < out.size(); j++) {
                    const Part u{std::min(out[i].x0, out[j].x0), std::min(out[i].y0, out[j].y0),
                        std::max(out[i].x1, out[j].x1), std::max(out[i].y1, out[j].y1)};
                    const float waste = area(u) - area(out[i]) - area(out[j]);
                    if (waste < best) { best = waste; bi = i; bj = j; }
                }
            out[bi] = {std::min(out[bi].x0, out[bj].x0), std::min(out[bi].y0, out[bj].y0),
                std::max(out[bi].x1, out[bj].x1), std::max(out[bi].y1, out[bj].y1)};
            out.erase(out.begin() + long(bj));
        }
        rims = std::move(out);
        rimUsed = !rims.empty();
    }

    void send(Constants& c) {
        if (c.used > c.cap || !c.buf) {
            c.cap = std::max(c.used * 2, size_t(1) << 18);
            c.buf = buffer(UINT(c.cap), D3D11_BIND_CONSTANT_BUFFER, nullptr, true);
        }
        c.gpuBase16 = 0;
        upload(c.buf.p, c.data.data(), c.used);
    }

    void sendRing(Constants& c) {
        if (!c.used) { c.gpuBase16 = 0; return; }
        const size_t aligned = (c.used + 255) & ~size_t(255);
        if (aligned > c.cap || !c.buf) {
            c.cap = std::max(aligned * 8, size_t(1) << 21);   // 2 MB CB ring
            c.gpuCursor = 0;
            c.lap = {};
            c.buf = buffer(UINT(c.cap), D3D11_BIND_CONSTANT_BUFFER, nullptr, true);
        }
        const bool wrap = c.gpuCursor + aligned > c.cap, free = c.lap.free(aligned + (wrap ? c.cap - c.gpuCursor : 0), c.cap);
        if (wrap) c.gpuCursor = 0;
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx->Map(c.buf.p, 0, wrap && !free ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE, 0, &m))) {
            memcpy(static_cast<u8*>(m.pData) + c.gpuCursor, c.data.data(), c.used);
            ctx->Unmap(c.buf.p, 0);
        }
        c.gpuBase16 = u32(c.gpuCursor / 16);
        c.gpuCursor += aligned;
    }

    static u32 bits(float f) {
        u32 u;
        memcpy(&u, &f, 4);
        return u;
    }

    void fillStage(const Material& m, const Stage& s, const Item& it, double now, StageData& o) {
        o = {};
        double t = (now - it.time) * 0.001;
        float c[4] = {1, 1, 1, 1}, ec[4] = {it.color.r / 255.0f, it.color.g / 255.0f, it.color.b / 255.0f,
            it.color.a / 255.0f};
        o.flags = u32(s.tcGen);
        switch (s.rgbGen) {
        case RgbGen::Const:
            for (int i = 0; i < 3; i++) c[i] = s.color[i];
            break;
        case RgbGen::Wave: c[0] = c[1] = c[2] = std::clamp(m.sky ? s.rgbWave.middle() : s.rgbWave.eval(t), 0.0f, 1.0f); break;
        case RgbGen::Entity:
            if (it.kind == K_MODEL)
                o.flags |= F_ENTCOLOR;
            else
                for (int i = 0; i < 3; i++) c[i] = ec[i];
            break;
        case RgbGen::OneMinusEntity:
            if (it.kind == K_MODEL)
                o.flags |= F_ENTCOLOR_INV;
            else
                for (int i = 0; i < 3; i++) c[i] = 1 - ec[i];
            break;
        case RgbGen::Vertex:
            if (it.kind != K_MODEL)
                o.flags |= F_VCOLOR;
            else
                o.flags |= F_ENTCOLOR;
            if (it.kind == K_WORLD && !s.lit) for (int i = 0; i < 3; i++) c[i] = 1;
            break;
        case RgbGen::OneMinusVertex: o.flags |= F_VCOLOR_INV; break;
        case RgbGen::LightingDiffuse:
            if (it.kind == K_MODEL) o.flags |= F_DIFFUSE | F_ENTCOLOR;
            break;
        default: break;
        }
        switch (s.alphaGen) {
        case AlphaGen::Const: c[3] = s.color[3]; break;
        case AlphaGen::Wave: c[3] = std::clamp(m.sky ? s.alphaWave.middle() : s.alphaWave.eval(t), 0.0f, 1.0f); break;
        case AlphaGen::Entity:
            if (it.kind == K_MODEL) o.flags |= F_ENTALPHA; else c[3] = ec[3];
            break;
        case AlphaGen::OneMinusEntity:
            if (it.kind == K_MODEL) o.flags |= F_ENTALPHA_INV; else c[3] = 1 - ec[3];
            break;
        case AlphaGen::Vertex:
            if (it.kind != K_MODEL)
                o.flags |= F_VALPHA;
            else
                o.flags |= F_ENTALPHA;
            break;
        case AlphaGen::OneMinusVertex: o.flags |= F_VALPHA_INV; break;
        case AlphaGen::LightingSpecular: o.flags |= F_SPECALPHA; break;
        default: break;
        }
        if (it.kind == K_POLY) o.flags |= F_VCOLOR | F_VALPHA;
        if (s.lit) o.flags |= F_LIT;
        if (s.lightmap) o.flags |= F_LMONLY | 1;
        o.flags |= u32(s.alphaTest) << 7;
        if (s.blended && s.dst == Blend::One) o.flags |= F_ADDITIVE;
        if (s.blended && (s.src == Blend::DstColor || s.src == Blend::InvDstColor || s.src == Blend::Zero))
            o.flags |= F_TINTS | (s.dst == Blend::InvSrcColor || s.src == Blend::InvDstColor ? F_DARKENS : 0u);
        else if (s.blended && (s.dst == Blend::One || s.src == Blend::One))
            o.flags |= F_ADDS;
        memcpy(o.color, c, 16);
        float a = 1, b = 0, cc = 0, d = 1, tx = 0, ty = 0;   // row vectors: s' = a*s + cc*t + tx, t' = b*s + d*t + ty
        auto apply = [&](float m00, float m01, float m10, float m11, float e, float f) {
            float na = a * m00 + b * m10, nb = a * m01 + b * m11, nc = cc * m00 + d * m10, nd = cc * m01 + d * m11,
                nx = tx * m00 + ty * m10 + e, ny = tx * m01 + ty * m11 + f;
            a = na;
            b = nb;
            cc = nc;
            d = nd;
            tx = nx;
            ty = ny;
        };
        for (auto& q : s.tcMods)
            switch (q.type) {
            case TcMod::Scroll: {
                double x = q.v[0] * t, y = q.v[1] * t;
                apply(1, 0, 0, 1, float(x - std::floor(x)), float(y - std::floor(y)));
                break;
            }
            case TcMod::Scale: apply(q.v[0], 0, 0, q.v[1], 0, 0); break;
            case TcMod::Rotate: {
                double g = std::fmod(-double(q.v[0]) * t, 360.0) * double(kPi) / 180;
                float sn = float(std::sin(g)), cs = float(std::cos(g));
                apply(cs, sn, -sn, cs, 0.5f - 0.5f * cs + 0.5f * sn, 0.5f - 0.5f * sn - 0.5f * cs);
                break;
            }
            case TcMod::Stretch: {
                float w0 = q.wave.eval(t), p = w0 ? 1 / w0 : 1;
                apply(p, 0, 0, p, 0.5f - 0.5f * p, 0.5f - 0.5f * p);
                break;
            }
            case TcMod::Transform: apply(q.v[0], q.v[1], q.v[2], q.v[3], q.v[4], q.v[5]); break;
            case TcMod::Turb:
                o.turb[0] = q.v[1];
                { double p = double(q.v[2]) + t * double(q.v[3]); o.turb[1] = float(p - std::floor(p)); }
                o.turb[2] = 1;
                break;
            default: break;
            }
        o.tc0[0] = a;
        o.tc0[1] = cc;
        o.tc0[2] = tx;
        o.tc1[0] = b;
        o.tc1[1] = d;
        o.tc1[2] = ty;
        if (m.sky)
            o.vec0[0] = m.cloudHeight;
        else if (s.tcGen == TcGen::Vector)
            for (int i = 0; i < 3; i++) { o.vec0[i] = s.tcVec[0][i]; o.vec1[i] = s.tcVec[1][i]; }
        for (auto& q : m.deforms) {
            if (q.type == Deform::Wave) {
                o.deformType = 1;
                o.deformParm[3] = q.spread;
            } else if (q.type == Deform::Bulge) {
                o.deformType = 2;
                o.deformParm[0] = q.move.x;
                o.deformParm[1] = q.move.y;
                o.deformParm[2] = q.move.z;
            } else if (q.type == Deform::Move) {
                o.deformType = 3;
                for (int i = 0; i < 3; i++) o.deformParm[i] = q.move[i];
            } else
                continue;
            o.waveFn = u32(q.wave.fn);
            o.deformWave[0] = q.wave.base;
            o.deformWave[1] = q.wave.amp;
            o.deformWave[2] = q.wave.phase;
            o.deformWave[3] = q.wave.freq;
            break;
        }
    }

    // ---- what a frame consists of ----
    struct Mode {   // what the settings mean for the map's surfaces this frame
        bool plain = false, tinted = false, relief = false;   // plain: no texture shows, tinted: not even its own colour
        bool laid = false;   // another material lies on some of it
    } mode;

    static bool moves(const Stage& s, size_t pictures) {
        if (s.rgbGen == RgbGen::Wave || s.alphaGen == AlphaGen::Wave || (pictures > 1 && s.animFreq > 0)) return true;
        for (auto& q : s.tcMods)
            if (q.type == TcMod::Scroll || q.type == TcMod::Rotate || q.type == TcMod::Stretch || q.type == TcMod::Turb)
                return true;
        return false;
    }

    // Everything one layer of a surface needs, looked up once.
    // The sky instead of a map's own layers, or below them: 1 one colour, 2 a painted one

    Cmd command(const Item& it, size_t n, const RenderSettings& set, double now, Constants& to) {
        auto& mt = mats[size_t(it.material)];
        const Stage& s = mt.m.stages[n];
        auto& gs = mt.stages[n];
        const auto& tx = gs.tex;
        const int k = it.kind == K_INLINE ? int(K_WORLD) : it.kind;
        size_t frame = 0;
        if (mt.m.sky && tx.size() > 1) {
            // Skies like Thunderstruck's have lightning: one picture of 23 is a flash. Without fine textures the whole sky is one
            // colour, and the flash and the pulse of its brightness turn into strobing. So a sky moves but never flashes.
            if (gs.calm < 0) {
                size_t most = 0;
                for (size_t i = 0; i < tx.size(); i++)
                    if (const size_t n = size_t(std::count(tx.begin(), tx.end(), tx[i])); n > most) { most = n; gs.calm = int(i); }
            }
            frame = size_t(gs.calm);
        } else if (tx.size() > 1 && s.animFreq > 0)
            frame = size_t(std::max((now - it.time) * 0.001 * double(s.animFreq), 0.0)) % tx.size();
        const Tex& tex = textures[size_t(tx[frame])];
        Cmd c{};
        c.solidIdx = 0xff;
        // Fast path for static MD3 model stages: skip fillStage() and FNV-1a hashing every frame.
        if (k == K_MODEL && !moves(s, tx.size())) {
            if (!gs.modelStatic) {
                fillStage(mt.m, s, it, now, gs.modelStage);
                gs.modelHash = Constants::hashStage(gs.modelStage);
                gs.modelStatic = true;
            }
            if (gs.modelRingGen == to.gen) {
                c.stage = gs.modelRingOfs;
            } else {
                c.stage = to.pushStageHashed(gs.modelStage, gs.modelHash);
                gs.modelRingGen = to.gen;
                gs.modelRingOfs = c.stage;
            }
            const bool leanPlayer = it.styled && !s.blended && s.alphaTest == AlphaTest::None;
            c.ps = leanPlayer ? psPlayerStyled[direct].p : psStage[2 + size_t(direct)].p;
            c.tex = tex.srv.p;
            c.nrm = flatNormal.p;
            c.sm = s.clamp ? sClamp.p : sWrap.p;
            c.bs = blend(s);
            c.ds = depth[s.depthEqual][s.depthWrite].p;
            return c;
        }
        StageData sd;
        fillStage(mt.m, s, it, now, sd);
        if (s.lit && mode.relief && !mode.laid && textures[size_t(tx[0])].nrm) sd.flags |= F_BUMP;
        const bool opaque = k == K_WORLD && !s.blended && s.alphaTest == AlphaTest::None && !mt.m.sky,
            relief = sd.flags & F_BUMP;
        c.solid = opaque && s.depthWrite && !s.depthEqual;
        c.simpleVs = it.kind == K_WORLD && mt.m.deforms.empty()
            && (s.tcGen == TcGen::Base || s.tcGen == TcGen::Lightmap) && sd.turb[2] == 0;
        const bool leanPlayer = k == K_MODEL && it.styled && !s.blended && s.alphaTest == AlphaTest::None;
        c.ps = (mt.m.sky && k != K_MODEL) ? psSky[direct].p
            : leanPlayer ? psPlayerStyled[direct].p
            : psStage[size_t(k == K_MODEL) * 2 + size_t(direct)].p;
        constexpr u32 kPlain = 3u | F_VCOLOR | F_VCOLOR_INV | F_VALPHA | F_VALPHA_INV | F_ADDITIVE | F_ADDS | F_TINTS | F_DARKENS;
        if (k != K_MODEL && !mt.m.sky && it.fog < 0 && !(sd.flags & ~kPlain)) c.ps = psStage[4 + size_t(direct)].p;
        bool blank = false, unseen = false;
        const bool simpleTc = sd.tc0[0] > 0 && sd.tc1[1] > 0 && sd.tc0[1] == 0 && sd.tc1[0] == 0;
        if (opaque && s.lit && !(set.fullbright > 0) && !(sd.flags & ~u32(F_LIT | F_BUMP | 3)) && (!relief || simpleTc)) {
            unseen = mode.plain;
            blank = unseen && !relief;
            if (mode.tinted) for (float& v : sd.color) v = 1;
            if (blank) {   // the same for every material, so all of them become one draw
                sd.flags = F_LIT;
                sd.tc0[0] = sd.tc1[1] = 1;
                sd.tc0[1] = sd.tc0[2] = sd.tc1[0] = sd.tc1[2] = 0;
                sd.turb[0] = sd.turb[1] = sd.turb[2] = 0;
            }
            const u8 idx = u8(size_t(!unseen) * 8 + size_t(!set.vertexLight) * 4 + size_t(relief) * 2 + size_t(direct));
            const u8 lit = u8((idx & 1) | (idx >> 1 & 2));
            c.ps = mode.laid ? psMaterial[size_t(lit) * 2].p : psSolid[size_t(idx) * 2].p;
            if (mode.laid && unseen) c.solidIdx = u8(kSolidLaid + lit + (it.fog < 0 ? 0 : 4));
            else if (it.fog < 0) c.solidIdx = mode.laid ? u8(kSolidMaterial + lit) : idx;
        }
        c.tex = unseen ? white.p : tex.srv.p;
        c.nrm = relief && tex.nrm ? tex.nrm.p : flatNormal.p;
        c.sm = s.clamp && !blank ? sClamp.p : sWrap.p;
        c.bs = blend(s);
        c.ds = depth[s.depthEqual][s.depthWrite && !mt.m.sky && k != K_POLY].p;
        c.stage = to.pushStage(sd);
        return c;
    }

    // moving collects the layers that change with time
    void addDraw(const Item& it, u64 key, const RenderSettings& set, double now, std::vector<Cmd>& out,
        std::vector<Draw>& list, Constants& to, std::vector<World::Moving>* moving = nullptr) {
        auto& mt = mats[size_t(it.material)];
        const int k = it.kind == K_INLINE ? int(K_WORLD) : it.kind;
        Draw dr{&it, raster[k == K_POLY || mt.m.cull == Cull::None ? 2 : mt.m.cull == Cull::Back ? 1
            : 0][mt.m.polygonOffset].p, key, k, it.first, it.count, u32(out.size()), 0};
        // Pictures and plain colours are drawn behind everything at once (PsSkyView). Only the clouds of a map's own sky stay.
        const bool behind = mt.m.sky && k == K_WORLD && (set.look.sky == SKY_COLOUR || (set.look.sky && scenery.sky()));
        for (size_t i = behind ? mt.m.stages.size() : 0; i < mt.m.stages.size(); i++) {
            auto& s = mt.m.stages[i];
            // a restyled player is one solid layer
            if ((s.detail && !set.textureQuality) || (it.styled && i)) continue;
            if (moving && moves(s, mt.stages[i].tex.size())) moving->push_back({u32(out.size()), &it, i});
            out.push_back(command(it, i, set, now, to));
            dr.cmds++;
        }
        if (dr.cmds) list.push_back(dr);
    }

    static u64 mapKey(float sort) { return u64(std::clamp(sort * 16, 0.0f, 1023.0f)) << 52 | u64(1) << 51; }

    void refreshWorld(const RenderSettings& set, double now) {
        const bool candyMerged = isCandyMerged(set);
        const bool megaMerged = isMegaMerged(set) && megaReady;
        const bool skipPre = candyMerged || megaMerged;
        u64 key = 1;
        for (int b : {set.textureQuality, int(mode.plain), int(mode.tinted), int(mode.relief), int(set.vertexLight),
            int(set.fullbright > 0), std::min(set.look.sky, 2), int(scenery.sky() != nullptr), int(mode.laid), int(direct), int(candyMerged), int(megaMerged), int(skipPre)})
            key = key << 2 | u64(b);
        if (wd.key != key || wd.loaded != texVersion) {
            wd.key = key;
            wd.loaded = texVersion;
            wd.spanVer = 0;
            wd.skipPrepass = skipPre;
            wd.items.clear();
            wd.cmds.clear();
            wd.draws.clear();
            wd.moving.clear();
            wd.solid.clear();
            kept.clear();
            wd.items.reserve(groups.size() + 2);
            std::map<int, u32> fogObj;
            auto getFogObj = [&](int fog) {
                auto [o, fresh] = fogObj.try_emplace(fog, 0);
                if (fresh) {
                    ObjCb b;
                    identity(b);
                    fillFog(b, fog);
                    o->second = kept.push(&b, sizeof b);
                }
                return o->second;
            };
            bool candyEmitted = !candyMerged;
            bool megaEmitted = !megaMerged;
            auto emitCandy = [&] {
                candyEmitted = true;
                const u32 obj = getFogObj(-1);
                wd.items.push_back({float(SORT_OPAQUE), 0, candyMaterial, nullptr, 0, candyFirst, candyCount, 0, obj,
                    K_WORLD, false, 0, {}, 0, false, false, 0, -1});
                const size_t before = wd.draws.size();
                addDraw(wd.items.back(), mapKey(float(SORT_OPAQUE)), set, now, wd.cmds, wd.draws, kept, &wd.moving);
                if (wd.draws.size() > before) {
                    Draw& dr = wd.draws.back();
                    dr.groupIdx = -1;
                    for (u32 i = 0; i < dr.cmds; i++) wd.cmds[dr.cmd + i].fixed = 1;
                }
            };
            auto emitMega = [&] {
                megaEmitted = true;
                const u32 obj = getFogObj(-1);
                wd.items.push_back({float(SORT_OPAQUE), 0, megaMaterial, nullptr, 0, megaFirst, megaCount, 0, obj,
                    K_WORLD, false, 0, {}, 0, false, false, 0, -1});
                StageData sd{};
                sd.tc0[0] = sd.tc1[1] = 1;
                Stage opaqueSt{};
                Cmd mc{};
                mc.tex = white.p;
                mc.nrm = flatNormal.p;
                mc.sm = sWrap.p;
                mc.bs = blend(opaqueSt);
                mc.ds = depth[0][1].p;
                mc.ps = psMegaSolid[size_t(direct) * 2].p;
                mc.stage = kept.pushStage(sd);
                mc.fixed = 1;
                mc.solid = 1;
                mc.simpleVs = 1;
                mc.solidIdx = kSolidMega;
                const u32 ci = u32(wd.cmds.size());
                wd.cmds.push_back(mc);
                Draw dr{&wd.items.back(), raster[0][0].p, mapKey(float(SORT_OPAQUE)), K_WORLD, megaFirst, megaCount, ci, 1};
                dr.groupIdx = -3;
                wd.draws.push_back(dr);
            };
            for (size_t gi = 0; gi < groups.size(); gi++) {
                auto& gr = groups[gi];
                if (gr.inlineModel || gr.cpuSprite) continue;
                if (candyMerged && groupIsCandy(gr)) continue;
                if (megaMerged && gr.megaSolid) continue;
                const Material& m = mats[size_t(gr.material)].m;
                const float effSort = m.sky ? 3.01f : m.sort;
                if (!candyEmitted && effSort >= float(SORT_OPAQUE)) emitCandy();
                if (!megaEmitted && effSort >= float(SORT_OPAQUE)) emitMega();
                const u32 obj = getFogObj(gr.fog);
                wd.items.push_back({m.sort, 0, gr.material, nullptr, 0, gr.first, gr.count, 0, obj, K_WORLD, false, 0,
                    {}, 0, false, false, 0, gr.fog});
                const size_t before = wd.draws.size();
                const u64 dk = m.sky ? (mapKey(float(SORT_OPAQUE)) | (u64(1) << 49)) : mapKey(m.sort);
                addDraw(wd.items.back(), dk, set, now, wd.cmds, wd.draws, kept, &wd.moving);
                if (wd.draws.size() == before) continue;
                Draw& dr = wd.draws.back();
                dr.groupIdx = int(gi);
                for (u32 i = 0; i < dr.cmds; i++) wd.cmds[dr.cmd + i].fixed = 1;
            }
            if (!candyEmitted) emitCandy();
            if (!megaEmitted) emitMega();
            send(kept);
        }
        if (wd.spanVer != seenVersion) {
            wd.spanVer = seenVersion;
            wd.solid.clear();
            for (auto& dr : wd.draws) {
                if (dr.groupIdx == -1) {
                    dr.first = candyFirst;
                    dr.count = candyCount;
                } else if (dr.groupIdx == -3) {
                    dr.first = megaFirst;
                    dr.count = megaCount;
                } else if (dr.groupIdx >= 0) {
                    dr.first = groups[size_t(dr.groupIdx)].first;
                    dr.count = groups[size_t(dr.groupIdx)].count;
                }
                if (wd.skipPrepass || !dr.count || dr.it->sort > 3 || !wd.cmds[dr.cmd].solid) continue;
                const bool bent = !mats[size_t(dr.it->material)].m.deforms.empty();
                if (!wd.solid.empty() && !bent) {
                    auto& p = wd.solid.back();
                    if (!p.bent && p.rs == dr.rs && p.first + p.count == dr.first) { p.count += dr.count; continue; }
                }
                wd.solid.push_back({dr.rs, dr.first, dr.count, dr.cmd, bent});
            }
        }
        for (auto& m : wd.moving) wd.cmds[m.cmd] = command(*m.it, m.stage, set, now, ring);
    }

    void fillFog(ObjCb& o, int fog) {
        if (fog < 0 || !map || size_t(fog) >= map->fogs.size()) return;
        if (fogs.size() != map->fogs.size()) fogs.assign(map->fogs.size(), {});
        auto& q = fogs[size_t(fog)];
        if (!q.read) {
            q.read = true;
            auto& f = map->fogs[size_t(fog)];
            Material m = lib->compile(*fs, f.shader, Surface::VertexLit);
            if (m.fogDepth > 0) {
                q.c[0] = m.fogColor.x;
                q.c[1] = m.fogColor.y;
                q.c[2] = m.fogColor.z;
                q.c[3] = 1 / m.fogDepth;
            }
            q.mn = f.brush >= 0 ? f.mins : Vec3{-1e6f, -1e6f, -1e6f};
            q.mx = f.brush >= 0 ? f.maxs : Vec3{1e6f, 1e6f, 1e6f};
        }
        if (q.c[3] <= 0) return;
        memcpy(o.fog, q.c, 16);
        o.fogMin = q.mn;
        o.fogMax = q.mx;
    }

    void identity(ObjCb& o) {
        o = {};
        o.r0[0] = o.r1[1] = o.r2[2] = 1;
        for (float& f : o.entColor) f = 1;
    }

    void place(ObjCb& o, Vec3 org, const Axis& x, float s) {
        float* r[3] = {o.r0, o.r1, o.r2};
        for (int i = 0; i < 3; i++) {
            r[i][0] = x.f[i] * s;
            r[i][1] = x.l[i] * s;
            r[i][2] = x.u[i] * s;
            r[i][3] = org[i];
        }
    }
};

Renderer::Renderer() : d(std::make_unique<Impl>()) {}

Renderer::~Renderer() {
    if (d->ctx) d->ctx->ClearState();
}

int Renderer::width() const { return d->w; }
int Renderer::height() const { return d->h; }

bool Renderer::init(void* hwnd, int w, int h, const Vfs* fs, const MaterialLib* mats) {
    d->hwnd = HWND(hwnd);
    d->w = w;
    d->h = h;
    d->fs = fs;
    d->lib = mats;
    d->cur = set;
    if (!d->createDevice(*this)) return false;
    d->createStates();
    d->scenery.start(d->dev.p, d->ctx.p, fs);
    d->createTargets();
    d->glyphs.prewarm(h);
    set.msaa = d->cur.msaa;
    return true;
}

void Renderer::freshText() {
    if (d->glyphs.used() < 0.5f) return;
    d->glyphs.restart();
    d->glyphs.prewarm(d->h);
}

void Renderer::resize(int w, int h) {
    if (w <= 0 || h <= 0 || (w == d->w && h == d->h)) return;
    const bool hChanged = h != d->h;
    submitView();
    d->w = w;
    d->h = h;
    d->dropTargets();
    if (d->swap) d->swap->ResizeBuffers(0, UINT(w), UINT(h), DXGI_FORMAT_UNKNOWN, d->swapFlags());
    d->createTargets();
    if (hChanged) d->glyphs.prewarm(h);
}

void Renderer::applySettings() {
    submitView();
    d->cur = set;
    d->dropTargets();
    const UINT lat = UINT(std::clamp(d->cur.maxFrameLatency, 1, 3));
    if (Ref<IDXGIDevice1> dx; SUCCEEDED(d->dev->QueryInterface(IID_PPV_ARGS(&dx))))
        dx->SetMaximumFrameLatency(lat);
    if (d->swap) {
        d->swap->ResizeBuffers(0, UINT(d->w), UINT(d->h), DXGI_FORMAT_UNKNOWN, d->swapFlags());
        d->swap->SetMaximumFrameLatency(lat);
    }
    d->createTargets();
    set.msaa = d->cur.msaa;
}

void Renderer::loadMap(const Map* m) {
    submitView();
    d->cur.textureQuality = set.textureQuality;
    d->cur.picmip = set.picmip;
    d->edgesKnown = false;
    d->buildMap(m);
}

void Renderer::reloadTextures() {
    submitView();
    d->cur.textureQuality = set.textureQuality;
    d->cur.picmip = set.picmip;
    d->flushTextures(true);
    d->pending = d->allTextures;
    d->flushTextures(true);
}

int Renderer::registerModel(const std::string& n) {
    if (!d->modelIndex.count(n)) stats.lastLoad = n;
    return d->loadModel(n);
}

int Renderer::registerMaterial(const std::string& n, Surface k) { return d->addMaterial(n, k); }

void Renderer::preload(const std::vector<std::pair<std::string, Surface>>& m) {
    submitView();
    for (auto& [n, k] : m) d->addMaterial(n, k);
    d->flushTextures(true);
}

int Renderer::registerSkin(const std::string& n) {
    auto it = d->skinIndex.find(n);
    if (it != d->skinIndex.end()) return it->second;
    std::string t = d->fs->readText(n);
    int id = -1;
    if (!t.empty()) {
        std::vector<std::pair<std::string, int>> s;
        size_t i = 0;
        while (i < t.size()) {
            size_t e = t.find('\n', i);
            if (e == t.npos) e = t.size();
            std::string l = t.substr(i, e - i);
            i = e + 1;
            std::erase_if(l, [](char c) { return u8(c) <= 32; });
            size_t c = l.find(',');
            if (c == l.npos || c + 1 >= l.size() || l.starts_with("tag_")) continue;
            s.push_back({lower(l.substr(0, c)), d->addMaterial(l.substr(c + 1), Surface::Model)});
        }
        id = int(d->skins.size());
        d->skins.push_back(std::move(s));
    }
    d->skinIndex[n] = id;
    return id;
}

const ModelInfo& Renderer::modelInfo(int m) const {
    static const ModelInfo none;
    return m >= 0 && size_t(m) < d->models.size() ? d->models[size_t(m)]->info : none;
}

bool Renderer::lerpTag(Tag& o, int m, int f0, int f1, float t, const std::string& name) const {
    o = {};
    if (m < 0 || size_t(m) >= d->models.size()) return false;
    auto& md = *d->models[size_t(m)];
    int n = int(md.tagNames.size()), nf = md.info.numFrames;
    for (int i = 0; i < n; i++)
        if (md.tagNames[size_t(i)] == name) {
            const Tag &a = md.tags[size_t(std::clamp(f0, 0, nf - 1) * n + i)],
                &b = md.tags[size_t(std::clamp(f1, 0, nf - 1) * n + i)];
            o.origin = lerp(a.origin, b.origin, t);
            o.axis.f = normalize(lerp(a.axis.f, b.axis.f, t));
            o.axis.l = normalize(lerp(a.axis.l, b.axis.l, t));
            o.axis.u = normalize(lerp(a.axis.u, b.axis.u, t));
            return true;
        }
    return false;
}

void Renderer::lightAt(Vec3 p, Vec3& amb, Vec3& dirc, Vec3& dir) const {
    amb = {0.5f, 0.5f, 0.5f};
    dirc = {0.5f, 0.5f, 0.5f};
    dir = normalize({0.4f, 0.3f, 0.86f});
    auto* m = d->map;
    if (!m || m->grid.empty()) return;
    int pos[3];
    float fr[3];
    for (int i = 0; i < 3; i++) {
        float v = (p[i] - m->gridOrigin[i]) / m->gridSize[i];
        pos[i] = int(std::floor(v));
        fr[i] = v - float(pos[i]);
        if (pos[i] < 0) {
            pos[i] = 0;
            fr[i] = 0;
        } else if (pos[i] >= m->gridBounds[i] - 1) { pos[i] = m->gridBounds[i] - 1; fr[i] = 0; }
    }
    Vec3 a, c, n;
    float total = 0;
    for (int i = 0; i < 8; i++) {
        float f = 1;
        int q[3];
        for (int k = 0; k < 3; k++) {
            bool hi = i & (1 << k);
            q[k] = std::min(pos[k] + hi, m->gridBounds[k] - 1);
            f *= hi ? fr[k] : 1 - fr[k];
        }
        const u8* g = &m->grid[(size_t(q[2] * m->gridBounds[1] + q[1]) * size_t(m->gridBounds[0]) + size_t(q[0])) * 8];
        if (!(g[0] + g[1] + g[2]) || f <= 0) continue;
        total += f;
        a += Vec3{float(g[0]), float(g[1]), float(g[2])} * f;
        c += Vec3{float(g[3]), float(g[4]), float(g[5])} * f;
        static const std::array<float, 320> sine = [] {
            std::array<float, 320> q;
            for (size_t j = 0; j < q.size(); j++) q[j] = std::sin(float(j) * 2 * kPi / 256);
            return q;
        }();
        const float sl = sine[g[6]], cl = sine[size_t(g[6]) + 64];
        n += Vec3{sine[size_t(g[7]) + 64] * sl, sine[g[7]] * sl, cl} * f;
    }
    if (total <= 0) return;
    float k = 4.0f / (255 * total);
    amb = a * k;
    dirc = c * k;
    dir = normalize(n);
}

int Renderer::presentPath() {
    Ref<IDXGISwapChainMedia> m;
    DXGI_FRAME_STATISTICS_MEDIA s{};
    if (!d->swap || FAILED(d->swap->QueryInterface(IID_PPV_ARGS(&m))) || FAILED(m->GetFrameStatisticsMedia(&s)))
        return -1;
    return s.CompositionMode == DXGI_FRAME_PRESENTATION_MODE_COMPOSED ? 0
        : s.CompositionMode == DXGI_FRAME_PRESENTATION_MODE_OVERLAY
        || s.CompositionMode == DXGI_FRAME_PRESENTATION_MODE_NONE ? 1 : -1;
}


void Renderer::frameBegins() {
    const i64 now = nowNs();
    d->frameLong = now - std::exchange(d->beganFrame, now);
    d->beganAt = now;
}

void Renderer::waitForFrame() {
    const i64 t = nowNs();
    d->held = false;
    if (set.vsync) {   // wake exactly when the display can take a frame
        if (d->waitable) WaitForSingleObjectEx(d->waitable, 100, TRUE);
    } else if (!d->swap) {   // nothing is shown: three pictures may be on their way
        while (d->sent >= 3 && d->ctx->GetData(d->fences[(d->sent - 3) & 7].p, nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_FALSE
            && nowNs() - t < 100000000) YieldProcessor();
    } else if (d->pacer.always = set.lowLatency == 1; set.lowLatency && d->pacer.on()) {
        for (;;) {   // as long as more than one picture is on its way we do not know enough; then only the time counts
            const u32 next = u32(d->sent) + 1;
            const bool ask = next - d->pacer.last > 2;
            if (ask) d->readTimes(stats);
            const double now = nsToMs(nowNs()), until = d->pacer.start(next, nsToMs(d->sentAt));
            if (until <= now || until - now > d->pacer.card * 3) break;
            d->held = true;
            sleepUntilNs(i64((ask ? std::min(until, now + 0.04) : until) * 1e6));
        }
    }
    d->beganAt = nowNs();
    stats.presentMs = nsToMs(d->beganAt - t);
}

void Renderer::beginFrame() {
    d->cur.exposure = set.exposure;
    d->cur.lightScale = set.lightScale;
    d->ents.clear();
    d->polys.clear();
    d->runs.clear();
    d->lightsBefore = std::exchange(d->numLights, 0);
    d->ui.clear();
    d->uiRuns.clear();
    d->clips.clear();
    d->rimUsed = d->sceneDrawn = d->staged = false;
    d->rims.clear();
    d->paintSamples();
    d->frameStart = nowNs();
    stats.draws = stats.triangles = 0;
}

void Renderer::addEntity(const RefEntity& e) {
    if (e.model >= 0) d->ents.push_back(e);
}

void Renderer::addLight(Vec3 p, float r, Vec3 c) {
    if (d->numLights < 16) {
        auto& l = d->fcb.lights[d->numLights++];
        l.pos = p;
        l.radius = r;
        l.color = c;
    }
}

PolyVert* Renderer::addTriangles(int mat, int n) {
    const u32 first = u32(d->polys.size());
    d->polys.resize(first + size_t(n) * 3);
    if (!d->runs.empty() && d->runs.back().material == mat && d->runs.back().time == 0
        && d->runs.back().first + d->runs.back().count == first)
        d->runs.back().count += u32(n) * 3;
    else
        d->runs.push_back({mat, first, u32(n) * 3, 0});
    return &d->polys[first];
}

void Renderer::addPoly(int mat, const PolyVert* v, int n, double time) {
    if (mat < 0 || n < 3) return;
    u32 first = u32(d->polys.size());
    for (int i = 2; i < n; i++) {
        d->polys.push_back(v[0]);
        d->polys.push_back(v[i - 1]);
        d->polys.push_back(v[i]);
    }
    if (!d->runs.empty() && d->runs.back().material == mat && d->runs.back().time == time
        && d->runs.back().first + d->runs.back().count == first)
        d->runs.back().count += u32(n - 2) * 3;
    else
        d->runs.push_back({mat, first, u32(n - 2) * 3, time});
}

void Renderer::renderScene(const Scene& s) {
    submitView();
    auto& g = *d;
    stats.gameMs = nsToMs(nowNs() - g.frameStart);
    g.flushTextures();
    if (!g.showroom.started()) g.showroom.start(g.dev.p, g.ctx.p, g.fs, g.lib);
    g.showroom.draw(s, g.back.rtv.p, g.w, g.h);
    g.sceneDrawn = g.staged = true;
}

bool Renderer::pictureReady(const std::string& map) {
    if (!d->showroom.started()) d->showroom.start(d->dev.p, d->ctx.p, d->fs, d->lib);
    return d->showroom.loaded(map);
}

bool Renderer::figureReady(const Scene& s) {
    if (!d->showroom.started()) d->showroom.start(d->dev.p, d->ctx.p, d->fs, d->lib);
    return d->showroom.prepare(s);
}

void Renderer::endScenes() { if (d->showroom.started()) d->showroom.rest(); }

int Renderer::smallPicture(const std::string& map) {
    if (!d->showroom.started()) d->showroom.start(d->dev.p, d->ctx.p, d->fs, d->lib);
    int* id = nullptr;
    const Image* im = d->showroom.small(map, id);
    if (im && *id < 0) *id = addPicture(im->w, im->h, im->rgba.data());
    return *id;
}

// Everything that does not depend on who is in the picture: where you look, and the map.
void Renderer::prepareView(const View& v, int lights) {
    auto& g = *d;
    g.flushTextures();
    g.cmds.clear();
    g.draws.clear();
    g.items.clear();
    g.standing.clear();
    g.modelObjs.clear();
    g.instIds.clear();
    g.ring.clear();
    g.choosePath(set);
    if ((g.map && !v.noWorld) || v.skyOnly) g.updateSky(set);
    g.sceneDrawn = true;
    g.passes = stats.passes;
    g.marks = 0;
    const bool world = g.map && !v.noWorld;
    // Reversed infinite depth: precise at any distance, no z-fighting, no far plane.
    Vec3 r = -v.axis.l, u = v.axis.u, f = v.axis.f;
    float sx = 1 / std::tan(deg2rad(v.fovX) / 2), sy = 1 / std::tan(deg2rad(v.fovY) / 2);
    const float zn = 3;
    Mat4 m{};
    for (int i = 0; i < 3; i++) {
        m.m[i * 4] = r[i] * sx;
        m.m[i * 4 + 1] = u[i] * sy;
        m.m[i * 4 + 2] = 0;
        m.m[i * 4 + 3] = f[i];
    }
    m.m[12] = -dot(r, v.origin) * sx;
    m.m[13] = -dot(u, v.origin) * sy;
    m.m[14] = zn;
    m.m[15] = -dot(f, v.origin);
    auto& fc = g.fcb;
    fc.viewProj = m;
    fc.eye = v.origin;
    fc.time = float(std::fmod(v.timeMs * 0.001, 4096.0));
    fc.numLights = lights;
    fc.lightScale = set.lightScale;
    fc.fullbright = set.fullbright;
    fc.vertexLight = set.vertexLight;
    fc.lightCap = set.lightCap;
    fc.lightPost = set.lightPost;
    fc.whiteWalls = set.whiteWalls ? 0.9f : 0;
    fc.bicubic = set.bicubicLightmaps;
    fc.gridWhere = float(set.look.gridWhere);
    const Look& lk = set.look;
    memcpy(fc.wall, lk.wall, 16);
    memcpy(fc.floor, lk.floor, 16);
    memcpy(fc.ceiling, lk.ceiling, 16);
    memcpy(fc.pattern, lk.grid, 16);
    auto put = [](float* o, float a, float b, float x, float y) {
        o[0] = a;
        o[1] = b;
        o[2] = x;
        o[3] = y;
    };
    put(fc.patParm, std::max(lk.gridSize, 4.0f), lk.gridWidth, float(lk.gridStyle), 0);
    put(fc.world, lk.saturation, lk.brightness, lk.corners, 0);
    memcpy(fc.fade, lk.fade, 16);
    if (!world && !v.skyOnly) fc.fade[3] = 0;   // a single model in the menu
    memcpy(fc.edge, lk.edge, 16);
    put(fc.edgeParm, std::max(lk.edgeWidth * float(g.rh) / 1440, 1.0f), float(g.rw), float(g.rh),
        1 / std::max(lk.fadeDistance, 20.0f));
    const bool lined = world && lk.edge[3] > 0;
    if (lined && !g.edgesKnown) g.buildEdges();
    put(fc.sky, lk.skyColor[0], lk.skyColor[1], lk.skyColor[2], lk.sky == SKY_COLOUR);
    put(fc.finalParm, set.exposure, set.saturation, set.contrast, 1 / std::max(set.gamma, 0.1f));
    put(fc.finalMore, std::clamp(set.shadowLift, 0.0f, 1.0f), set.lightScale * set.lightPost, set.lightCap * set.lightPost, 0);
    auto finishFlat = [&](float col[3]) {
        float cr = col[0] * fc.finalParm[0], cg = col[1] * fc.finalParm[0], cb = col[2] * fc.finalParm[0];
        if (const float mx = std::max({cr, cg, cb}); mx > 0.75f) {
            const float s = (0.75f + 0.25f * (1.0f - std::exp(-(mx - 0.75f) / 0.25f * 0.6f))) / mx;
            cr *= s; cg *= s; cb *= s;
        }
        if (fc.finalMore[0] > 0) {
            const float l = cr * 0.299f + cg * 0.587f + cb * 0.114f;
            const float s = 1.0f + fc.finalMore[0] * 1.6f * std::exp(-6.0f * l);
            cr *= s; cg *= s; cb *= s;
        }
        const float l = cr * 0.299f + cg * 0.587f + cb * 0.114f;
        auto finishCh = [&](float x) {
            x = std::clamp(l + (x - l) * fc.finalParm[1], 0.0f, 1.0f);
            x = std::clamp((x - 0.5f) * fc.finalParm[2] + 0.5f, 0.0f, 1.0f);
            if (fc.finalParm[3] != 1.0f) x = std::pow(x, fc.finalParm[3]);
            return x;
        };
        col[0] = finishCh(cr);
        col[1] = finishCh(cg);
        col[2] = finishCh(cb);
    };
    if (g.direct && lined) finishFlat(fc.edge);
    if (g.direct) finishFlat(fc.sky);
    {
        const float a = deg2rad(lk.skyTurn);
        put(fc.skyParm, std::cos(a), std::sin(a), lk.skyLight, g.scenery.sky() != nullptr);
        put(fc.right, r.x / sx, r.y / sx, r.z / sx, 0);
        put(fc.up, u.x / sy, u.y / sy, u.z / sy, 0);
        put(fc.front, f.x, f.y, f.z, 0);
        for (int i = 0; i < 3; i++)
            put(fc.mat[i], 1 / (Scenery::unitsOf(lk.material[i]) * std::max(lk.materialSize, 0.1f)), std::clamp(lk.materialRelief, 0.0f, 3.0f),
                std::min(lk.materialRelief, 1.0f), lk.material[i] > 0);
    }
    // A material on everything: what its picture's channels stand for, with the tint and the colour settings worked in.
    const Scenery::Packed* laid = lk.material[0] && lk.material[1] && lk.material[2] ? &g.scenery.packed(lk.material) : nullptr;
    if (laid) {
        const float* tint[3] = {fc.wall, fc.floor, fc.ceiling};
        for (size_t i = 0; i < 3; i++) {
            const auto& s = laid->slot[i];
            const float *t = tint[i], mean = std::max(s.mean[0] * 0.299f + s.mean[1] * 0.587f + s.mean[2] * 0.114f, 0.03f);
            for (size_t k = 0; k < 4; k++) {
                const float* c = s.k[k];
                float o[3], l = c[0] * 0.299f + c[1] * 0.587f + c[2] * 0.114f;
                for (size_t q = 0; q < 3; q++) o[q] = c[q] * 0.5f * (1 - t[3]) + t[q] * l / mean * t[3];
                l = o[0] * 0.299f + o[1] * 0.587f + o[2] * 0.114f;
                for (size_t q = 0; q < 3; q++) fc.laid[i * 4 + k][q] = (l + (o[q] - l) * fc.world[0]) * fc.world[1];
                fc.laid[i * 4 + k][3] = k < 3 ? c[3] * fc.mat[i][2] : float(s.slice);
            }
        }
        const float relief = std::clamp(lk.materialRelief, 0.0f, 3.0f);
        put(fc.laidMore, set.lightScale * set.lightPost * set.exposure, set.lightCap * set.lightPost * set.exposure, relief * 2, -relief);
        const float s = set.saturation, k = set.contrast;   // with less contrast than normal both steps are needed
        put(fc.finalK, 0.299f * (1 - s) * k, 0.587f * (1 - s) * k, 0.114f * (1 - s) * k, s * k);
        fc.finalMore[3] = 0.5f * (1 - k);
    }
    fc.bump = set.textureQuality ? set.bump : 0;
    g.mode.tinted = !set.whiteWalls && lk.wall[3] >= 1 && lk.floor[3] >= 1 && lk.ceiling[3] >= 1;
    g.mode.laid = lk.materials();
    if (g.mode.laid) g.mode.tinted = lk.material[0] && lk.material[1] && lk.material[2];   // nothing of the textures is left
    g.mode.plain = (set.whiteWalls && !g.mode.laid) || g.mode.tinted;
    g.mode.relief = fc.bump > 0;
    fc.spec = set.specular;
    if (world) {
        fc.gridOrigin = g.map->gridOrigin;
        for (int i = 0; i < 3; i++) {
            fc.gridInvSize[i] = 1 / g.map->gridSize[i];
            fc.gridInvDim[i] = 1 / float(std::max(g.map->gridBounds[i], 1));
        }
    }
    const bool plainPicture = set.shadowLift <= 0 && std::fabs(set.gamma - 1.0f) < 1e-4f;
    const bool solidFast = lights == 0 && lk.grid[3] <= 0 && lk.fade[3] <= 0 && plainPicture;

    if (world) {
        g.bakeLight(set);
        if (laid && g.direct && solidFast && set.contrast >= 1 && g.isCandyMerged(set)) g.buildStill();
        if (g.isMegaMerged(set)) g.bakeMegaAtlas(set);
        if (g.direct && solidFast && set.vertexLight && !g.mode.laid && g.isCandyMerged(set)) g.bakeCandyVb(set);
        const i64 vt0 = nowNs();
        g.updateVisibility(v, set);
        stats.visMs = nsToMs(nowNs() - vt0);
        g.refreshWorld(set, v.timeMs);
    }
    // The solid part of the map, as long as its constants never change: those are on the card already.
    size_t lead = 0;
    bool ahead = world && g.swap;
    for (auto& q : g.wd.solid) ahead &= !q.bent || g.wd.cmds[q.cmd].fixed;
    for (; ahead && lead < g.wd.draws.size(); lead++) {
        const auto& dr = g.wd.draws[lead];
        bool still = dr.it->sort <= 3 || g.mats[size_t(dr.it->material)].m.sky;
        for (u32 i = 0; i < dr.cmds; i++) still &= g.wd.cmds[dr.cmd + i].fixed != 0;
        if (!still) break;
    }
    g.waiting = {true, false, false, world, lined, solidFast, plainPicture, v.skyOnly, v.origin, r, u, f, sx, sy, laid, lead};
}

// Sends the map as soon as it is known where you look, and the card draws it while everybody and everything else is still being
// worked out. That is the earliest your hand can be on the screen. It also keeps the card busy: after each picture the driver takes
// nothing new for about 80 us, and what has not arrived before the last picture is done has to wait for that. Lights that move are
// those of the last frame, so slow computers do it in one go.
void Renderer::startView(const View& v) {
    auto& g = *d;
    if (!g.swap || !g.map || v.noWorld || v.skyOnly || g.frameLong > 5000000) return;
    submitView();
    prepareView(v, g.lightsBefore);
    submitView(true);
}

void Renderer::renderView(const View& v) {
    auto& g = *d;
    stats.gameMs = nsToMs(nowNs() - g.frameStart);
    if (!g.waiting.begun) {
        submitView();   // one before it in the same frame
        prepareView(v, g.numLights);
    } else {
        g.waiting.any = true;
        g.waiting.relit = g.numLights || g.fcb.numLights;
        g.fcb.numLights = g.numLights;
        const Look& lk = set.look;
        g.waiting.solidFast = g.numLights == 0 && lk.grid[3] <= 0 && lk.fade[3] <= 0 && g.waiting.plainPicture;
    }
    const auto& [any, begun, relit, world, lined, solidFast, plainPicture, skyOnly, eye, r, u, f, sx, sy, laid, lead] = g.waiting;
    constexpr float zn = 3;
    if (world) {
        for (int n : g.spriteGroups) {   // camera-facing quads: rebuilt here, there are only a handful
            auto& gr = g.groups[size_t(n)];
            auto& mt = g.mats[size_t(gr.material)];
            {
                for (int s : gr.surfs)
                    if (g.visMark[size_t(s)]) {
                        auto& sf = g.map->surfaces[size_t(s)];
                        for (u32 k = 0; k + 5 < sf.numIndexes; k += 6) {
                            u32 lo = ~0u;
                            for (u32 j = 0; j < 6; j++) lo = std::min(lo, g.map->indexes[sf.firstIndex + k + j]);
                            const MapVertex* p = &g.map->verts[lo];
                            Vec3 mid = (p[0].pos + p[1].pos + p[2].pos + p[3].pos) * 0.25f;
                            Vec3 L = r, U = u;
                            bool two = false;
                            for (auto& df : mt.m.deforms) two |= df.type == Deform::AutoSprite2;
                            float rad = length(p[0].pos - mid) * 0.70710678f, rx = rad, ry = rad;
                            if (two) {
                                Vec3 e1 = p[1].pos - p[0].pos, e2 = p[2].pos - p[1].pos;
                                Vec3 lg = length(e1) > length(e2) ? e1 : e2, sh = length(e1) > length(e2) ? e2 : e1;
                                U = normalize(lg);
                                L = normalize(cross(U, normalize(mid - v.origin)));
                                ry = length(lg) / 2;
                                rx = length(sh) / 2;
                            }
                            PolyVert pv[4];
                            const float X[4] = {-1, 1, 1, -1}, Y[4] = {1, 1, -1, -1};
                            for (int j = 0; j < 4; j++) {
                                pv[j].pos = mid + L * (X[j] * rx) + U * (Y[j] * ry);
                                pv[j].uv = {X[j] * 0.5f + 0.5f, 0.5f - Y[j] * 0.5f};
                                pv[j].col = {};
                            }
                            addPoly(gr.material, pv, 4);
                        }
                    }
            }
        }
    }
    g.bothOutlines = set.rim[0].on() && set.rim[1].on();
    const DXGI_FORMAT wantMaskFmt = g.bothOutlines ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8_UNORM;
    if (g.maskFmt != wantMaskFmt) {
        g.mask = {};
        g.maskMs = {};
        g.maskFmt = wantMaskFmt;
    }
    int order = 1;
    const float tx = 1 / sx, ty = 1 / sy, wide = std::sqrt(1 + tx * tx), high = std::sqrt(1 + ty * ty);
    Vec3 litAt{1e9f, 0, 0}, amb, dr, dir;
    u32 litFlags = 0;
    for (auto& e : g.ents) {
        auto& md = *g.models[size_t(e.model)];
        order++;
        if (!(e.flags & RF_VIEWMODEL)) {   // nothing to do for what is not on the screen
            const Vec3 to = e.origin + (e.axis.f * md.mid.x + e.axis.l * md.mid.y + e.axis.u * md.mid.z) * e.scale - v.origin;
            const float rad = md.reach * e.scale + 8, x = dot(to, r), y = dot(to, u), z = dot(to, f);
            if (z < -rad || std::fabs(x) > z * tx + rad * wide || std::fabs(y) > z * ty + rad * high) continue;
            if (e.rim > 0 && set.rim[size_t(e.rim - 1)].on()) {
                // the box around its two frames, corner by corner
                const auto &a = md.size[size_t(std::clamp(e.frame, 0, md.info.numFrames - 1))],
                    &b = md.size[size_t(std::clamp(e.oldframe, 0, md.info.numFrames - 1))];
                Impl::Part p{1e9f, 1e9f, -1e9f, -1e9f};
                for (int k = 0; k < 8; k++) {
                    const Vec3 at{k & 1 ? std::max(a[1].x, b[1].x) : std::min(a[0].x, b[0].x),
                        k & 2 ? std::max(a[1].y, b[1].y) : std::min(a[0].y, b[0].y),
                        k & 4 ? std::max(a[1].z, b[1].z) : std::min(a[0].z, b[0].z)};
                    const Vec3 q = e.origin + (e.axis.f * at.x + e.axis.l * at.y + e.axis.u * at.z) * e.scale - v.origin;
                    const float d = dot(q, f);
                    if (d < zn) { p = {0, 0, 1, 1}; break; }   // too close to tell
                    const float px = 0.5f + 0.5f * sx * dot(q, r) / d, py = 0.5f - 0.5f * sy * dot(q, u) / d;
                    p = {std::min(p.x0, px), std::min(p.y0, py), std::max(p.x1, px), std::max(p.y1, py)};
                }
                g.rims.push_back(p);
            }
        }
        if (md.inlineModel >= 0) {
            if (!world) continue;
            const bool still = e.origin.x == 0 && e.origin.y == 0 && e.origin.z == 0 && e.axis.f.x == 1 && e.axis.l.y == 1 && e.axis.u.z == 1
                && !e.shaderTime && (e.color.r & e.color.g & e.color.b & e.color.a) == 255;
            if (size_t(md.inlineModel) >= g.inlineGroups.size()) continue;
            for (int gi : g.inlineGroups[size_t(md.inlineModel)])
                if (auto& gr = g.groups[size_t(gi)]; gr.count) {
                    if (still) { g.standing.push_back({gr.material, gr.fog, gr.first, gr.count, order}); continue; }
                    ObjCb o;
                    g.identity(o);
                    g.place(o, e.origin, e.axis, 1);
                    g.fillFog(o, gr.fog);
                    g.items.push_back({
                        g.mats[size_t(gr.material)].m.sort, order, gr.material, nullptr, 0, gr.first, gr.count, 0,
                        g.ring.push(&o, sizeof o), K_INLINE, false, e.shaderTime, e.color, 0
                    });
                }
            continue;
        }
        const Vec3 at = e.hasLightOrigin ? e.lightOrigin : e.origin;   // the parts of a player share it
        if (at.x != litAt.x || at.y != litAt.y || at.z != litAt.z || (e.flags & (RF_FULLBRIGHT | RF_MINLIGHT)) != litFlags) {
            litAt = at;
            litFlags = e.flags & (RF_FULLBRIGHT | RF_MINLIGHT);
            lightAt(at, amb, dr, dir);
        }
        if (e.flags & RF_FULLBRIGHT) { amb = {1, 1, 1}; dr = {}; }
        if (e.flags & RF_MINLIGHT) for (int i = 0; i < 3; i++) amb[i] = std::max(amb[i], 0.45f);
        const std::vector<int>* worn = nullptr;
        if (e.material < 0 && e.skin >= 0) {
            auto& w = g.skinFor[u64(u32(e.model)) << 32 | u32(e.skin)];
            if (w.size() != md.surfs.size()) {
                w.assign(md.surfs.size(), -1);
                for (size_t si = 0; si < w.size(); si++)
                    for (auto& [nm, id] : g.skins[size_t(e.skin)]) if (nm == md.surfs[si].name) w[si] = id;
            }
            worn = &w;
        }
        for (size_t si = 0; si < md.surfs.size(); si++) {
            auto& s = md.surfs[si];
            int mat = e.material;
            if (worn) {
                mat = (*worn)[si];
                if (mat < 0) continue;
            }
            if (mat < 0) mat = s.material;
            if (mat < 0 || g.mats[size_t(mat)].m.nodraw) continue;
            int nf = md.info.numFrames, fr = std::clamp(e.frame, 0, nf - 1), of = std::clamp(e.oldframe, 0, nf - 1);
            ObjCb o;
            g.identity(o);
            g.place(o, e.origin, e.axis, e.scale);
            o.entColor[0] = e.color.r / 255.0f;
            o.entColor[1] = e.color.g / 255.0f;
            o.entColor[2] = e.color.b / 255.0f;
            o.entColor[3] = e.color.a / 255.0f;
            o.ambient = amb;
            o.directed = dr;
            o.lightDir = dir;
            o.lerp = e.backlerp;
            o.ofsNew = s.vertBase + u32(fr) * s.numVerts * 8;
            o.ofsOld = s.vertBase + u32(of) * s.numVerts * 8;
            o.ofsUv = s.uvOfs;
            o.outline = e.outline;
            o.style = u32(e.style);
            o.flash = e.flash;
            o.detail = e.detail;
            const bool rim = e.rim > 0 && set.rim[size_t(e.rim - 1)].on();
            o.halo = rim ? (g.bothOutlines ? u32(e.rim) : 1u) : 0u;
            if (e.parts && s.partOfs) {
                auto pack = [](Color k) { return u32(k.r) | u32(k.g) << 8 | u32(k.b) << 16; };
                o.ofsPart = s.partOfs;
                o.partA = pack(e.part[0]);
                o.partB = pack(e.part[1]);
            }
            const u32 objIdx = u32(g.modelObjs.size());
            g.modelObjs.push_back(o);
            g.items.push_back({
                g.mats[size_t(mat)].m.sort, order, mat, &md, int(si), s.firstIndex, s.numIndexes, 0,
                objIdx, K_MODEL, bool(e.flags & RF_VIEWMODEL), e.shaderTime, e.color,
                dot(e.origin - v.origin, f), e.style > 0, rim, e.model
            });
        }
    }
    std::sort(g.standing.begin(), g.standing.end(), [](const Impl::Standing& a, const Impl::Standing& b) { return a.first < b.first; });
    for (size_t i = 0; i < g.standing.size();) {
        Impl::Standing q = g.standing[i++];
        for (; i < g.standing.size(); i++) {
            const auto& n = g.standing[i];
            if (n.material != q.material || n.fog != q.fog || n.first != q.first + q.count) break;
            q.count += n.count;
            q.order = std::min(q.order, n.order);
        }
        ObjCb o;
        g.identity(o);
        g.fillFog(o, q.fog);
        g.items.push_back({g.mats[size_t(q.material)].m.sort, q.order, q.material, nullptr, 0, q.first, q.count, 0,
            g.ring.push(&o, sizeof o), K_INLINE, false, 0, {255, 255, 255, 255}, 0});
    }
    if (!g.runs.empty()) {
        ObjCb o;
        g.identity(o);
        u32 ob = g.ring.push(&o, sizeof o);
        for (auto& p : g.runs) {
            order++;
            const Material& pm = g.mats[size_t(p.material)].m;   // marks and shadows lie on the map, all else is in the air
            g.items.push_back({pm.polygonOffset ? float(SORT_DECAL) : std::max(pm.sort, float(SORT_ADDITIVE)), order, p.material,
                nullptr, 0, p.first, p.count, 0, ob, K_POLY, false, p.time, {}, 0});
        }
    }
    // Draw order: material class, then the player's own gun, kind. Opaque MD3 models group by mesh/material for
    // instancing; see-through models stay sorted far to near, then as added.
    g.order.clear();
    for (u32 i = 0; i < u32(g.items.size()); i++) {
        const Item& it = g.items[i];
        const auto& st = g.mats[size_t(it.material)].m.stages;
        const bool batchModel = it.kind == K_MODEL && it.sort <= 3.0f && !st.empty() && !st[0].blended;
        u64 low;
        if (batchModel) {
            low = u64(it.halo) << 48 | u64(it.modelId & 1023) << 38 | u64(it.surf & 63) << 32
                | u64(it.material & 8191) << 19 | u64(it.styled) << 18 | u64(std::min(it.order, 65535));
        } else {
            const u64 far0 = it.sort > 3.0f && it.kind == K_MODEL
                ? u64((1 << 20) - 1) - u64(std::clamp(it.dist * 64, 0.0f, 1048575.0f)) : 0;
            low = far0 << 29 | u64(std::min(it.order, 65535)) << 13 | u64(it.material & 8191);
        }
        g.order.push_back({u64(std::clamp(it.sort * 16, 0.0f, 1023.0f)) << 52 | u64(!it.viewModel) << 51
            | u64(it.kind) << 49 | low, i});
    }
    std::sort(g.order.begin(), g.order.end(), [](const Impl::Key& a, const Impl::Key& b) {
        return a.k != b.k ? a.k < b.k : a.i < b.i;
    });
    for (auto& key : g.order) {
        const Item& it = g.items[key.i];
        const size_t before = g.draws.size();
        g.addDraw(it, key.k, set, v.timeMs, g.cmds, g.draws, g.ring);
        if (g.draws.size() == before) continue;
        Impl::Draw& dr = g.draws.back();
        if (dr.kind == K_MODEL) {
            dr.instFirst = u32(g.instIds.size());
            dr.instCount = 1;
            g.instIds.push_back(it.obj);
            const auto& st = g.mats[size_t(it.material)].m.stages;
            if (before && it.sort <= 3.0f && !st.empty() && !st[0].blended) {
                Impl::Draw& p = g.draws[before - 1];
                if (p.kind == K_MODEL && p.it->model == it.model && p.first == dr.first && p.count == dr.count
                    && p.it->viewModel == it.viewModel && p.it->halo == it.halo && p.rs == dr.rs
                    && p.cmds == dr.cmds && p.instFirst + p.instCount == dr.instFirst
                    && !memcmp(&g.cmds[p.cmd], &g.cmds[dr.cmd], dr.cmds * sizeof(Impl::Cmd))) {
                    p.instCount++;
                    g.cmds.resize(dr.cmd);
                    g.draws.pop_back();
                }
            }
        }
    }
    g.gatherRims(set);
}

// Sends the view to the card, at the end of the frame or before anything changes that it points to. Until here nothing has
// touched the card: the driver is busy with the picture before for about 40 us, and what is worked out meanwhile is free.
void Renderer::submitView(bool mapOnly) {
    auto& g = *d;
    auto* c = g.ctx.p;
    const auto v = g.waiting;
    if (!v.any && !v.begun) return;
    g.waiting.any = false;
    g.waiting.begun = mapOnly;
    const auto& [any, begun, relit, world, lined, solidFast, plainPicture, skyOnly, eye, r, u, f, sx, sy, laid, lead] = v;
    const Look& lk = set.look;
    auto& q = g.queries[(g.sent + 1) & 7];
    if (!begun || relit)
        g.frameCbOfs16 = g.frameCbRing.upload(g.dev.p, c, D3D11_BIND_CONSTANT_BUFFER, &g.fcb, sizeof g.fcb, 256, 1u << 20) / 16;
    if (!begun) {
        q.open = !q.live && (g.passes || (set.lowLatency && g.pacer.on()) || (g.sent & 7) == 0);
        if (q.open) {
            c->Begin(q.dis.p);
            c->End(q.a.p);
        }
        for (int i = 0; i < 3 && !laid; i++) g.scenery.surface(lk.material[i]);   // painted on first use, before anything is bound
    }
    // The map is most of the work and needs nothing of what comes below, so the card gets it now, with as few calls as
    // possible, and draws while players and interface are on their way. After each picture it shows, the driver takes
    // nothing for about 50 us: a frame that has not begun by then waits, and the card with it.
    const float black[4] = {0, 0, 0, 1};
    ID3D11RenderTargetView* rt = g.drawTarget();
    const bool open = (world && g.hasSky) || (skyOnly && g.scenery.sky());   // then the sky goes everywhere the map does not
    if (!open && !begun) c->ClearRenderTargetView(rt, black);
    if (!begun) c->ClearDepthStencilView(g.dsv.p, D3D11_CLEAR_DEPTH, 0, 0);
    ID3D11RenderTargetView* maskRtv = nullptr;
    bool maskBound = false;
    c->OMSetRenderTargets(1, &rt, g.dsv.p);
    D3D11_VIEWPORT vp{0, 0, float(g.rw), float(g.rh), 0, 0.9f}, vpGun{0, 0, float(g.rw), float(g.rh), 0.9f, 1};
    c->RSSetViewports(1, &vp);
    bool gun = false;
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetConstantBuffers1(0, 1, &g.frameCbRing.buf.p, &g.frameCbOfs16, &g.frameCbCnt16);
    c->PSSetConstantBuffers1(0, 1, &g.frameCbRing.buf.p, &g.frameCbOfs16, &g.frameCbCnt16);
    ID3D11SamplerState* ss[3] = {g.sWrap.p, g.sClamp.p, g.sLin.p};
    c->PSSetSamplers(0, 3, ss);
    ID3D11ShaderResourceView* sr[4] = {g.white.p, g.lightSrv.p, g.gridSrv.p, g.flatNormal.p};
    c->PSSetShaderResources(0, 4, sr);
    if (!begun) {
        ID3D11ShaderResourceView* up[8] = {g.scenery.sky()};
        if (laid) up[7] = laid->tex.p;
        for (int i = 0; i < 3; i++)
            if (lk.material[i] && !laid) {
                const auto& m = g.scenery.surface(lk.material[i]);
                up[1 + i] = m.colour.p;
                up[4 + i] = m.relief.p;
            }
        c->PSSetShaderResources(8, 8, up);
    }
    int kind = -1;
    const Model* bound = nullptr;
    Impl::Cmd last{};
    last.tex = g.white.p;
    last.nrm = g.flatNormal.p;
    last.sm = g.sWrap.p;
    ID3D11VertexShader* lastVs = nullptr;
    ID3D11PixelShader* lastPs = nullptr;
    bool megaBound = false;
    const bool candyBaked = world && g.direct && solidFast && set.vertexLight && !g.mode.laid && g.isCandyMerged(set) && g.candyVbReady;
    const bool stillLit = world && laid && g.direct && solidFast && set.contrast >= 1 && g.isCandyMerged(set) && g.stillVb;
    ID3D11RasterizerState* lr = nullptr;
    u64 lo = ~0ull;
    u32 stageAt = ~0u;   // the constants that are bound
    u8 stageOf = 0;
    ID3D11Buffer* from[2] = {g.ring.buf.p, g.kept.buf.p};
    const UINT oc = (sizeof(ObjCb) + 255) / 256 * 16, sc = (sizeof(StageData) + 255) / 256 * 16;
    auto mapBuffers = [&](bool isInline) {
        UINT st = sizeof(WorldVert), of = 0;
        c->IASetInputLayout(g.ilWorld.p);
        c->IASetVertexBuffers(0, 1, &g.worldVb.p, &st, &of);
        if (isInline)
            c->IASetIndexBuffer(g.inlineIb.p, DXGI_FORMAT_R32_UINT, 0);
        else
            c->IASetIndexBuffer(g.activeWorldIb, DXGI_FORMAT_R32_UINT, g.worldIbByteOfs);
        lastVs = nullptr;
    };
    bool lines = begun ? g.midway.lines : lined && g.edges;
    bool mapDone = begun && g.midway.mapDone;
    auto drawLines = [&] {   // after the solid map and before everything else, so players cover them
        lines = false;
        if (maskBound) { maskBound = false; c->OMSetRenderTargets(1, &rt, g.dsv.p); }
        Stage over;
        over.blended = true;
        over.src = Blend::SrcAlpha;
        over.dst = Blend::InvSrcAlpha;
        c->IASetInputLayout(nullptr);
        c->IASetIndexBuffer(g.edgeIb.p, DXGI_FORMAT_R32_UINT, 0);
        c->VSSetShader(g.vsEdge.p, nullptr, 0);
        c->PSSetShader(g.psEdge[g.direct].p, nullptr, 0);
        c->VSSetShaderResources(5, 1, &g.edges.p);
        c->OMSetBlendState(g.blend(over), nullptr, ~0u);
        c->OMSetDepthStencilState(g.depth[0][0].p, 0);
        c->RSSetState(g.raster[2][0].p);
        c->RSSetViewports(1, &vp);
        gun = false;
        const float sxm = sx * 0.98f, sym = sy * 0.98f;
        const Vec3 pn[5] = {f, f + r * sxm, f - r * sxm, f + u * sym, f - u * sym};
        const float pd[5] = {-dot(pn[0], eye) + 1.0f, -dot(pn[1], eye), -dot(pn[2], eye),
            -dot(pn[3], eye), -dot(pn[4], eye)};
        auto chunkVisible = [&](const Impl::EdgeChunk& ch) {
            if (!ch.pvs.empty() && g.visCluster >= 0) {
                const size_t bi = size_t(g.visCluster >> 3);
                if (bi < ch.pvs.size() && !(ch.pvs[bi] & u8(1u << (g.visCluster & 7)))) return false;
            }
            for (int i = 0; i < 5; i++) {
                const Vec3& n = pn[i];
                const float x = n.x >= 0 ? ch.mx.x : ch.mn.x;
                const float y = n.y >= 0 ? ch.mx.y : ch.mn.y;
                const float z = n.z >= 0 ? ch.mx.z : ch.mn.z;
                if (n.x * x + n.y * y + n.z * z + pd[i] < 0) return false;
            }
            return true;
        };
        u32 runFirst = 0, runCount = 0;
        auto flushRun = [&] {
            if (!runCount) return;
            c->DrawIndexed(runCount * 6, runFirst * 6, 0);
            stats.draws++;
            runCount = 0;
        };
        for (const auto& ch : g.edgeChunks) {
            if (!chunkVisible(ch)) { flushRun(); continue; }
            if (!runCount) { runFirst = ch.first; runCount = ch.count; }
            else if (runFirst + runCount == ch.first) runCount += ch.count;
            else { flushRun(); runFirst = ch.first; runCount = ch.count; }
        }
        flushRun();
        kind = -1;
        lr = nullptr;
        lo = ~0ull;
        lastVs = nullptr;
        lastPs = nullptr;
        last = {};
        stageAt = ~0u;
    };
    UINT polyOfs = 0, instOfs = 0;   // where players and effects will be
    auto draw = [&](const Impl::Draw& dr, bool map) {
        if (!dr.count) return;
        const Impl::Cmd* layer = map ? &g.wd.cmds[dr.cmd] : &g.cmds[dr.cmd];
        const Item& it = *dr.it;
        const int k = dr.kind;
        if (!it.viewModel && (!map || it.sort > 3)) {
            if (lines) drawLines();
            if (!mapDone) {
                mapDone = true;
                g.mark(1);
            }
        }
        const bool wantMask = maskRtv && k == K_MODEL && it.halo && it.sort <= 3.0f;
        if (wantMask != maskBound) {
            maskBound = wantMask;
            if (maskBound) {
                ID3D11RenderTargetView* rts[2] = {rt, maskRtv};
                c->OMSetRenderTargets(2, rts, g.dsv.p);
            } else {
                c->OMSetRenderTargets(1, &rt, g.dsv.p);
            }
        }
        if (candyBaked && map && dr.groupIdx == -1) {
            if (!g.activeWorldIb) return;
            if (maskBound) { maskBound = false; c->OMSetRenderTargets(1, &rt, g.dsv.p); }
            if (gun) { gun = false; c->RSSetViewports(1, &vp); }
            if (dr.rs != lr) { lr = dr.rs; c->RSSetState(lr); }
            const Impl::Cmd& m = layer[0];
            if (m.bs != last.bs) { c->OMSetBlendState(m.bs, nullptr, ~0u); last.bs = m.bs; }
            if (m.ds != last.ds) { c->OMSetDepthStencilState(m.ds, 0); last.ds = m.ds; }
            UINT st = sizeof(CandyVert), of = 0;
            c->IASetInputLayout(g.ilCandy.p);
            c->IASetVertexBuffers(0, 1, &g.candyVb.p, &st, &of);
            c->IASetIndexBuffer(g.activeWorldIb, DXGI_FORMAT_R32_UINT, g.worldIbByteOfs);
            c->VSSetShader(g.vsCandyBaked.p, nullptr, 0);
            c->PSSetShader(g.psCandyTrivial.p, nullptr, 0);
            c->DrawIndexed(dr.count, dr.first, 0);
            stats.draws++;
            stats.triangles += int(dr.count / 3);
            kind = -1;
            lastVs = nullptr;
            lastPs = nullptr;
            return;
        }
        if (stillLit && map && dr.groupIdx == -1) {
            if (!g.activeWorldIb) return;
            if (maskBound) { maskBound = false; c->OMSetRenderTargets(1, &rt, g.dsv.p); }
            if (gun) { gun = false; c->RSSetViewports(1, &vp); }
            if (dr.rs != lr) { lr = dr.rs; c->RSSetState(lr); }
            const Impl::Cmd& m = layer[0];
            if (m.bs != last.bs) { c->OMSetBlendState(m.bs, nullptr, ~0u); last.bs = m.bs; }
            if (m.ds != last.ds) { c->OMSetDepthStencilState(m.ds, 0); last.ds = m.ds; }
            if (last.sm != g.sWrap.p) { last.sm = g.sWrap.p; c->PSSetSamplers(0, 1, &last.sm); }
            UINT st = sizeof(StillVert), of = 0;
            c->IASetInputLayout(g.ilStill.p);
            c->IASetVertexBuffers(0, 1, &g.stillVb.p, &st, &of);
            c->IASetIndexBuffer(g.activeWorldIb, DXGI_FORMAT_R32_UINT, g.worldIbByteOfs);
            const size_t lit = size_t(!set.vertexLight), shiny = size_t(laid->shiny);
            c->VSSetShader(g.vsLaidStill[lit * 2 + shiny].p, nullptr, 0);
            c->PSSetShader(g.psLaidStill[lit * 8 + shiny * 4 + size_t(laid->pair) * 2 + size_t(lk.materialRelief > 1)].p, nullptr, 0);
            c->PSSetShaderResources(1, 1, &g.stillLight.p);
            c->PSSetShaderResources(7, 1, &g.stillFrom.p);
            c->DrawIndexed(dr.count, dr.first, 0);
            c->PSSetShaderResources(1, 1, &g.lightSrv.p);
            stats.draws++;
            stats.triangles += int(dr.count / 3);
            kind = -1;
            lastVs = nullptr;
            lastPs = nullptr;
            return;
        }
        const int bindKind = k == K_WORLD && it.kind == K_INLINE ? int(K_INLINE) : k;
        if (bindKind != kind) {
            kind = bindKind;
            bound = nullptr;
            if (bindKind == K_WORLD) {
                mapBuffers(false);
            } else if (bindKind == K_INLINE) {
                mapBuffers(true);
            } else if (bindKind == K_MODEL) {
                UINT st = sizeof(u32), of = instOfs;
                c->IASetInputLayout(g.ilModel.p);
                c->IASetVertexBuffers(0, 1, &g.instRing.buf.p, &st, &of);
                lastVs = g.vsModel.p;
                c->VSSetShader(lastVs, nullptr, 0);
            } else {
                UINT st = sizeof(PolyVert), of = polyOfs;
                c->IASetInputLayout(g.ilPoly.p);
                c->IASetVertexBuffers(0, 1, &g.polyRing.buf.p, &st, &of);
                lastVs = g.vsPoly.p;
                c->VSSetShader(lastVs, nullptr, 0);
            }
        }
        if (k == K_MODEL && it.model != bound) {
            bound = it.model;
            c->VSSetShaderResources(4, 1, &bound->verts.p);
            c->IASetIndexBuffer(bound->ib.p, DXGI_FORMAT_R32_UINT, 0);
        }
        if (it.viewModel != gun) { gun = it.viewModel; c->RSSetViewports(1, gun ? &vpGun : &vp); }
        if (dr.rs != lr) { lr = dr.rs; c->RSSetState(lr); }
        for (u32 i = 0; i < dr.cmds; i++) {
            const Impl::Cmd& m = layer[i];
            if (k == K_WORLD) {
                ID3D11VertexShader* vs = m.solidIdx == Impl::kSolidMega ? g.vsMega[solidFast].p
                    : (m.solidIdx & 0xf8) == Impl::kSolidLaid ? g.vsLaid[!m.simpleVs].p : m.simpleVs ? g.vsWorldStatic.p : g.vsWorld.p;
                if (vs != lastVs) { lastVs = vs; c->VSSetShader(vs, nullptr, 0); }
            }
            if (m.tex != last.tex) c->PSSetShaderResources(0, 1, &m.tex);
            if (m.nrm != last.nrm) c->PSSetShaderResources(3, 1, &m.nrm);
            if (m.sm != last.sm) c->PSSetSamplers(0, 1, &m.sm);
            if (m.bs != last.bs) c->OMSetBlendState(m.bs, nullptr, ~0u);
            if (m.ds != last.ds) c->OMSetDepthStencilState(m.ds, 0);
            const bool isMega = m.solidIdx == Impl::kSolidMega;
            if (isMega != megaBound) {
                megaBound = isMega;
                ID3D11ShaderResourceView* lm = isMega ? g.megaSrv.p : g.lightSrv.p;
                c->PSSetShaderResources(1, 1, &lm);
            }
            ID3D11PixelShader* ps = isMega ? g.psMegaSolid[size_t(g.direct) * 2 + size_t(solidFast)].p
                : m.solidIdx == Impl::kSolidNone ? m.ps
                : (m.solidIdx & 0xf8) == Impl::kSolidLaid && laid ? g.psLaid[size_t(m.solidIdx >> 1 & 1) * 16 + size_t(laid->shiny) * 8
                    + size_t(laid->pair) * 4 + size_t(m.solidIdx & 1) * 2 + size_t(solidFast && !(m.solidIdx & 4))].p
                : m.solidIdx >= Impl::kSolidMaterial ? g.psMaterial[size_t(m.solidIdx - Impl::kSolidMaterial) * 2 + size_t(solidFast)].p
                : g.psSolid[size_t(m.solidIdx) * 2 + size_t(solidFast)].p;
            if (ps != lastPs) { lastPs = ps; c->PSSetShader(ps, nullptr, 0); }
            // Walls with a material need nothing but the constants of the frame.
            const bool laidAt = (m.solidIdx & 0xf8) == Impl::kSolidLaid && m.simpleVs, alone = laidAt && solidFast && !(m.solidIdx & 4);
            const u64 o = u64(map) << 32 | it.obj;
            const bool thing = k != K_MODEL && o != lo && !alone, layerNew = !laidAt && (m.stage != stageAt || m.fixed != stageOf);
            if (thing || layerNew) {
                ID3D11Buffer* b[2] = {from[map], from[m.fixed]};
                const UINT at[2] = {it.obj + (map ? 0u : g.ring.gpuBase16), m.stage + (m.fixed ? 0u : g.ring.gpuBase16)}, n[2] = {oc, sc};
                const UINT first = thing ? 0 : 1, count = UINT(thing) + UINT(layerNew);
                c->VSSetConstantBuffers1(1 + first, count, b + first, at + first, n + first);
                c->PSSetConstantBuffers1(1 + first, count, b + first, at + first, n + first);
                if (thing) lo = o;
                if (layerNew) { stageAt = m.stage; stageOf = m.fixed; }
            }
            last = m;
            if (k == K_POLY)
                c->Draw(dr.count, dr.first);
            else if (k == K_MODEL)
                c->DrawIndexedInstanced(dr.count, dr.instCount, dr.first, 0, dr.instFirst);
            else
                c->DrawIndexed(dr.count, dr.first, 0);
            stats.draws++;
            stats.triangles += int((k == K_MODEL ? dr.instCount : 1u) * (dr.count / 3));
        }
    };
    const size_t onMap = world ? g.wd.draws.size() : 0;
    size_t mapAt = begun ? g.midway.mapAt : 0;
    auto depthFirst = [&] {
        // Depth pre-pass using the 4-slot VsDepth shader (skipped in single-pass 1x BSP front-to-back Candy mode).
        if (world && !g.wd.skipPrepass && !g.wd.solid.empty() && g.activeWorldIb) {
            UINT st = sizeof(WorldVert), of = 0;
            c->IASetVertexBuffers(0, 1, &g.worldVb.p, &st, &of);
            c->IASetIndexBuffer(g.activeWorldIb, DXGI_FORMAT_R32_UINT, g.worldIbByteOfs);
            c->PSSetShader(nullptr, nullptr, 0);
            c->OMSetDepthStencilState(g.depth[0][1].p, 0);
            bool full = false;
            c->IASetInputLayout(g.ilDepth.p);
            c->VSSetShader(g.vsDepth.p, nullptr, 0);
            for (auto& q : g.wd.solid) {
                if (q.bent != full) {
                    full = q.bent;
                    if (full) {
                        c->IASetInputLayout(g.ilWorld.p);
                        c->VSSetShader(g.vsWorld.p, nullptr, 0);
                        UINT a = g.wd.draws[0].it->obj;
                        c->VSSetConstantBuffers1(1, 1, &from[1], &a, &oc);
                    } else {
                        c->IASetInputLayout(g.ilDepth.p);
                        c->VSSetShader(g.vsDepth.p, nullptr, 0);
                    }
                }
                if (q.bent) {
                    const Impl::Cmd& m = g.wd.cmds[q.cmd];
                    UINT a = m.stage + (m.fixed ? 0u : g.ring.gpuBase16);
                    c->VSSetConstantBuffers1(2, 1, &from[m.fixed], &a, &sc);
                }
                if (q.rs != lr) { lr = q.rs; c->RSSetState(lr); }
                c->DrawIndexed(q.count, q.first, 0);
                stats.draws++;
            }
        }
        g.mark(0);
    };
    auto drawSky = [&] {
        static const Stage opaque;
        c->IASetInputLayout(nullptr);
        c->VSSetShader(g.vsFull.p, nullptr, 0);
        c->PSSetShader(g.psSkyView[size_t(g.direct) * 2 + size_t(plainPicture && set.look.fade[3] <= 0)].p, nullptr, 0);
        c->OMSetBlendState(g.blend(opaque), nullptr, ~0u);
        c->OMSetDepthStencilState(g.depth[0][0].p, 0);
        c->RSSetState(g.raster[2][0].p);
        c->Draw(3, 0);
        stats.draws++;
        kind = -1;
        lr = nullptr;
        lastVs = nullptr;
        lastPs = nullptr;
        last.bs = nullptr;
        last.ds = nullptr;
    };
    if (v.lead && !begun) {
        depthFirst();
        while (mapAt < v.lead) draw(g.wd.draws[mapAt++], true);
        if (open) drawSky();
        if (!mapDone) { mapDone = true; g.mark(1); }
        g.sendOff();
        q.sent = nsToMs(nowNs());
        g.pacer.before += (q.sent - nsToMs(g.beganAt) - g.pacer.before) * 0.05;
    }

    if (mapOnly) { g.midway = {lines, mapDone, mapAt}; return; }
    g.sendRing(g.ring);
    if (!g.runs.empty())
        polyOfs = g.polyRing.upload(g.dev.p, g.ctx.p, D3D11_BIND_VERTEX_BUFFER, g.polys.data(), g.polys.size() * sizeof(PolyVert), 16, 1u << 20);
    const u32 objBase = g.uploadModelObjs();
    if (!g.instIds.empty()) {
        if (objBase) for (u32& id : g.instIds) id += objBase;
        instOfs = g.instRing.upload(g.dev.p, g.ctx.p, D3D11_BIND_VERTEX_BUFFER, g.instIds.data(), g.instIds.size() * sizeof(u32), 16, 1u << 20);
    }
    if (g.rimUsed) {
        const bool ms = g.cur.msaa > 1;
        Impl::Target& t = ms ? g.need(g.maskMs, g.maskFmt, g.rw, g.rh, g.cur.msaa)
            : g.need(g.mask, g.maskFmt, g.rw, g.rh);
        const float none[4] = {};
        c->ClearRenderTargetView(t.rtv.p, none);
        maskRtv = t.rtv.p;
    }
    if (g.objSrv) {
        c->VSSetShaderResources(6, 1, &g.objSrv.p);
        c->PSSetShaderResources(6, 1, &g.objSrv.p);
    }
    from[0] = g.ring.buf.p;   // it may have grown
    if (!v.lead && !skyOnly) depthFirst();
    if (!v.lead && open) drawSky();
    if (!v.lead && skyOnly) g.mark(0);
    for (size_t b = 0; mapAt < onMap || b < g.draws.size();) {
        const bool map = b >= g.draws.size() || (mapAt < onMap && g.wd.draws[mapAt].key <= g.draws[b].key);
        const Impl::Draw& dr = map ? g.wd.draws[mapAt++] : g.draws[b++];
        draw(dr, map);
    }
    if (lines) drawLines();
    if (!mapDone) { mapDone = true; g.mark(1); }
    if (maskBound) c->OMSetRenderTargets(1, &rt, g.dsv.p);
    g.mark(2);
}

// ---- 2D -------------------------------------------------------------------------------------------------
enum { T_SDF = -1, T_GLYPH = -2 };
enum { M_IMAGE = 0, M_SDF = 1, M_GLYPH = 2, M_BOX = 3, M_BOXH = 4, M_RING = 6 };

static void pushUi(auto& g, int tex, const UiItem& v) {
    const RECT c = g.clips.empty() ? RECT{0, 0, LONG(g.w), LONG(g.h)} : g.clips.back();
    if (c.right <= c.left || c.bottom <= c.top) return;
    const u32 f = u32(g.ui.size()), n = 1;
    g.ui.push_back(v);
    auto* r = g.uiRuns.empty() ? nullptr : &g.uiRuns.back();
    // Boxes and rings need no texture, so they join whatever batch is open.
    if (r && !memcmp(&r->clip, &c, sizeof c) && (r->tex == tex || tex == 0)) { r->count += u32(n); return; }
    if (r && !memcmp(&r->clip, &c, sizeof c) && r->tex == 0) {
        r->tex = tex;
        r->count += u32(n);
        return;
    }
    g.uiRuns.push_back({tex, f, u32(n), c});
}

static void uiShape(auto& g, int tex, float x, float y, float w, float h, float pad, float s0, float t0, float s1,
    float t1, Color c, Color c2, float mode, float hx, float hy, float rad, float bw, float soft) {
    pushUi(g, tex, {x + w / 2, y + h / 2, w / 2 + pad, h / 2 + pad, 1, 0, 2 / float(g.w), 2 / float(g.h), s0, t0, s1, t1,
        {hx, hy, rad, bw}, c, c2, soft, mode});
}

static void uiQuad(auto& g, int tex, float x, float y, float w, float h, float s0, float t0, float s1, float t1,
    Color c, float mode) {
    uiShape(g, tex, x, y, w, h, 0, s0, t0, s1, t1, c, c, mode, 0, 0, 0, 0, 0);
}

void Renderer::box(float x, float y, float w, float h, const Box& b) {
    if (w <= 0 || h <= 0) return;
    const float r = b.slash > 0 ? -std::min(b.slash, w) : std::min(b.radius, std::min(w, h) / 2);
    UiItem v{x + w / 2, y + h / 2, w / 2 + 1 + b.soft + std::fabs(b.lean) / 2, h / 2 + 1 + b.soft, 1, 0, 2 / float(d->w), 2 / float(d->h), 0, 0, 0, 0, {w / 2, h / 2, r, 0},
        b.fill, b.fill2, b.soft, b.horizontal ? float(M_BOXH) : float(M_BOX), {b.cut, float(b.corners), b.fade, b.lean}};
    if (b.fill.a || b.fill2.a) pushUi(*d, 0, v);
    if (b.borderWidth > 0 && b.border.a) {
        v.c = v.c2 = b.border;
        v.sh[3] = b.borderWidth;
        v.mode = M_BOX;
        pushUi(*d, 0, v);
    }
}

void Renderer::image(float x, float y, float w, float h, int m, Color c, float r, float u0, float v0, float u1,
    float v1) {
    if (m < 0 || d->mats[size_t(m)].stages.empty()) return;
    uiShape(*d, d->mats[size_t(m)].stages[0].tex[0], x, y, w, h, 0, u0, v0, u1, v1, c, c, M_IMAGE, r > 0 ? w / 2 : 0,
        r > 0 ? h / 2 : 0, r, 0, 0);
}

int Renderer::addPicture(int w, int h, const u8* rgba) {
    MipChain m;
    m.w = w;
    m.h = h;
    m.levels.emplace_back(rgba, rgba + size_t(w) * size_t(h) * 4);
    for (int x = w, y = h; x > 8 && y > 8;) {   // half the size each time, or it would sparkle when shown small
        const Bytes& in = m.levels.back();
        const int nx = x / 2, ny = y / 2;
        Bytes o(size_t(nx) * size_t(ny) * 4);
        for (int b = 0; b < ny; b++)
            for (int a = 0; a < nx; a++)
                for (int c = 0; c < 4; c++) {
                    const size_t p = (size_t(b * 2) * size_t(x) + size_t(a * 2)) * 4 + size_t(c), row = size_t(x) * 4;
                    o[(size_t(b) * size_t(nx) + size_t(a)) * 4 + size_t(c)] = u8((in[p] + in[p + 4] + in[p + row] + in[p + row + 4] + 2) / 4);
                }
        m.levels.push_back(std::move(o));
        x = nx;
        y = ny;
    }
    return d->pictureMaterial({d->upload(m), {}});
}

static u64 colourKey(const float c[4]) {
    u64 k = 1469598103934665603ull;
    for (int i = 0; i < 4; i++) k = (k ^ u64(u32(c[i] * 1023))) * 1099511628211ull;
    return k | 1;
}

int Renderer::skySample(int sky) {
    const Look& l = set.look;
    const float c[4] = {l.skyColor[0], l.skyColor[1], l.skyColor[2], float(l.skySeed)};
    d->sampleSeed = l.skySeed;
    return d->sample(u32(sky), 256, 144, colourKey(c), c);
}

int Renderer::surfaceSample(int k, Color t, float a) {
    const float c[4] = {t.r / 255.0f, t.g / 255.0f, t.b / 255.0f, a};
    return d->sample(1u << 16 | u32(k), 160, 160, colourKey(c), c);
}

int Renderer::playerSample(int k, Color t) {
    const float c[4] = {t.r / 255.0f, t.g / 255.0f, t.b / 255.0f, 1};
    return d->sample(2u << 16 | u32(k), 160, 160, colourKey(c), c);
}

int Renderer::fileSample(const std::string& path) {
    auto& f = d->fileSamples[path];
    if (f.material >= 0) return f.material;
    if (!f.tried) {
        for (auto& [n, o] : d->fileSamples) if (o.loading.valid()) return -1;   // one after the other, they can be huge
        f.tried = true;
        f.loading = std::async(std::launch::async, Scenery::smallPhoto, path, 256, 144);
    } else if (f.loading.valid() && f.loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const Image im = f.loading.get();
        if (im.w) return f.material = addPicture(im.w, im.h, im.rgba.data());
    }
    return -1;
}

bool Renderer::skyReady() const { return !d->scenery.busy(); }

float Renderer::baseline(Font f, float px) const { return float(d->glyphs.ascent(f, int(px + 0.5f))); }

bool Renderer::imageReady(int m) const {
    if (m < 0 || size_t(m) >= d->mats.size() || d->mats[size_t(m)].stages.empty()) return false;
    int t = d->mats[size_t(m)].stages[0].tex[0];
    if (t <= 0) return false;
    const auto* p = d->textures[size_t(t)].srv.p;
    return p != d->white.p && p != d->grey.p && p != d->nothing.p;
}

void Renderer::line(float x0, float y0, float x1, float y1, float wd, Color c) {
    float dx = x1 - x0, dy = y1 - y0, l = std::sqrt(dx * dx + dy * dy);
    if (l < 0.01f) return;
    dx /= l;
    dy /= l;
    const float hl = l / 2 + wd / 2, hw = wd / 2;
    pushUi(*d, 0, {(x0 + x1) / 2, (y0 + y1) / 2, hl + 1, hw + 1, dx, dy, 2 / float(d->w), 2 / float(d->h), 0, 0, 0, 0,
        {hl, hw, hw, 0}, c, c, 0, M_BOX});
}

void Renderer::ring(float cx, float cy, float r, float wd, float from, float to, Color c) {
    if (to <= from) return;
    float R = r + wd;
    uiShape(*d, 0, cx - R, cy - R, R * 2, R * 2, 1, 0, 0, 0, 0, c, c, M_RING, r, wd, from * 6.2831853f,
        std::min(to - from, 1.0f) * 6.2831853f, 0);
}

void Renderer::clip(float x, float y, float w, float h) {
    RECT r{LONG(std::floor(x)), LONG(std::floor(y)), LONG(std::ceil(x + w)), LONG(std::ceil(y + h))};
    RECT o = d->clips.empty() ? RECT{0, 0, LONG(d->w), LONG(d->h)} : d->clips.back();
    d->clips.push_back({std::max(r.left, o.left), std::max(r.top, o.top), std::min(r.right, o.right),
        std::min(r.bottom, o.bottom)});
}

void Renderer::unclip() {
    if (!d->clips.empty()) d->clips.pop_back();
}

void Renderer::quad(float x, float y, float w, float h, float s0, float t0, float s1, float t1, int mat, Color c) {
    if (mat < 0) return;
    auto& m = d->mats[size_t(mat)];
    if (!m.stages.empty()) uiQuad(*d, m.stages[0].tex[0], x, y, w, h, s0, t0, s1, t1, c, 0);
}

void Renderer::rect(float x, float y, float w, float h, Color c) {
    uiShape(*d, 0, x, y, w, h, 0, 0, 0, 0, 0, c, c, M_BOX, 1e6f, 1e6f, 0, 0, 0);
}

static bool isColorCode(std::string_view s, size_t i) {
    return s[i] == '^' && i + 1 < s.size() && s[i + 1] >= '0' && s[i + 1] <= '7';
}

float Renderer::textWidth(float size, std::string_view s) const {
    float w = 0;
    for (size_t i = 0; i < s.size();) {
        if (isColorCode(s, i)) { i += 2; continue; }
        const u32 cp = utf8Next(s, i);
        if (cp >= 32) w += d->fontAtlas.get(cp).advance * size;
    }
    return w;
}

float Renderer::text(float x, float y, float size, std::string_view s, Color c, int align) {
    float w = align ? textWidth(size, s) : 0.0f, sx = x - (align == 1 ? w / 2 : align == 2 ? w : 0), adv = 0;
    Color k = c;
    for (size_t i = 0; i < s.size();) {
        if (isColorCode(s, i)) {
            k = s[i + 1] == '7' ? c : colorCode(s[i + 1]);
            k.a = c.a;
            i += 2;
            continue;
        }
        // invisible separators the server puts around names
        const u32 cp = utf8Next(s, i);
        if (cp < 32) continue;
        auto& gl = d->fontAtlas.get(cp);
        if (gl.w > 0)
            uiQuad(*d, T_SDF, sx + gl.x * size, y + gl.y * size, gl.w * size, gl.h * size, gl.u0, gl.v0, gl.u1, gl.v1,
                k, 1);
        const float step = gl.advance * size;
        sx += step;
        adv += step;
    }
    return align ? w : adv;
}

static bool ourFace(Font f) { return f == Font::Display || f == Font::Title || f == Font::Number; }

float Renderer::labelWidth(Font f, float px, std::string_view s, float tr) const {
    int p = std::max(int(px + 0.5f), 6);
    float w = 0;
    u32 was = 0;
    for (size_t i = 0; i < s.size();) {
        if (isColorCode(s, i)) { i += 2; continue; }
        u32 cp = utf8Next(s, i);
        if (cp < 32) continue;
        w += d->glyphs.get(f, p, cp).advance + tr * px + (ourFace(f) ? faceKern(was, cp) * px : 0);
        was = cp;
    }
    return w > 0 ? w - tr * px : 0;
}

float Renderer::label(Font f, float px, float x, float y, std::string_view s, Color c, int align, float tr) {
    int p = std::max(int(px + 0.5f), 6);
    float w = align ? labelWidth(f, px, s, tr) : 0.0f, X = std::round(x - (align == 1 ? w / 2 : align == 2 ? w : 0)),
        Y = std::round(y), adv = 0;
    Color k = c;
    u32 was = 0;
    for (size_t i = 0; i < s.size();) {
        if (isColorCode(s, i)) {
            k = s[i + 1] == '7' ? c : colorCode(s[i + 1]);
            k.a = c.a;
            i += 2;
            continue;
        }
        u32 cp = utf8Next(s, i);
        if (cp < 32) continue;
        const auto& g = d->glyphs.get(f, p, cp);
        if (const float kern = ourFace(f) ? faceKern(was, cp) * px : 0.0f; kern != 0) { X += kern; adv += kern; }
        was = cp;
        if (g.w) {
            float gx = std::round(X + g.x), gy = Y + g.y;
            uiQuad(*d, T_GLYPH, gx, gy, float(g.w), float(g.h), float(g.u), float(g.v), float(g.u + g.w),
                float(g.v + g.h), k, M_GLYPH);
        }
        const float step = g.advance + tr * px;
        X += step;
        adv += step;
    }
    return align ? w : (adv > 0 ? adv - tr * px : 0.0f);
}

std::string Renderer::ellipsize(Font f, float px, std::string_view s, float mw) const {
    if (labelWidth(f, px, s) <= mw) return std::string(s);
    std::string r;
    float dots = labelWidth(f, px, "...");
    float w = 0;
    int p = std::max(int(px + 0.5f), 6);
    for (size_t i = 0; i < s.size();) {
        size_t a = i;
        if (isColorCode(s, i)) {
            r += s.substr(i, 2);
            i += 2;
            continue;
        }
        w += d->glyphs.get(f, p, utf8Next(s, i)).advance;
        if (w + dots > mw) break;
        r += s.substr(a, i - a);
    }
    while (!r.empty() && r.back() == ' ') r.pop_back();
    return r + "...";
}

void Renderer::endFrame() {
    auto& g = *d;
    auto* c = g.ctx.p;
    submitView();   // before new textures take the place of old ones it may use
    g.flushTextures();
    g.mark(3);
    const D3D11_VIEWPORT whole{0, 0, float(g.w), float(g.h), 0, 1};
    if (!g.sceneDrawn) {   // the interface covers everything
        const float black[4] = {0, 0, 0, 1};
        c->ClearRenderTargetView(g.back.rtv.p, black);
        c->OMSetRenderTargets(1, &g.back.rtv.p, nullptr);
        g.mark(5);
    } else if (g.staged) {
        c->OMSetRenderTargets(1, &g.back.rtv.p, nullptr);
        g.mark(5);
    } else {
        const bool ms = g.cur.msaa > 1, bloom = !g.direct && set.bloom && set.look.bloom > 0;
        const bool inlineMs = !g.direct && g.cur.msaa == 4 && set.sharpen <= 0 && g.rw == g.w && g.rh == g.h;
        Impl::Target* scene = inlineMs ? &g.msLight : &g.sceneTarget();
        if (ms && !inlineMs)
            c->ResolveSubresource(scene->tex.p, 0, g.direct ? g.msFinal.tex.p : g.msLight.tex.p, 0,
                g.direct ? Impl::kFinal : Impl::kLight);
        PostCb base{};
        base.exposure = set.exposure;
        base.gammaInv = 1 / std::max(set.gamma, 0.1f);
        base.saturation = set.saturation;
        base.bloom = bloom ? set.look.bloom : 0;
        base.tx = 1.0f / float(g.rw);
        base.ty = 1.0f / float(g.rh);
        base.contrast = set.contrast;
        base.sharpen = set.sharpen;
        base.lift = std::clamp(set.shadowLift, 0.0f, 1.0f);
        const UINT postCnt16 = (sizeof(PostCb) + 255) / 256 * 16;
        const UINT rectCnt16 = (sizeof(Impl::Part) * 32 + 255) / 256 * 16;
        bool ready = false;
        auto pass = [&](ID3D11RenderTargetView* rt, int w, int h, ID3D11PixelShader* ps, ID3D11ShaderResourceView* a,
            ID3D11ShaderResourceView* b, const PostCb& p, bool parts = false, ID3D11BlendState* mix = nullptr) {
            if (!ready) {
                ready = true;
                c->IASetInputLayout(nullptr);
                c->RSSetState(g.raster[2][0].p);
                c->OMSetDepthStencilState(g.depthOff.p, 0);
                c->PSSetSamplers(2, 1, &g.sLin.p);
            }
            ID3D11ShaderResourceView* none[2] = {};
            c->PSSetShaderResources(0, 2, none);
            c->OMSetRenderTargets(1, &rt, nullptr);
            const D3D11_VIEWPORT vp{0, 0, float(w), float(h), 0, 1};
            c->RSSetViewports(1, &vp);
            c->OMSetBlendState(mix, nullptr, ~0u);
            const UINT po = g.postCbRing.upload(g.dev.p, g.ctx.p, D3D11_BIND_CONSTANT_BUFFER, &p, sizeof p, 256, 1u << 19) / 16;
            c->PSSetConstantBuffers1(0, 1, &g.postCbRing.buf.p, &po, &postCnt16);
            ID3D11ShaderResourceView* s[2] = {a, b};
            c->PSSetShaderResources(0, 2, s);
            c->VSSetShader(parts ? g.vsRects.p : g.vsFull.p, nullptr, 0);
            c->PSSetShader(ps, nullptr, 0);
            c->Draw(parts ? UINT(g.rims.size()) * 6 : 3, 0);
        };
        if (g.rimUsed) {
            Impl::Part list[32] = {};
            std::copy(g.rims.begin(), g.rims.end(), list);
            const UINT ro = g.rectCbRing.upload(g.dev.p, g.ctx.p, D3D11_BIND_CONSTANT_BUFFER, list, sizeof list, 256, 1u << 19) / 16;
            c->VSSetConstantBuffers1(1, 1, &g.rectCbRing.buf.p, &ro, &rectCnt16);
            Impl::Target& mask = g.need(g.mask, g.maskFmt, g.rw, g.rh);
            if (ms) {
                const float none[4] = {};
                c->ClearRenderTargetView(mask.rtv.p, none);
                pass(mask.rtv.p, g.rw, g.rh, g.psMaskResolve.p, g.maskMs.srv.p, nullptr, base, true);
            }
            Stage over;
            over.blended = true;
            over.src = Blend::One;
            over.dst = Blend::InvSrcAlpha;
            PostCb q = base;
            q.inFog = set.look.fade[3] > 0;
            if (g.bothOutlines) {
                for (int i = 0; i < 2; i++) {
                    memcpy(q.rimLine[i], set.rim[i].line, 16);
                    if (q.rimLine[i][3] > 0) q.rimLine[i][3] = std::max(q.rimLine[i][3] * float(g.rh) / 1440, 1.0f);
                }
            } else {
                const auto& r = set.rim[0].on() ? set.rim[0] : set.rim[1];
                memcpy(q.rimLine[0], r.line, 16);
                q.rimLine[0][3] = std::max(q.rimLine[0][3] * float(g.rh) / 1440, 1.0f);
            }
            pass(scene->rtv.p, g.rw, g.rh, g.psOutline[size_t(g.bothOutlines) * 2 + size_t(g.direct)].p,
                mask.srv.p, nullptr, q, true, g.blend(over));
        }
        if (bloom) {
            const int bw = std::max(g.rw / 4, 1), bh = std::max(g.rh / 4, 1);
            for (auto& b : g.bloom) g.need(b, DXGI_FORMAT_R11G11B10_FLOAT, bw, bh);
            PostCb p = base;
            pass(g.bloom[0].rtv.p, bw, bh, inlineMs ? g.psBrightMs.p : g.psBright.p, scene->srv.p, nullptr, p);
            for (int i = 0; i < 2; i++) {
                p.tx = float(i + 1) / float(bw);
                p.ty = 0;
                pass(g.bloom[1].rtv.p, bw, bh, g.psBlur.p, g.bloom[0].srv.p, nullptr, p);
                p.tx = 0;
                p.ty = float(i + 1) / float(bh);
                pass(g.bloom[0].rtv.p, bw, bh, g.psBlur.p, g.bloom[1].srv.p, nullptr, p);
            }
        }
        g.mark(4);
        const bool cmaaOn = set.cmaa && g.cur.msaa == 1;
        const bool needFinishPass = g.direct && (set.sharpen > 0 || g.rw != g.w || g.rh != g.h);
        if (cmaaOn) {
            Impl::Target* cmaaIn = scene;
            if (!g.direct) {
                Impl::Target& dst = g.need(g.cmaaSrc, Impl::kFinal, g.w, g.h);
                pass(dst.rtv.p, g.w, g.h, g.psPost.p, scene->srv.p,
                    bloom ? g.bloom[0].srv.p : g.nothing.p, base);
                cmaaIn = &dst;
            } else if (needFinishPass) {
                Impl::Target& dst = g.need(g.cmaaSrc, Impl::kFinal, g.w, g.h);
                pass(dst.rtv.p, g.w, g.h, g.psFinish.p, scene->srv.p, nullptr, base);
                cmaaIn = &dst;
            }
            PostCb cp = base;
            cp.tx = 1.0f / float(g.w);
            cp.ty = 1.0f / float(g.h);
            pass(g.back.rtv.p, g.w, g.h, g.psCmaaBlend.p, cmaaIn->srv.p, nullptr, cp);
        } else if (!g.direct)
            pass(g.back.rtv.p, g.w, g.h, inlineMs ? g.psPostMs.p : g.psPost.p, scene->srv.p,
                bloom ? g.bloom[0].srv.p : g.nothing.p, base);
        else if (g.finish)
            pass(g.back.rtv.p, g.w, g.h, g.psFinish.p, scene->srv.p, nullptr, base);
        else if (ms || g.rimUsed)
            c->OMSetRenderTargets(1, &g.back.rtv.p, nullptr);
        g.mark(5);
    }
    if (!g.ui.empty()) {
        if (g.glyphs.dirty || !g.glyphTex) {
            if (!g.glyphTex) {
                D3D11_TEXTURE2D_DESC t{};
                t.Width = t.Height = GlyphCache::kSize;
                t.MipLevels = t.ArraySize = 1;
                t.Format = DXGI_FORMAT_R8_UNORM;
                t.SampleDesc.Count = 1;
                t.Usage = D3D11_USAGE_DEFAULT;
                t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                g.dev->CreateTexture2D(&t, nullptr, &g.glyphTex);
                g.dev->CreateShaderResourceView(g.glyphTex.p, nullptr, &g.glyphSrv);
                g.glyphs.y0 = 0;
                g.glyphs.y1 = GlyphCache::kSize;
            }
            D3D11_BOX bx{0, UINT(g.glyphs.y0), 0, UINT(GlyphCache::kSize), UINT(g.glyphs.y1), 1};
            g.ctx->UpdateSubresource(g.glyphTex.p, 0, &bx, &g.glyphs.px[size_t(g.glyphs.y0) * GlyphCache::kSize],
                GlyphCache::kSize, 0);
            g.glyphs.clean();
        }
        const UINT uiOfs = g.uiRing.upload(g.dev.p, g.ctx.p, D3D11_BIND_VERTEX_BUFFER, g.ui.data(),
            g.ui.size() * sizeof(UiItem), 16, 1u << 21);
        UINT st = sizeof(UiItem), of = uiOfs;
        c->IASetInputLayout(g.ilUi.p);
        c->IASetVertexBuffers(0, 1, &g.uiRing.buf.p, &st, &of);
        c->VSSetShader(g.vsUi.p, nullptr, 0);
        c->PSSetShader(g.psUi.p, nullptr, 0);
        c->OMSetDepthStencilState(g.depthOff.p, 0);
        c->RSSetViewports(1, &whole);
        c->PSSetSamplers(2, 1, &g.sLin.p);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        Stage b;
        b.blended = true;
        b.src = Blend::SrcAlpha;
        b.dst = Blend::InvSrcAlpha;
        c->OMSetBlendState(g.blend(b), nullptr, ~0u);
        c->RSSetState(g.rasterUi.p);
        for (auto& r : g.uiRuns) {
            ID3D11ShaderResourceView* s = r.tex == T_SDF ? g.font.srv.p : r.tex == T_GLYPH ? g.glyphSrv.p
                : g.textures[size_t(r.tex)].srv.p;
            c->PSSetShaderResources(0, 1, &s);
            c->RSSetScissorRects(1, &r.clip);
            c->DrawInstanced(6, r.count, 0, r.first);
            stats.draws++;
        }
    }
    auto& q = g.queries[(g.sent + 1) & 7];
    if (q.open) {
        c->End(q.b.p);
        c->End(q.dis.p);
        q.open = false;
        q.live = true;
        q.full = g.passes;
        q.waited = g.held;
        q.frame = u32(g.sent + 1);
        q.began = g.beganAt;
    }
    stats.gpuMs = g.gpuMs;
    stats.cpuMs = nsToMs(nowNs() - g.frameStart);
    if (!g.swap) c->End(g.fences[g.sent & 7].p);
    g.sent++;
    Impl::Lap::frame++;
    g.sentAt = nowNs();
    if (g.passes || g.pacer.on() || (g.sent & 7) == 5) g.readTimes(stats);   // asking makes the driver stop and look, so not more often than needed
    g.shotStep();
    if (g.swap) {
        const i64 pt0 = nowNs();
        const HRESULT p = g.swap->Present(set.vsync ? 1 : 0, !set.vsync && g.tearing ? DXGI_PRESENT_ALLOW_TEARING : 0);
        stats.flipMs = nsToMs(nowNs() - pt0);
        if (p == DXGI_ERROR_DEVICE_REMOVED || p == DXGI_ERROR_DEVICE_RESET)
            lost = true;
    } else {
        stats.flipMs = 0;
        c->Flush();
    }
}

void Renderer::captureNext(const std::string& path) { if (d->shot.path.empty()) d->shot.path = path; }
void Renderer::finishCapture() { d->shotStep(true); }

void Renderer::forgetMissing() {
    std::erase_if(d->modelIndex, [](auto& m) { return m.second < 0; });
    std::erase_if(d->skinIndex, [](auto& s) { return s.second < 0; });
}

bool Renderer::capture(const std::string& path) {
    D3D11_TEXTURE2D_DESC t;
    d->back.tex->GetDesc(&t);
    t.Usage = D3D11_USAGE_STAGING;
    t.BindFlags = 0;
    t.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    t.MiscFlags = 0;
    Ref<ID3D11Texture2D> s;
    if (FAILED(d->dev->CreateTexture2D(&t, nullptr, &s))) return false;
    d->ctx->CopyResource(s.p, d->back.tex.p);
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(d->ctx->Map(s.p, 0, D3D11_MAP_READ, 0, &m))) return false;
    Bytes px(size_t(t.Width) * t.Height * 4);
    for (UINT y = 0; y < t.Height; y++)
        memcpy(&px[size_t(y) * t.Width * 4], static_cast<u8*>(m.pData) + size_t(y) * m.RowPitch, size_t(t.Width) * 4);
    d->ctx->Unmap(s.p, 0);
    return savePng(path, int(t.Width), int(t.Height), px.data());
}
