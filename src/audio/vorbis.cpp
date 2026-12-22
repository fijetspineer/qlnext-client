// Ogg Vorbis I decoder, written from the public specification.
#include "audio/audio.h"
#include <complex>

namespace {
    using Cpx = std::complex<float>;

    int ilog(u32 v) {
        int n = 0;
        while (v) { n++; v >>= 1; }
        return n;
    }

    struct Bits {
        const u8* d = nullptr;
        size_t n = 0;
        size_t pos = 0;
        bool eop = false;

        u32 get(int c) {
            u32 v = 0;
            for (int i = 0; i < c; i++, pos++) {
                if ((pos >> 3) >= n) { eop = true; return v; }
                v |= u32((d[pos >> 3] >> (pos & 7)) & 1) << i;
            }
            return v;
        }

        u32 peek(int c) const {
            u32 v = 0;
            size_t b = pos >> 3;
            u64 w = 0;
            for (int i = 0; i < 5; i++) if (b + size_t(i) < n) w |= u64(d[b + size_t(i)]) << (i * 8);
            v = u32((w >> (pos & 7)) & ((1ull << c) - 1));
            return v;
        }
    };

    struct Book {
        int dims = 0, entries = 0, lookup = 0, values = 0;
        bool seq = false;
        float minv = 0, delta = 0;
        std::vector<u8> len;
        std::vector<u16> mult;
        std::vector<i32> fast;
        struct Long { u32 code; int len, entry; };
        std::vector<Long> longs;
        std::vector<float> vq;
        bool single = false;
        int only = 0;

        static float unpack(u32 v) {
            double m = v & 0x1fffff;
            if (v & 0x80000000) m = -m;
            return float(std::ldexp(m, int((v >> 21) & 0x3ff) - 788));
        }

        bool build() {
            u32 avail[33] = {};
            int used = 0, k = -1;
            for (int i = 0; i < entries; i++)
                if (len[size_t(i)]) {
                    used++;
                    if (k < 0) k = i;
                }
            fast.assign(1024, -1);
            if (!used) return true;
            if (used == 1) { single = true; only = k; }
            auto put = [&](u32 code, int l, int e) {
                u32 r = 0;
                for (int b = 0; b < l; b++) if (code & (0x80000000u >> b)) r |= 1u << b;
                if (l <= 10)
                    for (u32 j = r; j < 1024; j += 1u << l) fast[j] = (e << 5) | l;
                else
                    longs.push_back({r, l, e});
            };
            put(0, len[size_t(k)], k);
            for (int i = 1; i <= len[size_t(k)]; i++) avail[i] = 1u << (32 - i);
            for (int i = k + 1; i < entries; i++) {
                int z = len[size_t(i)];
                if (!z) continue;
                int y = z;
                while (y > 0 && !avail[y]) y--;
                if (!y) return false;
                u32 r = avail[y];
                avail[y] = 0;
                put(r, z, i);
                for (int q = z; q > y; q--) avail[q] = r + (1u << (32 - q));
            }
            if (lookup) {
                vq.resize(size_t(entries) * size_t(dims));
                for (int e = 0; e < entries; e++) {
                    float last = 0;
                    u32 div = 1;
                    for (int i = 0; i < dims; i++) {
                        size_t o = lookup == 1 ? (u32(e) / div) % u32(values) : size_t(e * dims + i);
                        float v = float(mult[o]) * delta + minv + last;
                        if (seq) last = v;
                        vq[size_t(e * dims + i)] = v;
                        div *= u32(values);
                    }
                }
            }
            return true;
        }

        int decode(Bits& b) const {
            i32 f = fast[b.peek(10)];
            if (f >= 0) {
                b.pos += size_t(f & 31);
                if ((b.pos + 7) >> 3 > b.n) { b.eop = true; return -1; }
                return f >> 5;
            }
            for (auto& l : longs)
                if (b.peek(l.len) == l.code) {
                    b.pos += size_t(l.len);
                    if ((b.pos + 7) >> 3 > b.n) { b.eop = true; return -1; }
                    return l.entry;
                }
            b.eop = true;
            return -1;
        }
    };
    struct Floor {
        int parts = 0, mult = 1;
        std::vector<int> cls;
        int dim[16] = {}, sub[16] = {}, master[16] = {}, books[16][8] = {};
        std::vector<int> x, order, lo, hi;
    };
    struct Residue {
        int type = 0, begin = 0, end = 0, psize = 1, classes = 1, classbook = 0;
        std::vector<std::array<int, 8>> books;
    };
    struct Mapping {
        int submaps = 1;
        std::vector<std::pair<int, int>> couple;
        std::vector<int> mux;
        int floor[16] = {}, res[16] = {};
    };
    struct Mode { bool big = false; int mapping = 0; };

    struct Mdct {   // size n output from n/2 coefficients, through a DCT-IV on an n/4 complex FFT
        int n = 0, m = 0;
        std::vector<Cpx> tw, roots, buf;
        std::vector<int> rev;
        std::vector<float> u;

        void init(int size) {
            n = size;
            m = n / 2;
            int h = m / 2, lg = ilog(u32(h)) - 1;
            tw.resize(size_t(h));
            buf.resize(size_t(h));
            roots.resize(size_t(h));
            rev.resize(size_t(h));
            u.resize(size_t(m));
            for (int i = 0; i < h; i++) {
                double a = -3.14159265358979323846 * (8 * i + 1) / (8.0 * m);
                tw[size_t(i)] = {float(std::cos(a)), float(std::sin(a))};
                double r = -2 * 3.14159265358979323846 * i / h;
                roots[size_t(i)] = {float(std::cos(r)), float(std::sin(r))};
                int v = 0;
                for (int b = 0; b < lg; b++) if (i & (1 << b)) v |= 1 << (lg - 1 - b);
                rev[size_t(i)] = v;
            }
        }

        void run(const float* X, float* y) {
            const int h = m / 2;
            for (int i = 0; i < h; i++) buf[size_t(rev[size_t(i)])] = Cpx{X[2 * i], X[m - 1 - 2 * i]} * tw[size_t(i)];
            for (int s = 1; s < h; s *= 2)
                for (int i = 0; i < h; i += 2 * s)
                    for (int k = 0; k < s; k++) {
                        Cpx w = roots[size_t(k * (h / (2 * s)))], a = buf[size_t(i + k)], b0 = buf[size_t(i + k + s)];
                        Cpx b{b0.real() * w.real() - b0.imag() * w.imag(), b0.real() * w.imag() + b0.imag() * w.real()};
                        buf[size_t(i + k)] = a + b;
                        buf[size_t(i + k + s)] = a - b;
                    }
            for (int k = 0; k < h; k++) {
                Cpx c = buf[size_t(k)] * tw[size_t(k)];
                u[size_t(2 * k)] = c.real();
                u[size_t(m - 1 - 2 * k)] = -c.imag();
            }
            for (int i = 0; i < m / 2; i++) y[i] = u[size_t(i + m / 2)];
            for (int i = m / 2; i < 3 * m / 2; i++) y[i] = -u[size_t(3 * m / 2 - 1 - i)];
            for (int i = 3 * m / 2; i < n; i++) y[i] = -u[size_t(i - 3 * m / 2)];
        }
    };

    struct Decoder {
        int ch = 0, rate = 0, bs[2] = {};
        std::vector<Book> books;
        std::vector<Floor> floors;
        std::vector<Residue> residues;
        std::vector<Mapping> maps;
        std::vector<Mode> modes;
        Mdct mdct[2];
        std::vector<float> win[2];
        float db[256];
        std::vector<std::vector<float>> prev;
        int prevN = 0;

        bool setup(Bits b) {
            int nb = int(b.get(8)) + 1;
            books.resize(size_t(nb));
            for (auto& k : books) {
                if (b.get(24) != 0x564342) return false;
                k.dims = int(b.get(16));
                k.entries = int(b.get(24));
                if (k.entries > 1 << 20 || !k.dims) return false;
                k.len.assign(size_t(k.entries), 0);
                if (b.get(1)) {
                    int l = int(b.get(5)) + 1;
                    for (int i = 0; i < k.entries;) {
                        int c = int(b.get(ilog(u32(k.entries - i))));
                        if (i + c > k.entries || l > 32) return false;
                        while (c--) k.len[size_t(i++)] = u8(l);
                        l++;
                    }
                } else {
                    bool sp = b.get(1);
                    for (auto& l : k.len) if (!sp || b.get(1)) l = u8(b.get(5) + 1);
                }
                k.lookup = int(b.get(4));
                if (k.lookup > 2) return false;
                if (k.lookup) {
                    k.minv = Book::unpack(b.get(32));
                    k.delta = Book::unpack(b.get(32));
                    int vb = int(b.get(4)) + 1;
                    k.seq = b.get(1);
                    if (k.lookup == 1) {
                        int r = int(std::floor(std::pow(double(k.entries), 1.0 / k.dims)));
                        auto p = [&](int x) {
                            double v = 1;
                            for (int i = 0; i < k.dims; i++) v *= x;
                            return v;
                        };
                        while (p(r + 1) <= k.entries) r++;
                        while (r > 1 && p(r) > k.entries) r--;
                        k.values = r;
                    } else
                        k.values = k.entries * k.dims;
                    k.mult.resize(size_t(k.values));
                    for (auto& v : k.mult) v = u16(b.get(vb));
                }
                if (b.eop || !k.build()) return false;
            }
            for (int i = int(b.get(6)) + 1; i > 0; i--) if (b.get(16)) return false;
            floors.resize(b.get(6) + 1);
            for (auto& f : floors) {
                if (b.get(16) != 1) return false;
                f.parts = int(b.get(5));
                int mx = -1;
                for (int i = 0; i < f.parts; i++) { f.cls.push_back(int(b.get(4))); mx = std::max(mx, f.cls.back()); }
                for (int c = 0; c <= mx; c++) {
                    f.dim[c] = int(b.get(3)) + 1;
                    f.sub[c] = int(b.get(2));
                    if (f.sub[c]) f.master[c] = int(b.get(8));
                    for (int j = 0; j < 1 << f.sub[c]; j++) f.books[c][j] = int(b.get(8)) - 1;
                }
                f.mult = int(b.get(2)) + 1;
                int rb = int(b.get(4));
                f.x = {0, 1 << rb};
                for (int c : f.cls) for (int j = 0; j < f.dim[c]; j++) f.x.push_back(int(b.get(rb)));
                int n = int(f.x.size());
                for (int i = 0; i < n; i++) f.order.push_back(i);
                std::sort(f.order.begin(), f.order.end(), [&](int p, int q) {
                    return f.x[size_t(p)] < f.x[size_t(q)];
                });
                f.lo.assign(size_t(n), 0);
                f.hi.assign(size_t(n), 1);
                for (int i = 2; i < n; i++) {
                    int l = 0, h = 1;
                    for (int j = 0; j < i; j++) {
                        if (f.x[size_t(j)] < f.x[size_t(i)] && f.x[size_t(j)] > f.x[size_t(l)]) l = j;
                        if (f.x[size_t(j)] > f.x[size_t(i)] && f.x[size_t(j)] < f.x[size_t(h)]) h = j;
                    }
                    f.lo[size_t(i)] = l;
                    f.hi[size_t(i)] = h;
                }
            }
            residues.resize(b.get(6) + 1);
            for (auto& r : residues) {
                r.type = int(b.get(16));
                if (r.type > 2) return false;
                r.begin = int(b.get(24));
                r.end = int(b.get(24));
                r.psize = int(b.get(24)) + 1;
                r.classes = int(b.get(6)) + 1;
                r.classbook = int(b.get(8));
                std::vector<int> cas;
                for (int i = 0; i < r.classes; i++) {
                    int l = int(b.get(3)), h = b.get(1) ? int(b.get(5)) : 0;
                    cas.push_back(h * 8 + l);
                }
                for (int c : cas) {
                    std::array<int, 8> a;
                    for (int s = 0; s < 8; s++) a[size_t(s)] = c & (1 << s) ? int(b.get(8)) : -1;
                    r.books.push_back(a);
                }
                if (size_t(r.classbook) >= books.size()) return false;
            }
            maps.resize(b.get(6) + 1);
            for (auto& m : maps) {
                if (b.get(16)) return false;
                m.submaps = b.get(1) ? int(b.get(4)) + 1 : 1;
                if (b.get(1))
                    for (int i = int(b.get(8)) + 1; i > 0; i--) {
                        int w = ilog(u32(ch - 1));
                        int x = int(b.get(w)), y = int(b.get(w));
                        if (x >= ch || y >= ch || x == y) return false;
                        m.couple.push_back({x, y});
                    }
                if (b.get(2)) return false;
                m.mux.assign(size_t(ch), 0);
                if (m.submaps > 1) for (int& x : m.mux) x = int(b.get(4));
                for (int i = 0; i < m.submaps; i++) {
                    b.get(8);
                    m.floor[i] = int(b.get(8));
                    m.res[i] = int(b.get(8));
                    if (size_t(m.floor[i]) >= floors.size() || size_t(m.res[i]) >= residues.size()) return false;
                }
            }
            modes.resize(b.get(6) + 1);
            for (auto& m : modes) {
                m.big = b.get(1);
                if (b.get(16) || b.get(16)) return false;
                m.mapping = int(b.get(8));
                if (size_t(m.mapping) >= maps.size()) return false;
            }
            if (!b.get(1)) return false;
            for (int i = 0; i < 2; i++) {
                mdct[i].init(bs[i]);
                win[i].resize(size_t(bs[i] / 2));
                for (int k = 0; k < bs[i] / 2; k++) {
                    float s = std::sin((float(k) + 0.5f) / float(bs[i]) * kPi);
                    win[i][size_t(k)] = std::sin(kPi / 2 * s * s);
                }
            }
            for (int i = 0; i < 256; i++) db[i] = std::exp(float(i - 255) * 0.06296131f);
            return true;
        }

        bool floorCurve(Bits& b, const Floor& f, int n2, std::vector<float>& out) {
            if (!b.get(1)) return false;
            static const int R[] = {256, 128, 86, 64};
            const int range = R[f.mult - 1], cnt = int(f.x.size());
            int Y[80] = {}, fin[80] = {};
            bool use[80] = {};
            if (cnt > 80) return false;
            Y[0] = int(b.get(ilog(u32(range - 1))));
            Y[1] = int(b.get(ilog(u32(range - 1))));
            int o = 2;
            for (int c : f.cls) {
                int cv = 0;
                if (f.sub[c]) {
                    cv = books[size_t(f.master[c])].decode(b);
                    if (cv < 0) return false;
                }
                for (int j = 0; j < f.dim[c]; j++) {
                    int bk = f.books[c][cv & ((1 << f.sub[c]) - 1)];
                    cv >>= f.sub[c];
                    int v = 0;
                    if (bk >= 0) {
                        v = books[size_t(bk)].decode(b);
                        if (v < 0) return false;
                    }
                    Y[o++] = v;
                }
            }
            auto point = [](int x0, int y0, int x1, int y1, int x) {
                int dy = y1 - y0, adx = x1 - x0, err = std::abs(dy) * (x - x0), off = adx ? err / adx : 0;
                return dy < 0 ? y0 - off : y0 + off;
            };
            use[0] = use[1] = true;
            fin[0] = Y[0];
            fin[1] = Y[1];
            for (int i = 2; i < cnt; i++) {
                int l = f.lo[size_t(i)], h = f.hi[size_t(i)],
                    pr = point(f.x[size_t(l)], fin[l], f.x[size_t(h)], fin[h], f.x[size_t(i)]), v = Y[i],
                    hr = range - pr, lr = pr, room = 2 * std::min(hr, lr);
                if (v) {
                    use[l] = use[h] = use[i] = true;
                    if (v >= room)
                        fin[i] = hr > lr ? v - lr + pr : pr - v + hr - 1;
                    else
                        fin[i] = v & 1 ? pr - (v + 1) / 2 : pr + v / 2;
                } else {
                    use[i] = false;
                    fin[i] = pr;
                }
            }
            int hx = 0, lx = 0, ly = std::clamp(fin[f.order[0]] * f.mult, 0, 255);
            for (int k = 1; k < cnt; k++) {
                int i = f.order[size_t(k)];
                if (!use[i]) continue;
                int hy = std::clamp(fin[i] * f.mult, 0, 255);
                hx = f.x[size_t(i)];
                int dy = hy - ly, adx = hx - lx, ady = std::abs(dy), base = adx ? dy / adx : 0,
                    sy = dy < 0 ? base - 1 : base + 1, y = ly, err = 0;
                ady -= std::abs(base) * adx;
                for (int x = lx; x < hx; x++) {
                    if (x > lx) {
                        err += ady;
                        if (err >= adx) {
                            err -= adx;
                            y += sy;
                        } else
                            y += base;
                    }
                    if (x < n2) out[size_t(x)] *= db[std::clamp(y, 0, 255)];
                }
                lx = hx;
                ly = hy;
            }
            for (int x = hx; x < n2; x++) out[size_t(x)] *= db[ly];
            return true;
        }

        void residue(Bits& b, const Residue& r, std::vector<std::vector<float>*>& v, const std::vector<bool>& skip,
            int n2) {
            const int c = int(v.size());
            if (r.type == 2) {
                bool all = true;
                for (bool s : skip) all &= s;
                if (all) return;
            }
            std::vector<float> inter;
            std::vector<float*> dst;
            std::vector<int> act;
            int len = n2;
            if (r.type == 2) {
                len = n2 * c;
                inter.assign(size_t(len), 0);
                dst = {inter.data()};
                act = {0};
            } else
                for (int i = 0; i < c; i++) {
                    dst.push_back(v[size_t(i)]->data());
                    if (!skip[size_t(i)]) act.push_back(i);
                }
            int beg = std::min(r.begin, len), end = std::min(r.end, len), parts = (end - beg) / r.psize;
            const Book& cb = books[size_t(r.classbook)];
            int cw = cb.dims;
            std::vector<std::vector<int>> cl(dst.size(), std::vector<int>(size_t(parts + cw)));
            for (int pass = 0; pass < 8; pass++)
                for (int p = 0; p < parts;) {
                    if (!pass)
                        for (int a : act) {
                            int t = cb.decode(b);
                            if (t < 0) goto done;
                            for (int i = cw - 1; i >= 0; i--) {
                                cl[size_t(a)][size_t(p + i)] = t % r.classes;
                                t /= r.classes;
                            }
                        }
                    for (int i = 0; i < cw && p < parts; i++, p++)
                        for (int a : act) {
                            int bi = r.books[size_t(cl[size_t(a)][size_t(p)])][size_t(pass)];
                            if (bi < 0) continue;
                            const Book& bk = books[size_t(bi)];
                            if (bk.vq.empty()) goto done;
                            float* o = dst[size_t(a)] + beg + p * r.psize;
                            if (r.type == 0) {
                                int st = r.psize / bk.dims;
                                for (int k = 0; k < st; k++) {
                                    int e = bk.decode(b);
                                    if (e < 0) goto done;
                                    for (int j = 0; j < bk.dims; j++) o[k + j * st] += bk.vq[size_t(e * bk.dims + j)];
                                }
                            } else
                                for (int k = 0; k < r.psize;) {
                                    int e = bk.decode(b);
                                    if (e < 0) goto done;
                                    for (int j = 0; j < bk.dims && k < r.psize; j++, k++)
                                        o[k] += bk.vq[size_t(e * bk.dims + j)];
                                }
                        }
                }
            done: if (r.type == 2) for (int i = 0; i < n2; i++) for (int k = 0; k < c; k++) (*v[size_t(k)])[size_t(i)] =
                inter[size_t(i * c + k)];
        }

        void packet(Bits b, std::vector<std::vector<float>>& out) {
            if (b.get(1)) return;
            size_t mi = b.get(ilog(u32(modes.size() - 1)));
            if (mi >= modes.size() || b.eop) return;
            const Mode& md = modes[mi];
            const Mapping& mp = maps[size_t(md.mapping)];
            const int n = bs[md.big], n2 = n / 2;
            bool pw = true, nw = true;
            if (md.big) { pw = b.get(1); nw = b.get(1); }
            std::vector<std::vector<float>> spec(size_t(ch), std::vector<float>(size_t(n2), 0)),
                curve(size_t(ch), std::vector<float>(size_t(n2), 1));
            std::vector<bool> silent(size_t(ch), false);
            for (int c = 0; c < ch; c++)
                silent[size_t(c)] = !floorCurve(b, floors[size_t(mp.floor[mp.mux[size_t(c)]])], n2, curve[size_t(c)]);
            std::vector<bool> noRes = silent;
            for (auto [x, y] : mp.couple)
                if (!noRes[size_t(x)] || !noRes[size_t(y)]) noRes[size_t(x)] = noRes[size_t(y)] = false;
            for (int s = 0; s < mp.submaps; s++) {
                std::vector<std::vector<float>*> v;
                std::vector<bool> sk;
                for (int c = 0; c < ch; c++)
                    if (mp.mux[size_t(c)] == s) { v.push_back(&spec[size_t(c)]); sk.push_back(noRes[size_t(c)]); }
                if (!v.empty()) residue(b, residues[size_t(mp.res[s])], v, sk, n2);
            }
            for (size_t i = mp.couple.size(); i-- > 0;) {
                auto &M = spec[size_t(mp.couple[i].first)], &A = spec[size_t(mp.couple[i].second)];
                for (int k = 0; k < n2; k++) {
                    float m = M[size_t(k)], a = A[size_t(k)];
                    if (m > 0) {
                        if (a > 0)
                            A[size_t(k)] = m - a;
                        else {
                            A[size_t(k)] = m;
                            M[size_t(k)] = m + a;
                        }
                    } else {
                        if (a > 0)
                            A[size_t(k)] = m + a;
                        else {
                            A[size_t(k)] = m;
                            M[size_t(k)] = m - a;
                        }
                    }
                }
            }
            std::vector<std::vector<float>> cur(size_t(ch), std::vector<float>(size_t(n), 0));
            const int ln = md.big && !pw ? bs[0] : n, rn = md.big && !nw ? bs[0] : n, ls = n / 4 - ln / 4,
                rs = n * 3 / 4 - rn / 4;
            const auto &lw = win[ln == bs[0] ? 0 : 1], &rw = win[rn == bs[0] ? 0 : 1];
            for (int c = 0; c < ch; c++) {
                auto& y = cur[size_t(c)];
                if (!silent[size_t(c)]) {
                    for (int k = 0; k < n2; k++) spec[size_t(c)][size_t(k)] *= curve[size_t(c)][size_t(k)];
                    mdct[md.big].run(spec[size_t(c)].data(), y.data());
                }
                for (int i = 0; i < ls; i++) y[size_t(i)] = 0;
                for (int i = 0; i < ln / 2; i++) y[size_t(ls + i)] *= lw[size_t(i)];
                for (int i = 0; i < rn / 2; i++) y[size_t(rs + i)] *= rw[size_t(rn / 2 - 1 - i)];
                for (int i = rs + rn / 2; i < n; i++) y[size_t(i)] = 0;
            }
            if (prevN) {
                int cnt = prevN / 4 + n / 4;
                for (int c = 0; c < ch; c++)
                    for (int i = 0; i < cnt; i++) {
                        int a = prevN / 2 + i, q = n / 2 - cnt + i;
                        out[size_t(c)].push_back((a < prevN ? prev[size_t(c)][size_t(a)] : 0)
                            + (q >= 0 ? cur[size_t(c)][size_t(q)] : 0));
                    }
            }
            prev = std::move(cur);
            prevN = n;
        }
    };
}

// Checks the fast transform against the textbook definition; used by the tests.
float vorbisSelfTest() {
    float worst = 0;
    for (int n : {64, 256}) {
        Mdct m;
        m.init(n);
        std::vector<float> X, y;
        X.resize(size_t(n / 2));
        y.resize(size_t(n));
        u32 r = 7;
        for (float& x : X) { r = r * 1664525u + 1013904223u; x = float(i32(r)) / 2147483648.0f; }
        m.run(X.data(), y.data());
        for (int i = 0; i < n; i++) {
            double a = 0;
            for (int k = 0; k < n / 2; k++)
                a += double(X[size_t(k)]) * std::cos(3.14159265358979323846 / (2 * n) * (2 * i + 1 + n / 2)
                    * (2 * k + 1));
            worst = std::max(worst, std::fabs(float(a) - y[size_t(i)]));
        }
    }
    return worst;
}

bool decodeVorbis(const Bytes& f, Pcm& out) {
    Decoder d;
    Bytes pk;
    size_t p = 0;
    int npk = 0;
    i64 granule = 0;
    std::vector<std::vector<float>> pcm;
    while (p + 27 <= f.size() && !memcmp(&f[p], "OggS", 4)) {
        int segs = f[p + 26];
        size_t body = p + 27 + size_t(segs);
        if (body > f.size()) break;
        i64 g;
        memcpy(&g, &f[p + 6], 8);
        if (g > 0) granule = g;
        for (int i = 0; i < segs; i++) {
            int l = f[p + 27 + size_t(i)];
            if (body + size_t(l) > f.size()) { i = segs; break; }
            pk.insert(pk.end(), f.begin() + long(body), f.begin() + long(body) + l);
            body += size_t(l);
            if (l == 255) continue;
            if (npk == 0) {
                if (pk.size() < 30 || memcmp(&pk[1], "vorbis", 6)) return false;
                d.ch = pk[11];
                memcpy(&d.rate, &pk[12], 4);
                d.bs[0] = 1 << (pk[28] & 15);
                d.bs[1] = 1 << (pk[28] >> 4);
                if (d.ch < 1 || d.ch > 8 || d.bs[0] < 64 || d.bs[1] > 8192 || d.bs[0] > d.bs[1]) return false;
                pcm.resize(size_t(d.ch));
            } else if (npk == 2) {
                Bits b;
                b.d = pk.data() + 7;
                b.n = pk.size() - 7;
                if (pk[0] != 5 || !d.setup(b)) return false;
            } else if (npk > 2) {
                Bits b;
                b.d = pk.data();
                b.n = pk.size();
                d.packet(b, pcm);
            }
            npk++;
            pk.clear();
        }
        p = body;
    }
    if (npk < 4 || pcm.empty()) return false;
    size_t n = pcm[0].size();
    out.exact = granule > 0 && size_t(granule) <= n;
    if (granule > 0) n = std::min(n, size_t(granule));
    out.channels = std::min(d.ch, 2);
    out.rate = d.rate;
    out.data.resize(n * size_t(out.channels));
    for (size_t i = 0; i < n; i++)
        for (int c = 0; c < out.channels; c++) out.data[i * size_t(out.channels) + size_t(c)] = pcm[size_t(c)][i];
    return n > 0;
}
