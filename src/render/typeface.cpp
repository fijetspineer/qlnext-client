#include "render/typeface.h"
#include <windows.h>
#include <cmath>
#include <map>

namespace {
    constexpr float H = 700;   // of a capital, in thousandths of the size
    struct Dot { float x, y; bool on; };
    struct Letter { std::vector<std::vector<Dot>> lines; float width = 0, left = 0, right = 0; };

    // A corner of an outline: where it is, and how much of it is rounded away before and after it.
    struct At { float x, y, a = 0, b = 0; };

    struct Pen {
        const FaceStyle& s;
        float V, T, W, R, I;
        std::map<char32_t, Letter> all;

        explicit Pen(const FaceStyle& st) : s(st), V(st.up), T(st.level), W(st.wide), R(st.corner), I(st.inner) {}

        // An outline through these corners. Going round with the clock it is filled, against it a hole.
        std::vector<Dot> line(const std::vector<At>& p) const {
            std::vector<Dot> o;
            const size_t n = p.size();
            for (size_t i = 0; i < n; i++) {
                const At &c = p[i], &q = p[(i + n - 1) % n], &z = p[(i + 1) % n];
                if (c.a <= 0) { o.push_back({c.x, c.y, true}); continue; }
                const float lq = std::hypot(c.x - q.x, c.y - q.y), lz = std::hypot(z.x - c.x, z.y - c.y);
                const float ra = std::min(c.a, lq), rb = std::min(c.b > 0 ? c.b : c.a, lz);
                const float ax = (c.x - q.x) / lq, ay = (c.y - q.y) / lq, bx = (z.x - c.x) / lz, by = (z.y - c.y) / lz;
                // a quarter of |x|^n + |y|^n = 1 between where the rounding starts and ends, in four pieces
                const float mx = c.x - ax * ra + bx * rb, my = c.y - ay * ra + by * rb, k = 2 / s.bend;
                auto at = [&](float t) {
                    const float u = std::pow(std::cos(t), k), v = std::pow(std::sin(t), k);
                    return At{mx - bx * rb * u + ax * ra * v, my - by * rb * u + ay * ra * v};
                };
                auto way = [&](float t) {   // the direction it runs in there
                    if (t < 0.01f) return At{ax, ay};
                    if (t > 1.56f) return At{bx, by};
                    const float u = std::pow(std::cos(t), k - 1) * std::sin(t), v = std::pow(std::sin(t), k - 1) * std::cos(t);
                    return At{bx * rb * u + ax * ra * v, by * rb * u + ay * ra * v};
                };
                const int parts = 4;
                for (int j = 0; j <= parts; j++) {
                    const float t = 1.5707963f * float(j) / parts;
                    const At e = j == 0 ? At{c.x - ax * ra, c.y - ay * ra} : j == parts ? At{c.x + bx * rb, c.y + by * rb} : at(t);
                    if (j) {
                        const float t0 = 1.5707963f * float(j - 1) / parts;
                        const At s0 = j == 1 ? At{c.x - ax * ra, c.y - ay * ra} : at(t0), d0 = way(t0), d1 = way(t);
                        const float det = d0.x * d1.y - d0.y * d1.x;
                        if (std::fabs(det) > 1e-5f) {
                            const float f = ((e.x - s0.x) * d1.y - (e.y - s0.y) * d1.x) / det;
                            o.push_back({s0.x + d0.x * f, s0.y + d0.y * f, false});
                        }
                    }
                    o.push_back({e.x, e.y, true});
                }
            }
            return o;
        }

        void put(char32_t c, float width, float left, float right, std::vector<std::vector<At>> lines) {
            Letter l;
            l.width = width;
            l.left = left;
            l.right = right;
            for (auto& p : lines) l.lines.push_back(line(p));
            all[c] = std::move(l);
        }

        void draw() {
            const float w = W, r = R, i = I, S = s.gap, O = s.gap * 0.62f, D = s.gap * 0.16f;   // air beside something straight, round, leaning
            auto X = [&](float v) { return v * w; };   // widths grow with the face, stems do not
            auto hole = [&](float x0, float y0, float x1, float y1) { return std::vector<At>{{x0, y0, i}, {x1, y0, i}, {x1, y1, i}, {x0, y1, i}}; };
            auto square = [&](float x0, float y0, float x1, float y1) { return std::vector<At>{{x0, y0}, {x0, y1}, {x1, y1}, {x1, y0}}; };
            const float t = T, v = V, mid = 0.94f * T, slit = H * 0.09f;
            {   // A
                const float b = X(850), k = (b / 2 - v * 0.60f) / H, f = v * 1.20f, y0 = 0.80f * t, y1 = y0 + 0.86f * t;
                const float in = f + 0.0f, ax = b / 2;
                const float top = (ax - in) / k;
                put('A', b, D, D, {{{0, 0}, {k * H, H}, {b - k * H, H}, {b, 0}, {b - in, 0}, {b - in - k * y0, y0}, {in + k * y0, y0}, {in, 0}},
                    {{in + k * y1, y1}, {b - in - k * y1, y1}, {ax, top}}});
            }
            {   // B
                const float a = X(715), b = X(745), m = H * 0.525f, n = 96;
                put('B', b, S, O, {{{0, 0}, {0, H}, {a, H, r}, {a, m, n}, {a - n, m}, {b, m, n}, {b, 0, r}},
                    hole(v, m + mid / 2, a - v, H - t), hole(v, t, b - v, m - mid / 2)});
            }
            const float open = H * 0.17f;   // how far C and G are open
            {
                const float b = X(765), m = H / 2;
                put('C', b, O, O * 0.8f, {{{0, 0, r}, {0, H, r}, {b, H, r}, {b, m + open / 2 + 20}, {b - v, m + open / 2 + 20}, {b - v, H - t, i}, {v, H - t, i}, {v, t, i}, {b - v, t, i},
                    {b - v, m - open / 2 - 20}, {b, m - open / 2 - 20}, {b, 0, r}}});
            }
            {
                const float b = X(785);
                put('D', b, S, O, {{{0, 0}, {0, H}, {b, H, r * 1.12f}, {b, 0, r * 1.12f}}, {{v, t}, {b - v, t, i * 1.2f}, {b - v, H - t, i * 1.2f}, {v, H - t}}});
            }
            {
                const float b = X(655), m = H * 0.505f, a = b - 34;
                put('E', b, S, D * 1.6f, {{{0, 0}, {0, H}, {b, H}, {b, H - t}, {v, H - t}, {v, m + mid / 2}, {a, m + mid / 2}, {a, m - mid / 2}, {v, m - mid / 2}, {v, t}, {b, t}, {b, 0}}});
                const float q = X(630), mf = H * 0.46f;
                put('F', q, S, D, {{{0, 0}, {0, H}, {q, H}, {q, H - t}, {v, H - t}, {v, mf + mid / 2}, {q - 34, mf + mid / 2}, {q - 34, mf - mid / 2}, {v, mf - mid / 2}, {v, 0}}});
            }
            {
                const float b = X(790), m = H / 2, g = m + 0.42f * t;
                put('G', b, O, O, {{{0, 0, r}, {0, H, r}, {b, H, r}, {b, g + open * 0.62f}, {b - v, g + open * 0.62f}, {b - v, H - t, i}, {v, H - t, i}, {v, t, i}, {b - v, t, i * 0.6f},
                    {b - v, g - mid}, {b * 0.54f, g - mid}, {b * 0.54f, g}, {b, g}, {b, 0, r}}});
            }
            {
                const float b = X(785), m = H * 0.505f;
                put('H', b, S, S, {{{0, 0}, {0, H}, {v, H}, {v, m + mid / 2}, {b - v, m + mid / 2}, {b - v, H}, {b, H}, {b, 0}, {b - v, 0}, {b - v, m - mid / 2}, {v, m - mid / 2}, {v, 0}}});
            }
            put('I', v, S, S, {square(0, 0, v, H)});
            {
                const float b = X(630);
                put('J', b, D * 1.6f, S, {{{0, 0, r}, {0, H * 0.36f}, {v, H * 0.36f}, {v, t, i}, {b - v, t, i}, {b - v, H}, {b, H}, {b, 0, r}}});
            }
            {   // K
                const float b = X(810), j = v * 1.32f, k = (b - j - v * 1.26f) / (H * 0.5f), h = v * 1.36f;
                const float y0 = H * 0.5f, up = y0 + 0.36f * t, lo = y0 - 0.36f * t;
                const float x0 = b - h - k * (H - up), xm = b - 24 - k * (H - y0);
                put('K', b, S, D * 0.4f, {{{0, 0}, {0, H}, {v, H}, {v, up}, {x0 - 24, up}, {b - h - 24, H}, {b - 24, H}, {xm, y0}, {b, 0}, {b - h, 0}, {x0, lo}, {v, lo}, {v, 0}}});
            }
            {
                const float b = X(620);
                put('L', b, S, D, {{{0, 0}, {0, H}, {v, H}, {v, t}, {b, t}, {b, 0}}});
            }
            {   // M
                const float b = X(985), c = b / 2, f = v * 1.36f, dip = H * 0.50f, k = (c - f) / (H - dip), z = v * 0.38f;
                const float yi = (c - z - v) / k;
                put('M', b, S, S, {{{0, 0}, {0, H}, {f, H}, {c, dip}, {b - f, H}, {b, H}, {b, 0}, {b - v, 0}, {b - v, yi}, {c + z, 0}, {c - z, 0}, {v, yi}, {v, 0}}});
            }
            {   // N
                const float b = X(805), f = v * 1.22f, k = 0.80f * w / 1.0f;
                const float x1 = b - v, y1 = H - (x1 - f) / k;
                put('N', b, S, S, {{{0, 0}, {0, H}, {f, H}, {x1, y1}, {x1, H}, {b, H}, {b, 0}, {b - f, 0}, {v, H - y1}, {v, 0}}});
            }
            const float bo = X(805);
            put('O', bo, O, O, {{{0, 0, r}, {0, H, r}, {bo, H, r}, {bo, 0, r}}, hole(v, t, bo - v, H - t)});
            {   // P and R share their bowl
                const float b = X(730), y = H * 0.325f, q = r * 0.86f;
                put('P', b, S, O * 0.6f, {{{0, 0}, {0, H}, {b, H, r}, {b, y, q}, {v, y}, {v, 0}}, {{v, y + mid}, {b - v, y + mid, i}, {b - v, H - t, i}, {v, H - t}}});
                const float c = X(765), y2 = H * 0.345f, l = v * 1.26f, k = 0.70f * w;
                put('R', c, S, D * 0.8f, {{{0, 0}, {0, H}, {b + 6, H, r}, {b + 6, y2, q * 0.92f}, {c - k * y2, y2}, {c, 0}, {c - l, 0}, {c - l - k * y2, y2}, {v, y2}, {v, 0}},
                    {{v, y2 + mid}, {b + 6 - v, y2 + mid, i}, {b + 6 - v, H - t, i}, {v, H - t}}});
            }
            {   // Q: the sign of the program. Its stroke keeps a distance from the ring.
                const float k = 0.541f, y = 0.44f * H, gap = 50, st = v * 1.10f, x0 = bo * 0.45f, z = -0.17f * H;
                auto edge = [&](float yy) { return x0 + (y - yy) * k; };
                const float gx = gap * 1.137f, yc = y + gap;
                const std::vector<At> ring{{edge(0) - gx, 0}, {0, 0, r}, {0, H, r}, {bo, H, r}, {bo, yc}, {bo - v, yc}, {bo - v, H - t, i}, {v, H - t, i}, {v, t, i}, {edge(t) - gx, t}};
                const std::vector<At> stroke{{edge(y), y}, {edge(y) + st, y}, {edge(z) + st, z}, {edge(z), z}};
                put('Q', bo + 26, O, O - 26, {ring, stroke});
                put(0xE000, bo + 26, O, O - 26, {ring});   // and in two parts, for two colours
                put(0xE001, bo + 26, O, O - 26, {stroke});
            }
            {   // S
                const float b = X(745), m = H * 0.503f, lo = m - mid / 2, hi = m + mid / 2, q = r * 0.80f;
                put('S', b, O * 0.8f, O * 0.8f, {{{0, 0, r, q}, {0, lo - slit}, {v, lo - slit}, {v, t, i * 0.7f}, {b - v, t, i}, {b - v, lo, i}, {0, lo, q}, {0, H, r}, {b, H, r, q}, {b, hi + slit},
                    {b - v, hi + slit}, {b - v, H - t, i * 0.7f}, {v, H - t, i}, {v, hi, i}, {b, hi, q}, {b, 0, r}}});
            }
            {
                const float b = X(725), c = b / 2;
                put('T', b, D * 1.8f, D * 1.8f, {{{0, H - t}, {0, H}, {b, H}, {b, H - t}, {c + v / 2, H - t}, {c + v / 2, 0}, {c - v / 2, 0}, {c - v / 2, H - t}}});
            }
            {
                const float b = X(785);
                put('U', b, S * 0.94f, S * 0.94f, {{{0, 0, r}, {0, H}, {v, H}, {v, t, i}, {b - v, t, i}, {b - v, H}, {b, H}, {b, 0, r}}});
            }
            {   // V
                const float b = X(835), f = v * 1.20f, z = v * 0.64f, k = (b / 2 - z) / H;
                put('V', b, D, D, {{{0, H}, {f, H}, {b / 2, H - (b / 2 - f) / k}, {b - f, H}, {b, H}, {b / 2 + z, 0}, {b / 2 - z, 0}}});
            }
            {   // W
                const float b = X(1190), k = 0.30f * w, f = v * 1.12f, l = k * H, z = v * 1.20f;   // l: how far one stroke leans, z: a foot
                const float in = f + (b / 2 - z * 0.50f - 0 - f) / 2, yi = H - (in - f) / k, c = b / 2;
                const float top = (c - l - z) / k;
                put('W', b, D, D, {{{0, H}, {f, H}, {in, yi}, {c - z * 0.50f, H}, {c + z * 0.50f, H}, {b - in, yi}, {b - f, H}, {b, H}, {b - l, 0}, {b - l - z, 0}, {c, top}, {l + z, 0}, {l, 0}}});
            }
            {   // X
                const float b = X(835), f = v * 1.32f, c = b / 2, m = H / 2, k = (c - f * 0.52f) / m, y = m + (c - f) / k - m;
                put('X', b, D, D, {{{0, H}, {f, H}, {c, H - y}, {b - f, H}, {b, H}, {c + f * 0.52f, m}, {b, 0}, {b - f, 0}, {c, y}, {f, 0}, {0, 0}, {c - f * 0.52f, m}}});
            }
            {   // Y
                const float b = X(805), f = v * 1.28f, c = b / 2, y = H * 0.345f, k = (c - v / 2) / (H - y);
                put('Y', b, D * 0.6f, D * 0.6f, {{{0, H}, {f, H}, {c, H - (c - f) / k}, {b - f, H}, {b, H}, {c + v / 2, y}, {c + v / 2, 0}, {c - v / 2, 0}, {c - v / 2, y}}});
            }
            {
                const float b = X(705), f = v * 1.42f, y = t * 0.94f;
                put('Z', b, D * 1.4f, D * 1.4f, {{{0, H - t}, {0, H}, {b, H}, {b, H - y}, {f, t}, {b, t}, {b, 0}, {0, 0}, {0, y}, {b - f, H - t}}});
            }
            // ---- figures: all as wide as each other, so numbers do not jump when they count ----
            const float n = X(700), box = n + 2 * O * 0.9f, ni = i * 0.9f;
            auto fig = [&](char c, float b, std::vector<std::vector<At>> l) { put(char32_t(c), b, (box - b) / 2, (box - b) / 2, std::move(l)); };
            fig('0', n, {{{0, 0, r}, {0, H, r}, {n, H, r}, {n, 0, r}}, hole(v, t, n - v, H - t)});
            {
                const float b = v * 1.78f;
                fig('1', b, {{{b - v, 0}, {b - v, H - t * 1.30f}, {0, H - t * 1.75f}, {0, H - t * 0.72f}, {b - v * 0.80f, H}, {b, H}, {b, 0}}});
            }
            {
                const float m = H * 0.50f, lo = m - mid / 2, hi = m + mid / 2, q = r * 0.80f;
                fig('2', n, {{{0, 0}, {0, hi, q}, {n - v, hi, ni}, {n - v, H - t, ni}, {v, H - t, ni * 0.7f}, {v, hi + slit}, {0, hi + slit}, {0, H, q, r}, {n, H, r}, {n, lo, q}, {v, lo, ni}, {v, t}, {n, t}, {n, 0}}});
                const float e = 92, a = n - 14, d = n * 0.34f;
                fig('3', n, {{{0, 0, r, q}, {0, lo - slit * 0.9f}, {v, lo - slit * 0.9f}, {v, t, ni * 0.7f}, {n - v, t, ni}, {n - v, lo, ni}, {d, lo}, {d, hi}, {a - v, hi, ni}, {a - v, H - t, ni}, {v, H - t, ni * 0.7f},
                    {v, hi + slit * 0.9f}, {0, hi + slit * 0.9f}, {0, H, q, r}, {a, H, r}, {a, m, e}, {a - e, m}, {n, m, e}, {n, 0, r}}});
                const float t5 = H * 0.605f;   // the top of the bowl of 5
                fig('5', n, {{{0, 0, r, q}, {0, H * 0.29f}, {v, H * 0.29f}, {v, t, ni * 0.7f}, {n - v, t, ni}, {n - v, t5 - mid, ni}, {0, t5 - mid}, {0, H}, {n - 26, H}, {n - 26, H - t}, {v, H - t}, {v, t5}, {n, t5, r}, {n, 0, r}}});
                const float y6 = H * 0.61f;
                fig('6', n, {{{0, 0, r}, {0, H, r}, {n - 12, H, r, q}, {n - 12, y6 + slit * 0.8f}, {n - 12 - v, y6 + slit * 0.8f}, {n - 12 - v, H - t, ni * 0.7f}, {v, H - t, ni}, {v, y6}, {n, y6, r}, {n, 0, r}},
                    hole(v, t, n - v, y6 - mid)});
                const float y9 = H - y6;
                fig('9', n, {{{n, H, r}, {n, 0, r}, {12, 0, r, q}, {12, y9 - slit * 0.8f}, {12 + v, y9 - slit * 0.8f}, {12 + v, t, ni * 0.7f}, {n - v, t, ni}, {n - v, y9}, {0, y9, r}, {0, H, r}},
                    hole(v, y9 + mid, n - v, H - t)});
                fig('8', n, {{{0, 0, r}, {0, m, e}, {e, m}, {10, m, e}, {10, H, r}, {n - 10, H, r}, {n - 10, m, e}, {n - e, m}, {n, m, e}, {n, 0, r}},
                    hole(10 + v, hi - 6, n - 10 - v, H - t), hole(v, t, n - v, lo + 6)});
            }
            {   // 4
                const float b = X(745), x1 = b - v * 0.72f, x0 = x1 - v, y0 = H * 0.205f, y1 = y0 + mid, k = (x0 - v * 0.42f) / (H - y1);
                fig('4', b, {{{0, y0}, {0, y1}, {x0 - v * 0.42f, H}, {x1, H}, {x1, y1}, {b, y1}, {b, y0}, {x1, y0}, {x1, 0}, {x0, 0}, {x0, y0}},
                    {{x0, y1}, {x0, y1 + (x0 - v * 1.10f) / k}, {v * 1.10f, y1}}});
            }
            {
                const float b = X(675), f = v * 1.26f, k = (b * 0.62f) / (H - t);
                fig('7', b, {{{0, H - t}, {0, H}, {b, H}, {b, H - t * 0.96f}, {b - k * (H - t * 0.96f), 0}, {b - k * (H - t * 0.96f) - f, 0}, {b - k * (H - t * 0.96f) - f + k * (H - t), H - t}}});
            }
            // ---- signs ----
            const float d = v * 0.96f, dh = t * 1.12f;
            put('.', d, S * 0.8f, S * 0.8f, {square(0, 0, d, dh)});
            put(',', d, S * 0.8f, S * 0.8f, {{{0, 0}, {0, dh}, {d, dh}, {d, 0}, {d * 0.62f, -t * 0.82f}, {d * 0.08f, -t * 0.82f}, {d * 0.40f, 0}}});
            put(':', d, S * 0.8f, S * 0.8f, {square(0, 60, d, 60 + dh), square(0, H - 60 - dh, d, H - 60)});
            put('-', X(330), S * 0.7f, S * 0.7f, {square(0, H / 2 - mid / 2, X(330), H / 2 + mid / 2)});
            put(0x2013, X(470), S * 0.6f, S * 0.6f, {square(0, H / 2 - mid / 2, X(470), H / 2 + mid / 2)});
            put('_', X(500), 20, 20, {square(0, -t, X(500), 0)});
            put('\'', v * 0.8f, S * 0.7f, S * 0.7f, {square(0, H * 0.60f, v * 0.8f, H)});
            put('/', X(460), 10, 10, {{{0, -30}, {X(460) - v * 0.98f, H + 30}, {X(460), H + 30}, {v * 0.98f, -30}}});
            put('!', d, S * 0.9f, S * 0.9f, {square(0, 0, d, dh), {{0, H}, {d, H}, {d * 0.88f, dh + 58}, {d * 0.12f, dh + 58}}});
            {
                const float b = X(560), c = b / 2, m = H / 2, e = mid / 2;
                put('+', b, S * 0.5f, S * 0.5f, {{{0, m - e}, {0, m + e}, {c - v * 0.45f, m + e}, {c - v * 0.45f, m + c}, {c + v * 0.45f, m + c}, {c + v * 0.45f, m + e}, {b, m + e}, {b, m - e},
                    {c + v * 0.45f, m - e}, {c + v * 0.45f, m - c}, {c - v * 0.45f, m - c}, {c - v * 0.45f, m - e}}});
            }
            {   // %
                const float a = X(400), y = H * 0.44f, u = v * 0.64f, q = t * 0.70f, z = r * 0.62f, g = X(350), b = a * 2 + g * 0.72f, x = b - a;
                auto small = [&](float x0, float y0) { return std::vector<At>{{x0, y0, z}, {x0, y0 + y, z}, {x0 + a, y0 + y, z}, {x0 + a, y0, z}}; };
                auto in = [&](float x0, float y0) { return std::vector<At>{{x0 + u, y0 + q, i * 0.6f}, {x0 + a - u, y0 + q, i * 0.6f}, {x0 + a - u, y0 + y - q, i * 0.6f}, {x0 + u, y0 + y - q, i * 0.6f}}; };
                const float s0 = b / 2 - g * 0.62f, s1 = b / 2 + g * 0.62f, th = v * 0.40f;
                put('%', b, O, O, {small(0, H - y), in(0, H - y), small(x, 0), in(x, 0), {{s0 - th, 0}, {s1 - th, H}, {s1 + th, H}, {s0 + th, 0}}});
            }
            {   // ?
                const float b = X(650), m = H * 0.46f, q = r * 0.85f, c = b * 0.50f;
                put('?', b, O * 0.6f, O * 0.6f, {square(c - d / 2, 0, c + d / 2, dh), {{c - v / 2, dh + 56}, {c - v / 2, m + mid / 2}, {b - v, m + mid / 2, i * 0.8f}, {b - v, H - t, i * 0.8f}, {v, H - t, i * 0.6f}, {v, H * 0.64f}, {0, H * 0.64f},
                    {0, H, q, r}, {b, H, r}, {b, m - mid / 2, q}, {c + v / 2, m - mid / 2}, {c + v / 2, dh + 56}}});
            }
            put(0xB0, X(330), 20, 20, {{{0, H - X(330), r * 0.7f}, {0, H, r * 0.7f}, {X(330), H, r * 0.7f}, {X(330), H - X(330), r * 0.7f}},
                {{v * 0.5f, H - X(330) + t * 0.6f, 20}, {X(330) - v * 0.5f, H - X(330) + t * 0.6f, 20}, {X(330) - v * 0.5f, H - t * 0.6f, 20}, {v * 0.5f, H - t * 0.6f, 20}}});
            {
                Letter blank;
                blank.width = 0;
                blank.left = 130 + 150 * w;
                all[' '] = blank;
                all[0xA0] = blank;
            }
            for (char32_t c = 'A'; c <= 'Z'; c++) all[c + 32] = all[c];   // there is only one size of letter
        }
    };

    struct Out {
        Bytes b;
        void u8_(int v) { b.push_back(u8(v)); }
        void u16_(int v) { b.push_back(u8(v >> 8)); b.push_back(u8(v)); }
        void u32_(u32 v) { u16_(int(v >> 16)); u16_(int(v & 0xffff)); }
        void pad() { while (b.size() & 3) b.push_back(0); }
    };
}

Bytes buildFace(const FaceStyle& style) {
    Pen pen(style);
    pen.draw();
    // glyph 0 is what is shown for anything missing: nothing
    std::vector<const Letter*> order{&pen.all[' ']};
    std::vector<std::pair<char32_t, int>> codes;
    std::map<const Letter*, int> known;
    for (auto& [c, l] : pen.all) { codes.push_back({c, int(order.size())}); order.push_back(&l); }
    Out glyf, loca, hmtx;
    int most = 0, lines = 0, x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999, widest = 0;
    auto R = [](float v) { return int(std::lround(v)); };
    for (auto* l : order) {
        loca.u32_(u32(glyf.b.size()));
        const int adv = R(l->left + l->width + l->right), lsb = R(l->left);
        widest = std::max(widest, adv);
        float first = 1e9f;
        for (auto& s : l->lines) for (auto& d : s) first = std::min(first, d.x);
        hmtx.u16_(adv);
        hmtx.u16_(l->lines.empty() ? 0 : lsb + R(first));
        if (l->lines.empty()) continue;
        std::vector<std::pair<int, int>> pts;
        std::vector<int> ends;
        std::vector<u8> on;
        int a0 = 9999, b0 = 9999, a1 = -9999, b1 = -9999;
        for (auto& s : l->lines) {
            for (auto& d : s) {
                const int x = R(d.x + l->left), y = R(d.y);
                pts.push_back({x, y});
                on.push_back(d.on);
                a0 = std::min(a0, x); a1 = std::max(a1, x); b0 = std::min(b0, y); b1 = std::max(b1, y);
            }
            ends.push_back(int(pts.size()) - 1);
        }
        x0 = std::min(x0, a0); x1 = std::max(x1, a1); y0 = std::min(y0, b0); y1 = std::max(y1, b1);
        most = std::max(most, int(pts.size()));
        lines = std::max(lines, int(ends.size()));
        glyf.u16_(int(ends.size()));
        glyf.u16_(a0); glyf.u16_(b0); glyf.u16_(a1); glyf.u16_(b1);
        for (int e : ends) glyf.u16_(e);
        glyf.u16_(0);
        for (u8 o : on) glyf.u8_(o ? 1 : 0);
        int was = 0;
        for (auto& p : pts) { glyf.u16_(p.first - was); was = p.first; }
        was = 0;
        for (auto& p : pts) { glyf.u16_(p.second - was); was = p.second; }
        glyf.pad();
    }
    loca.u32_(u32(glyf.b.size()));
    const int n = int(order.size());
    const int up = 930, down = 230;
    Out head, hhea, maxp, os2, post, name, cmap;
    head.u32_(0x00010000); head.u32_(0x00010000); head.u32_(0); head.u32_(0x5F0F3CF5); head.u16_(0x000B); head.u16_(1000);
    head.u32_(0); head.u32_(0xE0000000); head.u32_(0); head.u32_(0xE0000000);
    head.u16_(x0); head.u16_(y0); head.u16_(x1); head.u16_(y1); head.u16_(1); head.u16_(6); head.u16_(2); head.u16_(1); head.u16_(0);
    hhea.u32_(0x00010000); hhea.u16_(up); hhea.u16_(-down); hhea.u16_(0); hhea.u16_(widest); hhea.u16_(0); hhea.u16_(0); hhea.u16_(x1);
    hhea.u16_(1); hhea.u16_(0); hhea.u16_(0); for (int k = 0; k < 4; k++) hhea.u16_(0); hhea.u16_(0); hhea.u16_(n);
    maxp.u32_(0x00010000); maxp.u16_(n); maxp.u16_(most); maxp.u16_(lines); maxp.u16_(0); maxp.u16_(0); maxp.u16_(1);
    for (int k = 0; k < 8; k++) maxp.u16_(0);
    os2.u16_(3); os2.u16_(600); os2.u16_(900); os2.u16_(5); os2.u16_(0);
    for (int v : {650, 700, 0, 140, 650, 700, 0, 480, 50, 300}) os2.u16_(v);
    os2.u16_(0); for (int k = 0; k < 10; k++) os2.u8_(0); for (int k = 0; k < 4; k++) os2.u32_(k ? 0 : 1);
    for (char c : {'Q', 'N', 'X', 'T'}) os2.u8_(c);
    os2.u16_(0x40); os2.u16_(32); os2.u16_(0x2013); os2.u16_(up); os2.u16_(-down); os2.u16_(0); os2.u16_(up); os2.u16_(down);
    os2.u32_(1); os2.u32_(0); os2.u16_(int(H)); os2.u16_(int(H)); os2.u16_(0); os2.u16_(32); os2.u16_(1);
    post.u32_(0x00030000); post.u32_(0); post.u16_(-100); post.u16_(50); for (int k = 0; k < 5; k++) post.u32_(0);
    {
        const std::wstring family = style.name;
        const std::pair<int, std::wstring> say[] = {{1, family}, {2, L"Regular"}, {3, family + L" 1"}, {4, family}, {5, L"Version 1"}, {6, L"QN-" + family.substr(3)}};
        name.u16_(0); name.u16_(int(std::size(say))); name.u16_(int(6 + 12 * std::size(say)));
        int at = 0;
        for (auto& [id, t] : say) {
            name.u16_(3); name.u16_(1); name.u16_(0x409); name.u16_(id); name.u16_(int(t.size()) * 2); name.u16_(at);
            at += int(t.size()) * 2;
        }
        for (auto& [id, t] : say) for (wchar_t c : t) name.u16_(c);
    }
    {   // one piece for every run of letters that follow each other
        struct Run { int from, to, first; };
        std::vector<Run> runs;
        for (auto& [c, g] : codes) {
            if (!runs.empty() && int(c) == runs.back().to + 1 && g == runs.back().first + int(c) - runs.back().from) runs.back().to = int(c);
            else runs.push_back({int(c), int(c), g});
        }
        runs.push_back({0xffff, 0xffff, 0});
        const int k = int(runs.size());
        int e = 0;
        while ((2 << e) <= k) e++;
        cmap.u16_(0); cmap.u16_(1); cmap.u16_(3); cmap.u16_(1); cmap.u32_(12);
        cmap.u16_(4); cmap.u16_(16 + 8 * k); cmap.u16_(0); cmap.u16_(k * 2); cmap.u16_(2 << e); cmap.u16_(e); cmap.u16_(k * 2 - (2 << e));
        for (auto& r : runs) cmap.u16_(r.to);
        cmap.u16_(0);
        for (auto& r : runs) cmap.u16_(r.from);
        for (auto& r : runs) cmap.u16_(r.from == 0xffff ? 1 : r.first - r.from);
        for (int j = 0; j < k; j++) cmap.u16_(0);
    }
    std::vector<std::pair<const char*, Out*>> t = {{"OS/2", &os2}, {"cmap", &cmap}, {"glyf", &glyf}, {"head", &head}, {"hhea", &hhea},
        {"hmtx", &hmtx}, {"loca", &loca}, {"maxp", &maxp}, {"name", &name}, {"post", &post}};
    auto sum = [](const Bytes& b) {
        u32 s = 0;
        for (size_t i = 0; i < b.size(); i += 4) {
            u32 v = 0;
            for (size_t k = 0; k < 4; k++) v = v << 8 | (i + k < b.size() ? b[i + k] : 0);
            s += v;
        }
        return s;
    };
    Out f;
    const int k = int(t.size());
    f.u32_(0x00010000); f.u16_(k); f.u16_(128); f.u16_(3); f.u16_(k * 16 - 128);
    u32 at = u32(12 + 16 * k);
    for (auto& [tag, o] : t) {
        for (int j = 0; j < 4; j++) f.u8_(tag[j]);
        f.u32_(sum(o->b)); f.u32_(at); f.u32_(u32(o->b.size()));
        at += u32((o->b.size() + 3) & ~size_t(3));
    }
    size_t headAt = 0;
    for (auto& [tag, o] : t) {
        if (!strcmp(tag, "head")) headAt = f.b.size();
        f.b.insert(f.b.end(), o->b.begin(), o->b.end());
        f.pad();
    }
    const u32 fix = 0xB1B0AFBAu - sum(f.b);
    for (size_t j = 0; j < 4; j++) f.b[headAt + 8 + j] = u8(fix >> (24 - 8 * j));
    return f.b;
}

static constexpr FaceStyle kWide{kFaceWide, 196, 150, 1.0f, 232, 64, 2.45f, 58}, kSlim{kFaceSlim, 158, 126, 0.74f, 176, 50, 2.45f, 50};

void loadFaces() {
    static const bool once = [] {
        for (auto& s : {kWide, kSlim}) {
            Bytes b = buildFace(s);
            DWORD n = 0;
            AddFontMemResourceEx(b.data(), DWORD(b.size()), nullptr, &n);
        }
        return true;
    }();
    (void)once;
}

std::vector<std::vector<Vec2>> faceOutline(char32_t c) {
    Pen pen(kWide);
    pen.draw();
    std::vector<std::vector<Vec2>> v;
    for (auto& l : pen.all[c].lines) {
        auto& o = v.emplace_back();
        for (size_t i = 0; i < l.size(); i++) {
            const Dot &p = l[i], &q = l[(i + 1) % l.size()], &was = l[(i + l.size() - 1) % l.size()];
            if (p.on) { o.push_back({p.x, p.y}); continue; }
            for (float t : {0.25f, 0.5f, 0.75f}) {   // a bend between two points that lie on the line
                const float a = (1 - t) * (1 - t), b = 2 * t * (1 - t), e = t * t;
                o.push_back({was.x * a + p.x * b + q.x * e, was.y * a + p.y * b + q.y * e});
            }
        }
    }
    return v;
}

float faceKern(char32_t a, char32_t b) {
    if (a >= 'a' && a <= 'z') a -= 32;
    if (b >= 'a' && b <= 'z') b -= 32;
    if (a > 'Z' || b > 'Z' || a < '.' || b < '.') return 0;
    static const char pairs[][4] = {"LT9", "LY9", "LV8", "TA8", "AT8", "AV7", "VA7", "AY8", "YA8", "PA7", "FA6", "TJ6", "LW5", "AW4", "WA4", "RT3", "RY3", "KO2", "TO2", "OT2", "OA2", "AO2",
        "DA2", "AC2", "AG2", "YO3", "OY3", "TS2", "KS2", "XO2", "OX2", "AS1", "CA1", "RV2", "ET1", "FO2", "VO2", "OV2", "LO2", "LG2", "LC2", "T.8", "Y.8", "P.8", "V.7", "F.7", "7.6"};
    for (auto& p : pairs) if (char32_t(p[0]) == a && char32_t(p[1]) == b) return -0.012f * float(p[2] - '0');
    return 0;
}
