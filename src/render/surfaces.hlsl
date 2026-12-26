// Materials for walls, floors and ceilings. Each one is worked out on the graphics card when you pick it, 2048 pixels a
// side, and repeats without a seam. The renderer lays them over the map in world units and keeps your wall colours.
//
// surface() gives the colour, the height (which becomes relief) and how glossy a place is.

cbuffer Made : register(b0) {
    float kind, size, units, part;   // size: pixels, units: how much of the map one piece covers, part: how much of it to show
    float4 tint;   // for the little pictures in the menu
    float4 packA, packB, packO;   // PsSurfacePacked: colour and shine onto two numbers, and what is added to them
};

float4 VsSurface(uint id : SV_VertexID) : SV_Position { return float4(id == 2 ? 3 : -1, id == 1 ? 3 : -1, 0, 1); }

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
float3 rnd(int2 c, int salt) { return float3(pcg(uint3(c, salt))) / 4294967295.0; }
int2 rep(int2 c, int2 n) { return (c % n + n) % n; }

float noise(float2 uv, int2 n, int salt) {   // -1 to 1, n waves across the piece
    float2 p = uv * n, f = frac(p), u = f * f * f * (f * (f * 6 - 15) + 10);
    int2 i = int2(floor(p));
#define G(x, y) dot(rnd(rep(i + int2(x, y), n), salt).xy * 2 - 1, f - float2(x, y))
    return lerp(lerp(G(0, 0), G(1, 0), u.x), lerp(G(0, 1), G(1, 1), u.x), u.y) * 1.5;
#undef G
}
float fbm(float2 uv, int2 n, int o, int salt) {
    float s = 0, a = 0.5;
    [loop] for (int i = 0; i < o; i++) {
        s += noise(uv, n, salt + i * 7) * a;
        n *= 2;
        a *= 0.5;
    }
    return s;
}

// Stones, chips and cracks: distance to the nearest point, to the border between two, and which one it is.
float3 cells(float2 uv, int2 n, int salt, float loose) {
    float2 p = uv * n, f = frac(p);
    int2 i = int2(floor(p));
    float m = 9;
    float2 best = 0;
    int2 who = 0;
    [loop] for (int y = -1; y <= 1; y++)
        [loop] for (int x = -1; x <= 1; x++) {
            float2 q = float2(x, y) + 0.5 + (rnd(rep(i + int2(x, y), n), salt).xy - 0.5) * loose - f;
            float d = dot(q, q);
            if (d < m) { m = d; best = q; who = i + int2(x, y); }
        }
    float e = 9;
    [loop] for (int y2 = -2; y2 <= 2; y2++)
        [loop] for (int x2 = -2; x2 <= 2; x2++) {
            float2 q = float2(x2, y2) + 0.5 + (rnd(rep(i + int2(x2, y2), n), salt).xy - 0.5) * loose - f, g = q - best;
            if (dot(g, g) > 1e-5) e = min(e, dot((q + best) * 0.5, normalize(g)));
        }
    return float3(sqrt(m), e, rnd(rep(who, n), salt + 99).x);
}

struct Mat { float3 c; float h, g; };

// A wall of blocks in courses. returns distance to the joint in units, and a number for the block
float3 course(float2 uv, float2 n, float shift, float2 unit, int salt, float vary) {
    float2 p = uv * n;
    float row = floor(p.y), off = frac(row * shift);
    p.x += off;
    if (vary > 0) p.x += (rnd(int2(rep(int2(row, 0), int2(n.y, 1))), salt).x - 0.5) * vary;
    float2 f = frac(p);
    int2 id = rep(int2(floor(p.x), row), int2(n));
    float2 e = min(f, 1 - f) * unit / n;
    return float3(min(e.x, e.y), rnd(id, salt + 3).xy);
}

Mat surface(int k, float2 uv, float px) {   // px: one pixel in units
    Mat m;
    m.c = 0.7;
    m.h = 0;
    m.g = 0;
    float fine = fbm(uv, 64, 4, 3);
    if (k == 1) {   // concrete, poured against boards
        float big = fbm(uv, 3, 5, 11), stain = saturate(fbm(uv, int2(9, 2), 5, 21) * 1.3 + 0.25);
        float3 b = course(uv, float2(1, 2), 0.5, 256, 5, 0);
        float seam = smoothstep(1.4, 0.5, b.x);
        float3 pore = cells(uv, 46, 31, 0.9);
        float hole = smoothstep(0.17, 0.10, pore.x) * step(0.80, pore.z);
        float2 q = frac(uv * float2(4, 4)) - 0.5;
        float r = length(q) * 64, tie = smoothstep(4.2, 3.6, r);
        m.c = float3(0.64, 0.635, 0.62) * (1 + big * 0.22 + fine * 0.14) * lerp(1, 0.84, stain * 0.6);
        m.c *= (1 - seam * 0.35) * (1 - hole * 0.35) * (1 - tie * 0.42);
        m.h = fine * 0.35 + big * 0.5 - seam * 1.2 - hole * 0.9 - tie * 1.6;
        m.g = 0.12;
    } else if (k == 2) {   // plaster, put on by hand
        float2 w = uv + float2(fbm(uv, 4, 3, 5), fbm(uv, 4, 3, 9)) * 0.10;
        float t = fbm(w, int2(7, 11), 6, 13), r = 1 - abs(noise(w, int2(9, 14), 17));
        m.c = float3(0.83, 0.81, 0.77) * (1 + t * 0.10 + fine * 0.05);
        m.h = t * 1.1 + pow(r, 5) * 0.7 + fine * 0.12;
        m.g = 0.10;
    } else if (k == 3) {   // brick
        float2 w = uv + float2(fbm(uv, 24, 3, 5), fbm(uv, 24, 3, 9)) * 0.006;
        float3 b = course(w, float2(5, 10), 0.5, 128, 7, 0);
        float in0 = smoothstep(0.55, 1.1, b.x), rough = fbm(uv, 40, 4, 41);
        float3 clay = lerp(float3(0.47, 0.22, 0.16), float3(0.66, 0.34, 0.24), b.y);
        clay = lerp(clay, float3(0.36, 0.20, 0.18), step(0.86, b.z) * 0.7) * (1 + rough * 0.45);
        m.c = lerp(float3(0.60, 0.57, 0.53) * (1 + fine * 0.3), clay, in0);
        m.h = in0 * (1.5 + b.z * 0.3) + rough * 0.45 * in0 + fine * 0.2;
        m.g = 0.10 * in0;
    } else if (k == 4) {   // large cut stones
        float2 w = uv + float2(fbm(uv, 12, 3, 5), fbm(uv, 12, 3, 9)) * 0.005;
        float3 b = course(w, float2(2, 4), 0.5, 256, 17, 0.25);
        float in0 = smoothstep(0.7, 3.2, b.x), rough = fbm(uv + b.yz, 14, 6, 23), chip = smoothstep(0.30, 0.55, fbm(uv, 18, 4, 77));
        m.c = lerp(float3(0.52, 0.50, 0.46), float3(0.68, 0.655, 0.60), b.y) * (1 + rough * 0.32 + fine * 0.10);
        m.c *= lerp(0.52, 1, smoothstep(0.4, 1.8, b.x)) * (1 - chip * 0.10);
        m.h = in0 * 2.6 + rough * 1.6 - chip * 0.8 + fine * 0.2;
        m.g = 0.14;
    } else if (k == 5) {   // cobblestones
        float3 c = cells(uv, 7, 5, 0.75);
        float e = c.y * 27, top = smoothstep(0.6, 6.5, e), rough = fbm(uv + c.z, 24, 5, 13);
        m.c = lerp(float3(0.24, 0.225, 0.20), lerp(float3(0.42, 0.42, 0.44), float3(0.62, 0.58, 0.53), c.z), smoothstep(0.5, 2.2, e));
        m.c *= 1 + rough * 0.35;
        m.h = sqrt(top) * 4.0 + rough * 0.8 * top + fine * 0.25;
        m.g = 0.35 * top;
    } else if (k == 6) {   // glazed tiles
        float2 q = frac(uv * 4), e2 = min(q, 1 - q) * 32;
        float2 z = max(1.8 - e2, 0);
        float e = 1.8 - length(z);
        float3 id = rnd(rep(int2(uv * 4), 4), 9);
        float in0 = smoothstep(0.55, 0.9, min(min(e2.x, e2.y), e + 0.4)), cloud = fbm(uv + id.xy, 5, 4, 13);
        m.c = lerp(float3(0.50, 0.49, 0.47) * (1 + fine * 0.2), float3(0.80, 0.82, 0.82) * (0.94 + id.z * 0.09 + cloud * 0.06), in0);
        m.h = in0 * 0.9 + smoothstep(0.5, 2.4, min(e2.x, e2.y)) * 0.7 + fine * 0.05 * (1 - in0);
        m.g = in0 * 0.85;
    } else if (k == 7) {   // hexagons
        float2 n = float2(7, 8), p = uv * n;
        float best = 9, second = 9;
        float2 who = 0;
        float row = floor(p.y);
        [loop] for (int y = -1; y <= 1; y++) {
            float r = row + y, o = frac(r * 0.5);
            float cx = floor(p.x - o) + o;
            [loop] for (int x = 0; x <= 1; x++) {
                float2 c = float2(cx + x, r + 0.5), g = (p - c) * float2(1, 0.866);
                float2 a = abs(g);
                float d = max(a.x, a.x * 0.5 + a.y * 0.866);
                if (d < best) { second = best; best = d; who = c; }
            }
        }
        float e = (0.5 - best) * 128 / 7;
        float3 id = rnd(rep(int2(floor(who * 2)), int2(14, 16)), 5);
        float in0 = smoothstep(0.35, 0.7, e);
        m.c = lerp(0.20, 0.52 + id.x * 0.20, in0) * float3(0.97, 0.99, 1.02) * (1 + fbm(uv + id.yz, 12, 4, 7) * 0.12);
        m.h = in0 * 0.8 + smoothstep(0.4, 1.9, e) * 0.8 + id.y * 0.5 * in0;
        m.g = 0.45 * in0;
    } else if (k == 8) {   // marble
        float2 w = uv + float2(fbm(uv, 2, 6, 5), fbm(uv, 2, 6, 29)) * 0.42;
        float2 w2 = w + float2(fbm(w, 4, 4, 41), fbm(w, 4, 4, 47)) * 0.12;
        float v = pow(1 - abs(noise(w2, int2(3, 2), 7)), 14), t = pow(1 - abs(noise(w2, int2(7, 5), 19)), 22) * 0.6, cl = fbm(w, 2, 5, 61);
        m.c = float3(0.90, 0.90, 0.89) * (1 + cl * 0.13);
        m.c = lerp(m.c, float3(0.40, 0.41, 0.44), saturate(v * 0.75 + t * 0.55) * saturate(0.55 + cl * 1.2));
        float3 b = course(uv, 2, 0, 384, 3, 0);
        float seam = smoothstep(0.55, 0.3, b.x);
        m.c *= 1 - seam * 0.45;
        m.h = -seam * 0.8;
        m.g = 0.95 - seam * 0.6;
    } else if (k == 9) {   // terrazzo
        float3 a = cells(uv, 22, 3, 0.95), b = cells(uv, 47, 13, 0.95);
        float A = smoothstep(0.05, 0.09, a.y - 0.10 - 0.16 * frac(a.z * 7)), B = smoothstep(0.05, 0.11, b.y - 0.14) * step(0.35, b.z);
        float3 pa = frac(a.z * 5.3) < 0.3 ? float3(0.66, 0.42, 0.34) : frac(a.z * 5.3) < 0.6 ? float3(0.36, 0.40, 0.42) : float3(0.80, 0.72, 0.60);
        float3 pb = frac(b.z * 9.1) < 0.5 ? float3(0.50, 0.50, 0.50) : float3(0.93, 0.92, 0.90);
        m.c = float3(0.82, 0.81, 0.78) * (1 + fine * 0.05);
        m.c = lerp(m.c, pb, B * 0.8);
        m.c = lerp(m.c, pa * (1 + fbm(uv, 90, 2, 5) * 0.2), A);
        m.g = 0.75;
    } else if (k == 10) {   // planks
        float n = 7, x = uv.y * n, row = floor(x), f = frac(x);
        float3 id = rnd(int2(row, 0), 5);
        float u = frac(uv.x + id.x), e = min(f, 1 - f) * 192 / n, end = min(u, 1 - u) * 192;
        float2 g = float2(uv.x + id.y, uv.y);
        float warp = fbm(g, int2(3, 14), 4, 7 + int(row)) * 0.9;
        float ring = 0.5 + 0.5 * sin((f * 2.2 + warp * 2.4 + id.z * 9) * 9), fib = fbm(g, int2(6, 210), 4, 19), knot = 0;
        float3 a = float3(0.36, 0.215, 0.125), b = float3(0.60, 0.40, 0.25);
        m.c = lerp(a, b, saturate(ring * 0.45 + 0.30 + fib * 0.55)) * (0.80 + id.x * 0.34);
        float gap = smoothstep(0.35, 0.95, min(e, end));
        m.c *= lerp(0.25, 1, gap);
        float2 nail = float2((end - 5), (abs(f - 0.5) - 0.27) * 192 / n);
        float nl = smoothstep(1.0, 0.75, length(nail));
        m.c = lerp(m.c, float3(0.22, 0.21, 0.20), nl);
        m.h = gap * 1.6 + ring * 0.22 + fib * 0.5 - nl * 0.3;
        m.g = 0.28 * gap;
    } else if (k == 11) {   // bolted plates
        float3 b = course(uv, float2(2, 2), 0.5, 256, 7, 0);
        float2 p = uv * 2;
        p.x += frac(floor(p.y) * 0.5);
        float2 q = abs(frac(p) - 0.5) * 128;
        float in0 = smoothstep(0.5, 1.0, b.x), rim = smoothstep(9.2, 8.6, b.x) * in0;
        float2 t = float2(56.5 - q.x, 56.5 - q.y);
        float2 at = abs(q - float2(56.5, 56.5));
        float2 mid = abs(float2(q.x, q.y) - float2(56.5, 19)), mid2 = abs(q - float2(19, 56.5));
        float bolt = min(min(length(at), length(mid)), length(mid2));
        float B = smoothstep(2.7, 2.3, bolt), S = smoothstep(4.0, 2.6, bolt) * (1 - B);
        float scr = fbm(uv, int2(3, 160), 3, 5), wear = fbm(uv, 5, 5, 23), rust = smoothstep(0.18, 0.62, fbm(uv, 7, 5, 91) + (1 - smoothstep(0.5, 7, b.x)) * 0.22);
        m.c = float3(0.50, 0.525, 0.55) * (0.92 + b.y * 0.12) * (1 + scr * 0.12 + wear * 0.16);
        m.c = lerp(m.c, float3(0.40, 0.27, 0.19) * (1 + fine * 0.4), rust * 0.42);
        m.c *= lerp(0.22, 1, in0) * (1 - S * 0.4) * (1 + rim * 0.05);
        m.h = in0 * 1.8 + rim * 0.6 + B * (1.5 - bolt * bolt * 0.14) + fine * 0.12;
        m.g = 0.70 * in0 * (1 - rust * 0.7);
    } else if (k == 12) {   // brushed steel
        float s1 = fbm(uv, int2(2, 340), 3, 5), s2 = fbm(uv, int2(5, 90), 4, 15), big = fbm(uv, int2(2, 3), 3, 25);
        float3 b = course(uv, float2(1, 2), 0, 256, 7, 0);
        float seam = smoothstep(0.9, 0.45, b.x);
        m.c = float3(0.66, 0.675, 0.69) * (1 + s1 * 0.16 + s2 * 0.10 + big * 0.10) * (1 - seam * 0.6);
        m.h = s1 * 0.28 + s2 * 0.12 - seam * 1.4;
        m.g = 0.9 * (1 - seam);
    } else if (k == 13) {   // carbon fibre, twill
        float2 p = uv * 8;
        int2 i = int2(floor(p));
        float2 f = frac(p);
        bool up = ((i.x + i.y) % 4 + 4) % 4 < 2;
        float a = up ? f.x : f.y, l = up ? f.y : f.x;
        float round0 = sin(a * 3.14159), th = 0.5 + 0.5 * sin(a * 62);
        m.c = float3(0.17, 0.175, 0.185) * (up ? 1.35 : 0.85) * (0.75 + 0.25 * round0) * (0.86 + 0.14 * th);
        m.h = round0 * 0.55 + th * 0.05;
        m.g = 0.9;
    } else if (k == 14) {   // corrugated sheet
        float x = uv.x * 12, w = 0.5 + 0.5 * cos(x * 6.2831853);
        float dirt = fbm(uv, int2(10, 2), 5, 9), y = uv.y * 128, seam = smoothstep(1.0, 0.4, min(y, 128 - y));
        m.c = float3(0.60, 0.62, 0.63) * (0.80 + 0.20 * w) * (1 + dirt * 0.22 + fine * 0.06) * (1 - seam * 0.5);
        m.h = w * 3.4 - seam * 0.8;
        m.g = 0.55;
    } else if (k == 15) {   // ice
        float2 w = uv + float2(fbm(uv, 5, 4, 5), fbm(uv, 5, 4, 9)) * 0.05;
        float3 a = cells(w, 4, 7, 0.95), b = cells(w + 0.3, 9, 17, 0.95);
        float cr = smoothstep(0.030, 0.004, a.y), cr2 = smoothstep(0.030, 0.004, b.y) * step(0.45, b.z), cl = fbm(w, 4, 6, 33);
        m.c = lerp(float3(0.52, 0.74, 0.85), float3(0.80, 0.92, 0.97), saturate(cl * 0.9 + 0.45 + (a.z - 0.5) * 0.25));
        m.c = lerp(m.c, float3(0.95, 0.985, 1), saturate(cr * 0.8 + cr2 * 0.45 + smoothstep(0.16, 0.0, a.y) * 0.18));
        m.h = cl * 1.3 + a.z * 0.5 - cr * 0.7 - cr2 * 0.35;
        m.g = 0.95;
    } else if (k == 16) {   // sandstone
        float w = fbm(uv, int2(2, 3), 5, 5) * 0.10, y = uv.y + w, l = fbm(float2(uv.x * 0 + 0.5, y), int2(1, 16), 5, 7), th = fbm(float2(uv.x, y), int2(4, 40), 4, 19);
        m.c = lerp(float3(0.62, 0.44, 0.30), float3(0.86, 0.70, 0.52), saturate(l * 1.4 + 0.52)) * (1 + th * 0.20 + fine * 0.12);
        m.h = l * 2.6 + th * 1.4 + fine * 0.5;
        m.g = 0.06;
    } else if (k == 17) {   // tech panels: split again and again
        float2 lo = 0, sz = 1;
        float3 id = 0.5;
        [loop] for (int i = 0; i < 5; i++) {
            id = rnd(int2(lo * 4096), 31 + i);
            if (i > 1 && id.z < 0.30) break;
            bool wide = sz.x > sz.y * 1.01 || (sz.x > sz.y * 0.99 && id.x < 0.5);
            float cut = id.y < 0.33 ? 0.375 : id.y < 0.66 ? 0.5 : 0.625;
            if (wide) { float c = lo.x + sz.x * cut; if (uv.x < c) sz.x *= cut; else { lo.x = c; sz.x *= 1 - cut; } }
            else { float c = lo.y + sz.y * cut; if (uv.y < c) sz.y *= cut; else { lo.y = c; sz.y *= 1 - cut; } }
        }
        float3 r = rnd(int2(lo * 4096), 71);
        float2 q = min(uv - lo, lo + sz - uv) * 256;
        float cut2 = min(min(q.x, q.y), (q.x + q.y - 5) * 0.707), in0 = smoothstep(0.55, 1.0, cut2), up = smoothstep(0.6, 2.2, cut2);
        float vent = r.x > 0.80 ? step(0.5, frac(uv.y * 256 / 6)) * smoothstep(5, 6, cut2) : 0;
        float dot0 = smoothstep(1.5, 1.1, length(q - 5)) * step(0.25, r.y);
        m.c = (0.42 + r.z * 0.22) * float3(0.96, 1, 1.05) * (1 + fbm(uv, int2(4, 100), 3, 5) * 0.08 + fbm(uv, 6, 4, 55) * 0.10);
        m.c *= lerp(0.20, 1, in0) * (1 - vent * 0.6) * (1 - dot0 * 0.55);
        m.h = up * (1.4 + r.y * 1.8) - vent * 1.4 - dot0 * 0.7;
        m.g = 0.5 * in0 * (1 - vent);
    } else if (k == 18) {   // acoustic foam
        float2 q = abs(frac(uv * 4) - 0.5) * 2;
        float y = 1 - max(q.x, q.y);
        m.c = 0.52 * float3(0.97, 0.98, 1.02) * (0.62 + 0.42 * y) * (1 + fbm(uv, 80, 2, 5) * 0.14);
        m.h = y * 7.5 + fine * 0.15;
    } else if (k == 19) {   // tread plate
        float2 p = uv * 4;
        int2 i = int2(floor(p));
        float2 f = frac(p) - 0.5;
        float2 r = ((i.x + i.y) & 1) ? float2(f.x + f.y, f.x - f.y) : float2(f.x - f.y, f.x + f.y);
        r *= 0.7071;
        float d = length(float2(r.x / 0.40, r.y / 0.105)), up = smoothstep(1.05, 0.62, d);
        float scr = fbm(uv, int2(70, 60), 3, 5), wear = fbm(uv, 4, 4, 15);
        m.c = float3(0.50, 0.515, 0.53) * (1 + scr * 0.13 + wear * 0.18 + up * 0.22);
        m.h = up * 1.7 + scr * 0.12;
        m.g = 0.75;
    } else if (k == 20) {   // map lines
        float v = (fbm(uv, 3, 4, 5) + 0.5) * 13, w = max(length(float2(ddx(v), ddy(v))), 1e-4);
        float l = abs(frac(v - 0.5) - 0.5) / w, L = abs(frac(v / 4 - 0.5) - 0.5) / (w / 4);
        float unit0 = 1 / px;
        float a = smoothstep(0.75 * unit0 + 1, 0.35 * unit0, l) * 0.55, b = smoothstep(1.15 * unit0 + 1, 0.7 * unit0, L);
        m.c = lerp(float3(0.74, 0.75, 0.76), float3(0.30, 0.33, 0.38), saturate(max(a, b)));
    } else if (k == 21) {   // linen
        float2 p = uv * 32;
        int2 i = int2(floor(p));
        float2 f = frac(p);
        bool up = (i.x + i.y) & 1;
        float a = sin((up ? f.x : f.y) * 3.14159), l = sin((up ? f.y : f.x) * 3.14159), th = rnd(rep(up ? int2(i.x, 0) : int2(0, i.y), 32), up ? 3 : 4).x;
        m.c = float3(0.74, 0.70, 0.62) * (0.62 + 0.42 * a * (0.55 + 0.45 * l)) * (0.86 + 0.22 * th) * (1 + fine * 0.18);
        m.h = a * (0.5 + 0.5 * l) * 0.9;
    } else if (k == 22) {   // slate
        float2 w = uv + float2(fbm(uv, 6, 4, 5), fbm(uv, 6, 4, 9)) * 0.03;
        float3 a = cells(w, int2(5, 7), 7, 0.9);
        float n = fbm(w + a.z, int2(8, 5), 6, 13), st = floor((n + 0.6) * 7) / 7;
        float gap = smoothstep(0.012, 0.045, a.y);
        m.c = float3(0.27, 0.295, 0.33) * (0.85 + a.z * 0.40 + st * 0.35 + fine * 0.10) * lerp(0.45, 1, gap);
        m.h = st * 2.6 + n * 1.2 + gap * 1.4 + a.z * 0.8;
        m.g = 0.40 * gap;
    }
    m.c = saturate(m.c);
    m.g = saturate(m.g);
    return m;
}

struct Out { float4 c : SV_Target0; float h : SV_Target1; };

Out PsSurface(float4 at : SV_Position) {   // first the colours and the height
    Mat m = surface(int(kind), at.xy / size * part, units * part / size);
    Out o;
    o.c = float4(m.c, m.g);
    o.h = m.h;
    return o;
}

Texture2D made : register(t0);
Texture2D high : register(t1);

float3 bent(int2 p) {   // then the relief from the heights next to each other
    int n = int(size);
    float px = units * part / size;
    int2 e = part < 1 ? min(p + 1, n - 1) : (p + 1) % n;
    float h = high.Load(int3(p, 0)).r;
    return normalize(float3((h - high.Load(int3(e.x, p.y, 0)).r) / px, (h - high.Load(int3(p.x, e.y, 0)).r) / px, 1));
}
float4 PsSurfaceBent(float4 at : SV_Position) : SV_Target { return float4(bent(int2(at.xy)).xy * 0.5 + 0.5, 0, 1); }

float4 PsSurfacePacked(float4 at : SV_Position) : SV_Target {   // all a wall needs in one picture
    float4 m = made.Load(int3(at.xy, 0));
    return packO.z > 0 ? m : float4(dot(m, packA) + packO.x, dot(m, packB) + packO.y, bent(int2(at.xy)).xy * 0.5 + 0.5);
}

float4 PsSurfaceView(float4 at : SV_Position) : SV_Target {   // a piece of it with a lamp above, for the menu
    float4 m = made.Load(int3(at.xy, 0));
    float3 n = bent(int2(at.xy)), L = normalize(float3(-0.45, -0.6, 0.75)), H = normalize(L + float3(0, 0, 1));
    n = normalize(float3(n.xy, n.z * 1.2));
    float3 c = lerp(m.rgb, tint.rgb * dot(m.rgb, float3(0.3, 0.59, 0.11)) * 1.6, tint.a);
    c = c * (0.42 + 0.85 * saturate(dot(n, L))) + pow(saturate(dot(n, H)), 40) * m.a * 0.30;
    return float4(saturate(c), 1);
}
