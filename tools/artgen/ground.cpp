// 地面素材 56 種 + 崖 8 種
// 1 マス = 1/16 タイルの周期的なボクセル高さ場を作り、斜投影で凹凸の手前面まで描く
#include "tools/artgen/models.h"

namespace gb::vox {
using art::Ground;

static const char* NAMES[art::GROUNDS] = {"grass", "meadow", "drygrass", "clover", "flowerfield", "moss", "forest", "pinefloor", "autumn", "blossom",
    "savanna", "jungle", "swamp", "tundra", "sand", "whitesand", "desert", "reddesert", "salt", "soil", "mud", "clay", "terracotta", "gravel",
    "pebble", "snow", "snowdrift", "ice", "glacier", "rock", "mountain", "peak", "granite", "basalt", "limestone", "slate", "mycelium", "crystal",
    "candy", "ember", "blight", "ash", "lava", "obsidian", "star", "farmland", "paddy", "dirt", "cobble", "paved", "brickroad", "boardwalk",
    "asphalt", "smart", "seabed", "reef", "cliff_rock", "cliff_soil", "cliff_sand", "cliff_clay", "cliff_ice", "cliff_dark", "cliff_crystal",
    "cliff_candy"};
const char* groundName(int gr) { return NAMES[gr]; }

struct Cell {
    vec3 c{.5f, .5f, .5f};
    f32 h = 0, ro = .92f, em = 0;
};
struct Vor {
    f32 d1, d2;
    u32 id;
    f32 cx, cy;
};

struct Field {
    int N;
    f32 T;  // マス数, タイル数
    u32 s;
    Rng r;
    std::vector<Cell> v;
    Field(int n, u32 seed) : N(n), T((f32)n / 16.f), s(seed), r(seed), v((size_t)n * (size_t)n) {}
    Cell& at(int x, int y) {
        x %= N;
        y %= N;
        if (x < 0) x += N;
        if (y < 0) y += N;
        return v[(size_t)y * (size_t)N + (size_t)x];
    }
    f32 n(f32 x, f32 y, f32 cs, u32 k) const {  // 周期値ノイズ (cs = 1 格子のマス数)
        int P = tmax(1, (int)std::lround((f32)N / cs));
        f32 u = x * (f32)P / (f32)N, w = y * (f32)P / (f32)N;
        int x0 = (int)std::floor(u), y0 = (int)std::floor(w);
        f32 fx = u - (f32)x0, fy = w - (f32)y0;
        fx = fx * fx * (3 - 2 * fx);
        fy = fy * fy * (3 - 2 * fy);
        auto H = [&](int a, int b) {
            a = ((a % P) + P) % P;
            b = ((b % P) + P) % P;
            return (f32)(hash3(a, b, (int)k, s) >> 8) / 16777216.f;
        };
        return lerp(lerp(H(x0, y0), H(x0 + 1, y0), fx), lerp(H(x0, y0 + 1), H(x0 + 1, y0 + 1), fx), fy);
    }
    f32 fb(f32 x, f32 y, f32 cs, u32 k) const { return n(x, y, cs, k) * .52f + n(x, y, cs * .5f, k + 1) * .30f + n(x, y, cs * .25f, k + 2) * .18f; }
    f32 h(int x, int y, u32 k) const { return (f32)(hash3(((x % N) + N) % N, ((y % N) + N) % N, (int)k, s ^ 0x5bd1u) >> 8) / 16777216.f; }
    Vor vor(f32 x, f32 y, f32 cs, u32 k, f32 jit = .85f, f32 sy = 1) const {
        int P = tmax(1, (int)std::lround((f32)N / cs)), Q = tmax(1, (int)std::lround((f32)N / (cs * sy)));
        f32 u = x * (f32)P / (f32)N, w = y * (f32)Q / (f32)N;
        int x0 = (int)std::floor(u), y0 = (int)std::floor(w);
        Vor o{9, 9, 0, 0, 0};
        for (int j = -1; j <= 1; j++)
            for (int i = -1; i <= 1; i++) {
                int a = x0 + i, b = y0 + j;
                u32 q = hash3(((a % P) + P) % P, ((b % Q) + Q) % Q, (int)k, s + 77);
                f32 px = (f32)a + .5f + ((f32)(q & 1023) / 1023.f - .5f) * jit, py = (f32)b + .5f + ((f32)(q >> 10 & 1023) / 1023.f - .5f) * jit;
                f32 d = std::sqrt(sq(px - u) + sq(py - w));
                if (d < o.d1) {
                    o.d2 = o.d1;
                    o.d1 = d;
                    o.id = q;
                    o.cx = px - u;
                    o.cy = py - w;
                } else if (d < o.d2)
                    o.d2 = d;
            }
        return o;
    }
    template<class F> void each(F&& f) {
        for (int y = 0; y < N; y++)
            for (int x = 0; x < N; x++) f(x, y, at(x, y));
    }
    template<class F> void scatter(f32 perTile, F&& f) {
        int c = (int)(perTile * T * T);
        for (int i = 0; i < c; i++) {
            int x = (int)(r.f() * (f32)N), y = (int)(r.f() * (f32)N);
            f(x, y, i);
        }
    }
};
static vec3 hx(u32 c) { return rgb(c); }
// 4 色の階調に量子化 (境目はマスごとの乱数で散らす)
static vec3 ramp(f32 t, f32 dith, u32 a, u32 b, u32 c, u32 d) {
    f32 q = sat(t + (dith - .5f) * .22f) * 3.999f;
    u32 p[4] = {a, b, c, d};
    return hx(p[(int)q]);
}
static vec3 jitter(vec3 c, f32 q, f32 amt) { return c * (1 + (q - .5f) * 2 * amt); }

// ---- 置く物 ----
static void tuft(Field& f, int x, int y, u32 lo, u32 hi, int hgt) {
    f32 b = f.at(x, y).h;
    Cell& c = f.at(x, y);
    c.h = b + (f32)hgt;
    c.c = hx(hi);
    if (hgt > 1) {
        Cell& l = f.at(x - 1, y);
        if (l.h <= b + .5f) {
            l.h = b + (f32)(hgt - 1);
            l.c = lerp(hx(lo), hx(hi), .55f);
        }
    }
    Cell& q = f.at(x + 1, y);
    if (q.h <= b + .5f) {
        q.h = b + (f32)tmax(1, hgt - 1);
        q.c = hx(lo);
    }
}
static void bloom(Field& f, int x, int y, u32 petal, u32 heart, int hgt, bool big) {
    f32 b = f.at(x, y).h;
    if (big) {
        for (auto [i, j] : {std::pair{-1, 0}, {1, 0}, {0, 1}, {0, -1}}) {
            Cell& c = f.at(x + i, y + j);
            c.h = b + (f32)hgt;
            c.c = hx(petal) * (j < 0 ? .90f : 1.f);
        }
        Cell& c = f.at(x, y);
        c.h = b + (f32)hgt;
        c.c = hx(heart);
    } else {
        Cell& c = f.at(x, y);
        c.h = b + (f32)hgt;
        c.c = hx(petal);
    }
}
static void stone(Field& f, int x, int y, f32 rx, f32 ry, f32 hgt, vec3 col) {
    int R = (int)std::ceil(tmax(rx, ry)) + 1;
    f32 b = f.at(x, y).h;
    u32 id = f.r.next();
    for (int j = -R; j <= R; j++)
        for (int i = -R; i <= R; i++) {
            f32 w = 1 + .22f * (vnoise(std::atan2((f32)j, (f32)i) * 1.6f + 9, (f32)(id & 63), id) - .5f),
                d = std::sqrt(sq((f32)i / (rx * w)) + sq((f32)j / (ry * w)));
            if (d > 1) continue;
            Cell& c = f.at(x + i, y + j);
            c.h = b + std::ceil(hgt * std::sqrt(1 - d * d * .8f));
            c.c = jitter(col * (1.06f - d * .16f), f.h(x + i, y + j, id & 255), .06f);
            c.ro = .82f;
            c.em = 0;
        }
}
static void litter(Field& f, int x, int y, u32 col, int kind) {
    static const int S[4][4][2] = {
        {{0, 0}, {1, 0}, {0, 1}, {9, 9}}, {{0, 0}, {1, 1}, {9, 9}, {9, 9}}, {{0, 0}, {1, 0}, {1, 1}, {2, 1}}, {{0, 0}, {0, 1}, {9, 9}, {9, 9}}};
    f32 k = .88f + f.r.f() * .26f, b = f.at(x, y).h;
    for (auto& o : S[kind & 3])
        if (o[0] < 9) {
            Cell& c = f.at(x + o[0], y + o[1]);
            c.c = hx(col) * k;
            c.h = b + 1;
            c.ro = .9f;
        }
}
static void stick(Field& f, int x, int y, u32 col, int len) {
    f32 a = f.r.f() * PI, b = f.at(x, y).h;
    for (int i = 0; i < len; i++) {
        Cell& c = f.at(x + (int)std::lround(std::cos(a) * (f32)i), y + (int)std::lround(std::sin(a) * (f32)i));
        c.c = jitter(hx(col), f.r.f(), .12f);
        c.h = b + 1;
    }
}

static void grassBase(Field& f, u32 a, u32 b, u32 c, u32 d, f32 tufts, int hgt, f32 patch = 22) {
    f.each([&](int x, int y, Cell& q) {
        f32 t = f.fb((f32)x, (f32)y, patch, 1);
        q.c = jitter(ramp(sat((t - .5f) * 1.5f + .5f), f.h(x, y, 2), a, b, c, d), f.h(x, y, 3), .055f);
        q.h = f.h(x, y, 5) > .72f ? 1.f : 0.f;
    });
    f.scatter(tufts, [&](int x, int y, int i) {
        bool L = f.fb((f32)x, (f32)y, patch, 1) > .5f;
        tuft(f, x, y, L ? c : b, d, 1 + (i % 5 == 0 ? hgt : (i % 2 ? hgt - 1 : 0)));
    });
}
static void sandBase(Field& f, u32 a, u32 b, u32 c, u32 d, f32 ripple, f32 len) {
    int K = tmax(1, (int)std::lround((f32)f.N / len));
    f.each([&](int x, int y, Cell& q) {
        f32 w = f.fb((f32)x, (f32)y, 34, 4) * 2.4f + f.n((f32)x, (f32)y, 9, 8) * .25f, u = fract((f32)y * (f32)K / (f32)f.N + w),
            v = u < .7f ? u / .7f : (1 - u) / .3f;
        q.h = std::floor(v * ripple + f.h(x, y, 3) * .35f);
        q.c = jitter(ramp(v * .62f + f.fb((f32)x, (f32)y, 28, 6) * .42f - .05f, f.h(x, y, 2), a, b, c, d), f.h(x, y, 9), .035f);
    });
}
static void crackBase(Field& f, u32 plate0, u32 plate1, u32 gap, f32 cs, f32 w, f32 hgt, f32 ro = .92f) {
    f.each([&](int x, int y, Cell& q) {
        Vor o = f.vor((f32)x, (f32)y, cs, 1);
        f32 e = o.d2 - o.d1;
        bool g = e < w;
        q.h = g ? 0 : hgt;
        q.c = g ? hx(gap)
                : jitter(lerp(hx(plate0), hx(plate1), (f32)(o.id >> 20 & 255) / 255.f) * (.94f + .10f * sat((e - w) * 4)), f.h(x, y, 3), .04f);
        q.ro = ro;
    });
}
static void rockBase(Field& f, u32 a, u32 b, u32 c, u32 d, f32 cs, f32 hgt, f32 sy = 1) {  // 面の傾いた岩
    f.each([&](int x, int y, Cell& q) {
        Vor o = f.vor((f32)x, (f32)y, cs, 1, .9f, sy);
        f32 e = o.d2 - o.d1;
        f32 ax = ((f32)(o.id & 255) / 255.f - .5f), ay = ((f32)(o.id >> 8 & 255) / 255.f - .5f), lv = (f32)(o.id >> 16 & 255) / 255.f;
        f32 z = lv * .55f + .35f - (o.cx * ax + o.cy * ay) * .9f + (f.n((f32)x, (f32)y, 5, 7) - .5f) * .25f;
        q.h = std::floor(sat(z) * hgt);
        if (e < .07f) q.h = 0;
        q.c = jitter(ramp(sat(z * .75f + .12f + (f.fb((f32)x, (f32)y, 40, 9) - .5f) * .4f), f.h(x, y, 2), a, b, c, d), f.h(x, y, 3), .05f)
            * (e < .07f ? .72f : 1.f);
        q.ro = .86f;
    });
}

static void build(Field& f, Ground g) {
    Rng& r = f.r;
    auto flowers = [&](f32 n, std::initializer_list<u32> cs, bool big, int h) {
        std::vector<u32> p(cs);
        f.scatter(n, [&](int x, int y, int i) { bloom(f, x, y, p[(size_t)(r.next() % p.size())], 0xf7dc62, h, big && i % 3 != 0); });
    };
    auto stones = [&](f32 n, u32 a, u32 b, f32 lo, f32 hi, f32 h) {
        f.scatter(n, [&](int x, int y, int) {
            f32 q = r.range(lo, hi);
            stone(f, x, y, q, q * r.range(.65f, .9f), h * r.range(.6f, 1.f), lerp(hx(a), hx(b), r.f()));
        });
    };
    auto leaves = [&](f32 n, std::initializer_list<u32> cs) {
        std::vector<u32> p(cs);
        f.scatter(n, [&](int x, int y, int i) { litter(f, x, y, p[(size_t)(r.next() % p.size())], i); });
    };
    switch (g) {
        case Ground::Grass:
            grassBase(f, 0x4c8a37, 0x5a9a3e, 0x68a946, 0x7dbb52, 16, 2);
            flowers(.12f, {0xfaf6ea, 0xf7dc62}, false, 2);
            break;
        case Ground::Meadow:
            grassBase(f, 0x5a9a3c, 0x6bab44, 0x7dbc4e, 0x97cf60, 18, 3);
            flowers(1.3f, {0xfaf6ea, 0xf7dc62, 0xf2a0c0, 0xb8a0f0}, true, 3);
            break;
        case Ground::DryGrass:
            grassBase(f, 0xa8954a, 0xb9a656, 0xc9b765, 0xdccb7c, 17, 3);
            f.scatter(1.2f, [&](int x, int y, int) { stick(f, x, y, 0x8d7638, 3); });
            break;
        case Ground::Clover:
            grassBase(f, 0x3a7a3c, 0x478a45, 0x57994d, 0x68a85a, 4, 1);
            f.scatter(26, [&](int x, int y, int i) {
                u32 c = i & 1 ? 0x6fb35e : 0x58a04e;
                for (auto [a, b] : {std::pair{0, 0}, {1, 0}, {0, 1}}) {
                    Cell& q = f.at(x + a, y + b);
                    q.c = hx(c);
                    q.h = 1;
                }
                f.at(x, y).c = hx(0x9acb84);
            });
            flowers(.7f, {0xf4f0f4, 0xeac6dc}, false, 2);
            break;
        case Ground::FlowerField:
            grassBase(f, 0x55933c, 0x64a444, 0x76b54d, 0x8dc75c, 10, 2);
            flowers(9.5f, {0xf0476a, 0xf7c53a, 0xfaf6ea, 0x8a7af0, 0xf58ac0, 0xff9a4a}, true, 3);
            break;
        case Ground::Moss:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 14, 1), u = f.fb((f32)x, (f32)y, 30, 7);
                q.h = std::floor(t * 4.2f);
                q.c = jitter(ramp(t * .85f + (u - .5f) * .5f, f.h(x, y, 2), 0x3f6e30, 0x568a38, 0x73a544, 0x98c25a), f.h(x, y, 3), .07f);
            });
            f.scatter(3, [&](int x, int y, int) { bloom(f, x, y, 0xc98a4a, 0, 2, false); });
            break;
        case Ground::Forest:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 20, 1);
                q.c = jitter(ramp(t, f.h(x, y, 2), 0x3f5a2c, 0x4d6c32, 0x5b7d39, 0x6c9143), f.h(x, y, 3), .07f);
                q.h = f.h(x, y, 4) > .7f ? 1.f : 0.f;
            });
            leaves(7, {0x7a5a34, 0x8f6f3e, 0x6a7a3a, 0x9a7a44});
            f.scatter(9, [&](int x, int y, int i) { tuft(f, x, y, 0x4d7a34, 0x7ba54a, i % 4 == 0 ? 3 : 2); });
            f.scatter(.7f, [&](int x, int y, int) { stick(f, x, y, 0x5e4630, 5); });
            break;
        case Ground::PineFloor:
            f.each([&](int x, int y, Cell& q) {
                q.c = jitter(ramp(f.fb((f32)x, (f32)y, 22, 1), f.h(x, y, 2), 0x5a4630, 0x6b5538, 0x7a6342, 0x5f6a3c), f.h(x, y, 3), .08f);
                q.h = f.h(x, y, 4) > .8f ? 1.f : 0.f;
            });
            f.scatter(20, [&](int x, int y, int i) { stick(f, x, y, i & 1 ? 0xa07a48 : 0x86643a, 3); });
            f.scatter(4, [&](int x, int y, int) { tuft(f, x, y, 0x4a6e3a, 0x6b9150, 2); });
            f.scatter(.35f, [&](int x, int y, int) { stone(f, x, y, 1.6f, 1.3f, 2, hx(0x7a5232)); });
            break;
        case Ground::Autumn:
            grassBase(f, 0x7a8a3a, 0x8a9642, 0x9aa24a, 0xb0b05a, 6, 1);
            leaves(17, {0xd9622c, 0xeb9438, 0xc2402a, 0xf0b84a, 0xa8502a});
            break;
        case Ground::Blossom:
            grassBase(f, 0x5a9a44, 0x69a94c, 0x7ab956, 0x90ca68, 9, 2);
            leaves(11, {0xf7c0d4, 0xfbd8e4, 0xf0a0be, 0xfff0f4});
            break;
        case Ground::Savanna:
            grassBase(f, 0xa88f48, 0xb89f50, 0xc7ae5a, 0xd8c26c, 9, 3, 30);
            f.each([&](int x, int y, Cell& q) {
                if (f.fb((f32)x, (f32)y, 26, 20) > .62f) {
                    q.c = jitter(hx(0xb58a56), f.h(x, y, 21), .07f);
                    q.h = 0;
                }
            });
            f.scatter(1.1f, [&](int x, int y, int) { tuft(f, x, y, 0xb59a48, 0xe6d284, 4); });
            stones(.10f, 0x9a8a78, 0xb5a690, 1.5f, 2.6f, 2);
            break;
        case Ground::Jungle:
            grassBase(f, 0x2a6a34, 0x35803a, 0x459340, 0x5caa48, 12, 3, 16);
            f.scatter(3.2f, [&](int x, int y, int i) {
                u32 c = i & 1 ? 0x3f9a46 : 0x6ab84e;
                for (int k = -3; k <= 3; k++) {
                    Cell& q = f.at(x + k, y + (k * (i & 2 ? 1 : -1)) / 2);
                    q.c = hx(c) * (1 - std::fabs((f32)k) * .05f);
                    q.h = 3 - std::floor(std::fabs((f32)k) * .7f);
                }
            });
            flowers(.25f, {0xf0503a, 0xf5a02a}, true, 3);
            break;
        case Ground::Swamp:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 24, 1);
                bool wet = t < .43f;
                q.c = jitter(
                    wet ? lerp(hx(0x33402c), hx(0x465236), t * 2) : ramp((t - .43f) * 1.8f, f.h(x, y, 2), 0x4f5a33, 0x5c693a, 0x6b7a42, 0x7c8b4c),
                    f.h(x, y, 3), .05f);
                q.h = wet ? 0 : 1 + (f.h(x, y, 4) > .75f ? 1.f : 0.f);
                q.ro = wet ? .18f : .85f;
            });
            f.scatter(5, [&](int x, int y, int i) {
                if (f.at(x, y).h > 0)
                    tuft(f, x, y, 0x5f7038, 0x93a352, i % 3 == 0 ? 4 : 2);
                else {
                    f.at(x, y).c = hx(0x7f9a48);
                    f.at(x + 1, y).c = hx(0x6f8a40);
                }
            });
            break;
        case Ground::Tundra:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 24, 1);
                q.c = jitter(t > .60f ? hx(0xe6edf0) : ramp(t * 1.5f, f.h(x, y, 2), 0x75806a, 0x848f74, 0x949c7c, 0xa8a98a), f.h(x, y, 3), .05f);
                q.h = t > .60f ? 2.f : (f.h(x, y, 4) > .75f ? 1.f : 0.f);
            });
            f.scatter(5, [&](int x, int y, int i) { tuft(f, x, y, i & 1 ? 0x9a7a5a : 0x7f8a60, i & 1 ? 0xb8705a : 0xb0b486, 2); });
            stones(.5f, 0x8b8d90, 0xa5a7a8, 1.2f, 2.2f, 2);
            break;
        case Ground::Sand:
            sandBase(f, 0xd9bf85, 0xe3cb93, 0xecd7a2, 0xf4e3b5, 1.5f, 12);
            f.scatter(.16f, [&](int x, int y, int i) {
                bloom(f, x, y, i & 1 ? 0xfff4ea : 0xf0b8a0, 0, 1, false);
                f.at(x + 1, y).c = hx(0xf7e0d0);
            });
            break;
        case Ground::WhiteSand:
            sandBase(f, 0xe6dcc6, 0xeee6d3, 0xf5efdf, 0xfcf8ee, 1.4f, 14);
            f.scatter(.12f, [&](int x, int y, int) { stone(f, x, y, 1.2f, 1.f, 1, hx(0xf2c8b4)); });
            break;
        case Ground::Desert: sandBase(f, 0xd3a562, 0xdfb570, 0xe9c480, 0xf3d594, 3.2f, 11); break;
        case Ground::RedDesert:
            sandBase(f, 0xb5653a, 0xc47444, 0xd28650, 0xe19c64, 2.8f, 12);
            stones(.16f, 0x9a4e30, 0xb8683e, 1.6f, 3.0f, 3);
            break;
        case Ground::Salt:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x, (f32)y, 13, 1, .7f);
                f32 e = o.d2 - o.d1;
                bool ridge = e < .11f;
                q.h = ridge ? 2 : 0;
                q.c = jitter(ridge ? hx(0xffffff) : lerp(hx(0xe3e6e4), hx(0xf2f1ea), f.fb((f32)x, (f32)y, 12, 4)), f.h(x, y, 3), .025f);
                q.ro = .6f;
            });
            break;
        case Ground::Soil:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 9, 1);
                q.h = std::floor(t * 3.4f);
                q.c = jitter(ramp(t, f.h(x, y, 2), 0x5e452e, 0x6e5238, 0x7e6044, 0x8f7052), f.h(x, y, 3), .07f);
            });
            stones(.5f, 0x8f8375, 0xa89a88, 1, 1.7f, 1);
            break;
        case Ground::Mud:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 20, 1);
                bool w = t < .45f;
                q.h = w ? 0 : std::floor((t - .3f) * 5);
                q.c = jitter(w ? hx(0x4a3828) : ramp((t - .45f) * 2, f.h(x, y, 2), 0x5a4430, 0x684f38, 0x755b42, 0x846a4e), f.h(x, y, 3), .04f);
                q.ro = w ? .15f : .55f;
            });
            f.scatter(.6f, [&](int x, int y, int) {
                for (int k = 0; k < 2; k++)
                    for (int j = 0; j < 3; j++) {
                        Cell& q = f.at(x + k, y + j);
                        q.h = 0;
                        q.c = hx(0x453424);
                        q.ro = .25f;
                    }
            });
            break;
        case Ground::Clay: crackBase(f, 0xb98a68, 0xca9c78, 0x7a5540, 12, .09f, 2); break;
        case Ground::Terracotta:
            f.each([&](int x, int y, Cell& q) {
                f32 w = fract((f32)y / (f32)f.N * tmax(1.f, std::round(f.T / 2)) + f.fb((f32)x, (f32)y, 40, 1) * .5f);
                u32 c[6] = {0xb8593a, 0xcf7a4c, 0xa84a34, 0xdb9a6a, 0xc26842, 0xe6b88a};
                q.c = jitter(hx(c[(int)(w * 6) % 6]), f.h(x, y, 3), .05f);
                q.h = std::floor(1.4f + std::sin(w * TAU * 2) * 1.2f);
            });
            break;
        case Ground::Gravel:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x, (f32)y, 2.7f, 1);
                f32 e = o.d2 - o.d1;
                u32 c[5] = {0x8d8f90, 0xa3a4a2, 0x77797c, 0xb5b0a6, 0x978c80};
                q.h = e < .14f ? 0 : 1 + (f32)(o.id >> 24 & 1);
                q.c = jitter(hx(c[o.id % 5]) * (e < .14f ? .62f : 1.f), f.h(x, y, 3), .05f);
            });
            break;
        case Ground::Pebble:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x, (f32)y, 5.2f, 1, .8f);
                f32 e = o.d2 - o.d1;
                u32 c[6] = {0x9aa3aa, 0xb4b6b2, 0x7c8790, 0xc7bfae, 0x8c7f78, 0xa8b4b8};
                q.h = e < .10f ? 0 : 1 + std::floor(sat(1 - o.d1 * 1.6f) * 2.2f);
                q.c = jitter(hx(c[o.id % 6]) * (e < .10f ? .55f : .92f + .14f * sat(1 - o.d1 * 2)), f.h(x, y, 3), .03f);
                q.ro = .5f;
            });
            break;
        case Ground::Snow:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 26, 1);
                q.h = std::floor(t * 2.6f);
                q.c = jitter(lerp(hx(0xdde8f2), hx(0xfbfdff), sat(t * 1.5f - .2f)), f.h(x, y, 3), .015f);
                q.ro = .7f;
                if (f.h(x, y, 8) > .994f) {
                    q.c = {1, 1, 1};
                    q.ro = .1f;
                }
            });
            break;
        case Ground::SnowDrift:
            sandBase(f, 0xccdcea, 0xdfeaf4, 0xeff5fa, 0xfdfeff, 3.0f, 14);
            f.each([&](int, int, Cell& q) { q.ro = .7f; });
            break;
        case Ground::Ice:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x, (f32)y, 24, 1, .9f);
                f32 e = o.d2 - o.d1, t = f.fb((f32)x, (f32)y, 34, 4);
                q.c = jitter(lerp(hx(0x9fd0e8), hx(0xc9e8f5), t), f.h(x, y, 3), .015f);
                if (e < .035f)
                    q.c = hx(0xf2fbff);
                else if (std::fabs(t - .5f) < .012f)
                    q.c = q.c * 1.08f;
                q.ro = .08f;
                q.h = 0;
            });
            break;
        case Ground::Glacier:
            rockBase(f, 0x6fb0d4, 0x92c9e4, 0xb8e0f0, 0xe4f6fc, 17, 5);
            f.each([&](int, int, Cell& q) {
                q.ro = .22f;
                if (q.h < .5f) q.c = hx(0x3f86b4);
            });
            break;
        case Ground::Rock:
            rockBase(f, 0x75777b, 0x868889, 0x979897, 0xaeaeaa, 13, 4);
            stones(.35f, 0x8b8d90, 0xa5a7a8, 1.1f, 2.f, 2);
            break;
        case Ground::Mountain:
            rockBase(f, 0x5e5c60, 0x706d6f, 0x83807f, 0x9b9793, 20, 7);
            f.scatter(.35f, [&](int x, int y, int) { tuft(f, x, y, 0x6a7a4a, 0x8a9a5a, 2); });
            break;
        case Ground::Peak:
            rockBase(f, 0x676a72, 0x7d8088, 0x969aa1, 0xb0b4ba, 18, 7);
            f.each([&](int x, int y, Cell& q) {
                if (f.fb((f32)x, (f32)y, 22, 30) + q.h * .035f > .56f) {
                    q.c = jitter(hx(0xf4f8fc), f.h(x, y, 31), .02f);
                    q.h += 1;
                    q.ro = .7f;
                }
            });
            break;
        case Ground::Granite:
            rockBase(f, 0xa59690, 0xb5a59e, 0xc4b5ad, 0xd3c6be, 22, 3);
            f.each([&](int x, int y, Cell& q) {
                f32 k = f.h(x, y, 12);
                if (k > .90f)
                    q.c = hx(0x55504f);
                else if (k > .78f)
                    q.c = hx(0xdb9a8a);
                else if (k < .08f)
                    q.c = hx(0xefe8e2);
                q.ro = .5f;
            });
            break;
        case Ground::Basalt:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x, (f32)y, 8, 1, .30f);
                f32 e = o.d2 - o.d1;
                q.h = e < .08f ? 0 : 1 + (f32)(o.id >> 22 & 3);
                q.c = jitter(lerp(hx(0x3c3f46), hx(0x5c606a), (f32)(o.id >> 12 & 255) / 255.f) * (e < .08f ? .5f : 1.f), f.h(x, y, 3), .05f);
                q.ro = .6f;
            });
            break;
        case Ground::Limestone:
            rockBase(f, 0xc2b698, 0xd1c6a9, 0xded5bb, 0xebe4cf, 24, 3);
            f.scatter(1.1f, [&](int x, int y, int i) {
                int rr = 1 + (i & 1);
                for (int b = -rr; b <= rr; b++)
                    for (int a = -rr; a <= rr; a++)
                        if (a * a + b * b <= rr * rr) {
                            Cell& q = f.at(x + a, y + b);
                            q.h = 0;
                            q.c = hx(0xa3967a);
                        }
            });
            break;
        case Ground::Slate:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x, (f32)y, 15, 1, .8f, .42f);
                f32 e = o.d2 - o.d1;
                q.h = std::floor((f32)(o.id >> 20 & 255) / 255.f * 3.9f);
                q.c = jitter(lerp(hx(0x4a5462), hx(0x74808e), (f32)(o.id >> 12 & 255) / 255.f) * (e < .09f ? .68f : 1.f), f.h(x, y, 3), .035f);
                q.ro = .45f;
            });
            break;
        case Ground::Mycelium:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 20, 1), v = std::fabs(f.fb((f32)x, (f32)y, 12, 9) - .5f);
                q.c = jitter(v < .022f ? hx(0xe8dcf0) : ramp(t, f.h(x, y, 2), 0x6a5a78, 0x7d6b8a, 0x90809c, 0xa695ae), f.h(x, y, 3), .05f);
                q.h = std::floor(t * 2.8f);
            });
            f.scatter(1.4f, [&](int x, int y, int i) {
                u32 c[4] = {0xd8493c, 0xe0a040, 0x4fa8c0, 0xe9dcc4};
                bloom(f, x, y, c[i & 3], 0xfff4e0, 3, i % 3 == 0);
            });
            break;
        case Ground::Crystal:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 22, 1);
                q.c = jitter(ramp(t, f.h(x, y, 2), 0x7a98c0, 0x92b0d4, 0xabc8e4, 0xc8e0f2), f.h(x, y, 3), .04f);
                q.h = std::floor(t * 2.2f);
                q.ro = .4f;
            });
            f.scatter(2.6f, [&](int x, int y, int i) {
                u32 c[3] = {0x8af0ff, 0xc8a0ff, 0xa0ffe0};
                int H = 3 + i % 4;
                Cell& q = f.at(x, y);
                q.c = hx(c[i % 3]);
                q.h = (f32)H;
                q.em = .55f;
                q.ro = .1f;
                Cell& p = f.at(x + 1, y);
                p.c = hx(c[i % 3]) * .8f;
                p.h = (f32)H * .6f;
                p.em = .35f;
                p.ro = .1f;
            });
            break;
        case Ground::Candy:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 26, 1);
                q.c = jitter(ramp(t, f.h(x, y, 2), 0xf09ac0, 0xf6acce, 0xfabedb, 0xfdd2e6), f.h(x, y, 3), .025f);
                q.h = std::floor(t * 2.4f);
                q.ro = .5f;
            });
            f.scatter(6, [&](int x, int y, int i) {
                u32 c[5] = {0x7ad0f2, 0xf7d64a, 0x9ae07a, 0xfffaf4, 0xe8506a};
                litter(f, x, y, c[i % 5], i & 1 ? 1 : 3);
            });
            break;
        case Ground::Ember:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x, (f32)y, 14, 1, .9f);
                f32 e = o.d2 - o.d1, hot = f.fb((f32)x, (f32)y, 40, 6);
                bool c = e < .07f && hot > .42f;
                q.h = c ? 0 : 1 + std::floor(f.fb((f32)x, (f32)y, 8, 5) * 2.4f);
                q.c = c ? lerp(hx(0xff5a1e), hx(0xffc04a), 1 - e / .07f)
                        : jitter(ramp(f.fb((f32)x, (f32)y, 16, 1), f.h(x, y, 2), 0x352a28, 0x443530, 0x54423a, 0x664f43), f.h(x, y, 3), .06f);
                q.em = c ? .95f : 0;
            });
            f.scatter(.8f, [&](int x, int y, int) {
                Cell& q = f.at(x, y);
                q.c = hx(0xff9a3a);
                q.em = .8f;
            });
            break;
        case Ground::Blight:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 16, 1), v = std::fabs(f.fb((f32)x, (f32)y, 20, 9) - .5f);
                q.h = std::floor(t * 3.2f) + (v < .03f ? 1.f : 0.f);
                q.c = jitter(v < .03f ? hx(0x8d4a9c) : ramp(t, f.h(x, y, 2), 0x3f2c4c, 0x4f385c, 0x60456c, 0x75557f), f.h(x, y, 3), .06f);
                q.ro = .5f;
            });
            f.scatter(1.3f, [&](int x, int y, int i) {
                bloom(f, x, y, 0xb8f050, 0xe8ffa0, 3, i & 1);
                f.at(x, y).em = .7f;
            });
            break;
        case Ground::Ash:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 22, 1);
                q.h = std::floor(t * 2.4f);
                q.c = jitter(ramp(t, f.h(x, y, 2), 0x67656a, 0x78767a, 0x8a888b, 0x9f9d9e), f.h(x, y, 3), .05f);
            });
            f.scatter(2.4f, [&](int x, int y, int i) { litter(f, x, y, i & 1 ? 0x2e2b2e : 0x46424a, i); });
            break;
        case Ground::Lava:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x + f.n((f32)x, (f32)y, 7, 4) * 5, (f32)y + f.n((f32)x, (f32)y, 7, 5) * 5, 17, 1, .9f);
                f32 e = o.d2 - o.d1, w = .30f + (f.fb((f32)x, (f32)y, 44, 8) - .5f) * .5f;
                bool hot = e < w;
                f32 k = sat(1 - e / tmax(.05f, w));
                q.h = hot ? 0 : 2 + std::floor(f.h(x, y, 5) * 1.4f);
                q.c = hot ? lerp(hx(0xf0461a), hx(0xffd050), k * k)
                          : jitter(ramp((e - w) * 2, f.h(x, y, 2), 0x6a2a1a, 0x4a2620, 0x3a2624, 0x2e2424), f.h(x, y, 3), .08f);
                q.em = hot ? .75f + .25f * k : .05f;
                q.ro = hot ? .4f : .9f;
            });
            break;
        case Ground::Obsidian:
            rockBase(f, 0x1e1a26, 0x2b2536, 0x3a3348, 0x544a66, 11, 4);
            f.each([&](int, int, Cell& q) { q.ro = .07f; });
            break;
        case Ground::Star:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 24, 1), u = f.fb((f32)x, (f32)y, 38, 14);
                q.h = std::floor(t * 2.4f);
                q.c = jitter(
                    lerp(ramp(t, f.h(x, y, 2), 0x2a3160, 0x353f78, 0x43509a, 0x5a6cc0), hx(0x7a4aa8), sat((u - .55f) * 3) * .6f), f.h(x, y, 3), .05f);
            });
            f.scatter(4.5f, [&](int x, int y, int i) {
                u32 c[3] = {0xfff6b0, 0xc8e0ff, 0xffd0f0};
                Cell& q = f.at(x, y);
                q.c = hx(c[i % 3]);
                q.em = .9f;
                if (i % 7 == 0)
                    for (auto [a, b] : {std::pair{-1, 0}, {1, 0}, {0, 1}, {0, -1}}) {
                        Cell& p = f.at(x + a, y + b);
                        p.c = hx(c[i % 3]) * .8f;
                        p.em = .5f;
                    }
            });
            break;
        case Ground::Farmland:
            f.each([&](int x, int y, Cell& q) {
                int k = ((y % 4) + 4) % 4;
                f32 t = f.fb((f32)x, (f32)y, 12, 1);
                q.h = k == 0 ? 0 : (k == 2 ? 3.f : 2.f);
                q.c = jitter(ramp(t * .6f + (f32)k * .14f, f.h(x, y, 2), 0x55402b, 0x664c33, 0x775a3d, 0x896a4a), f.h(x, y, 3), .07f);
            });
            f.scatter(1.2f, [&](int x, int y, int) { litter(f, x, y, 0xa08a5a, 1); });
            break;
        case Ground::Paddy:
            f.each([&](int x, int y, Cell& q) {
                int k = ((y % 8) + 8) % 8;
                bool ridge = k == 0;
                q.h = ridge ? 1.f : 0.f;
                q.c = jitter(ridge ? hx(0x6a5a3a) : lerp(hx(0x4e6a62), hx(0x6a8a80), f.fb((f32)x, (f32)y, 18, 1)), f.h(x, y, 3), .03f);
                q.ro = ridge ? .8f : .06f;
            });
            break;
        case Ground::Dirt:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 18, 1);
                q.h = f.h(x, y, 4) > .82f ? 1.f : 0.f;
                q.c = jitter(ramp(t, f.h(x, y, 2), 0x9a7a54, 0xa88862, 0xb59670, 0xc3a680), f.h(x, y, 3), .05f);
            });
            stones(1.3f, 0x9a9488, 0xb8b0a2, .9f, 1.7f, 1);
            break;
        case Ground::Cobble:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x, (f32)y, 5.4f, 1, .55f, .82f);
                f32 e = o.d2 - o.d1;
                u32 c[5] = {0x9b9a94, 0x878783, 0xaaa79e, 0x7b7d7e, 0xa0968a};
                q.h = e < .11f ? 0 : 1 + std::floor(sat(1 - o.d1 * 1.35f) * 1.9f);
                q.c = jitter(hx(c[o.id % 5]) * (e < .11f ? .50f : 1.f), f.h(x, y, 3), .04f);
            });
            f.scatter(1.0f, [&](int x, int y, int) {
                Cell& q = f.at(x, y);
                if (q.h < .5f) q.c = hx(0x6f8a4a);
            });
            break;
        case Ground::Paved:
            f.each([&](int x, int y, Cell& q) {
                int row = y / 8, ox = (row & 1) * 6, cx = (x + ox) / 12, lx = (x + ox) % 12, ly = y % 8;
                bool j = lx == 0 || ly == 0;
                u32 id = hash3(cx % (f.N / 12 + 1), row, 3, f.s);
                q.h = j ? 0.f : 1.f;
                q.c = jitter(lerp(hx(0xb0aa9c), hx(0xcdc8ba), (f32)(id & 255) / 255.f) * (j ? .66f : 1.f), f.h(x, y, 3), .035f);
                q.ro = .75f;
                if (!j && (id >> 8) % 9 == 0 && std::fabs(f.n((f32)x, (f32)y, 5, 5) - .5f) < .05f) q.c = q.c * .75f;
            });
            break;
        case Ground::BrickRoad:
            f.each([&](int x, int y, Cell& q) {
                int bx = x / 4, by = y / 4, lx = x % 4, ly = y % 4;
                int k = (((bx - by) % 4) + 4) % 4;
                bool horiz = k < 2;
                int first = horiz ? (k == 0) : (k == 3);
                int ux = horiz ? lx + (first ? 0 : 4) : lx, uy = horiz ? ly : ly + (first ? 0 : 4);
                u32 id = horiz ? hash3(first ? bx : bx - 1, by, 1, f.s) : hash3(bx, first ? by : by - 1, 2, f.s);
                bool j = ux == 0 || uy == 0;
                q.h = j ? 0.f : 1.f;
                q.c = jitter(lerp(hx(0xa0543c), hx(0xc27552), (f32)(id & 255) / 255.f) * (j ? .58f : 1.f), f.h(x, y, 3), .05f);
            });
            break;
        case Ground::Boardwalk:
            f.each([&](int x, int y, Cell& q) {
                int row = y / 4, off = (int)(hash2(row, 7, f.s) % 32), px = (x + off) % 32, ly = y % 4;
                u32 id = hash3((x + off) / 32 % (f.N / 32), row, 5, f.s);
                bool gap = ly == 0 || px == 0;
                q.h = gap ? 0.f : 2.f;
                q.c = jitter(
                    lerp(hx(0x9a7448), hx(0xb98f5e), (f32)(id & 255) / 255.f) * (gap ? .45f : .94f + .10f * f.n((f32)x * .25f, (f32)y * 2, 3, 5)),
                    f.h(x, y, 3), .04f);
                if (!gap && (px == 2 || px == 30) && ly == 2) q.c = hx(0x4a4038);
            });
            break;
        case Ground::Asphalt:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 40, 1), k = f.h(x, y, 2);
                q.h = 0;
                q.c = jitter(lerp(hx(0x4c4f55), hx(0x5c5f65), t), k, .07f);
                if (k > .965f) q.c = hx(0x83868a);
                if (std::fabs(f.fb((f32)x, (f32)y, 60, 11) - .5f) < .006f) q.c = hx(0x3a3c41);
                q.ro = .8f;
            });
            break;
        case Ground::Smart:
            f.each([&](int x, int y, Cell& q) {
                int lx = x % 16, ly = y % 16;
                bool j = lx == 0 || ly == 0, in = lx == 3 || ly == 3 || lx == 13 || ly == 13;
                u32 id = hash3(x / 16, y / 16, 3, f.s);
                q.h = j ? 0.f : 1.f;
                q.c = jitter(lerp(hx(0x8f99a6), hx(0xaeb8c4), (f32)(id & 255) / 255.f), f.h(x, y, 3), .015f);
                q.ro = .28f;
                if (j) {
                    q.c = hx(0x59e4ff);
                    q.em = .55f;
                } else if (in && lx >= 3 && lx <= 13 && ly >= 3 && ly <= 13)
                    q.c = q.c * .86f;
                if (!j && id % 5 == 0 && lx > 5 && lx < 11 && ly > 5 && ly < 11) {
                    q.c = hx(0x2f4a78) * ((lx + ly) & 1 ? 1.f : 1.25f);
                    q.ro = .1f;
                }
            });
            break;
        case Ground::Seabed:
            sandBase(f, 0xb09a72, 0xbda880, 0xcab690, 0xd8c6a2, 2.4f, 13);
            stones(.35f, 0x7a7f7c, 0x969a92, 1.2f, 2.4f, 2);
            f.scatter(.5f, [&](int x, int y, int) { tuft(f, x, y, 0x3f7a4c, 0x5f9a5a, 4); });
            f.scatter(.06f, [&](int x, int y, int) {
                for (int k = 0; k < 5; k++) {
                    f32 a = (f32)k * TAU / 5;
                    for (int q = 0; q < 3; q++) {
                        Cell& c = f.at(x + (int)std::lround(std::cos(a) * (f32)q), y + (int)std::lround(std::sin(a) * (f32)q));
                        c.c = hx(0xf08a4a);
                        c.h = 2;
                    }
                }
            });
            break;
        case Ground::Reef:
            sandBase(f, 0xb8a888, 0xc6b796, 0xd4c7a8, 0xe2d8bc, 1.6f, 15);
            f.scatter(3.2f, [&](int x, int y, int i) {
                u32 c[7] = {0xf07a6a, 0xc98af0, 0xf7c04a, 0x4ad0c0, 0xf59ad0, 0x7aa8f0, 0xff9a5a};
                f32 q = r.range(1.2f, 3.2f);
                stone(f, x, y, q, q * .8f, r.range(2, 5), hx(c[i % 7]));
            });
            break;
        // ---- 崖 (x = 横, y = 高さ方向) ----
        case Ground::CliffRock:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x, (f32)y, 11, 1, .85f, .62f);
                f32 e = o.d2 - o.d1, lv = (f32)(o.id >> 16 & 255) / 255.f;
                q.h = e < .08f ? 0 : 1 + std::floor(lv * 3.9f);
                q.c = jitter(
                    ramp(lv * .8f + f.n((f32)x, (f32)y, 30, 4) * .2f, f.h(x, y, 2), 0x686a6e, 0x7a7c7f, 0x8d8e8e, 0xa2a29e) * (e < .08f ? .6f : 1.f),
                    f.h(x, y, 3), .05f);
            });
            break;
        case Ground::CliffSoil:
            f.each([&](int x, int y, Cell& q) {
                f32 t = f.fb((f32)x, (f32)y, 12, 1), b = std::sin((f32)y / (f32)f.N * TAU * f.T + f.n((f32)x, (f32)y, 20, 5) * 3) * .5f + .5f;
                q.h = std::floor(t * 3);
                q.c = jitter(ramp(t * .6f + b * .35f, f.h(x, y, 2), 0x6a4c32, 0x7b5a3c, 0x8c6a48, 0x9f7c58), f.h(x, y, 3), .06f);
            });
            stones(1.6f, 0x8f8a80, 0xaaa498, 1.2f, 2.6f, 2);
            f.scatter(.5f, [&](int x, int y, int) {
                for (int k = 0; k < 6; k++) {
                    Cell& q = f.at(x + (int)std::lround(std::sin((f32)k * .9f)), y - k);
                    q.c = hx(0xc2a47a);
                    q.h = 3;
                }
            });
            break;
        case Ground::CliffSand:
            f.each([&](int x, int y, Cell& q) {
                f32 w = (f32)y / (f32)f.N * TAU * f.T * 1.f + f.fb((f32)x, (f32)y, 40, 1) * 2;
                f32 b = std::sin(w) * .35f + std::sin(w * 3 + 1) * .25f + .5f;
                q.h = std::floor(b * 3);
                q.c = jitter(ramp(b, f.h(x, y, 2), 0xc09a60, 0xd0ab6e, 0xdfbd80, 0xecce96), f.h(x, y, 3), .035f);
            });
            break;
        case Ground::CliffClay:
            f.each([&](int x, int y, Cell& q) {
                f32 w = fract((f32)y / (f32)f.N * f.T * .5f + f.fb((f32)x, (f32)y, 50, 1) * .22f);
                u32 c[7] = {0xa8462e, 0xc2603a, 0xdb8a58, 0xb8543a, 0xe6b088, 0x96402c, 0xcf7448};
                int k = (int)(w * 7) % 7;
                q.h = (f32)(k % 3);
                q.c = jitter(hx(c[k]), f.h(x, y, 3), .05f);
            });
            break;
        case Ground::CliffIce:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x, (f32)y, 10, 1, .8f, 1.7f);
                f32 e = o.d2 - o.d1, lv = (f32)(o.id >> 16 & 255) / 255.f;
                q.h = e < .07f ? 0 : 1 + std::floor(lv * 3);
                q.c = jitter(lerp(hx(0x7ab8da), hx(0xd6f0fa), lv) * (e < .07f ? .8f : 1.f), f.h(x, y, 3), .02f);
                q.ro = .15f;
            });
            break;
        case Ground::CliffDark:
            f.each([&](int x, int y, Cell& q) {
                int c = x / 6;
                u32 id = hash2(c, 3, f.s);
                int lx = x % 6;
                f32 oy = (f32)(id % 16);
                bool br = ((y + (int)oy) % 24) == 0;
                q.h = lx == 0 ? 0 : (br ? 1 : 1 + (f32)(id >> 8 & 3));
                q.c = jitter(lerp(hx(0x3a3c44), hx(0x5a5e68), (f32)(id >> 16 & 255) / 255.f) * (lx == 0 || br ? .55f : 1.f), f.h(x, y, 3), .05f);
            });
            break;
        case Ground::CliffCrystal:
            f.each([&](int x, int y, Cell& q) {
                Vor o = f.vor((f32)x + (f32)y * .0f, (f32)y, 9, 1, .9f, 2.2f);
                f32 e = o.d2 - o.d1, lv = (f32)(o.id >> 16 & 255) / 255.f;
                q.h = 1 + std::floor(lv * 3.9f);
                q.c = jitter(lerp(hx(0x5a7ab8), hx(0xb0e0f8), lv), f.h(x, y, 3), .03f);
                if (e < .06f) {
                    q.c = hx(0xc8f6ff);
                    q.em = .35f;
                }
                q.ro = .12f;
            });
            break;
        case Ground::CliffCandy:
            f.each([&](int x, int y, Cell& q) {
                f32 w = fract((f32)y / (f32)f.N * f.T + f.n((f32)x, (f32)y, 40, 1) * .25f);
                q.h = w < .30f ? 2.f : (w < .5f ? 0.f : 1.f);
                q.c = jitter(w < .30f ? hx(0xfff4ea) : (w < .5f ? hx(0x8a4a34) : hx(0xf0a8c4)), f.h(x, y, 3), .03f);
            });
            break;
        default: f.each([&](int x, int y, Cell& q) { q.c = jitter(hx(0xff00ff), f.h(x, y, 1), .2f); }); break;
    }
}

void groundTexture(Ground gr, int size, int tiles, bool hd, std::vector<u32>& alb, std::vector<u32>& nrm) {
    const int N = tiles * 16, S = tmax(1, size / N);
    const bool cliff = (int)gr >= art::GROUND_KINDS;
    Field f(N, hash32((u32)gr * 2654435761u + 11u));
    build(f, gr);
    alb.assign((size_t)size * (size_t)size, 0);
    nrm.assign((size_t)size * (size_t)size, 0);
    int hmax = 0;
    for (auto& c : f.v) {
        c.h = clamp(std::floor(c.h + .001f), 0.f, 9.f);
        hmax = tmax(hmax, (int)c.h);
    }
    // 高さ場の遮蔽 (周囲 2 マス)
    std::vector<f32> ao(f.v.size());
    f.each([&](int x, int y, Cell& c) {
        f32 o = 0;
        for (int j = -2; j <= 2; j++)
            for (int i = -2; i <= 2; i++) {
                if (!i && !j) continue;
                f32 d = f.at(x + i, y + j).h - c.h;
                if (d > 0) o += tmin(d, 3.f) / (1.2f + (f32)(i * i + j * j));
            }
        ao[(size_t)y * (size_t)N + (size_t)x] = 1 / (1 + o * .155f);
    });
    auto hAt = [&](int x, int y) { return f.at(x, y).h; };
    for (int py = 0; py < size; py++)
        for (int px = 0; px < size; px++) {
            const int x = px / S;
            const f32 fx = ((f32)(px % S) + .5f) / (f32)S;
            const f32 sy = ((f32)py + .5f) / (f32)S;  // 下が手前 (マス単位)
            int y;
            bool top = true;
            f32 fy, fz = 0;
            if (cliff) {
                y = (int)sy;
                fy = sy - (f32)y;
            } else {
                y = (int)sy;
                fy = sy - (f32)y;
                for (int k = hmax + 1; k >= 0; k--) {  // 手前の行から順に最初に覆う行
                    int yy = (int)std::floor(sy) - k;
                    f32 h = hAt(x, yy);
                    if ((f32)yy + 1 + h > sy) {
                        y = yy;
                        if ((f32)yy + h <= sy) {
                            top = true;
                            fy = sy - (f32)yy - h;
                        } else {
                            top = false;
                            fz = sy - (f32)yy;
                        }
                        break;
                    }
                }
            }
            const Cell& c = f.at(x, y);
            f32 a = ao[(size_t)(((y % N) + N) % N) * (size_t)N + (size_t)x];
            vec3 n = cliff ? vec3{0, -1, 0} : (top ? vec3{0, 0, 1} : vec3{0, -1, 0});
            vec3 col = c.c;
            f32 hl = hAt(x - 1, y), hr = hAt(x + 1, y), hb = hAt(x, y - 1), hf = hAt(x, y + 1);  // hb = 手前/下, hf = 奥/上
            if (cliff) {
                f32 lit = clamp((c.h - hf) * .075f, -.22f, .16f) + clamp((c.h - hb) * -.03f, -.06f, .06f);
                col = col * (1 + lit) * lerp(1.f, a, .9f);
                n = normalize(vec3{clamp((hl - hr) * .16f, -.6f, .6f), -1, clamp((hb - hf) * .22f, -.7f, .7f)});
                if (S >= 3) {
                    if (fy > 1 - 1.f / (f32)S && c.h > hf) col = col * 1.12f;
                    if (fy < 1.f / (f32)S && c.h > hb) col = col * .86f;
                }
            } else if (top) {
                col = col * lerp(1.f, a, .92f) * (1 + c.h * .012f);
                f32 e = 1.f / (f32)tmax(S, 2);
                if (S >= 3) {  // 面取り
                    if (fy < e && c.h > hb) {
                        col = col * 1.13f;
                        n.y -= .55f;
                    }
                    if (fy > 1 - e && c.h > hf) {
                        col = col * 1.05f;
                        n.y += .45f;
                    }
                    if (fx < e && c.h > hl) {
                        col = col * 1.07f;
                        n.x -= .5f;
                    }
                    if (fx > 1 - e && c.h > hr) {
                        col = col * .96f;
                        n.x += .5f;
                    }
                    if (fx < e && c.h < hl) col = col * .90f;
                    if (fx > 1 - e && c.h < hr) col = col * .90f;
                    if (fy > 1 - e && c.h < hf) col = col * .86f;
                }
                n.x += clamp((hl - hr) * .05f, -.25f, .25f);
                n.y += clamp((hb - hf) * .05f, -.25f, .25f);
            } else {
                f32 low = sat((fz - hb) / tmax(.5f, tmin(c.h - hb, 2.f)));
                col = col * lerp(.60f, .84f, low) * lerp(1.f, a, .4f);
                n = {0, -1, .25f};
                if (S >= 3 && c.h - fz < 1.f / (f32)S) col = col * 1.12f;
            }
            if (hd && c.em < .3f) {
                f32 g = (f32)(hash3(px, py, 7, f.s) >> 8) / 16777216.f;
                col = col * (1 + (g - .5f) * .055f);
            }
            n = normalize(n);
            f32 p0 = n.x, p1 = cliff ? n.z : n.y;
            // 出力は画像の上が奥になるように反転
            size_t o = (size_t)(size - 1 - py) * (size_t)size + (size_t)px;
            auto u8c = [](f32 v) { return (u32)(sat(v) * 255.f + .5f); };
            alb[o] = u8c(col.x) | u8c(col.y) << 8 | u8c(col.z) << 16 | u8c((c.h + 1) / 10.f) << 24;
            nrm[o] = u8c(p0 * .5f + .5f) | u8c(p1 * .5f + .5f) << 8 | u8c(c.ro) << 16 | u8c(c.em) << 24;
        }
}

}  // namespace gb::vox
