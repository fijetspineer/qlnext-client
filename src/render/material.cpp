#include "render/material.h"
#include <windows.h>
#include <objbase.h>
#include <wincodec.h>

// ---- images ------------------------------------------------------------------------------
static bool decodeTga(const Bytes& f, Image& o) {
    if (f.size() < 18) return false;
    int type = f[2], w = f[12] | f[13] << 8, h = f[14] | f[15] << 8, bpp = f[16];
    bool top = f[17] & 0x20;
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || (type != 2 && type != 3 && type != 10 && type != 11)
        || (bpp != 8 && bpp != 24 && bpp != 32))
        return false;
    size_t p = 18 + size_t(f[0]), n = size_t(bpp / 8), count = size_t(w) * size_t(h);
    std::vector<u32> px(count);
    auto get = [&](size_t at) {
        const u8* s = &f[at];
        u8 c[4] = {n == 1 ? s[0] : s[2], n == 1 ? s[0] : s[1], s[0], n == 4 ? s[3] : u8(255)};
        u32 v;
        memcpy(&v, c, 4);
        return v;
    };
    if (type < 8) {
        if (p + count * n > f.size()) return false;
        for (size_t i = 0; i < count; i++) px[i] = get(p + i * n);
    } else
        for (size_t i = 0; i < count;) {
            if (p >= f.size()) return false;
            u8 c = f[p++];
            size_t run = size_t(c & 127) + 1;
            if (c & 128) {
                if (p + n > f.size()) return false;
                u32 v = get(p);
                p += n;
                while (run-- && i < count) px[i++] = v;
            } else {
                if (p + run * n > f.size()) return false;
                while (run-- && i < count) { px[i++] = get(p); p += n; }
            }
        }
    o.w = w;
    o.h = h;
    o.hasAlpha = bpp == 32;
    o.rgba.resize(count * 4);
    for (int y = 0; y < h; y++)
        memcpy(&o.rgba[size_t(y) * size_t(w) * 4], &px[size_t(top ? y : h - 1 - y) * size_t(w)], size_t(w) * 4);
    return true;
}

static IWICImagingFactory* wic() {
    static thread_local IWICImagingFactory* f = nullptr;
    if (!f) {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
    }
    return f;
}

template <class T> struct Com {
    T* p = nullptr;

    ~Com() {
        if (p) p->Release();
    }

    T** operator&() { return &p; }
    T* operator->() { return p; }
};

static bool decodeWic(const Bytes& f, Image& o) {
    auto* w = wic();
    if (!w) return false;
    Com<IWICStream> s;
    Com<IWICBitmapDecoder> d;
    Com<IWICBitmapFrameDecode> fr;
    Com<IWICFormatConverter> c;
    UINT iw = 0, ih = 0;
    if (FAILED(w->CreateStream(&s)) || FAILED(s->InitializeFromMemory(const_cast<BYTE*>(f.data()), DWORD(f.size())))
        || FAILED(w->CreateDecoderFromStream(s.p, nullptr, WICDecodeMetadataCacheOnDemand, &d))
        || FAILED(d->GetFrame(0, &fr)))
        return false;
    WICPixelFormatGUID pf;
    fr->GetPixelFormat(&pf);
    Com<IWICComponentInfo> ci;
    if (SUCCEEDED(w->CreateComponentInfo(pf, &ci))) {
        IWICPixelFormatInfo2* i2 = nullptr;
        if (SUCCEEDED(ci->QueryInterface(IID_PPV_ARGS(&i2)))) {
            BOOL a = FALSE;
            i2->SupportsTransparency(&a);
            o.hasAlpha = a;
            i2->Release();
        }
    }
    if (FAILED(w->CreateFormatConverter(&c))
        || FAILED(c->Initialize(fr.p, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0,
        WICBitmapPaletteTypeCustom)))
        return false;
    c->GetSize(&iw, &ih);
    if (!iw || !ih || iw > 16384 || ih > 16384) return false;
    o.w = int(iw);
    o.h = int(ih);
    o.rgba.resize(size_t(iw) * ih * 4);
    return SUCCEEDED(c->CopyPixels(nullptr, iw * 4, UINT(o.rgba.size()), o.rgba.data()));
}

bool decodeImage(const Bytes& f, std::string_view name, Image& o) {
    // trust content over extension
    if (f.size() > 4 && ((f[0] == 0xff && f[1] == 0xd8) || (f[0] == 0x89 && f[1] == 'P') || (f[0] == 'B' && f[1] == 'M') || (f[0] == 'G' && f[1] == 'I' && f[2] == 'F')
        || (f.size() > 12 && f[0] == 'R' && f[8] == 'W' && f[9] == 'E')))
        return decodeWic(f, o);
    return decodeTga(f, o);
}

std::string resolveImage(const Vfs& fs, std::string_view name) {
    std::string n = lower(name);
    std::replace(n.begin(), n.end(), '\\', '/');
    size_t dot = n.rfind('.'), sl = n.rfind('/');
    std::string stem = dot != n.npos && (sl == n.npos || dot > sl) ? n.substr(0, dot) : n;
    for (const char* e : {".png", ".tga", ".jpg", ".jpeg"}) if (fs.exists(stem + e)) return stem + e;
    return {};
}

bool loadImage(const Vfs& fs, std::string_view name, Image& o) {
    std::string p = resolveImage(fs, name);
    Bytes b;
    return !p.empty() && fs.read(p, b) && decodeImage(b, p, o);
}

bool savePng(const std::string& path, int w, int h, const u8* rgba, bool alpha) {
    auto* f = wic();
    if (!f) return false;
    Com<IWICStream> s;
    Com<IWICBitmapEncoder> e;
    Com<IWICBitmapFrameEncode> fr;
    wchar_t wp[1024];
    if (!MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wp, 1024)) return false;
    if (FAILED(f->CreateStream(&s)) || FAILED(s->InitializeFromFilename(wp, GENERIC_WRITE))
        || FAILED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e))
        || FAILED(e->Initialize(s.p, WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(&fr, nullptr))
        || FAILED(fr->Initialize(nullptr)) || FAILED(fr->SetSize(UINT(w), UINT(h))))
        return false;
    WICPixelFormatGUID pf = alpha ? GUID_WICPixelFormat32bppBGRA : GUID_WICPixelFormat24bppBGR;
    fr->SetPixelFormat(&pf);
    const size_t n = alpha ? 4 : 3;
    Bytes row(size_t(w) * n * size_t(h));
    for (size_t i = 0; i < size_t(w) * size_t(h); i++) {
        row[i * n] = rgba[i * 4 + 2];
        row[i * n + 1] = rgba[i * 4 + 1];
        row[i * n + 2] = rgba[i * 4];
        if (alpha) row[i * n + 3] = rgba[i * 4 + 3];
    }
    return SUCCEEDED(fr->WritePixels(UINT(h), UINT(w) * UINT(n), UINT(row.size()), row.data())) && SUCCEEDED(fr->Commit())
        && SUCCEEDED(e->Commit());
}

// ---- waves -----------------------------------------------------------------------------------
float Wave::eval(double t) const {
    double x = double(phase) + t * double(freq);
    float f = float(x - std::floor(x)), v = 0;
    switch (fn) {
    case WaveFn::None: return base;
    case WaveFn::Sin: v = std::sin(f * 2 * kPi); break;
    case WaveFn::Square: v = f < 0.5f ? 1.0f : -1.0f; break;
    case WaveFn::Triangle: v = f < 0.25f ? f * 4 : f < 0.75f ? 2 - f * 4 : f * 4 - 4; break;
    case WaveFn::Sawtooth: v = f; break;
    case WaveFn::InvSawtooth: v = 1 - f; break;
    case WaveFn::Noise: {
        double y = t * double(freq) * 10 + double(phase);
        u32 h = u32(i64(std::floor(y))) * 2654435761u;
        v = float(h >> 8) / 8388608.0f - 1;
        break;
    }
    }
    return base + amp * v;
}

// ---- scripts ------------------------------------------------------------------------------------
void MaterialLib::loadScripts(const Vfs& fs) {
    auto files = fs.list("scripts/", ".shader");
    std::stable_sort(files.begin(), files.end(), [&](auto& a, auto& b) { return fs.priority(a) > fs.priority(b); });
    for (auto& f : files) {
        if (!read_.insert(f).second) continue;
        const std::string& t = texts_.emplace_back(fs.readText(f));
        Lexer lx(t);
        std::string n, b;
        while (lx.next(n)) {
            if (!lx.next(b)) break;
            if (b != "{") continue;
            const char* s = lx.p;
            lx.skipBlock();
            std::replace(n.begin(), n.end(), '\\', '/');
            // first definition wins, as in the original
            scripts_.try_emplace(lower(n), std::string_view(s, size_t(lx.p - s)));
        }
    }
}

static float num(Lexer& lx, float def = 0) { std::string t; return lx.next(t, true) ? float(atof(t.c_str())) : def; }

static bool parseVec(Lexer& lx, Vec3& v) {
    std::string t;
    if (!lx.next(t, true)) return false;
    if (t == "(") {
        v = {num(lx), num(lx), num(lx)};
        lx.next(t, true);
        return true;
    }
    if (t[0] == '(') t = t.substr(1);
    v.x = float(atof(t.c_str()));
    v.y = num(lx);
    v.z = num(lx);
    return true;
}

static Wave parseWave(Lexer& lx) {
    Wave w;
    std::string t;
    lx.next(t, true);
    t = lower(t);
    w.fn = t == "square" ? WaveFn::Square : t == "triangle" ? WaveFn::Triangle : t == "sawtooth" ? WaveFn::Sawtooth
        : t == "inversesawtooth" ? WaveFn::InvSawtooth : t == "noise" ? WaveFn::Noise : WaveFn::Sin;
    w.base = num(lx);
    w.amp = num(lx);
    w.phase = num(lx);
    w.freq = num(lx);
    return w;
}

static Blend blendOf(const std::string& s) {
    static const std::pair<const char*, Blend> t[] = {
        {"gl_zero", Blend::Zero},
        {"gl_one", Blend::One},
        {"gl_src_color", Blend::SrcColor},
        {"gl_one_minus_src_color", Blend::InvSrcColor},
        {"gl_dst_color", Blend::DstColor},
        {"gl_one_minus_dst_color", Blend::InvDstColor},
        {"gl_src_alpha", Blend::SrcAlpha},
        {"gl_one_minus_src_alpha", Blend::InvSrcAlpha},
        {"gl_dst_alpha", Blend::DstAlpha},
        {"gl_one_minus_dst_alpha", Blend::InvDstAlpha},
        {"gl_src_alpha_saturate", Blend::SrcAlphaSat}
    };
    for (auto& [n, b] : t) if (s == n) return b;
    return Blend::One;
}

bool MaterialLib::parseStage(Lexer& lx, Stage& s) const {
    std::string t, a;
    bool explicitDepth = false;
    while (lx.next(t)) {
        if (t == "}") {
            if (s.blended && !explicitDepth) s.depthWrite = false;
            return true;
        }
        t = lower(t);
        if (t == "map" || t == "clampmap") {
            if (!lx.next(a, true)) continue;
            s.clamp = t == "clampmap";
            s.images.clear();
            std::string l = lower(a);
            if (l == "$lightmap") {
                s.lightmap = true;
                if (s.tcGen == TcGen::Base) s.tcGen = TcGen::Lightmap;
            } else if (l == "$whiteimage" || l == "*white")
                s.white = true;
            else
                s.images.push_back(l);
        } else if (t == "animmap" || t == "clampanimmap" || t == "oneshotanimmap") {
            s.animFreq = num(lx);
            while (lx.next(a, true)) s.images.push_back(lower(a));
        } else if (t == "videomap") {
            lx.next(a, true);
            s.white = true;
        } else if (t == "alphafunc") {
            lx.next(a, true);
            a = lower(a);
            s.alphaTest = a == "gt0" ? AlphaTest::Gt0 : a == "lt128" ? AlphaTest::Lt128 : AlphaTest::Ge128;
        } else if (t == "depthfunc") {
            lx.next(a, true);
            s.depthEqual = iequals(a, "equal");
        } else if (t == "depthwrite") {
            s.depthWrite = true;
            explicitDepth = true;
        } else if (t == "detail")
            s.detail = true;
        else if (t == "blendfunc") {
            lx.next(a, true);
            a = lower(a);
            s.blended = true;
            if (a == "add") {
                s.src = Blend::One;
                s.dst = Blend::One;
            } else if (a == "filter") {
                s.src = Blend::DstColor;
                s.dst = Blend::Zero;
            } else if (a == "blend") {
                s.src = Blend::SrcAlpha;
                s.dst = Blend::InvSrcAlpha;
            } else {
                s.src = blendOf(a);
                lx.next(a, true);
                s.dst = blendOf(lower(a));
            }
            if (s.src == Blend::One && s.dst == Blend::Zero) s.blended = false;
        } else if (t == "rgbgen") {
            lx.next(a, true);
            a = lower(a);
            if (a == "wave") {
                s.rgbGen = RgbGen::Wave;
                s.rgbWave = parseWave(lx);
            } else if (a == "const") {
                s.rgbGen = RgbGen::Const;
                Vec3 c;
                parseVec(lx, c);
                s.color[0] = c.x;
                s.color[1] = c.y;
                s.color[2] = c.z;
            } else if (a == "entity")
                s.rgbGen = RgbGen::Entity;
            else if (a == "oneminusentity")
                s.rgbGen = RgbGen::OneMinusEntity;
            else if (a == "vertex" || a == "exactvertex") {
                s.rgbGen = RgbGen::Vertex;
                if (s.alphaGen == AlphaGen::Identity) s.alphaGen = AlphaGen::Vertex;
            } else if (a == "oneminusvertex")
                s.rgbGen = RgbGen::OneMinusVertex;
            else if (a == "lightingdiffuse")
                s.rgbGen = RgbGen::LightingDiffuse;
        } else if (t == "alphagen") {
            lx.next(a, true);
            a = lower(a);
            if (a == "wave") {
                s.alphaGen = AlphaGen::Wave;
                s.alphaWave = parseWave(lx);
            } else if (a == "const") {
                s.alphaGen = AlphaGen::Const;
                s.color[3] = num(lx);
            } else if (a == "entity")
                s.alphaGen = AlphaGen::Entity;
            else if (a == "oneminusentity")
                s.alphaGen = AlphaGen::OneMinusEntity;
            else if (a == "vertex")
                s.alphaGen = AlphaGen::Vertex;
            else if (a == "oneminusvertex")
                s.alphaGen = AlphaGen::OneMinusVertex;
            else if (a == "lightingspecular")
                s.alphaGen = AlphaGen::LightingSpecular;
            else if (a == "portal") {
                s.alphaGen = AlphaGen::Portal;
                s.color[3] = num(lx, 256);
            } else
                s.alphaGen = AlphaGen::Identity;
        } else if (t == "tcgen" || t == "texgen") {
            lx.next(a, true);
            a = lower(a);
            s.tcGen = a == "environment" ? TcGen::Environment : a == "lightmap" ? TcGen::Lightmap : a == "vector"
                ? TcGen::Vector : TcGen::Base;
            if (s.tcGen == TcGen::Vector) { parseVec(lx, s.tcVec[0]); parseVec(lx, s.tcVec[1]); }
        } else if (t == "tcmod") {
            lx.next(a, true);
            a = lower(a);
            TcMod m{};
            if (a == "scroll") {
                m.type = TcMod::Scroll;
                m.v[0] = num(lx);
                m.v[1] = num(lx);
            } else if (a == "scale") {
                m.type = TcMod::Scale;
                m.v[0] = num(lx, 1);
                m.v[1] = num(lx, 1);
            } else if (a == "rotate") {
                m.type = TcMod::Rotate;
                m.v[0] = num(lx);
            } else if (a == "stretch") {
                m.type = TcMod::Stretch;
                m.wave = parseWave(lx);
            } else if (a == "transform") {
                m.type = TcMod::Transform;
                for (float& f : m.v) f = num(lx);
            } else if (a == "turb") {
                m.type = TcMod::Turb;
                for (int i = 0; i < 4; i++) m.v[i] = num(lx);
            } else if (a == "entitytranslate")
                m.type = TcMod::EntityTranslate;
            else {
                lx.skipLine();
                continue;
            }
            s.tcMods.push_back(m);
        }
        lx.skipLine();
    }
    return false;
}

void MaterialLib::parse(Lexer& lx, Material& m) const {
    std::string t, a;
    while (lx.next(t)) {
        if (t == "}") return;
        if (t == "{") {
            Stage s;
            if (!parseStage(lx, s)) return;
            if (m.stages.size() < 16) m.stages.push_back(std::move(s));
            continue;
        }
        t = lower(t);
        if (t == "cull") {
            lx.next(a, true);
            a = lower(a);
            m.cull = a == "none" || a == "twosided" || a == "disable" ? Cull::None : a.starts_with("back") ? Cull::Back
                : Cull::Front;
        } else if (t == "surfaceparm") {
            lx.next(a, true);
            a = lower(a);
            if (a == "nodraw")
                m.nodraw = true;
            else if (a == "sky")
                m.sky = true;
            else if (a == "fog")
                m.fog = true;
            else if (a == "nolightmap" || a == "pointlight")
                m.noLightmap = true;
        } else if (t == "skyparms") {
            m.sky = true;
            lx.next(a, true);
            if (a != "-") m.skyBox = lower(a);
            if (lx.next(a, true) && a != "-") {
                m.cloudHeight = float(atof(a.c_str()));
                if (m.cloudHeight <= 0) m.cloudHeight = 512;
            }
        } else if (t == "fogparms") {
            m.fog = true;
            parseVec(lx, m.fogColor);
            while (lx.next(a, true)) if (a != ")") { m.fogDepth = float(atof(a.c_str())); break; }
        } else if (t == "polygonoffset")
            m.polygonOffset = true;
        else if (t == "nomipmaps" || t == "nopicmip") {
            m.noPicmip = true;
            if (t == "nomipmaps") m.noMips = true;
        } else if (t == "portal") {
            m.portal = true;
            m.sort = SORT_PORTAL;
        } else if (t == "sort") {
            lx.next(a, true);
            a = lower(a);
            m.sort = a == "portal" ? float(SORT_PORTAL) : a == "sky" ? float(SORT_SKY) : a == "opaque"
                ? float(SORT_OPAQUE) : a == "decal" ? float(SORT_DECAL) : a == "seethrough" ? float(SORT_SEETHROUGH)
                : a == "banner" ? float(SORT_BANNER) : a == "additive" ? float(SORT_ADDITIVE) : a == "nearest"
                ? float(SORT_NEAREST) : a == "underwater" ? float(SORT_UNDERWATER) : float(atof(a.c_str()));
        } else if (t == "deformvertexes") {
            lx.next(a, true);
            a = lower(a);
            Deform d{};
            if (a == "wave") {
                d.type = Deform::Wave;
                float div = num(lx, 100);
                d.spread = div ? 1 / div : 100;
                d.wave = parseWave(lx);
            } else if (a == "normal") {
                d.type = Deform::Normal;
                d.wave.amp = num(lx);
                d.wave.freq = num(lx);
            } else if (a == "bulge") {
                d.type = Deform::Bulge;
                d.move = {num(lx), num(lx), num(lx)};
            } else if (a == "move") {
                d.type = Deform::Move;
                d.move = {num(lx), num(lx), num(lx)};
                d.wave = parseWave(lx);
            } else if (a == "autosprite")
                d.type = Deform::AutoSprite;
            else if (a == "autosprite2")
                d.type = Deform::AutoSprite2;
            else {
                lx.skipLine();
                continue;
            }
            m.deforms.push_back(d);
        }
        lx.skipLine();
    }
}

Material MaterialLib::compile(const Vfs& fs, std::string_view name, Surface kind) const {
    Material m;
    m.name = lower(name);
    size_t dot = m.name.rfind('.'), sl = m.name.rfind('/');
    std::string key = dot != m.name.npos && (sl == m.name.npos || dot > sl) ? m.name.substr(0, dot) : m.name;
    auto it = scripts_.find(key);
    if (it != scripts_.end()) {
        m.defined = true;
        Lexer lx(it->second);
        parse(lx, m);
    }
    if (!m.defined || (m.stages.empty() && !m.sky && !m.nodraw && !m.fog && !resolveImage(fs, key).empty())) {
        Stage s;
        s.images.push_back(key);
        if (kind == Surface::Lightmapped)
            s.lit = true;
        else if (kind == Surface::VertexLit)
            s.rgbGen = RgbGen::Vertex;
        else if (kind == Surface::Model)
            s.rgbGen = RgbGen::LightingDiffuse;
        else {
            s.blended = true;
            s.src = Blend::SrcAlpha;
            s.dst = Blend::InvSrcAlpha;
            s.rgbGen = RgbGen::Vertex;
            s.alphaGen = AlphaGen::Vertex;
            s.depthWrite = false;
            m.cull = Cull::None;
        }
        m.stages.push_back(std::move(s));
    }
    // Vertex-lit surfaces have no lightmap page: their baked light is the vertex colour.
    if (kind != Surface::Lightmapped)
        for (auto& s : m.stages)
            if (s.lightmap) {
                s.lightmap = false;
                s.white = true;
                s.tcGen = TcGen::Base;
                s.rgbGen = kind == Surface::VertexLit ? RgbGen::Vertex : RgbGen::Identity;
            }

    // Fold "lightmap x texture" pairs, in either order, into one draw. This is the bulk of every map.
    auto isFilter = [](const Stage& s) {
        return s.blended && ((s.src == Blend::DstColor && s.dst == Blend::Zero)
            || (s.src == Blend::Zero && s.dst == Blend::SrcColor));
    };
    for (size_t i = 0; i + 1 < m.stages.size(); i++) {
        Stage &a = m.stages[i], &b = m.stages[i + 1];
        if (a.lightmap == b.lightmap || !isFilter(b) || a.lit || b.lit) continue;
        const Stage &lm = a.lightmap ? a : b, &tex = a.lightmap ? b : a;
        if (lm.rgbGen != RgbGen::Identity || !lm.tcMods.empty() || lm.alphaTest != AlphaTest::None || tex.white)
            continue;
        if (a.blended && !(a.src == Blend::One && a.dst == Blend::Zero)) continue;
        if (b.lightmap && a.alphaTest != AlphaTest::None && !b.depthEqual) continue;
        Stage r = tex;
        r.lit = true;
        r.src = a.src;
        r.dst = a.dst;
        r.blended = a.blended;
        r.depthWrite = a.depthWrite;
        r.depthEqual = a.depthEqual;
        r.alphaTest = tex.alphaTest;
        m.stages[i] = std::move(r);
        m.stages.erase(m.stages.begin() + long(i) + 1);
        break;
    }
    if (m.sort == 0) {
        if (m.sky)
            m.sort = SORT_SKY;
        else if (m.polygonOffset)
            m.sort = SORT_DECAL;
        else if (!m.stages.empty() && m.stages[0].blended)
            m.sort = m.stages[0].depthWrite ? 5.0f : 9.0f;
        else
            m.sort = SORT_OPAQUE;
    }
    return m;
}
