// All GPU programs. Compiled to bytecode at build time by tools/hlslc.cpp.
// Colour maths runs in the same space as the original art so every blend mode looks right,
// but in 16-bit float, so bright light rolls off smoothly instead of clipping.
//
// Some programs exist in several versions, compiled with these switches set to 0 or 1 (see tools/hlslc.cpp):
//   DIRECT    the picture is finished right here, instead of in a pass of its own over the whole screen
//   TEXTURED  a map surface that shows its texture; without it the colour comes from the settings alone
//   LIGHTMAP  light from the map's light maps instead of from its corners
//   RELIEF    a surface with a normal map

struct Light {
    float3 pos;
    float radius;
    float3 color;
    float pad;
};

cbuffer Frame : register(b0) {
    float4x4 viewProj;
    float3 eye;
    float time;
    float3 gridOrigin;
    float bumpScale;
    float3 gridInvSize;
    float specScale;
    float3 gridInvDim;
    int numLights;
    float lightScale, fullbright, vertexLight, lightmapBicubic;
    float lightCap, lightPost, whiteWalls, gridWhere;
    float4 wallColor, floorColor, ceilColor;   // rgb, a = how much it replaces the texture
    float4 patColor;   // grid lines: rgb, a = strength
    float4 patParm;   // size, line width, 0 lines 1 crosses 2 dots 3 squares
    float4 worldParm;   // saturation, brightness, how much walls differ by direction
    float4 skyFlat;   // a = 1 replaces the sky by this colour
    float4 fadeColor;   // what the map fades into far away, a = how much
    float4 edgeColor;   // lines on corners
    float4 edgeParm;   // width in pixels, picture size, 1 / fade distance
    float4 finalParm;   // exposure, saturation, contrast, 1 / gamma
    float4 finalMore;   // how much dark parts are lifted
    Light lights[16];
};

cbuffer Obj : register(b1) {
    float4 row0, row1, row2;   // object to world
    float4 entColor;
    float3 ambient;
    float lerpT;
    float3 directed;
    uint ofsNew;
    float3 lightDir;
    uint ofsOld;   // world space
    float4 fogColor;   // a = 1/opaque distance, 0 disables
    float3 fogMin;
    float outline;
    float3 fogMax;
    float objDetail;
    uint ofsUv;
    uint objStyle;
    float objFlash;
    uint objHalo;
};

cbuffer StageCb : register(b2) {
    float4 color;
    float4 tc0, tc1;   // rows of the 2x3 texture matrix
    float4 turb;   // amplitude, phase, enabled
    float4 vec0, vec1;   // tcGen vector
    float4 deformWave;   // base, amp, phase, freq
    float4 deformParm;   // xyz move/bulge, w spread
    uint flags, deformType, waveFn, stagePad;
};
#define F_TCGEN(f) ((f) & 3u)
#define F_LIT 4u
#define F_VCOLOR 8u
#define F_VCOLOR_INV 16u
#define F_VALPHA 32u
#define F_DIFFUSE 64u
#define F_ATEST(f) (((f) >> 7) & 3u)
#define F_LMONLY 512u
#define F_BUMP 1024u
#define F_SPECALPHA 2048u
#define F_ENTCOLOR 4096u
#define F_VALPHA_INV 8192u
#define F_ADDITIVE 16384u
#define F_ADDS 32768u     // lies on the picture as light
#define F_TINTS 65536u   // multiplies what is behind it

Texture2D tex0 : register(t0);
Texture2DArray lightmaps : register(t1);
Texture3D gridDirTex : register(t2);
Texture2D normalTex : register(t3);
SamplerState sWrap : register(s0);
SamplerState sClamp : register(s1);
SamplerState sLinClamp : register(s2);
ByteAddressBuffer modelVerts : register(t4);

// ---- from light to the colour on the screen --------------------------------------------------------------------
static const float3 kLuma = float3(0.299, 0.587, 0.114);

float3 tonemap(float3 c) {   // identity up to 0.75, then a soft shoulder: no clipped lights, no grey wash
    float m = max(c.r, max(c.g, c.b));
    const float k = 0.75;
    [branch] if (m > k) c *= (k + (1 - k) * (1 - exp(-(m - k) / (1 - k) * 0.6))) / m;
    return c;
}

float3 picture(float3 c, float2 at, float4 k, float lift) {   // k: exposure, saturation, contrast, 1 / gamma
    c = tonemap(c * k.x);
    [branch] if (lift > 0) c *= 1 + lift * 1.6 * exp(-6 * dot(c, kLuma));   // dark corners only
    c = saturate(lerp(dot(c, kLuma).xxx, c, k.y));
    c = saturate((c - 0.5) * k.z + 0.5);
    [branch] if (k.w != 1) c = pow(c, k.w);
    // breaks up banding in dark gradients
    return c + (frac(52.9829189 * frac(dot(at, float2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
}

float4 shown(float3 c, float a, float2 at) {   // what a program for the scene returns
#if DIRECT
    if (flags & F_ADDS)
        c = lerp(dot(c, kLuma).xxx, c, finalParm.y) * finalParm.x * finalParm.z;
    else if (!(flags & F_TINTS))
        c = picture(c, at, finalParm, finalMore.x);
#endif
    return float4(c, a);
}

struct VsOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float3 lm : TEXCOORD1;
    float4 col : COLOR0;
    float3 wpos : TEXCOORD2;
    float3 nrm : TEXCOORD3;
};

float waveEval(uint fn, float4 w, float phaseAdd) {
    float x = frac(w.z + phaseAdd + time * w.w), v = 0;
    if (fn == 1)
        v = sin(x * 6.2831853);
    else if (fn == 2)
        v = x < 0.5 ? 1 : -1;
    else if (fn == 3)
        v = x < 0.25 ? x * 4 : x < 0.75 ? 2 - x * 4 : x * 4 - 4;
    else if (fn == 4)
        v = x;
    else if (fn == 5)
        v = 1 - x;
    return w.x + w.y * v;
}

float3 deform(float3 p, float3 n, float2 uv) {
    if (deformType == 1)
        p += n * waveEval(waveFn, deformWave, (p.x + p.y + p.z) * deformParm.w);
    else if (deformType == 2)
        p += n * (sin((uv.x * deformParm.x + time * deformParm.z)) * deformParm.y);
    else if (deformType == 3)
        p += deformParm.xyz * waveEval(waveFn, deformWave, 0);
    return p;
}

float2 texgen(float2 uv, float2 lm, float3 w, float3 n) {
    uint g = F_TCGEN(flags);
    float2 t = uv;
    if (g == 1)
        t = lm;
    else if (g == 2) {
        float3 v = normalize(eye - w);
        float3 r = n * (2 * dot(n, v)) - v;
        t = float2(0.5 + r.y * 0.5, 0.5 - r.z * 0.5);
    } else if (g == 3)
        t = float2(dot(w, vec0.xyz), dot(w, vec1.xyz));
    if (turb.z != 0)
        t += float2(sin(((w.x + w.z) / 1024.0 + turb.y) * 6.2831853), sin((w.y / 1024.0 + turb.y) * 6.2831853))
            * turb.x;
    return float2(dot(float3(t, 1), tc0.xyz), dot(float3(t, 1), tc1.xyz));
}

VsOut finish(float3 p, float3 n, float2 uv, float3 lm, float4 c) {
    VsOut o;
    p = deform(p, n, uv);
    o.wpos = float3(dot(row0, float4(p, 1)), dot(row1, float4(p, 1)), dot(row2, float4(p, 1)));
    o.nrm = normalize(float3(dot(row0.xyz, n), dot(row1.xyz, n), dot(row2.xyz, n)));
    o.wpos += o.nrm * outline;
    o.pos = mul(viewProj, float4(o.wpos, 1));
    o.uv = texgen(uv, lm.xy, o.wpos, o.nrm);
    o.lm = lm;
    o.col = c;
    return o;
}

struct VsWorldIn {
    float3 pos : POSITION;
    float2 uv : TEXCOORD0;
    float3 lm : TEXCOORD1;
    float4 nrm : NORMAL;
    float4 col : COLOR;
};
VsOut VsWorld(VsWorldIn i) { return finish(i.pos, normalize(i.nrm.xyz), i.uv, i.lm, i.col); }

// Models live in one raw buffer: 8 bytes per vertex per frame, then 8 bytes of UV per vertex.
void fetchVert(uint ofs, out float3 p, out float3 n) {
    uint2 d = modelVerts.Load2(ofs);
    p = float3(int(d.x << 16) >> 16, int(d.x) >> 16, int(d.y << 16) >> 16) / 64.0;
    float lng = float((d.y >> 16) & 255) * (6.2831853 / 256.0), lat = float(d.y >> 24) * (6.2831853 / 256.0);
    n = float3(cos(lat) * sin(lng), sin(lat) * sin(lng), cos(lng));
}

VsOut VsModel(uint id : SV_VertexID) {
    float3 p0, n0, p1, n1;
    fetchVert(ofsOld + id * 8, p0, n0);
    fetchVert(ofsNew + id * 8, p1, n1);
    float2 uv = asfloat(modelVerts.Load2(ofsUv + id * 8));
    return finish(lerp(p1, p0, lerpT), normalize(lerp(n1, n0, lerpT)), uv, 0, 1);
}

float4 cubicWeights(float t) {
    float t2 = t * t, t3 = t2 * t;
    return float4(1 - 3 * t + 3 * t2 - t3, 4 - 6 * t2 + 3 * t3, 1 + 3 * t + 3 * t2 - 3 * t3, t3) / 6.0;
}

float3 sampleLightmap(float3 lm) {
    if (lightmapBicubic == 0) return lightmaps.Sample(sLinClamp, lm).rgb;
    float2 p = lm.xy * 128 - 0.5, f = frac(p), b = floor(p);   // four bilinear taps make a B-spline
    float4 wx = cubicWeights(f.x), wy = cubicWeights(f.y);
    float2 gx = float2(wx.x + wx.y, wx.z + wx.w), gy = float2(wy.x + wy.y, wy.z + wy.w);
    float2 hx = float2(wx.y / gx.x - 0.5, wx.w / gx.y + 1.5), hy = float2(wy.y / gy.x - 0.5, wy.w / gy.y + 1.5);
    float3 r = 0;
    [unroll] for (int y = 0; y < 2; y++)
        [unroll] for (int x = 0; x < 2; x++)
            r += lightmaps.SampleLevel(sLinClamp, float3((b + float2(hx[x], hy[y])) / 128.0, lm.z), 0).rgb * gx[x]
                * gy[y];
    return r;
}

float3x3 cotangent(float3 n, float3 p, float2 uv) {
    float3 dp1 = ddx(p), dp2 = ddy(p);
    float2 du1 = ddx(uv), du2 = ddy(uv);
    float3 a = cross(dp2, n), b = cross(n, dp1);
    float3 t = a * du1.x + b * du2.x, bt = a * du1.y + b * du2.y;
    float inv = rsqrt(max(max(dot(t, t), dot(bt, bt)), 1e-12));
    return float3x3(t * inv, bt * inv, n);
}

float fogAmount(float3 w) {
    float3 d = w - eye, inv = 1 / (abs(d) < 1e-4 ? 1e-4 : d);
    float3 a = (fogMin - eye) * inv, b = (fogMax - eye) * inv, lo = min(a, b), hi = max(a, b);
    float t0 = max(max(max(lo.x, lo.y), lo.z), 0), t1 = min(min(min(hi.x, hi.y), hi.z), 1);
    return saturate(max(t1 - t0, 0) * length(d) * fogColor.a);
}

// ---- world styles ----------------------------------------------------------------------------------------
float3 styled(float3 c, float3 n) {   // the colour a surface has before light falls on it
    float4 s = n.z > 0.7 ? floorColor : n.z < -0.7 ? ceilColor : wallColor;
    c = lerp(c, s.rgb, s.a);
    // every direction gets its own brightness, as if the sun stood high to one side
    if (worldParm.z > 0) c *= 1 + worldParm.z * (dot(n, float3(0.42, 0.24, 0.3)) - 0.12);
    return max(lerp(dot(c, float3(0.299, 0.587, 0.114)).xxx, c, worldParm.x), 0) * worldParm.y;
}

// A plain grid on the surfaces, to feel your own speed by. px: size of a pixel in world units, for clean edges at any
// distance.
float3 grid(float3 c, float3 p, float3 n, float px) {
    if (patColor.a <= 0 || (gridWhere > 0 && (gridWhere == 1) != (abs(n.z) > 0.7))) return c;
    float s = patParm.x, w = patParm.y;
    float3 a = abs(n);
    float2 q = a.z >= a.x && a.z >= a.y ? p.xy : a.x > a.y ? p.yz : p.xz, g = abs(frac(q / s + 0.5) - 0.5) * s;
    float soft = max(px, 0.02) * 1.5, l, mean;
    if (patParm.z < 0.5) {   // lines
        l = 1 - smoothstep(w * 0.5, w * 0.5 + soft, min(g.x, g.y));
        mean = w * 2 / s;
    } else if (patParm.z < 1.5) {   // crosses
        float arm = s * 0.11;
        l = (1 - smoothstep(w * 0.5, w * 0.5 + soft, min(g.x, g.y))) * (1 - smoothstep(arm, arm + soft, max(g.x, g.y)));
        mean = w * arm * 4 / (s * s);
    } else if (patParm.z < 2.5) {   // dots
        float r = w * 1.6;
        l = 1 - smoothstep(r, r + soft, length(g));
        mean = 3.14 * r * r / (s * s);
    } else {   // squares, like a chess board
        float2 d = (frac(q / (s * 2)) - 0.5) * s * 2, e = clamp((abs(d) - s * 0.5) / soft + 0.5, 0, 1);
        l = lerp(e.x, 1 - e.x, e.y);
        mean = 0.5;
    }
    // far away: the average, so nothing shimmers
    l = lerp(l, saturate(mean), saturate(px * 3 / s - 0.4));
    return lerp(c, patColor.rgb, saturate(l * patColor.a));
}

// Only the map fades, never a player: the further away, the more they stand out.
float fadeAmount(float3 p) {
    float x = length(p - eye) * edgeParm.w;
    return fadeColor.a * (1 - exp(-x * x));
}

// ---- player materials ---------------------------------------------------------------------------------------
float3 modelStyle(uint s, float3 k, float3 n, float3 v) {
    float ndv = saturate(dot(n, v)), fr = 1 - ndv;
    if (s == 1) return k;   // flat
    if (s == 2) return k * (0.75 + 0.25 * ndv) + (k * 1.4 + 0.25) * fr * fr;   // bright
    if (s >= 4 && s <= 5) {
        float l = dot(n, float3(0.38, 0.26, 0.885)) * 0.5 + 0.5;   // light from above, the same everywhere
        if (s == 4) return k * lerp(0.42, 1.08, l * l * (3 - 2 * l));   // matte
        return k * (l < 0.36 ? 0.5 : l < 0.7 ? 0.78 : 1.06);   // comic: three clean tones
    }
    if (s == 6) return k * (0.1 + 1.5 * smoothstep(0.35, 0.85, fr));   // dark with a bright rim
    // metal
    float3 r = reflect(-v, n);
    float h = r.z * 0.5 + 0.5 + 0.03 * sin(r.x * 9 + r.y * 7);
    float3 e = h < 0.5 ? lerp(float3(0.05, 0.05, 0.07), 0.42, smoothstep(0.05, 0.5, h))
        : lerp(1.15, float3(0.5, 0.6, 0.78), smoothstep(0.5, 0.95, h));
    return (e + pow(saturate(dot(r, normalize(float3(0.4, 0.3, 0.85)))), 50) * 1.4) * lerp(1, k * 1.35, 0.8);
}

float4 PsStage(VsOut i) : SV_Target {
    float4 t = tex0.Sample(sWrap, i.uv);
    float a = t.a;
    if (flags & F_VALPHA)
        a *= i.col.a;
    else if (flags & F_VALPHA_INV)
        a *= 1 - i.col.a;
    a *= color.a;
    uint at = F_ATEST(flags);
    if (at == 1)
        clip(a - 0.004);
    else if (at == 2)
        clip(0.5 - a);
    else if (at == 3)
        clip(a - 0.5);
    float3 n = normalize(i.nrm), c = t.rgb * color.rgb;
    float3 v = normalize(eye - i.wpos);
    float px = length(fwidth(i.wpos)) * 0.6;
    if (objStyle > 0) {
        float3 k = entColor.rgb;
        if (objDetail > 0) k *= lerp(1, clamp(dot(t.rgb, float3(0.3, 0.59, 0.11)) * 2.4 + 0.12, 0, 1.25), objDetail);
        return shown(lerp(modelStyle(objStyle, k, n, v), 1, objFlash), 1, i.pos.xy);
    }

    float3 nb = n;
    float gloss = 0;
    if ((flags & F_BUMP) && bumpScale > 0) {
        float3 m = normalTex.Sample(sWrap, i.uv).xyz;
        gloss = m.z;
        float2 xy = (m.xy * 2 - 1) * bumpScale;
        nb = normalize(mul(float3(xy, sqrt(saturate(1 - dot(xy, xy)))), cotangent(n, i.wpos, i.uv)));
    }
    if (flags & (F_LIT | F_LMONLY)) {
        float3 l = fullbright > 0 ? fullbright.xxx : vertexLight > 0 ? i.col.rgb * lightScale
            : sampleLightmap(i.lm) * lightScale;
        // keep the hue when a light is capped
        float lm = max(l.r, max(l.g, l.b));
        if (lm > lightCap && fullbright == 0) l *= lightCap / lm;
        l *= lightPost;
        if (whiteWalls > 0) c = color.rgb;
        if (flags & F_LIT) c = styled(c, n);
        if ((flags & F_BUMP) && bumpScale > 0 && fullbright == 0) {
            float3 L = normalize(gridDirTex.SampleLevel(sLinClamp,
                ((i.wpos - gridOrigin) * gridInvSize + 0.5) * gridInvDim, 0).xyz * 2 - 1 + n * 0.35);
            l *= clamp(1 + 0.75 * (dot(nb, L) - dot(n, L)), 0.6, 1.4);
            float s = pow(saturate(dot(nb, normalize(L + v))), 32) * gloss * gloss * specScale;
            c += s * l * 0.22;
        }
        for (int k = 0; k < numLights; k++) {
            float3 d = lights[k].pos - i.wpos;
            float q = dot(d, d) / (lights[k].radius * lights[k].radius);
            if (q < 1) {
                float f = 1 - q;
                l += lights[k].color * (f * f) * saturate(dot(nb, normalize(d)) * 0.8 + 0.2);
            }
        }
        c *= l;
        if (flags & F_LIT) {
            c = grid(c, i.wpos, n, px);
            if (fadeColor.a > 0) c = lerp(c, fadeColor.rgb, fadeAmount(i.wpos));
        }
    }
    if (flags & F_DIFFUSE) {
        float3 l = ambient + directed * saturate(dot(n, lightDir));
        for (int k = 0; k < numLights; k++) {
            float3 d = lights[k].pos - i.wpos;
            float q = dot(d, d) / (lights[k].radius * lights[k].radius);
            if (q < 1) l += lights[k].color * ((1 - q) * (1 - q) * 0.6);
        }
        c *= l;
    }
    if (flags & F_VCOLOR)
        c *= i.col.rgb;
    else if (flags & F_VCOLOR_INV)
        c *= 1 - i.col.rgb;
    if (flags & F_SPECALPHA) {
        float3 L = normalize(float3(-960, 1980, 96) - i.wpos);
        float s = saturate(dot(n * (2 * dot(n, L)) - L, v));
        s *= s;
        a = saturate(s * s);
    }
    c = lerp(c, 1, objFlash);
    if (fogColor.a > 0) {
        float f = fogAmount(i.wpos);
        if (flags & F_ADDITIVE)
            c *= 1 - f;
        else
            c = lerp(c, fogColor.rgb, f);
    }
    return shown(c, a, i.pos.xy);
}

// ---- the solid map ------------------------------------------------------------------------------------------------
// Nearly every pixel on the screen is one of these, so they get programs with nothing in them that is not needed.
// Nothing is ever cut out of them either, which lets the card drop hidden pixels before it colours them.
[earlydepthstencil] float4 PsSolid(VsOut i) : SV_Target {
    float3 n = normalize(i.nrm), nb = n, extra = 0;
#if LIGHTMAP
    float3 l = sampleLightmap(i.lm) * lightScale;
#else
    float3 l = i.col.rgb * lightScale;
#endif
    float lm = max(l.r, max(l.g, l.b));   // keep the hue when a light is capped
    if (lm > lightCap) l *= lightCap / lm;
    l *= lightPost;
#if RELIEF
    float3 m = normalTex.Sample(sWrap, i.uv).xyz, v = normalize(eye - i.wpos);
    float2 xy = (m.xy * 2 - 1) * bumpScale;
    nb = normalize(mul(float3(xy, sqrt(saturate(1 - dot(xy, xy)))), cotangent(n, i.wpos, i.uv)));
    float3 L = normalize(gridDirTex.SampleLevel(sLinClamp, ((i.wpos - gridOrigin) * gridInvSize + 0.5) * gridInvDim,
        0).xyz * 2 - 1 + n * 0.35);
    l *= clamp(1 + 0.75 * (dot(nb, L) - dot(n, L)), 0.6, 1.4);
    extra = pow(saturate(dot(nb, normalize(L + v))), 32) * m.z * m.z * specScale * l * 0.22;
#endif
#if TEXTURED
    float3 c = styled(tex0.Sample(sWrap, i.uv).rgb * color.rgb, n) + extra;
#else
    float3 c = styled(color.rgb, n) + extra;
#endif
    for (int k = 0; k < numLights; k++) {
        float3 d = lights[k].pos - i.wpos;
        float q = dot(d, d) / (lights[k].radius * lights[k].radius);
        if (q < 1) l += lights[k].color * ((1 - q) * (1 - q)) * saturate(dot(nb, normalize(d)) * 0.8 + 0.2);
    }
    c *= l;
    [branch] if (patColor.a > 0) c = grid(c, i.wpos, n, length(fwidth(i.wpos)) * 0.6);
    [branch] if (fadeColor.a > 0) c = lerp(c, fadeColor.rgb, fadeAmount(i.wpos));
    [branch] if (fogColor.a > 0) c = lerp(c, fogColor.rgb, fogAmount(i.wpos));
#if DIRECT
    c = picture(c, i.pos.xy, finalParm, finalMore.x);
#endif
    return float4(c, 1);
}

// the visible silhouettes: enemies in red, teammates in green
float4 PsHaloMask(VsOut i) : SV_Target { return float4(objHalo == 1, objHalo == 2, 0, 1); }

// ---- lines on the corners of the map ------------------------------------------------------------------------------
struct Seg {
    float3 a;
    float pad0;
    float3 b;
    float pad1;
};
StructuredBuffer<Seg> segs : register(t5);
struct EdgeOut {
    float4 pos : SV_Position;
    noperspective float side : TEXCOORD0;
    float3 wpos : TEXCOORD1;
};

EdgeOut VsEdge(uint id : SV_VertexID) {   // six corners a line, as wide on the screen near and far
    static const uint corner[6] = {0, 1, 2, 2, 1, 3};
    EdgeOut o;
    Seg s = segs[id / 6];
    uint k = corner[id % 6];
    float4 p0 = mul(viewProj, float4(s.a, 1)), p1 = mul(viewProj, float4(s.b, 1));
    const float n = 3;
    o.pos = float4(0, 0, -1, 1);
    o.side = 0;
    o.wpos = 0;
    if (p0.w < n && p1.w < n) return o;
    if (p0.w < n) {
        float t = (n - p0.w) / (p1.w - p0.w);
        p0 = lerp(p0, p1, t);
        s.a = lerp(s.a, s.b, t);
    } else if (p1.w < n) {
        float t = (n - p1.w) / (p0.w - p1.w);
        p1 = lerp(p1, p0, t);
        s.b = lerp(s.b, s.a, t);
    }
    float2 v = edgeParm.yz * 0.5, d = p1.xy / p1.w * v - p0.xy / p0.w * v;
    float l = length(d), h = edgeParm.x * 0.5 + 1, sg = (k & 2) ? 1 : -1;
    d = l > 1e-3 ? d / l : float2(1, 0);
    bool end = k & 1;
    o.pos = end ? p1 : p0;
    o.pos.xy += (float2(-d.y, d.x) * sg * h + d * (end ? 0.5 : -0.5) * edgeParm.x) / v * o.pos.w;
    o.pos.z *= 1.012;   // nearer than the surfaces it lies on, also where those are seen at a flat angle
    o.side = sg * h;
    o.wpos = end ? s.b : s.a;
    return o;
}

float4 PsEdge(EdgeOut i) : SV_Target {
    float a = saturate(edgeParm.x * 0.5 + 0.5 - abs(i.side)) * edgeColor.a;
    a *= lerp(1, 0.3, saturate(length(i.wpos - eye) / 3500));   // many lines meet far away
    if (fadeColor.a > 0) a *= 1 - fadeAmount(i.wpos);
#if DIRECT
    return float4(picture(edgeColor.rgb, i.pos.xy, finalParm, finalMore.x), a);
#else
    return float4(edgeColor.rgb, a);
#endif
}

// ---- sky: the cloud layer is evaluated per pixel instead of on a coarse dome ------------------------------------
float4 PsSky(VsOut i) : SV_Target {
    if (skyFlat.a > 0) return shown(skyFlat.rgb, 1, i.pos.xy);
    float3 d = normalize(i.wpos - eye);
    const float R = 4096;
    float h = vec0.x, t = -d.z * R + sqrt(max(d.z * d.z * R * R + 2 * R * h + h * h, 0));
    // ray against a sphere of radius R+h
    float3 p = normalize(d * t + float3(0, 0, R));
    float2 uv = acos(clamp(p.xy, -1, 1));
    if (turb.z != 0)
        uv += float2(sin(((i.wpos.x + i.wpos.z) / 1024.0 + turb.y) * 6.2831853),
            sin((i.wpos.y / 1024.0 + turb.y) * 6.2831853)) * turb.x;
    uv = float2(dot(float3(uv, 1), tc0.xyz), dot(float3(uv, 1), tc1.xyz));
    float4 q = tex0.Sample(sWrap, uv) * color;
    return shown(q.rgb, q.a, i.pos.xy);
}

// ---- polys, sprites, beams --------------------------------------------------------------------------------------
struct PolyIn {
    float3 pos : POSITION;
    float2 uv : TEXCOORD0;
    float4 col : COLOR;
};

VsOut VsPoly(PolyIn i) {
    VsOut o;
    o.pos = mul(viewProj, float4(i.pos, 1));
    o.wpos = i.pos;
    o.nrm = float3(0, 0, 1);
    o.uv = float2(dot(float3(i.uv, 1), tc0.xyz), dot(float3(i.uv, 1), tc1.xyz));
    o.lm = 0;
    o.col = i.col;
    return o;
}

// ---- 2D -----------------------------------------------------------------------------------------------------------
// One block for every image, letter, box, line and ring; its four corners are worked out here.
struct UiIn {
    float4 place : PLACE;   // middle and half its size, in pixels
    float4 turn : TURN;   // direction of its long side, then 2 / screen size
    float4 uv : UV;
    float4 shape : SHAPE;
    float4 col : COLOR0;
    float4 col2 : COLOR1;
    float2 misc : MISC;
    uint id : SV_VertexID;
};
struct UiOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float2 loc : TEXCOORD1;
    float4 col : COLOR0;
    float4 col2 : COLOR1;
    nointerpolation float4 shape : TEXCOORD2;
    nointerpolation float2 misc : TEXCOORD3;
};

UiOut VsUi(UiIn i) {
    static const float2 corner[6] = {float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1),
        float2(-1, 1)};
    UiOut o;
    float2 k = corner[i.id], a = k * i.place.zw,
        p = i.place.xy + float2(a.x * i.turn.x - a.y * i.turn.y, a.x * i.turn.y + a.y * i.turn.x);
    o.pos = float4(p.x * i.turn.z - 1, 1 - p.y * i.turn.w, 0, 1);
    o.uv = lerp(i.uv.xy, i.uv.zw, k * 0.5 + 0.5);
    o.loc = a;
    o.col = i.col;
    o.col2 = i.col2;
    o.shape = i.shape;
    o.misc = i.misc;
    return o;
}

float sdBox(float2 p, float2 h, float r) {
    float2 q = abs(p) - h + r;
    return min(max(q.x, q.y), 0) + length(max(q, 0)) - r;
}

float4 PsUi(UiOut i) : SV_Target {
    float mode = i.misc.y, r = i.shape.z, soft = i.misc.x;
    float2 h = i.shape.xy;
    if (mode < 0.5) {   // image, optionally rounded
        float4 t = tex0.Sample(sLinClamp, i.uv) * i.col;
        if (h.x > 0) t.a *= saturate(0.5 - sdBox(i.loc, h, r));
        return t;
    }
    if (mode < 1.5) {   // scalable outlined text
        float4 t = tex0.Sample(sLinClamp, i.uv);
        float w = max(fwidth(t.a) * 0.7, 0.01), body = smoothstep(0.5 - w, 0.5 + w, t.a),
            edge = smoothstep(0.30 - w, 0.30 + w, t.a);
        return float4(i.col.rgb * body, i.col.a * max(body, edge * 0.75));
    }
    if (mode < 2.5) return float4(i.col.rgb, i.col.a * tex0.Load(int3(i.uv, 0)).r);   // pixel-exact text
    if (mode < 5.5) {   // box: 3 vertical, 4 horizontal gradient
        float d = sdBox(i.loc, h, r), t = mode < 3.5 ? i.loc.y / max(h.y, 1) * 0.5 + 0.5
            : i.loc.x / max(h.x, 1) * 0.5 + 0.5;
        float4 c = lerp(i.col, i.col2, saturate(t));
        float a = soft > 0 ? smoothstep(soft, -soft, d) : saturate(0.5 - d);
        if (i.shape.w > 0) a = min(a, saturate(d + i.shape.w + 0.5));
        return float4(c.rgb, c.a * (soft > 0 ? a * a : a));
    }
    // ring: radius, thickness, start, sweep
    float len = length(i.loc), ang = atan2(i.loc.x, -i.loc.y);
    if (ang < 0) ang += 6.2831853;
    float a = saturate(0.5 - (abs(len - h.x) - h.y * 0.5)), rel = fmod(ang - r + 6.2831853, 6.2831853);
    a *= saturate((i.shape.w - rel) * len + 0.5) * saturate(rel * len + 0.5);
    return float4(i.col.rgb, i.col.a * a);
}

// ---- final picture -----------------------------------------------------------------------------------------------
struct FsOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

cbuffer Rects : register(b1) { float4 rects[8]; };   // parts of the screen, 0 to 1

FsOut VsRects(uint id : SV_VertexID) {
    static const float2 corner[6] = {float2(0, 0), float2(1, 0), float2(0, 1), float2(0, 1), float2(1, 0),
        float2(1, 1)};
    FsOut o;
    float4 r = rects[id / 6];
    o.uv = lerp(r.xy, r.zw, corner[id % 6]);
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

Texture2DMS<float2> maskMs : register(t0);

float2 PsMaskResolve(FsOut i) : SV_Target {   // the average of all samples, but only where it is needed
    uint w, h, n;
    maskMs.GetDimensions(w, h, n);
    float2 c = 0;
    for (uint k = 0; k < n; k++) c += maskMs.Load(int2(i.pos.xy), k);
    return c / n;
}

FsOut VsFull(uint id : SV_VertexID) {
    FsOut o;
    o.uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

cbuffer Post : register(b0) {
    float exposure, gammaInv, saturation, bloomAmount;
    float2 texel;
    float contrast, sharpen;
    float4 rimGlow[2], rimLine[2];   // enemies, teammates: colour, and strength or width in pixels
    float lift;
    float3 postPad;
};

Texture2D bloomTex : register(t1);

float4 PsPost(FsOut i) : SV_Target {
    float3 c = tex0.SampleLevel(sLinClamp, i.uv, 0).rgb;
    if (sharpen > 0) {
        float3 s = min(tex0.SampleLevel(sLinClamp, i.uv + float2(texel.x, 0), 0).rgb, 4)
            + min(tex0.SampleLevel(sLinClamp, i.uv - float2(texel.x, 0), 0).rgb, 4)
            + min(tex0.SampleLevel(sLinClamp, i.uv + float2(0, texel.y), 0).rgb, 4)
            + min(tex0.SampleLevel(sLinClamp, i.uv - float2(0, texel.y), 0).rgb, 4);
        c = max(c + (c - s * 0.25) * sharpen, 0);
    }
    if (bloomAmount > 0) c += bloomTex.SampleLevel(sLinClamp, i.uv, 0).rgb * bloomAmount;
    return float4(picture(c, i.pos.xy, float4(exposure, saturation, contrast, gammaInv), lift), 1);
}

float4 PsFinish(FsOut i) : SV_Target {   // the colours are final already: only sharpened, or brought to screen size
    float3 c = tex0.SampleLevel(sLinClamp, i.uv, 0).rgb;
    if (sharpen > 0) {
        // Each of these two reads four pixels at once: the middle and its neighbours on one side. Taking the middle out
        // again leaves all four neighbours, for less than half the reads.
        float3 s = tex0.SampleLevel(sLinClamp, i.uv - texel * 0.5, 0).rgb + tex0.SampleLevel(sLinClamp, i.uv + texel * 0.5,
            0).rgb;
        s = (s * 4 - c * 2) / 6;
        c = saturate(c + (c - s) * sharpen);
    }
    return float4(c, 1);
}

float4 PsBright(FsOut i) : SV_Target {
    float3 c = 0;
    [unroll] for (int k = 0; k < 4; k++)
        c += min(tex0.SampleLevel(sLinClamp, i.uv + texel * float2(k & 1 ? 1 : -1, k & 2 ? 1 : -1), 0).rgb, 8);
    c *= 0.25;
    float m = max(c.r, max(c.g, c.b));
    return float4(c * saturate((m - 0.9) / max(m, 1e-4)), 1);
}

static const float kBlur[5] = {0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216};

float4 PsBlur(FsOut i) : SV_Target {
    float4 c = tex0.SampleLevel(sLinClamp, i.uv, 0) * kBlur[0];
    [unroll] for (int k = 1; k < 5; k++)
        c += (tex0.SampleLevel(sLinClamp, i.uv + texel * k, 0) + tex0.SampleLevel(sLinClamp, i.uv - texel * k, 0))
            * kBlur[k];
    return c;
}

// A soft blur in one direction. texel: one step, sharpen: how many to each side, contrast: how fast the weight falls.
float2 PsSoften(FsOut i) : SV_Target {
    float2 c = tex0.SampleLevel(sLinClamp, i.uv, 0).rg;
    float sum = 1;
    [loop] for (float k = 1; k <= sharpen; k++) {
        float w = exp(-k * k * contrast);
        c += (tex0.SampleLevel(sLinClamp, i.uv + texel * k, 0).rg + tex0.SampleLevel(sLinClamp, i.uv - texel * k, 0).rg)
            * w;
        sum += w * 2;
    }
    return c / sum;
}

// Glow and outline around silhouettes, laid over the picture so they show on white walls too.
float4 PsHalo(FsOut i) : SV_Target {
    float2 g = 0;
    if (rimGlow[0].a + rimGlow[1].a > 0) {
        g = tex0.SampleLevel(sLinClamp, i.uv, 0).rg;
        if (g.x + g.y < 0.002) discard;   // nobody near
    }
    float2 body = bloomTex.SampleLevel(sLinClamp, i.uv, 0).rg;
    float inside = saturate(body.x + body.y);
    float4 o = 0;
    [unroll] for (int k = 0; k < 2; k++) {
        float p = rimGlow[k].a, m = k ? g.y : g.x;
        if (p > 0) {
            float a = (1 - exp(-m * (1.2 + 2.6 * p) * p)) * (1 - 0.88 * inside);
            float3 c = rimGlow[k].rgb;
            o = o * (1 - a) + float4(c * a * (1.1 + 0.35 * p) + m * a * 0.25 * max(c.r, max(c.g, c.b)), a);
        }
    }
    [unroll] for (int j = 0; j < 2; j++) {
        float w = rimLine[j].a, e = 0;
        [branch] if (w > 0 && inside < 0.999) {
            [unroll] for (int q = 0; q < 12; q++) {
                float2 d = float2(cos(q * 0.5235988), sin(q * 0.5235988)) * texel * w;
                float2 m = max(bloomTex.SampleLevel(sLinClamp, i.uv + d, 0).rg,
                    bloomTex.SampleLevel(sLinClamp, i.uv + d * 0.5, 0).rg);
                e = max(e, j ? m.y : m.x);
            }
            e *= 1 - inside;
            o = o * (1 - e) + float4(rimLine[j].rgb * e, e);
        }
    }
#if DIRECT
    o.rgb = lerp(dot(o.rgb, kLuma).xxx, o.rgb, saturation) * exposure * contrast;   // light on top of the picture
#endif
    return o;
}
