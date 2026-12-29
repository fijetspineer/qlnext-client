// Images, and Quake shader scripts compiled into a compact stage list.
#pragma once
#include "core/fs.h"
#include <deque>
#include <set>
#include <unordered_map>

struct Image {
    int w = 0, h = 0;
    bool hasAlpha = false;
    Bytes rgba;
};
bool decodeImage(const Bytes& file, std::string_view name, Image& out);
// Resolves a script path to a real file, trying the extensions the game uses.
std::string resolveImage(const Vfs& fs, std::string_view name);
bool loadImage(const Vfs& fs, std::string_view name, Image& out);
bool savePng(const std::string& path, int w, int h, const u8* rgba, bool alpha = false);

enum class WaveFn : u8 { None, Sin, Square, Triangle, Sawtooth, InvSawtooth, Noise };
struct Wave {
    WaveFn fn = WaveFn::None;
    float base = 0, amp = 0, phase = 0, freq = 0;
    float eval(double t) const;
    float middle() const { return base + (fn == WaveFn::Sawtooth || fn == WaveFn::InvSawtooth ? amp / 2 : 0); }
};

enum class RgbGen : u8 { Identity, Const, Wave, Entity, OneMinusEntity, Vertex, OneMinusVertex, LightingDiffuse };
enum class AlphaGen : u8 {
    Identity, Const, Wave, Entity, OneMinusEntity, Vertex, OneMinusVertex, LightingSpecular, Portal
};
enum class TcGen : u8 { Base, Lightmap, Environment, Vector };
enum class AlphaTest : u8 { None, Gt0, Lt128, Ge128 };
enum class Blend : u8 {
    Zero, One, SrcColor, InvSrcColor, DstColor, InvDstColor, SrcAlpha, InvSrcAlpha, DstAlpha, InvDstAlpha, SrcAlphaSat
};
enum class Cull : u8 { Front, Back, None };

struct TcMod {
    enum Type : u8 { Scroll, Scale, Rotate, Stretch, Transform, Turb, EntityTranslate } type;
    float v[6] = {};
    Wave wave;
};
struct Deform {
    enum Type : u8 { Wave, Normal, Bulge, Move, AutoSprite, AutoSprite2 } type;
    ::Wave wave;
    float spread = 0;
    Vec3 move;
};

struct Stage {
    std::vector<std::string> images;
    float animFreq = 0;
    bool clamp = false, lightmap = false, white = false, lit = false, depthWrite = true, depthEqual = false,
        detail = false, blended = false;
    Blend src = Blend::One, dst = Blend::Zero;
    AlphaTest alphaTest = AlphaTest::None;
    RgbGen rgbGen = RgbGen::Identity;
    AlphaGen alphaGen = AlphaGen::Identity;
    Wave rgbWave, alphaWave;
    float color[4] = {1, 1, 1, 1};
    TcGen tcGen = TcGen::Base;
    Vec3 tcVec[2];
    std::vector<TcMod> tcMods;
};

enum Sort { SORT_PORTAL = 1, SORT_SKY = 2, SORT_OPAQUE = 3, SORT_DECAL = 4, SORT_SEETHROUGH = 5, SORT_BANNER = 6,
    SORT_UNDERWATER = 8, SORT_ADDITIVE = 9, SORT_NEAREST = 16 };

struct Material {
    std::string name;
    std::vector<Stage> stages;
    std::vector<Deform> deforms;
    Cull cull = Cull::Front;
    float sort = 0;
    bool sky = false, nodraw = false, polygonOffset = false, noMips = false, noPicmip = false, defined = false,
        portal = false, noLightmap = false;
    float cloudHeight = 512;
    std::string skyBox;
    bool fog = false;
    Vec3 fogColor;
    float fogDepth = 0;
};

enum class Surface : u8 { Lightmapped, VertexLit, Model, Ui };   // decides the implicit material when no script exists

class MaterialLib {
public:
    void loadScripts(const Vfs& fs);   // again after packs were added: only what was not known yet comes in
    Material compile(const Vfs& fs, std::string_view name, Surface kind) const;
    size_t scriptCount() const { return scripts_.size(); }

    std::vector<std::string> names() const {
        std::vector<std::string> r;
        for (auto& [k, v] : scripts_) r.push_back(k);
        return r;
    }
private:
    void parse(Lexer& lx, Material& m) const;
    bool parseStage(Lexer& lx, Stage& s) const;
    std::deque<std::string> texts_;   // the scripts point into these
    std::set<std::string> read_;
    std::unordered_map<std::string, std::string_view> scripts_;
};
