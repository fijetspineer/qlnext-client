// The controls of the menus. Each is one plate that is lit as a whole: what it is made of, the light that falls on its edges,
// what shines out of it, and what that does to its surroundings. Compiled into plates.gen.h; nothing of it runs without a menu.
Texture2D behind : register(t0);   // what lies behind it, out of focus
SamplerState sLin : register(s2);

struct In {
    float4 place : PLACE;   // middle and half of what is drawn, in pixels
    float4 turn : TURN;     // zw: 2 / screen size
    float4 uv : UV;         // the mouse from the middle, how much it is on it, how much it is pressed
    float4 shape : SHAPE;   // half its size, pixels per unit, how far out it shines
    float4 col : COLOR0;
    float4 col2 : COLOR1;
    float2 misc : MISC;     // time in s, kind
    float4 more : MORE;     // size of the cut, of which corners, how much it is on, how much of it is there
    uint id : SV_VertexID;
};
struct Out {
    float4 pos : SV_Position;
    float2 loc : TEXCOORD0;
    float2 scr : TEXCOORD1;
    nointerpolation float4 shape : TEXCOORD2;
    nointerpolation float4 live : TEXCOORD3;
    nointerpolation float4 more : TEXCOORD4;
    nointerpolation float2 misc : TEXCOORD5;
    nointerpolation float4 col : COLOR0;
    nointerpolation float4 col2 : COLOR1;
};

Out VsLit(In i) {
    static const float2 corner[6] = {float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(-1, 1)};
    Out o;
    const float2 a = corner[i.id] * i.place.zw, p = i.place.xy + a;
    o.pos = float4(p.x * i.turn.z - 1, 1 - p.y * i.turn.w, 0, 1);
    o.loc = a;
    o.scr = p * i.turn.zw * 0.5;
    o.shape = i.shape;
    o.live = i.uv;
    o.more = i.more;
    o.misc = i.misc;
    o.col = i.col;
    o.col2 = i.col2;
    return o;
}

float hash(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }
float noise(float2 p) {
    float2 i = floor(p), f = frac(p);
    f = f * f * (3 - 2 * f);
    return lerp(lerp(hash(i), hash(i + float2(1, 0)), f.x), lerp(hash(i + float2(0, 1)), hash(i + 1), f.x), f.y);
}

// Distance to the edge, below 0 inside. All corners are cut a little, as if machined, and some a lot.
float edge(float2 p, float2 h, float2 k, float small) {
    float2 q = abs(p) - h;
    float d = min(max(q.x, q.y), 0) + length(max(q, 0));
    d = max(d, (abs(p.x) + abs(p.y) - (h.x + h.y - small)) * 0.7071);
    [branch] if (k.x > small) {
        uint m = uint(k.y + 0.5);
        float4 c = float4(-p.x - p.y, p.x - p.y, p.x + p.y, p.y - p.x) - (h.x + h.y - k.x);
        if (m & 1) d = max(d, c.x * 0.7071);
        if (m & 2) d = max(d, c.y * 0.7071);
        if (m & 4) d = max(d, c.z * 0.7071);
        if (m & 8) d = max(d, c.w * 0.7071);
    }
    return d;
}

float3 heat(float t) {   // from embers to white hot
    float3 c = lerp(float3(0.20, 0.035, 0.008), float3(0.70, 0.17, 0.02), saturate(t / 0.35));
    c = lerp(c, float3(1.0, 0.376, 0.133), saturate((t - 0.35) / 0.27));
    c = lerp(c, float3(1.0, 0.60, 0.26), saturate((t - 0.62) / 0.23));
    return lerp(c, float3(1.0, 0.88, 0.68), saturate((t - 0.85) / 0.35));
}

struct Layer { float3 c; float a; };   // with its alpha multiplied in
void over(inout Layer o, float3 c, float a) { a = saturate(a); o.c = c * a + o.c * (1 - a); o.a = a + o.a * (1 - a); }
void add(inout Layer o, float3 c) { o.c += c * o.a; }

// A second line around it, open in the middle at rest. Under the mouse it closes in and closes up, and gives way to a press.
float around(float2 p, float2 h, float2 cut, float small, float s, float px, float warm, float press) {
    const float gap = (lerp(6, 4, warm) - 2 * press) * s, d = edge(p, h + gap, float2(cut.x > small ? cut.x + gap * 0.6 : 0, cut.y), small + gap * 0.6);
    const float2 e = h + gap - abs(p);   // from the corner along its two sides
    const float side = e.x < e.y ? e.y / (h.y + gap) : e.x / (h.x + gap), reach = lerp(0.34, 1.35, warm);
    return saturate(d + lerp(1, 1.6, warm) * px + 0.5) * saturate(0.5 - d) * smoothstep(reach, reach - 0.22, side);
}

float4 PsLit(Out i) : SV_Target {
    const float2 p = i.loc, h = i.shape.xy;
    const float s = i.shape.z, far0 = max(i.shape.w, 1), kind = i.misc.y, warm = i.live.z, press = i.live.w, on = i.more.z;
    const float small = i.more.y < 0 ? 0 : min(kind > 0.5 && kind < 1.5 ? 2.0 : 3.0, h.y / s * 0.35) * s, px = max(round(s), 1);
    const float d = edge(p, h, i.more.xy, small);
    const float2 g = float2(edge(p + float2(0.75, 0), h, i.more.xy, small) - edge(p - float2(0.75, 0), h, i.more.xy, small),
        edge(p + float2(0, 0.75), h, i.more.xy, small) - edge(p - float2(0, 0.75), h, i.more.xy, small));
    const float2 n = g / max(length(g), 1e-3), m = p - i.live.xy;
    const float near = exp(-dot(m, m) / (15000 * s * s)), pool = near * warm;   // light that goes where the mouse goes
    const float up = p.y / h.y, along = p.x / h.x, body = saturate(0.5 - d), rim = saturate(d + px + 0.5) * body,
        inner = saturate(d + px * 2 + 0.5) * saturate(-d - px + 0.5);
    // brushed lengthwise, and leaning strokes at the right end like those of the logo
    const float grain = noise(float2(p.x * 0.018, p.y * 0.9) / s + 7) * 0.65 + hash(floor(p)) * 0.35 - 0.5;
    const float slant = abs(frac((p.x + p.y * 0.30) / (9 * s)) - 0.5) * 9 * s;
    const float strokes = saturate(1.1 * s - slant + 0.5) * smoothstep(0.30, 1.0, along) * saturate(h.x / s / 70 - 0.4) * saturate(-d / s / 5);
    const float lamp = dot(n, float2(-0.447, -0.894));   // where an edge looks, against the lamp above on the left
    const float rest = smoothstep(far0, far0 * 0.35, d);   // nothing ends at the border of what is drawn
    Layer o;
    o.c = 0;
    o.a = 0;
    const float drop = kind > 2.5 ? 5 : 3, ds = max(edge(p - float2(0, drop * s), h, i.more.xy, small), 0);
    [branch] if (kind < 0.5) {   // cold steel and dark glass: whatever can be pressed. on: a bar of light, you are here
        const float lip = saturate(1 + d / (6 * s)), bar = 3 * s, from = max(p.x + h.x, 0);
        over(o, 0, 0.45 * i.col.a * exp(-ds / (7 * s)) * rest * (1 - body));
        const float3 b = behind.SampleLevel(sLin, i.scr + n * lip * lip * float2(0.005, 0.009), 0).rgb;
        float3 c = lerp(b, i.col.rgb * (1.45 - 0.45 * up), i.col.a);
        c += (grain * 0.020 - strokes * 0.030) * i.col.a + 0.020 * warm + 0.20 * pool;
        c += on * float3(0.88, 0.94, 1.0) * (0.20 * exp(-from / (60 * s)) + 0.045);
        c = lerp(c, lerp(float3(1, 1, 1), float3(0.87, 0.885, 0.91), up * 0.5 + 0.5), press);
        over(o, c, body);
        float edge0 = 0.10 + 0.34 * saturate(lamp) + 0.10 * saturate(-lamp);
        edge0 = lerp(edge0, 0.80 + 0.20 * lamp, warm) + 0.25 * pool;
        over(o, float3(0.92, 0.95, 1.0), rim * saturate(edge0) * lerp(i.col.a, 1, warm));
        over(o, lamp > 0 ? 1.0 : 0.0, inner * 0.10 * abs(lamp) * i.col.a);
        over(o, 1, on * saturate(bar - p.x - h.x + 0.5) * body);
        if (d > 0) over(o, float3(0.88, 0.94, 1.0), saturate((0.12 * warm + 0.45 * press) * exp(-d / (6 * s)) + on * 0.5 * exp(-(max(-p.x - h.x, 0) + max(abs(p.y) - h.y, 0) * 2 + max(p.x + h.x, 0)) / (6 * s))) * rest);
        if (far0 > 12 * s) over(o, float3(0.92, 0.96, 1.0), around(p, h, i.more.xy, small, s, px, warm, press) * 0.75 * warm);
    } else if (kind < 1.5) {   // a groove in it, where something lies or is written. on: written now
        const float3 b = behind.SampleLevel(sLin, i.scr, 0).rgb;
        const float top = saturate(1 - (p.y + h.y) / (6 * s)), left = saturate(1 - (p.x + h.x) / (5 * s));
        float3 c = lerp(b, i.col.rgb, i.col.a);
        c = c * (1 - 0.6 * top * top - 0.25 * left * left) + 0.022 * warm + 0.075 * pool + 0.012 * up;
        over(o, c, body);
        over(o, lamp > 0 ? 0.0 : 1.0, rim * (lamp > 0 ? 0.55 * lamp : -0.22 * lamp));
        over(o, 1, rim * saturate(0.13 + 0.30 * warm + 0.80 * on));
    } else if (kind < 2.5) {   // white hot: what is chosen. on: how much it lights up what is around it
        over(o, 0, 0.35 * exp(-ds / (6 * s)) * rest * (1 - body));
        if (d > 0) over(o, i.col.rgb * float3(0.88, 0.94, 1.0), 0.36 * on * exp(-d / (7 * s)) * rest);
        float3 c = i.col.rgb * (0.995 - 0.115 * saturate(up * 0.5 + 0.5)) * (1 + float3(-0.012, -0.004, 0.012) * saturate(up));
        c += grain * 0.024 - strokes * 0.050 + pool * 0.05;
        over(o, c, body);
        over(o, lamp > 0 ? 1.0 : i.col.rgb * float3(0.58, 0.62, 0.70), rim * abs(lamp) * 0.9);
    } else if (kind < 3.5) {   // forged, hot inside: the one thing to do. Its heat is where the mouse is
        const float core = lerp((-0.34 + 0.09 * sin(i.misc.x * 0.8)) * h.x, clamp(i.live.x, -h.x, h.x), warm), q = (p.x - core) / max(h.x * 0.72, 60 * s);
        const float hot = exp(-q * q * 1.3) * (1 + 0.05 * sin(i.misc.x * 2.1) * (1 - warm));
        over(o, 0, 0.55 * exp(-ds / (10 * s)) * rest * (1 - body));
        if (d > 0) {
            const float f = exp(-d / (5 * s)) * 0.70 + exp(-d / (17 * s)) * 0.45;
            over(o, lerp(float3(0.85, 0.16, 0.02), float3(1, 0.43, 0.15), exp(-d / (7 * s))), saturate(f * (0.24 + 0.62 * hot) * (0.72 + 0.48 * warm + 0.6 * press)) * rest);
        }
        float t = 0.39 + 0.34 * hot - 0.13 * along * along - 0.075 * up + grain * 0.105 - strokes * 0.085 + 0.42 * press;
        t = lerp(t, 0.525 + 0.26 * hot - 0.04 * up + grain * 0.10 - strokes * 0.07 + 0.36 * press, warm);   // all of it warms up, so the word stays easy to read
        t -= 0.15 * saturate(1 + d / (12 * s)) * (1 - hot * 0.6) * (1 - 0.5 * warm);
        over(o, heat(t), body);
        over(o, lamp > 0 ? float3(1, 0.88, 0.70) : float3(0.40, 0.075, 0.01), rim * (lamp > 0 ? 0.35 + 0.65 * lamp : -0.8 * lamp) * 0.95);
        over(o, float3(1, 0.74, 0.46), inner * 0.35 * saturate(lamp));
        over(o, lerp(float3(1, 0.60, 0.34), float3(1, 0.96, 0.90), warm), around(p, h, i.more.xy, small, s, px, warm, press) * lerp(0.55, 1, warm));
    } else {   // the edge of a picture. on: this one
        const float in0 = saturate(1 + d / (26 * s));
        over(o, 0, 0.42 * exp(-ds / (9 * s)) * rest * (1 - body));
        if (d > 0) over(o, float3(0.88, 0.94, 1.0), 0.40 * on * exp(-d / (8 * s)) * rest);
        over(o, 0, body * in0 * in0 * 0.45 * i.col.a * (1 - on) * (1 - 0.5 * warm));   // deeper towards the edge; not over colours that have to be true
        over(o, float3(0.90, 0.95, 1.0), body * (0.10 * pool + 0.02 * warm));
        over(o, float3(0.95, 0.97, 1.0), rim * saturate(0.16 + 0.25 * saturate(lamp) + 0.45 * warm + 0.9 * on + 0.3 * pool));
        over(o, 1, around(p, h, i.more.xy, small, s, px, on, 0) * on);
    }
    o.a *= i.more.w;
    if (o.a <= 0.002) discard;
    return float4(o.c * i.more.w / o.a + (hash(p + 3) - 0.5) / 255, o.a);
}
