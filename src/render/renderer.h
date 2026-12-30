// Direct3D 11.1 renderer. Knows nothing about the game: it draws maps, models, polys and 2D.
#pragma once
#include "map/bsp.h"
#include "render/material.h"

struct Color { u8 r = 255, g = 255, b = 255, a = 255; };

struct Tag { Vec3 origin; Axis axis; };
struct ModelInfo {
    int numFrames = 0;
    Vec3 mins, maxs;
    float radius = 0;
};

enum EntFlags : u32 { RF_VIEWMODEL = 1, RF_FULLBRIGHT = 2, RF_MINLIGHT = 4, RF_NOLERP = 8 };
struct RefEntity {
    int model = -1;
    Vec3 origin;
    Axis axis;
    float scale = 1;
    int frame = 0, oldframe = 0;
    float backlerp = 0;
    int material = -1;   // replaces every surface when set
    int skin = -1;
    Color color;
    double shaderTime = 0;
    u32 flags = 0;
    Vec3 lightOrigin;
    bool hasLightOrigin = false;
    // style: 0 textured, 1 flat, 2 bright, 3 metal, 4 matte, 5 comic, 6 rim
    float outline = 0;
    int rim = 0;   // gets the outline of 1 enemies, 2 teammates
    int style = 0;
    float detail = 0;   // how much of the texture shows through a style
    float flash = 0;
    bool parts = false;   // these in colours of their own: arms and hands of an upper body, feet of legs
    Color part[2];
};
struct PolyVert {
    Vec3 pos;
    Vec2 uv;
    Color col;
};
struct View {
    Vec3 origin;
    Axis axis;
    float fovX = 100, fovY = 70;
    double timeMs = 0;
    const u8* areamask = nullptr;
    bool noWorld = false, skyOnly = false;
};

// Typefaces used by the interface. The first two and the numbers are our own, see typeface.h, the others ship with Windows.
enum class Font : u8 { Display, Title, Body, Strong, Number, Icon, Mono, Classic, Count };
// fill fades to fill2
struct Box {
    Color fill, fill2, border;
    float radius = 0, borderWidth = 0;
    bool horizontal = false;
    float cut = 0;   // of these corners: 1 top left, 2 top right, 4 bottom right, 8 bottom left
    int corners = 4;
    float soft = 0, fade = 0;   // blurred edges; fades out over this much on the right, below 0 on the left
    float lean = 0;   // how far its top is to the right of its bottom
    float slash = 0;   // its right end is cut: the top ends this much before the bottom
};

// Everything that restyles the world without touching the game. All colours are 0-1; the fourth value is how strong it
// is.
struct Look {
    float wall[4] = {1, 1, 1, 0}, floor[4] = {1, 1, 1, 0}, ceiling[4] = {1, 1, 1, 0};
    float grid[4] = {1, 1, 1, 0}, gridSize = 64, gridWidth = 1.5f;
    int gridWhere = 0;   // 0 everywhere, 1 floors and ceilings, 2 walls
    int gridStyle = 0;   // 0 lines, 1 crosses, 2 dots, 3 squares
    float edge[4] = {0, 0, 0, 0}, edgeWidth = 1.5f;   // lines on the corners of the map
    float fade[4] = {0, 0, 0, 0}, fadeDistance = 1500;   // fog, over the map and everybody in it
    float corners = 0;   // walls differ in brightness by direction
    float saturation = 1, brightness = 1, bloom = 0.45f;
    int sky = 0, skySeed = 1;   // see kSkies
    float skyColor[3] = {}, skyTurn = 0, skyLight = 1, skySun = 0, skyClouds = 0;   // turn: degrees
    std::string skyFile;   // for SKY_PICTURE
    int material[3] = {};   // walls, floors, ceilings; see kSurfaces
    float materialSize = 1, materialRelief = 1;
    bool materials() const { return material[0] || material[1] || material[2]; }
};
struct RenderSettings {
    int msaa = 4;
    bool cmaa = false;          // 1x render + Compute CMAA2 conservative edge anti-aliasing
    bool megaAtlas = true;      // bake static lightmapped textured/bump world into a 1-draw GPU Texture2DArray
    int textureQuality = 2;   // 0 original, 1 better filtering, 2 full rework
    int picmip = 0;
    bool vertexLight = false, whiteWalls = false;
    float lightCap = 4, lightPost = 1;   // competitive look: flat textures, smooth per-vertex light
    bool vsync = false, bloom = true, bicubicLightmaps = true;
    float bump = 1.0f, specular = 1.0f;
    float exposure = 1.0f, gamma = 1.0f, saturation = 1.05f, contrast = 1.0f, sharpen = 0.0f, lightScale = 4.0f,
        fullbright = 0.0f, renderScale = 1.0f;
    int maxFrameLatency = 3;
    int skyPixels = 2048;   // a side of the cube
    std::string skyFolder;   // where your own pictures are
    int lowLatency = 2;   // 0 = max FPS (pipelined), 1 = strict 1-frame fence sync, 2 = auto (pipelined when GPU < 0.8 ms)
    struct Rim {
        float line[4] = {};   // colour, then width in pixels at 1440 lines
        bool on() const { return line[3] > 0; }
    } rim[2];
    float shadowLift = 0;
    Look look;
};
// What stands behind the menu, see showroom.h: a picture of a map, and somebody in front of it.
struct Scene {
    std::string picture, next;   // of maps, and what it is turning into
    float turn = 0, blur = 0, light = 1, colour = 1, zoom = 1.06f, panX = 0, panY = 0;
    struct Piece { std::string model, skin; int frame = 0, old = 0; float back = 0; Axis turn; };   // turned against the one before
    Piece legs, torso, head, gun;   // without legs nobody is there
    Vec3 at;
    float size = 1, round = 1;
    Vec3 dye{1, 1, 1};   // what bright skins are coloured with, as it looks on the screen
    Vec3 eye;
    Axis look;
    float fov = 30, shiftX = 0, shiftY = 0;   // of its middle, in halves of the screen
    struct Lamp { Vec3 from, colour; float soft = 0; } key, back[2];
    Vec3 gunLight;   // what comes out of the gun
    float gunReach = 60;
    Vec3 sky, ground, tone, haze;
    float toneK = 0, hazeK = 0, sunX = 0.7f, sunY = 0.4f, sunSize = 0.5f, dust = 0;
    float edges = 0.5f, grain = 0.02f, bloom = 0.10f, exposure = 1;
    float veilFrom = 0, veilTo = 0.5f, veil = 0, veilLow = 0;   // darker where the writing stands
    struct Bolt { Vec3 from, to; float wide = 1, rough = 0.2f; Vec3 colour; u32 seed = 1; };
    std::vector<Bolt> bolts;   // in the space of the gun: forward, left, up
    double ms = 0;
    // With a hall they stand in front of a gate, and the picture is what is seen through it. See gate.h.
    struct Hall {
        bool on = false;
        Vec3 at{170, -30, 34};
        float turn = -10, half = 84, floor = -24;
        float open = 1, glow = 1, mist = 1, thick = 0.0011f, rays = 0.35f, enter = 0;   // enter: 1 is when the picture fills the screen
        Vec3 line{9, 1.1f, 0.35f}, light{1, 1, 1}, air{0.010f, 0.012f, 0.017f};
    } hall;
};
struct FrameStats {
    double delayMs = 0;   // from the moment input may be read to the finished picture, measured on the card
    bool passes = false;
    float pass[4] = {};   // set passes to time the card: scene, effects, final picture, interface
    float part[7] = {};   // finer: depth, map, players and effects, silhouettes, outlines and bloom, final picture, interface
    int draws = 0, triangles = 0, batches = 0;
    double cpuMs = 0, gpuMs = 0, presentMs = 0, gameMs = 0, visMs = 0, flipMs = 0;
    std::string lastLoad;
};

class Renderer {
public:
    RenderSettings set;
    FrameStats stats;
    std::string adapterName;
    Renderer();
    ~Renderer();
    bool init(void* hwnd, int w, int h, const Vfs* fs, const MaterialLib* mats);   // hwnd null renders offscreen
    void resize(int w, int h);
    void freshText();   // before a match: makes room for new letters while it loads. In a fight that costs 10 ms
    void applySettings();   // after changing msaa / renderScale / latency
    int width() const;
    int height() const;

    void loadMap(const Map* map);
    int registerModel(const std::string& name);
    int registerSkin(const std::string& name);
    int registerMaterial(const std::string& name, Surface kind = Surface::Ui);
    void reloadTextures();   // after changing textureQuality or picmip
    void preload(const std::vector<std::pair<std::string, Surface>>& materials);
    const ModelInfo& modelInfo(int m) const;
    bool lerpTag(Tag& out, int model, int oldFrame, int frame, float frac, const std::string& tag) const;
    void lightAt(Vec3 p, Vec3& ambient, Vec3& directed, Vec3& dir) const;

    int presentPath();   // 0 through the Windows desktop (about a frame later), 1 straight to the screen, -1 unknown
    void frameBegins();   // after any waiting of your own, such as a frame cap
    // blocks until the display queue can take a new frame, so input is sampled as late as possible
    void waitForFrame();
    void beginFrame();
    void addEntity(const RefEntity& e);
    PolyVert* addTriangles(int material, int count);   // to be filled in at once: 3 corners each
    void addPoly(int material, const PolyVert* v, int count, double shaderTime = 0);   // convex fan
    void addLight(Vec3 pos, float radius, Vec3 color);
    void startView(const View& v);   // as soon as the view is known; renderView with the same one has to follow
    void renderView(const View& v);
    void renderScene(const Scene& s);   // instead of a view
    bool figureReady(const Scene& s);   // everything of it is there; loads what is not
    void endScenes();   // gives back what they need on the card, until the next one
    bool pictureReady(const std::string& map);   // of that map; loads it if there is one
    int smallPicture(const std::string& map);   // the same for lists: a material, below 0 while it is loading
    // 2D, in pixels of the output.
    void quad(float x, float y, float w, float h, float s0, float t0, float s1, float t1, int material, Color c);
    void rect(float x, float y, float w, float h, Color c);
    // supports ^1 colour codes; returns the width
    float text(float x, float y, float size, std::string_view s, Color c, int align = 0);
    float textWidth(float size, std::string_view s) const;
    // Interface drawing. Text is rasterised at its exact pixel size, so it is as crisp as the desktop's.
    void box(float x, float y, float w, float h, const Box& b);
    void image(float x, float y, float w, float h, int material, Color c, float radius = 0, float u0 = 0, float v0 = 0,
        float u1 = 1, float v1 = 1);
    void line(float x0, float y0, float x1, float y1, float width, Color c);
    void ring(float cx, float cy, float radius, float width, float from, float to, Color c);   // in turns, 0 at the top
    // y is the top of the line; returns the width
    float label(Font f, float px, float x, float y, std::string_view s, Color c, int align = 0, float tracking = 0);
    float labelWidth(Font f, float px, std::string_view s, float tracking = 0) const;
    std::string ellipsize(Font f, float px, std::string_view s, float maxWidth) const;
    float baseline(Font f, float px) const;   // from the top of a line to where its letters stand, in pixels
    void clip(float x, float y, float w, float h);
    void unclip();
    // Small pictures of what there is to choose from, painted on the card. They return a material, or -1 while loading.
    int skySample(int sky);
    int surfaceSample(int surface, Color tint, float strength);
    int playerSample(int style, Color c);
    int fileSample(const std::string& path);   // a picture on the disk
    bool skyReady() const;   // false while a sky is still being painted
    int addPicture(int w, int h, const u8* rgba);   // one that is not a file of the game; returns its material
    bool imageReady(int material) const;   // false while its texture is still loading
    void endFrame();   // resolve, 2D, present
    bool lost = false;   // the graphics driver was restarted: only a new start helps
    bool capture(const std::string& png);   // now, and waits for it
    void captureNext(const std::string& png);   // the next frame, written by another thread while the game goes on
    void finishCapture();   // waits for that one
    void forgetMissing();   // looks again for what was not there, after new files came in
private:
    struct Impl;
    void prepareView(const View& v, int lights);
    void submitView(bool mapOnly = false);
    std::unique_ptr<Impl> d;
};
Color colorCode(char c);
