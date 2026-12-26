// Skies. Each one is worked out on the graphics card a single time, in small pieces, and kept as a cube with 2048 or 4096
// pixels a side. Drawing it is one texture read, so what happens in here may take as long as it likes.
//
// Light is linear in here and becomes a finished colour at the very end (see done).

cbuffer Sky : register(b0) {
    float4 axisR, axisU, axisF;   // where this picture looks; the first two are as long as half the picture is wide
    float2 size;   // pixels
    float texel;   // angle of one pixel in the middle
    float kind;
    float seed, sunUp, cover, more;   // sun height in degrees, clouds 0-1
    float4 tone;   // the plain colour of the studio
};
Texture2D pano : register(t0);
Texture2DArray sides : register(t1);
SamplerState sPano : register(s0);   // goes round sideways
SamplerState sEdge : register(s1);

static const float PI = 3.14159265;

float4 VsSky(uint id : SV_VertexID) : SV_Position { return float4(id == 2 ? 3 : -1, id == 1 ? 3 : -1, 0, 1); }

float3 look(float4 at) {
    float2 p = at.xy / size * 2 - 1;
    return normalize(axisF.xyz + axisR.xyz * p.x - axisU.xyz * p.y);
}

// ---- noise ---------------------------------------------------------------------------------------------------------
uint3 pcg(uint3 v) {
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    return v;
}
float3 rnd(int3 p) { return float3(pcg(uint3(p))) / 4294967295.0; }
float3 seeded(int n) { return rnd(int3(n, int(seed), 77)); }

float noise(float3 p) {   // -1 to 1
    int3 i = int3(floor(p));
    float3 f = frac(p), u = f * f * f * (f * (f * 6 - 15) + 10);
    float4 a, b;
#define G(x, y, z) dot(rnd(i + int3(x, y, z)) * 2 - 1, f - float3(x, y, z))
    a = float4(G(0, 0, 0), G(1, 0, 0), G(0, 1, 0), G(1, 1, 0));
    b = float4(G(0, 0, 1), G(1, 0, 1), G(0, 1, 1), G(1, 1, 1));
#undef G
    a = lerp(a, b, u.z);
    a.xy = lerp(a.xy, a.zw, u.y);
    return lerp(a.x, a.y, u.x) * 1.3;
}

static const float3x3 kTurn = float3x3(0.00, 0.80, 0.60, -0.80, 0.36, -0.48, -0.60, -0.48, 0.64);

float fbm(float3 p, int n) {
    float s = 0, a = 0.5;
    [loop] for (int i = 0; i < n; i++) {
        s += noise(p) * a;
        p = mul(kTurn, p) * 2.03 + 17.3;
        a *= 0.5;
    }
    return s;
}
float ridged(float3 p, int n) {   // 0 to 1, thin bright lines
    float s = 0, a = 0.5, w = 1;
    [loop] for (int i = 0; i < n; i++) {
        float v = 1 - abs(noise(p));
        v *= v * w;
        s += v * a;
        w = saturate(v * 1.6);
        p = mul(kTurn, p) * 2.07 + 9.1;
        a *= 0.5;
    }
    return s;
}

// Clouds and gas read their noise from a block of 128 x 128 x 128 points that repeats without a seam. It is made once.
// r: round billows (Perlin and Worley noise mixed), g: large cells, b: small cells, a: soft noise
Texture3D block : register(t2);
SamplerState sWrap3 : register(s2);

float3 rndIn(int3 p, int n) { return rnd((p % n + n) % n + n * 57); }
float soft(float3 p, int n) {
    float s = 0, a = 0.5;
    [loop] for (int o = 0; o < 6; o++) {
        int3 i = int3(floor(p * n));
        float3 f = frac(p * n), u = f * f * f * (f * (f * 6 - 15) + 10);
        float v[8];
        [unroll] for (int k = 0; k < 8; k++) {
            int3 c = int3(k & 1, k >> 1 & 1, k >> 2);
            v[k] = dot(rndIn(i + c, n) * 2 - 1, f - c);
        }
        s += a * 1.3 * lerp(lerp(lerp(v[0], v[1], u.x), lerp(v[2], v[3], u.x), u.y), lerp(lerp(v[4], v[5], u.x), lerp(v[6], v[7], u.x), u.y), u.z);
        a *= 0.5;
        n *= 2;
    }
    return s;
}
float cells(float3 p, int n) {   // 1 in the middle of a cell
    int3 i = int3(floor(p * n));
    float3 f = frac(p * n);
    float m = 9;
    [loop] for (int z = -1; z < 2; z++)
        [loop] for (int y = -1; y < 2; y++)
            [loop] for (int x = -1; x < 2; x++) {
                float3 c = float3(x, y, z), q = c + rndIn(i + int3(x, y, z), n) - f;
                m = min(m, dot(q, q));
            }
    return saturate(1 - sqrt(m));
}
float4 PsSkyNoise(float4 at : SV_Position) : SV_Target {
    float3 p = float3(at.xy, more + 0.5) / 128;
    float perlin = saturate(soft(p, 4) * 0.95 + 0.5), low = cells(p, 4) * 0.625 + cells(p, 8) * 0.25 + cells(p, 16) * 0.125;
    float mixed = saturate((perlin - (1 - low) * 0.62) / (1 - (1 - low) * 0.62));
    return float4(mixed * 0.6 + perlin * low * 0.8, low, cells(p, 8) * 0.55 + cells(p, 17) * 0.3 + cells(p, 34) * 0.15, saturate(soft(p, 3) + 0.5));
}
float4 blk(float3 p) {   // smooth between the points, however close you look
    float3 q = p * 128 + 0.5, i = floor(q), f = q - i;
    f = f * f * f * (f * (f * 6 - 15) + 10);
    return block.SampleLevel(sWrap3, (i + f - 0.5) / 128, 0);
}

// ---- the end of every sky -------------------------------------------------------------------------------------------
float4 done(float3 c, float4 at) {
    c = max(c, 0);
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);   // film curve
    c = pow(saturate(c), 1 / 2.2);
    float3 d = (rnd(int3(int2(at.xy), int(axisF.x * 3 + axisF.y * 5 + axisF.z * 7) + 11)) - 0.5) / 1023.0;
    return float4(saturate(c + d), 1);
}

// ---- stars ------------------------------------------------------------------------------------------------------------
float3 starColour(float t) {   // from orange over white to blue
    return t < 0.5 ? lerp(float3(1, 0.62, 0.36), float3(1, 0.95, 0.88), t * 2) : lerp(float3(1, 0.95, 0.88), float3(0.62, 0.76, 1), t * 2 - 1);
}

// One star at most in every cell of a grid on the faces of a cube, never near its border. Every layer is for one range of
// brightness, and like in the real sky there are far more faint ones than bright ones.
float3 starLayer(float3 d, float cells, float chance, float least, float most, float steep, int salt) {
    float3 a = abs(d);
    float2 q;
    int face;
    float m;
    if (a.x >= a.y && a.x >= a.z) { m = a.x; q = d.yz; face = d.x > 0 ? 0 : 1; }
    else if (a.y >= a.z) { m = a.y; q = d.xz; face = d.y > 0 ? 2 : 3; }
    else { m = a.z; q = d.xy; face = d.z > 0 ? 4 : 5; }
    q = q / m * cells;
    int2 c = int2(floor(q));
    float3 r = rnd(int3(c, face * 131 + salt * 977 + int(seed) * 13)), s = rnd(int3(c.y, c.x, face * 71 + salt * 331 + int(seed)));
    if (r.z > chance) return 0;
    float2 p = (c + 0.25 + 0.5 * r.xy) / cells;   // back to a direction, so a star is round everywhere
    float3 at = face < 2 ? float3(face == 0 ? 1 : -1, p) : face < 4 ? float3(p.x, face == 2 ? 1 : -1, p.y) : float3(p, face == 4 ? 1 : -1);
    float3 off = d - normalize(at);
    float x = dot(off, off), flux = lerp(least, most, pow(s.x, steep)), w = max(texel * 0.62, 0.00042) * (1 + 0.55 * saturate(flux * 0.4));
    float g = exp(-x / (w * w)) * pow(0.00042 / w, 0.7);
    float halo = flux * 0.012 * exp(-sqrt(x) / 0.0022) + flux * flux * 0.0011 * exp(-sqrt(x) / 0.009);   // only around the brightest
    return lerp(1, starColour(s.y), 0.8) * (g * flux + halo * saturate(flux - 0.8));
}

float3 stars(float3 d, float dense) {
    return starLayer(d, 7, 0.28, 1.2, 9, 3, 1) + starLayer(d, 19, 0.36, 0.30, 1.5, 3, 2) + starLayer(d, 47, 0.42, 0.07, 0.40, 2.5, 3)
        + starLayer(d, 90, saturate(0.16 + dense), 0.02, 0.16, 2, 4) + starLayer(d, 131, saturate(dense), 0.02, 0.13, 2, 5);
}

float3 milkyWay(float3 d, out float dust) {
    float3 v = seeded(1) - 0.5, n = normalize(float3(-0.30, 0.78, 0.50) + v * 0.35), c = normalize(float3(1, 0.1, 0.42) + v.zxy * 0.3);
    c = normalize(c - n * dot(c, n));
    float b = dot(d, n), l = dot(d, c), bulge = exp(-pow(max(1 - l, 0) * 2.2, 1.2));
    float wide = 0.10 + 0.14 * bulge, w = fbm(d * 3.1 + 5, 5) * 0.12;
    float band = exp(-pow((b + w * 0.6) / wide, 2));
    float glow = band * (0.35 + 0.9 * bulge) * (0.75 + 0.7 * fbm(d * 6 + 31, 6));
    float lane = saturate(ridged(d * float3(3.2, 3.2, 3.2) + 60, 7) * 1.7 - 0.42) * exp(-pow((b + w) / (wide * 0.55), 2));
    lane = saturate(lane * 1.5 + saturate(fbm(d * 9 + 12, 6) * 1.6) * band * 0.7);
    dust = saturate(1 - lane * 0.92);
    float3 t = lerp(float3(0.42, 0.58, 1.0), float3(1.0, 0.84, 0.66), saturate(bulge * 1.3));
    float3 red = float3(1, 0.24, 0.32) * pow(saturate(fbm(d * 7 + 90, 5) * 1.8), 3) * band * 1.2;   // hydrogen clouds
    return (t * glow * 0.17 + red * 0.06) * lerp(float3(0.5, 0.36, 0.26) * dust, 1, dust);
}

// ---- air ----------------------------------------------------------------------------------------------------------------
// Sunlight scattered in the air of the Earth, metre by metre. Its colours follow from the height of the sun alone.
static const float3 kRay = float3(5.802, 13.558, 33.1) * 1e-6, kOzone = float3(0.650, 1.881, 0.085) * 1e-6;
static const float kMie = 3.996e-6, kGround = 6360e3, kTop = 6460e3;

float2 ball(float3 o, float3 d, float r) {   // where a ray enters and leaves
    float b = dot(o, d), c = dot(o, o) - r * r, q = b * b - c;
    if (q < 0) return float2(1e12, -1e12);
    q = sqrt(q);
    return float2(-b - q, -b + q);
}
float3 thick(float h) { return float3(exp(-h / 8000), exp(-h / 1200), max(0, 1 - abs(h - 25000) / 15000)); }
float3 through(float3 od) { return exp(-(kRay * od.x + kMie * 1.11 * od.y + kOzone * od.z)); }

float3 sunAt(float3 p, float3 s) {   // how much of the sun gets here
    float2 g = ball(p, s, kGround);
    float low = dot(normalize(p), s);
    float shade = g.x > 0 && g.x < 1e11 ? smoothstep(-0.02, 0, low + sqrt(max(1 - pow(kGround / length(p), 2), 0))) : 1;
    float e = ball(p, s, kTop).y / 10;
    float3 od = 0;
    [loop] for (int i = 0; i < 10; i++) od += thick(max(length(p + s * e * (i + 0.5)) - kGround, 0)) * e;
    return through(od) * shade;
}

float3 air(float3 d, float3 s, float far, out float3 left) {
    float3 o = float3(0, 0, kGround + 400);
    float2 g = ball(o, d, kGround);
    float e = min(g.x > 0 ? g.x : 1e12, ball(o, d, kTop).y);
    e = min(e, far);
    float m = dot(d, s), pr = 3 / (16 * PI) * (1 + m * m), k = 0.8,
        pm = 3 / (8 * PI) * ((1 - k * k) * (1 + m * m)) / ((2 + k * k) * pow(abs(1 + k * k - 2 * k * m), 1.5));
    float3 od = 0, sum = 0;
    float was = 0;
    const int N = 40;
    [loop] for (int i = 1; i <= N; i++) {
        float x = e * pow(i / float(N), 1.8), w = x - was;
        float3 p = o + d * (was + w * 0.5), q = thick(max(length(p) - kGround, 0)) * w;
        was = x;
        float3 T = through(od + q * 0.5), sun = sunAt(p, s);
        sum += T * sun * (q.x * kRay * pr + q.y * kMie * pm);
        sum += T * (q.x * kRay + q.y * kMie) * sunAt(p + normalize(p) * 9000, s) * 0.022;   // light that bounced more than once
        od += q;
    }
    left = through(od);
    return sum * 22;
}

float3 sunDisc(float3 d, float3 s, float3 left, float width) {
    float a = acos(clamp(dot(d, s), -1, 1)), r = 0.0047 * width;
    return left * 60 * smoothstep(r + texel, r - texel, a) + left * (0.10 * exp(-a * 26) + 0.9 * exp(-a * 150));
}

float3 sunDir(float up) {   // the main thing of every sky is on the same side; "sky direction" turns it
    float a = (seeded(3).x - 0.5) * 0.7, e = radians(up);
    return float3(cos(a) * cos(e), sin(a) * cos(e), sin(e));
}

// ---- the sea ---------------------------------------------------------------------------------------------------------------
// Looks down from 300 metres. Far away the waves are too small to see, so there they only make the water rougher.
float3 sea(float3 d, float3 s, float3 sun, float3 deep, float wind) {
    float h = 90, t = h / max(-d.z, 1e-3), foot = t * texel * 1.2 / sqrt(max(-d.z, 0.004));
    float2 p = d.xy * t + seed * 71, n = 0;
    float rough = 0, f = 1 / 74.0, a = 0.050 * wind;
    float2x2 turn = float2x2(0.80, 0.60, -0.60, 0.80);
    [loop] for (int i = 0; i < 11; i++) {
        float2 q = p * f;
        float keep = saturate(1.5 - foot * f * 2.6), e = 0.03;   // waves smaller than a pixel only make it rougher
        if (keep > 0) {
            float3 o = float3(q.x, q.y * 1.9, i * 3.7);
            float v = noise(o), vx = noise(o + float3(e, 0, 0)), vy = noise(o + float3(0, e, 0));
            v = 1 - abs(v), vx = 1 - abs(vx), vy = 1 - abs(vy);   // crests are sharper than the valleys
            n += mul(float2(v * v - vx * vx, (v * v - vy * vy) * 1.9) / e * a * 0.5, turn) * keep;
        }
        rough += a * a * 0.45 * (1 - keep);
        p = mul(turn, p);
        f *= 1.71;
        a *= 0.86;
    }
    float3 m = normalize(float3(n, 1)), v = -d, l;
    float c = saturate(dot(m, v)), fr = 0.02 + 0.98 * pow(1 - c, 5) / (1 + rough * 22);
    float3 q = reflect(d, m);
    q.z = abs(q.z) + 0.015 + sqrt(rough) * 0.35;
    float3 sky = air(normalize(q), s, 1e12, l), hv = normalize(s + v);
    float2 hs = hv.xy / max(hv.z, 0.05) - m.xy / m.z;
    float k = 2 * rough + 0.004;
    float glit = min(exp(-dot(hs, hs) / k) / (PI * k), 14) * 0.05;
    fr = lerp(fr, 0.30, 0.35);
    return lerp(deep, sky, fr) + sun * glit * fr * 10;
}

// ---- clouds --------------------------------------------------------------------------------------------------------------
// The way of Andrew Schneider's clouds in Horizon: billows cut by cover and height, then worn away by small cells, wisps at
// the bottom and cauliflower on top. scale: how often the noise repeats in a kilometre, tall: how much the tops differ
struct Layer { float base, top, scale, cover, solid, wear, flat0; };   // kilometres

float re(float v, float a, float b) { return saturate((v - a) / (b - a)); }

float cloudAt(float3 p, Layer L, float h, bool fine) {
    float3 q = p * L.scale + seeded(5 + int(kind)) * 9;
    q.xy += h * 0.045;   // leaning with the wind
    float4 n = blk(q);
    float field = blk(q * 0.21 + 0.37).a, big = blk(q * 0.073 + 0.11).a;   // where the clouds gather
    float cv = saturate(L.cover + (field - 0.5) * 0.9 + (big - 0.5) * 0.8);
    float tall = lerp(0.35, 1, saturate(cv * 1.5 - 0.25));
    float shape = lerp(smoothstep(0, 0.018, h) * smoothstep(tall, tall * 0.35, h), smoothstep(0, 0.4, h) * smoothstep(1, 0.6, h), L.flat0);
    float v = re(n.r, (n.g - 1) * 0.35, 1) * shape;
    v = re(v, 1 - cv, 1) * lerp(1, cv, 0.5);
    if (v <= 0 || !fine) return v * L.solid;
    float w = blk(q * 4.7 + float3(0, 0, n.a * 0.2)).b * 0.68 + blk(q * 17.3).b * 0.32;
    w = lerp(1 - w, w, saturate(h * 9));
    return re(v, (1 - w) * L.wear, 1) * L.solid;
}

float phase(float m, float g) { return (1 - g * g) / (4 * PI * pow(abs(1 + g * g - 2 * g * m), 1.5)); }

// behind: what is seen through the clouds
float3 clouds(float3 behind, float3 d, float3 s, float3 sun, float3 above, float3 below, Layer L, float height, float haze, float4 at) {
    float3 o = float3(0, 0, 6360 + height);
    float2 a = ball(o, d, 6360 + L.base), b = ball(o, d, 6360 + L.top), g = ball(o, d, 6360);
    float t0, t1;
    if (height < L.base) {
        if (g.x > 0 && g.x < 1e11) return behind;
        t0 = a.y;
        t1 = b.y;
    } else {
        if (b.x < 0 || b.x > 1e11) return behind;
        t0 = b.x;
        t1 = a.x > 0 && a.x < 1e11 ? a.x : b.y;
    }
    if (t0 > 220) return behind;
    float t = t0, T = 1, m = dot(d, s), where = 0, seen = 0, jit = rnd(int3(int2(at.xy), 9)).x, deep = L.top - L.base;
    float ph = max(phase(m, 0.62), 0.85 * phase(m, 0.90)) * 0.55 + phase(m, -0.25) * 0.45;
    float3 sum = 0;
    bool first = true;
    [loop] for (int i = 0; i < 560; i++) {
        float dt = max(deep * 0.0055, t * 0.0030);
        if (first) { t += dt * jit; first = false; }
        if (t > t1 || T < 0.008) break;
        float3 p = float3(0, 0, height) + d * t;
        float h = saturate((length(p + float3(0, 0, 6360)) - 6360 - L.base) / deep);
        if (cloudAt(p, L, h, false) <= 0) { t += dt * 2; continue; }
        float v = cloudAt(p, L, h, true);
        if (v > 0) {
            float od = 0, st = deep * 0.035;
            float3 q = p;
            [loop] for (int k = 0; k < 8; k++) {
                q += s * st;
                float hq = (length(q + float3(0, 0, 6360)) - 6360 - L.base) / deep;
                if (hq > 1 || hq < 0) break;
                od += cloudAt(q, L, hq, k < 4) * st;
                st *= 1.55;
            }
            // light that went straight through, and light that was scattered many times and forgot where it came from
            float lit = exp(-od) * ph + exp(-od * 0.22) * 0.10 * (0.6 + 0.4 * ph * 6) + exp(-od * 0.045) * 0.034;
            lit *= 0.55 + 0.45 * (1 - exp(-v * 0.2));   // creases, where little light was gathered, are darker
            float3 c = sun * lit * 6.5 + lerp(below, above, sqrt(h)) * (0.30 + 0.70 * h) * exp(-v * 0.012);
            float w = 1 - exp(-v * dt);   // exact for even density in one step
            sum += T * w * c;
            where += T * w * t;
            seen += T * w;
            T *= 1 - w;
        }
        t += dt;
    }
    T = saturate((T - 0.02) / 0.98);   // or the sun would shine through
    if (seen > 0) sum = lerp(sum, behind * seen, 1 - exp(-where / seen * haze));   // far clouds sink into the air
    return behind * T + sum;
}

// ---- hills on the horizon --------------------------------------------------------------------------------------------------
float ridge(float3 d, float k, float f, int salt) {
    float2 h = normalize(d.xy + 1e-5);
    return ridged(float3(h * f, k * 7 + seeded(salt).x * 40), 7);
}

float3 hills(float3 c, float3 d, float3 fog, float3 rock, float high, float layers) {
    float e = d.z / max(length(d.xy), 1e-4);
    [loop] for (float i = 0; i < layers; i++) {
        float x = (i + 1) / layers;   // far ones first; the nearer, the darker and the clearer
        float top = lerp(high, high * 0.45, x) * (ridge(d, i, 1.6 + i * 1.3, int(i) + 20) * 1.5 - 0.35) - x * 0.02;
        float a = smoothstep(-texel, texel, top - e), y = 0.10 + 0.90 * pow(x, 1.4);
        float mist = saturate((top - e) / (high * 0.7)) * 0.6 * (1 - x);   // it lies in the valleys
        c = lerp(c, lerp(lerp(fog, rock, y), fog, mist), a);
    }
    return c;
}

// ---- 2 to 6: day ---------------------------------------------------------------------------------------------------------
float4 PsSkyDay(float4 at : SV_Position) : SV_Target {
    float3 d = look(at), left, l2;
    int k = int(kind);
    float up = sunUp > 0 ? sunUp : k == 2 ? 34 : k == 3 ? 5.5 : k == 4 ? 9 : k == 5 ? 8 : -3.6;
    float cv = cover > 0 ? cover : k == 2 ? 0.44 : k == 3 ? 0.52 : k == 4 ? 0.70 : k == 5 ? 0.62 : 0.40;
    float3 s = sunDir(up), v = normalize(float3(d.xy, max(d.z, 0.0005)));
    float3 c = air(v, s, 1e12, left), sun = sunAt(float3(0, 0, kGround + 2500), s);
    float3 zen = air(normalize(float3(s.xy * -0.3, 1)), s, 1e12, l2), hor = air(normalize(float3(-s.y, s.x, 0.05)), s, 1e12, l2),
        rim = air(normalize(float3(d.xy, 0.004)), s, 1e12, l2);
    if (k == 6) c += stars(d, 0.06) * smoothstep(0.02, 0.5, d.z) * 0.05;
    else if (k != 4) c += sunDisc(d, s, left, k == 2 ? 1.3 : 1.8) * smoothstep(-texel, texel, d.z);
    if (k == 5) {   // high above a sea of clouds with towers in it
        float3 z = zen * 1.25 + hor * 0.10;
        Layer hi = {9.0, 9.7, 0.055, cv * 0.62 + 0.10, 0.40, 0.55, 1};
        c = clouds(c, d, s, sun, z, hor * 0.7, hi, 4.6, 0.006, at);
        Layer top = {0.8, 4.4, 0.070, min(cv, 0.95), 60, 0.40, 0};
        c = clouds(d.z < 0 ? rim * 0.8 : c, d, s, sun, z, z * 0.45, top, 4.6, 0.0065, at);
    } else if (k == 4) {
        float3 grey = dot(zen, 0.33) * float3(0.80, 0.95, 1.16);
        Layer low = {0.9, 4.4, 0.085, cv, 34, 0.52, 0};
        c = clouds(c, d, s, sun * 0.85, grey * 0.9, grey * 0.10 + hor * 0.05, low, 0.05, 0.016, at);
        if (d.z < 0) c = lerp(sea(d, s, sun * 0.20, grey * 0.05, 1.5) * float3(0.42, 0.47, 0.52), rim * 0.5, exp(d.z * 90));
    } else {
        Layer thin = {8.6, 9.3, k == 6 ? 0.050 : 0.062, cv * 0.95, k == 2 ? 0.45 : 0.6, 0.6, 1};
        c = clouds(c, d, s, sunAt(float3(0, 0, kGround + 9000), s) + (k == 6 ? hor * 1.2 : 0), zen, hor * 0.7, thin, 0.05, 0.005, at);
        if (k != 6) {
            Layer heap = {1.4, k == 3 ? 4.2 : 3.6, k == 3 ? 0.115 : 0.135, cv, 70, 0.46, 0};
            c = clouds(c, d, s, sun, zen * 1.2, zen * 0.42 + hor * (k == 2 ? 0.30 : 0.16), heap, 0.05, 0.011, at);
            if (d.z < 0) c = lerp(sea(d, s, sun, zen * float3(0.05, 0.12, 0.13), 1), rim, exp(d.z * 110));
        }
    }
    float open = k == 2 ? 0.40 : k == 3 ? 0.80 : k == 4 ? 0.95 : k == 5 ? 0.55 : 9;
    c *= open;
    if (k == 6) c = hills(c, d, lerp(rim, zen * 2.2, 0.55) * open * 0.34, float3(0.003, 0.004, 0.011), 0.15, 5);
    return done(c, at);
}

// ---- 7, 8 and 12: night -----------------------------------------------------------------------------------------------------
float curtain(float2 p) {   // a thin folded band seen from below, with rays in it
    float3 o = float3(p * 0.20, 3 + seed);
    float2 w = float2(noise(o), noise(o + 9.3)) * 1.7;
    float3 q = float3(p * 0.17 + w * 0.42 + 4, 21 + seed);
    float r = 1 - abs(noise(q)), n = saturate(noise(float3(p * 0.11 + 40, 33 + seed)) * 1.6 + 0.55);
    float rays = 0.45 + 0.75 * saturate(noise(float3((p + w) * 3.1, 7)) + 0.5) * saturate(noise(float3((p + w) * 9.7, 9)) * 0.7 + 0.8);
    return (pow(saturate(r), 60) * 1.3 + pow(saturate(r), 14) * 0.10) * n * rays;
}

float4 PsSkyNight(float4 at : SV_Position) : SV_Target {
    float3 d = look(at);
    int k = int(kind);
    float haze = exp(-max(d.z, 0) * 5), dust;
    float3 mw = milkyWay(d, dust), c;
    if (k == 12) {   // the moon in front of the sun
        float3 s = sunDir(sunUp > 0 ? sunUp : 34), x = normalize(cross(s, float3(0, 0, 1))), y = cross(x, s);
        float2 q = float2(dot(d, x), dot(d, y)) / max(dot(d, s), 0.01);
        float r = length(q) / 0.062, a = atan2(q.y, q.x);
        float2 u = q / max(length(q), 1e-5);
        c = stars(d, 0.05) * saturate(d.z * 3) * 0.5 + lerp(float3(0.010, 0.016, 0.040), float3(0.26, 0.12, 0.055), pow(saturate(1 - abs(d.z) * 1.7), 5));
        if (dot(d, s) > 0) {
            float rays = fbm(float3(u * 2.1, 3 + seed), 3) * 0.9 + fbm(float3(u * 7, r * 0.35), 4) * 0.55
                + ridged(float3(u * 16, r * 0.22 + 5), 3) * 0.35;
            float body = pow(max(r, 1), -2.7 + rays * 1.3) * 1.5 + pow(max(r, 1), -7) * 3;
            float edge = smoothstep(1 - texel / 0.062, 1 + texel / 0.062, r);
            c = c * edge + float3(0.92, 0.95, 1) * body * edge * saturate(1.2 - r * 0.035);
            c += float3(1, 0.22, 0.20) * exp(-pow((r - 1.012) * 55, 2)) * pow(saturate(noise(float3(u * 5, 60 + seed)) * 1.6), 2) * 4 * edge;   // prominences
            float2 b = q - 0.062 * float2(0.72, 0.69);   // the last point of the sun
            float g = length(b);
            c += float3(1, 0.97, 0.9) * (exp(-g * g * 26000) * 40 + 0.0022 / (g * 9 + 0.012) * exp(-g * 11)) * 1.2;
        }
        c = hills(c, d, float3(0.075, 0.040, 0.030), float3(0.004, 0.004, 0.008), 0.11, 4);
        return done(c, at);
    }
    c = float3(0.0040, 0.0070, 0.016) * (1 + haze * 2.4) + (mw * (k == 8 ? 0.7 : 1.7) + stars(d, dot(mw, 1) * 1.6) * lerp(0.35, 1, dust)) * (1 - haze * 0.85);
    if (k == 7) {   // a moon with its seas and craters
        float3 s = sunDir(33);   // off to the side, the galaxy is what you came for
        s = float3(s.x * -0.25 - s.y * 0.97, s.x * 0.97 - s.y * 0.25, s.z);
        float3 x = normalize(cross(s, float3(0, 0, 1))), y = cross(x, s);
        float2 q = float2(dot(d, x), dot(d, y)) / max(dot(d, s), 0.01) / 0.034;
        float r = length(q), g = acos(clamp(dot(d, s), -1, 1));
        c *= 1 - 0.55 * exp(-g * 5);
        c += float3(0.45, 0.58, 0.85) * (0.030 * exp(-g * 7) + 0.10 * exp(-g * 34));
        if (dot(d, s) > 0 && r < 1.1) {
            float3 n = float3(q, sqrt(saturate(1 - r * r)));
            float sea = smoothstep(-0.12, 0.22, fbm(n * 1.5 + 4, 4)), rough = fbm(n * 9, 6);
            float light = saturate(dot(n, normalize(float3(-0.55, 0.25, 0.8))) * 1.15 + rough * 0.10);
            c = lerp(c, float3(0.95, 0.93, 0.88) * light * lerp(0.42, 1, sea) * (0.85 + rough * 0.5) * 0.9, smoothstep(1 + texel / 0.034, 1 - texel / 0.034, r));
        }
        c = hills(c, d, float3(0.012, 0.018, 0.036), float3(0.0015, 0.002, 0.004), 0.13, 3);
    } else {
        float3 g = 0;
        const int N = 90;
        if (d.z > 0.02)
            [loop] for (int i = 0; i < N; i++) {
                float h = (i + rnd(int3(int2(at.xy), i)).x) / N, km = 95 + h * 190;
                float2 p = d.xy / (d.z + 0.05) * km / 95 + seeded(9).xy * 20;
                float v = curtain(p) * smoothstep(0, 0.05, h) * exp(-h * 3.9);
                float3 q = h < 0.45 ? lerp(float3(0.10, 1, 0.42), float3(0.10, 0.85, 0.75), h / 0.45) : lerp(float3(0.10, 0.85, 0.75), float3(0.72, 0.16, 0.95), (h - 0.45) / 0.55);
                q = lerp(float3(0.9, 0.25, 0.55), q, smoothstep(0, 0.07, h));
                g += q * v;
            }
        g *= smoothstep(0.02, 0.22, d.z) / N * (0.7 + 0.5 / (0.3 + saturate(d.z)));
        c = c * 0.8 + g * 7.5;
        float3 low = float3(0.012, 0.055, 0.045);
        c += low * haze * 0.6;
        c = hills(c, d, low * 0.75, float3(0.0015, 0.003, 0.005), 0.17, 4);
    }
    return done(c, at);
}

// ---- 9 and 10: space ----------------------------------------------------------------------------------------------------------
// Glowing gas and dust, front to back. The gas is noise bent by noise bent by noise, and how far it was bent also gives
// the colour, so colours follow the shapes (the idea is from Inigo Quilez).
float fb(float3 p) { return blk(p).a * 0.62 + blk(p * 2.7 + 0.31).a * 0.26 + blk(p * 7.9 + 0.17).a * 0.12 - 0.5; }

float3 nebula(float3 d) {
    float3 off = seeded(2) * 7, sum = 0, core = sunDir(19);
    float hue = seeded(4).x, T = 1;
    float3 hot = hue < 0.34 ? float3(1, 0.17, 0.26) : hue < 0.67 ? float3(1, 0.40, 0.10) : float3(0.78, 0.20, 0.95),
        cold = hue < 0.34 ? float3(0.05, 0.46, 0.72) : hue < 0.67 ? float3(0.04, 0.55, 0.52) : float3(0.10, 0.30, 1);
    const int N = 120;
    [loop] for (int i = 0; i < N; i++) {
        float r = 1 + (i + 0.5) * (1.6 / N);
        float3 p = d * r * 0.155 + off;
        float3 q = float3(fb(p), fb(p + 0.52), fb(p + 0.83)), w = p + q * 0.34;
        float3 u = float3(fb(w + 0.17), fb(w + 0.93), fb(w + 0.28));
        float f = fb(w + u * 0.30) + 0.5, line0 = 1 - abs(fb((w + u * 0.22) * 2.1 + 0.4)) * 5.5;
        float near = exp(-pow(acos(clamp(dot(d, core), -1, 1)) / 0.58, 2));   // it gathers in one place
        float band = exp(-pow(dot(d, normalize(float3(-0.35, 0.45, 1))) * 1.5, 2));
        float here = near * 0.85 + band * 0.50;
        float gas = saturate((f - 0.55 + here * 0.21) * 3.2), thread = pow(saturate(line0), 3);
        float dark = saturate((fb(w * 1.7 + 0.6) + 0.02 + here * 0.05) * 5.5) * saturate(here * 1.5);
        float g = gas * gas * (0.45 + thread * 1.9);
        float3 e = lerp(cold, hot, saturate(length(q) * 4.2 - 0.25 + u.z * 1.8)) * g;
        e = lerp(e, float3(1, 0.80, 0.62) * g, saturate(near * gas * 0.95 - 0.42));
        sum += e * T * (1.6 / N) * (2.0 + near * 3.6);
        T *= exp(-(dark * 6.5 + g * 0.5) * (1.6 / N) * 2.1);
    }
    float x = acos(clamp(dot(d, core), -1, 1));
    sum += float3(1, 0.86, 0.72) * (0.05 * exp(-x * 9)) * (0.4 + 0.6 * T);
    sum *= 0.35 + 1.1 * saturate(dot(sum, 0.4));
    return sum + stars(d, 0.10) * (0.25 + 0.75 * T) * 0.9 + float3(0.0012, 0.0014, 0.0024) * T;
}

float3 giant(float3 n, float3 pole) {   // the bands of a gas planet
    float lat = dot(n, pole);
    float3 q = n - pole * lat;
    float3 w = float3(fbm(n * 3 + 7, 4), fbm(n * 3 + 19, 4), 0);
    float l = lat + w.x * 0.035 + fbm(float3(q.xy * 5, lat * 22), 5) * 0.022;
    float a = noise(float3(l * 9, 3, seed)) + 0.5 * noise(float3(l * 23, 7, seed)) + 0.28 * noise(float3(l * 61, 1, seed));
    float hue = seeded(6).x;
    float3 light = hue < 0.5 ? float3(0.95, 0.80, 0.60) : float3(0.66, 0.82, 0.92), deep = hue < 0.5 ? float3(0.52, 0.27, 0.15) : float3(0.12, 0.26, 0.46);
    float3 c = lerp(deep, light, saturate(a * 0.75 + 0.55));
    c *= 0.88 + 0.35 * fbm(float3(q.xy * 14, l * 90), 4);
    return c * lerp(1, 0.6, pow(abs(lat), 4));
}

float3 planetPicture(float3 d, float3 bg) {
    float3 c = bg, P = sunDir(17) * 10, s = normalize(float3(-P.y, P.x, 4.5) - P * 0.15), pole = normalize(float3(P.y * 0.03 + 0.2, 0.36, 1));
    const float R = 3.0;
    float2 h = ball(-P, d, R);
    bool hit = h.x > 0 && h.x < 1e11;
    float rim = length(cross(P, d));   // closest the ray gets to the middle
    float soft = texel * 10;
    float t = dot(P, pole) / dot(d, pole);   // where it meets the rings
    if (dot(P, d) > 0) {   // air around it
        float3 e = normalize(d * dot(P, d) - P);
        c += float3(0.35, 0.6, 1) * exp(-max(rim - R, 0) * 7) * saturate(dot(e, s) * 1.2 + 0.25) * 0.35 * step(R, rim);
    }
    if (dot(P, d) > 0 && rim < R + soft) {
        float3 p = d * (hit ? h.x : dot(P, d)) - P, n = normalize(p);
        float l = dot(n, s), day = smoothstep(-0.10, 0.45, l) * saturate(l * 0.9 + 0.35);
        float3 g = giant(n, pole) * day * 1.15;
        float x = dot(-p, pole) / dot(s, pole);   // the shadow of the rings
        if (x > 0) {
            float r = length(p + s * x) / R;
            if (r > 1.28 && r < 2.35) g *= 1 - 0.55 * (0.5 + 0.5 * noise(float3(r * 20, 5, seed))) * smoothstep(1.28, 1.36, r) * smoothstep(2.35, 2.2, r);
        }
        float fr = pow(1 - saturate(dot(n, -d)), 3);
        g += float3(0.35, 0.6, 1) * fr * saturate(l + 0.3) * 0.7;
        c = lerp(c, g, smoothstep(R + soft * 0.5, R - soft * 0.5, rim));
    }
    if (t > 0 && (!hit || t < h.x)) {
        float3 p = d * t - P;
        float r = length(p) / R, a = smoothstep(1.28, 1.33, r) * smoothstep(2.35, 2.28, r);
        a *= 0.50 + 0.38 * noise(float3(r * 11, 1, seed)) + 0.30 * noise(float3(r * 43, 2, seed)) + 0.2 * noise(float3(r * 130, 3, seed));
        a *= 1 - 0.93 * smoothstep(0.022, 0.012, abs(r - 1.93));   // a gap
        float2 sh = ball(p, s, R);
        float lit = sh.y > 0 && sh.y < 1e11 && sh.x < 1e11 ? 0.05 : 1;
        c = lerp(c, float3(0.90, 0.80, 0.68) * lit * (0.75 + 0.3 * noise(float3(r * 30, 9, seed))), saturate(a));
    }
    float3 M = normalize(P * 0.1 + float3(P.y, -P.x, 0) * 0.062 + float3(0, 0, 0.42));   // and a small moon
    float g2 = acos(clamp(dot(d, M), -1, 1)) / 0.026;
    if (g2 < 1.2) {
        float3 x = normalize(cross(M, float3(0, 0, 1))), y = cross(x, M);
        float2 q = float2(dot(d, x), dot(d, y)) / 0.026;
        float3 n = normalize(x * q.x + y * q.y - M * sqrt(saturate(1 - dot(q, q))));
        c = lerp(c, 0.75 * float3(0.8, 0.76, 0.72) * (0.7 + 0.7 * fbm(n * 4 + 3, 5)) * saturate(dot(n, s) + 0.04), smoothstep(1 + texel / 0.026, 1 - texel / 0.026, g2));
    }
    return c;
}

float4 PsSkySpace(float4 at : SV_Position) : SV_Target {
    float3 d = look(at);
    if (int(kind) == 9) return done(nebula(d), at);
    float dust;
    float3 mw = milkyWay(d, dust), bg = mw * 0.9 + stars(d, 0.3) * lerp(0.4, 1, dust) + 0.0015, c = 0;
    [loop] for (int i = 0; i < 4; i++) {   // smooth edges
        float2 o = float2(i & 1, i >> 1) * 0.5 - 0.25;
        c += planetPicture(look(at + float4(o, 0, 0)), bg) * 0.25;
    }
    return done(c, at);
}

// ---- 11: a black hole --------------------------------------------------------------------------------------------------------------
// Every ray is followed along its bent path, so the disc behind the hole shows above and below it and the stars around
// it are pushed into rings.
float4 PsSkyHole(float4 at : SV_Position) : SV_Target {
    float3 d = look(at), H = sunDir(sunUp > 0 ? sunUp : 20), pole = normalize(float3(0.10, 0.22, 1) + H * -0.02);
    pole = normalize(pole - H * (dot(pole, H) - 0.13));   // the disc is seen nearly from the side
    float3 p = -H * 21, v = d, sum = 0;   // the hole has radius 1
    float T = 1, h2 = dot(cross(p, v), cross(p, v));
    bool fell = false;
    float side = dot(p, pole);
    [loop] for (int i = 0; i < 420; i++) {
        float r = length(p);
        if (r < 1.0) { fell = true; break; }
        if (r > 26 && dot(p, v) > 0) break;
        float dt = clamp(r * 0.055, 0.03, 0.9);
        float3 a = -1.5 * h2 * p / pow(r, 5);
        v += a * dt * 0.5;
        float3 q = p + v * dt;
        float r2 = length(q);
        v += -1.5 * h2 * q / pow(r2, 5) * dt * 0.5;
        float now = dot(q, pole);
        if (now * side < 0) {   // through the disc
            float3 x = lerp(p, q, side / (side - now));
            float R = length(x);
            if (R > 2.7 && R < 11) {
                float3 e = normalize(cross(pole, x));
                float ang = atan2(dot(x, normalize(cross(pole, H))), dot(x, H)), turn = ang - 9 / sqrt(R);
                float3 u = float3(cos(turn) * 2.2, sin(turn) * 2.2, R * 1.9 + seed);
                float f = 0.55 + 0.9 * fbm(u * float3(1, 1, 1.3), 6) + 0.45 * noise(float3(R * 5.5, 2, seed));
                float heat = pow(2.9 / R, 1.6) * smoothstep(2.7, 3.15, R) * smoothstep(11, 5.5, R);
                float beta = 0.62 / sqrt(R - 1), dop = 1 / (1 + beta * dot(e, normalize(v)));   // one side comes towards you
                float k = saturate(f) * heat;
                float3 col = lerp(float3(1, 0.26, 0.05), float3(1, 0.72, 0.38), saturate(heat * 1.5));
                col = lerp(col, float3(0.86, 0.92, 1), saturate(heat * dop * 0.9 - 0.62));
                sum += T * col * k * pow(dop, 3.2) * 3.4;
                T *= 1 - saturate(k * 2.4) * 0.93;
            }
        }
        side = now;
        p = q;
        if (T < 0.01) break;
    }
    if (!fell) {
        v = normalize(v);
        float dust;
        float3 mw = milkyWay(v, dust);
        sum += T * (mw * 1.0 + stars(v, 0.35) * lerp(0.4, 1, dust) + 0.001);
    }
    return done(sum, at);
}

// ---- 13 and 14: calm ones, and pictures ----------------------------------------------------------------------------------------------
float3 fromSrgb(float3 c) { return pow(saturate(c), 2.2); }

float4 PsSkyPlain(float4 at : SV_Position) : SV_Target {
    float3 d = look(at);
    int k = int(kind);
    float3 dith = (rnd(int3(int2(at.xy), 5)) - 0.5) / 1023.0;
    if (k == 13) {   // a dusty red planet; around its low sun the sky is blue
        float3 s = sunDir(sunUp > 0 ? sunUp : 13);
        float m = acos(clamp(dot(d, s), -1, 1)), z = saturate(d.z);
        float3 c = lerp(float3(0.62, 0.34, 0.19), float3(0.17, 0.085, 0.055), pow(z, 0.55));
        c = lerp(c, float3(0.34, 0.44, 0.60), 0.85 * exp(-m * 2.6)) + float3(0.6, 0.72, 0.95) * 0.7 * exp(-m * 9);
        c *= 1 + 0.10 * fbm(float3(d.xy / (z + 0.16) * 0.8, 4 + seed), 6) * saturate(z * 6);
        c += float3(1, 0.98, 0.94) * 9 * smoothstep(0.0052 + texel, 0.0052 - texel, m);
        c += stars(d, 0) * z * z * 0.12;
        float3 fog = lerp(float3(0.52, 0.29, 0.17), float3(0.40, 0.40, 0.46), 0.6 * exp(-m * 2.2));
        float e = d.z / max(length(d.xy), 1e-4);
        [loop] for (float i = 0; i < 5; i++) {   // flat-topped rocks
            float x = (i + 1) / 5;
            float2 h = normalize(d.xy);
            float n = noise(float3(h * (2.5 + i * 1.7), i * 9 + seed)) + 0.35 * noise(float3(h * (9 + i * 5), i * 5 + seed));
            float top = lerp(0.12, 0.035, x) * smoothstep(0.12, 0.24, n) + 0.006 * noise(float3(h * 40, i + seed)) + lerp(0.012, -0.05, x * x);
            float a = smoothstep(-texel, texel, top - e);
            float band = 0.88 + 0.22 * noise(float3(h * 6, e * 160 + i * 7)) + 0.12 * fbm(float3(h * 60, e * 90), 3);
            c = lerp(c, lerp(fog, float3(0.24, 0.10, 0.055) * band, 0.12 + 0.8 * x), a);
        }
        return done(pow(c, 1.18) * 0.95, at);
    }
    if (k == 14) {   // one colour, lit like the backdrop of a photo studio
        float3 c = fromSrgb(tone.rgb);
        float z = d.z;
        float g = 1 + 0.55 * exp(-pow((z - 0.10) * 2.4, 2)) - 0.45 * smoothstep(0.1, 1, z) - 0.40 * smoothstep(0.0, -0.8, z);
        float3 o = pow(max(c * g, 0), 1 / 2.2);
        return float4(saturate(o + dith), 1);
    }
    if (k == 15) {   // a panorama of your own
        float2 uv = float2(0.5 - atan2(d.y, d.x) / (2 * PI), acos(clamp(d.z, -1, 1)) / PI);
        float w, h;
        pano.GetDimensions(w, h);
        float lod = max(log2(texel * w / (2 * PI)), 0);
        float3 c = pano.SampleLevel(sPano, uv, lod).rgb;
        if (more > 0) return done(c * more, at);   // measured light from an .hdr file
        return float4(saturate(c + dith), 1);
    }
    // the six pictures a map brings along
    float3 a = abs(d);
    float2 st;
    float side;
    if (a.x >= a.y && a.x >= a.z) { st = float2(d.x > 0 ? -d.y : d.y, d.z) / a.x; side = d.x > 0 ? 0 : 1; }
    else if (a.y >= a.z) { st = float2(d.y > 0 ? d.x : -d.x, d.z) / a.y; side = d.y > 0 ? 2 : 3; }
    else { st = float2(-d.y, d.z > 0 ? -d.x : d.x) / a.z; side = d.z > 0 ? 4 : 5; }
    float w, h, n;
    sides.GetDimensions(w, h, n);
    float2 q = float2(st.x * 0.5 + 0.5, 0.5 - st.y * 0.5) * float2(w, h) - 0.5, f = frac(q), b = floor(q);
    float4 cx = float4(f.x * (-0.5 + f.x * (1 - 0.5 * f.x)), 1 + f.x * f.x * (-2.5 + 1.5 * f.x), f.x * (0.5 + f.x * (2 - 1.5 * f.x)), f.x * f.x * (-0.5 + 0.5 * f.x)),
        cy = float4(f.y * (-0.5 + f.y * (1 - 0.5 * f.y)), 1 + f.y * f.y * (-2.5 + 1.5 * f.y), f.y * (0.5 + f.y * (2 - 1.5 * f.y)), f.y * f.y * (-0.5 + 0.5 * f.y));
    float3 c = 0;
    [loop] for (int y = 0; y < 4; y++)
        [loop] for (int x = 0; x < 4; x++) {   // sharper than the card's own way of enlarging
            float2 t = clamp(b + float2(x - 1, y - 1), 0, float2(w, h) - 1);
            c += sides.Load(int4(int2(t), int(side), 0)).rgb * cx[x] * cy[y];
        }
    return float4(saturate(c + dith), 1);
}
