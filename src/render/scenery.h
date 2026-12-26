// Paints skies and materials on the graphics card, once, and keeps them as textures. A sky takes a moment, so it is made in
// small pieces over about a second; until then a small version of it is up. Nothing is ever painted during a match unless
// a setting changes.
#pragma once
#include "render/material.h"
#include "render/ref.h"
#include "render/styles.h"
#include <windows.h>
#include <d3d11.h>
#include <array>
#include <future>

struct SkyWish {
    int kind = SKY_MAP, seed = 1, size = 2048;
    float sun = 0, clouds = 0, tone[3] = {};   // sun: degrees, clouds: 0 to 1; 0 leaves both to the sky
    std::string file;   // a picture on the disk, or the start of the names of the map's six
    bool operator==(const SkyWish&) const = default;
};

class Scenery {
public:
    using View = Ref<ID3D11ShaderResourceView>;
    void start(ID3D11Device* dev, ID3D11DeviceContext* ctx, const Vfs* fs);
    bool wantSky(const SkyWish& w);   // true when it is another one
    void work();   // the next piece, before anything of the frame is drawn
    ID3D11ShaderResourceView* sky() const { return shown_.p; }
    static Image smallPhoto(const std::string& path, int w, int h);   // the middle of it, for the menu
    bool busy() const { return tile_ < tiles_ || loading_.valid(); }
    struct Laid { View colour, relief; };
    const Laid& surface(int kind);
    // Walls, floors and ceilings in one picture each. The colours of a material lie nearly on a plane, so two numbers say
    // where, and the other two channels hold the relief: one look at a texture instead of two. Where that would show
    // (cobblestones, terrazzo), a second slice holds the relief and the first one the colour as it is.
    struct Packed {
        View tex;
        bool pair = false, shiny = false;
        int kind[3] = {-1, -1, -1};
        struct Slot { float k[4][4] = {}, mean[3] = {}; int slice = 0; } slot[3];   // colour, shine = k0 + k1 x + k2 y + k3 z
    };
    const Packed& packed(const int (&kinds)[3]);
    static float unitsOf(int surface);   // how much of the map one piece of it covers
    // small pictures for the menu
    void paintSky(ID3D11RenderTargetView* to, int w, int h, const SkyWish& w1);
    void paintSurface(ID3D11RenderTargetView* to, int size, int kind, const float tint[4]);
    // one triangle over the whole target, or only over part of it
    void pass(ID3D11PixelShader* ps, std::initializer_list<ID3D11RenderTargetView*> to, int w, int h, const void* cb, size_t bytes,
        std::initializer_list<ID3D11ShaderResourceView*> from = {}, const RECT* part = nullptr);
private:
    struct Cube { Ref<ID3D11Texture2D> tex; View srv; std::array<Ref<ID3D11RenderTargetView>, 6> face; int size = 0; };
    struct Photo { Image im; std::vector<u16> half; int w = 0, h = 0; float light = 0; };   // half: measured light, 4 x 16 bit
    bool make(Cube& c, int size);
    void paintFace(Cube& c, int face, const RECT* part);
    void noiseBlock();
    bool sidesOf(const std::string& base);
    void upload(Photo& p);
    static Photo loadPhoto(const std::string& path, int most);
    ID3D11PixelShader* skyShader(int kind);
    ID3D11Device* dev_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    const Vfs* fs_ = nullptr;
    Ref<ID3D11VertexShader> vs_;
    Ref<ID3D11PixelShader> day_, night_, space_, hole_, plain_, noise_, surface_, bent_, view_, packed0_;
    Packed packed_;
    Ref<ID3D11Buffer> cb_;
    Ref<ID3D11RasterizerState> raster_;
    Ref<ID3D11SamplerState> pano_, edge_, wrap_;
    SkyWish wish_;
    bool fresh_ = false;
    Cube small_, full_;
    View shown_, photo_, sides_, block_;
    float light_ = 0;
    int sideSize_ = 0, tile_ = 0, tiles_ = 0;
    i64 last_ = 0;
    std::future<Photo> loading_;
    std::array<Laid, kSurfaceIds> laid_;
};
