// All GPU programs. Compiled to bytecode at build time by tools/hlslc.cpp.
// Colour maths runs in the same space as the original art so every blend mode looks right,
// but in 16-bit float, so bright light rolls off smoothly instead of clipping.
//
// Some programs exist in several versions, compiled with these switches set to 0 or 1 (see tools/hlslc.cpp):
//   DIRECT    the picture is finished right here, instead of in a pass of its own over the whole screen
//   TEXTURED  a map surface that shows its texture; without it the colour comes from the settings alone
//   LIGHTMAP  light from the map's light maps instead of from its corners
//   RELIEF    a surface with a normal map
//   PLAIN     a picture and a colour, without light, fog and holes
//   FAST      no lights that move, no pattern, no fading and no gamma to think of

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
    float4 finalMore;   // how much dark parts are lifted; light maps: factor, most; brightness of black with finalK
    float4 skyParm;   // turned by: cosine, sine; brightness; 1 when there is a sky to look at
    float4 matParm[3];   // walls, floors, ceilings: 1 / size, relief, shine, 1 when a material lies on them
    float4 laidK[12];   // for each of them: what its picture's channels stand for, rgb and shine; the last one: rgb, slice
    float4 laidMore;   // light and exposure in one: factor, most; relief: factor, start
    float4 finalK;   // saturation and contrast in one: what grey adds, by colour, and the factor
    float4 lookRight, lookUp, lookFront;   // to the edges of the picture and straight ahead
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
    uint partA, partB, ofsPart, objPad;   // colours of parts of a body, and where it says which corner belongs to them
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
#define F_ENTCOLOR_INV 131072u
#define F_ENTALPHA 262144u
#define F_ENTALPHA_INV 524288u
#define F_DARKENS 1048576u   // black changes nothing: shadows and burns

struct ObjData {
    float4 row0, row1, row2;
    float4 entColor;
    float3 ambient;
    float lerpT;
    float3 directed;
    uint ofsNew;
    float3 lightDir;
    uint ofsOld;
    float4 fogColor;
    float3 fogMin;
    float outline;
    float3 fogMax;
    float objDetail;
    uint ofsUv;
    uint objStyle;
    float objFlash;
    uint objHalo;
    uint partA, partB, ofsPart, objPad;   // colours of parts of a body, and where it says which corner belongs to them
};

Texture2D tex0 : register(t0);
Texture2DArray lightmaps : register(t1);   // for drawing the ones from PsLightPage, for baking those of the map
Texture3D gridDirTex : register(t2);
Texture2D normalTex : register(t3);
SamplerState sWrap : register(s0);
SamplerState sClamp : register(s1);
SamplerState sLinClamp : register(s2);
ByteAddressBuffer modelVerts : register(t4);
StructuredBuffer<ObjData> objs : register(t6);
TextureCube skyCube : register(t8);
Texture2D matCol[3] : register(t9);   // walls, floors, ceilings
Texture2D matRel[3] : register(t12);
Texture2DArray laidTex : register(t15);   // the same in one picture each, see Scenery::packed
Texture2DArray laidFrom : register(t7);   // where the light comes from, see light_atlas.h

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

float3 pictureFast(float3 c, float2 at, float4 k) {   // lift == 0, gamma == 1
    c = tonemap(c * k.x);
    c = saturate(lerp(dot(c, kLuma).xxx, c, k.y));
    c = saturate((c - 0.5) * k.z + 0.5);
    return c + (frac(52.9829189 * frac(dot(at, float2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
}

// HDR light target stores linear colour scaled by 0.25 in R10G10B10A2_UNORM (range 0..4, 10-bit = 256 steps in 0..1).
// Multiplicative tint stages (F_TINTS: DstColor/Zero) multiply destination directly and stay unscaled.
static const float kHdrScale = 0.25;
static const float kHdrInv = 4.0;

float4 shown(float3 c, float a, float2 at) {   // what a program for the scene returns
#if DIRECT
    if (flags & F_ADDS)
        c = lerp(dot(c, kLuma).xxx, c, finalParm.y) * finalParm.x * finalParm.z;
    else if (!(flags & F_TINTS))
        c = picture(c, at, finalParm, finalMore.x);
#else
    if (!(flags & F_TINTS))
        c *= kHdrScale;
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
    float4 tan : TEXCOORD4;
    float3 gridUv : TEXCOORD5;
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

VsOut finish(float3 p, float3 n, float4 tan, float2 uv, float3 lm, float4 c) {
    VsOut o;
    p = deform(p, n, uv);
    o.wpos = float3(dot(row0, float4(p, 1)), dot(row1, float4(p, 1)), dot(row2, float4(p, 1)));
    o.nrm = normalize(float3(dot(row0.xyz, n), dot(row1.xyz, n), dot(row2.xyz, n)));
    o.wpos += o.nrm * outline;
    o.pos = mul(viewProj, float4(o.wpos, 1));
    o.uv = texgen(uv, lm.xy, o.wpos, o.nrm);
    o.lm = lm;
    o.col = c;
    o.tan = float4(float3(dot(row0.xyz, tan.xyz), dot(row1.xyz, tan.xyz), dot(row2.xyz, tan.xyz)), tan.w);
    o.gridUv = ((o.wpos - gridOrigin) * gridInvSize + 0.5) * gridInvDim;
    return o;
}

struct VsWorldIn {
    float3 pos : POSITION;
    float2 uv : TEXCOORD0;
    float3 lm : TEXCOORD1;
    float4 nrm : NORMAL;
    float4 col : COLOR;
    float4 tan : TANGENT;
};
VsOut VsWorld(VsWorldIn i) { return finish(i.pos, normalize(i.nrm.xyz), i.tan, i.uv, i.lm, i.col); }
VsOut VsWorldStatic(VsWorldIn i) {
    VsOut o;
    o.wpos = i.pos;
    o.nrm = i.nrm.xyz;
    o.pos = mul(viewProj, float4(i.pos, 1));
    float2 t = (flags & 1u) ? i.lm.xy : i.uv;
    o.uv = float2(dot(float3(t, 1), tc0.xyz), dot(float3(t, 1), tc1.xyz));
    o.lm = i.lm;
    o.col = i.col;
    o.tan = i.tan;
    o.gridUv = ((i.pos - gridOrigin) * gridInvSize + 0.5) * gridInvDim;
    return o;
}
float4 VsDepth(float3 pos : POSITION) : SV_Position { return mul(viewProj, float4(pos, 1)); }

// 16-byte pre-baked vertex-lit flat world fast path (Sketch / Candy / Ink: 0 PS lighting/tonemap ALU, 2.75x leaner VB).
struct VsCandyIn {
    float3 pos : POSITION;
    float4 col : COLOR;
};
struct VsCandyOut {
    float4 pos : SV_Position;
    float4 col : COLOR;
};
VsCandyOut VsCandyBaked(VsCandyIn i) {
    VsCandyOut o;
    o.pos = mul(viewProj, float4(i.pos, 1));
    o.col = i.col;
    return o;
}
[earlydepthstencil] float4 PsCandyTrivial(VsCandyOut i) : SV_Target {
    float d = (frac(52.9829189 * frac(dot(i.pos.xy, float2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
    return float4(i.col.rgb + d, 1.0);
}

// Models live in one raw buffer: 8 bytes per vertex per frame (3x i16 pos + 2x i8 octahedral normal), then 8 bytes UV.
void fetchVert(uint ofs, out float3 p, out float3 n) {
    uint2 d = modelVerts.Load2(ofs);
    p = float3(int(d.x << 16) >> 16, int(d.x) >> 16, int(d.y << 16) >> 16) / 64.0;
    float2 e = float2(int(d.y << 8) >> 24, int(d.y) >> 24) / 127.0;
    n = float3(e.x, e.y, 1.0 - abs(e.x) - abs(e.y));
    float t = saturate(-n.z);
    n.xy += (n.xy >= 0 ? -t : t);
    n = normalize(n);
}

struct VsModelOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float3 wpos : TEXCOORD1;
    float3 nrm : TEXCOORD2;
    nointerpolation uint objId : TEXCOORD3;
    float2 part : TEXCOORD4;   // above 0.5: arms or feet, hands
};

float3 bodyColour(ObjData od, float2 part) {
    [branch] if (od.ofsPart == 0) return od.entColor.rgb;
    uint k = part.y > 0.5 ? od.partB : od.partA;
    return part.x > 0.5 || part.y > 0.5 ? float3(k & 255, k >> 8 & 255, k >> 16 & 255) / 255.0 : od.entColor.rgb;
}

VsModelOut VsModel(uint id : SV_VertexID, uint objId : OBJID) {
    ObjData od = objs[objId];
    float3 p0, n0, p1, n1;
    fetchVert(od.ofsOld + id * 8, p0, n0);
    fetchVert(od.ofsNew + id * 8, p1, n1);
    float2 uv = asfloat(modelVerts.Load2(od.ofsUv + id * 8));
    float3 p = lerp(p1, p0, od.lerpT);
    float3 n = normalize(lerp(n1, n0, od.lerpT));
    p = deform(p, n, uv);
    VsModelOut o;
    o.wpos = float3(dot(od.row0, float4(p, 1)), dot(od.row1, float4(p, 1)), dot(od.row2, float4(p, 1)));
    o.nrm = normalize(float3(dot(od.row0.xyz, n), dot(od.row1.xyz, n), dot(od.row2.xyz, n)));
    o.wpos += o.nrm * od.outline;
    o.pos = mul(viewProj, float4(o.wpos, 1));
    o.uv = texgen(uv, 0, o.wpos, o.nrm);
    o.objId = objId;
    o.part = 0;
    [branch] if (od.ofsPart != 0) {
        uint k = modelVerts.Load(od.ofsPart + id * 4);
        o.part = float2(k & 255, k >> 8 & 255) / 255.0;
    }
    return o;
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

// The map's light as it is drawn: smooth and within the limits of the settings. Both are worked out once for the whole map,
// at four times the size, so that here one look is enough.
float3 mapLight(float3 lm) {
    float3 l = lightmaps.SampleLevel(sLinClamp, lm, 0).rgb;
    return l * min(finalMore.y, finalMore.z / max(l.r, max(l.g, l.b)));   // keep the hue when a light is capped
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

// The fog lies over everything alike: map, players, their outlines, shots and the sky.
float fadeAmount(float3 p) {
    float x = length(p - eye) * edgeParm.w;
    return fadeColor.a * (1 - exp(-x * x));
}
float3 fogged(float3 c, float3 p) {   // for one layer of a surface or an effect
    [branch] if (fadeColor.a > 0) {
        float f = fadeAmount(p);
        c = flags & (F_ADDITIVE | F_ADDS | F_DARKENS) ? c * (1 - f) : lerp(c, flags & F_TINTS ? 1 : fadeColor.rgb, f);
    }
    return c;
}
float3 foggedSky(float3 c, float3 d) {   // thick at the horizon, thinner above; d: where you look
    [branch] if (fadeColor.a > 0) {
        float x = 1000 / (max(normalize(d).z, 0) * 2 + 0.4) * edgeParm.w;
        c = lerp(c, fadeColor.rgb, fadeColor.a * (1 - exp(-x * x)));
    }
    return c;
}

// ---- player materials ---------------------------------------------------------------------------------------
float3 turned(float3 d) { return float3(d.x * skyParm.x + d.y * skyParm.y, d.y * skyParm.x - d.x * skyParm.y, d.z); }

float3 mirror(float3 r, float blur) {   // what a shiny thing sees: your sky in front of a plain bright horizon
    float h = r.z * 0.5 + 0.5 + 0.03 * sin(r.x * 9 + r.y * 7);
    float3 e = h < 0.5 ? lerp(float3(0.05, 0.05, 0.07), 0.42, smoothstep(0.05, 0.5, h))
        : lerp(1.15, float3(0.5, 0.6, 0.78), smoothstep(0.5, 0.95, h));
    if (skyParm.w <= 0) return e;
    float3 c = skyCube.SampleLevel(sLinClamp, turned(r), blur).rgb;
    return max(c * 1.2, e * 0.62) + pow(max(c.r, max(c.g, c.b)), 6) * 0.5;   // a black sky must not make a black enemy
}
float3 hueTurn(float3 c, float a) {   // round the grey axis
    const float3 g = 0.57735;
    float s = sin(a), k = cos(a);
    return max(c * k + cross(g, c) * s + g * dot(g, c) * (1 - k), 0);
}
float2 hatchAt(float x, float w) {   // a line as wide as w (0 to 1), smooth, and grey where lines get too small to see
    float f = fwidth(x), l = abs(frac(x) - 0.5) * 2;
    return float2(lerp(smoothstep(1 - w - f * 2, 1 - w + f * 2, l), w, saturate(f * 1.6 - 0.35)), f);
}

// k: your colour, n: normal, f: normal of the whole triangle, v: to the eye, p: place on the model, at: pixel
float3 modelStyle(uint s, float3 k, float3 n, float3 f, float3 v, float3 p, float2 at) {
    const float3 lamp = float3(0.38, 0.26, 0.885);   // light from above, the same everywhere
    float ndv = saturate(dot(n, v)), fr = 1 - ndv, l = dot(n, lamp) * 0.5 + 0.5, soft = l * l * (3 - 2 * l);
    float tone = 0.25 * l + 0.55 * soft + 0.20 * ndv;
    // lines need the size of a pixel, which only works outside of branches
    float2 stripe = hatchAt(p.z / 2.6, 0.42), height = hatchAt(p.z / 3.2 + 0.25, 0.13), up = hatchAt((p.x + p.y) / 2.4 + p.z / 2.4, 0.5),
        down = hatchAt((p.x - p.y) / 2.4 - p.z / 2.4, 0.5);
    float3 r = reflect(-v, n);
    float px = length(fwidth(p));
    [branch] switch (s) {
    case 1: return k;   // flat
    case 2: return k * (0.75 + 0.25 * ndv) + (k * 1.4 + 0.25) * fr * fr;   // bright
    case 4: return k * lerp(0.42, 1.08, soft);   // matte
    case 5: return k * (l < 0.36 ? 0.5 : l < 0.7 ? 0.78 : 1.06);   // comic: three clean tones
    case 6: return k * (0.1 + 1.5 * smoothstep(0.35, 0.85, fr));   // dark with a bright rim
    case 7: {   // gloss: a softbox and a window in the lacquer
        float h = saturate(dot(r, lamp));
        return k * lerp(0.40, 1.0, soft) + smoothstep(0.86, 0.90, h) * 0.62 + pow(h, 9) * 0.12 + pow(fr, 4) * 0.35;
    }
    case 8: return k * lerp(0.46, 0.98, soft) + (k * 0.7 + 0.3) * pow(saturate(dot(r, lamp)), 5) * 0.62 + k * fr * fr * 0.25;   // satin
    case 9: return k * lerp(0.26, 0.62, soft) + (k * 0.8 + 0.2) * pow(fr, 1.7) * (0.45 + 0.75 * l);   // velvet
    case 10: return mirror(r, 0.6) * lerp(1, k * 1.3 + 0.12, 0.45) + k * 0.10 + pow(fr, 4) * 0.25;   // chrome
    case 11: {   // pearl
        float3 c = hueTurn(k, fr * fr * 1.7 + n.z * 0.18);
        return c * lerp(0.62, 1.02, soft) + pow(saturate(dot(r, lamp)), 12) * 0.30 + (c * 0.5 + 0.5) * fr * fr * 0.38;
    }
    case 12: {   // wax
        float w = saturate((dot(n, lamp) + 0.65) / 1.65);
        float3 deep = k * k * 0.85 + k * 0.22;
        return lerp(deep, k * 1.04, w) + k * pow(fr, 2.2) * 0.38 * (1.1 - w) + pow(saturate(dot(r, lamp)), 24) * 0.14;
    }
    case 13: {   // low poly
        float q = dot(f, lamp) * 0.5 + 0.5;
        return k * lerp(0.36, 1.12, q * q * (3 - 2 * q)) + saturate(dot(f, v) - 0.93) * 0.9 * k;
    }
    case 14: {   // halftone
        float2 g = mul(float2x2(0.866, 0.5, -0.5, 0.866), at / (edgeParm.z > 0 ? edgeParm.z / 1440.0 : 1)) / 6.0;
        float d = length(frac(g) - 0.5), w = 0.70 - tone * 0.62;
        return lerp(k * 1.05, k * 0.16, smoothstep(w + 0.09, w - 0.09, d));
    }
    case 15: {   // hatching
        float a = up.x * smoothstep(0.72, 0.56, tone), b = down.x * smoothstep(0.46, 0.32, tone);
        return lerp(k * 1.04, k * 0.13, saturate(max(a, b) * 0.95 + smoothstep(0.55, 0.92, fr) * 0.8));
    }
    case 16: return k * lerp(0.34, 1.10, stripe.x) * lerp(0.72, 1, soft) + k * fr * fr * 0.45;   // scanlines
    case 17: return lerp(k * lerp(0.20, 0.38, soft), k * 1.15, max(height.x, smoothstep(0.62, 0.86, fr)));   // height lines
    case 18: return k * lerp(0.24, 1.05, smoothstep(-0.035, 0.035, n.z - 0.06));   // two-tone
    case 19: return k * lerp(1.12, 0.10, smoothstep(0.42, 0.86, fr));   // core
    case 20: {   // carbon
        float2 q = float2(atan2(p.y, p.x) * 5.1, p.z * 0.85) * 0.9;
        float2 c = floor(q), e = frac(q);
        bool o = fmod(abs(c.x + c.y), 4) < 2;
        float w = lerp((o ? 1.25 : 0.62) * (0.80 + 0.20 * sin((o ? e.x : e.y) * 3.14159)), 0.93, saturate(px * 1.3 - 0.35));
        return k * w * lerp(0.30, 0.80, soft) + smoothstep(0.87, 0.91, saturate(dot(r, lamp))) * 0.42 + pow(fr, 4) * 0.35;
    }
    case 21: {   // crystal
        float3 q = reflect(-v, f), t = refract(-v, f, 0.62);
        float e = 1 - saturate(dot(f, v));
        float3 c = k * (0.30 + 0.95 * frac(dot(f, float3(2.9, 4.7, 3.3)) + 0.2));
        return lerp(c, mirror(t, 3) * (k * 1.2 + 0.1), 0.35) + pow(saturate(dot(q, lamp)), 14) * 0.85 + pow(e, 3) * 0.45;
    }
    case 22: return fr < 0.42 ? lerp(1.0, k * 1.12, smoothstep(0.06, 0.42, fr)) : lerp(k * 1.12, k * 0.16, smoothstep(0.42, 0.95, fr));   // heat
    default: return (mirror(r, 2.2) + pow(saturate(dot(r, normalize(float3(0.4, 0.3, 0.85)))), 50) * 1.4) * lerp(1, k * 1.35, 0.8);   // metal
    }
}

float3 facet(float3 w, float3 v) {   // the normal of the triangle itself
    float3 f = normalize(cross(ddy(w), ddx(w)));
    return dot(f, v) < 0 ? -f : f;
}

// Which outline a player gets. In fog it says how much of the line is left as well: 1 all of it, 0.5 nothing.
float2 rimMask(uint halo, float3 p) {
    float k = 1;
    [branch] if (fadeColor.a > 0) k = 1 - 0.5 * fadeAmount(p);
    return float2(halo == 1, halo == 2) * k;
}

#if MODEL
struct PsModelOut {
    float4 col : SV_Target0;
    float2 mask : SV_Target1;
};

PsModelOut PsStage(VsModelOut i) {
    ObjData od = objs[i.objId];
    float4 t = tex0.Sample(sWrap, i.uv);
    float a = t.a;
    if (flags & F_VALPHA_INV)
        a = 0;
    if (flags & F_ENTALPHA)
        a *= od.entColor.a;
    else if (flags & F_ENTALPHA_INV)
        a *= 1 - od.entColor.a;
    a *= color.a;
    uint at = F_ATEST(flags);
    if (at == 1)
        clip(a - 0.004);
    else if (at == 2)
        clip(0.5 - a);
    else if (at == 3)
        clip(a - 0.5);
    float3 n = normalize(i.nrm);
    float3 v = normalize(eye - i.wpos);
    PsModelOut mo;
    mo.mask = rimMask(od.objHalo, i.wpos);
    if (od.objStyle > 0) {
        float3 k = bodyColour(od, i.part);
        if (od.objDetail > 0) k *= lerp(1, clamp(dot(t.rgb, float3(0.3, 0.59, 0.11)) * 2.4 + 0.12, 0, 1.25), od.objDetail);
        mo.col = shown(fogged(lerp(modelStyle(od.objStyle, k, n, facet(i.wpos, v), v, i.wpos - float3(od.row0.w, od.row1.w, od.row2.w), i.pos.xy), 1, od.objFlash), i.wpos), 1, i.pos.xy);
        return mo;
    }
    float3 c = t.rgb * color.rgb;
    if (flags & F_ENTCOLOR)
        c *= bodyColour(od, i.part);
    else if (flags & F_ENTCOLOR_INV)
        c *= 1 - bodyColour(od, i.part);
    if (flags & F_DIFFUSE) {
        float3 l = od.ambient + od.directed * saturate(dot(n, od.lightDir));
        for (int k = 0; k < numLights; k++) {
            float3 d = lights[k].pos - i.wpos;
            float q = dot(d, d) / (lights[k].radius * lights[k].radius);
            if (q < 1) l += lights[k].color * ((1 - q) * (1 - q) * 0.6);
        }
        c *= l;
    }
    if (flags & F_VCOLOR_INV)
        c = 0;
    if (flags & F_SPECALPHA) {
        float3 L = normalize(float3(-960, 1980, 96) - i.wpos);
        float s = saturate(dot(n * (2 * dot(n, L)) - L, v));
        s *= s;
        a = saturate(s * s);
    }
    c = lerp(c, 1, od.objFlash);
    mo.col = shown(fogged(c, i.wpos), a, i.pos.xy);
    return mo;
}
#elif PLAIN   // most effects, layers of the sky and glows are a picture in a colour and nothing else
float4 PsStage(VsOut i) : SV_Target {
    float4 t = tex0.Sample(sWrap, i.uv);
    t.a *= (flags & F_VALPHA ? i.col.a : flags & F_VALPHA_INV ? 1 - i.col.a : 1) * color.a;
    t.rgb *= (flags & F_VCOLOR ? i.col.rgb : flags & F_VCOLOR_INV ? 1 - i.col.rgb : 1) * color.rgb;
    return shown(fogged(t.rgb, i.wpos), t.a, i.pos.xy);
}
#else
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
        return shown(fogged(lerp(modelStyle(objStyle, k, n, facet(i.wpos, v), v, i.wpos - float3(row0.w, row1.w, row2.w), i.pos.xy), 1, objFlash), i.wpos), 1, i.pos.xy);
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
        float3 l = fullbright > 0 ? fullbright.xxx : i.col.rgb * lightScale;
        // keep the hue when a light is capped
        float lm = max(l.r, max(l.g, l.b));
        if (lm > lightCap && fullbright == 0) l *= lightCap / lm;
        l *= lightPost;
        if (fullbright <= 0 && vertexLight <= 0) l = mapLight(i.lm);
        if (whiteWalls > 0) c = color.rgb;
        if (flags & F_LIT) c = styled(c, n);
        if ((flags & F_BUMP) && bumpScale > 0 && fullbright == 0) {
            float3 L = normalize(gridDirTex.SampleLevel(sLinClamp, i.gridUv, 0).xyz * 2 - 1 + n * 0.35);
            l *= clamp(1 + 0.75 * (dot(nb, L) - dot(n, L)), 0.6, 1.4);
            float sp = saturate(dot(nb, normalize(L + v)));
            sp *= sp; sp *= sp; sp *= sp; sp *= sp; sp *= sp;
            c += sp * gloss * gloss * specScale * l * 0.22;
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
        if (flags & F_LIT) c = grid(c, i.wpos, n, px);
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
    return shown(fogged(c, i.wpos), a, i.pos.xy);
}
#endif

// Lean shader for opaque restyled player models (objStyle > 0, no alphaTest, no diffuse/lights).
struct PsPlayerOut {
    float4 col : SV_Target0;
    float2 mask : SV_Target1;
};

PsPlayerOut PsPlayerStyled(VsModelOut i) {
    ObjData od = objs[i.objId];
    float3 n = normalize(i.nrm), v = normalize(eye - i.wpos), k = bodyColour(od, i.part);
    [branch] if (od.objDetail > 0) {
        float3 t = tex0.Sample(sWrap, i.uv).rgb;
        k *= lerp(1, clamp(dot(t, float3(0.3, 0.59, 0.11)) * 2.4 + 0.12, 0, 1.25), od.objDetail);
    }
    PsPlayerOut mo;
    mo.col = shown(fogged(lerp(modelStyle(od.objStyle, k, n, facet(i.wpos, v), v, i.wpos - float3(od.row0.w, od.row1.w, od.row2.w), i.pos.xy), 1, od.objFlash), i.wpos), 1, i.pos.xy);
    mo.mask = rimMask(od.objHalo, i.wpos);
    return mo;
}

// ---- the solid map ------------------------------------------------------------------------------------------------
// Nearly every pixel on the screen is one of these, so they get programs with nothing in them that is not needed.
// Nothing is ever cut out of them either, which lets the card drop hidden pixels before it colours them.
[earlydepthstencil] float4 PsSolid(VsOut i) : SV_Target {
    float3 n = normalize(i.nrm), nb = n, extra = 0;
#if LIGHTMAP
    float3 l = mapLight(i.lm);
#else
    float3 l = i.col.rgb * lightScale;
    float lm = max(l.r, max(l.g, l.b));   // keep the hue when a light is capped
    if (lm > lightCap) l *= lightCap / lm;
    l *= lightPost;
#endif
#if RELIEF
    float3 m = normalTex.Sample(sWrap, i.uv).xyz, v = normalize(eye - i.wpos);
    float2 xy = (1 - m.xy * 2) * bumpScale;
    float3 T = normalize(i.tan.xyz - n * dot(n, i.tan.xyz));
    float3 B = cross(n, T) * (i.tan.w < 0 ? -1.0 : 1.0);
    nb = normalize(T * xy.x + B * xy.y + n * sqrt(saturate(1 - dot(xy, xy))));
    float3 L = normalize(gridDirTex.SampleLevel(sLinClamp, i.gridUv, 0).xyz * 2 - 1 + n * 0.35);
    l *= clamp(1 + 0.75 * (dot(nb, L) - dot(n, L)), 0.6, 1.4);
    float sp = saturate(dot(nb, normalize(L + v)));
    sp *= sp; sp *= sp; sp *= sp; sp *= sp; sp *= sp;
    extra = sp * m.z * m.z * specScale * l * 0.22;
#endif
#if TEXTURED
    float3 c = styled(tex0.Sample(sWrap, i.uv).rgb * color.rgb, n) + extra;
#else
    float3 c = styled(color.rgb, n) + extra;
#endif
#if !FAST
    for (int k = 0; k < numLights; k++) {
        float3 d = lights[k].pos - i.wpos;
        float q = dot(d, d) / (lights[k].radius * lights[k].radius);
        if (q < 1) l += lights[k].color * ((1 - q) * (1 - q)) * saturate(dot(nb, normalize(d)) * 0.8 + 0.2);
    }
#endif
    c *= l;
#if !FAST
    [branch] if (patColor.a > 0) c = grid(c, i.wpos, n, length(fwidth(i.wpos)) * 0.6);
    [branch] if (fadeColor.a > 0) c = lerp(c, fadeColor.rgb, fadeAmount(i.wpos));
    [branch] if (fogColor.a > 0) c = lerp(c, fogColor.rgb, fogAmount(i.wpos));
#endif
#if DIRECT
#if FAST
    c = pictureFast(c, i.pos.xy, finalParm);
#else
    c = picture(c, i.pos.xy, finalParm, finalMore.x);
#endif
#else
    c *= kHdrScale;
#endif
    return float4(c, 1);
}

// ---- the map in another material ------------------------------------------------------------------------------------
struct Laid { float3 c, n; float gloss; };

Laid laid(int w, float3 p, float3 px, float3 py, float3 n, float4 tint) {
    // walls run along the nearest of eight directions, so a pattern goes round most corners unbroken and bricks stay level
    float3 T = float3(1, 0, 0), B = float3(0, w == 2 ? 1 : -1, 0);
    if (w == 0) {
        float a = round(atan2(n.y, n.x) * 1.2732395) * 0.7853982;
        T = float3(-sin(a), cos(a), 0);
        B = float3(0, 0, -1);
    }
    float s = matParm[w].x;
    float2 uv = float2(dot(p, T), dot(p, B)) * s, dx = float2(dot(px, T), dot(px, B)) * s, dy = float2(dot(py, T), dot(py, B)) * s;
    float4 c, r;
    float3 mean = 0.5;   // only a tint asks for it
    [branch] if (w == 0) { c = matCol[0].SampleGrad(sWrap, uv, dx, dy); r = matRel[0].SampleGrad(sWrap, uv, dx, dy); [branch] if (tint.a > 0) mean = matCol[0].SampleLevel(sLinClamp, uv, 12).rgb; }
    else if (w == 1) { c = matCol[1].SampleGrad(sWrap, uv, dx, dy); r = matRel[1].SampleGrad(sWrap, uv, dx, dy); [branch] if (tint.a > 0) mean = matCol[1].SampleLevel(sLinClamp, uv, 12).rgb; }
    else { c = matCol[2].SampleGrad(sWrap, uv, dx, dy); r = matRel[2].SampleGrad(sWrap, uv, dx, dy); [branch] if (tint.a > 0) mean = matCol[2].SampleLevel(sLinClamp, uv, 12).rgb; }
    float2 xy = (r.xy * 2 - 1) * matParm[w].y;
    Laid o;
    o.c = lerp(c.rgb * 0.50, tint.rgb * dot(c.rgb, kLuma) / max(dot(mean, kLuma), 0.03), tint.a);   // your colour, its pattern
    o.n = normalize(T * xy.x + B * xy.y + n * sqrt(saturate(1 - dot(xy, xy)) + 0.001));
    o.gloss = c.a * matParm[w].z;
    return o;
}

[earlydepthstencil] float4 PsMaterial(VsOut i) : SV_Target {
    float3 n = normalize(i.nrm), v = normalize(eye - i.wpos), px = ddx(i.wpos), py = ddy(i.wpos);
#if LIGHTMAP
    float3 l = mapLight(i.lm);
#else
    float3 l = i.col.rgb * lightScale;
    float lm = max(l.r, max(l.g, l.b));   // keep the hue when a light is capped
    if (lm > lightCap) l *= lightCap / lm;
    l *= lightPost;
#endif
    int w = n.z > 0.7 ? 1 : n.z < -0.7 ? 2 : 0;
    float4 tint = w == 1 ? floorColor : w == 2 ? ceilColor : wallColor;
    Laid m;
    float3 t = tex0.Sample(sWrap, i.uv).rgb * color.rgb;
    [branch] if (matParm[w].w > 0) m = laid(w, i.wpos, px, py, n, tint);
    else { m.c = lerp(t, tint.rgb, tint.a); m.n = n; m.gloss = 0; }
    float3 L = normalize(gridDirTex.SampleLevel(sLinClamp, i.gridUv, 0).xyz * 2 - 1 + n * 0.35);
    l *= clamp(1 + 0.85 * (dot(m.n, L) - dot(n, L)), 0.45, 1.5);
    float3 c = m.c;
    if (worldParm.z > 0) c *= 1 + worldParm.z * (dot(n, float3(0.42, 0.24, 0.3)) - 0.12);
    c = max(lerp(dot(c, kLuma).xxx, c, worldParm.x), 0) * worldParm.y;
    float sp = saturate(dot(m.n, normalize(L + v)));
    sp *= sp; sp *= sp; sp *= sp; sp *= sp; sp *= sp;
    c += sp * m.gloss * m.gloss * 0.09;
#if !FAST
    for (int k = 0; k < numLights; k++) {
        float3 d = lights[k].pos - i.wpos;
        float q = dot(d, d) / (lights[k].radius * lights[k].radius);
        if (q < 1) l += lights[k].color * ((1 - q) * (1 - q)) * saturate(dot(m.n, normalize(d)) * 0.8 + 0.2);
    }
#endif
    c *= l;
#if !FAST
    [branch] if (patColor.a > 0) c = grid(c, i.wpos, n, (length(px) + length(py)) * 0.42);
    [branch] if (fadeColor.a > 0) c = lerp(c, fadeColor.rgb, fadeAmount(i.wpos));
    [branch] if (fogColor.a > 0) c = lerp(c, fogColor.rgb, fogAmount(i.wpos));
#endif
#if DIRECT
#if FAST
    c = pictureFast(c, i.pos.xy, finalParm);
#else
    c = picture(c, i.pos.xy, finalParm, finalMore.x);
#endif
#else
    c *= kHdrScale;
#endif
    return float4(c, 1);
}

// The same with a material everywhere, which is most of the screen in every frame, so it does as little as it can. What a
// whole triangle shares comes from its first corner, colour, shine and relief come out of one picture, and what is fixed
// for the frame (tint, saturation, exposure) is already in laidK.
struct LaidOut {
    float4 pos : SV_Position;
    float3 wpos : WHERE;
    float3 nrm : NORMAL;
    float4 col : COLOR;   // light, and how much surfaces that face this way differ
    nointerpolation float3 across : ACROSS;   // the pattern's directions
    nointerpolation float3 down : DOWN;
    nointerpolation uint w : KIND;   // wall, floor or ceiling
};

void VsLaid(VsWorldIn i, out LaidOut o, out float3 lm : PAGE) {
#if PLACED
    VsOut q = VsWorld(i);
    o.pos = q.pos;
    o.wpos = q.wpos;
    float3 n = q.nrm;
#else
    o.pos = mul(viewProj, float4(i.pos, 1));
    o.wpos = i.pos;
    float3 n = normalize(i.nrm.xyz);
#endif
    o.nrm = n;
    o.w = n.z > 0.7 ? 1 : n.z < -0.7 ? 2 : 0;
    // walls run along the nearest of eight directions, as in laid()
    float a = round(atan2(n.y, n.x) * 1.2732395) * 0.7853982;
    o.across = o.w ? float3(1, 0, 0) : float3(-sin(a), cos(a), 0);
    o.down = o.w ? float3(0, o.w == 2 ? 1 : -1, 0) : float3(0, 0, -1);
    o.col = float4(i.col.rgb, 1 + worldParm.z * (dot(n, float3(0.42, 0.24, 0.3)) - 0.12));
    lm = i.lm;
}

[earlydepthstencil] float4 PsLaid(LaidOut i
#if LIGHTMAP
    , float3 lm : PAGE
#endif
    ) : SV_Target {
    const uint k = i.w * 4;
    float2 uv = float2(dot(i.wpos, i.across), dot(i.wpos, i.down)) * matParm[i.w].x;
    float4 t = laidTex.Sample(sWrap, float3(uv, laidK[k + 3].w));
#if PAIR
    float2 xy = laidTex.Sample(sWrap, float3(uv, laidK[k + 3].w + 1)).xy;
    float4 c = laidK[k] + laidK[k + 1] * t.x + laidK[k + 2] * t.y + float4(laidK[k + 3].rgb, 0) * t.z;
    c.a = laidK[k].w * t.w;
#else
    float2 xy = t.zw;
    float4 c = laidK[k] + laidK[k + 1] * t.x + laidK[k + 2] * t.y;
#endif
    // the light comes from where the map says; what leans towards it gets more of it
    float3 n = i.nrm, L = normalize(gridDirTex.SampleLevel(sLinClamp, ((i.wpos - gridOrigin) * gridInvSize + 0.5) * gridInvDim, 0).xyz * 2 - 1 + n * 0.35);
    xy = (xy * 2 - 1) * matParm[i.w].y;
    float q = dot(xy, xy);
    [branch] if (q > 1) xy /= sqrt(q);   // only with more relief than the picture has
    float up = sqrt(saturate(1 - q) + 0.001);
    float lean = clamp(1 + 0.85 * (xy.x * dot(i.across, L) + xy.y * dot(i.down, L) + (up - 1) * dot(n, L)), 0.45, 1.5);
#if LIGHTMAP
    float3 l = lightmaps.SampleLevel(sLinClamp, lm, 0).rgb;
#else
    float3 l = i.col.rgb;
#endif
    float most = max(l.r, max(l.g, l.b));
#if FAST && DIRECT
    l *= min(laidMore.x, laidMore.y / most) * lean;
#else
    l *= min(finalMore.y, finalMore.z / most) * lean;
#endif
#if GLOSS || !FAST
    float3 N = normalize(i.across * xy.x + i.down * xy.y + n * up);
#endif
    c.rgb *= i.col.a;
#if GLOSS
    float sp = saturate(dot(N, normalize(L + normalize(eye - i.wpos))));
    sp *= sp; sp *= sp; sp *= sp; sp *= sp; sp *= sp;
    c.rgb += sp * c.a * c.a * 0.09;
#endif
#if !FAST
    for (int j = 0; j < numLights; j++) {
        float3 d = lights[j].pos - i.wpos;
        float r = dot(d, d) / (lights[j].radius * lights[j].radius);
        if (r < 1) l += lights[j].color * ((1 - r) * (1 - r)) * saturate(dot(N, normalize(d)) * 0.8 + 0.2);
    }
#endif
    c.rgb *= l;
#if !FAST
    [branch] if (patColor.a > 0) c.rgb = grid(c.rgb, i.wpos, n, (length(ddx(i.wpos)) + length(ddy(i.wpos))) * 0.42);
    [branch] if (fadeColor.a > 0) c.rgb = lerp(c.rgb, fadeColor.rgb, fadeAmount(i.wpos));
    [branch] if (fogColor.a > 0) c.rgb = lerp(c.rgb, fogColor.rgb, fogAmount(i.wpos));
#endif
#if DIRECT && FAST
    c.rgb = pictureFast(c.rgb, i.pos.xy, float4(1, finalParm.yzw));   // the exposure is in it already
#elif DIRECT
    c.rgb = picture(c.rgb, i.pos.xy, finalParm, finalMore.x);
#else
    c.rgb *= kHdrScale;
#endif
    return float4(c.rgb, 1);
}

// And once more for all that never moves, while nothing else lights it. The light on every place and where it comes from were
// painted beforehand, each piece of the map in its own corner of a few pages (light_atlas.h), so three looks are enough.
struct LaidStillIn {
    float3 pos : POSITION;
    float2 at : AT;
    uint4 info : INFO;   // page, facing
    float4 col : COLOR;
    float4 nrm : NORMAL;
};
struct LaidStillOut {
    float4 pos : SV_Position;
    float2 uv : UV;   // in the pattern
    centroid float2 at : AT;   // on the page. Never from outside of the triangle: there is another piece's light
    nointerpolation uint2 on : ON;   // wall, floor or ceiling; page
    float shade : SHADE;   // how much surfaces that face this way differ
#if !LIGHTMAP
    float3 col : COLOR;
#endif
#if GLOSS
    float3 v : VIEW;   // to the eye, as steps along the pattern, down it and off the wall
    float2 skew : SKEW;   // how far the wall is from standing square on its pattern
#endif
};

void facingAxes(uint f, out float3 across, out float3 down) {
    float s, c;
    sincos(f * 0.7853982, s, c);
    across = f < 8 ? float3(-s, c, 0) : float3(1, 0, 0);
    down = f < 8 ? float3(0, 0, -1) : float3(0, f == 9 ? 1 : -1, 0);
}

LaidStillOut VsLaidStill(LaidStillIn i) {
    LaidStillOut o;
    float3 n = normalize(i.nrm.xyz), across, down;
    facingAxes(i.info.y, across, down);
    o.pos = mul(viewProj, float4(i.pos, 1));
    o.on = uint2(i.info.y < 8 ? 0 : i.info.y - 7, i.info.x);
    o.uv = float2(dot(i.pos, across), dot(i.pos, down)) * matParm[o.on.x].x;
    o.at = i.at;
    o.shade = 1 + worldParm.z * (dot(n, float3(0.42, 0.24, 0.3)) - 0.12);
#if !LIGHTMAP
    o.col = i.col.rgb;
#endif
#if GLOSS
    float3 v = eye - i.pos;
    o.skew = float2(dot(across, n), dot(down, n));
    float k = (dot(n, v) - dot(across, v) * o.skew.x - dot(down, v) * o.skew.y) / (1 - dot(o.skew, o.skew));
    o.v = float3(dot(across, v) - k * o.skew.x, dot(down, v) - k * o.skew.y, k);
#endif
    return o;
}

[earlydepthstencil] float4 PsLaidStill(LaidStillOut i) : SV_Target {
    const uint k = i.on.x * 4;
    float4 t = laidTex.Sample(sWrap, float3(i.uv, laidK[k + 3].w));
#if PAIR
    float2 xy = laidTex.Sample(sWrap, float3(i.uv, laidK[k + 3].w + 1)).xy;
    float3 c = laidK[k].rgb + laidK[k + 1].rgb * t.x + laidK[k + 2].rgb * t.y + laidK[k + 3].rgb * t.z;
    float gloss = laidK[k].w * t.w;
#else
    float2 xy = t.zw;
    float3 c = laidK[k].rgb + laidK[k + 1].rgb * t.x + laidK[k + 2].rgb * t.y;
    float gloss = laidK[k].w + laidK[k + 1].w * t.x + laidK[k + 2].w * t.y;
#endif
    float3 L = laidFrom.SampleLevel(sLinClamp, float3(i.at, i.on.y), 0).xyz;
    xy = xy * laidMore.z + laidMore.w;
    float q = dot(xy, xy);
#if DEEP
    [branch] if (q > 1) xy /= sqrt(q);
#endif
    float up = sqrt(saturate(1 - q) + 0.001);
    float lean = xy.x * L.x + xy.y * L.y + up * L.z;
#if GLOSS   // the same angles as with vectors in the world, in steps of the pattern
    float3 v = float3(i.v.x + i.v.z * i.skew.x, i.v.y + i.v.z * i.skew.y, dot(i.v.xy, i.skew) + i.v.z);
    float r = rsqrt(dot(i.v, v));
    float3 n = float3(xy, up);
    float sp = saturate((lean + dot(n, v) * r) * rsqrt((dot(n, n) + 2 * up * dot(xy, i.skew)) * (2 + 2 * r * dot(i.v, L))));
    sp *= sp; sp *= sp; sp *= sp; sp *= sp; sp *= sp;
    c = c * i.shade + sp * gloss * gloss * 0.09;
    i.shade = 1;
#endif
#if LIGHTMAP
    float3 l = lightmaps.SampleLevel(sLinClamp, float3(i.at, i.on.y), 0).rgb;
#else
    float3 l = i.col;
#endif
    c *= l * (min(laidMore.x, laidMore.y / max(l.r, max(l.g, l.b))) * i.shade * clamp(1 + 0.85 * (lean - L.z), 0.45, 1.5));
    c = tonemap(c);
    c = saturate(c * finalK.w + (dot(c, finalK.xyz) + finalMore.w));
    return float4(c + (frac(52.9829189 * frac(dot(i.pos.xy, float2(0.06711056, 0.00583715)))) - 0.5) / 255.0, 1);
}

// Paints a page of that. Straight lines between points have to follow a curve, see PsLightPage.
struct LightBake {
    float4 pos : SV_Position;
    float3 wpos : WHERE;
    float3 nrm : NORMAL;
    float3 lm : PAGE;
    nointerpolation uint facing : FACING;
};
LightBake VsLightBake(float2 at : POSITION, float3 pos : WHERE, float3 nrm : NORMAL, float3 lm : PAGE, uint facing : FACING) {
    LightBake o;
    o.pos = float4(at.x / 512 - 1, 1 - at.y / 512, 0.5, 1);
    o.wpos = pos;
    o.nrm = nrm;
    o.lm = lm;
    o.facing = facing;
    return o;
}
void PsLightBake(LightBake i, out float4 light : SV_Target0, out float4 from : SV_Target1) {
    float3 dx = float3(ddx(i.lm.xy), 0), dy = float3(ddy(i.lm.xy), 0), across, down;
    light = float4(saturate(sampleLightmap(i.lm) * 1.25 - (sampleLightmap(i.lm + dx) + sampleLightmap(i.lm - dx) + sampleLightmap(i.lm + dy)
        + sampleLightmap(i.lm - dy)) * 0.0625), 1);
    facingAxes(i.facing, across, down);
    float3 L = normalize(gridDirTex.SampleLevel(sLinClamp, ((i.wpos - gridOrigin) * gridInvSize + 0.5) * gridInvDim, 0).xyz * 2 - 1 + i.nrm * 0.35);
    from = float4(dot(across, L), dot(down, L), dot(i.nrm, L), 0);
}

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

EdgeOut VsEdge(uint id : SV_VertexID) {   // four indexed corners a line, as wide on the screen near and far
    EdgeOut o;
    Seg s = segs[id >> 2];
    uint k = id & 3u;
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
    float d = (frac(52.9829189 * frac(dot(i.pos.xy, float2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
    return float4(edgeColor.rgb + d, a);
#else
    return float4(edgeColor.rgb * kHdrScale, a);
#endif
}

// ---- sky: the cloud layer is evaluated per pixel instead of on a coarse dome ------------------------------------
float4 PsSky(VsOut i) : SV_Target {
    float3 d = normalize(i.wpos - eye);
    if (skyFlat.a > 0) return shown(foggedSky(skyFlat.rgb, d), 1, i.pos.xy);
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
    [branch] if (fadeColor.a > 0) q.rgb = flags & (F_ADDITIVE | F_ADDS) ? foggedSky(q.rgb, d) - foggedSky(0, d) : foggedSky(q.rgb, d);
    return shown(q.rgb, q.a, i.pos.xy);
}

float4 shownSky(float3 c, float2 at) {
#if DIRECT
    return float4(picture(c, at, finalParm, finalMore.x), 1);
#else
    return float4(c * kHdrScale, 1);
#endif
}

// One pass over whatever the map leaves open, at the far end of the depth buffer: the sky or its one colour. Holes in a map
// and the empty space around it get it too, instead of what was there in earlier pictures.
float4 PsSkyView(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
    float3 look = lookFront.xyz + lookRight.xyz * (uv.x * 2 - 1) - lookUp.xyz * (uv.y * 2 - 1);
    [branch] if (skyParm.w <= 0 || skyFlat.a > 0) {
#if !FAST
        [branch] if (fadeColor.a > 0) return shownSky(foggedSky(skyFlat.rgb, look), pos.xy);
#endif
#if DIRECT
        float d = (frac(52.9829189 * frac(dot(pos.xy, float2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
        return float4(skyFlat.rgb + d, 1);
#else
        return float4(skyFlat.rgb * kHdrScale, 1);
#endif
    }
    float3 c = skyCube.Sample(sLinClamp, turned(look)).rgb * skyParm.z;
    float m = max(c.r, max(c.g, c.b));
    [branch] if (m > 0.75) c *= (0.75 - 0.41667 * log(1 - (min(m, 0.985) - 0.75) * 4)) / m;   // undoes the soft shoulder of tonemap()
#if !FAST
    c = foggedSky(c, look);
#endif
#if FAST && DIRECT
    return float4(pictureFast(c, pos.xy, finalParm), 1);
#elif DIRECT
    return float4(picture(c, pos.xy, finalParm, finalMore.x), 1);
#else
    return float4(c * kHdrScale, 1);
#endif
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
    o.tan = float4(1, 0, 0, 1);
    o.gridUv = 0;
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
    float4 more : MORE;   // how much of which corners is cut off, over how much it fades out to the right, how much of it is there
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
    nointerpolation float4 more : TEXCOORD4;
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
    o.more = i.more;
    return o;
}

float sdBox(float2 p, float2 h, float r) {
    float2 q = abs(p) - h + r;
    return min(max(q.x, q.y), 0) + length(max(q, 0)) - r;
}
float sdPlate(float2 p, float2 h, float r, float2 k) {   // k: size of the cut, corners as bits, clockwise from the top left
    float d = sdBox(p, h, r);
    [branch] if (k.x > 0) {
        uint m = uint(k.y + 0.5);
        float4 c = float4(-p.x - p.y, p.x - p.y, p.x + p.y, p.y - p.x) - (h.x + h.y - k.x);
        if (m & 1) d = max(d, c.x * 0.7071);
        if (m & 2) d = max(d, c.y * 0.7071);
        if (m & 4) d = max(d, c.z * 0.7071);
        if (m & 8) d = max(d, c.w * 0.7071);
    }
    return d;
}
float ditherAt(float2 p) { return (frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))) - 0.5) / 255; }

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
    [branch] if (mode < 5.5) {   // box: 3 vertical, 4 horizontal gradient
        if (i.more.w != 0) i.loc.x += i.more.w * i.loc.y / (2 * h.y);   // leans: its top is this far to the right of its bottom
        float d = r < 0 ? max(sdBox(i.loc, h, 0), dot(i.loc - float2(h.x + r, -h.y), float2(2 * h.y, r)) / length(float2(2 * h.y, r)))   // right end cut
            : sdPlate(i.loc, h, r, i.more.xy), t = mode < 3.5 ? i.loc.y / max(h.y, 1) * 0.5 + 0.5
            : i.loc.x / max(h.x, 1) * 0.5 + 0.5;
        float4 c = lerp(i.col, i.col2, saturate(t));
        float a = soft > 0 ? smoothstep(soft, -soft, d) : saturate(0.5 - d);
        if (i.shape.w > 0) a = min(a, saturate(d + i.shape.w + 0.5));
        if (soft > 0) a *= a;
        [branch] if (i.more.z != 0) { float q = saturate((h.x - i.loc.x * sign(i.more.z)) / abs(i.more.z)); a *= q * q * (3 - 2 * q); }
        return float4(c.rgb + (any(i.col != i.col2) ? ditherAt(i.pos.xy) : 0), c.a * a);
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

cbuffer Rects : register(b1) { float4 rects[32]; };   // parts of the screen, 0 to 1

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

float2 PsMaskResolve(FsOut i) : SV_Target {   // resolves only inside tight player rects instead of the whole screen
    int2 p = int2(i.pos.xy);
    uint w, h, n;
    maskMs.GetDimensions(w, h, n);
    [branch] if (n == 4)
        return (maskMs.Load(p, 0) + maskMs.Load(p, 1) + maskMs.Load(p, 2) + maskMs.Load(p, 3)) * 0.25;
    float2 c = 0;
    for (uint k = 0; k < n; k++) c += maskMs.Load(p, k);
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
    float4 rimLine[2];   // enemies, teammates: colour and width in pixels
    float lift;
    float inFog;   // the mask tells how much fog lies over the outlines, see rimMask
    float2 postPad;
};

Texture2D bloomTex : register(t1);
Texture2DMS<float4, 4> lightMs : register(t0);

float4 PsPost(FsOut i) : SV_Target {
    float3 c = tex0.SampleLevel(sLinClamp, i.uv, 0).rgb * kHdrInv;
    if (sharpen > 0) {
        float3 s = tex0.SampleLevel(sLinClamp, i.uv + float2(texel.x, 0), 0).rgb
            + tex0.SampleLevel(sLinClamp, i.uv - float2(texel.x, 0), 0).rgb
            + tex0.SampleLevel(sLinClamp, i.uv + float2(0, texel.y), 0).rgb
            + tex0.SampleLevel(sLinClamp, i.uv - float2(0, texel.y), 0).rgb;
        c = max(c + (c - s * (0.25 * kHdrInv)) * sharpen, 0);
    }
    if (bloomAmount > 0) c += bloomTex.SampleLevel(sLinClamp, i.uv, 0).rgb * bloomAmount;
    return float4(picture(c, i.pos.xy, float4(exposure, saturation, contrast, gammaInv), lift), 1);
}

// Inline 4x MSAA resolve + bloom + tonemap directly from msLight (0.25 * kHdrInv == 1.0).
float4 PsPostMs(FsOut i) : SV_Target {
    int2 p = int2(i.pos.xy);
    float3 c = lightMs.Load(p, 0).rgb + lightMs.Load(p, 1).rgb + lightMs.Load(p, 2).rgb + lightMs.Load(p, 3).rgb;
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
        c += tex0.SampleLevel(sLinClamp, i.uv + texel * float2(k & 1 ? 1 : -1, k & 2 ? 1 : -1), 0).rgb;
    c *= 0.25 * kHdrInv;
    float m = max(c.r, max(c.g, c.b));
    return float4(c * saturate((m - 0.9) / max(m, 1e-4)), 1);
}

// Quarter-res bright pass directly from 4x msLight: 4 loads across the 4x4 block covering all 4 MSAA sample positions.
float4 PsBrightMs(FsOut i) : SV_Target {
    int2 base = int2(i.pos.xy) * 4;
    float3 c = lightMs.Load(base + int2(0, 0), 0).rgb + lightMs.Load(base + int2(2, 0), 1).rgb
        + lightMs.Load(base + int2(0, 2), 2).rgb + lightMs.Load(base + int2(2, 2), 3).rgb;
    float m = max(c.r, max(c.g, c.b));
    return float4(c * saturate((m - 0.9) / max(m, 1e-4)), 1);
}

// Exact bilinear-paired 9-tap Gaussian: adjacent pairs (1,2) and (3,4) collapse into one linear tap each (5 taps total).
float4 PsBlur(FsOut i) : SV_Target {
    float4 c = tex0.SampleLevel(sLinClamp, i.uv, 0) * 0.22702703;
    c += (tex0.SampleLevel(sLinClamp, i.uv + texel * 1.38461538, 0)
        + tex0.SampleLevel(sLinClamp, i.uv - texel * 1.38461538, 0)) * 0.31621622;
    c += (tex0.SampleLevel(sLinClamp, i.uv + texel * 3.23076923, 0)
        + tex0.SampleLevel(sLinClamp, i.uv - texel * 3.23076923, 0)) * 0.07027027;
    return c;
}

// Crisp pixel-exact outlines around visible player silhouettes, laid over the picture so they show on white walls too.
static const float2 kDir8[8] = {
    float2(1, 0), float2(0.70710678, 0.70710678), float2(0, 1), float2(-0.70710678, 0.70710678),
    float2(-1, 0), float2(-0.70710678, -0.70710678), float2(0, -1), float2(0.70710678, -0.70710678)
};
static const float2 kDir4[4] = {
    float2(0.92387953, 0.38268343), float2(-0.38268343, 0.92387953),
    float2(-0.92387953, -0.38268343), float2(0.38268343, -0.92387953)
};
static const float2 kDir12[12] = {
    float2(1, 0), float2(0.8660254, 0.5), float2(0.5, 0.8660254), float2(0, 1),
    float2(-0.5, 0.8660254), float2(-0.8660254, 0.5), float2(-1, 0), float2(-0.8660254, -0.5),
    float2(-0.5, -0.8660254), float2(0, -1), float2(0.5, -0.8660254), float2(0.8660254, -0.5)
};

float dilate1(float2 uv, float w, uint ch) {
    float2 s = texel * w;
    float e = 0;
    [branch] if (w <= 3.5) {
        [unroll] for (int q = 0; q < 8; q++) {
            float2 m = tex0.SampleLevel(sLinClamp, uv + kDir8[q] * s, 0).rg;
            e = max(e, ch ? m.y : m.x);
        }
        [branch] if (w > 2.0 && e < 0.999) {
            float2 hs = s * 0.5;
            [unroll] for (int q = 0; q < 4; q++) {
                float2 m = tex0.SampleLevel(sLinClamp, uv + kDir4[q] * hs, 0).rg;
                e = max(e, ch ? m.y : m.x);
            }
        }
    } else {
        [unroll] for (int q = 0; q < 12; q++) {
            float2 m = tex0.SampleLevel(sLinClamp, uv + kDir12[q] * s, 0).rg;
            e = max(e, ch ? m.y : m.x);
        }
        [branch] if (e < 0.999) {
            float2 hs = s * 0.5;
            [unroll] for (int q = 0; q < 6; q++) {
                float2 m = tex0.SampleLevel(sLinClamp, uv + kDir12[q * 2 + 1] * hs, 0).rg;
                e = max(e, ch ? m.y : m.x);
            }
        }
    }
    return e;
}

float2 dilate2(float2 uv, float w) {
    float2 s = texel * w;
    float2 e = 0;
    [branch] if (w <= 3.5) {
        [unroll] for (int q = 0; q < 8; q++)
            e = max(e, tex0.SampleLevel(sLinClamp, uv + kDir8[q] * s, 0).rg);
        [branch] if (w > 2.0 && min(e.x, e.y) < 0.999) {
            float2 hs = s * 0.5;
            [unroll] for (int q = 0; q < 4; q++)
                e = max(e, tex0.SampleLevel(sLinClamp, uv + kDir4[q] * hs, 0).rg);
        }
    } else {
        [unroll] for (int q = 0; q < 12; q++)
            e = max(e, tex0.SampleLevel(sLinClamp, uv + kDir12[q] * s, 0).rg);
        [branch] if (min(e.x, e.y) < 0.999) {
            float2 hs = s * 0.5;
            [unroll] for (int q = 0; q < 6; q++)
                e = max(e, tex0.SampleLevel(sLinClamp, uv + kDir12[q * 2 + 1] * hs, 0).rg);
        }
    }
    return e;
}

float4 lined(float4 o) {
#if DIRECT
    o.rgb = lerp(dot(o.rgb, kLuma).xxx, o.rgb, saturation) * exposure * contrast;
#else
    o.rgb *= kHdrScale;
#endif
    return o;
}

float4 PsOutline(FsOut i) : SV_Target {
#if BOTH
    float2 body = tex0.Load(int3(i.pos.xy, 0)).rg;
    [branch] if (inFog > 0) {
        float4 o = 0;
        float2 most = max(float2(dilate1(i.uv, rimLine[0].a, 0), dilate1(i.uv, rimLine[1].a, 1)), body), part = body / max(most, 0.01);
        float2 e = saturate(most * 2 - 1) * (1 - saturate(part.x + part.y)) * (most > 0.5);
        o = float4(rimLine[0].rgb * e.x, e.x);
        o = o * (1 - e.y) + float4(rimLine[1].rgb * e.y, e.y);
        if (o.a <= 0.001) discard;
        return lined(o);
    }
    float inside = saturate(body.x + body.y);
    if (inside >= 0.999) discard;
    float4 o = 0;
    [branch] if (rimLine[0].a == rimLine[1].a) {
        float2 e = dilate2(i.uv, rimLine[0].a) * (1 - inside);
        if (e.x + e.y <= 0.001) discard;
        o = float4(rimLine[0].rgb * e.x, e.x);
        o = o * (1 - e.y) + float4(rimLine[1].rgb * e.y, e.y);
    } else {
        [unroll] for (int j = 0; j < 2; j++) {
            float e = dilate1(i.uv, rimLine[j].a, j) * (1 - inside);
            o = o * (1 - e) + float4(rimLine[j].rgb * e, e);
        }
        if (o.a <= 0.001) discard;
    }
#else
    float inside = tex0.Load(int3(i.pos.xy, 0)).r;
    [branch] if (inFog > 0) {
        float most = max(dilate1(i.uv, rimLine[0].a, 0), inside), k = saturate(most * 2 - 1) * (1 - saturate(inside / max(most, 0.01)));
        if (k <= 0.001) discard;
        return lined(float4(rimLine[0].rgb * k, k));
    }
    if (inside >= 0.999) discard;
    float e = dilate1(i.uv, rimLine[0].a, 0) * (1 - inside);
    if (e <= 0.001) discard;
    float4 o = float4(rimLine[0].rgb * e, e);
#endif
    return lined(o);
}

// ---- GPU-Baked Static Mega-Atlas (1-draw, 1-fetch Textured + Bump + Bicubic Lightmap world!) ---------------------
VsOut VsMegaBake(VsWorldIn i) {
    VsOut o;
    o.wpos = i.pos;
    o.nrm = normalize(i.nrm.xyz);
    o.pos = float4(i.lm.x * 2.0 - 1.0, 1.0 - i.lm.y * 2.0, 0.5, 1.0);
    float2 t = (flags & 1u) ? i.lm.xy : i.uv;
    o.uv = float2(dot(float3(t, 1), tc0.xyz), dot(float3(t, 1), tc1.xyz));
    o.lm = i.lm;
    o.col = i.col;
    o.tan = i.tan;
    o.gridUv = ((i.pos - gridOrigin) * gridInvSize + 0.5) * gridInvDim;
    return o;
}

float4 PsMegaBake(VsOut i) : SV_Target {
    float3 n = normalize(i.nrm);
    float3 l = sampleLightmap(i.lm) * lightScale;
    float lm = max(l.r, max(l.g, l.b));
    if (lm > lightCap) l *= lightCap / lm;
    l *= lightPost;
#if RELIEF
    float3 m = normalTex.Sample(sWrap, i.uv).xyz;
    float2 xy = (1 - m.xy * 2) * bumpScale;
    float3 T = normalize(i.tan.xyz - n * dot(n, i.tan.xyz));
    float3 B = cross(n, T) * (i.tan.w < 0 ? -1.0 : 1.0);
    float3 nb = normalize(T * xy.x + B * xy.y + n * sqrt(saturate(1 - dot(xy, xy))));
    float3 L = normalize(gridDirTex.SampleLevel(sLinClamp, i.gridUv, 0).xyz * 2 - 1 + n * 0.35);
    l *= clamp(1 + 0.75 * (dot(nb, L) - dot(n, L)), 0.6, 1.4);
#endif
    float3 c = styled(tex0.Sample(sWrap, i.uv).rgb * color.rgb, n) * l * kHdrScale;
    return float4(c, 1.0);
}

// One page of the map's light, four times as fine; color.x: which. What lies between two points is drawn as a straight line
// although it bends, so every point goes a little beyond the curve: that halves how far the lines are off.
float4 PsLightPage(FsOut i) : SV_Target {
    const float2 h = float2(1.0 / 512, 0);
    float3 at = float3(i.pos.xy / 512, color.x), c = sampleLightmap(at);
    float3 r = sampleLightmap(at + h.xyy) + sampleLightmap(at - h.xyy) + sampleLightmap(at + h.yxy) + sampleLightmap(at - h.yxy);
    return float4(saturate(c * 1.25 - r * 0.0625), 1);
}

float4 PsMegaDilate(FsOut i) : SV_Target {
    int2 p = int2(i.pos.xy);
    float4 c = tex0.Load(int3(p, 0));
    if (c.a > 0.5) return c;
    float3 sum = 0;
    float cnt = 0;
    [unroll] for (int dy = -1; dy <= 1; dy++)
        [unroll] for (int dx = -1; dx <= 1; dx++) {
            if (dx == 0 && dy == 0) continue;
            float4 nb = tex0.Load(int3(p + int2(dx, dy), 0));
            if (nb.a > 0.5) { sum += nb.rgb; cnt += 1.0; }
        }
    return cnt > 0 ? float4(sum / cnt, 1.0) : float4(0, 0, 0, 0);
}

#if FAST
struct MegaOut {   // nothing else is looked at
    float4 pos : SV_Position;
    float2 at : AT;
    nointerpolation float page : PAGE;
};
#else
#define MegaOut VsOut
#endif

MegaOut VsMega(VsWorldIn i) {
#if FAST
    MegaOut o;
    o.pos = mul(viewProj, float4(i.pos, 1));
    o.at = i.lm.xy;
    o.page = i.lm.z;
    return o;
#else
    return VsWorldStatic(i);
#endif
}

[earlydepthstencil] float4 PsMegaSolid(MegaOut i) : SV_Target {
#if FAST
    float3 c = lightmaps.Sample(sClamp, float3(i.at, i.page)).rgb;
#else
    float3 c = lightmaps.Sample(sClamp, i.lm).rgb;
#endif
#if !FAST
    c *= kHdrInv;
    float3 n = normalize(i.nrm);
    if (numLights > 0) {
        float3 dl = 0;
        for (int k = 0; k < numLights; k++) {
            float3 d = lights[k].pos - i.wpos;
            float q = dot(d, d) / (lights[k].radius * lights[k].radius);
            if (q < 1) dl += lights[k].color * ((1 - q) * (1 - q)) * saturate(dot(n, normalize(d)) * 0.8 + 0.2);
        }
        c += c * dl * 0.65;
    }
    [branch] if (patColor.a > 0) c = grid(c, i.wpos, n, length(fwidth(i.wpos)) * 0.6);
    [branch] if (fadeColor.a > 0) c = lerp(c, fadeColor.rgb, fadeAmount(i.wpos));
    [branch] if (fogColor.a > 0) c = lerp(c, fogColor.rgb, fogAmount(i.wpos));
#if DIRECT
    c = picture(c, i.pos.xy, finalParm, finalMore.x);
#else
    c *= kHdrScale;
#endif
#else
#if DIRECT
    c = pictureFast(c * kHdrInv, i.pos.xy, finalParm);
#endif
#endif
    return float4(c, 1);
}

// ---- Single-Pass Conservative Morphological Anti-Aliasing (edge-only, zero texture blur, 5-tap early-out) -------
float cmaaLuma(float3 c) { return sqrt(max(dot(c, kLuma), 0.0)); }

float4 PsCmaaBlend(FsOut i) : SV_Target {
    int2 p = int2(i.pos.xy);
    float3 cM = tex0.Load(int3(p, 0)).rgb;
    float3 cN = tex0.Load(int3(p + int2(0, -1), 0)).rgb;
    float3 cS = tex0.Load(int3(p + int2(0,  1), 0)).rgb;
    float3 cW = tex0.Load(int3(p + int2(-1, 0), 0)).rgb;
    float3 cE = tex0.Load(int3(p + int2( 1, 0), 0)).rgb;

    float lM = cmaaLuma(cM);
    float lN = cmaaLuma(cN), lS = cmaaLuma(cS), lW = cmaaLuma(cW), lE = cmaaLuma(cE);
    float lMin = min(lM, min(min(lN, lS), min(lW, lE)));
    float lMax = max(lM, max(max(lN, lS), max(lW, lE)));
    float lRange = lMax - lMin;

    // Conservative edge threshold: skips ~85% of pixels in 5 L1-cached loads, preserving full texture sharpness.
    [branch] if (lRange < max(0.055, lMax * 0.14)) return float4(cM, 1.0);

    float lNW = cmaaLuma(tex0.Load(int3(p + int2(-1, -1), 0)).rgb);
    float lNE = cmaaLuma(tex0.Load(int3(p + int2( 1, -1), 0)).rgb);
    float lSW = cmaaLuma(tex0.Load(int3(p + int2(-1,  1), 0)).rgb);
    float lSE = cmaaLuma(tex0.Load(int3(p + int2( 1,  1), 0)).rgb);

    float lNS = lN + lS, lWE = lW + lE;
    float edgeH = abs(-2.0 * lW + lNW + lSW) + 2.0 * abs(-2.0 * lM + lNS) + abs(-2.0 * lE + lNE + lSE);
    float edgeV = abs(-2.0 * lN + lNW + lNE) + 2.0 * abs(-2.0 * lM + lWE) + abs(-2.0 * lS + lSW + lSE);
    bool isHoriz = edgeH >= edgeV;

    float l1 = isHoriz ? lN : lW;
    float l2 = isHoriz ? lS : lE;
    float g1 = abs(l1 - lM), g2 = abs(l2 - lM);
    bool is1Steep = g1 >= g2;
    float gradScaled = 0.25 * max(g1, g2);
    float lLocalAvg = 0.5 * ((is1Steep ? l1 : l2) + lM);

    float2 stepN = isHoriz ? float2(0.0, is1Steep ? -texel.y : texel.y) : float2(is1Steep ? -texel.x : texel.x, 0.0);
    float2 stepT = isHoriz ? float2(texel.x, 0.0) : float2(0.0, texel.y);
    float2 uvEdge = i.uv + stepN * 0.5;

    static const float kStep[4] = {1.0, 1.5, 2.0, 4.0};
    float2 uvNeg = uvEdge - stepT;
    float2 uvPos = uvEdge + stepT;
    float dNeg = cmaaLuma(tex0.SampleLevel(sLinClamp, uvNeg, 0).rgb) - lLocalAvg;
    float dPos = cmaaLuma(tex0.SampleLevel(sLinClamp, uvPos, 0).rgb) - lLocalAvg;
    bool doneNeg = abs(dNeg) >= gradScaled;
    bool donePos = abs(dPos) >= gradScaled;

    [loop] for (int s = 0; s < 4; s++) {
        if (doneNeg && donePos) break;
        float st = kStep[s];
        if (!doneNeg) {
            uvNeg -= stepT * st;
            dNeg = cmaaLuma(tex0.SampleLevel(sLinClamp, uvNeg, 0).rgb) - lLocalAvg;
            doneNeg = abs(dNeg) >= gradScaled;
        }
        if (!donePos) {
            uvPos += stepT * st;
            dPos = cmaaLuma(tex0.SampleLevel(sLinClamp, uvPos, 0).rgb) - lLocalAvg;
            donePos = abs(dPos) >= gradScaled;
        }
    }

    float distNeg = isHoriz ? (i.uv.x - uvNeg.x) : (i.uv.y - uvNeg.y);
    float distPos = isHoriz ? (uvPos.x - i.uv.x) : (uvPos.y - i.uv.y);
    bool negNearer = distNeg < distPos;
    float distMin = min(distNeg, distPos);
    float span = max(distNeg + distPos, 1e-6);

    bool validDir = ((negNearer ? dNeg : dPos) < 0.0) != ((lM - lLocalAvg) < 0.0);
    float blendW = validDir ? saturate(0.5 - distMin / span) : 0.0;
    if (blendW <= 0.001) return float4(cM, 1.0);

    float3 cStep = isHoriz ? (is1Steep ? cN : cS) : (is1Steep ? cW : cE);
    return float4(lerp(cM, cStep, blendW), 1.0);
}

// ---- a ball in one of the player materials, for the menu ------------------------------------------------------------------
cbuffer Ball : register(b3) {   // the numbers of the frame are not there and read as 0
    float4 ballColor;   // a: which material
    float4 ballSize;
};
float4 PsSwatch(float4 at : SV_Position) : SV_Target {
    float2 q = (at.xy / ballSize.x * 2 - 1) * 1.06;
    float r = dot(q, q), e = 2.2 / ballSize.x;
    float3 n = float3(q.x, -sqrt(saturate(1 - r)), -q.y), v = float3(0, -1, 0), f = normalize(floor(n * 2.6) + 0.5);
    float3 c = modelStyle(uint(ballColor.a), ballColor.rgb, n, f, v, n * 15, at.xy);
    return float4(saturate(c), smoothstep(1 + e, 1 - e, sqrt(r)));
}
