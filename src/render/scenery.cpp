#include "render/scenery.h"
#include "sky.gen.h"
#include "surfaces.gen.h"
#include <immintrin.h>
#include <filesystem>
#include <fstream>

static constexpr int kPiece = 256;   // pixels a side; small enough that no card is held up for long

struct SkyCb {
    float right[4], up[4], front[4];
    float w, h, texel, kind, seed, sun, clouds, more, tone[4];
};
struct SurfaceCb { float kind, size, units, part, tint[4], a[4], b[4], o[4]; };

void Scenery::start(ID3D11Device* dev, ID3D11DeviceContext* ctx, const Vfs* fs) {
    dev_ = dev;
    ctx_ = ctx;
    fs_ = fs;
    auto ps = [&](const ShaderCode& c, Ref<ID3D11PixelShader>& o) { dev->CreatePixelShader(c.p, c.n, nullptr, &o); };
    dev->CreateVertexShader(kVsSky[0].p, kVsSky[0].n, nullptr, &vs_);
    ps(kPsSkyDay[0], day_);
    ps(kPsSkyNight[0], night_);
    ps(kPsSkySpace[0], space_);
    ps(kPsSkyHole[0], hole_);
    ps(kPsSkyPlain[0], plain_);
    ps(kPsSkyNoise[0], noise_);
    ps(kPsSurface[0], surface_);
    ps(kPsSurfaceBent[0], bent_);
    ps(kPsSurfaceView[0], view_);
    ps(kPsSurfacePacked[0], packed0_);
    D3D11_BUFFER_DESC b{};
    b.ByteWidth = 256;
    b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    dev->CreateBuffer(&b, nullptr, &cb_);
    D3D11_RASTERIZER_DESC r{};
    r.FillMode = D3D11_FILL_SOLID;
    r.CullMode = D3D11_CULL_NONE;
    r.ScissorEnable = TRUE;
    dev->CreateRasterizerState(&r, &raster_);
    auto samp = [&](D3D11_TEXTURE_ADDRESS_MODE u, D3D11_TEXTURE_ADDRESS_MODE v, Ref<ID3D11SamplerState>& o) {
        D3D11_SAMPLER_DESC s{};
        s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        s.AddressU = u;
        s.AddressV = s.AddressW = v;
        s.MaxLOD = D3D11_FLOAT32_MAX;
        dev->CreateSamplerState(&s, &o);
    };
    samp(D3D11_TEXTURE_ADDRESS_WRAP, D3D11_TEXTURE_ADDRESS_CLAMP, pano_);
    samp(D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_CLAMP, edge_);
    samp(D3D11_TEXTURE_ADDRESS_WRAP, D3D11_TEXTURE_ADDRESS_WRAP, wrap_);
}

void Scenery::pass(ID3D11PixelShader* ps, std::initializer_list<ID3D11RenderTargetView*> to, int w, int h, const void* cb, size_t bytes,
    std::initializer_list<ID3D11ShaderResourceView*> from, const RECT* part) {
    u8 all[256] = {};
    memcpy(all, cb, std::min(bytes, sizeof all));
    ctx_->UpdateSubresource(cb_.p, 0, nullptr, all, 0, 0);
    ID3D11ShaderResourceView *in[4] = {}, *none[4] = {};
    std::copy(from.begin(), from.end(), in);
    ctx_->PSSetShaderResources(0, 4, none);
    ctx_->OMSetRenderTargets(UINT(to.size()), to.begin(), nullptr);
    ctx_->OMSetBlendState(nullptr, nullptr, ~0u);
    ctx_->OMSetDepthStencilState(nullptr, 0);
    const D3D11_VIEWPORT vp{0, 0, float(w), float(h), 0, 1};
    const RECT all0{0, 0, w, h};
    ctx_->RSSetViewports(1, &vp);
    ctx_->RSSetScissorRects(1, part ? part : &all0);
    ctx_->RSSetState(raster_.p);
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(vs_.p, nullptr, 0);
    ctx_->PSSetShader(ps, nullptr, 0);
    ctx_->PSSetConstantBuffers(0, 1, &cb_.p);
    ctx_->PSSetConstantBuffers(3, 1, &cb_.p);
    ID3D11SamplerState* s[3] = {pano_.p, edge_.p, wrap_.p};
    ctx_->PSSetSamplers(0, 3, s);
    ctx_->PSSetShaderResources(0, 4, in);
    ctx_->Draw(3, 0);
    ctx_->PSSetShaderResources(0, 4, none);
    ctx_->OMSetRenderTargets(0, nullptr, nullptr);
}

// ---- skies ------------------------------------------------------------------------------------------------------------
ID3D11PixelShader* Scenery::skyShader(int k) {
    return k <= SKY_DUSK ? day_.p : k == 7 || k == 8 || k == 12 ? night_.p : k == 9 || k == 10 ? space_.p : k == 11 ? hole_.p : plain_.p;
}

void Scenery::noiseBlock() {
    if (block_) return;
    D3D11_TEXTURE3D_DESC t{128, 128, 128, 1, DXGI_FORMAT_R16G16B16A16_UNORM, D3D11_USAGE_DEFAULT,
        D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0};
    Ref<ID3D11Texture3D> x;
    if (FAILED(dev_->CreateTexture3D(&t, nullptr, &x))) return;
    for (UINT z = 0; z < 128; z++) {
        D3D11_RENDER_TARGET_VIEW_DESC d{};
        d.Format = t.Format;
        d.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE3D;
        d.Texture3D.FirstWSlice = z;
        d.Texture3D.WSize = 1;
        Ref<ID3D11RenderTargetView> v;
        dev_->CreateRenderTargetView(x.p, &d, &v);
        SkyCb c{};
        c.more = float(z);
        pass(noise_.p, {v.p}, 128, 128, &c, sizeof c);
    }
    dev_->CreateShaderResourceView(x.p, nullptr, &block_);
}

bool Scenery::make(Cube& c, int size) {
    if (c.size == size) return true;
    c = {};
    D3D11_TEXTURE2D_DESC t{};
    t.Width = t.Height = UINT(size);
    t.ArraySize = 6;
    t.Format = DXGI_FORMAT_R10G10B10A2_UNORM;   // fine enough steps for a soft sky
    t.SampleDesc.Count = 1;
    t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    t.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE | D3D11_RESOURCE_MISC_GENERATE_MIPS;
    if (FAILED(dev_->CreateTexture2D(&t, nullptr, &c.tex)) || FAILED(dev_->CreateShaderResourceView(c.tex.p, nullptr, &c.srv))) return false;
    for (UINT i = 0; i < 6; i++) {
        D3D11_RENDER_TARGET_VIEW_DESC d{};
        d.Format = t.Format;
        d.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
        d.Texture2DArray.FirstArraySlice = i;
        d.Texture2DArray.ArraySize = 1;
        if (FAILED(dev_->CreateRenderTargetView(c.tex.p, &d, &c.face[i]))) return false;
    }
    c.size = size;
    return true;
}

static void fill(SkyCb& c, const SkyWish& w, float light) {
    c.kind = float(w.kind);
    c.seed = float(w.seed);
    c.sun = w.sun;
    c.clouds = w.clouds;
    c.more = light;
    for (int i = 0; i < 3; i++) c.tone[i] = w.tone[i];
}

void Scenery::paintFace(Cube& c, int f, const RECT* part) {
    static const float dir[6][3][3] = {   // right, up and forward of every side of a cube, as Direct3D defines them
        {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}}, {{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}}, {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},
        {{1, 0, 0}, {0, 0, 1}, {0, -1, 0}}, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}}};
    SkyCb k{};
    for (int i = 0; i < 3; i++) {
        k.right[i] = dir[f][0][i];
        k.up[i] = dir[f][1][i];
        k.front[i] = dir[f][2][i];
    }
    k.w = k.h = float(c.size);
    k.texel = 2 / float(c.size);
    fill(k, wish_, light_);
    pass(skyShader(wish_.kind), {c.face[size_t(f)].p}, c.size, c.size, &k, sizeof k, {photo_.p, sides_.p, block_.p}, part);
}

bool Scenery::wantSky(const SkyWish& w) {
    if (w == wish_) return false;
    const bool sameFile = w.file == wish_.file && w.kind == wish_.kind;
    wish_ = w;
    fresh_ = false;
    tile_ = tiles_ = 0;
    if (!sameFile) { photo_ = {}; sides_ = {}; light_ = 0; }
    if (w.kind == SKY_MAP || w.kind == SKY_COLOUR) {
        shown_ = {};
        small_ = full_ = {};
        return true;
    }
    if (w.kind == SKY_PICTURE && !photo_) {
        shown_ = {};
        if (!w.file.empty()) loading_ = std::async(std::launch::async, loadPhoto, w.file, w.size >= 4096 ? 16384 : 8192);
        return true;
    }
    if (w.kind == SKY_SIDES && !sides_ && !sidesOf(w.file)) { shown_ = {}; return true; }
    fresh_ = true;
    return true;
}

void Scenery::work() {
    const i64 now = nowNs();
    const double ms = std::clamp(nsToMs(now - last_), 0.1, 50.0);
    last_ = now;
    if (loading_.valid() && loading_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        Photo p = loading_.get();
        if (wish_.kind == SKY_PICTURE && p.w) {
            upload(p);
            fresh_ = bool(photo_);
        }
    }
    if (fresh_) {
        fresh_ = false;
        noiseBlock();
        const bool sides = wish_.kind == SKY_SIDES;
        if (!sides && make(small_, 512)) {
            for (int f = 0; f < 6; f++) { paintFace(small_, f, nullptr); ctx_->Flush(); }
            ctx_->GenerateMips(small_.srv.p);
            shown_ = small_.srv;
        }
        int n = sides ? std::clamp(sideSize_ * 2, 512, 2048) : std::clamp(wish_.size, 512, 4096);
        full_ = {};
        while (n > 512 && !make(full_, n)) n /= 2;   // not enough memory on the card
        if (!full_.size && !make(full_, n)) return;
        tiles_ = 6 * (n / kPiece) * (n / kPiece);
        tile_ = 0;
        if (sides) {   // only pictures to enlarge, that is done at once
            for (int f = 0; f < 6; f++) paintFace(full_, f, nullptr);
            tile_ = tiles_;
        }
    } else if (tile_ < tiles_) {
        const int side = full_.size / kPiece;
        for (int n = std::clamp(int(ms / 900 * tiles_) + 1, 1, 12); n > 0 && tile_ < tiles_; n--, tile_++) {
            const LONG x = tile_ % side * kPiece, y = tile_ / side % side * kPiece;
            const RECT r{x, y, x + kPiece, y + kPiece};
            paintFace(full_, tile_ / (side * side), &r);
        }
    } else
        return;
    if (tiles_ && tile_ >= tiles_) {
        ctx_->GenerateMips(full_.srv.p);
        shown_ = full_.srv;
        small_ = {};
        tile_ = tiles_ = 0;
    }
}

void Scenery::paintSky(ID3D11RenderTargetView* to, int w, int h, const SkyWish& s) {
    noiseBlock();
    const float wide = std::tan(deg2rad(100.0f) / 2), high = wide * float(h) / float(w), pitch = deg2rad(15.0f);
    SkyCb k{};
    k.right[1] = -wide;
    k.up[0] = -std::sin(pitch) * high;
    k.up[2] = std::cos(pitch) * high;
    k.front[0] = std::cos(pitch);
    k.front[2] = std::sin(pitch);
    k.w = float(w);
    k.h = float(h);
    k.texel = 2 * wide / float(w);
    fill(k, s, 0);
    pass(skyShader(s.kind), {to}, w, h, &k, sizeof k, {nullptr, nullptr, block_.p});
}

// ---- pictures for the sky ----------------------------------------------------------------------------------------------
static Image fitted(const Image& a, int n) {   // to n x n
    if (a.w == n && a.h == n) return a;
    Image o;
    o.w = o.h = n;
    o.rgba.resize(size_t(n) * size_t(n) * 4);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            const float u = std::clamp((float(x) + 0.5f) * float(a.w) / float(n) - 0.5f, 0.0f, float(a.w - 1)),
                v = std::clamp((float(y) + 0.5f) * float(a.h) / float(n) - 0.5f, 0.0f, float(a.h - 1));
            const int x0 = int(u), y0 = int(v), x1 = std::min(x0 + 1, a.w - 1), y1 = std::min(y0 + 1, a.h - 1);
            const float fx = u - float(x0), fy = v - float(y0);
            auto at = [&](int px, int py, int c) { return float(a.rgba[(size_t(py) * size_t(a.w) + size_t(px)) * 4 + size_t(c)]); };
            for (int c = 0; c < 4; c++)
                o.rgba[(size_t(y) * size_t(n) + size_t(x)) * 4 + size_t(c)] = u8((at(x0, y0, c) * (1 - fx) + at(x1, y0, c) * fx) * (1 - fy)
                    + (at(x0, y1, c) * (1 - fx) + at(x1, y1, c) * fx) * fy + 0.5f);
        }
    return o;
}

bool Scenery::sidesOf(const std::string& base) {
    static const char* end[6] = {"_rt", "_lf", "_bk", "_ft", "_up", "_dn"};
    std::array<Image, 6> im;
    jobs().parallelFor(6, [&](int i) { if (!loadImage(*fs_, base + end[i], im[size_t(i)])) im[size_t(i)] = {}; });
    int n = 0;
    for (auto& i : im) n = std::max({n, i.w, i.h});
    if (!n || n > 4096) return false;
    std::vector<D3D11_SUBRESOURCE_DATA> d;
    for (auto& i : im) {
        if (!i.w) { i.w = i.h = 1; i.rgba.assign(4, 0); }   // some maps leave out the bottom
        i = fitted(i, n);
        d.push_back({i.rgba.data(), UINT(n) * 4, 0});
    }
    D3D11_TEXTURE2D_DESC t{};
    t.Width = t.Height = UINT(n);
    t.MipLevels = 1;
    t.ArraySize = 6;
    t.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    t.SampleDesc.Count = 1;
    t.Usage = D3D11_USAGE_IMMUTABLE;
    t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    Ref<ID3D11Texture2D> x;
    if (FAILED(dev_->CreateTexture2D(&t, d.data(), &x))) return false;
    dev_->CreateShaderResourceView(x.p, nullptr, &sides_);
    sideSize_ = n;
    return bool(sides_);
}

// Radiance pictures (.hdr): light as it was measured, four bytes a pixel, packed line by line.
static bool readHdr(const Bytes& f, int& w, int& h, std::vector<float>& o) {
    size_t p = 0;
    auto line = [&] {
        std::string s;
        while (p < f.size() && f[p] != 10) s += char(f[p++]);
        p++;
        return s;
    };
    if (!line().starts_with("#?")) return false;
    while (p < f.size() && !line().empty()) {}
    if (sscanf(line().c_str(), "-Y %d +X %d", &h, &w) != 2 || w < 8 || h < 4 || w > 16384 || h > 8192) return false;
    o.resize(size_t(w) * size_t(h) * 3);
    std::vector<u8> l(size_t(w) * 4);
    for (int y = 0; y < h; y++) {
        if (p + 4 > f.size()) return false;
        if (w < 32768 && f[p] == 2 && f[p + 1] == 2 && (f[p + 2] << 8 | f[p + 3]) == w) {
            p += 4;
            for (int c = 0; c < 4; c++)
                for (int x = 0; x < w;) {
                    if (p >= f.size()) return false;
                    int n = f[p++];
                    const bool same = n > 128;
                    if (same) n -= 128;
                    if (!n || x + n > w || p + (same ? 1 : size_t(n)) > f.size()) return false;
                    for (int i = 0; i < n; i++) l[size_t(x++) * 4 + size_t(c)] = same ? f[p] : f[p + size_t(i)];
                    p += same ? 1 : size_t(n);
                }
        } else {
            if (p + l.size() > f.size()) return false;
            memcpy(l.data(), &f[p], l.size());
            p += l.size();
        }
        for (int x = 0; x < w; x++) {
            const u8* q = &l[size_t(x) * 4];
            const float k = q[3] ? std::ldexp(1.0f, int(q[3]) - 136) : 0;
            for (int c = 0; c < 3; c++) o[(size_t(y) * size_t(w) + size_t(x)) * 3 + size_t(c)] = float(q[c]) * k;
        }
    }
    return true;
}

Scenery::Photo Scenery::loadPhoto(const std::string& path, int most) {
    Photo r;
    std::ifstream in(std::filesystem::path(reinterpret_cast<const char8_t*>(path.c_str())), std::ios::binary);
    const Bytes f((std::istreambuf_iterator<char>(in)), {});
    std::vector<float> l;
    int w = 0, h = 0;
    if (readHdr(f, w, h, l)) {
        double sum = 0;
        for (size_t i = 0; i < l.size(); i += 3) sum += std::log(1e-4 + double(l[i] * 0.3f + l[i + 1] * 0.59f + l[i + 2] * 0.11f));
        r.light = float(std::clamp(0.2 / std::exp(sum / double(l.size() / 3)), 1e-3, 1e3));   // as bright as the other skies
        r.half.resize(size_t(w) * size_t(h) * 4);
        for (size_t i = 0, n = size_t(w) * size_t(h); i < n; i++) {
            const __m128i v = _mm_cvtps_ph(_mm_min_ps(_mm_setr_ps(l[i * 3], l[i * 3 + 1], l[i * 3 + 2], 1), _mm_set1_ps(60000)), 0);
            _mm_storel_epi64(reinterpret_cast<__m128i*>(&r.half[i * 4]), v);
        }
        r.w = w;
        r.h = h;
        return r;
    }
    if (f.size() < 16 || !decodeImage(f, path, r.im) || r.im.w < 2 || r.im.h < 2) return {};
    while (r.im.w > most) {   // half the size
        Image o;
        o.w = r.im.w / 2;
        o.h = r.im.h / 2;
        o.rgba.resize(size_t(o.w) * size_t(o.h) * 4);
        const size_t row = size_t(r.im.w) * 4;
        for (int y = 0; y < o.h; y++)
            for (int x = 0; x < o.w; x++)
                for (size_t c = 0; c < 4; c++) {
                    const size_t p = size_t(y * 2) * row + size_t(x * 2) * 4 + c;
                    o.rgba[(size_t(y) * size_t(o.w) + size_t(x)) * 4 + c] = u8((r.im.rgba[p] + r.im.rgba[p + 4] + r.im.rgba[p + row] + r.im.rgba[p + row + 4] + 2) / 4);
                }
        r.im = std::move(o);
    }
    r.w = r.im.w;
    r.h = r.im.h;
    return r;
}

Image Scenery::smallPhoto(const std::string& path, int w, int h) {
    const Photo p = loadPhoto(path, 4096);
    if (!p.w) return {};
    Image o;
    o.w = w;
    o.h = h;
    o.rgba.resize(size_t(w) * size_t(h) * 4);
    const float part = float(p.w) * 0.42f / float(w);   // a third of the way round
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float c[3] = {};
            for (int s = 0; s < 9; s++) {
                const size_t px = size_t(std::clamp(int(float(p.w) * 0.29f + (float(x) + float(s % 3) / 3) * part), 0, p.w - 1)),
                    py = size_t(std::clamp(int(float(p.h) * 0.52f + (float(y - h) + float(s / 3) / 3) * part + float(h) * part * 0.22f), 0, p.h - 1));
                const size_t at = (py * size_t(p.w) + px) * 4;
                for (size_t i = 0; i < 3; i++) {
                    if (p.half.empty()) { c[i] += float(p.im.rgba[at + i]) / 9; continue; }
                    const float v = _mm_cvtss_f32(_mm_cvtph_ps(_mm_cvtsi32_si128(p.half[at + i]))) * p.light;
                    c[i] += 255 * std::pow(std::min(v / (v + 0.5f) * 1.2f, 1.0f), 1 / 2.2f) / 9;
                }
            }
            u8* q = &o.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
            for (int i = 0; i < 3; i++) q[i] = u8(std::min(c[i], 255.0f));
            q[3] = 255;
        }
    return o;
}

void Scenery::upload(Photo& p) {
    D3D11_TEXTURE2D_DESC t{};
    t.Width = UINT(p.w);
    t.Height = UINT(p.h);
    t.ArraySize = 1;
    t.Format = p.half.empty() ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_R16G16B16A16_FLOAT;
    t.SampleDesc.Count = 1;
    t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    t.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    Ref<ID3D11Texture2D> x;
    photo_ = {};
    if (FAILED(dev_->CreateTexture2D(&t, nullptr, &x))) return;
    if (p.half.empty())
        ctx_->UpdateSubresource(x.p, 0, nullptr, p.im.rgba.data(), UINT(p.w) * 4, 0);
    else
        ctx_->UpdateSubresource(x.p, 0, nullptr, p.half.data(), UINT(p.w) * 8, 0);
    dev_->CreateShaderResourceView(x.p, nullptr, &photo_);
    if (photo_) ctx_->GenerateMips(photo_.p);
    light_ = p.light;
}

// ---- materials ---------------------------------------------------------------------------------------------------------
float Scenery::unitsOf(int k) {
    static const float u[kSurfaceIds] = {256, 256, 256, 128, 256, 192, 128, 128, 384, 192, 192, 256, 256, 32, 128, 256, 256, 256, 64, 64, 256, 64, 256};
    return u[size_t(std::clamp(k, 0, kSurfaceIds - 1))];
}

static bool target(ID3D11Device* dev, int n, DXGI_FORMAT f, bool mips, Ref<ID3D11RenderTargetView>& v, Ref<ID3D11ShaderResourceView>& s) {
    D3D11_TEXTURE2D_DESC t{};
    t.Width = t.Height = UINT(n);
    t.MipLevels = mips ? 0 : 1;
    t.ArraySize = 1;
    t.Format = f;
    t.SampleDesc.Count = 1;
    t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    t.MiscFlags = mips ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0;
    Ref<ID3D11Texture2D> x;
    D3D11_RENDER_TARGET_VIEW_DESC d{};
    d.Format = f;
    d.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    return SUCCEEDED(dev->CreateTexture2D(&t, nullptr, &x)) && SUCCEEDED(dev->CreateRenderTargetView(x.p, &d, &v))
        && SUCCEEDED(dev->CreateShaderResourceView(x.p, nullptr, &s));
}

static int sizeOf(int k) { return k == 13 || k == 19 || k == 21 || k == 18 ? 1024 : 2048; }   // small patterns repeat more often

const Scenery::Laid& Scenery::surface(int k) {
    Laid& l = laid_[size_t(std::clamp(k, 0, kSurfaceIds - 1))];
    if (l.colour || k <= 0) return l;
    const int n = sizeOf(k);
    Ref<ID3D11RenderTargetView> c, h, r;
    View high;
    if (!target(dev_, n, DXGI_FORMAT_R8G8B8A8_UNORM, true, c, l.colour) || !target(dev_, n, DXGI_FORMAT_R32_FLOAT, false, h, high)
        || !target(dev_, n, DXGI_FORMAT_R8G8B8A8_UNORM, true, r, l.relief)) { l = {}; return l; }
    const SurfaceCb cb{float(k), float(n), unitsOf(k), 1, {}, {}, {}, {}};
    pass(surface_.p, {c.p, h.p}, n, n, &cb, sizeof cb);
    pass(bent_.p, {r.p}, n, n, &cb, sizeof cb, {nullptr, high.p});
    ctx_->GenerateMips(l.colour.p);
    ctx_->GenerateMips(l.relief.p);
    return l;
}

namespace {
    struct Fit { float a[4], b[4], o[2], k[4][4], mean[3], shine; bool good; };

    // The two directions in which colour and shine (px: rgba, 8 bit) differ most, and how far that is from the truth.
    Fit fitPlane(const std::vector<u8>& px) {
        Fit f{};
        const size_t n = px.size() / 4;
        double m[4] = {}, c[4][4] = {}, v[4][4] = {{1}, {0, 1}, {0, 0, 1}, {0, 0, 0, 1}};
        u8 top = 0;
        for (size_t i = 0; i < n; i++) {
            for (size_t k = 0; k < 4; k++) m[k] += px[i * 4 + k] / 255.0 / double(n);
            top = std::max(top, px[i * 4 + 3]);
        }
        f.shine = float(top) / 255;
        const double w[4] = {1, 1, 1, f.shine > 0.145f ? 0.35 : 0};   // less shine than that is not to be seen
        auto at = [&](size_t i, size_t k) { return (px[i * 4 + k] / 255.0 - m[k]) * w[k]; };
        for (size_t i = 0; i < n; i++)
            for (size_t p = 0; p < 4; p++)
                for (size_t q = 0; q < 4; q++) c[p][q] += at(i, p) * at(i, q) / double(n);
        for (int turn = 0; turn < 30; turn++)   // Jacobi
            for (size_t p = 0; p < 4; p++)
                for (size_t q = p + 1; q < 4; q++) {
                    if (std::fabs(c[p][q]) < 1e-14) continue;
                    const double h = 0.5 * std::atan2(2 * c[p][q], c[q][q] - c[p][p]), co = std::cos(h), si = std::sin(h);
                    auto mix = [&](double& x, double& y) { const double s = co * x - si * y; y = si * x + co * y; x = s; };
                    for (size_t r = 0; r < 4; r++) mix(c[r][p], c[r][q]);
                    for (size_t r = 0; r < 4; r++) mix(c[p][r], c[q][r]);
                    for (size_t r = 0; r < 4; r++) mix(v[r][p], v[r][q]);
                }
        size_t order[4] = {0, 1, 2, 3};
        std::sort(order, order + 4, [&](size_t p, size_t q) { return c[p][p] > c[q][q]; });
        double lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9};
        std::vector<float> off(n);
        for (size_t i = 0; i < n; i++) {
            double back[4] = {}, worst = 0;
            for (size_t g = 0; g < 2; g++) {
                double x = 0;
                for (size_t k = 0; k < 4; k++) x += at(i, k) * v[k][order[g]];
                lo[g] = std::min(lo[g], x);
                hi[g] = std::max(hi[g], x);
                for (size_t k = 0; k < 4; k++) back[k] += x * v[k][order[g]];
            }
            for (size_t k = 0; k < 3; k++) worst = std::max(worst, std::fabs(at(i, k) - back[k]));
            if (w[3] > 0) worst = std::max(worst, std::fabs(at(i, 3) - back[3]) * 0.25);
            off[i] = float(worst);
        }
        std::nth_element(off.begin(), off.begin() + long(n * 99 / 100), off.end());
        f.good = off[n * 99 / 100] < 2.5f / 255;
        for (size_t k = 0; k < 4; k++) f.k[0][k] = float(m[k]);
        for (size_t g = 0; g < 2; g++) {
            const double room = (hi[g] - lo[g]) * 0.04 + 0.004, from = lo[g] - room, wide = hi[g] - lo[g] + room * 2;
            float* to = g ? f.b : f.a;
            double add = -from;
            for (size_t k = 0; k < 4; k++) {
                const double e = v[k][order[g]];
                to[k] = float(e * w[k] / wide);
                add -= e * w[k] * m[k];
                if (k == 3 && w[3] == 0) continue;
                f.k[0][k] += float(e * from / w[k]);
                f.k[1 + g][k] = float(e * wide / w[k]);
            }
            f.o[g] = float(add / wide);
        }
        for (size_t k = 0; k < 3; k++) f.mean[k] = float(m[k]);
        return f;
    }
}

const Scenery::Packed& Scenery::packed(const int (&kinds)[3]) {
    Packed& p = packed_;
    if (std::equal(kinds, kinds + 3, p.kind)) return p;
    p = {};
    std::copy(kinds, kinds + 3, p.kind);
    std::vector<int> each;
    int n = 1024;
    for (int k : kinds) {
        if (std::find(each.begin(), each.end(), k) == each.end()) each.push_back(k);
        n = std::max(n, sizeOf(k));
    }
    // a small one of each, read back to see which colours are in it
    constexpr int kSmall = 256;
    std::vector<Fit> fits;
    for (int k : each) {
        Ref<ID3D11RenderTargetView> c, h;
        View cs, hs;
        std::vector<u8> px(size_t(kSmall) * kSmall * 4, 128);
        if (target(dev_, kSmall, DXGI_FORMAT_R8G8B8A8_UNORM, false, c, cs) && target(dev_, kSmall, DXGI_FORMAT_R32_FLOAT, false, h, hs)) {
            const SurfaceCb cb{float(k), float(kSmall), unitsOf(k), 1, {}, {}, {}, {}};
            pass(surface_.p, {c.p, h.p}, kSmall, kSmall, &cb, sizeof cb);
            Ref<ID3D11Resource> from;
            c->GetResource(&from);
            D3D11_TEXTURE2D_DESC t{};
            t.Width = t.Height = UINT(kSmall);
            t.MipLevels = t.ArraySize = t.SampleDesc.Count = 1;
            t.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            t.Usage = D3D11_USAGE_STAGING;
            t.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            Ref<ID3D11Texture2D> back;
            D3D11_MAPPED_SUBRESOURCE m;
            if (SUCCEEDED(dev_->CreateTexture2D(&t, nullptr, &back))) {
                ctx_->CopyResource(back.p, from.p);
                if (SUCCEEDED(ctx_->Map(back.p, 0, D3D11_MAP_READ, 0, &m))) {
                    for (size_t y = 0; y < size_t(kSmall); y++)
                        memcpy(&px[y * kSmall * 4], static_cast<const u8*>(m.pData) + y * m.RowPitch, size_t(kSmall) * 4);
                    ctx_->Unmap(back.p, 0);
                }
            }
        }
        fits.push_back(fitPlane(px));
        p.pair |= !fits.back().good;
        p.shiny |= fits.back().shine > 0.145f;
    }
    p.shiny |= p.pair;
    const UINT per = p.pair ? 2 : 1;
    D3D11_TEXTURE2D_DESC t{};
    t.Width = t.Height = UINT(n);
    t.ArraySize = UINT(each.size()) * per;
    t.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    t.SampleDesc.Count = 1;
    t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    t.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    Ref<ID3D11Texture2D> tex;
    Ref<ID3D11RenderTargetView> c, h;
    View cs, hs;
    D3D11_SHADER_RESOURCE_VIEW_DESC sv{};
    sv.Format = t.Format;
    sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
    sv.Texture2DArray.MipLevels = UINT(-1);
    sv.Texture2DArray.ArraySize = t.ArraySize;
    if (FAILED(dev_->CreateTexture2D(&t, nullptr, &tex)) || FAILED(dev_->CreateShaderResourceView(tex.p, &sv, &p.tex))
        || !target(dev_, n, DXGI_FORMAT_R8G8B8A8_UNORM, false, c, cs) || !target(dev_, n, DXGI_FORMAT_R32_FLOAT, false, h, hs)) {
        p.tex = {};
        return p;
    }
    for (size_t i = 0; i < each.size(); i++) {
        const Fit& f = fits[i];
        SurfaceCb cb{float(each[i]), float(n), unitsOf(each[i]), 1, {}, {}, {}, {}};
        std::copy(f.a, f.a + 4, cb.a);
        std::copy(f.b, f.b + 4, cb.b);
        cb.o[0] = f.o[0];
        cb.o[1] = f.o[1];
        cb.o[2] = p.pair;
        pass(surface_.p, {c.p, h.p}, n, n, &cb, sizeof cb);
        for (UINT k = 0; k < per; k++) {
            D3D11_RENDER_TARGET_VIEW_DESC rv{};
            rv.Format = t.Format;
            rv.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
            rv.Texture2DArray.FirstArraySlice = UINT(i) * per + k;
            rv.Texture2DArray.ArraySize = 1;
            Ref<ID3D11RenderTargetView> to;
            if (SUCCEEDED(dev_->CreateRenderTargetView(tex.p, &rv, &to)))
                pass(k ? bent_.p : packed0_.p, {to.p}, n, n, &cb, sizeof cb, {cs.p, hs.p});
        }
        for (size_t w = 0; w < 3; w++) {
            if (kinds[w] != each[i]) continue;
            auto& s = p.slot[w];
            s.slice = int(UINT(i) * per);
            std::copy(f.mean, f.mean + 3, s.mean);
            if (p.pair)
                for (size_t g = 0; g < 3; g++) s.k[g + 1][g] = 1;
            else
                memcpy(s.k, f.k, sizeof s.k);
            if (p.pair) s.k[0][3] = 1;
        }
    }
    ctx_->GenerateMips(p.tex.p);
    return p;
}

void Scenery::paintSurface(ID3D11RenderTargetView* to, int n, int k, const float tint[4]) {
    Ref<ID3D11RenderTargetView> c, h;
    View colour, high;
    if (!target(dev_, n, DXGI_FORMAT_R8G8B8A8_UNORM, false, c, colour) || !target(dev_, n, DXGI_FORMAT_R32_FLOAT, false, h, high)) return;
    const float show = k == 13 || k == 21 ? 24.0f : k == 8 || k == 20 || k == 17 ? 192.0f : 96.0f;
    const SurfaceCb cb{float(k), float(n), unitsOf(k), std::min(show / unitsOf(k), 1.0f), {tint[0], tint[1], tint[2], tint[3]}, {}, {}, {}};
    pass(surface_.p, {c.p, h.p}, n, n, &cb, sizeof cb);
    pass(view_.p, {to}, n, n, &cb, sizeof cb, {colour.p, high.p});
}
