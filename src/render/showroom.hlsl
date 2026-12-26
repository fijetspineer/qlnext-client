// The scene behind the menu, see showroom.h. Light is linear here and may be brighter than white; the last program turns it
// into a picture.

cbuffer Shot : register(b0) {
    float4x4 viewProj, lampProj;
    float4 eye;   // w: seconds
    float4 right, up, front;   // the camera
    float4 keyDir, keyCol;   // towards the lamp; w: how much of it goes round corners
    float4 backDir[2], backCol[2];   // two lamps behind the figure, for its outline
    float4 glowAt, glowCol;   // what shines out of the gun; w: how far
    float4 skyCol, groundCol;
    float4 plateA, plateB;   // where the two pictures lie: scale x, y, offset x, y
    float4 plateK;   // from the one to the other, blur, light, colour
    float4 tone;   // what the dark parts turn to; w: how much
    float4 lens;   // edges darker, grain, bloom, everything
    float4 size;   // of the picture in pixels, and 1 / that
    float4 veil;   // darker towards the left: from, to, how much; w: towards the bottom
    float4 haze;   // the light in the air; w: how much
    float4 sun;    // where it comes from, on the screen; z: how wide; w: dust
};

cbuffer Part : register(b1) {
    float4 tint;
    float4 scroll;   // moves the texture; z, w: scale
    float round, relief, shine, rough;   // round: how much of the corners is smoothed away
    float glow, detail;
    float holes, lacquer;   // see Showroom::Coat; tint is the dye, its w says where: 1 everywhere, 2 where the alpha says so
};

Texture2D tex0 : register(t0);
Texture2D tex1 : register(t1);
Texture2D texA : register(t2);
Texture2D texB : register(t3);
Texture2D<float> shade : register(t4);
Texture2DMS<float4> many : register(t0);
SamplerState sWrap : register(s0);
SamplerState sEdge : register(s1);
SamplerComparisonState sShade : register(s2);

static const float3 kLuma = float3(0.2126, 0.7152, 0.0722);
float3 lin(float3 c) { return c * (c * (c * 0.305306011 + 0.682171111) + 0.012522878); }
float3 enc(float3 c) { c = max(c, 0); return max(1.055 * pow(c, 0.416666667) - 0.055, 0); }
float grainAt(float2 p) { return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }
float hash1(float2 p) { p = frac(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return frac(p.x * p.y); }

struct FsOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};
FsOut VsWhole(uint id : SV_VertexID) {
    FsOut o;
    o.uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

// ---- the picture far behind ----------------------------------------------------------------------------------------
float3 sharpAt(Texture2D t, float2 uv) {   // enlarged without steps or blur
    float2 s; t.GetDimensions(s.x, s.y);
    float2 p = uv * s, c = floor(p - 0.5) + 0.5, f = p - c;
    float2 w0 = f * (-0.5 + f * (1 - 0.5 * f)), w1 = 1 + f * f * (-2.5 + 1.5 * f), w2 = f * (0.5 + f * (2 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f);
    float2 w12 = w1 + w2, p0 = (c - 1) / s, p3 = (c + 2) / s, p12 = (c + w2 / w12) / s;
    float3 r = t.SampleLevel(sEdge, float2(p12.x, p0.y), 0).rgb * (w12.x * w0.y) + t.SampleLevel(sEdge, float2(p0.x, p12.y), 0).rgb * (w0.x * w12.y)
        + t.SampleLevel(sEdge, p12, 0).rgb * (w12.x * w12.y) + t.SampleLevel(sEdge, float2(p3.x, p12.y), 0).rgb * (w3.x * w12.y)
        + t.SampleLevel(sEdge, float2(p12.x, p3.y), 0).rgb * (w12.x * w3.y);
    float w = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
    return max(r / w, 0);
}

float3 plateAt(Texture2D t, float2 uv, float blur, float2 at) {
    [branch] if (blur < 0.004) return sharpAt(t, uv);
    float2 s; t.GetDimensions(s.x, s.y);
    float rad = blur * 0.075, lod = max(log2(rad * s.x * 0.52), 0);   // discs of light, like a lens draws them
    float3 sum = 0;
    float all = 0, turn = grainAt(at) * 6.2831853;
    [unroll] for (int i = 0; i < 48; i++) {
        float r = sqrt((i + 0.5) / 48), a = i * 2.3999632 + turn;
        float3 c = t.SampleLevel(sEdge, uv + float2(cos(a), sin(a) * s.x / s.y) * r * rad, lod).rgb;
        float w = 1 + 7 * dot(c, kLuma) * dot(c, kLuma);   // bright spots stay bright
        sum += c * w;
        all += w;
    }
    return sum / all;
}

float4 PsPlate(FsOut i) : SV_Target {
    float3 a = plateAt(texA, i.uv * plateA.xy + plateA.zw, plateK.y, i.pos.xy);
    [branch] if (plateK.x > 0) a = lerp(a, plateAt(texB, i.uv * plateB.xy + plateB.zw, plateK.y, i.pos.xy), plateK.x);
    a = lerp(dot(a, kLuma).xxx, a, plateK.w) * plateK.z;
    // the lamps behind the figure hang in the same air
    float2 d = (i.uv - sun.xy) * float2(size.x * size.w, 1);
    a += haze.rgb * haze.w * exp(-dot(d, d) / max(sun.z * sun.z, 1e-4));
    return float4(a, 1);
}

// ---- the figure -----------------------------------------------------------------------------------------------------
struct FigIn {
    float3 pos : POSITION;
    float3 nrm : NORMAL;
    float2 uv : TEXCOORD0;
};
struct FigCorner {
    float3 pos : POSITION;
    float3 nrm : NORMAL;
    float2 uv : TEXCOORD0;
};
struct FigOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float3 wpos : TEXCOORD1;
    float3 nrm : TEXCOORD2;
};
FigCorner VsFig(FigIn i) {
    FigCorner o;
    o.pos = i.pos;
    o.nrm = i.nrm;
    o.uv = i.uv;
    return o;
}

// Triangles bent along their normals, so a shoulder from 1999 has no corners any more.
struct Bent {
    float edge[3] : SV_TessFactor;
    float inside : SV_InsideTessFactor;
    float3 b[7] : BEND;
};
float splits(float3 a, float3 b) {
    float4 p = mul(viewProj, float4(a, 1)), q = mul(viewProj, float4(b, 1));
    float2 d = (p.xy / max(p.w, 1) - q.xy / max(q.w, 1)) * size.xy * 0.5;
    return round > 0 ? clamp(length(d) / 7, 1, 20) : 1;
}
Bent HsEdges(InputPatch<FigCorner, 3> p) {
    Bent o;
    o.edge[0] = splits(p[1].pos, p[2].pos);
    o.edge[1] = splits(p[2].pos, p[0].pos);
    o.edge[2] = splits(p[0].pos, p[1].pos);
    o.inside = max(max(o.edge[0], o.edge[1]), o.edge[2]);
    #define W(i, j) dot(p[j].pos - p[i].pos, p[i].nrm)
    o.b[0] = (2 * p[0].pos + p[1].pos - W(0, 1) * p[0].nrm) / 3;
    o.b[1] = (2 * p[1].pos + p[0].pos - W(1, 0) * p[1].nrm) / 3;
    o.b[2] = (2 * p[1].pos + p[2].pos - W(1, 2) * p[1].nrm) / 3;
    o.b[3] = (2 * p[2].pos + p[1].pos - W(2, 1) * p[2].nrm) / 3;
    o.b[4] = (2 * p[2].pos + p[0].pos - W(2, 0) * p[2].nrm) / 3;
    o.b[5] = (2 * p[0].pos + p[2].pos - W(0, 2) * p[0].nrm) / 3;
    float3 e = (o.b[0] + o.b[1] + o.b[2] + o.b[3] + o.b[4] + o.b[5]) / 6, v = (p[0].pos + p[1].pos + p[2].pos) / 3;
    o.b[6] = e + (e - v) / 2;
    return o;
}
[domain("tri")] [partitioning("fractional_odd")] [outputtopology("triangle_cw")] [outputcontrolpoints(3)] [patchconstantfunc("HsEdges")]
FigCorner HsFig(InputPatch<FigCorner, 3> p, uint i : SV_OutputControlPointID) { return p[i]; }

[domain("tri")] FigOut DsFig(Bent k, float3 w : SV_DomainLocation, const OutputPatch<FigCorner, 3> p) {
    float3 flat = p[0].pos * w.x + p[1].pos * w.y + p[2].pos * w.z;
    float3 bent = p[0].pos * w.x * w.x * w.x + p[1].pos * w.y * w.y * w.y + p[2].pos * w.z * w.z * w.z
        + 3 * (k.b[0] * w.x * w.x * w.y + k.b[1] * w.x * w.y * w.y + k.b[2] * w.y * w.y * w.z + k.b[3] * w.y * w.z * w.z
        + k.b[4] * w.z * w.z * w.x + k.b[5] * w.z * w.x * w.x) + 6 * k.b[6] * w.x * w.y * w.z;
    FigOut o;
    o.wpos = lerp(flat, bent, round);
    o.nrm = normalize(p[0].nrm * w.x + p[1].nrm * w.y + p[2].nrm * w.z);
    o.uv = (p[0].uv * w.x + p[1].uv * w.y + p[2].uv * w.z) * scroll.zw + scroll.xy;
    o.pos = mul(viewProj, float4(o.wpos, 1));
    return o;
}

float shadowAt(float3 p, float3 n, float2 at) {   // soft, and softer the further away
    float4 q = mul(lampProj, float4(p + n * 0.35, 1));
    float2 uv = q.xy * float2(0.5, -0.5) + 0.5;
    float turn = grainAt(at) * 6.2831853, sum = 0;
    [unroll] for (int i = 0; i < 20; i++) {
        float r = sqrt((i + 0.5) / 20) * 0.013, a = i * 2.3999632 + turn;
        sum += shade.SampleCmpLevelZero(sShade, uv + float2(cos(a), sin(a)) * r, q.z - 0.0016);
    }
    return sum / 20;
}

float3 lamp(float3 n, float3 v, float3 l, float3 c, float3 base, float3 f0, float a, float wrap) {
    float nl = dot(n, l), d = saturate((nl + wrap) / ((1 + wrap) * (1 + wrap)));
    float3 h = normalize(l + v);
    float nh = saturate(dot(n, h)), nv = saturate(dot(n, v)) + 1e-4, vh = saturate(dot(v, h)), nk = saturate(nl), a2 = a * a;
    float den = nh * nh * (a2 - 1) + 1, k = (a + 1) * (a + 1) / 8;
    float3 spec = f0 + (1 - f0) * pow(1 - vh, 5);
    spec *= a2 / (3.14159 * den * den) / (4 * (nv * (1 - k) + k) * (nk * (1 - k) + k) + 1e-3);
    return c * (base * d + min(spec, 24) * nk);
}

float tri(Texture2D t, float3 p, float3 n) {   // fine grain without seams
    float3 w = pow(abs(n), 4);
    w /= w.x + w.y + w.z;
    return t.Sample(sWrap, p.yz).g * w.x + t.Sample(sWrap, p.xz).g * w.y + t.Sample(sWrap, p.xy).g * w.z;
}

float4 PsFig(FigOut i, bool face : SV_IsFrontFace) : SV_Target {
    float3 n = normalize(i.nrm), v = normalize(eye.xyz - i.wpos);
    float4 t = tex0.Sample(sWrap, i.uv);
    float cover = 1;
    if (holes > 0) { cover = saturate((t.a - 0.5) / max(fwidth(t.a), 1e-3) + 0.5); clip(cover - 0.02); }
    float dye = tint.w > 1.5 ? smoothstep(0.42, 0.58, t.a) : tint.w;
    float3 base = lin(t.rgb) * lerp(1, lin(tint.rgb), dye);
    if (dot(n, v) < -0.25) n = -n;   // the back of something thin
    // its own painting tells where cloth folds and metal has edges
    float2 du = ddx(i.uv), dv = ddy(i.uv);
    float h0 = dot(t.rgb, kLuma), hx = dot(tex0.Sample(sWrap, i.uv + du).rgb, kLuma), hy = dot(tex0.Sample(sWrap, i.uv + dv).rgb, kLuma);
    float3 px = ddx(i.wpos), py = ddy(i.wpos), r1 = cross(py, n), r2 = cross(n, px);
    float det = dot(px, r1);
    n = normalize(abs(det) * n - relief * sign(det) * ((hx - h0) * r1 + (hy - h0) * r2));
    float fine = tri(tex1, i.wpos * 0.11, n);
    float peak = max(t.r, max(t.g, t.b)), low = min(t.r, min(t.g, t.b)), grey = 1 - saturate((peak - low) / max(peak, 0.02) * 1.6);
    float metal = saturate(grey * smoothstep(0.16, 0.55, peak)) * shine, bare = lacquer > 1.5 ? 1 : lacquer * (1 - t.a);
    metal = lerp(metal, 1, bare);
    metal *= 1 - 0.75 * dye;
    base = lerp(base, max(base, 0.16), bare);
    float a = clamp(rough + (fine - 0.5) * 0.35 * detail - metal * 0.12, 0.16, 1);
    a = lerp(a, 0.22, bare);
    a *= a;
    base *= lerp(1, 0.72 + 0.56 * fine, detail);
    float3 f0 = lerp(0.045, base * 1.6 + 0.06, metal * 0.85), rest = base * (1 - metal * 0.7);
    float shadow = shadowAt(i.wpos, n, i.pos.xy), nv = saturate(dot(n, v)), edge = pow(1 - nv, 3);
    // the picture behind lights it, too: from every side with what is there
    float3 s = float3(dot(n, right.xyz), dot(n, up.xyz), dot(n, front.xyz));
    float2 ru = saturate(0.5 + float2(s.x, -s.y) * 0.42);
    float3 round1 = lerp(texA.SampleLevel(sEdge, ru, 7).rgb, texB.SampleLevel(sEdge, ru, 7).rgb, plateK.x);
    float3 r = reflect(-v, n), q = float3(dot(r, right.xyz), dot(r, up.xyz), dot(r, front.xyz));
    float3 seen = texA.SampleLevel(sEdge, saturate(0.5 + float2(q.x, -q.y) * 0.45), 2 + 5 * sqrt(a)).rgb;
    float sky = n.z * 0.5 + 0.5, under = lerp(0.55, 1, sky);
    float3 c = rest * (lerp(groundCol.rgb, skyCol.rgb, sky) + round1 * plateK.z * 0.9) * under;
    c += seen * plateK.z * (f0 + (1 - a) * edge) * 1.4 * under;
    c += lamp(n, v, keyDir.xyz, keyCol.rgb, rest, f0, a, keyDir.w) * shadow;
    // a lamp may take the colour of what the picture shows on its side
    float3 b0 = lerp(texA.SampleLevel(sEdge, float2(0.90, 0.45), 7).rgb, texB.SampleLevel(sEdge, float2(0.90, 0.45), 7).rgb, plateK.x);
    b0 = pow(max(b0 / max(dot(b0, kLuma), 0.01), 0), 1.5);
    c += lamp(n, v, backDir[0].xyz, lerp(backCol[0].rgb, b0 * dot(backCol[0].rgb, kLuma), backCol[0].w), rest, f0, a, 0.1) * (0.35 + 1.4 * edge);
    c += lamp(n, v, backDir[1].xyz, backCol[1].rgb, rest, f0, a, 0.1) * (0.35 + 1.4 * edge);
    float3 g = glowAt.xyz - i.wpos;
    float far2 = dot(g, g), fall = 1 / (1 + far2 / (glowAt.w * glowAt.w * 0.08)) * saturate(1 - far2 / (glowAt.w * glowAt.w));
    c += lamp(n, v, g / sqrt(max(far2, 1e-3)), glowCol.rgb * fall, rest, f0, a, 0.35);
    c += base * (glow + 0.30 * dye);   // bright skins shine a little by themselves
    return float4(c, holes > 0 ? cover : t.a);
}

float4 PsShine(FigOut i) : SV_Target {   // lies on the picture as light
    float3 v = normalize(eye.xyz - i.wpos);
    float4 t = tex0.Sample(sWrap, i.uv);
    if (holes > 0) clip(t.a - 0.5);
    float3 c = lin(t.rgb) * lerp(1, lin(tint.rgb), min(tint.w, 1)) * glow;
    [branch] if (relief > 0) {   // a reflection instead
        float3 r = reflect(-v, normalize(i.nrm)), q = float3(dot(r, right.xyz), dot(r, up.xyz), dot(r, front.xyz));
        c = texA.SampleLevel(sEdge, saturate(0.5 + float2(q.x, -q.y) * 0.45), 2).rgb * plateK.z * 0.5
            + pow(saturate(dot(r, backDir[1].xyz)), 24) * backCol[1].rgb * 0.4;
    }
    return float4(c, 0);
}

struct AirOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float4 col : COLOR;
};
struct AirIn { float3 pos : POSITION; float3 nrm : NORMAL; float2 uv : TEXCOORD0; };
AirOut VsAir(AirIn i) {   // nrm carries the colour
    AirOut o;
    o.pos = mul(viewProj, float4(i.pos, 1));
    o.uv = i.uv;
    o.col = float4(i.nrm, 1);
    return o;
}
float4 PsBolt(AirOut i) : SV_Target {   // a thin core in a wide glow; uv.y runs across
    float x = abs(i.uv.y * 2 - 1), core = exp(-x * x * 160), halo = exp(-x * 5.5) * (1 - x);
    return float4(i.col.rgb * (core * 9 + halo * 0.55), 0);
}
float4 PsFlare(AirOut i) : SV_Target {
    float2 p = i.uv * 2 - 1;
    float r = length(p);
    return float4(i.col.rgb * (exp(-r * r * 22) * 3 + exp(-r * 4.5) * saturate(1 - r)), 0);
}

// ---- light that spreads in the lens, and glass ------------------------------------------------------------------------
float4 PsMerge(FsOut i) : SV_Target {   // four samples into one, without bright ones eating the edge
    int2 p = int2(i.pos.xy);
    float3 s = 0;
    float w = 0;
    [unroll] for (int k = 0; k < 4; k++) {
        float3 c = many.Load(p, k).rgb;
        float q = 1 / (1 + dot(c, kLuma));
        s += c * q;
        w += q;
    }
    return float4(s / w, 1);
}

float4 PsDown(FsOut i) : SV_Target {   // half the size; tint.xy: a pixel of the source
    float2 d = tint.xy;
    float3 c = tex0.SampleLevel(sEdge, i.uv, 0).rgb * 4;
    c += tex0.SampleLevel(sEdge, i.uv + d * float2(-1, -1), 0).rgb + tex0.SampleLevel(sEdge, i.uv + d * float2(1, -1), 0).rgb
        + tex0.SampleLevel(sEdge, i.uv + d * float2(-1, 1), 0).rgb + tex0.SampleLevel(sEdge, i.uv + d * float2(1, 1), 0).rgb;
    return float4(c / 8, 1);
}

float4 PsUp(FsOut i) : SV_Target {   // double the size
    float2 d = tint.xy;
    float3 c = tex0.SampleLevel(sEdge, i.uv + d * float2(-1, 0), 0).rgb + tex0.SampleLevel(sEdge, i.uv + d * float2(1, 0), 0).rgb
        + tex0.SampleLevel(sEdge, i.uv + d * float2(0, -1), 0).rgb + tex0.SampleLevel(sEdge, i.uv + d * float2(0, 1), 0).rgb;
    c += 2 * (tex0.SampleLevel(sEdge, i.uv + d * float2(-0.5, -0.5), 0).rgb + tex0.SampleLevel(sEdge, i.uv + d * float2(0.5, -0.5), 0).rgb
        + tex0.SampleLevel(sEdge, i.uv + d * float2(-0.5, 0.5), 0).rgb + tex0.SampleLevel(sEdge, i.uv + d * float2(0.5, 0.5), 0).rgb);
    return float4(c / 12 * tint.z, tint.w);
}

// ---- the picture ----------------------------------------------------------------------------------------------------------
float3 film(float3 x) {   // soft in the lights, deep in the darks
    x = max(x, 0);
    return saturate((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14));
}

float dust(float2 uv, float t) {   // a few motes in the light
    float s = 0;
    [unroll] for (int k = 0; k < 3; k++) {
        float z = 5 + k * 4;
        float2 p = uv * float2(size.x * size.w, 1) * z + float2(t * (0.050 - 0.012 * k), t * (0.022 + 0.013 * k)) + k * 17.3;
        float2 c = floor(p), f = frac(p) - 0.5;
        float a = hash1(c + k * 3.1), b = hash1(c + 9.7);
        float2 o = float2(a, b) - 0.5;
        o = o * 0.7 + 0.08 * float2(sin(t * (0.5 + a) + b * 9), cos(t * (0.4 + b) + a * 7));
        float r = lerp(0.006, 0.020, hash1(c + 2.3)) * (1 + 0.5 * k), d = length(f - o);
        s += smoothstep(r, 0, d) * step(0.68, a) * (0.5 + 0.5 * sin(t * (0.7 + b) + a * 20)) * (1 - 0.25 * k);
    }
    return s;
}

float4 PsFilm(FsOut i) : SV_Target {
    float3 c = tex0.SampleLevel(sEdge, i.uv, 0).rgb, b = tex1.SampleLevel(sEdge, i.uv, 0).rgb / 7;   // seven sizes were added up
    c = lerp(c, b, lens.z);
    float2 d = (i.uv - sun.xy) * float2(size.x * size.w, 1);
    float near = exp(-dot(d, d) / max(sun.z * sun.z * 2.2, 1e-4));
    [branch] if (sun.w > 0) c += haze.rgb * dust(i.uv, eye.w) * sun.w * near;
    float2 q = i.uv - 0.5;
    c *= 1 - lens.x * smoothstep(0.16, 0.62, dot(q, q) * 1.55);
    // where writing stands it is calm and dark
    c *= 1 - veil.z * smoothstep(veil.y, veil.x, i.uv.x);
    c *= 1 - veil.w * smoothstep(0.60, 0.90, i.uv.y);
    c = film(c * lens.w);
    float l = dot(c, kLuma);
    c = lerp(c, c * 0.86 + tone.rgb * (0.14 + 0.5 * l), tone.w * (1 - smoothstep(0, 0.55, l)));
    c = enc(c);
    c += (grainAt(i.pos.xy + frac(eye.w * 7.13) * 61) - 0.5) * lens.y;
    return float4(c, 1);
}
