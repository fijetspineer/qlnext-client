// The scene behind the menu: a picture of a map far behind, and somebody in front of it, lit like a portrait. It has
// programs and targets of its own, so a match pays nothing for it.
//
// The figures of 1999 have some 800 triangles. Here every one of them is bent along its normals and split until its sides
// are a few pixels long, which leaves no corners, and their small pictures are enlarged and used as relief as well.
#pragma once
#include "render/ref.h"
#include "render/gate.h"
#include "render/renderer.h"
#include <windows.h>
#include <d3d11_1.h>
#include <future>
#include <map>

class Showroom {
public:
    using View = Ref<ID3D11ShaderResourceView>;
    void start(ID3D11Device* dev, ID3D11DeviceContext1* ctx, const Vfs* fs, const MaterialLib* lib);
    void draw(const Scene& s, ID3D11RenderTargetView* to, int w, int h);
    // Everything is read and prepared by other threads. These ask for it and say whether it is there.
    bool loaded(const std::string& picture);
    bool prepare(const Scene& s);   // the figure
    // the same in small for lists; id: where the renderer keeps what it made of it
    const Image* small(const std::string& picture, int*& id);
    void drop() { size_[0] = 0; }   // the targets have another size from now on
    bool started() const { return dev_; }
    void rest() { many_ = whole_ = mirror_ = rays_ = {}; for (auto& t : chain_) t = {}; depth_ = mirrorDepth_ = {}; dsv_ = mirrorDsv_ = {}; size_[0] = 0; }   // some 150 MB at 1440 lines
private:
    struct Target { Ref<ID3D11Texture2D> tex; Ref<ID3D11RenderTargetView> rtv; View srv; int w = 0, h = 0; };
    struct Mesh {
        struct Surf {
            std::string name, material;
            u32 first = 0, verts = 0;   // of all in one frame
            std::vector<u32> idx;
        };
        int frames = 0;
        u32 verts = 0;
        std::vector<Surf> surfs;
        std::vector<Vec2> uv;
        std::vector<Vec3> pos, nrm;   // frame after frame
        std::vector<std::string> tagNames;
        std::vector<Tag> tags;
    };
    struct Vert { Vec3 pos, nrm; Vec2 uv; };
    struct Piece { u32 first, count; ID3D11ShaderResourceView* tex; int kind; bool late; float part[20]; };
    struct Paint { View srv; std::future<Image> loading; bool done = false; };
    struct Body { std::unique_ptr<Mesh> mesh; std::future<std::unique_ptr<Mesh>> loading; bool asked = false; };
    // One layer of a surface. The first solid one makes the shape, everything after it lies on that in its order.
    enum { Solid, Over, Light, Mirror };   // Over: painted on with its own transparency
    struct Coat {
        Paint* tex;
        int kind = Solid;
        bool late = false, holes = false;   // drawn after all shapes; its alpha cuts holes
        float glow = 0, lacquer = 0;   // lacquer 1: its alpha says how much of the shiny ground is painted over, 2: nothing is
        int dyed = 0;   // 1 all of it, 2 only where its alpha says so
    };
    struct Shots { Image large, small; };
    struct Plate { View srv; std::future<Shots> loading; bool asked = false; u64 used = 0; Image small; int smallId = -1; };
    static std::unique_ptr<Mesh> readMesh(const Vfs& fs, const std::string& name);
    const Mesh* mesh(const std::string& name);   // null while it is not there
    const std::map<std::string, std::string>& skin(const std::string& name);
    const std::vector<Coat>& coats(const std::string& material);
    View picture(const Image& im, bool light, bool mips = true);
    Paint* figureTexture(const std::string& name);
    bool ready(Paint& p);
    void target(Target& t, DXGI_FORMAT f, int w, int h, int samples = 1, bool mips = false);
    void buildHall(const Scene::Hall& h);
    void pass(ID3D11PixelShader* ps, ID3D11RenderTargetView* to, int w, int h, std::initializer_list<ID3D11ShaderResourceView*> in,
        const float (&k)[4], ID3D11BlendState* mix = nullptr);
    void put(ID3D11Buffer* b, const void* p, size_t n);
    void stream(Ref<ID3D11Buffer>& b, size_t& cap, UINT bind, const void* p, size_t n);
    ID3D11Device* dev_ = nullptr;
    ID3D11DeviceContext1* ctx_ = nullptr;
    const Vfs* fs_ = nullptr;
    const MaterialLib* lib_ = nullptr;
    Ref<ID3D11VertexShader> vsWhole_, vsFig_, vsAir_;
    Ref<ID3D11HullShader> hs_;
    Ref<ID3D11DomainShader> ds_;
    Ref<ID3D11PixelShader> psPlate_, psFig_, psShine_, psBolt_, psFlare_, psMerge_, psDown_, psUp_, psFilm_, psHall_, psSet_, psLine_, psHole_, psFloor_, psRays_;
    Ref<ID3D11VertexShader> vsSet_;
    GateMesh gate_;
    Scene::Hall built_;
    Ref<ID3D11Buffer> gateVerts_, gateIdx_;
    size_t gateVertCap_ = 0, gateIdxCap_ = 0;
    Target mirror_, rays_;
    Ref<ID3D11Texture2D> mirrorDepth_;
    Ref<ID3D11DepthStencilView> mirrorDsv_;
    Ref<ID3D11InputLayout> layout_;
    Ref<ID3D11Buffer> shot_, part_, verts_, idx_, air_;
    size_t vertCap_ = 0, idxCap_ = 0, airCap_ = 0;
    Ref<ID3D11SamplerState> wrap_, edge_, cmp_;
    Ref<ID3D11RasterizerState> raster_, slope_;
    Ref<ID3D11DepthStencilState> solid_, look_, off_, near_;
    Ref<ID3D11BlendState> add_, over_, holes_;
    Target many_, whole_, shade_;
    std::array<Target, 7> chain_;
    Ref<ID3D11Texture2D> depth_;
    Ref<ID3D11DepthStencilView> dsv_, shadeDsv_;
    View grain_, black_;
    int size_[2] = {};
    std::map<std::string, Body> meshes_;
    std::map<std::string, std::map<std::string, std::string>> skins_;
    std::map<std::string, std::vector<Coat>> coats_;
    std::map<std::string, Paint> textures_;
    std::map<std::string, Plate> plates_;
    u64 turn_ = 0;
};
