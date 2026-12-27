#include "render/showroom.h"
#include "render/texture_work.h"
#include "showroom.gen.h"
#include <unordered_map>

namespace {
    struct ShotCb {
        Mat4 view, lamp;
        float eye[4], right[4], up[4], front[4], keyDir[4], keyCol[4], backDir[2][4], backCol[2][4], glowAt[4], glowCol[4], sky[4], ground[4],
            plateA[4], plateB[4], plateK[4], tone[4], lens[4], size[4], veil[4], haze[4], sun[4],
            gateAt[4], gateN[4], gateR[4], gateMap[4], openCol[4], lineCol[4], air[4], airK[4], lensK[4];
    };
    struct PartCb { float tint[4], scroll[4], round, relief, shine, rough, glow, detail, holes, lacquer; };   // tint: the dye, and how it is used
    void set(float* o, Vec3 v, float w = 0) { o[0] = v.x; o[1] = v.y; o[2] = v.z; o[3] = w; }
    void set(float* o, float a, float b, float c, float d) { o[0] = a; o[1] = b; o[2] = c; o[3] = d; }

    float chance(u32& s) {   // 0 to 1
        s = s * 1664525u + 1013904223u;
        return float(s >> 8) / 16777216.0f;
    }
}

// ---- setting up ---------------------------------------------------------------------------------------------------------
void Showroom::start(ID3D11Device* dev, ID3D11DeviceContext1* ctx, const Vfs* fs, const MaterialLib* lib) {
    dev_ = dev;
    ctx_ = ctx;
    fs_ = fs;
    lib_ = lib;
    auto ps = [&](const ShaderCode& c, Ref<ID3D11PixelShader>& o) { dev->CreatePixelShader(c.p, c.n, nullptr, &o); };
    auto vs = [&](const ShaderCode& c, Ref<ID3D11VertexShader>& o) { dev->CreateVertexShader(c.p, c.n, nullptr, &o); };
    vs(kVsWhole[0], vsWhole_);
    vs(kVsFig[0], vsFig_);
    vs(kVsAir[0], vsAir_);
    dev->CreateHullShader(kHsFig[0].p, kHsFig[0].n, nullptr, &hs_);
    dev->CreateDomainShader(kDsFig[0].p, kDsFig[0].n, nullptr, &ds_);
    ps(kPsPlate[0], psPlate_);
    ps(kPsFig[0], psFig_);
    ps(kPsShine[0], psShine_);
    ps(kPsBolt[0], psBolt_);
    ps(kPsFlare[0], psFlare_);
    ps(kPsMerge[0], psMerge_);
    ps(kPsDown[0], psDown_);
    ps(kPsUp[0], psUp_);
    ps(kPsFilm[0], psFilm_);
    ps(kPsHall[0], psHall_);
    ps(kPsSet[0], psSet_);
    ps(kPsLine[0], psLine_);
    ps(kPsHole[0], psHole_);
    ps(kPsFloor[0], psFloor_);
    ps(kPsRays[0], psRays_);
    vs(kVsSet[0], vsSet_);
    const D3D11_INPUT_ELEMENT_DESC in[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0}
    };
    dev->CreateInputLayout(in, 3, kVsFig[0].p, kVsFig[0].n, &layout_);
    auto block = [&](size_t n, Ref<ID3D11Buffer>& o) {
        D3D11_BUFFER_DESC b{};
        b.ByteWidth = UINT((n + 15) & ~size_t(15));
        b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        b.Usage = D3D11_USAGE_DYNAMIC;
        b.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        dev->CreateBuffer(&b, nullptr, &o);
    };
    block(sizeof(ShotCb), shot_);
    block(sizeof(PartCb), part_);
    auto sampler = [&](D3D11_FILTER f, D3D11_TEXTURE_ADDRESS_MODE m, Ref<ID3D11SamplerState>& o) {
        D3D11_SAMPLER_DESC s{};
        s.Filter = f;
        s.AddressU = s.AddressV = s.AddressW = m;
        s.MaxAnisotropy = 8;
        s.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
        s.BorderColor[0] = s.BorderColor[1] = s.BorderColor[2] = s.BorderColor[3] = 1;
        s.MaxLOD = D3D11_FLOAT32_MAX;
        dev->CreateSamplerState(&s, &o);
    };
    sampler(D3D11_FILTER_ANISOTROPIC, D3D11_TEXTURE_ADDRESS_WRAP, wrap_);
    sampler(D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_CLAMP, edge_);
    sampler(D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT, D3D11_TEXTURE_ADDRESS_BORDER, cmp_);
    D3D11_RASTERIZER_DESC r{};
    r.FillMode = D3D11_FILL_SOLID;
    r.CullMode = D3D11_CULL_NONE;
    r.MultisampleEnable = TRUE;
    dev->CreateRasterizerState(&r, &raster_);
    r.SlopeScaledDepthBias = 2.0f;
    dev->CreateRasterizerState(&r, &slope_);
    auto depth = [&](bool on, bool write, D3D11_COMPARISON_FUNC f, Ref<ID3D11DepthStencilState>& o) {
        D3D11_DEPTH_STENCIL_DESC d{};
        d.DepthEnable = on;
        d.DepthWriteMask = write ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
        d.DepthFunc = f;
        dev->CreateDepthStencilState(&d, &o);
    };
    depth(true, true, D3D11_COMPARISON_GREATER_EQUAL, solid_);
    depth(true, false, D3D11_COMPARISON_GREATER_EQUAL, look_);
    depth(false, false, D3D11_COMPARISON_ALWAYS, off_);
    depth(true, true, D3D11_COMPARISON_LESS, near_);
    D3D11_BLEND_DESC b{};
    auto& t = b.RenderTarget[0];
    t.BlendEnable = TRUE;
    t.SrcBlend = t.DestBlend = D3D11_BLEND_ONE;
    t.SrcBlendAlpha = D3D11_BLEND_ZERO;
    t.DestBlendAlpha = D3D11_BLEND_ONE;
    t.BlendOp = t.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    t.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    dev->CreateBlendState(&b, &add_);
    t.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    t.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    dev->CreateBlendState(&b, &over_);
    t.BlendEnable = FALSE;
    b.AlphaToCoverageEnable = TRUE;   // smooth edges on holes
    dev->CreateBlendState(&b, &holes_);
}

void Showroom::target(Target& t, DXGI_FORMAT f, int w, int h, int samples, bool mips) {
    t = {};
    t.w = std::max(w, 1);
    t.h = std::max(h, 1);
    D3D11_TEXTURE2D_DESC d{};
    d.Width = UINT(t.w);
    d.Height = UINT(t.h);
    d.MipLevels = mips ? 0 : 1;
    d.ArraySize = 1;
    d.Format = f;
    d.SampleDesc.Count = UINT(samples);
    d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    d.MiscFlags = mips ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0;
    dev_->CreateTexture2D(&d, nullptr, &t.tex);
    dev_->CreateRenderTargetView(t.tex.p, nullptr, &t.rtv);
    dev_->CreateShaderResourceView(t.tex.p, nullptr, &t.srv);
}

void Showroom::put(ID3D11Buffer* b, const void* p, size_t n) {
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(ctx_->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    memcpy(m.pData, p, n);
    ctx_->Unmap(b, 0);
}

void Showroom::stream(Ref<ID3D11Buffer>& b, size_t& cap, UINT bind, const void* p, size_t n) {
    if (!n) return;
    if (n > cap) {
        cap = n * 2;
        D3D11_BUFFER_DESC d{};
        d.ByteWidth = UINT(cap);
        d.BindFlags = bind;
        d.Usage = D3D11_USAGE_DYNAMIC;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        dev_->CreateBuffer(&d, nullptr, &b);
    }
    put(b.p, p, n);
}

void Showroom::pass(ID3D11PixelShader* ps, ID3D11RenderTargetView* to, int w, int h, std::initializer_list<ID3D11ShaderResourceView*> in,
    const float (&k)[4], ID3D11BlendState* mix) {
    PartCb c{};
    memcpy(c.tint, k, 16);
    put(part_.p, &c, sizeof c);
    ID3D11ShaderResourceView *s[2] = {}, *none[2] = {};
    std::copy(in.begin(), in.end(), s);
    ctx_->PSSetShaderResources(0, 2, none);
    ctx_->OMSetRenderTargets(1, &to, nullptr);
    ctx_->OMSetBlendState(mix, nullptr, ~0u);
    ctx_->OMSetDepthStencilState(off_.p, 0);
    const D3D11_VIEWPORT vp{0, 0, float(w), float(h), 0, 1};
    ctx_->RSSetViewports(1, &vp);
    ctx_->RSSetState(raster_.p);
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(vsWhole_.p, nullptr, 0);
    ctx_->PSSetShader(ps, nullptr, 0);
    ctx_->PSSetConstantBuffers(1, 1, &part_.p);
    ctx_->PSSetShaderResources(0, 2, s);
    ID3D11SamplerState* sm[3] = {wrap_.p, edge_.p, cmp_.p};
    ctx_->PSSetSamplers(0, 3, sm);
    ctx_->Draw(3, 0);
    ctx_->PSSetShaderResources(0, 2, none);
}

// ---- pictures ------------------------------------------------------------------------------------------------------------
Showroom::View Showroom::picture(const Image& im, bool light, bool mips) {
    if (im.w <= 0 || im.h <= 0) return {};
    D3D11_TEXTURE2D_DESC d{};
    d.Width = UINT(im.w);
    d.Height = UINT(im.h);
    d.MipLevels = mips ? 0 : 1;
    d.ArraySize = 1;
    d.Format = light ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;   // mixes as light, or as it was painted
    d.SampleDesc.Count = 1;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    d.MiscFlags = mips ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0;
    Ref<ID3D11Texture2D> t;
    View v;
    if (FAILED(dev_->CreateTexture2D(&d, nullptr, &t)) || FAILED(dev_->CreateShaderResourceView(t.p, nullptr, &v))) return {};
    ctx_->UpdateSubresource(t.p, 0, nullptr, im.rgba.data(), UINT(im.w) * 4, 0);
    if (mips) ctx_->GenerateMips(v.p);
    return v;
}

bool Showroom::loaded(const std::string& name) {
    auto& p = plates_[name];
    if (!p.asked) {
        p.asked = true;
        std::string file;
        for (auto e : {".jpg", ".tga", ".png"})
            if (fs_->exists("levelshots/" + lower(name) + e)) { file = "levelshots/" + lower(name) + e; break; }
        if (file.empty()) return false;
        p.loading = std::async(std::launch::async, [fs = fs_, file] {
            Shots s;
            Image& im = s.large;
            loadImage(*fs, file, im);
            if (const int f = std::max(im.w / 480, 1); im.w > 0) {
                Image& o = s.small;
                o.w = im.w / f;
                o.h = im.h / f;
                o.rgba.resize(size_t(o.w) * size_t(o.h) * 4);
                for (int y = 0; y < o.h; y++)
                    for (int x = 0; x < o.w; x++) {
                        int sum[3] = {};
                        for (int b = 0; b < f; b++)
                            for (int a = 0; a < f; a++) {
                                const u8* q = &im.rgba[(size_t(y * f + b) * size_t(im.w) + size_t(x * f + a)) * 4];
                                for (int k = 0; k < 3; k++) sum[k] += q[k];
                            }
                        u8* t = &o.rgba[(size_t(y) * size_t(o.w) + size_t(x)) * 4];
                        for (int k = 0; k < 3; k++) t[k] = u8(sum[k] / (f * f));
                        t[3] = 255;
                    }
            }
            return s;
        });
    }
    p.used = ++turn_;
    if (p.loading.valid() && p.loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        Shots im = p.loading.get();
        p.srv = picture(im.large, true);
        if (p.small.rgba.empty()) p.small = std::move(im.small);
        // a large one takes 11 MB on the card, so only the last dozen stay there
        for (;;) {
            Plate* oldest = nullptr;
            int n = 0;
            for (auto& [k, v] : plates_) if (v.srv) { n++; if (!oldest || v.used < oldest->used) oldest = &v; }
            if (n <= 12) break;
            oldest->srv = {};
            oldest->asked = false;
        }
    }
    return bool(p.srv);
}

const Image* Showroom::small(const std::string& name, int*& id) {
    auto& p = plates_[name];
    id = &p.smallId;
    if (p.small.rgba.empty()) loaded(name);
    return p.small.rgba.empty() ? nullptr : &p.small;
}

Showroom::Paint* Showroom::figureTexture(const std::string& name) {
    auto [it, fresh] = textures_.try_emplace(name);
    if (fresh)
        it->second.loading = std::async(std::launch::async, [fs = fs_, name] {
            Image im;
            if (loadImage(*fs, name, im)) while (im.w <= 512 && im.h <= 512 && im.w >= 16 && im.h >= 16) im = upscale2x(im, true);
            return im;
        });
    return &it->second;
}

bool Showroom::ready(Paint& p) {
    if (!p.done && p.loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        p.srv = picture(p.loading.get(), false);
        p.done = true;
    }
    return p.done;
}

bool Showroom::prepare(const Scene& s) {
    bool all = true;
    for (auto* p : {&s.legs, &s.torso, &s.head, &s.gun}) {
        if (p->model.empty()) continue;
        const Mesh* m = mesh(p->model);
        if (!m) { all &= !meshes_[p->model].loading.valid(); continue; }   // still being read, or not there at all
        const auto* worn = p->skin.empty() ? nullptr : &skin(p->skin);
        for (auto& q : m->surfs) {
            std::string mat = q.material;
            if (worn) {
                auto f = worn->find(q.name);
                if (f == worn->end()) continue;
                mat = f->second;
            }
            for (auto& c : coats(mat)) all &= ready(*c.tex);
        }
    }
    return all;
}

// ---- figures ---------------------------------------------------------------------------------------------------------------
const Showroom::Mesh* Showroom::mesh(const std::string& name) {
    auto& b = meshes_[name];
    if (!b.asked) {
        b.asked = true;
        b.loading = std::async(std::launch::async, [fs = fs_, name] { return readMesh(*fs, name); });
    }
    if (b.loading.valid() && b.loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready) b.mesh = b.loading.get();
    return b.mesh.get();
}

std::unique_ptr<Showroom::Mesh> Showroom::readMesh(const Vfs& fs, const std::string& name) {
    Bytes b;
    if (name.empty() || !fs.read(lower(name), b) || b.size() < 108 || memcmp(b.data(), "IDP3", 4)) return nullptr;
    auto I = [&](size_t o) { i32 v = 0; if (o + 4 <= b.size()) memcpy(&v, &b[o], 4); return v; };
    auto F = [&](size_t o) { float v = 0; if (o + 4 <= b.size()) memcpy(&v, &b[o], 4); return v; };
    auto text = [&](size_t o) { return o + 64 <= b.size() ? std::string(reinterpret_cast<const char*>(&b[o]), strnlen(reinterpret_cast<const char*>(&b[o]), 64)) : std::string(); };
    auto m = std::make_unique<Mesh>();
    const int nf = I(76), nt = I(80), ns = I(84);
    const size_t ot = size_t(I(96));
    if (nf < 1 || nf > 1024 || nt < 0 || nt > 16 || ns < 0 || ns > 32) return nullptr;
    m->frames = nf;
    for (int f = 0; f < nf; f++)
        for (int t = 0; t < nt; t++) {
            const size_t o = ot + size_t(f * nt + t) * 112;
            if (!f) m->tagNames.push_back(text(o));
            Tag g;
            g.origin = {F(o + 64), F(o + 68), F(o + 72)};
            g.axis.f = {F(o + 76), F(o + 80), F(o + 84)};
            g.axis.l = {F(o + 88), F(o + 92), F(o + 96)};
            g.axis.u = {F(o + 100), F(o + 104), F(o + 108)};
            m->tags.push_back(g);
        }
    struct From { size_t xyz; u32 n; };
    std::vector<From> from;
    size_t os = size_t(I(100));
    for (int s = 0; s < ns; s++) {
        if (os + 108 > b.size() || memcmp(&b[os], "IDP3", 4)) return nullptr;
        const int nsh = I(os + 76), nv = I(os + 80), ntri = I(os + 84);
        const size_t tri = os + size_t(I(os + 88)), sh = os + size_t(I(os + 92)), st = os + size_t(I(os + 96)), xyz = os + size_t(I(os + 100));
        if (nv < 0 || ntri < 0 || xyz + size_t(nv) * size_t(nf) * 8 > b.size() || st + size_t(nv) * 8 > b.size() || tri + size_t(ntri) * 12 > b.size()) return nullptr;
        Mesh::Surf q;
        q.name = lower(text(os + 4));
        if (q.name.size() > 2 && q.name[q.name.size() - 2] == '_') q.name.resize(q.name.size() - 2);
        if (nsh > 0) q.material = text(sh);
        q.first = m->verts;
        q.verts = u32(nv);
        for (int i = 0; i < ntri * 3; i++) q.idx.push_back(m->verts + u32(std::clamp(I(tri + size_t(i) * 4), 0, std::max(nv - 1, 0))));
        for (int i = 0; i < nv; i++) m->uv.push_back({F(st + size_t(i) * 8), F(st + size_t(i) * 8 + 4)});
        from.push_back({xyz, u32(nv)});
        m->verts += u32(nv);
        m->surfs.push_back(std::move(q));
        os += size_t(I(os + 104));
    }
    m->pos.resize(size_t(nf) * m->verts);
    m->nrm.resize(m->pos.size());
    for (int f = 0; f < nf; f++) {
        size_t at = size_t(f) * m->verts;
        for (auto& q : from)
            for (u32 i = 0; i < q.n; i++, at++) {
                const u8* p = &b[q.xyz + (size_t(f) * q.n + i) * 8];
                i16 c[3];
                memcpy(c, p, 6);
                m->pos[at] = Vec3{float(c[0]), float(c[1]), float(c[2])} * (1 / 64.0f);
                const float lng = float(p[6]) * (2 * kPi / 256), lat = float(p[7]) * (2 * kPi / 256);
                m->nrm[at] = {std::cos(lat) * std::sin(lng), std::sin(lat) * std::sin(lng), std::cos(lng)};
            }
    }
    // Corners that lie on each other get one normal, or the bent triangles would gape there.
    std::map<std::array<int, 3>, std::vector<u32>> same;
    for (u32 i = 0; i < m->verts; i++) {
        const Vec3 p = m->pos[i];
        same[{int(std::lround(p.x * 32)), int(std::lround(p.y * 32)), int(std::lround(p.z * 32))}].push_back(i);
    }
    for (auto& [k, l] : same) {
        if (l.size() < 2) continue;
        for (int f = 0; f < nf; f++) {
            const size_t base = size_t(f) * m->verts;
            Vec3 sum;
            for (u32 i : l) sum += m->nrm[base + i];
            if (length(sum) < 0.2f * float(l.size())) continue;   // two sides of the same sheet
            sum = normalize(sum);
            for (u32 i : l) if (dot(m->nrm[base + i], sum) > 0.1f) m->nrm[base + i] = sum;
        }
    }
    return m;
}

const std::map<std::string, std::string>& Showroom::skin(const std::string& name) {
    auto [it, fresh] = skins_.try_emplace(name);
    if (!fresh) return it->second;
    const std::string t = fs_->readText(name);
    for (size_t i = 0; i < t.size();) {
        size_t e = t.find('\n', i);
        if (e == t.npos) e = t.size();
        std::string l = t.substr(i, e - i);
        i = e + 1;
        std::erase_if(l, [](char c) { return u8(c) <= 32; });
        const size_t c = l.find(',');
        if (c != l.npos && c + 1 < l.size() && !l.starts_with("tag_")) it->second[lower(l.substr(0, c))] = l.substr(c + 1);
    }
    return it->second;
}

const std::vector<Showroom::Coat>& Showroom::coats(const std::string& name) {   // its layers, as far as they matter here
    auto [it, fresh] = coats_.try_emplace(name);
    auto& v = it->second;
    if (!fresh) return v;
    const Material m = lib_->compile(*fs_, name, Surface::Model);
    if (m.nodraw) return v;
    Paint* ground = nullptr;   // something shiny lies below the painting
    bool shape = false;
    for (auto& s : m.stages) {
        if (s.images.empty() || resolveImage(*fs_, s.images[0]).empty()) continue;
        const bool adds = s.blended && s.dst == Blend::One, mirror = s.tcGen == TcGen::Environment, test = s.alphaTest != AlphaTest::None,
            paints = s.blended && s.dst == Blend::InvSrcAlpha;
        Coat c;
        c.tex = figureTexture(s.images[0]);
        c.dyed = s.rgbGen == RgbGen::Entity;
        c.holes = test;
        c.late = shape;
        if (adds) {
            c.kind = mirror ? Mirror : Light;
            c.late = true;
            c.glow = s.rgbWave.fn == WaveFn::None ? 1.0f : std::max(s.rgbWave.base, 0.4f);
        } else if (mirror) {
            if (!shape) ground = c.tex;
            continue;
        } else if (paints) {
            if (ground && !shape) { c.lacquer = 1; shape = true; }
            else { c.kind = Over; c.late = true; }
        } else if (test && shape) {   // bright skins: the same painting again, in your colour where its alpha says so
            Coat* same = nullptr;
            for (auto& o : v) if (o.kind == Solid && o.tex == c.tex && !o.holes) same = &o;
            if (same && c.dyed) { same->dyed = 2; continue; }
        } else {   // covers whatever was painted before
            v.clear();
            c.late = false;
            shape = true;
        }
        v.push_back(c);
    }
    if (ground && !shape) {   // glasses and the like: nothing but shine
        Coat c;
        c.tex = ground;
        c.lacquer = 2;
        v.insert(v.begin(), c);
    }
    return v;
}

// ---- the picture -------------------------------------------------------------------------------------------------------------
void Showroom::draw(const Scene& s, ID3D11RenderTargetView* to, int w, int h) {
    auto* c = ctx_;
    if (size_[0] != w || size_[1] != h) {
        size_[0] = w;
        size_[1] = h;
        target(many_, DXGI_FORMAT_R11G11B10_FLOAT, w, h, 4);
        target(whole_, DXGI_FORMAT_R11G11B10_FLOAT, w, h);
        for (size_t i = 0; i < chain_.size(); i++) target(chain_[i], DXGI_FORMAT_R11G11B10_FLOAT, w >> (i + 1), h >> (i + 1));
        D3D11_TEXTURE2D_DESC d{};
        d.Width = UINT(w);
        d.Height = UINT(h);
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_D32_FLOAT;
        d.SampleDesc.Count = 4;
        d.BindFlags = D3D11_BIND_DEPTH_STENCIL;
        dev_->CreateTexture2D(&d, nullptr, &depth_);
        dev_->CreateDepthStencilView(depth_.p, nullptr, &dsv_);
        target(mirror_, DXGI_FORMAT_R11G11B10_FLOAT, w / 2, h / 2, 1, true);
        target(rays_, DXGI_FORMAT_R11G11B10_FLOAT, w / 4, h / 4);
        d.Width = UINT(mirror_.w);
        d.Height = UINT(mirror_.h);
        d.SampleDesc.Count = 1;
        dev_->CreateTexture2D(&d, nullptr, &mirrorDepth_);
        dev_->CreateDepthStencilView(mirrorDepth_.p, nullptr, &mirrorDsv_);
    }
    if (!shadeDsv_) {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = d.Height = 2048;
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R32_TYPELESS;
        d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        dev_->CreateTexture2D(&d, nullptr, &shade_.tex);
        D3D11_DEPTH_STENCIL_VIEW_DESC v{};
        v.Format = DXGI_FORMAT_D32_FLOAT;
        v.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
        dev_->CreateDepthStencilView(shade_.tex.p, &v, &shadeDsv_);
        D3D11_SHADER_RESOURCE_VIEW_DESC r{};
        r.Format = DXGI_FORMAT_R32_FLOAT;
        r.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        r.Texture2D.MipLevels = 1;
        dev_->CreateShaderResourceView(shade_.tex.p, &r, &shade_.srv);
        // fine grain that repeats without a seam: three sizes of noise
        Image g;
        g.w = g.h = 256;
        g.rgba.resize(256 * 256 * 4);
        std::array<std::vector<float>, 4> n;
        u32 seed = 7;
        const int cells[4] = {16, 48, 128, 256};
        for (size_t k = 0; k < 4; k++) for (int i = 0; i < cells[k] * cells[k]; i++) n[k].push_back(chance(seed));
        for (int y = 0; y < 256; y++)
            for (int x = 0; x < 256; x++) {
                float v0 = 0;
                const float weight[4] = {0.22f, 0.28f, 0.28f, 0.22f};
                for (size_t k = 0; k < 4; k++) {
                    const int q = cells[k];
                    const float fx = float(x) * float(q) / 256, fy = float(y) * float(q) / 256;
                    const int ix = int(fx), iy = int(fy);
                    auto at = [&](int a, int b0) { return n[k][size_t((b0 % q) * q + a % q)]; };
                    const float u = fx - float(ix), t = fy - float(iy), su = u * u * (3 - 2 * u), st = t * t * (3 - 2 * t);
                    v0 += weight[k] * lerp(lerp(at(ix, iy), at(ix + 1, iy), su), lerp(at(ix, iy + 1), at(ix + 1, iy + 1), su), st);
                }
                u8* p = &g.rgba[size_t(y * 256 + x) * 4];
                p[0] = p[1] = p[2] = u8(std::clamp((v0 - 0.5f) * 1.9f + 0.5f, 0.0f, 1.0f) * 255);
                p[3] = 255;
            }
        grain_ = picture(g, false);
        Image k;
        k.w = k.h = 4;
        k.rgba.assign(64, 0);
        for (size_t i = 0; i < 16; i++) { k.rgba[i * 4] = 13; k.rgba[i * 4 + 1] = 15; k.rgba[i * 4 + 2] = 19; k.rgba[i * 4 + 3] = 255; }
        black_ = picture(k, true);
    }
    // everybody's place
    std::vector<Vert> verts;
    std::vector<u32> idx;
    std::vector<Piece> pieces;
    Vec3 muzzle = s.at;
    Axis gunAxis{};
    auto part = [&](const Scene::Piece& p, const Tag& at, bool gun) -> const Mesh* {
        const Mesh* m = mesh(p.model);
        if (!m) return nullptr;
        const u32 base = u32(verts.size());
        const size_t now = size_t(std::clamp(p.frame, 0, m->frames - 1)) * m->verts, old = size_t(std::clamp(p.old, 0, m->frames - 1)) * m->verts;
        for (u32 i = 0; i < m->verts; i++)
            verts.push_back({at.origin + rotate(at.axis, lerp(m->pos[now + i], m->pos[old + i], p.back)) * s.size,
                normalize(rotate(at.axis, lerp(m->nrm[now + i], m->nrm[old + i], p.back))), m->uv[i]});
        const auto* worn = p.skin.empty() ? nullptr : &skin(p.skin);
        for (auto& q : m->surfs) {
            std::string mat = q.material;
            if (worn) {
                auto f = worn->find(q.name);
                if (f == worn->end()) continue;
                mat = f->second;
            }
            const u32 first = u32(idx.size());
            for (u32 i : q.idx) idx.push_back(base + i);
            for (auto& k : coats(mat)) {
                if (!ready(*k.tex) || !k.tex->srv) continue;
                Piece x{first, u32(q.idx.size()), k.tex->srv.p, k.kind, k.late, {}};
                PartCb pc{};
                set(pc.tint, s.dye, float(k.dyed));
                pc.holes = k.holes;
                pc.lacquer = k.lacquer;
                set(pc.scroll, 0, 0, 1, 1);
                pc.round = gun ? 0 : s.round;
                pc.relief = k.kind == Mirror ? 1 : k.kind == Light ? 0 : gun ? 0.30f : 0.26f;
                pc.shine = gun ? 1.0f : 0.6f;
                pc.rough = gun ? 0.42f : 0.64f;
                pc.glow = k.glow;
                pc.detail = gun ? 0.45f : 0.8f;
                memcpy(x.part, &pc, sizeof pc);
                pieces.push_back(x);
            }
        }
        return m;
    };
    auto tagOf = [&](const Mesh& m, const Scene::Piece& p, const char* name, const Tag& at, const Axis& turn, Tag& o) {
        for (size_t i = 0; i < m.tagNames.size(); i++)
            if (m.tagNames[i] == name) {
                const size_t n = m.tagNames.size();
                const Tag &a = m.tags[size_t(std::clamp(p.frame, 0, m.frames - 1)) * n + i], &b = m.tags[size_t(std::clamp(p.old, 0, m.frames - 1)) * n + i];
                const Axis x{normalize(lerp(a.axis.f, b.axis.f, p.back)), normalize(lerp(a.axis.l, b.axis.l, p.back)), normalize(lerp(a.axis.u, b.axis.u, p.back))};
                o.origin = at.origin + rotate(at.axis, lerp(a.origin, b.origin, p.back)) * s.size;
                o.axis = mul(mul(turn, x), at.axis);
                return true;
            }
        return false;
    };
    if (const Mesh* lower = s.legs.model.empty() ? nullptr : mesh(s.legs.model)) {
        Tag at{s.at, s.legs.turn}, up, hd, gn;
        part(s.legs, at, false);
        if (tagOf(*lower, s.legs, "tag_torso", at, s.torso.turn, up))
            if (const Mesh* t = part(s.torso, up, false)) {
                if (tagOf(*t, s.torso, "tag_head", up, s.head.turn, hd)) part(s.head, hd, false);
                if (tagOf(*t, s.torso, "tag_weapon", up, s.gun.turn, gn)) {
                    if (const Mesh* g = part(s.gun, gn, true)) {
                        Tag f;
                        muzzle = gn.origin;
                        gunAxis = gn.axis;
                        if (tagOf(*g, s.gun, "tag_flash", gn, {}, f)) { muzzle = f.origin; gunAxis = f.axis; }
                    }
                }
            }
    } else if (const Mesh* g = s.gun.model.empty() ? nullptr : mesh(s.gun.model)) {   // a weapon on its own
        Tag at{s.at, s.gun.turn}, f;
        part(s.gun, at, true);
        muzzle = s.at;
        gunAxis = s.gun.turn;
        if (tagOf(*g, s.gun, "tag_flash", at, {}, f)) { muzzle = f.origin; gunAxis = f.axis; }
    }
    // the lens and the lamps
    ShotCb k{};
    const Vec3 r = -s.look.l, u = s.look.u, f = s.look.f;
    const float asp = float(w) / float(h), sy = 1 / std::tan(deg2rad(s.fov) / 2), sx = sy / asp, zn = 3;
    for (int i = 0; i < 3; i++) {
        k.view.m[i * 4] = r[i] * sx + f[i] * s.shiftX;
        k.view.m[i * 4 + 1] = u[i] * sy + f[i] * s.shiftY;
        k.view.m[i * 4 + 3] = f[i];
    }
    k.view.m[12] = -dot(r, s.eye) * sx - dot(f, s.eye) * s.shiftX;
    k.view.m[13] = -dot(u, s.eye) * sy - dot(f, s.eye) * s.shiftY;
    k.view.m[14] = zn;
    k.view.m[15] = -dot(f, s.eye);
    set(k.eye, s.eye, float(std::fmod(s.ms * 0.001, 3600.0)));
    set(k.right, r);
    set(k.up, u);
    set(k.front, f);
    const Vec3 lampDir = normalize(s.key.from);
    set(k.keyDir, lampDir, s.key.soft);
    set(k.keyCol, s.key.colour);
    for (int i = 0; i < 2; i++) {
        set(k.backDir[i], normalize(s.back[i].from));
        set(k.backCol[i], s.back[i].colour, s.back[i].soft);
    }
    set(k.glowAt, muzzle, std::max(s.gunReach, 1.0f));
    set(k.glowCol, s.gunLight);
    set(k.sky, s.sky);
    set(k.ground, s.ground);
    {   // straight from the lamp, everything within 46 units
        const float reach = 46 * s.size;
        const Vec3 mid = s.at + Vec3{0, 0, 8 * s.size};
        Vec3 lr = normalize(cross(lampDir, {0, 0, 1}));
        if (length(lr) < 0.5f) lr = {1, 0, 0};
        const Vec3 lu = cross(lr, lampDir);
        for (int i = 0; i < 3; i++) {
            k.lamp.m[i * 4] = lr[i] / reach;
            k.lamp.m[i * 4 + 1] = lu[i] / reach;
            k.lamp.m[i * 4 + 2] = -lampDir[i] / (reach * 4);
        }
        k.lamp.m[12] = -dot(lr, mid) / reach;
        k.lamp.m[13] = -dot(lu, mid) / reach;
        k.lamp.m[14] = dot(lampDir, mid) / (reach * 4) + 0.5f;
        k.lamp.m[15] = 1;
    }
    auto place = [&](float* o, ID3D11ShaderResourceView* v) {   // fills the screen, whatever its shape
        float pa = 16.0f / 9;
        if (v) {
            Ref<ID3D11Resource> res;
            v->GetResource(&res);
            D3D11_TEXTURE2D_DESC d{};
            static_cast<ID3D11Texture2D*>(res.p)->GetDesc(&d);
            pa = float(d.Width) / float(std::max(d.Height, 1u));
        }
        const float z = 1 / std::max(s.zoom, 0.1f), ux = std::min(asp / pa, 1.0f) * z, uy = std::min(pa / asp, 1.0f) * z;
        set(o, ux, uy, 0.5f - ux / 2 + s.panX, 0.5f - uy / 2 + s.panY);
    };
    const bool one = !s.picture.empty() && loaded(s.picture), two = !s.next.empty() && loaded(s.next);
    ID3D11ShaderResourceView *pa = one ? plates_[s.picture].srv.p : black_.p, *pb = two ? plates_[s.next].srv.p : pa;
    place(k.plateA, pa);
    place(k.plateB, pb);
    set(k.plateK, two ? s.turn : 0, s.blur, s.light, s.colour);
    set(k.tone, s.tone, s.toneK);
    set(k.lens, s.edges, s.grain, s.bloom, s.exposure);
    set(k.size, float(w), float(h), 1 / float(w), 1 / float(h));
    set(k.veil, s.veilFrom, s.veilTo, s.veil, s.veilLow);
    set(k.haze, s.haze, s.hazeK);
    set(k.sun, s.sunX, s.sunY, s.sunSize, s.dust);
    float raysAt[4] = {0.5f, 0.5f, 0, 0};
    const Scene::Hall& hall = s.hall;
    if (hall.on) {
        buildHall(hall);
        set(k.gateAt, gate_.at, hall.floor);
        set(k.gateN, gate_.front, gate_.high);
        set(k.gateR, gate_.right, gate_.wide);
        set(k.openCol, hall.light, one ? hall.open : hall.open * 0.25f);
        set(k.lineCol, hall.line);
        set(k.air, hall.air, hall.thick);
        set(k.airK, hall.glow, hall.mist, 0, hall.rays);
        set(k.lensK, 1 / sx, 1 / sy, s.shiftX, s.shiftY);
        // where the opening is on the screen, and how much of its picture fits into it
        auto see = [&](Vec3 p, float (&o)[2]) {
            const float z = std::max(dot(f, p) - dot(f, s.eye), 1.0f);
            o[0] = 0.5f + 0.5f * ((dot(r, p) - dot(r, s.eye)) * sx / z + s.shiftX);
            o[1] = 0.5f - 0.5f * ((dot(u, p) - dot(u, s.eye)) * sy / z + s.shiftY);
        };
        float mid[2], top[2];
        see(gate_.at, mid);
        see(gate_.at + Vec3{0, 0, gate_.high}, top);
        const float tall = std::max(mid[1] - top[1], 0.02f), v = 0.5f * 0.94f / tall, uu = v * asp / (16.0f / 9);
        const float n = hall.enter * hall.enter * (3 - 2 * hall.enter);
        const float own[4] = {uu, v, 0.5f - mid[0] * uu + s.panX, 0.5f - mid[1] * v + s.panY};
        for (int i = 0; i < 4; i++) k.gateMap[i] = lerp(own[i], k.plateA[i], n);
        raysAt[0] = mid[0];
        raysAt[1] = mid[1];
    }
    ShotCb lampShot = k;
    lampShot.view = k.lamp;
    stream(verts_, vertCap_, D3D11_BIND_VERTEX_BUFFER, verts.data(), verts.size() * sizeof(Vert));
    stream(idx_, idxCap_, D3D11_BIND_INDEX_BUFFER, idx.data(), idx.size() * 4);
    c->ClearState();
    ID3D11SamplerState* sm[3] = {wrap_.p, edge_.p, cmp_.p};
    auto constants = [&] {
        ID3D11Buffer* b[2] = {shot_.p, part_.p};
        c->VSSetConstantBuffers(0, 2, b);
        c->HSSetConstantBuffers(0, 2, b);
        c->DSSetConstantBuffers(0, 2, b);
        c->PSSetConstantBuffers(0, 2, b);
        c->PSSetSamplers(0, 3, sm);
    };
    constants();
    auto figure = [&](bool shadow) {
        if (pieces.empty()) return;
        const UINT st = sizeof(Vert), of = 0;
        c->IASetInputLayout(layout_.p);
        c->IASetVertexBuffers(0, 1, &verts_.p, &st, &of);
        c->IASetIndexBuffer(idx_.p, DXGI_FORMAT_R32_UINT, 0);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_3_CONTROL_POINT_PATCHLIST);
        c->VSSetShader(vsFig_.p, nullptr, 0);
        c->HSSetShader(hs_.p, nullptr, 0);
        c->DSSetShader(ds_.p, nullptr, 0);
        for (int late = 0; late < (shadow ? 1 : 2); late++)
            for (auto& p : pieces) {
                if (p.late != bool(late)) continue;
                put(part_.p, p.part, sizeof(PartCb));
                if (!shadow) {
                    const bool lit = p.kind == Solid || p.kind == Over, cut = reinterpret_cast<const PartCb*>(p.part)->holes > 0;
                    ID3D11ShaderResourceView* t[2] = {p.tex, grain_.p};
                    c->PSSetShaderResources(0, 2, t);
                    c->PSSetShader(lit ? psFig_.p : psShine_.p, nullptr, 0);
                    c->OMSetBlendState(p.kind == Over ? over_.p : lit ? cut ? holes_.p : nullptr : add_.p, nullptr, ~0u);
                    c->OMSetDepthStencilState(p.kind == Solid ? solid_.p : look_.p, 0);
                }
                c->DrawIndexed(p.count, p.first, 0);
            }
        c->HSSetShader(nullptr, nullptr, 0);
        c->DSSetShader(nullptr, nullptr, 0);
    };
    if (!pieces.empty()) {
        put(shot_.p, &lampShot, sizeof lampShot);
        c->ClearDepthStencilView(shadeDsv_.p, D3D11_CLEAR_DEPTH, 1, 0);
        c->OMSetRenderTargets(0, nullptr, shadeDsv_.p);
        c->OMSetDepthStencilState(near_.p, 0);
        c->RSSetState(slope_.p);
        const D3D11_VIEWPORT vp{0, 0, 2048, 2048, 0, 1};
        c->RSSetViewports(1, &vp);
        c->PSSetShader(nullptr, nullptr, 0);
        figure(true);
    }
    ID3D11ShaderResourceView* behind[2] = {pa, pb};
    const float none[4] = {};
    auto stands = [&](ID3D11PixelShader* ps, const GateMesh::Part& p) {   // a part of the hall
        const UINT st = sizeof(GateVert), of = 0;
        ID3D11ShaderResourceView* t[2] = {nullptr, grain_.p};
        c->IASetInputLayout(layout_.p);
        c->IASetVertexBuffers(0, 1, &gateVerts_.p, &st, &of);
        c->IASetIndexBuffer(gateIdx_.p, DXGI_FORMAT_R32_UINT, 0);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        c->VSSetShader(vsSet_.p, nullptr, 0);
        c->PSSetShader(ps, nullptr, 0);
        c->PSSetShaderResources(0, 2, t);
        c->OMSetBlendState(nullptr, nullptr, ~0u);
        c->OMSetDepthStencilState(solid_.p, 0);
        c->DrawIndexed(p.count, p.first, 0);
    };
    auto hallAndAll = [&](ID3D11RenderTargetView* to2, ID3D11DepthStencilView* deep, int w2, int h2, bool floor) {
        c->PSSetShaderResources(2, 2, behind);
        if (!hall.on) pass(psPlate_.p, to2, w2, h2, {}, none);
        else pass(psHall_.p, to2, w2, h2, {nullptr, grain_.p}, none);
        c->ClearDepthStencilView(deep, D3D11_CLEAR_DEPTH, 0, 0);
        c->OMSetRenderTargets(1, &to2, deep);
        c->PSSetShaderResources(4, 1, &shade_.srv.p);
        if (hall.on) {
            stands(psSet_.p, gate_.body);
            stands(psSet_.p, gate_.hall);
            stands(psLine_.p, gate_.line);
            stands(psHole_.p, gate_.hole);
            if (floor) {
                c->PSSetShaderResources(5, 1, &mirror_.srv.p);
                stands(psFloor_.p, gate_.floor);
            }
        }
        figure(false);
    };
    if (hall.on) {   // first what the wet floor shows: everything once more, upside down
        ShotCb m = k;
        const float fl = hall.floor;
        for (int i = 0; i < 4; i++) {   // the camera sees every point where its reflection is
            m.view.m[12 + i] += k.view.m[8 + i] * 2 * fl;
            m.view.m[8 + i] = -k.view.m[8 + i];
        }
        m.eye[2] = 2 * fl - k.eye[2];
        for (float* v : {m.right, m.up, m.front}) v[2] = -v[2];
        set(m.size, float(mirror_.w), float(mirror_.h), 1 / float(mirror_.w), 1 / float(mirror_.h));
        m.airK[2] = 1;
        put(shot_.p, &m, sizeof m);
        hallAndAll(mirror_.rtv.p, mirrorDsv_.p, mirror_.w, mirror_.h, false);
        c->OMSetRenderTargets(0, nullptr, nullptr);
        c->GenerateMips(mirror_.srv.p);
    }
    put(shot_.p, &k, sizeof k);
    hallAndAll(many_.rtv.p, dsv_.p, w, h, true);
    if (!pieces.empty() && (!s.bolts.empty() || length(s.gunLight) > 0)) {   // lightning: broken lines that always face you
        std::vector<Vert> a;
        auto quad = [&](Vec3 p, Vec3 q, float wide, Vec3 col) {
            const Vec3 side = normalize(cross(q - p, (p + q) * 0.5f - s.eye)) * wide;
            const Vert v[4] = {{p - side, col, {0, 0}}, {p + side, col, {0, 1}}, {q - side, col, {1, 0}}, {q + side, col, {1, 1}}};
            for (int i : {0, 1, 2, 2, 1, 3}) a.push_back(v[i]);
        };
        for (auto& b : s.bolts) {
            const Vec3 p = muzzle + rotate(gunAxis, b.from) * s.size, q = muzzle + rotate(gunAxis, b.to) * s.size;
            const float len = length(q - p);
            u32 seed = b.seed * 7919 + 13;
            std::vector<Vec3> line{p, q};
            float bend = len * b.rough;
            for (int k2 = 0; k2 < 5; k2++, bend *= 0.55f) {
                std::vector<Vec3> next;
                for (size_t i = 0; i + 1 < line.size(); i++) {
                    next.push_back(line[i]);
                    next.push_back((line[i] + line[i + 1]) * 0.5f + Vec3{chance(seed) - 0.5f, chance(seed) - 0.5f, chance(seed) - 0.5f} * (2 * bend));
                }
                next.push_back(line.back());
                line = std::move(next);
            }
            for (size_t i = 0; i + 1 < line.size(); i++) quad(line[i], line[i + 1], b.wide * s.size, b.colour);
        }
        const u32 bolts = u32(a.size());
        if (length(s.gunLight) > 0) {
            const float z = 9 * s.size;
            const Vec3 g = s.gunLight * 0.05f;
            const Vert v[4] = {{muzzle - r * z + u * z, g, {0, 0}}, {muzzle + r * z + u * z, g, {1, 0}}, {muzzle - r * z - u * z, g, {0, 1}}, {muzzle + r * z - u * z, g, {1, 1}}};
            for (int i : {0, 1, 2, 2, 1, 3}) a.push_back(v[i]);
        }
        stream(air_, airCap_, D3D11_BIND_VERTEX_BUFFER, a.data(), a.size() * sizeof(Vert));
        const UINT st = sizeof(Vert), of = 0;
        c->IASetInputLayout(layout_.p);
        c->IASetVertexBuffers(0, 1, &air_.p, &st, &of);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        c->VSSetShader(vsAir_.p, nullptr, 0);
        c->OMSetBlendState(add_.p, nullptr, ~0u);
        c->OMSetDepthStencilState(look_.p, 0);
        c->PSSetShader(psBolt_.p, nullptr, 0);
        if (bolts) c->Draw(bolts, 0);
        c->PSSetShader(psFlare_.p, nullptr, 0);
        if (a.size() > bolts) c->Draw(UINT(a.size()) - bolts, bolts);
    }
    ID3D11ShaderResourceView* clear[6] = {};
    c->PSSetShaderResources(0, 6, clear);
    pass(psMerge_.p, whole_.rtv.p, w, h, {many_.srv.p}, none);
    // light that spreads in the lens: halved again and again, and back up with a little of each size
    const Target* from = &whole_;
    for (auto& t : chain_) {
        const float d[4] = {1 / float(from->w), 1 / float(from->h), 0, 0};
        pass(psDown_.p, t.rtv.p, t.w, t.h, {from->srv.p}, d);
        from = &t;
    }
    if (hall.on && hall.rays > 0) {
        pass(psRays_.p, rays_.rtv.p, rays_.w, rays_.h, {chain_[1].srv.p}, raysAt);
        c->PSSetShaderResources(2, 1, &rays_.srv.p);
    }
    for (size_t i = chain_.size() - 1; i > 0; i--) {
        const float d[4] = {1 / float(chain_[i].w), 1 / float(chain_[i].h), 1, 1};
        pass(psUp_.p, chain_[i - 1].rtv.p, chain_[i - 1].w, chain_[i - 1].h, {chain_[i].srv.p}, d, add_.p);
    }
    pass(psFilm_.p, to, w, h, {whole_.srv.p, chain_[0].srv.p}, none);
    c->ClearState();
}

void Showroom::buildHall(const Scene::Hall& h) {   // again only when it stands somewhere else
    if (built_.on && built_.at.x == h.at.x && built_.at.y == h.at.y && built_.at.z == h.at.z && built_.turn == h.turn && built_.half == h.half && built_.floor == h.floor) return;
    built_ = h;
    gate_ = buildGate(h.at, h.turn, h.half, h.floor);
    stream(gateVerts_, gateVertCap_, D3D11_BIND_VERTEX_BUFFER, gate_.verts.data(), gate_.verts.size() * sizeof(GateVert));
    stream(gateIdx_, gateIdxCap_, D3D11_BIND_INDEX_BUFFER, gate_.idx.data(), gate_.idx.size() * 4);
}
