// UI アイコン: ゲーム内モデルと、専用に起こした立体シンボルを同じレイトレーサーで描く
#include <map>

#include "tools/artgen/fig.h"

namespace gb::vox {
using namespace art;

namespace {

// 染め色・国色・肌・髪のコードを、アイコン用の固定色へ焼き込む
void bakeCodes(Grid& g, u32 dye1 = 0xe8a05a, u32 dye2 = 0xc8503a, u32 team = 0x3a7ae0, u32 hair = 0x6a4428, u32 skin = 0xf0c098) {
    for (auto& m : g.mats) {
        if (m.code == 0 || m.code >= CODE_EMIS) continue;
        auto on = [&](u32 c, f32 k) {
            f32 l = m.col.x * .3f + m.col.y * .59f + m.col.z * .11f;
            vec3 t = rgb(c) * (l * 1.18f);
            m.col = lerp(m.col, t, k);
            f32 l2 = m.col2.x * .3f + m.col2.y * .59f + m.col2.z * .11f;
            m.col2 = lerp(m.col2, rgb(c) * (l2 * 1.18f), k);
        };
        u8 c = m.code;
        if (c < 8)
            on(dye1, (f32)c / 7.f);
        else if (c < 16)
            on(dye2, (f32)(c - 7) / 8.f);
        else if (c < 80)
            on(team, (f32)(c - 16) / 63.f);
        else if (c < 96)
            on(team, .8f);
        else if (c < 104)
            on(hair, 1);
        else if (c < 112)
            on(skin, 1);
        m.code = 0;
    }
}

// ベクトル引数で書けるようにした薄い窓口
struct GV {
    Grid& r;
    Rng& rng;
    explicit GV(Grid& g) : r(g), rng(g.rng) {}
    operator Grid&() { return r; }
    template<class F> void fill(vec3 a, vec3 b, F&& f) { r.fill(a, b, f); }
    void box(vec3 a, vec3 b, M m) { r.box(a.x, a.y, a.z, b.x, b.y, b.z, m); }
    void rbox(vec3 a, vec3 b, f32 rad, M m) { r.rbox(a.x, a.y, a.z, b.x, b.y, b.z, rad, m); }
    void ell(vec3 c, vec3 d, M m) { r.ell(c.x, c.y, c.z, d.x, d.y, d.z, m); }
    void cyl(vec3 c, f32 rad, f32 h, M m) { r.cyl(c.x, c.y, c.z, c.z + h, rad, m); }
    void cone(vec3 c, f32 rad, f32 h, M m) { r.cyl(c.x, c.y, c.z, c.z + h, rad * .3f, m, rad); }
    void cylX(vec3 a, f32 rad, f32 len, M m) { r.beam(a, a + vec3{len, 0, 0}, rad, m); }
    void dome(vec3 c, f32 rad, f32 h, M m) { r.dome(c.x, c.y, c.z, rad, rad * .75f, h, m); }
    void gableX(vec3 a, vec3 b, f32 h, M m) { r.gableX(a.x, a.y, b.x, b.y, a.z, h, m); }
    void beam(vec3 a, vec3 b, f32 rad, M m, f32 r2 = -1) { r.beam(a, b, rad, m, r2); }
};

struct Sym {
    GV g;
    f32 px;
    explicit Sym(Grid& gr) : g(gr), px(1.f / gr.R) {}
    M m(u32 c, Pat p = Pat::Plain, f32 gl = .2f, u32 c2 = 0, f32 sc = 1) { return mkm(g, c, p, 0, c2, sc, gl); }
    M glow(u32 c) { return mkm(g, c, Pat::Plain, CODE_EMIS | 1, 0, 1, 0, .02f); }
    M gold() { return m(0xf5c23e, Pat::Metal, .7f); }
    M steel() { return m(0xc4ced8, Pat::Metal, .7f); }
    M dark() { return m(0x2c3038, Pat::Metal, .3f); }
    M wood() { return m(0x8a5a34, Pat::PlankV, 0); }
    // 平板: fn(x, z) (-1..1) が素材を返す。厚み y0..y1
    template<class F> void plate(f32 y0, f32 y1, F&& fn) {
        g.fill({-1.15f, y0, 0}, {1.15f, y1, 2.3f}, [&](vec3 q) { return (int)fn(q.x, q.z - 1.12f); });
    }
    template<class F> void vol(F&& fn) {
        g.fill({-1.15f, -.75f, 0}, {1.15f, .75f, 2.3f}, [&](vec3 q) { return (int)fn(vec3{q.x, q.y, q.z - 1.12f}); });
    }
    void ball(f32 x, f32 y, f32 z, f32 r, M a) { g.ell({x, y, z + 1.12f}, {r, r, r}, a); }
    void ell(f32 x, f32 y, f32 z, f32 rx, f32 ry, f32 rz, M a) { g.ell({x, y, z + 1.12f}, {rx, ry, rz}, a); }
    void bar(vec3 a, vec3 b, f32 r0, M mm, f32 r1 = -1) {
        a.z += 1.12f;
        b.z += 1.12f;
        g.beam(a, b, r0, mm, r1);
    }
    // 正面から見て丸い、ふくらんだ円。玉 (ball) は奥行きの分だけ縦に伸びて、卵に見える
    void coin(f32 x, f32 z, f32 r, M a, f32 bulge = .30f, f32 y = 0) {
        vol([&](vec3 q) {
            const f32 d = std::hypot(q.x - x, q.z - z) / r;
            return d < 1 && q.y < y + .10f && q.y > y - bulge * std::sqrt(1 - d * d) ? (int)a : -1;
        });
    }
    // ふくらんだ円の上にはる、顔などの模様。fn(x, z) は、見た目の中心からの場所
    template<class F> void onCoin(f32 r, F&& fn, f32 bulge = .30f) {
        vol([&](vec3 q) {
            const f32 d = std::hypot(q.x, q.z) / r;
            if (d >= .98f) return -1;
            const f32 y = -bulge * std::sqrt(1 - d * d);
            return q.y > y - .05f && q.y < y + .06f ? (int)fn(q.x, q.z + q.y + bulge * .5f) : -1;
        });
    }
    void ring(f32 R0, f32 r, M a, f32 y = 0, f32 cx = 0, f32 cz = 0) {
        vol([&](vec3 q) {
            f32 d = std::hypot(q.x - cx, q.z - cz) - R0;
            return d * d + sq(q.y - y) < r * r ? (int)a : -1;
        });
    }
    void arrowUp(f32 x, f32 z, f32 s, M a, bool down = false) {
        plate(-.42f, -.22f, [&](f32 X, f32 Z) {
            f32 u = (X - x) / s, v = (Z - z) / s * (down ? -1.f : 1.f);
            return (v > 0 && v < .9f && std::fabs(u) < (.9f - v) * .95f) || (v <= 0 && v > -.8f && std::fabs(u) < .34f) ? (int)a : -1;
        });
    }
    void cloud(M a, f32 z = .35f, f32 s = 1) {
        ell(-.42f * s, 0, z, .44f * s, .34f * s, .36f * s, a);
        ell(.38f * s, 0, z, .48f * s, .34f * s, .38f * s, a);
        ell(0, .02f, z + .22f * s, .50f * s, .36f * s, .46f * s, a);
        ell(.0f, -.05f, z - .08f * s, .8f * s, .36f * s, .26f * s, a);
    }
    void bolt(M a, f32 dx = 0, f32 dz = 0, f32 s = 1) {
        plate(-.34f, -.10f, [&](f32 X, f32 Z) {
            f32 x = (X - dx) / s, z = (Z - dz) / s;
            bool up = z > -.10f && z < .95f && x > -.38f + z * .36f - .06f && x < .16f + z * .34f;
            bool lo = z < .12f && z > -.95f && x > -.08f + (z - .1f) * .30f - .10f && x < .34f + (z - .12f) * .46f;
            return up || lo ? (int)a : -1;
        });
    }
    void flame(vec3 c, f32 s) {
        M o = glow(0xff7a24), y = glow(0xffd84a), r = m(0xd8341c, Pat::Plain, 0);
        vol([&](vec3 q) {
            f32 z = (q.z - c.z) / s;
            if (z < 0 || z > 1.5f) return -1;
            f32 w = (.52f * std::pow(tmax(0.f, std::sin(sat(z / 1.5f) * PI * .86f + .42f)), 1.3f)) * (1 + .12f * std::sin(z * 9 + q.x * 5)),
                dx = (q.x - c.x) / s + std::sin(z * 3.2f) * .10f, d = std::hypot(dx, (q.y - c.y) / s * 1.3f);
            f32 e = std::fabs(dx) / tmax(.01f, w), top = z / 1.5f;
            return d < w ? (e < .52f - top * .45f && top < .62f ? (int)y : (e > .84f || top > .84f ? (int)r : (int)o)) : -1;
        });
    }
    void heart(M a, f32 s = 1, f32 dz = 0, f32 y0 = -.28f, f32 y1 = .2f, f32 dx = 0) {
        vol([&](vec3 q) {
            f32 x = (q.x - dx) / (s * .82f), z = (q.z - dz) / (s * .82f) + .12f;
            f32 e = std::pow(x * x + z * z - .62f, 3.f) - x * x * z * z * z;
            f32 yy = (q.y - (y0 + y1) * .5f) / ((y1 - y0) * .5f);
            return e < -.05f * yy * yy * 3.f && std::fabs(yy) < 1 ? (int)a : -1;
        });
    }
    void star(M a, f32 R0, f32 y0, f32 y1, f32 cx = 0, f32 cz = 0, int n = 5, f32 in = .45f) {
        plate(y0, y1, [&](f32 x, f32 z) {
            x -= cx;
            z -= cz;
            f32 an = std::atan2(x, z), seg = TAU / (f32)n, t = std::fabs(std::fmod(an + TAU + seg * .5f, seg) - seg * .5f) / (seg * .5f);
            f32 lim = R0 * in / (in + (1 - in) * t);
            return std::hypot(x, z) < lim ? (int)a : -1;
        });
    }
    void skull(M a, f32 dz = 0, f32 s = 1) {
        M k = m(0x26202a, Pat::Plain, 0);
        ell(0, 0, .22f * s + dz, .66f * s, .52f * s, .58f * s, a);
        g.rbox({-.36f * s, -.36f * s, 1.12f - .62f * s + dz}, {.36f * s, .30f * s, 1.12f + .0f + dz}, .12f * s, a);
        for (f32 q : {-1.f, 1.f}) ell(q * .27f * s, -.46f * s, .16f * s + dz, .19f * s, .16f * s, .20f * s, k);
        ell(0, -.50f * s, -.12f * s + dz, .07f * s, .10f * s, .09f * s, k);
        for (int i = -1; i <= 1; i++)
            g.box({(f32)i * .17f * s - .025f, -.42f * s, 1.12f - .62f * s + dz}, {(f32)i * .17f * s + .025f, -.30f * s, 1.12f - .36f * s + dz}, k);
    }
    void flask(M liq, bool sk = false) {
        M gl = m(0xd8eef6, Pat::Plain, .9f), ck = m(0xa87a48, Pat::Bark, 0);
        ell(0, 0, -.28f, .66f, .52f, .62f, liq);
        vol([&](vec3 q) { return q.z > .18f && q.z < .82f && std::hypot(q.x, q.y) < .22f ? (int)gl : -1; });
        vol([&](vec3 q) { return q.z > .12f && q.z < .24f && std::hypot(q.x, q.y) < .34f ? (int)gl : -1; });
        g.cyl({0, 0, 1.90f}, .20f, .22f, ck);
        ell(-.24f, -.40f, -.08f, .12f, .08f, .18f, gl);
        if (sk) {
            M w = m(0xf6f2e8);
            ell(0, -.48f, -.22f, .22f, .10f, .20f, w);
        }
    }
    void block(M top, M side, f32 h = .62f, M rock = 0, f32 s = 1) {
        f32 z0 = .30f;
        g.box({-.95f * s, -.72f, z0}, {.95f * s, .72f, z0 + h}, side);
        if (rock)
            g.fill({-.95f * s, -.72f, z0}, {.95f * s, .72f, z0 + h * .55f},
                [&](vec3 q) { return q.z < z0 + h * (.30f + .20f * vnoise(q.x * 5, q.y * 5, 3)) ? (int)rock : -1; });
        g.fill({-.98f * s, -.75f, z0 + h * .55f}, {.98f * s, .75f, z0 + h + .10f},
            [&](vec3 q) { return q.z > z0 + h - .10f - .12f * vnoise(q.x * 7 + 5, q.y * 7, 8) ? (int)top : -1; });
    }
    void sword(vec3 a, vec3 b, M bl, f32 s = 1) {
        vec3 d = normalize(b - a);
        vec3 sd = normalize(cross(d, vec3{0, 1, 0}));
        f32 L = length(b - a);
        auto P = [&](f32 t, f32 k = 0) { return a + d * (t * L) + sd * k; };
        bar(P(0), P(.22f), .07f * s, m(0x5a3a24, Pat::Leather, 0));
        bar(P(-.03f), P(.0f), .10f * s, gold());
        bar(P(.24f, -.24f * s), P(.24f, .24f * s), .065f * s, gold());
        bar(P(.26f), P(.90f), .10f * s, bl, .085f * s);
        bar(P(.90f), P(1.0f), .085f * s, bl, .02f);
    }
    void shieldS(M f0, M rim, f32 s = 1, f32 dz = 0, f32 y = -.1f) {
        vol([&](vec3 q) {
            f32 x = q.x / s, z = (q.z - dz) / s;
            f32 w = z > 0 ? .70f : .70f * std::sqrt(tmax(0.f, 1 - sq(z / .92f)));
            if (std::fabs(x) > w || z > .72f || z < -.92f) return -1;
            f32 yy = q.y - y + x * x * -.28f + .0f;
            if (yy < -.12f - .0f || yy > .10f) return -1;
            return std::fabs(x) > w - .11f || z > .61f ? (int)rim : (int)f0;
        });
    }
};

struct Def {
    std::string name;
    std::function<void(Grid&)> fn;
    vec3 lo{-1.15f, -.80f, 0}, hi{1.15f, .80f, 2.3f};
    f32 R = 44;
    int unit = -1;
};

void addSprite(std::vector<Def>& L, std::string n, int spr) {
    ModelInfo b = spriteBounds(spr);
    f32 d = tmax(b.hi.x - b.lo.x, (b.hi.y - b.lo.y + b.hi.z - b.lo.z) * .75f);
    Def x;
    x.name = std::move(n);
    x.R = clamp(120.f / d, 14.f, 90.f);
    x.lo = b.lo;
    x.hi = b.hi;
    x.fn = [spr](Grid& g) {
        f32 R = g.R;
        buildSprite(g, spr, R);
        bakeCodes(g);
    };
    L.push_back(std::move(x));
}

// 地面のかたまり + 木 (バイオームの種)
void biomeIcon(Grid& g, u32 top, Pat tp, u32 side, int tr, int var, u32 top2 = 0) {
    M t = mkm(g, top, tp, 0, top2, .8f), s = mkm(g, side, Pat::Noise);
    g.fill({-1.15f, -.95f, -.62f}, {1.15f, .95f, .02f}, [&](vec3 q) {
        f32 e = std::hypot(q.x / 1.12f, q.y / .92f), z = -q.z;
        if (e > 1 - z * .42f) return -1;
        return z < .14f + .10f * vnoise(q.x * 6, q.y * 6, 4) ? (int)t : (int)s;
    });
    if (tr >= 0) tree(g, (Tree)tr, var);
    bakeCodes(g);
}

const std::vector<Def>& defs() {
    static std::vector<Def> L = [] {
        std::vector<Def> v;
        auto S = [&](const char* n, std::function<void(Sym&)> fn) {
            Def d;
            d.name = n;
            d.fn = [fn](Grid& g) {
                Sym s(g);
                fn(s);
            };
            v.push_back(std::move(d));
        };
        auto Bi = [&](const char* n, u32 top, Pat p, u32 side, int tr, int var = 0, u32 top2 = 0) {
            Def d;
            d.name = std::string("biome_") + n;
            d.lo = {-1.4f, -1.2f, -.7f};
            d.hi = {1.4f, 1.2f, 3.9f};
            d.R = 28;
            d.fn = [=](Grid& g) { biomeIcon(g, top, p, side, tr, var, top2); };
            v.push_back(std::move(d));
        };
        // ---- 種族 (胸像)
        for (int r = 0; r < RACES; r++) {
            Def d;
            d.name = "race_" + std::to_string(r);
            d.unit = r;
            v.push_back(std::move(d));
        }
        auto front = [](Beast b) {
            switch (b) {
                case Beast::Penguin:
                case Beast::Butterfly:
                case Beast::Owl:
                case Beast::Slime:
                case Beast::Skeleton:
                case Beast::Zombie:
                case Beast::Ghost:
                case Beast::Imp:
                case Beast::Golem:
                case Beast::IceGolem:
                case Beast::Spider:
                case Beast::Worm:
                case Beast::Treant:
                case Beast::Wisp:
                case Beast::Lich:
                case Beast::Seraph:
                case Beast::Alien:
                case Beast::Colossus:
                case Beast::Crab:
                case Beast::Frog:
                case Beast::Monkey:
                case Beast::Kraken:
                case Beast::Phoenix:
                case Beast::Griffin: return true;
                default: return false;
            }
        };
        for (int b = 0; b < BEASTS; b++) addSprite(v, "beast_" + std::to_string(b), sprBeast(b, front((Beast)b) ? (int)Dir::S : (int)Dir::E, 0));
        for (int k = 0; k < VEHICLES; k++) addSprite(v, "vehicle_" + std::to_string(k), sprVehicle(k, k == (int)Vehicle::Mech ? 1 : 1));
        for (int t = 0; t < TREES; t++) addSprite(v, "tree_" + std::to_string(t), sprTree(t, 0));
        for (int k = 0; k < (int)Prop::NATURE_END; k++) addSprite(v, "prop_" + std::to_string(k), sprProp((Prop)k));
        for (Prop p : {Prop::Tornado0, Prop::Monolith, Prop::Portal, Prop::Grave, Prop::Campfire, Prop::Statue, Prop::Fountain, Prop::Cannon,
                 Prop::Crate, Prop::Barrel, Prop::Woodpile, Prop::HayBale, Prop::Well, Prop::Flagpole})
            addSprite(v, "prop_" + std::to_string((int)p), sprProp(p));
        for (int l = 1; l <= HOUSE_LEVELS; l++) addSprite(v, "house_" + std::to_string(l), sprHouse(0, l, 0));
        for (int c = 0; c < CIVICS; c++) addSprite(v, "civic_" + std::to_string(c), sprCivic(0, (Civic)c, c == (int)Civic::Power ? 2 : 1));
        for (int w = 0; w < WONDERS; w++) addSprite(v, "wonder_" + std::to_string(w), sprWonder((Wonder)w));
        // ---- 地形
        S("terrain_up", [](Sym& s) {
            s.block(s.m(0x7fb24a, Pat::Moss), s.m(0x8a6440, Pat::Noise), .55f, s.m(0x8c8a86, Pat::Rock));
            s.g.box({-.5f, -.38f, .9f}, {.5f, .38f, 1.35f}, s.m(0x8a6440, Pat::Noise));
            s.g.box({-.52f, -.40f, 1.30f}, {.52f, .40f, 1.45f}, s.m(0x7fb24a, Pat::Moss));
            s.arrowUp(0, .62f, .5f, s.glow(0xffe07a));
        });
        S("terrain_down", [](Sym& s) {
            s.block(s.m(0x7fb24a, Pat::Moss), s.m(0x8a6440, Pat::Noise), .62f, s.m(0x8c8a86, Pat::Rock));
            s.g.box({-.5f, -.38f, .62f}, {.5f, .38f, 1.4f}, 0);
            s.arrowUp(0, .55f, .5f, s.glow(0x7ad8ff), true);
        });
        S("terrain_level", [](Sym& s) {
            s.block(s.m(0x7fb24a, Pat::Moss), s.m(0x8a6440, Pat::Noise), .5f, s.m(0x8c8a86, Pat::Rock));
            M y = s.glow(0xffe07a);
            s.plate(-.1f, .1f, [&](f32 x, f32 z) {
                return std::fabs(z - .30f) < .07f && std::fabs(x) < .62f
                    ? (int)y
                    : (std::fabs(x) > .45f && std::fabs(x) < .92f && std::fabs(z - .30f) < (.92f - std::fabs(x)) * .8f ? (int)y : -1);
            });
        });
        S("terrain_deep", [](Sym& s) {
            s.block(s.m(0x1f5aa8, Pat::Plain, .9f), s.m(0x1a4480, Pat::Plain, .6f), .85f);
            M w = s.m(0xc8ecfa);
            s.g.fill({-.9f, -.7f, 1.1f}, {.9f, .7f, 1.3f}, [&](vec3 q) {
                return std::fabs(q.y - std::sin(q.x * 6) * .10f - .25f) < .05f || std::fabs(q.y - std::sin(q.x * 6 + 2) * .10f + .25f) < .05f
                    ? (q.z < 1.27f ? (int)w : -1)
                    : -1;
            });
        });
        S("terrain_shallow", [](Sym& s) {
            s.block(s.m(0x4fc4d8, Pat::Plain, .9f), s.m(0xdcc68a, Pat::Sand), .62f);
            M w = s.m(0xf2fbff);
            s.g.fill({-.9f, -.7f, .9f}, {.9f, .7f, 1.1f},
                [&](vec3 q) { return std::fabs(q.y - std::sin(q.x * 5) * .12f) < .06f && q.z < 1.04f ? (int)w : -1; });
        });
        S("terrain_sand", [](Sym& s) {
            s.block(s.m(0xf0dca0, Pat::Sand), s.m(0xd8bc78, Pat::Sand), .62f);
            s.ell(.3f, -.1f, .0f, .34f, .28f, .16f, s.m(0xf4e4b4, Pat::Sand));
            s.star(s.m(0xf08a5a), .24f, -.72f, -.52f, -.42f, -.02f);
        });
        S("terrain_soil", [](Sym& s) { s.block(s.m(0x9a7046, Pat::Noise), s.m(0x7a5432, Pat::Noise), .66f, s.m(0x8c8a86, Pat::Rock)); });
        S("terrain_hill", [](Sym& s) {
            s.block(s.m(0x7fb24a, Pat::Moss), s.m(0x8a6440, Pat::Noise), .4f);
            s.g.dome({-.1f, 0, .75f}, .75f, .75f, s.m(0x6fa440, Pat::Moss));
        });
        S("terrain_mountain", [](Sym& s) {
            M r = s.m(0x9a948c, Pat::Rock);
            s.vol([&](vec3 q) {
                f32 h = 1.35f - (std::fabs(q.x) + std::fabs(q.y) * 1.1f) * 1.25f + vnoise(q.x * 5, q.y * 5, 2) * .25f;
                f32 h2 = .8f - (std::fabs(q.x - .5f) + std::fabs(q.y + .2f)) * 1.2f + vnoise(q.x * 6, q.y * 6, 3) * .2f;
                return q.z + .85f < tmax(h, h2) && q.z > -.85f ? (int)r : -1;
            });
        });
        S("terrain_peak", [](Sym& s) {
            M r = s.m(0x868490, Pat::Rock), w = s.m(0xfafcff, Pat::Snow);
            s.vol([&](vec3 q) {
                f32 h = 1.75f - (std::fabs(q.x) + std::fabs(q.y) * 1.1f) * 1.5f + vnoise(q.x * 5, q.y * 5, 2) * .22f;
                return q.z + .85f < h && q.z > -.85f ? (q.z > .05f + vnoise(q.x * 9, q.y * 9, 5) * .35f ? (int)w : (int)r) : -1;
            });
        });
        S("terrain_ice", [](Sym& s) { s.block(s.m(0xc8ecfa, Pat::Ice, .9f, 0x88c4e8), s.m(0x9ad0ee, Pat::Ice, .8f), .7f); });
        S("terrain_lava", [](Sym& s) {
            s.block(s.glow(0xff7a24), s.m(0x3a2622, Pat::Lava, .1f), .66f);
            s.ell(-.3f, -.1f, .02f, .22f, .20f, .12f, s.glow(0xffd84a));
            s.ell(.35f, .1f, .02f, .18f, .16f, .1f, s.glow(0xffd84a));
        });
        S("terrain_pit", [](Sym& s) {
            s.block(s.m(0x7fb24a, Pat::Moss), s.m(0x6a4a30, Pat::Noise), .8f, s.m(0x5a5450, Pat::Rock));
            s.g.fill({-.7f, -.55f, .35f}, {.7f, .55f, 1.4f}, [&](vec3 q) { return std::hypot(q.x / .62f, q.y / .45f) < 1 ? 0 : -1; });
        });
        S("sea_up", [](Sym& s) {
            s.vol([&](vec3 q) {
                return q.z < -.05f + std::sin(q.x * 5) * .10f && q.z > -.85f && std::fabs(q.x) < .95f && std::fabs(q.y) < .6f
                    ? (int)s.m(0x2f7ac8, Pat::Plain, .9f)
                    : -1;
            });
            s.arrowUp(0, .42f, .5f, s.glow(0xffe07a));
        });
        S("sea_down", [](Sym& s) {
            s.vol([&](vec3 q) {
                return q.z < -.40f + std::sin(q.x * 5) * .08f && q.z > -.85f && std::fabs(q.x) < .95f && std::fabs(q.y) < .6f
                    ? (int)s.m(0x2f7ac8, Pat::Plain, .9f)
                    : -1;
            });
            s.arrowUp(0, .25f, .5f, s.glow(0x7ad8ff), true);
        });
        S("road", [](Sym& s) {
            s.block(s.m(0x7fb24a, Pat::Moss), s.m(0x8a6440, Pat::Noise), .5f);
            s.g.box({-.34f, -.76f, .8f}, {.34f, .76f, .93f}, s.m(0xb8b0a4, Pat::Cobble));
        });
        S("eraser", [](Sym& s) {
            s.g.rbox({-.8f, -.35f, .7f}, {.15f, .35f, 1.5f}, .10f, s.m(0xf08a9a));
            s.g.rbox({.05f, -.37f, .68f}, {.85f, .37f, 1.52f}, .10f, s.m(0x4a7ad8));
        });
        S("chop", [](Sym& s) {
            s.bar({-.5f, 0, -.85f}, {.35f, 0, .65f}, .085f, s.wood());
            s.vol([&](vec3 q) {
                f32 u = q.x * .87f - q.z * .5f, w = q.x * .5f + q.z * .87f;
                return w > .28f && w < .82f && u > -.02f && u < .55f && std::fabs(w - .55f) < .13f + u * .32f && std::fabs(q.y) < .10f * (1.2f - u)
                    ? (int)s.steel()
                    : -1;
            });
        });
        S("demolish", [](Sym& s) {
            s.bar({-.7f, 0, -.7f}, {.25f, 0, .35f}, .09f, s.wood());
            s.bar({-.05f, 0, .72f}, {.65f, 0, .05f}, .26f, s.dark());
        });
        S("sponge", [](Sym& s) {
            M y = s.m(0xf2d05a, Pat::Fungus);
            s.g.rbox({-.8f, -.5f, .6f}, {.8f, .5f, 1.4f}, .16f, y);
            for (int i = 0; i < 26; i++) {
                f32 a = s.g.rng.f(), b = s.g.rng.f();
                s.ball(-.7f + a * 1.4f, -.5f, -.45f + b * .7f, .06f + s.g.rng.f() * .05f, s.m(0xc49a30));
            }
            s.ball(.55f, -.5f, .62f, .14f, s.m(0x7ad0f0, Pat::Plain, .9f));
        });
        // ---- バイオームの種
        Bi("grass", 0x7ab648, Pat::Moss, 0x7a5432, (int)Tree::Oak);
        Bi("forest", 0x5f9a3e, Pat::Moss, 0x6a4a2e, (int)Tree::Pine);
        Bi("birch", 0x9ac25a, Pat::Moss, 0x7a5432, (int)Tree::Birch);
        Bi("savanna", 0xd8b858, Pat::Fur, 0x9a6a3a, (int)Tree::Acacia);
        Bi("jungle", 0x3f8f3a, Pat::Moss, 0x5a4028, (int)Tree::Jungle);
        Bi("desert", 0xf0d898, Pat::Sand, 0xd0a868, (int)Tree::Cactus);
        Bi("reddesert", 0xd8824a, Pat::Sand, 0xa85a34, (int)Tree::Cactus, 1);
        Bi("swamp", 0x5f7038, Pat::Moss, 0x3e3a24, (int)Tree::Willow);
        Bi("tundra", 0xeef6fa, Pat::Snow, 0x9ab0bc, (int)Tree::SnowPine);
        Bi("meadow", 0x86c250, Pat::Moss, 0x7a5432, (int)Tree::Apple);
        Bi("autumn", 0xc88a3a, Pat::Leaves, 0x7a5030, (int)Tree::Maple);
        Bi("blossom", 0xf0b8cc, Pat::Leaves, 0x8a6048, (int)Tree::Cherry);
        Bi("shroom", 0x9a7ab0, Pat::Fungus, 0x5a4460, (int)Tree::Shroom);
        Bi("crystal", 0x9adcf0, Pat::Crystal, 0x5a7ab0, (int)Tree::Crystal);
        Bi("candy", 0xf8b0cc, Pat::Checker, 0xc87a50, (int)Tree::Candy, 0, 0xfdeef4);
        Bi("ember", 0x6a2a22, Pat::Lava, 0x3a1a18, (int)Tree::Ember);
        Bi("blight", 0x5a4a6a, Pat::Fungus, 0x32283c, (int)Tree::Blight);
        Bi("star", 0x2e3a78, Pat::Noise, 0x1c2248, (int)Tree::Star);
        Bi("bamboo", 0x8ab84a, Pat::Moss, 0x6a5030, (int)Tree::Bamboo);
        Bi("gear", 0x8a96a2, Pat::Panel, 0x4a5460, (int)Tree::Gear);
        Bi("redwood", 0x567a3a, Pat::Moss, 0x5a3a26, (int)Tree::Redwood);
        Bi("mangrove", 0x6a8a4a, Pat::Moss, 0x4a4030, (int)Tree::Mangrove);
        Bi("wisteria", 0xa890d8, Pat::Leaves, 0x6a5470, (int)Tree::Wisteria);
        Bi("salt", 0xf6f4f0, Pat::Plaster, 0xc8c0b8, -1);
        Bi("clover", 0x4fa848, Pat::Moss, 0x6a4a2e, (int)Tree::Dragon);
        // ---- 天候・自然
        S("cloud", [](Sym& s) { s.cloud(s.m(0xf4f8fc, Pat::Plain, .1f), .0f, 1.1f); });
        S("rain", [](Sym& s) {
            s.cloud(s.m(0xb8c8d8), .30f);
            M w = s.m(0x4aa8f0, Pat::Plain, .9f);
            for (int i = 0; i < 5; i++)
                s.bar({-.55f + (f32)i * .28f, -.05f, -.25f - (f32)(i & 1) * .16f}, {-.62f + (f32)i * .28f, -.05f, -.58f - (f32)(i & 1) * .16f}, .055f,
                    w, .075f);
        });
        S("snow", [](Sym& s) {
            s.cloud(s.m(0xe0eaf4), .32f);
            M w = s.m(0xffffff);
            for (int i = 0; i < 5; i++) s.ball(-.56f + (f32)i * .28f, -.1f, -.36f - (f32)(i & 1) * .26f, .085f, w);
        });
        S("storm", [](Sym& s) {
            s.cloud(s.m(0x5a6478), .34f);
            s.bolt(s.glow(0xffe04a), .05f, -.42f, .55f);
        });
        S("acid", [](Sym& s) {
            s.cloud(s.m(0x7a9a4a), .30f);
            M w = s.glow(0xa8f03a);
            for (int i = 0; i < 5; i++)
                s.bar({-.55f + (f32)i * .28f, -.05f, -.25f - (f32)(i & 1) * .16f}, {-.55f + (f32)i * .28f, -.05f, -.55f - (f32)(i & 1) * .16f}, .05f,
                    w, .085f);
        });
        S("ashcloud", [](Sym& s) {
            s.cloud(s.m(0x4a4440, Pat::Noise), .25f);
            for (int i = 0; i < 6; i++)
                s.ball(-.6f + (f32)i * .24f, -.1f, -.34f - (f32)(i % 3) * .16f, .05f, i & 1 ? s.glow(0xff8a3a) : s.m(0x2a2624));
        });
        S("drop", [](Sym& s) {
            M w = s.m(0x3a9cf0, Pat::Plain, .95f), l = s.m(0xc8ecff);
            s.vol([&](vec3 q) {
                f32 z = q.z + .25f;
                f32 r = z > 0 ? .58f * std::pow(tmax(0.f, 1 - z / 1.1f), .8f) : .58f * std::sqrt(tmax(0.f, 1 - sq(z / .58f)));
                return std::hypot(q.x, q.y * 1.15f) < r ? (int)w : -1;
            });
            s.ell(-.22f, -.40f, -.20f, .10f, .08f, .18f, l);
        });
        S("snowflake", [](Sym& s) {
            M w = s.m(0xdff4ff, Pat::Ice, .9f, 0x9ad4f4);
            for (int i = 0; i < 6; i++) {
                f32 a = (f32)i * TAU / 6;
                vec3 d{std::sin(a), 0, std::cos(a)};
                s.bar({0, 0, 0}, d * .92f, .085f, w);
                for (f32 q : {-1.f, 1.f}) {
                    f32 b = a + q * .95f;
                    for (f32 t : {.42f, .66f}) s.bar(d * t, d * t + vec3{std::sin(b), 0, std::cos(b)} * (.34f * (1.1f - t)), .065f, w);
                }
            }
            s.ball(0, 0, 0, .16f, w);
        });
        S("fire", [](Sym& s) { s.flame({0, 0, -.85f}, 1.15f); });
        S("wind", [](Sym& s) {
            M w = s.m(0xe8f4fa, Pat::Plain, .4f);
            for (int k = 0; k < 3; k++) {
                f32 z0 = .5f - (f32)k * .48f, L2 = .55f + (f32)(k & 1) * .25f;
                s.bar({-.9f, 0, z0}, {L2, 0, z0}, .085f, w);
                vec3 p{L2, 0, z0};
                for (int i = 1; i <= 7; i++) {
                    f32 a = (f32)i * .62f;
                    vec3 e{L2 + std::sin(a) * .20f, 0, z0 + (1 - std::cos(a)) * .19f * (k == 2 ? -1.f : 1.f)};
                    s.bar(p, e, .080f, w);
                    p = e;
                }
            }
        });
        S("sun", [](Sym& s) {
            M y = s.glow(0xffd84a), o = s.m(0xf5a02a);
            s.ball(0, 0, 0, .52f, y);
            for (int i = 0; i < 10; i++) {
                f32 a = (f32)i * TAU / 10;
                s.bar({std::sin(a) * .66f, 0, std::cos(a) * .66f}, {std::sin(a) * .98f, 0, std::cos(a) * .98f}, .10f, o, .03f);
            }
        });
        S("moon", [](Sym& s) {
            M y = s.m(0xf4ecc0, Pat::Noise, .2f);
            s.vol([&](vec3 q) {
                const f32 a = std::hypot(q.x + .06f, q.z) - .90f, b = .74f - std::hypot(q.x - .40f, q.z - .20f), d = tmax(a, b);
                return d < 0 && std::fabs(q.y) < .06f + .20f * std::sqrt(sat(-d / .20f)) ? (int)y : -1;
            });
            s.star(s.glow(0xfff4b0), .30f, -.2f, 0, .42f, .24f, 5, .45f);
            s.star(s.glow(0xfff4b0), .15f, -.2f, 0, .80f, .66f, 4, .35f);
        });
        S("rainbow", [](Sym& s) {
            u32 c[6] = {0xf0503c, 0xf8a03a, 0xf8e04a, 0x5ac85a, 0x4a9af0, 0x9a6ae0};
            s.plate(-.12f, .12f, [&](f32 x, f32 z) {
                f32 d = std::hypot(x, z + .45f);
                int k = (int)((.98f - d) / .095f);
                return z > -.45f && d < .98f && k < 6 ? (int)s.m(c[k]) : -1;
            });
            M w = s.m(0xffffff);
            s.ell(-.72f, -.05f, -.45f, .30f, .24f, .20f, w);
            s.ell(.72f, -.05f, -.45f, .30f, .24f, .20f, w);
        });
        S("seed", [](Sym& s) {
            M g2 = s.m(0x6fc044, Pat::Leaves), b = s.m(0x9a6a3a, Pat::Bark, .1f);
            s.ell(0, 0, -.45f, .42f, .36f, .34f, b);
            s.bar({0, 0, -.2f}, {0, 0, .3f}, .07f, g2);
            s.ell(-.34f, 0, .42f, .36f, .14f, .20f, g2);
            s.ell(.34f, 0, .55f, .36f, .14f, .20f, g2);
        });
        S("fertile", [](Sym& s) {
            M w = s.m(0xe8b84a, Pat::Thatch);
            for (int k = -2; k <= 2; k++) {
                f32 x1 = (f32)k * .30f;
                s.bar({(f32)k * .08f, 0, -.9f}, {x1, 0, .35f}, .04f, w);
                for (int i = 0; i < 5; i++)
                    for (f32 q : {-1.f, 1.f}) s.ell(x1 + q * .07f, 0, .15f + (f32)i * .15f - std::fabs((f32)k) * .08f, .065f, .06f, .10f, w);
            }
            s.bar({-.22f, 0, -.42f}, {.22f, 0, -.42f}, .11f, s.m(0xc84a3a, Pat::Cloth));
        });
        // ---- 破壊
        S("bomb", [](Sym& s) {
            M b = s.m(0x2e323c, Pat::Plain, .7f);
            s.ball(-.08f, 0, -.18f, .68f, b);
            s.bar({.32f, 0, .32f}, {.46f, 0, .46f}, .17f, s.m(0x50565f));
            s.bar({.46f, 0, .46f}, {.62f, 0, .78f}, .045f, s.m(0xd8b880));
            s.star(s.glow(0xffc43a), .28f, -.1f, .1f, .66f, .84f, 6);
            s.ell(-.32f, -.48f, .06f, .12f, .08f, .16f, s.m(0x9aa4b4));
        });
        S("bigbomb", [](Sym& s) {
            M r = s.m(0xd8402c, Pat::Plain, .4f), k = s.dark();
            for (int i = 0; i < 3; i++) {
                f32 x = -.48f + (f32)i * .48f;
                s.g.cyl({x, i == 1 ? -.2f : .1f, .25f}, .24f, 1.25f, r);
                s.g.cyl({x, i == 1 ? -.2f : .1f, 1.5f}, .10f, .10f, k);
            }
            s.g.box({-.75f, -.48f, .75f}, {.75f, .38f, .98f}, k);
            s.g.rbox({-.26f, -.62f, .65f}, {.26f, -.42f, 1.08f}, .05f, s.m(0x3a4048));
            s.g.box({-.18f, -.66f, .82f}, {.18f, -.60f, .98f}, s.glow(0xff4a3a));
            s.bar({0, -.2f, .48f}, {.2f, -.2f, .85f}, .04f, s.m(0xf0d050));
        });
        S("nuke", [](Sym& s) {
            M a = s.m(0x5f7a48, Pat::Panel, .4f), y = s.m(0xf6d23a), k = s.m(0x26262a);
            s.bar({-.42f, 0, -.42f}, {.32f, 0, .32f}, .40f, a);
            s.ell(.36f, 0, .36f, .40f, .40f, .40f, a);
            for (int i = 0; i < 4; i++) {
                f32 q = (f32)i * PI * .5f + PI * .25f;
                vec3 o{-.60f, 0, -.60f}, d{std::cos(q) * .5f, std::sin(q) * .4f, -std::cos(q) * .5f};
                s.bar(o, o + d, .07f, s.m(0xd8402c));
            }
            s.vol([&](vec3 q) {
                f32 r = std::hypot(q.x - .02f, q.z + .02f);
                if (q.y > -.30f || q.y < -.46f || r > .32f) return -1;
                f32 an = std::atan2(q.z + .02f, q.x - .02f);
                return r < .06f || (r > .10f && r < .28f && std::fmod(an + TAU + .52f, TAU / 3) < 1.05f) ? (int)k : (int)y;
            });
        });
        S("lightning", [](Sym& s) { s.bolt(s.glow(0xffe04a), 0, 0, 1.05f); });
        S("meteor", [](Sym& s) {
            M r = s.m(0x5a4038, Pat::Rock), l = s.glow(0xff8a2a), y = s.glow(0xffd84a);
            s.ball(-.35f, 0, -.38f, .50f, r);
            for (int i = 0; i < 6; i++) {
                f32 a = (f32)i * 1.1f;
                s.ball(-.35f + std::cos(a) * .36f, -.30f, -.38f + std::sin(a) * .34f, .09f, l);
            }
            for (int i = 0; i < 5; i++) {
                f32 o = ((f32)i - 2) * .20f;
                s.bar({-.10f + o * .7f, .1f, -.12f - o * .7f}, {.80f + o * .35f - std::fabs(o) * .6f, .1f, .82f - o * .35f - std::fabs(o) * .6f},
                    .17f, i & 1 ? y : l, .03f);
            }
        });
        S("meteorshower", [](Sym& s) {
            M r = s.m(0x5a4038, Pat::Rock), l = s.glow(0xff8a2a);
            vec3 c[3] = {{-.55f, 0, -.05f}, {.12f, 0, -.62f}, {.30f, 0, .22f}};
            for (auto& p : c) {
                s.ball(p.x, 0, p.z, .24f, r);
                for (int i = 0; i < 3; i++)
                    s.bar({p.x + .1f + ((f32)i - 1) * .1f, .05f, p.z + .1f - ((f32)i - 1) * .1f}, {p.x + .58f, .05f, p.z + .58f}, .11f,
                        i == 1 ? s.glow(0xffd84a) : l, .02f);
            }
        });
        S("quake", [](Sym& s) {
            s.block(s.m(0x7fb24a, Pat::Moss), s.m(0x8a6440, Pat::Noise), .75f, s.m(0x8c8a86, Pat::Rock));
            s.g.fill({-1, -.8f, .3f}, {1, .8f, 1.3f}, [&](vec3 q) {
                f32 w = .10f + (q.z - .3f) * .14f;
                return std::fabs(q.x - std::sin(q.y * 6) * .12f - std::sin(q.z * 9) * .08f) < w ? 0 : -1;
            });
            for (f32 q : {-1.f, 1.f}) s.bolt(s.glow(0xffb03a), q * .62f, .55f, .34f);
        });
        S("blackhole", [](Sym& s) {
            s.ball(0, 0, 0, .46f, s.m(0x0c0814, Pat::Plain, .2f));
            M o = s.glow(0xffa04a), p = s.glow(0xb86aff);
            s.vol([&](vec3 q) {
                f32 d = std::hypot(q.x, (q.y * .9f + q.z * 1.6f)), of = std::fabs(q.z * .55f - q.y * .9f);
                return d > .54f && d < .98f && of < .16f ? (d < .74f ? (int)o : (int)p) : -1;
            });
        });
        S("laser", [](Sym& s) {
            M w = s.m(0xe0e6ee, Pat::Panel, .6f), b = s.m(0x2a4a9a, Pat::Checker, .8f, 0x1c2f66, .6f), l = s.glow(0xff3a5a);
            s.g.rbox({-.26f, -.24f, 1.55f}, {.26f, .24f, 2.1f}, .06f, w);
            for (f32 q : {-1.f, 1.f}) s.g.box({q > 0 ? .32f : -1.0f, -.05f, 1.70f}, {q > 0 ? 1.0f : -.32f, .05f, 2.0f}, b);
            s.g.cone({0, 0, 1.35f}, .20f, .24f, s.dark());
            s.bar({0, 0, .28f}, {0, 0, -.88f}, .075f, l, .13f);
            s.ell(0, 0, -.88f, .42f, .30f, .12f, s.glow(0xffb04a));
        });
        S("tsunami", [](Sym& s) {
            M w = s.m(0x2f8ad8, Pat::Plain, .9f), f0 = s.m(0xf2fbff);
            s.vol([&](vec3 q) {
                if (std::fabs(q.y) > .45f) return -1;
                f32 h = -.55f + 1.25f * smoothstep(-.95f, .35f, q.x);
                f32 c = std::hypot(q.x - .42f, q.z - .22f);
                bool body = q.z < h && q.x < .55f && c > .40f;
                bool lip = c < .62f && c > .38f && q.z > .15f && q.x > .1f;
                bool base = q.z < -.55f && q.x < .98f;
                if (q.z < -.88f || q.x < -.98f) return -1;
                return body || lip || base ? (c < .50f || q.z > h - .10f ? (int)f0 : (int)w) : -1;
            });
        });
        S("flood", [](Sym& s) {
            s.vol([&](vec3 q) {
                return q.z < -.25f + std::sin(q.x * 6) * .07f && q.z > -.88f && std::fabs(q.x) < .95f && std::fabs(q.y) < .6f
                    ? (int)s.m(0x3a94e0, Pat::Plain, .9f)
                    : -1;
            });
            s.g.gableX({-.45f, -.35f, 1.30f}, {.45f, .35f, 1.30f}, .50f, s.m(0xc8503a, Pat::Tile));
            s.g.box({-.38f, -.28f, .9f}, {.38f, .28f, 1.32f}, s.m(0xf0e4c8, Pat::Plaster));
        });
        S("plague", [](Sym& s) {
            s.flask(s.m(0x7ad83a, Pat::Plain, .9f), true);
            for (int i = 0; i < 4; i++) s.ball(-.5f + (f32)i * .34f, -.2f, .55f + (f32)(i & 1) * .2f, .09f, s.glow(0xa8f04a));
        });
        S("virus", [](Sym& s) {
            M a = s.m(0x9ad03a, Pat::Noise, .3f), r = s.m(0xe04a5a);
            s.ball(0, 0, 0, .56f, a);
            for (int i = 0; i < 18; i++) {
                f32 z = 1 - 2 * ((f32)i + .5f) / 18, an = (f32)i * 2.4f, rr = std::sqrt(1 - z * z);
                vec3 d{std::cos(an) * rr, std::sin(an) * rr * .75f, z};
                s.bar(d * .5f, d * .82f, .05f, a);
                s.ball(d.x * .86f, d.y * .86f, d.z * .86f, .105f, r);
            }
        });
        S("freeze", [](Sym& s) {
            M i2 = s.m(0xb8e6fa, Pat::Ice, .9f, 0x7abfe8);
            for (int i = 0; i < 6; i++) {
                f32 x = -.65f + (f32)i * .26f, h = .6f + (f32)((i * 5) % 4) * .30f;
                s.bar({x, (f32)(i & 1) * .2f - .1f, -.85f}, {x * 1.15f, (f32)(i & 1) * .2f - .1f, -.85f + h}, .20f, i2, .03f);
            }
        });
        S("heat", [](Sym& s) {
            s.ball(0, 0, .42f, .42f, s.glow(0xff7a2a));
            for (int k = 0; k < 3; k++) {
                vec3 p{-.45f + (f32)k * .45f, 0, -.15f};
                for (int i = 1; i <= 6; i++) {
                    vec3 e{-.45f + (f32)k * .45f + std::sin((f32)i * 1.2f) * .10f, 0, -.15f - (f32)i * .12f};
                    s.bar(p, e, .06f, s.glow(0xffc04a));
                    p = e;
                }
            }
        });
        S("antimatter", [](Sym& s) {
            s.ball(0, 0, 0, .34f, s.glow(0xf0b0ff));
            for (int k = 0; k < 3; k++) {
                f32 a = (f32)k * PI / 3;
                M c = s.m(0x9a5af0, Pat::Plain, .7f);
                s.vol([&](vec3 q) {
                    f32 u = q.x * std::cos(a) + q.z * std::sin(a), v = -q.x * std::sin(a) + q.z * std::cos(a);
                    f32 d = std::hypot(u, v * 2.6f) - .88f;
                    return std::fabs(d) < .10f && std::fabs(q.y) < .06f ? (int)c : -1;
                });
                s.ball(std::cos(a) * .88f, -.05f, std::sin(a) * .88f, .12f, s.glow(0xffffff));
            }
        });
        S("emp", [](Sym& s) {
            s.ring(.80f, .085f, s.glow(0x6af0ff));
            s.ring(.52f, .055f, s.m(0x3a8af0, Pat::Plain, .6f));
            s.bolt(s.glow(0xf0ff8a), 0, 0, .62f);
        });
        S("timestop", [](Sym& s) {
            M b = s.gold(), gl = s.m(0xd8eef6, Pat::Plain, .9f), sd = s.m(0xf0c870, Pat::Sand);
            s.vol([&](vec3 q) {
                f32 z = std::fabs(q.z), r = std::hypot(q.x, q.y);
                if (z > .68f && z < .86f) return r < .58f ? (int)b : -1;
                if (z <= .68f) {
                    f32 w = .07f + .40f * std::pow(z / .68f, .8f);
                    if (r < w) return (q.z < 0 && z > .30f) || (q.z > 0 && z < .30f) ? (int)sd : (r > w - .07f ? (int)gl : (int)gl);
                }
                return -1;
            });
            for (f32 q : {-1.f, 1.f}) s.bar({q * .52f, 0, -.7f}, {q * .52f, 0, .7f}, .05f, b);
        });
        S("skull", [](Sym& s) { s.skull(s.m(0xf2ecdc, Pat::Noise, .1f)); });
        S("poison", [](Sym& s) { s.flask(s.m(0x8a3ad8, Pat::Plain, .9f), true); });
        S("death", [](Sym& s) {
            M b = s.steel();
            s.bar({-.35f, 0, -.9f}, {.25f, 0, .85f}, .065f, s.wood());
            vec3 p{.25f, 0, .78f};
            for (int i = 1; i <= 8; i++) {
                f32 u = (f32)i / 8.f;
                vec3 e{.25f - u * 1.05f, 0, .78f + .12f * std::sin(u * 3) - u * u * .55f};
                s.bar(p, e, .14f * (1.05f - u * .9f), b);
                p = e;
            }
        });
        // ---- 祝福と呪い
        S("bless", [](Sym& s) {
            s.heart(s.m(0xffd0dc, Pat::Plain, .6f), .82f, -.12f);
            s.ring(.42f, .07f, s.glow(0xffe88a), 0, 0, .86f);
        });
        S("heart", [](Sym& s) { s.heart(s.m(0xf0405a, Pat::Plain, .7f), 1.05f); });
        S("heal", [](Sym& s) {
            M g2 = s.m(0x4ad07a, Pat::Plain, .6f);
            s.vol([&](vec3 q) {
                return std::fabs(q.y) < .24f && ((std::fabs(q.x) < .26f && std::fabs(q.z) < .82f) || (std::fabs(q.z) < .26f && std::fabs(q.x) < .82f))
                    ? (int)g2
                    : -1;
            });
        });
        S("shield", [](Sym& s) {
            s.shieldS(s.m(0x4a8ae8, Pat::Plate, .6f), s.gold(), 1.05f, .05f);
            s.star(s.gold(), .34f, -.50f, -.18f, 0, .1f);
        });
        S("barrier", [](Sym& s) {
            s.ring(.86f, .07f, s.glow(0x8af0ff));
            s.shieldS(s.m(0x6ad0f0, Pat::HexPanel, .8f, 0xc8f8ff), s.m(0xeafcff), .72f, .02f);
        });
        S("haste", [](Sym& s) {
            M b = s.m(0x9a5a30, Pat::Leather, .2f), w = s.m(0xffffff, Pat::Feather);
            s.g.rbox({-.45f, -.26f, .55f}, {.05f, .26f, 1.75f}, .10f, b);
            s.g.rbox({-.45f, -.28f, .38f}, {.72f, .28f, .85f}, .16f, b);
            s.g.box({-.50f, -.30f, .28f}, {.75f, .30f, .42f}, s.dark());
            for (int i = 0; i < 4; i++)
                s.bar({-.32f, -.34f, .25f + (f32)i * .10f}, {-.95f + (f32)i * .06f, -.34f, .38f + (f32)i * .20f}, .10f, w, .04f);
        });
        S("strength", [](Sym& s) {
            M b = s.dark(), g2 = s.steel();
            s.bar({-.62f, 0, 0}, {.62f, 0, 0}, .085f, g2);
            for (f32 q : {-1.f, 1.f}) {
                s.vol([&](vec3 p) { return std::hypot(p.y, p.z) < .58f && std::fabs(p.x - q * .52f) < .10f ? (int)b : -1; });
                s.vol([&](vec3 p) { return std::hypot(p.y, p.z) < .40f && std::fabs(p.x - q * .74f) < .09f ? (int)b : -1; });
            }
        });
        S("wisdom", [](Sym& s) {
            M c = s.m(0x4a5ad0, Pat::Leather, .2f), p = s.m(0xfaf4e4);
            s.vol([&](vec3 q) {
                f32 z = q.z + .15f, bend = std::fabs(q.x) * .22f;
                if (std::fabs(q.x) > .92f || std::fabs(q.y) > .62f) return -1;
                f32 t = z - bend + q.y * -.35f;
                return t > -.12f && t < .0f
                    ? (int)c
                    : (t >= 0 && t < .12f && std::fabs(q.x) < .84f && std::fabs(q.y) < .54f && std::fabs(q.x) > .03f ? (int)p : -1);
            });
            s.star(s.glow(0xffe88a), .30f, -.1f, .08f, 0, .62f, 4, .35f);
        });
        S("fertility", [](Sym& s) {
            M n = s.m(0x9a6a3a, Pat::Thatch, .1f), e = s.m(0xfdf0dc, Pat::Plain, .4f), b = s.m(0x9ad0f0, Pat::Plain, .4f);
            s.ell(-.36f, -.05f, -.10f, .26f, .20f, .32f, e);  // 巣の中の卵
            s.ell(.36f, -.05f, -.10f, .26f, .20f, .32f, e);
            s.ell(0, -.16f, -.02f, .28f, .20f, .35f, b);
            s.vol([&](vec3 q) {
                const f32 z = (q.z + .92f) / .72f;
                return z > 0 && z < 1 && std::hypot(q.x, q.y * 1.7f) < .52f + .42f * std::sqrt(z)
                        && (z < .55f || std::hypot(q.x, q.y * 1.7f) > .40f || q.y < 0)
                    ? (int)n
                    : -1;
            });
            s.heart(s.m(0xf06a9a, Pat::Plain, .6f), .40f, .66f);
        });
        S("immortal", [](Sym& s) {
            M g2 = s.gold();
            s.vol([&](vec3 q) {
                f32 t = q.x / .95f;
                if (std::fabs(t) > 1) return -1;
                f32 z1 = .42f * std::sin(t * PI), z = std::fabs(std::fabs(q.z) - std::fabs(z1));
                return z < .10f / tmax(.35f, std::fabs(std::cos(t * PI))) * .8f && std::fabs(q.y) < .13f && std::fabs(q.z) < .56f ? (int)g2 : -1;
            });
        });
        S("idea", [](Sym& s) {
            M y = s.glow(0xffe88a);
            s.coin(0, .24f, .60f, y, .26f);
            s.plate(-.14f, .10f, [&](f32 x, f32 z) { return z < -.20f && z > -.50f && std::fabs(x) < .30f - (z < -.38f ? .04f : 0) ? (int)y : -1; });
            for (int i = 0; i < 3; i++)
                s.g.rbox({-.27f + .04f * (f32)i, -.16f, .50f - .13f * (f32)i}, {.27f - .04f * (f32)i, .12f, .60f - .13f * (f32)i}, .03f,
                    i == 2 ? s.dark() : s.steel());
            for (int i = 0; i < 5; i++) {  // 光
                const f32 a = -PI * .5f + (f32)i * PI / 4, c = std::sin(a), n = std::cos(a);
                s.bar({c * .74f, 0, .24f + n * .74f}, {c * .94f, 0, .24f + n * .94f}, .05f, y);
            }
        });
        S("luck", [](Sym& s) {
            M c = s.m(0x3fb04a, Pat::Leaves, .3f);
            for (int i = 0; i < 4; i++) {
                f32 a = (f32)i * PI / 2 + PI / 4;
                for (f32 q : {-.35f, .35f}) s.ell(std::sin(a + q) * .46f, 0, .10f + std::cos(a + q) * .46f, .25f, .12f, .25f, c);
            }
            s.bar({0, .02f, .05f}, {.30f, .02f, -.88f}, .055f, c);
        });
        S("courage", [](Sym& s) {
            s.flame({0, .1f, -.8f}, 1.05f);
            s.heart(s.m(0xe03048, Pat::Plain, .6f), .48f, -.28f, -.55f, -.25f);
        });
        S("peace", [](Sym& s) {
            M l = s.m(0x7ab84a, Pat::Leaves, .2f), b = s.m(0x8a6a3a, Pat::Bark);
            s.bar({-.75f, 0, -.7f}, {.7f, 0, .7f}, .05f, b);
            for (int i = 0; i < 6; i++) {
                f32 t = -.55f + (f32)i * .23f;
                for (f32 q : {-1.f, 1.f})
                    s.vol([&](vec3 p) {
                        f32 cx = t + q * -.17f, cz = t + q * .17f;
                        f32 u = (p.x - cx) * (q > 0 ? .1f : .99f) + (p.z - cz) * (q > 0 ? .99f : .1f),
                            v = (p.x - cx) * (q > 0 ? .99f : -.1f) + (p.z - cz) * (q > 0 ? -.1f : .99f);
                        return sq(u / .20f) + sq(v / .085f) + sq(p.y / .07f) < 1 ? (int)l : -1;
                    });
            }
            s.ball(.1f, -.1f, -.12f, .10f, s.m(0x4a5a2a));
        });
        S("love", [](Sym& s) {
            s.heart(s.m(0xf0608a, Pat::Plain, .7f), .72f, -.10f, -.35f, -.05f, -.30f);
            s.heart(s.m(0xf8a0b8, Pat::Plain, .7f), .58f, .18f, .02f, .28f, .42f);
        });
        S("youth", [](Sym& s) {
            M g2 = s.m(0x5ad0a0, Pat::Plain, .6f);
            s.vol([&](vec3 q) {
                f32 d = std::hypot(q.x, q.z), a = std::atan2(q.z, q.x);
                return std::fabs(d - .66f) < .12f && std::fabs(q.y) < .13f && !(a > .1f && a < 1.0f) ? (int)g2 : -1;
            });
            s.plate(-.13f, .13f, [&](f32 x, f32 z) {
                f32 u = x - .66f, w = z - .18f;
                return w > -.28f && w < .16f && std::fabs(u) < (w + .28f) * .85f ? (int)g2 : -1;
            });
            s.star(s.glow(0xfff0a0), .30f, -.08f, .08f, 0, 0, 5);
        });
        S("goldrain", [](Sym& s) {
            M g2 = s.gold();
            f32 p[5][2] = {{-.45f, .5f}, {.35f, .62f}, {-.05f, .0f}, {.55f, -.25f}, {-.5f, -.45f}};
            for (auto& q : p) s.vol([&](vec3 v2) { return std::hypot(v2.x - q[0], v2.z - q[1]) < .27f && std::fabs(v2.y) < .08f ? (int)g2 : -1; });
        });
        S("curse", [](Sym& s) {
            s.skull(s.m(0xb89ad8, Pat::Noise, .2f), .05f, .82f);
            M p = s.glow(0xa04af0);
            for (int i = 0; i < 8; i++) {
                f32 a = (f32)i * TAU / 8;
                s.bar({std::cos(a) * .72f, .3f, std::sin(a) * .72f}, {std::cos(a) * 1.0f, .3f, std::sin(a) * 1.0f}, .06f, p, .02f);
            }
        });
        S("madness", [](Sym& s) {
            M r = s.m(0xe04a6a, Pat::Plain, .4f);
            vec3 p{0, 0, 0};
            for (int i = 1; i <= 34; i++) {
                f32 a = (f32)i * .42f, d = (f32)i * .025f;
                vec3 e{std::cos(a) * d, 0, std::sin(a) * d};
                s.bar(p, e, .07f, r);
                p = e;
            }
        });
        S("sleep", [](Sym& s) {
            M b = s.m(0x7a9af0, Pat::Plain, .5f);
            for (int k = 0; k < 3; k++) {
                f32 S2 = .62f - (f32)k * .15f, cx = -.45f + (f32)k * .52f, cz = -.42f + (f32)k * .55f;
                s.plate(-.12f, .12f, [&](f32 x, f32 z) {
                    f32 u = (x - cx) / S2, w = (z - cz) / S2;
                    if (std::fabs(u) > .5f || std::fabs(w) > .5f) return -1;
                    return std::fabs(w) > .33f || std::fabs(u - w) < .17f ? (int)b : -1;
                });
            }
        });
        S("slow", [](Sym& s) {
            M sh = s.m(0xb87a4a, Pat::Shellrib, .4f), b = s.m(0xe8d08a, Pat::Hide, .4f);
            s.ell(-.12f, 0, .05f, .58f, .36f, .58f, sh);
            s.ring(.30f, .06f, s.m(0x7a4a28), -.34f, -.12f, .05f);
            s.ell(.1f, 0, -.58f, .85f, .26f, .18f, b);
            s.bar({.72f, 0, -.5f}, {.78f, 0, .05f}, .15f, b);
            for (f32 q : {-1.f, 1.f}) {
                s.bar({.78f, q * .08f, .1f}, {.86f, q * .12f, .45f}, .035f, b);
                s.ball(.86f, q * .12f, .48f, .07f, s.m(0x26262a));
            }
        });
        S("weaken", [](Sym& s) {
            M b = s.m(0x9aa4ae, Pat::Rust, .3f, 0x8a5a3a);
            s.bar({-.7f, 0, -.75f}, {-.45f, 0, -.48f}, .075f, s.wood());
            s.bar({-.62f, 0, -.18f}, {-.15f, 0, -.65f}, .065f, s.gold());
            s.bar({-.36f, 0, -.40f}, {.10f, 0, .08f}, .115f, b);
            s.bar({.28f, 0, .42f}, {.75f, 0, .72f}, .11f, b, .02f);
        });
        S("hunger", [](Sym& s) {
            M b = s.m(0xf4ecd8, Pat::Noise);
            s.bar({-.45f, 0, -.45f}, {.45f, 0, .45f}, .13f, b);
            for (f32 q : {-1.f, 1.f}) {
                s.ball(q * .62f, 0, q * .40f, .20f, b);
                s.ball(q * .40f, 0, q * .62f, .20f, b);
            }
        });
        S("jealousy", [](Sym& s) {
            M w = s.m(0xf0f6e8), g2 = s.m(0x4ac04a, Pat::Plain, .8f), k = s.m(0x14181a);
            s.vol([&](vec3 q) {
                return std::hypot(q.x / .98f, std::fabs(q.z) / .55f + sq(q.x) * .25f) < 1
                        && std::fabs(q.y) < .32f * std::sqrt(tmax(0.f, 1 - sq(q.x) - sq(q.z / .6f))) + .05f
                    ? (int)w
                    : -1;
            });
            s.ell(0, -.24f, 0, .36f, .18f, .36f, g2);
            s.ell(0, -.36f, 0, .12f, .12f, .28f, k);
        });
        S("eye", [](Sym& s) {
            M w = s.m(0xf6f8fa), g2 = s.m(0x4a9af0, Pat::Plain, .8f), k = s.m(0x14181a);
            s.vol([&](vec3 q) {
                return std::hypot(q.x / .98f, std::fabs(q.z) / .55f + sq(q.x) * .25f) < 1
                        && std::fabs(q.y) < .32f * std::sqrt(tmax(0.f, 1 - sq(q.x) - sq(q.z / .6f))) + .05f
                    ? (int)w
                    : -1;
            });
            s.ell(0, -.24f, 0, .36f, .18f, .36f, g2);
            s.ell(0, -.36f, 0, .18f, .12f, .18f, k);
        });
        S("possess", [](Sym& s) {
            M b = s.m(0xf4c89a, Pat::Skin);
            s.g.rbox({-.42f, -.20f, .25f}, {.42f, .20f, 1.0f}, .14f, b);
            s.g.rbox({-.40f, -.17f, .9f}, {-.14f, .17f, 1.95f}, .12f, b);
            for (int i = 0; i < 3; i++) s.g.rbox({-.10f + (f32)i * .20f, -.22f, .85f}, {.08f + (f32)i * .20f, .16f, 1.22f}, .08f, b);
            s.g.rbox({-.62f, -.18f, .5f}, {-.34f, .12f, 1.0f}, .10f, b);
            for (int i = 0; i < 3; i++) {
                f32 a = -.5f + (f32)i * .5f;
                s.bar({-.27f + std::sin(a) * .28f, 0, 1.0f - .12f + std::cos(a) * .10f},
                    {-.27f + std::sin(a) * .42f, 0, 1.0f - .1f + std::cos(a) * .26f}, .04f, s.glow(0xffe07a));
            }
        });
        // ---- 文明と国家
        S("crown", [](Sym& s) {
            M g2 = s.gold(), r = s.m(0xd8344a, Pat::Cloth);
            s.vol([&](vec3 q) {
                f32 d = std::hypot(q.x, q.y * 1.35f), a = std::atan2(q.y * 1.35f, q.x),
                    top = .12f + .62f * tmax(0.f, 1 - std::fabs(std::fmod(std::fabs(a) + PI / 5, TAU / 5) - PI / 5) / (PI / 5));
                if (q.z < -.62f) return -1;
                if (d < .80f && d > .64f && q.z < top) return q.z < -.40f && q.z > -.52f && std::fmod(std::fabs(a) * 5, 1.f) < .5f ? (int)r : (int)g2;
                return d <= .64f && q.z < -.30f ? (int)r : -1;
            });
            for (int i = 0; i < 5; i++) {
                f32 a = PI / 5 + (f32)i * TAU / 5 + PI;
                s.ball(
                    std::cos(a) * .72f, std::sin(a) * .53f, .78f, .11f, i & 1 ? s.m(0x4a8af0, Pat::Crystal, .9f) : s.m(0xf0405a, Pat::Crystal, .9f));
            }
        });
        S("war", [](Sym& s) {
            s.sword({-.75f, -.12f, -.78f}, {.72f, -.12f, .85f}, s.steel());
            s.sword({.75f, .12f, -.78f}, {-.72f, .12f, .85f}, s.steel());
        });
        S("sword", [](Sym& s) { s.sword({-.62f, 0, -.72f}, {.70f, 0, .85f}, s.steel(), 1.25f); });
        S("treaty", [](Sym& s) {
            M p = s.m(0xf4e6c4, Pat::Cloth);
            s.g.box({-.6f, -.07f, .45f}, {.6f, .07f, 1.8f}, p);
            s.g.cylX({-.72f, 0, 1.85f}, .15f, 1.44f, p);
            s.g.cylX({-.72f, 0, .42f}, .15f, 1.44f, p);
            M t = s.m(0x6a5038);
            for (int i = 0; i < 4; i++) s.g.box({-.42f, -.11f, 1.55f - (f32)i * .19f}, {.42f - (f32)(i % 2) * .2f, -.06f, 1.61f - (f32)i * .19f}, t);
            s.vol([&](vec3 q) {
                return std::hypot(q.x - .28f, q.z + .42f) < .19f && q.y < -.05f && q.y > -.20f ? (int)s.m(0xd8344a, Pat::Plain, .5f) : -1;
            });
        });
        S("alliance", [](Sym& s) {
            s.ring(.44f, .115f, s.gold(), 0, -.34f, 0);
            s.ring(.44f, .115f, s.m(0x6ab0f0, Pat::Metal, .7f), .04f, .34f, 0);
            s.vol([&](vec3 q) {
                f32 d = std::hypot(q.x + .34f, q.z) - .44f;
                return q.z > 0 && d * d + q.y * q.y < .115f * .115f && q.x > -.34f ? (int)s.gold() : -1;
            });
        });
        S("rebel", [](Sym& s) {
            s.bar({-.35f, 0, -.9f}, {.05f, 0, .05f}, .12f, s.wood());
            s.bar({-.02f, 0, -.08f}, {.12f, 0, .18f}, .19f, s.dark());
            s.flame({.12f, 0, .10f}, .62f);
        });
        S("flag", [](Sym& s) {
            s.bar({-.68f, 0, -.92f}, {-.68f, 0, .92f}, .06f, s.wood());
            s.ball(-.68f, 0, .95f, .11f, s.gold());
            M f0 = s.m(0x3a7ae0, Pat::Cloth), y = s.gold();
            s.vol([&](vec3 q) {
                f32 u = q.x + .68f;
                f32 w = std::sin(u * 4.6f) * .12f;
                if (u < 0 || u > 1.55f || std::fabs(q.y - w) > .05f || std::fabs(q.z - .32f - w * .4f) > .46f) return -1;
                return std::hypot(u - .74f, q.z - .32f - w * .4f) < .20f ? (int)y : (int)f0;
            });
        });
        S("found", [](Sym& s) {
            s.block(s.m(0x7fb24a, Pat::Moss), s.m(0x8a6440, Pat::Noise), .35f);
            s.bar({-.25f, 0, -.3f}, {-.25f, 0, .95f}, .05f, s.wood());
            s.g.box({-.25f, -.05f, 1.55f}, {.55f, .05f, 2.05f}, s.m(0xf0503c, Pat::Cloth));
        });
        S("levelup", [](Sym& s) {
            s.arrowUp(0, .12f, .92f, s.glow(0xffd84a));
            s.star(s.glow(0xffffff), .20f, -.5f, -.40f, 0, .30f);
        });
        S("limitbreak", [](Sym& s) {
            M c = s.steel();
            s.ring(.26f, .10f, c, 0, -.62f, -.10f);
            s.ring(.26f, .10f, c, 0, .62f, -.10f);
            s.bar({-.38f, 0, -.1f}, {-.18f, 0, .05f}, .10f, c);
            s.bar({.38f, 0, -.1f}, {.18f, 0, -.25f}, .10f, c);
            s.star(s.glow(0xffd84a), .42f, -.1f, .1f, 0, -.05f, 8, .4f);
            s.arrowUp(0, .72f, .34f, s.glow(0x8af0ff));
        });
        S("tech", [](Sym& s) {
            M liq = s.m(0x4ad0f0, Pat::Plain, .9f), gl = s.m(0xe0f2f8, Pat::Plain, .9f);
            s.vol([&](vec3 q) {
                f32 z = q.z + .85f;
                f32 r = z < .95f ? lerp(.66f, .17f, z / .95f) : .17f;
                if (z < 0 || z > 1.62f) return -1;
                f32 d = std::hypot(q.x, q.y);
                if (z > 1.52f) return d < .26f ? (int)gl : -1;
                return d < r ? (z < .55f && d < r ? (int)liq : (int)gl) : -1;
            });
            for (int i = 0; i < 3; i++) s.ball(-.2f + (f32)i * .22f, -.42f, -.62f + (f32)(i & 1) * .22f, .07f, s.m(0xffffff));
        });
        S("coin", [](Sym& s) {
            M g2 = s.gold(), d = s.m(0xc8902a, Pat::Metal, .6f);
            for (int k = 0; k < 4; k++)
                s.vol([&](vec3 q) {
                    return std::hypot(q.x - .28f + (f32)(k & 1) * .06f, q.y * 1.2f) < .52f && q.z > -.88f + (f32)k * .22f
                            && q.z < -.70f + (f32)k * .22f
                        ? (int)(k & 1 ? d : g2)
                        : -1;
                });
            s.vol([&](vec3 q) {
                f32 r = std::hypot(q.x + .32f, q.z - .22f);
                return r < .56f && std::fabs(q.y + .22f) < .10f
                    ? (int)(r > .44f || (std::fabs(q.x + .32f) < .08f && std::fabs(q.z - .22f) < .28f) ? d : g2)
                    : -1;
            });
        });
        S("food", [](Sym& s) {
            M b = s.m(0xd8924a, Pat::Noise, .2f), t = s.m(0xf4d8a0);
            s.ell(0, 0, -.12f, .88f, .52f, .48f, b);
            for (int i = -1; i <= 1; i++)
                s.vol([&](vec3 q) {
                    return std::fabs(q.x - (f32)i * .42f - q.z * .4f) < .07f && q.y < .1f
                            && sq(q.x / .90f) + sq(q.y / .54f) + sq((q.z + .12f) / .50f) < 1 && q.z > .08f
                        ? (int)t
                        : -1;
                });
        });
        S("meat", [](Sym& s) {
            s.ell(.18f, 0, .12f, .62f, .44f, .52f, s.m(0xb85a34, Pat::Noise, .5f));
            s.bar({-.25f, 0, -.28f}, {-.68f, 0, -.70f}, .10f, s.m(0xf6eedc));
            s.ball(-.76f, 0, -.66f, .13f, s.m(0xf6eedc));
            s.ball(-.64f, 0, -.80f, .13f, s.m(0xf6eedc));
        });
        S("wood", [](Sym& s) {
            M b = s.m(0x7a5030, Pat::Bark), e = s.m(0xe0b878, Pat::Plain), r2 = s.m(0xb8884a);
            auto lg = [&](f32 y, f32 z) {
                s.vol([&](vec3 q) {
                    f32 d = std::hypot(q.x - y, q.z - z);
                    return d < .40f && std::fabs(q.y) < .70f
                        ? (q.y < -.58f && d < .34f ? (std::fabs(d - .19f) < .04f || d < .05f ? (int)r2 : (int)e) : (int)b)
                        : -1;
                });
            };
            lg(-.43f, -.42f);
            lg(.43f, -.42f);
            lg(.0f, .28f);
        });
        S("stone", [](Sym& s) {
            M a = s.m(0xa8a49e, Pat::Rock);
            s.g.rbox({-.85f, -.45f, .30f}, {.05f, .40f, .92f}, .08f, a);
            s.g.rbox({.08f, -.42f, .30f}, {.86f, .42f, .86f}, .08f, s.m(0x928e88, Pat::Rock));
            s.g.rbox({-.42f, -.38f, .92f}, {.44f, .36f, 1.50f}, .08f, s.m(0xb8b4ae, Pat::Rock));
        });
        S("iron", [](Sym& s) {
            auto ing = [&](f32 x, f32 y, f32 z, M a) {
                s.vol([&](vec3 q) {
                    f32 u = q.z - z;
                    return u > 0 && u < .38f && std::fabs(q.x - x) < .44f - u * .22f && std::fabs(q.y - y) < .26f - u * .18f ? (int)a : -1;
                });
            };
            M a = s.m(0xb4c0cc, Pat::Metal, .8f), b = s.m(0x98a6b4, Pat::Metal, .8f);
            ing(-.46f, 0, -.72f, a);
            ing(.46f, 0, -.72f, b);
            ing(0, 0, -.32f, a);
        });
        S("goldbar", [](Sym& s) {
            auto ing = [&](f32 x, f32 z, M a) {
                s.vol([&](vec3 q) {
                    f32 u = q.z - z;
                    return u > 0 && u < .38f && std::fabs(q.x - x) < .44f - u * .22f && std::fabs(q.y) < .26f - u * .18f ? (int)a : -1;
                });
            };
            ing(-.46f, -.72f, s.gold());
            ing(.46f, -.72f, s.m(0xe0a83a, Pat::Metal, .7f));
            ing(0, -.32f, s.gold());
        });
        S("coal", [](Sym& s) {
            for (int i = 0; i < 9; i++)
                s.ell(-.5f + (f32)(i % 3) * .5f, -.1f + (f32)(i / 5) * .2f, -.55f + (f32)(i / 3) * .36f, .30f - (f32)(i / 3) * .04f, .28f, .24f,
                    s.m(i & 1 ? 0x2a2a30 : 0x3a3a42, Pat::Rock, .4f));
        });
        S("gem", [](Sym& s) {
            M a = s.m(0x4ad8e8, Pat::Crystal, .9f, 0x2a90c8);
            s.vol([&](vec3 q) {
                f32 z = q.z;
                f32 r = z > .18f ? lerp(.86f, .52f, (z - .18f) / .40f) : lerp(.02f, .86f, (z + .88f) / 1.06f);
                return z > -.88f && z < .58f && std::fabs(q.x) + std::fabs(q.y) * .6f < r ? (int)a : -1;
            });
        });
        S("energy", [](Sym& s) {
            M b = s.dark();
            s.g.rbox({-.42f, -.30f, .30f}, {.42f, .30f, 1.85f}, .10f, b);
            s.g.box({-.18f, -.14f, 1.85f}, {.18f, .14f, 2.02f}, s.steel());
            s.g.box({-.34f, -.35f, .40f}, {.34f, -.29f, 1.30f}, s.glow(0x7aff8a));
            s.bolt(s.glow(0xffe04a), 0, .05f, .55f);
        });
        S("people", [](Sym& s) {
            M b = s.m(0x4a8af0, Pat::Cloth), sk = s.m(0xf4c89a, Pat::Skin), h = s.m(0x5a3a24, Pat::Fur);
            auto p = [&](f32 x, f32 y, f32 k, M c) {
                s.vol([&](vec3 q) {
                    f32 z = (q.z + .85f) / k;
                    return z > 0 && z < .85f && sq((q.x - x) / (k * (.46f - z * .16f))) + sq((q.y - y) / (k * .30f)) < 1 ? (int)c : -1;
                });
                s.ell(x, y, -.85f + 1.12f * k, .32f * k, .30f * k, .32f * k, sk);
                s.ell(x, y + .04f, -.85f + 1.22f * k, .34f * k, .31f * k, .26f * k, h);
            };
            p(-.55f, .25f, .78f, s.m(0xe0803a, Pat::Cloth));
            p(.55f, .25f, .78f, s.m(0x4ab06a, Pat::Cloth));
            p(0, -.15f, 1.0f, b);
        });
        S("smile", [](Sym& s) {
            M y = s.m(0xffd24a, Pat::Plain, .3f), k = s.m(0x4a3020, Pat::Plain, 0), p = s.m(0xf59a6a, Pat::Plain, 0);
            s.coin(0, 0, .92f, y);
            s.onCoin(.92f, [&](f32 x, f32 z) {
                const f32 X = std::fabs(x);
                if (std::hypot(X - .32f, (z - .20f) * .72f) < .11f) return (int)k;
                if (std::hypot((X - .60f) * .8f, z + .12f) < .11f) return (int)p;
                const f32 d = std::hypot(x, z - .02f);
                return z < -.14f && d > .40f && d < .53f ? (int)k : -1;
            });
        });
        S("army", [](Sym& s) {
            M b = s.m(0xaab6c4, Pat::Metal, .7f), k = s.m(0x20242c, Pat::Plain, 0), g0 = s.gold(), r = s.m(0xd8344a, Pat::Feather);
            s.vol([&](vec3 q) {  // 正面を向いたかぶと
                const f32 z = q.z, x = std::fabs(q.x),
                          w = z > .10f ? .66f * std::sqrt(tmax(0.f, 1 - sq((z - .10f) / .62f))) : .66f - .16f * (.10f - z) / .94f;
                if (z < -.84f || z > .72f || x > w || q.y > .12f || q.y < -.30f * std::sqrt(tmax(0.f, 1 - sq(x / tmax(.05f, w))))) return -1;
                if (z < .02f && z > -.18f && x < .50f) return (int)k;  // 目の所
                if (z <= -.18f && x < .07f) return (int)k;
                return (int)(std::fabs(z - .12f) < .06f || (x > w - .09f && z < .1f) ? g0 : b);
            });
            s.vol([&](vec3 q) {  // 羽かざり
                const f32 z = q.z - .60f, x = std::fabs(q.x);
                return z > 0 && z < .44f && x < .16f + z * .55f - z * z * .5f && std::fabs(q.y) < .10f ? (int)r : -1;
            });
        });
        S("culture", [](Sym& s) {
            M w = s.m(0xf8f4ea, Pat::Plain, .4f), k = s.m(0x2a2430), r = s.m(0xe04a5a);
            s.vol([&](vec3 q) {
                f32 z = q.z, x = q.x;
                f32 w2 = z > 0 ? .70f : .70f * std::sqrt(tmax(0.f, 1 - sq(z / .90f)));
                if (std::fabs(x) > w2 || z > .68f || z < -.90f) return -1;
                f32 y = q.y - x * x * .5f + .1f;
                if (std::fabs(y) > .13f) return -1;
                if (std::hypot((std::fabs(x) - .30f) / .17f, (z - .22f) / .11f) < 1) return (int)k;
                f32 d = std::hypot(x, z + .10f);
                if (d > .30f && d < .46f && z < -.22f) return (int)r;
                return (int)w;
            });
        });
        S("faith", [](Sym& s) {
            M g2 = s.gold();
            s.ring(.46f, .085f, g2);
            s.ball(0, 0, 0, .20f, s.glow(0xffe88a));
            for (int i = 0; i < 8; i++) {
                f32 a = (f32)i * TAU / 8;
                s.bar({std::sin(a) * .54f, 0, std::cos(a) * .54f}, {std::sin(a) * (i & 1 ? .78f : .98f), 0, std::cos(a) * (i & 1 ? .78f : .98f)},
                    .085f, g2, .025f);
            }
        });
        S("trade", [](Sym& s) {
            M w = s.wood(), g2 = s.gold();
            s.g.cyl({0, 0, .22f}, .40f, .12f, w);
            s.bar({0, 0, -.85f}, {0, 0, .72f}, .06f, g2);
            s.bar({-.72f, 0, .50f}, {.72f, 0, .66f}, .05f, g2);
            for (f32 q : {-1.f, 1.f}) {
                f32 z = q < 0 ? .50f : .66f;
                for (f32 k : {-.18f, .18f}) s.bar({q * .72f, 0, z}, {q * .72f + k, 0, z - .52f}, .02f, g2);
                s.vol([&](vec3 p) {
                    f32 d = std::hypot(p.x - q * .72f, p.y);
                    return d < .28f && p.z > z - .66f && p.z < z - .50f ? (int)g2 : -1;
                });
            }
        });
        S("statue", [](Sym& s) {
            M a = s.gold();
            s.g.box({-.5f, -.4f, .25f}, {.5f, .4f, .55f}, s.m(0x5a4636, Pat::Marble));
            s.vol([&](vec3 q) {
                f32 z = q.z + .57f;
                f32 r = z < .3f ? .30f - z * .7f : (z < .55f ? .10f + (z - .3f) * .5f : .22f + std::sqrt(sat((z - .55f) / .75f)) * .30f);
                return z > 0 && z < 1.3f && std::hypot(q.x, q.y) < r ? (z > 1.18f && std::hypot(q.x, q.y) < r - .1f ? 0 : (int)a) : -1;
            });
            for (f32 q : {-1.f, 1.f}) s.ring(.22f, .055f, a, 0, q * .56f, .42f);
        });
        // ---- UI
        S("inspect", [](Sym& s) {
            s.ring(.50f, .11f, s.gold(), 0, -.18f, .22f);
            s.vol([&](vec3 q) {
                return std::hypot(q.x + .18f, q.z - .22f) < .44f && std::fabs(q.y) < .06f ? (int)s.m(0xb8e4fa, Pat::Plain, .95f) : -1;
            });
            s.bar({.22f, 0, -.20f}, {.78f, 0, -.78f}, .14f, s.wood());
        });
        S("settings", [](Sym& s) {
            M a = s.steel();
            s.vol([&](vec3 q) {
                f32 r = std::hypot(q.x, q.z), an = std::atan2(q.z, q.x);
                f32 lim = .66f + (std::cos(an * 8) > .1f ? .24f : 0);
                return r < lim && r > .28f && std::fabs(q.y) < .20f ? (int)a : -1;
            });
        });
        S("laws", [](Sym& s) {
            M p = s.m(0xf4e6c4, Pat::Cloth), t = s.m(0x6a5038);
            s.g.box({-.55f, -.06f, .40f}, {.55f, .06f, 1.9f}, p);
            s.g.cylX({-.68f, 0, 1.92f}, .14f, 1.36f, s.gold());
            s.g.cylX({-.68f, 0, .38f}, .14f, 1.36f, s.gold());
            for (int i = 0; i < 5; i++) {
                s.g.box({-.40f, -.10f, 1.60f - (f32)i * .23f}, {-.26f, -.05f, 1.72f - (f32)i * .23f}, i & 1 ? s.m(0xe04a5a) : s.m(0x4ab86a));
                s.g.box({-.14f, -.10f, 1.63f - (f32)i * .23f}, {.42f, -.05f, 1.69f - (f32)i * .23f}, t);
            }
        });
        S("save", [](Sym& s) {
            M a = s.m(0x3a6ad0, Pat::Plain, .4f);
            s.g.rbox({-.80f, -.14f, .30f}, {.80f, .14f, 1.92f}, .07f, a);
            s.g.box({-.50f, -.20f, .32f}, {.50f, -.10f, .98f}, s.m(0xf4f4f0));
            s.g.box({-.40f, -.20f, 1.42f}, {.40f, -.10f, 1.94f}, s.steel());
            s.g.box({.08f, -.24f, 1.50f}, {.26f, -.16f, 1.86f}, s.dark());
        });
        S("world", [](Sym& s) {
            M o = s.m(0x2f80d0, Pat::Plain, .8f), l = s.m(0x5fb04a, Pat::Moss), w = s.m(0xffffff);
            s.vol([&](vec3 q) {
                f32 d = std::sqrt(dot(q, q));
                if (d > .84f) return -1;
                if (std::fabs(q.z) > .74f) return (int)w;
                return vnoise(q.x * 2.6f + 7, q.z * 2.6f + q.y * 1.5f, 21) > .52f ? (int)l : (int)o;
            });
            s.ring(.96f, .045f, s.gold());
        });
        S("history", [](Sym& s) {
            M c = s.m(0x8a3a34, Pat::Leather, .2f), p = s.m(0xf6ecd4);
            s.g.rbox({-.70f, -.24f, .28f}, {.70f, .24f, 1.95f}, .06f, c);
            s.g.box({-.60f, -.18f, .22f}, {.74f, .18f, 1.88f}, p);
            s.g.box({-.70f, -.26f, .28f}, {-.52f, .26f, 1.95f}, s.gold());
            s.star(s.gold(), .30f, -.34f, -.20f, .1f, .05f);
        });
        S("stats", [](Sym& s) {
            u32 c[4] = {0x4a8af0, 0x4ac07a, 0xf5b83a, 0xf0605a};
            for (int i = 0; i < 4; i++)
                s.g.box({-.88f + (f32)i * .46f, -.20f, .30f}, {-.52f + (f32)i * .46f, .20f, .30f + .45f + (f32)i * .40f}, s.m(c[i], Pat::Plain, .4f));
        });
        S("map", [](Sym& s) {
            M a = s.m(0x8ac46a), b = s.m(0x5aa8e0), c = s.m(0xe8d8a0), r = s.m(0xe04a3a);
            s.vol([&](vec3 q) {
                f32 fo = std::fabs(std::fmod(q.x + 3.f, .62f) - .31f) * .5f;
                if (std::fabs(q.x) > .93f || std::fabs(q.z) > .70f || std::fabs(q.y - fo + .1f) > .045f) return -1;
                f32 n = vnoise(q.x * 3 + 4, q.z * 3, 11);
                if (std::fabs(q.x - q.z) < .05f) return (int)r;
                return n > .55f ? (int)a : (n > .42f ? (int)c : (int)b);
            });
        });
        S("camera", [](Sym& s) {
            s.g.rbox({-.85f, -.24f, .55f}, {.85f, .24f, 1.62f}, .12f, s.m(0x3a4250, Pat::Leather, .2f));
            s.g.rbox({-.34f, -.2f, 1.55f}, {.34f, .2f, 1.82f}, .06f, s.m(0x5a6474));
            s.vol([&](vec3 q) {
                f32 d = std::hypot(q.x, q.z + .04f);
                return d < .42f && q.y < 0 && q.y > -.46f ? (d < .28f ? (int)s.m(0x5ab0f0, Pat::Plain, .95f) : (int)s.steel()) : -1;
            });
        });
        S("trophy", [](Sym& s) {
            M a = s.gold();
            s.g.box({-.42f, -.34f, .25f}, {.42f, .34f, .50f}, s.wood());
            s.vol([&](vec3 q) {
                f32 z = q.z + .62f;
                f32 r = z < .45f ? .13f : .13f + std::sqrt(sat((z - .45f) / .8f)) * .42f;
                return z > 0 && z < 1.36f && std::hypot(q.x, q.y) < r ? (int)a : -1;
            });
            for (f32 q : {-1.f, 1.f}) s.ring(.24f, .06f, a, 0, q * .62f, .35f);
        });
        S("star", [](Sym& s) { s.star(s.m(0xffd24a, Pat::Plain, .5f), .98f, -.2f, .2f); });
        S("dice", [](Sym& s) {
            M a = s.m(0xfaf6ee, Pat::Plain, .4f), k = s.m(0xd8344a, Pat::Plain, 0), b = s.m(0x2f6fc0, Pat::Plain, 0);
            // 奥行きは絵の上へ伸びるので、上の面は低くしておく
            s.g.rbox({-.74f, -.24f, .30f}, {.74f, .24f, 1.72f}, .16f, a);
            for (f32 x : {-1.f, 1.f})
                for (f32 z : {-1.f, 1.f}) s.ell(x * .38f, -.24f, -.11f + z * .38f, .145f, .05f, .145f, k);
            s.ell(0, -.24f, -.11f, .145f, .05f, .145f, k);
            for (f32 x : {-.32f, .32f}) s.ell(x, .02f, .60f, .13f, .10f, .04f, b);
        });
        S("clock", [](Sym& s) {
            s.vol([&](vec3 q) {
                f32 d = std::hypot(q.x, q.z);
                return d < .88f && std::fabs(q.y) < .16f ? (d > .72f ? (int)s.gold() : (int)s.m(0xfaf6ec)) : -1;
            });
            s.g.box({-.05f, -.24f, 1.08f}, {.05f, -.14f, 1.66f}, s.dark());
            s.g.box({-.03f, -.24f, 1.07f}, {.46f, -.14f, 1.16f}, s.dark());
        });
        S("palette", [](Sym& s) {
            M w = s.m(0xd8a868, Pat::PlankH);
            s.vol([&](vec3 q) {
                return sq(q.x / .95f) + sq(q.z / .72f) < 1 && std::fabs(q.y) < .10f && std::hypot(q.x - .42f, q.z + .26f) > .17f ? (int)w : -1;
            });
            u32 c[5] = {0xf0503c, 0xf8d04a, 0x5ac85a, 0x4a9af0, 0xb06ae0};
            for (int i = 0; i < 5; i++) {
                f32 a = .5f + (f32)i * .66f;
                s.ell(std::cos(a) * .58f, -.12f, std::sin(a) * .42f, .15f, .08f, .13f, s.m(c[i], Pat::Plain, .6f));
            }
        });
        S("music", [](Sym& s) {
            M k = s.m(0x4a5ae0, Pat::Plain, .5f);
            s.ell(-.45f, 0, -.55f, .30f, .18f, .22f, k);
            s.ell(.42f, 0, -.40f, .30f, .18f, .22f, k);
            s.g.box({-.24f, -.10f, .55f}, {-.12f, .10f, 1.80f}, k);
            s.g.box({.62f, -.10f, .70f}, {.74f, .10f, 1.95f}, k);
            s.vol([&](vec3 q) {
                f32 z = .68f + (q.x + .24f) * .15f;
                return q.x > -.24f && q.x < .74f && q.z < z + .16f && q.z > z - .16f && std::fabs(q.y) < .10f ? (int)k : -1;
            });
        });
        S("thermo", [](Sym& s) {
            M w = s.m(0xf0f4f8, Pat::Plain, .8f), r = s.m(0xf0402c, Pat::Plain, .7f);
            s.g.rbox({-.20f, -.16f, .70f}, {.20f, .16f, 2.0f}, .15f, w);
            s.ball(0, 0, -.55f, .36f, r);
            s.g.box({-.08f, -.20f, .75f}, {.08f, -.10f, 1.65f}, r);
            for (int i = 0; i < 4; i++) s.g.box({.20f, -.1f, 1.0f + (f32)i * .24f}, {.42f, .02f, 1.05f + (f32)i * .24f}, s.dark());
        });
        S("dna", [](Sym& s) {
            for (int i = 0; i < 22; i++) {
                f32 z = -.90f + (f32)i * .085f, a = (f32)i * .36f;
                vec3 p{std::cos(a) * .42f, std::sin(a) * .32f, z}, q{-p.x, -p.y, z};
                s.ball(p.x, p.y, z, .11f, s.m(0x4a9af0, Pat::Plain, .6f));
                s.ball(q.x, q.y, z, .11f, s.m(0xf0607a, Pat::Plain, .6f));
                if (i % 3 == 0) s.bar(p, q, .035f, s.m(0xf4f4f4));
            }
        });
        S("mutate", [](Sym& s) {
            s.flask(s.m(0xf05ab0, Pat::Plain, .9f));
            s.star(s.glow(0xffff9a), .24f, -.62f, -.50f, 0, -.25f, 4, .35f);
        });
        S("cocoon", [](Sym& s) {
            M w = s.m(0xe8e0f0, Pat::Weave, .3f);
            s.ell(0, 0, .0f, .52f, .46f, .86f, w);
            s.bar({0, 0, .8f}, {0, 0, 1.0f}, .05f, w);
            s.ell(-.1f, -.38f, .1f, .16f, .10f, .24f, s.glow(0xc8a0ff));
        });
        S("magnet", [](Sym& s) {
            M r = s.m(0xe0342c, Pat::Plain, .5f), w = s.steel();
            s.vol([&](vec3 q) {
                f32 z = q.z + .05f, d = z < 0 ? std::hypot(q.x, z) : std::fabs(q.x);
                return d > .36f && d < .76f && z > -.80f && z < .80f && std::fabs(q.y) < .20f ? (z > .48f ? (int)w : (int)r) : -1;
            });
        });
        S("portal_in", [](Sym& s) {
            s.ring(.70f, .13f, s.m(0x4a5468, Pat::Metal, .6f));
            s.vol([&](vec3 q) {
                f32 d = std::hypot(q.x, q.z);
                return d < .60f && std::fabs(q.y) < .05f
                    ? (int)(std::fmod(d * 5 + std::atan2(q.z, q.x) / TAU + 2, 1.f) < .5f ? s.glow(0x8a6aff) : s.glow(0x6af0ff))
                    : -1;
            });
        });
        S("clean", [](Sym& s) {
            s.bar({.55f, 0, .92f}, {-.10f, 0, -.12f}, .06f, s.wood());
            s.vol([&](vec3 q) {
                f32 u = (q.x + .10f) * -.53f + (q.z + .12f) * -.85f, w = (q.x + .10f) * .85f - (q.z + .12f) * .53f;
                return u > 0 && u < .78f && std::fabs(w) < .16f + u * .42f && std::fabs(q.y) < .18f
                    ? (u < .16f ? (int)s.m(0xd8344a, Pat::Cloth) : (int)s.m(0xe8c060, Pat::Thatch))
                    : -1;
            });
        });
        // ---- 爆弾: 丸い胴と導火線は同じ。胴の色と、前に付いた印で見分ける
        auto Bo = [&](int k, u32 body, std::function<void(Sym&)> mark, f32 r = .80f) {
            S(("bomb_" + std::to_string(k)).c_str(), [=](Sym& s) {
                s.ell(-.06f, .14f, -.16f, r, .34f, r, s.m(body, Pat::Plain, .6f));
                s.ell(-.06f - r * .42f, -.16f, -.16f + r * .46f, .13f, .05f, .10f, s.m(0xf4f8ff, Pat::Plain, .9f));
                const f32 q = r * .62f;
                s.bar({q - .06f, .10f, q - .16f}, {q + .10f, .10f, q}, .15f, s.dark());
                s.bar({q + .10f, .10f, q}, {q + .26f, .10f, q + .28f}, .045f, s.m(0xd8b880));
                s.star(s.glow(0xffc43a), .23f, 0, .20f, q + .28f, q + .34f, 6);
                mark(s);
            });
        };
        // 印: 前面 (y -.44 から -.24) に置く薄い板。f(x, z) は胴の中心を 0 とする
        auto Mk = [](Sym& s, auto&& f) { s.plate(-.44f, -.22f, [&](f32 x, f32 z) { return f(x + .06f, z + .16f); }); };
        auto tri = [](f32 x, f32 z, f32 w, f32 h) { return z > 0 && z < h && std::fabs(x) < w * (1 - z / h); };
        Bo(1, 0x5a3aa8, [=](Sym& s) {
            s.star(s.glow(0xffe05a), .50f, -.44f, -.24f, -.06f, -.16f, 8, .30f);
            const u32 c[4] = {0xff6a8a, 0x6af0ff, 0x8affa0, 0xffa04a};
            for (int i = 0; i < 4; i++) {
                const f32 a = (f32)i * TAU / 4 + .4f;
                s.ell(-.06f + std::cos(a) * .52f, -.24f, -.16f + std::sin(a) * .52f, .09f, .08f, .09f, s.glow(c[i]));
            }
        });
        Bo(2, 0x343a46, [](Sym&) {}, .58f);
        Bo(
            3, 0x2a2e38,
            [=](Sym& s) {
                M r = s.m(0xe8402c, Pat::Plain, .5f), w = s.m(0xffffff);
                Mk(s, [&](f32 x, f32 z) {
                    if (std::hypot(x, z) > .80f) return -1;
                    if (std::fabs(z) < .26f)
                        return std::fabs(x) < .08f && z > -.08f && z < .20f ? (int)w
                                                                            : (std::fabs(x) < .08f && z < -.12f && z > -.21f ? (int)w : (int)r);
                    return -1;
                });
            },
            .88f);
        S("bomb_4", [](Sym& s) {
            M b = s.m(0x3a4250, Pat::Plain, .6f), f0 = s.m(0xd8b880);
            const vec3 c[4] = {{-.52f, .10f, .28f}, {.42f, .16f, .34f}, {-.10f, -.10f, -.38f}, {.62f, -.16f, -.48f}};
            for (const vec3& q : c) {
                s.ell(q.x, q.y, q.z, .36f, .34f, .36f, b);
                s.bar({q.x + .20f, q.y, q.z + .28f}, {q.x + .34f, q.y, q.z + .48f}, .04f, f0);
                s.ell(q.x + .36f, q.y, q.z + .52f, .10f, .10f, .10f, s.glow(0xffc43a));
                s.ell(q.x - .14f, q.y - .30f, q.z + .14f, .07f, .05f, .06f, s.m(0xf4f8ff));
            }
        });
        S("bomb_5", [](Sym& s) {
            M wd = s.m(0xa8683a, Pat::PlankV, .1f), st = s.steel();
            s.vol([&](vec3 q) {
                const f32 r = .56f + .10f * (1 - sq(q.x / .82f));
                if (std::fabs(q.x) > .82f || std::hypot(q.y * .9f, q.z + .18f) > r) return -1;
                return std::fabs(std::fabs(q.x) - .46f) < .07f ? (int)st : (int)wd;
            });
            s.bar({.2f, 0, .40f}, {.36f, 0, .78f}, .045f, s.m(0xd8b880));
            s.star(s.glow(0xffc43a), .26f, -.1f, .1f, .38f, .84f, 6);
            s.flame({0, -.62f, -.42f}, .36f);
        });
        Bo(6, 0xc83a34, [=](Sym& s) {
            M w = s.m(0xfaf6ec), k = s.dark(), g0 = s.gold();
            Mk(s, [&](f32 x, f32 z) {
                const f32 d = std::hypot(x, z);
                if (d > .54f) return -1;
                if (d > .43f) return (int)g0;
                return (std::fabs(x) < .05f && z > -.04f && z < .34f) || (std::fabs(z) < .05f && x > -.04f && x < .26f) ? (int)k : (int)w;
            });
        });
        S("bomb_7", [](Sym& s) {
            M a = s.m(0x5a6470, Pat::Metal, .6f), b = s.m(0x3c444e, Pat::Metal, .4f);
            s.g.cyl({0, 0, .40f}, .94f, .26f, b);
            s.g.cyl({0, 0, .66f}, .80f, .20f, a);
            s.g.cyl({0, 0, .86f}, .36f, .14f, s.dark());
            s.g.dome({0, 0, 1.0f}, .30f, .22f, s.glow(0xff4a3a));
            for (int i = 0; i < 8; i++) {
                const f32 t = (f32)i * TAU / 8;
                s.ball(std::cos(t) * .82f, std::sin(t) * .60f, -.52f, .10f, s.m(0xf0c040, Pat::Plain, .5f));
            }
        });
        S("bomb_8", [](Sym& s) {
            M b = s.m(0xd8a03a, Pat::Metal, .5f), st = s.steel();
            s.g.cyl({0, 0, 1.15f}, .46f, .62f, b);
            s.g.dome({0, 0, 1.77f}, .46f, .34f, s.m(0xc83a34, Pat::Plain, .5f));
            s.g.cyl({0, 0, 1.40f}, .50f, .12f, s.dark());
            s.vol([&](vec3 q) {
                const f32 z = q.z + 1.02f;
                if (z < 0 || z > 1.06f) return -1;
                const f32 r = .06f + z * .40f, tw = std::sin(std::atan2(q.y, q.x) + z * 13.f);
                return std::hypot(q.x, q.y) < r * (1 + .16f * tw) ? (tw > .1f ? (int)st : (int)s.dark()) : -1;
            });
        });
        Bo(9, 0x7a1f1a, [](Sym& s) { s.flame({-.06f, -.34f, -.66f}, .74f); });
        Bo(10, 0x7ac8f0, [](Sym& s) {
            M w = s.m(0xf6fcff, Pat::Ice, .9f);
            for (int i = 0; i < 6; i++) {
                const f32 a = (f32)i * TAU / 6;
                const vec3 o{-.06f, -.30f, -.16f}, d{std::sin(a), 0, std::cos(a)};
                s.bar(o, o + d * .56f, .065f, w);
                for (f32 q : {-1.f, 1.f}) {
                    const f32 b = a + q * .95f;
                    s.bar(o + d * .34f, o + d * .34f + vec3{std::sin(b), 0, std::cos(b)} * .20f, .05f, w);
                }
            }
        });
        Bo(11, 0x2f3a78, [](Sym& s) { s.bolt(s.glow(0xffe04a), -.08f, -.16f, .66f); });
        Bo(12, 0x2a7ad8, [=](Sym& s) {
            M w = s.m(0xe8fbff), d = s.m(0x8ae0ff, Pat::Plain, .8f);
            Mk(s, [&](f32 x, f32 z) {
                if (std::hypot(x, z) > .70f) return -1;
                for (int i = 0; i < 3; i++)
                    if (std::fabs(z + .34f - (f32)i * .32f - .10f * std::sin(x * 7.5f + (f32)i * 1.2f)) < .075f) return i == 2 ? (int)w : (int)d;
                return -1;
            });
        });
        Bo(13, 0x7ad0a8, [=](Sym& s) {
            M w = s.m(0xffffff, Pat::Plain, .4f);
            Mk(s, [&](f32 x, f32 z) {
                const f32 d = std::hypot(x, z), a = std::atan2(z, x);
                if (d > .62f || d < .06f) return -1;
                const f32 t = fract((a / TAU) + d * 1.75f);
                return t < .32f ? (int)w : -1;
            });
        });
        Bo(14, 0x4a9a3a, [](Sym& s) { s.skull(s.m(0xf0ffd8), -.10f, .52f); });
        Bo(15, 0xf0f4ff, [](Sym& s) {
            s.star(s.glow(0xffd84a), .60f, -.44f, -.24f, -.06f, -.16f, 12, .60f);
            s.ell(-.06f, -.38f, -.16f, .24f, .10f, .24f, s.glow(0xffffff));
        });
        Bo(16, 0x8a4ad0, [=](Sym& s) {
            M w = s.m(0xffffff), y = s.glow(0xffe05a);
            Mk(s, [&](f32 x, f32 z) {
                x += .34f;
                if (x < .20f && x > -.10f && std::fabs(z) < .14f + tmax(0.f, x) * .9f) return (int)w;
                const f32 d = std::hypot(x - .10f, z), a = std::fabs(std::atan2(z, x - .10f));
                return a < .80f && (std::fabs(d - .36f) < .055f || std::fabs(d - .56f) < .055f || std::fabs(d - .76f) < .055f) ? (int)y : -1;
            });
        });
        Bo(17, 0x7a5a3c, [=](Sym& s) {
            M a = s.m(0xa8a49c, Pat::Rock), w = s.m(0xffffff), b = s.m(0x8a857c, Pat::Rock);
            Mk(s, [&](f32 x, f32 z) {
                z += .42f;
                if (tri(x + .06f, z, .50f, .92f)) return z > .62f ? (int)w : (int)a;
                if (tri(x - .34f, z, .34f, .56f)) return z > .40f ? (int)w : (int)b;
                return -1;
            });
        });
        Bo(18, 0x9a7048, [=](Sym& s) {
            M a = s.m(0x120e0c, Pat::Plain, 0), b = s.m(0x4a3426, Pat::Noise, 0), c = s.m(0x6a4c34, Pat::Noise, 0);
            Mk(s, [&](f32 x, f32 z) {
                const f32 d = std::hypot(x, z * 1.5f);
                return d < .36f ? (int)a : (d < .48f ? (int)b : (d < .60f ? (int)c : -1));
            });
        });
        Bo(19, 0xe0bc6a, [=](Sym& s) {
            M g0 = s.m(0x3f8a3a, Pat::Plain, .2f), d = s.m(0xc89a48);
            Mk(s, [&](f32 x, f32 z) {
                if (z < -.36f + .08f * std::sin(x * 6) && z > -.60f && std::hypot(x, z) < .74f) return (int)d;
                if (std::fabs(x) < .12f && z < .46f && z > -.40f) return (int)g0;
                if (std::fabs(x + .30f) < .08f && z > -.06f && z < .24f) return (int)g0;
                if (x < 0 && x > -.34f && std::fabs(z + .06f) < .08f) return (int)g0;
                if (std::fabs(x - .30f) < .08f && z > .06f && z < .36f) return (int)g0;
                if (x > 0 && x < .34f && std::fabs(z - .06f) < .08f) return (int)g0;
                return -1;
            });
        });
        Bo(20, 0x3f7a3a, [=](Sym& s) {
            M g0 = s.m(0xa8e05a, Pat::Moss, .1f, 0x7ac040), t = s.m(0x8a5a34, Pat::Bark, 0);
            Mk(s, [&](f32 x, f32 z) {
                if (std::hypot(x, z - .16f) < .36f || std::hypot(x + .24f, z + .02f) < .24f || std::hypot(x - .24f, z + .02f) < .24f) return (int)g0;
                return std::fabs(x) < .09f && z < 0 && z > -.56f ? (int)t : -1;
            });
        });
        Bo(21, 0x33282a, [=](Sym& s) {
            M o = s.glow(0xff7a24), y = s.glow(0xffc84a);
            Mk(s, [&](f32 x, f32 z) {
                if (std::hypot(x, z) > .78f) return -1;
                const f32 e = std::fabs(x - .16f * std::sin(z * 5.5f)), f = std::fabs(z - .10f - .5f * x + .10f * std::sin(x * 9)),
                          g1 = std::fabs(z + .30f + .4f * x);
                const f32 m = tmin(e, tmin(f, g1));
                return m < .035f ? (int)y : (m < .08f ? (int)o : -1);
            });
        });
        Bo(22, 0x14509a, [=](Sym& s) {
            M w = s.m(0xf2fbff), b = s.m(0x4ab4f0, Pat::Plain, .9f), sd = s.m(0xe8cc88, Pat::Sand);
            Mk(s, [&](f32 x, f32 z) {
                if (std::hypot(x, z) > .66f) return -1;
                const f32 h = .06f + .10f * std::sin(x * 6.f);
                return z > h ? -1 : (z > h - .11f ? (int)w : (z < -.46f ? (int)sd : (int)b));
            });
        });
        Bo(23, 0x8a9a5a, [=](Sym& s) {
            M w = s.m(0xffffff), y = s.glow(0xffe07a);
            Mk(s, [&](f32 x, f32 z) {
                if (std::fabs(z + .16f) < .08f && std::fabs(x) < .64f) return (int)y;
                for (f32 q : {-.34f, .34f}) {
                    const f32 X = x - q, Z = z + .04f;
                    if (Z > .10f && Z < .46f && std::fabs(X) < .06f) return (int)w;
                    if (Z > -.02f && Z < .18f && std::fabs(X) < (Z + .02f) * .85f) return (int)w;
                }
                return -1;
            });
        });
        Bo(24, 0xb88a5a, [=](Sym& s) {
            M a = s.m(0xe8ddc8, Pat::Brick), w = s.m(0x4ab4f0, Pat::Plain, .9f);
            Mk(s, [&](f32 x, f32 z) {
                if (std::fabs(x) > .64f) return -1;
                const f32 top = .22f - x * x * .5f;
                if (z < -.42f && z > -.56f) return (int)w;
                if (z > top || z < -.42f) return -1;
                for (f32 q : {-.30f, .30f})
                    if (std::hypot(x - q, z + .42f) < .23f) return -1;
                return (int)a;
            });
        });
        Bo(25, 0x241a3a, [=](Sym& s) {
            M p = s.glow(0xb86aff), w = s.glow(0xf0e0ff);
            Mk(s, [&](f32 x, f32 z) {
                const f32 d = std::hypot(x, z);
                if (d < .13f) return (int)w;
                for (int i = 0; i < 4; i++) {
                    const f32 a = (f32)i * TAU / 4 + TAU / 8, c = std::cos(a), n = std::sin(a), u = x * c + z * n, v = -x * n + z * c;
                    if (u > .36f && u < .66f && std::fabs(v) < .055f) return (int)p;
                    if (u > .22f && u < .42f && std::fabs(v) < (u - .22f) * .8f) return (int)p;
                }
                return -1;
            });
        });
        Bo(26, 0x2a8a9a, [=](Sym& s) {
            M w = s.m(0xeafcff), y = s.glow(0x9af0ff);
            Mk(s, [&](f32 x, f32 z) {
                const f32 d = std::hypot(x, z);
                if (d > .56f && d < .64f) return (int)y;
                return d < .52f && std::fabs(z) < .30f && std::fabs(std::fabs(x) - .17f) < .09f ? (int)w : -1;
            });
        });
        Bo(27, 0x4a5a8a, [=](Sym& s) {
            M a = s.glow(0xffa04a), b = s.glow(0x6ad8ff);
            Mk(s, [&](f32 x, f32 z) {
                auto ar = [](f32 u, f32 v) {
                    return (u > -.50f && u < .22f && std::fabs(v) < .075f) || (u > .12f && u < .50f && std::fabs(v) < (.50f - u) * .62f);
                };
                return ar(x, z - .22f) ? (int)a : (ar(-x, z + .22f) ? (int)b : -1);
            });
        });
        Bo(28, 0xe07ab0, [=](Sym& s) {
            M w = s.m(0xffffff), k = s.m(0x7a2a5a);
            Mk(s, [&](f32 x, f32 z) {
                if (std::hypot(x, z - .10f) < .09f || (std::fabs(x) < .09f && z < .02f && z > -.20f)) return (int)k;
                for (f32 q : {-1.f, 1.f}) {
                    const f32 u = x * q;
                    if (u > .36f && u < .64f && std::fabs(z) < .06f) return (int)w;
                    if (u > .18f && u < .42f && std::fabs(z) < (u - .18f) * .9f) return (int)w;
                }
                return -1;
            });
        });
        Bo(29, 0xe8b82a, [=](Sym& s) {
            M k = s.dark(), r = s.m(0xe03a2a, Pat::Plain, .4f);
            Mk(s, [&](f32 x, f32 z) {
                const f32 d = std::hypot(x, z);
                if (d > .54f && d < .66f) return (int)r;
                if (d < .60f && std::fabs(x + z) < .075f) return (int)r;
                if (z > -.24f && z < .10f && std::fabs(x) < .22f) return (int)k;
                if (z >= .10f && z < .36f && std::fabs(std::fabs(x) - .12f) < .045f) return (int)k;
                return std::fabs(x) < .05f && z < -.2f && z > -.46f ? (int)k : -1;
            });
        });
        S("bomb_30", [](Sym& s) {
            M r = s.m(0x5a4a78, Pat::Rock), l = s.glow(0xffa04a), y = s.glow(0xffe88a);
            for (int i = 0; i < 5; i++) {
                const f32 o = ((f32)i - 2) * .20f;
                s.bar({-.10f + o * .7f, .18f, -.12f - o * .7f}, {.84f + o * .35f - std::fabs(o) * .6f, .18f, .86f - o * .35f - std::fabs(o) * .6f},
                    .19f, i & 1 ? y : l, .03f);
            }
            s.ball(-.32f, 0, -.34f, .58f, r);
            s.star(y, .44f, -.70f, -.50f, -.32f, -.34f);
        });
        Bo(31, 0xf06a9a, [=](Sym& s) {
            M w = s.m(0xffffff), y = s.m(0xffd84a, Pat::Plain, .4f), b = s.m(0x4ab4f0, Pat::Plain, .4f);
            Mk(s, [&](f32 x, f32 z) {
                const f32 d = std::hypot(x, z - .20f), a = std::atan2(z - .20f, x);
                if (d > .15f && d < .31f && (a > -.5f || a < -2.9f)) return (int)w;
                if (std::fabs(x) < .08f && z < .06f && z > -.16f) return (int)w;
                if (std::hypot(x, z + .34f) < .10f) return (int)w;
                const f32 R0 = std::hypot(x, z);
                return R0 > .60f && R0 < .74f ? ((int)(std::atan2(z, x) * 5 / PI + 20) % 2 ? (int)y : (int)b) : -1;
            });
        });
        // ---- 生き物の力
        S("cp_1", [](Sym& s) {
            M w = s.m(0xf6fbff, Pat::Fur, .2f, 0xc8dcf4);
            for (f32 q : {-1.f, 1.f})
                for (int i = 0; i < 5; i++) {
                    const f32 a = .15f + (f32)i * .30f;
                    s.bar({q * .10f, .02f * (f32)i, -.25f + (f32)i * .05f}, {q * (.98f - (f32)i * .10f), .02f * (f32)i, .74f - a * 1.0f},
                        .15f - (f32)i * .012f, w, .05f);
                }
            s.ball(0, 0, -.18f, .20f, s.m(0x8ab8f0, Pat::Plain, .6f));
        });
        S("cp_2", [](Sym& s) {
            M b = s.m(0x9ae4ff, Pat::Plain, .9f), f0 = s.m(0xff9a4a, Pat::Scale, .4f), w = s.m(0xffffff);
            s.ell(-.12f, 0, -.28f, .56f, .26f, .36f, f0);
            s.vol([&](vec3 q) {
                const f32 u = q.x - .34f;
                return u > 0 && u < .46f && std::fabs(q.z + .28f) < .06f + u * .8f && std::fabs(q.y) < .08f ? (int)f0 : -1;
            });
            s.ell(-.42f, -.24f, -.18f, .09f, .05f, .09f, w);
            s.ell(-.44f, -.28f, -.18f, .045f, .04f, .045f, s.dark());
            s.ball(-.30f, 0, .40f, .20f, b);
            s.ball(.14f, 0, .70f, .26f, b);
            s.ball(.50f, 0, .34f, .14f, b);
            s.ball(-.62f, 0, .78f, .12f, b);
        });
        S("cp_3", [](Sym& s) { s.flame({.05f, 0, -.95f}, 1.18f); });
        S("cp_4", [](Sym& s) {
            M w = s.m(0xdff6ff, Pat::Ice, .9f, 0x9ad8f8);
            for (int i = 0; i < 7; i++) {
                const f32 a = ((f32)i - 3) * .24f, L = 1.55f - std::fabs((f32)i - 3) * .16f;
                s.bar({-.86f, 0, 0}, {-.86f + std::cos(a) * L, .02f * (f32)(i % 3), std::sin(a) * L}, .05f, w, .17f);
            }
            s.ball(-.84f, 0, 0, .22f, s.m(0xffffff));
        });
        S("cp_5", [](Sym& s) {
            s.ring(.86f, .08f, s.glow(0x8ad0ff));
            s.bolt(s.glow(0xffe04a), -.02f, 0, .86f);
        });
        S("cp_6", [](Sym& s) {
            M g0 = s.m(0x5ac83a, Pat::Plain, .8f), d = s.m(0x9af06a, Pat::Plain, .9f);
            s.vol([&](vec3 q) {
                const f32 z = q.z + .22f, r = z < 0 ? std::sqrt(tmax(0.f, .60f * .60f - z * z)) : .60f * std::pow(tmax(0.f, 1 - z / 1.12f), .72f);
                return std::hypot(q.x, q.y * 1.2f) < r ? (int)g0 : -1;
            });
            s.skull(s.m(0xf4ffe0), -.28f, .46f);
            s.ball(.70f, 0, .44f, .16f, d);
            s.ball(-.66f, 0, .56f, .11f, d);
        });
        S("cp_7", [](Sym& s) {
            M e = s.m(0x9a6a3c, Pat::Noise), k = s.m(0x1c1410, Pat::Plain, 0), g0 = s.m(0x7fb24a, Pat::Moss), c = s.m(0xe8c8a8), pk = s.m(0xe89aa0);
            s.g.box({-1.0f, -.6f, .28f}, {1.0f, .6f, .60f}, e);
            s.g.box({-1.0f, -.6f, .60f}, {1.0f, .6f, .74f}, g0);
            s.g.dome({0, 0, .60f}, .72f, .56f, e);
            s.ell(0, -.40f, -.20f, .34f, .20f, .26f, k);
            s.ell(0, -.48f, -.16f, .22f, .16f, .20f, s.m(0x5a4a44, Pat::Fur));
            s.ell(0, -.64f, -.18f, .08f, .06f, .06f, pk);
            for (f32 q : {-1.f, 1.f}) s.ell(q * .30f, -.62f, -.36f, .13f, .09f, .09f, c);
        });
        S("cp_8", [](Sym& s) {
            M a = s.m(0x6ad88a, Pat::Plain, .8f), b = s.m(0x8af0a8, Pat::Plain, .8f);
            for (f32 q : {-1.f, 1.f}) {
                s.ell(q * .48f, 0, -.34f, .46f, .40f, .46f, q < 0 ? a : b);
                for (f32 e : {-.14f, .14f}) s.ell(q * .48f + e, -.38f, -.26f, .06f, .05f, .09f, s.dark());
            }
            s.arrowUp(0, .52f, .36f, s.glow(0xffe07a));
        });
        S("cp_9", [](Sym& s) {
            M w = s.m(0xfaf4e8, Pat::Plain, .3f), r = s.m(0xe0503c, Pat::Plain, .4f), k = s.m(0x1c1820, Pat::Plain, 0);
            s.vol([&](vec3 q) {
                const f32 w0 = q.z > 0 ? .70f : .70f * std::sqrt(tmax(0.f, 1 - sq(q.z / .92f)));
                if (std::fabs(q.x) > w0 || q.z > .74f || std::fabs(q.y + .1f - q.x * q.x * .3f) > .12f) return -1;
                for (f32 e : {-.30f, .30f})
                    if (std::hypot(q.x - e, (q.z - .18f) * 1.6f) < .17f) return (int)k;
                if (q.z < -.26f && std::fabs(q.z + .34f + .10f * std::cos(q.x * 4)) < .05f && std::fabs(q.x) < .34f) return (int)k;
                return std::fabs(q.x) > .42f && q.z < .0f && q.z > -.24f ? (int)r : (int)w;
            });
        });
        S("cp_10", [](Sym& s) {
            M a = s.m(0x9ab0d0, Pat::Plain, .4f), l = s.m(0x5aa84a, Pat::Moss, .1f, 0x88cc5a);
            s.vol([&](vec3 q) {
                const bool h = std::hypot(q.x, q.y, q.z - .42f) < .34f, b = q.z < .12f && q.z > -.90f && std::hypot(q.x / .52f, q.y / .34f) < 1;
                if (!h && !b) return -1;
                return (int)std::floor((q.z + q.x * .4f + 4) * 7.f) % 2 ? (int)a : -1;
            });
            for (int i = 0; i < 7; i++) {
                const f32 x = -.90f + (f32)i * .30f;
                s.ell(x, -.40f, -.72f + .12f * std::sin((f32)i * 2.3f), .24f, .16f, .30f, l);
            }
        });
        S("cp_11", [](Sym& s) {
            M a = s.m(0xe8a05a, Pat::Plain, .3f);
            s.ball(-.18f, 0, .30f, .34f, a);
            s.ell(-.18f, 0, -.42f, .50f, .32f, .50f, a);
            s.arrowUp(.66f, .10f, .62f, s.glow(0x8af07a));
        });
        S("cp_12", [](Sym& s) {
            s.heart(s.m(0xf0506a, Pat::Plain, .6f), 1.0f, 0);
            M w = s.glow(0xffffff);
            s.plate(-.42f, -.24f, [&](f32 x, f32 z) {
                return (std::fabs(x) < .11f && std::fabs(z) < .36f) || (std::fabs(z) < .11f && std::fabs(x) < .36f) ? (int)w : -1;
            });
        });
        S("cp_13", [](Sym& s) {
            M o = s.glow(0xffa03a), y = s.glow(0xffe07a), e = s.m(0xf4e8d0, Pat::Plain, .4f);
            s.ell(0, 0, -.42f, .46f, .40f, .52f, e);
            for (f32 q : {-1.f, 1.f})
                for (int i = 0; i < 4; i++)
                    s.bar({q * .22f, .1f, -.30f + (f32)i * .10f}, {q * (.98f - (f32)i * .14f), .1f, .20f + (f32)i * .24f}, .13f, i & 1 ? y : o, .04f);
            s.star(y, .26f, -.1f, .1f, 0, .46f, 4, .35f);
        });
        S("cp_14", [](Sym& s) {
            M a = s.m(0x5a8a4a, Pat::Scale, .4f, 0x3a6a34), r = s.m(0xd8c890);
            s.g.dome({0, 0, .52f}, .94f, 1.05f, a);
            s.g.cyl({0, 0, .36f}, .98f, .18f, r);
            for (int i = 0; i < 5; i++) {
                const f32 t = (f32)i * TAU / 5 + .3f;
                s.ell(std::cos(t) * .46f, std::sin(t) * .34f - .10f, .14f, .18f, .15f, .10f, s.m(0x8ab86a, Pat::Plain, .4f));
            }
        });
        S("cp_15", [](Sym& s) {
            M h = s.m(0xf0b03a, Pat::Metal, .7f), w = s.glow(0xffffff);
            s.vol([&](vec3 q) {
                const f32 u = q.x + .92f;
                return u > 0 && u < .98f && std::hypot(q.y, q.z) < .13f + u * u * .52f && std::hypot(q.y, q.z) > (u > .5f ? u * u * .52f - .02f : 0)
                    ? (int)h
                    : -1;
            });
            s.plate(-.1f, .1f, [&](f32 x, f32 z) {
                const f32 d = std::hypot(x + .20f, z), a = std::fabs(std::atan2(z, x + .20f));
                return a < .62f && (std::fabs(d - .62f) < .05f || std::fabs(d - .86f) < .05f || std::fabs(d - 1.10f) < .05f) ? (int)w : -1;
            });
        });
        S("cp_16", [](Sym& s) {
            M a = s.m(0x8a6a4a, Pat::Fur, 0), p = s.m(0x5a4030);
            const vec3 c[3] = {{0, -.2f, .10f}, {-.56f, .1f, -.40f}, {.56f, .1f, -.40f}};
            for (const vec3& q : c) {
                s.ell(q.x, q.y, q.z - .10f, .26f, .18f, .22f, p);
                for (int i = 0; i < 4; i++) {
                    const f32 t = PI * (.12f + .25f * (f32)i);
                    s.ell(q.x + std::cos(t) * .32f, q.y, q.z + .06f + std::sin(t) * .26f, .10f, .10f, .12f, a);
                }
            }
        });
        S("cp_17", [](Sym& s) {
            s.heart(s.m(0xf06a9a, Pat::Plain, .6f), .62f, .20f, -.28f, .1f, -.34f);
            s.heart(s.m(0xffa04a, Pat::Plain, .6f), .62f, -.24f, -.40f, -.1f, .36f);
        });
        S("cp_18", [](Sym& s) {
            M p = s.glow(0xb87aff), w = s.m(0xe8d8ff, Pat::Plain, .5f);
            s.vol([&](vec3 q) {
                return std::hypot(q.x + .46f, q.y, q.z - .10f) < .26f
                        || (std::hypot((q.x + .46f) / .30f, q.y / .24f) < 1 && q.z < -.14f && q.z > -.78f)
                    ? ((int)std::floor((q.z + 4) * 9.f) % 2 ? (int)p : -1)
                    : -1;
            });
            s.ball(.48f, 0, .10f, .26f, w);
            s.ell(.48f, 0, -.44f, .30f, .24f, .36f, w);
            s.star(s.glow(0xffffff), .24f, -.4f, -.24f, .80f, .56f, 4, .3f);
            s.star(s.glow(0xffffff), .18f, -.4f, -.24f, -.02f, .62f, 4, .3f);
        });
        S("cp_19", [](Sym& s) {
            M e = s.m(0x9a7048, Pat::Noise), k = s.m(0x241812, Pat::Plain, 0), f0 = s.m(0x8a8f98, Pat::Rock);
            s.g.fill({-1.05f, -.66f, .25f}, {1.05f, .66f, .72f}, [&](vec3 q) {
                const f32 c = std::fabs(q.x - .22f * std::sin(q.y * 7) - .06f);
                return c < .07f && q.z > .42f ? (int)k : (int)e;
            });
            s.g.rbox({-.42f, -.34f, .98f}, {.42f, .34f, 1.62f}, .16f, f0);
            s.bar({0, 0, .50f}, {0, 0, 1.0f}, .20f, f0);
            s.plate(-.55f, -.42f, [&](f32 x, f32 z) {
                const f32 d = std::hypot(x * .7f, (z + .42f) * 1.6f);
                return z > -.40f && std::fabs(x) > .52f && (std::fabs(d - .52f) < .04f || std::fabs(d - .70f) < .04f) ? (int)s.glow(0xffe07a) : -1;
            });
        });
        S("cp_20", [](Sym& s) {
            const u32 c[3] = {0xff7aa8, 0xffc84a, 0x9a8aff};
            const vec3 o[3] = {{0, -.1f, .36f}, {-.56f, 0, -.10f}, {.56f, 0, -.16f}};
            for (int k = 0; k < 3; k++) {
                M p = s.m(c[k], Pat::Plain, .3f);
                s.bar({o[k].x * .5f, .1f, -.95f}, {o[k].x, .1f, o[k].z}, .05f, s.m(0x4a9a3a));
                for (int i = 0; i < 6; i++) {
                    const f32 a = (f32)i * TAU / 6;
                    s.ell(o[k].x + std::cos(a) * .24f, o[k].y - .1f, o[k].z + std::sin(a) * .24f, .17f, .08f, .17f, p);
                }
                s.ell(o[k].x, o[k].y - .16f, o[k].z, .13f, .09f, .13f, s.m(0xfff0a0));
            }
        });
        S("cp_21", [](Sym& s) {
            s.ball(0, 0, 0, .44f, s.glow(0xfff4b0));
            for (int i = 0; i < 12; i++) {
                const f32 a = (f32)i * TAU / 12, L = i & 1 ? .82f : 1.04f;
                s.bar({std::cos(a) * .56f, 0, std::sin(a) * .56f}, {std::cos(a) * L, 0, std::sin(a) * L}, .07f, s.glow(0xffd84a), .03f);
            }
        });
        S("cp_22", [](Sym& s) {
            M r = s.m(0xe03a3a, Pat::Plain, .6f), w = s.m(0xf0f4f8, Pat::Metal, .6f), y = s.glow(0x8ad8ff);
            s.vol([&](vec3 q) {
                const f32 d = std::hypot(q.x, q.z + .10f);
                if (std::fabs(q.y) > .20f) return -1;
                if (q.z > -.10f) return std::fabs(std::fabs(q.x) - .52f) < .20f && q.z < .52f ? (q.z > .24f ? (int)w : (int)r) : -1;
                return std::fabs(d - .52f) < .20f ? (int)r : -1;
            });
            for (f32 q : {-1.f, 1.f}) s.bar({q * .52f, 0, .66f}, {q * .70f, 0, .98f}, .05f, y);
            s.bar({0, 0, .56f}, {0, 0, .94f}, .05f, y);
        });
        S("cp_23", [](Sym& s) {
            M w = s.m(0xffffff, Pat::Plain, .4f), k = s.m(0x4a7ae0);
            s.vol([&](vec3 q) {
                if (std::fabs(q.y) > .16f) return -1;
                const bool b = std::fabs(q.x) < .92f && q.z > -.34f && q.z < .74f
                    && std::hypot(tmax(0.f, std::fabs(q.x) - .66f), tmax(0.f, std::fabs(q.z - .20f) - .28f)) < .26f,
                           t = q.z <= -.30f && q.z > -.86f && q.x > -.52f && q.x < -.52f + (q.z + .86f) * .8f;
                if (!b && !t) return -1;
                return q.y < -.06f && b && std::fabs(q.z - .20f) < .10f && (std::fabs(q.x) < .10f || std::fabs(std::fabs(q.x) - .40f) < .10f)
                    ? (int)k
                    : (int)w;
            });
        });
        S("cp_24", [](Sym& s) {
            M b = s.m(0xf0a0b0, Pat::Plain, .3f, 0xd87a90), y = s.glow(0xffe07a);
            s.vol([&](vec3 q) {
                const f32 e = std::hypot(q.x / .86f, q.y / .52f, (q.z - .06f) / .64f);
                if (e > 1 - .07f * std::fabs(std::sin(q.x * 9 + std::sin(q.z * 8) * 1.4f)) || std::fabs(q.x) < .03f) return -1;
                return (int)b;
            });
            s.bar({.12f, .1f, -.50f}, {.20f, .1f, -.90f}, .13f, b);
            s.star(y, .24f, -.6f, -.46f, .66f, .72f, 4, .32f);
            s.star(y, .16f, -.6f, -.46f, -.78f, .62f, 4, .32f);
        });
        // ---- 状態
        auto Face = [&](const char* n, u32 col, int eye, int mouth,
                        std::function<void(Sym&)> more) {  // eye 0 点 1 閉じる 2 するどい 3 丸く見開く / mouth 0 笑顔 1 小さい丸 2 一文字 3 波
            S(n, [=](Sym& s) {
                s.coin(0, -.06f, .86f, s.m(col, Pat::Plain, .4f));
                M k = s.m(0x2a2226, Pat::Plain, 0), w = s.m(0xffffff);
                s.onCoin(.86f, [&](f32 x, f32 z) {
                    const f32 X = std::fabs(x) - .30f, Z = z - .14f;
                    if (eye == 0 && std::hypot(X, Z * .7f) < .10f) return (int)k;
                    if (eye == 1 && std::fabs(X) < .16f && std::fabs(Z + X * X * 3.f - .02f) < .04f) return (int)k;
                    if (eye == 2 && (std::hypot(X, Z) < .09f || (std::fabs(X) < .17f && std::fabs(Z - .18f - X * .5f) < .045f))) return (int)k;
                    if (eye == 3) {
                        const f32 d = std::hypot(X, Z);
                        if (d < .07f) return (int)k;
                        if (d < .18f) return (int)w;
                    }
                    if (mouth == 0 && z < -.12f && std::hypot(x, z + .12f) < .32f && std::hypot(x, z + .12f) > .20f) return (int)k;
                    if (mouth == 1 && std::hypot(x, z + .30f) < .10f) return (int)k;
                    if (mouth == 2 && std::fabs(x) < .24f && std::fabs(z + .30f) < .045f) return (int)k;
                    if (mouth == 3 && std::fabs(x) < .30f && std::fabs(z + .32f - .05f * std::sin(x * 22)) < .04f) return (int)k;
                    return -1;
                });
                more(s);
            });
        };
        Face("status_0", 0xffd04a, 0, 0, [](Sym& s) {
            s.star(s.glow(0xffffff), .22f, -.3f, -.1f, .82f, .72f, 4, .3f);
            s.star(s.glow(0xffffff), .15f, -.3f, -.1f, -.86f, .62f, 4, .3f);
        });
        Face("status_1", 0x9ab4f0, 1, 1, [](Sym& s) {
            M b = s.m(0xffffff, Pat::Plain, .5f);
            for (int k = 0; k < 2; k++) {
                const f32 S2 = .40f - (f32)k * .12f, cx = .56f + (f32)k * .34f, cz = .58f + (f32)k * .34f;
                s.plate(-.3f, -.1f, [&](f32 x, f32 z) {
                    const f32 u = (x - cx) / S2, q = (z - cz) / S2;
                    return std::fabs(u) > .5f || std::fabs(q) > .5f ? -1 : (std::fabs(q) > .30f || std::fabs(u - q) < .19f ? (int)b : -1);
                });
            }
        });
        Face("status_2", 0xf08a4a, 2, 0, [](Sym& s) {
            M r = s.m(0xe03a2a, Pat::Cloth);
            s.vol([&](vec3 q) { return std::fabs(q.z - .50f) < .11f && std::hypot(q.x / .80f, (q.y - .02f) / .40f) < .94f ? (int)r : -1; });
            s.bar({.70f, 0, .50f}, {1.02f, 0, .74f}, .08f, r);
            s.bar({.70f, 0, .48f}, {1.04f, 0, .36f}, .08f, r);
        });
        Face("status_3", 0xa8c0e8, 3, 3, [](Sym& s) { s.ell(.66f, -.24f, .40f, .10f, .08f, .16f, s.m(0x6ad0ff, Pat::Plain, .9f)); });
        S("status_4", [](Sym& s) {
            M a = s.m(0xc8e4ff, Pat::Plain, .8f);
            s.vol([&](vec3 q) {
                const f32 d = std::hypot(q.x, q.y * 1.8f, q.z + .06f);
                if (d > .84f) return -1;
                if (d < .74f) return -1;
                return ((int)std::floor((std::atan2(q.z + .06f, q.x) + PI) / TAU * 16.f)) % 2 ? (int)a : -1;
            });
            s.plate(-.2f, 0, [&](f32 x, f32 z) {
                return std::hypot(std::fabs(x) - .28f, (z - .10f) * .7f) < .09f
                    ? (int)a
                    : (std::hypot(x, z + .16f) < .30f && std::hypot(x, z + .16f) > .22f && z < -.18f ? (int)a : -1);
            });
        });
        S("status_5", [](Sym& s) {
            M a = s.m(0xe8785a, Pat::Plain, .3f), b = s.m(0x8ab4e0, Pat::Plain, .3f);
            s.ball(-.22f, 0, .56f, .32f, a);
            s.ell(-.22f, 0, -.22f, .52f, .34f, .62f, a);
            s.bar({-.44f, 0, -.60f}, {-.46f, 0, -1.02f}, .16f, a);
            s.bar({0, 0, -.60f}, {.02f, 0, -1.02f}, .16f, a);
            s.ball(.72f, -.1f, -.56f, .14f, b);
            s.ell(.72f, -.1f, -.86f, .18f, .14f, .20f, b);
        });
        S("status_6", [](Sym& s) {
            M b = s.m(0x8ab4e0, Pat::Plain, .3f), y = s.glow(0xffe07a);
            s.ball(0, 0, -.40f, .20f, b);
            s.ell(0, 0, -.78f, .24f, .18f, .28f, b);
            s.plate(-.1f, .1f, [&](f32 x, f32 z) {
                for (int i = 0; i < 4; i++) {
                    const f32 a = (f32)i * TAU / 4 + TAU / 8, c = std::cos(a), n = std::sin(a), Z = z + .50f, u = x * c + Z * n, v = -x * n + Z * c;
                    if (u > .60f && u < .98f && std::fabs(v) < .07f) return (int)y;
                    if (u > .44f && u < .70f && std::fabs(v) < (u - .44f) * .75f) return (int)y;
                }
                return -1;
            });
        });
        S("status_7", [](Sym& s) {
            s.shieldS(s.m(0xffd84a, Pat::Metal, .8f), s.m(0xffffff, Pat::Metal, .8f), .92f, 0);
            s.star(s.glow(0xffffff), .40f, -.52f, -.36f, 0, .02f);
        });
        // ---- 画面の部品
        S("book", [](Sym& s) {
            M c = s.m(0x8a3a34, Pat::Leather, .3f), p = s.m(0xf8f0dc), g0 = s.gold();
            s.g.box({-.66f, -.34f, .26f}, {.66f, .30f, 2.0f}, p);
            s.g.box({-.74f, -.44f, .20f}, {.74f, -.32f, 2.06f}, c);
            s.g.box({-.74f, .28f, .20f}, {.74f, .38f, 2.06f}, c);
            s.g.box({-.78f, -.44f, .20f}, {-.60f, .38f, 2.06f}, c);
            s.star(g0, .30f, -.50f, -.42f, .08f, .10f);
            s.g.box({-.50f, -.47f, .40f}, {.64f, -.43f, .48f}, g0);
            s.g.box({-.50f, -.47f, 1.80f}, {.64f, -.43f, 1.88f}, g0);
        });
        S("anger", [](Sym& s) {
            s.coin(0, -.06f, .86f, s.m(0xe8503c, Pat::Plain, .4f));
            M k = s.m(0x2a1416, Pat::Plain, 0);
            s.onCoin(.86f, [&](f32 x, f32 z) {
                const f32 X = std::fabs(x) - .30f, Z = z - .10f;
                if (std::hypot(X, Z) < .10f || (std::fabs(X) < .20f && std::fabs(Z - .20f - X * .6f) < .055f)) return (int)k;
                const f32 d = std::hypot(x, z + .52f);
                return z > -.50f && d < .30f && d > .19f ? (int)k : -1;
            });
            s.cloud(s.m(0xf4f4f4), .84f, .30f);
        });
        S("magic", [](Sym& s) {
            s.bar({-.70f, 0, -.86f}, {.20f, 0, .24f}, .085f, s.m(0x5a3a7a, Pat::Bark));
            s.star(s.glow(0xffe05a), .52f, -.12f, .12f, .38f, .44f);
            s.star(s.glow(0xd8a0ff), .22f, -.1f, .1f, -.56f, .52f, 4, .3f);
            s.star(s.glow(0x8af0ff), .18f, -.1f, .1f, .66f, -.40f, 4, .3f);
        });
        S("build_hand", [](Sym& s) {
            M sk = s.m(0xf6d8b0, Pat::Plain, .2f), h = s.steel();
            s.g.rbox({-.52f, -.24f, .20f}, {.24f, .24f, .86f}, .14f, sk);
            for (int i = 0; i < 4; i++) s.bar({-.40f + (f32)i * .19f, -.16f, -.36f}, {-.40f + (f32)i * .19f, -.24f, -.06f}, .095f, sk);
            s.bar({.20f, -.1f, -.60f}, {.44f, -.18f, -.24f}, .10f, sk);
            s.bar({-.20f, 0, -.20f}, {.44f, 0, .66f}, .08f, s.wood());
            s.g.rbox({.06f, -.20f, 1.62f}, {.90f, .20f, 2.06f}, .06f, h);
            s.star(s.glow(0xffe88a), .20f, -.3f, -.14f, -.70f, .62f, 4, .3f);
        });
        S("undo", [](Sym& s) {
            M b = s.m(0x5ab4f0, Pat::Plain, .5f);
            s.plate(-.14f, .14f, [&](f32 x, f32 z) {
                const f32 d = std::hypot(x - .06f, z + .06f), a = std::atan2(z + .06f, x - .06f);
                if (std::fabs(d - .62f) < .13f && (a > -1.1f && a < 2.6f)) return (int)b;
                const f32 u = x + .60f, v = z - .22f;
                return v > -.34f && v < .34f && std::fabs(u) < (.34f - std::fabs(v)) * 0 + (v + .34f) * .62f ? (v < .34f && v > -.34f ? (int)b : -1)
                                                                                                             : -1;
            });
        });
        S("search", [](Sym& s) {
            s.ring(.52f, .11f, s.steel(), 0, -.18f, .20f);
            s.vol([&](vec3 q) {
                return std::hypot(q.x + .18f, q.z - .20f) < .48f && std::fabs(q.y) < .04f ? (int)s.m(0xbfeaff, Pat::Plain, .9f) : -1;
            });
            s.bar({.22f, 0, -.22f}, {.86f, 0, -.88f}, .14f, s.wood());
        });
        S("pencil", [](Sym& s) {
            M y = s.m(0xffc43a, Pat::Plain, .4f), w = s.m(0xf4dcb4), k = s.dark();
            s.bar({-.44f, 0, -.44f}, {.52f, 0, .52f}, .19f, y);
            s.bar({.52f, 0, .52f}, {.62f, 0, .62f}, .20f, s.steel());
            s.bar({.62f, 0, .62f}, {.78f, 0, .78f}, .19f, s.m(0xf07a8a));
            s.bar({-.44f, 0, -.44f}, {-.72f, 0, -.72f}, .19f, w, .07f);
            s.bar({-.72f, 0, -.72f}, {-.86f, 0, -.86f}, .07f, k, .015f);
        });
        S("bell", [](Sym& s) {
            M g0 = s.gold(), k = s.m(0xa8641e, Pat::Metal, .5f);
            s.vol([&](vec3 q) {  // つり鐘の形: 細い肩から、すそへ広がる
                const f32 z = (q.z + .50f) / 1.16f;
                if (z < 0 || z > 1) return -1;
                const f32 r = z < .10f ? .80f - z * .6f : .40f + .34f * std::pow(1 - z, 2.2f) + .05f * (1 - z),
                          top = z > .80f ? std::sqrt(tmax(0.f, 1 - sq((z - .80f) / .20f))) : 1.f;
                return std::hypot(q.x, q.y * 1.9f) < r * top ? (int)(z < .10f || (z > .20f && z < .26f) ? k : g0) : -1;
            });
            s.ring(.12f, .055f, k, 0, 0, .78f);
            s.ell(0, -.06f, -.62f, .20f, .12f, .20f, k);
        });
        S("sound", [](Sym& s) {
            M d = s.m(0x6a7a90, Pat::Metal, .5f), w = s.glow(0x9ae8ff);
            s.g.box({-.86f, -.24f, .84f}, {-.50f, .24f, 1.40f}, d);
            s.vol([&](vec3 q) {
                const f32 u = q.x + .52f;
                return u > 0 && u < .50f && std::fabs(q.z) < .28f + u * .72f && std::fabs(q.y) < .24f + u * .2f ? (int)d : -1;
            });
            s.plate(-.1f, .1f, [&](f32 x, f32 z) {
                const f32 q = std::hypot(x + .10f, z), a = std::fabs(std::atan2(z, x + .10f));
                return a < .85f && (std::fabs(q - .46f) < .055f || std::fabs(q - .74f) < .055f || std::fabs(q - 1.02f) < .055f) ? (int)w : -1;
            });
        });
        S("family", [](Sym& s) {
            M l = s.m(0x8a6a48, Pat::Bark), k = s.m(0x3a2a22, Pat::Plain, 0);
            s.g.box({-.05f, -.04f, .86f}, {.05f, .06f, 1.66f}, l);
            s.g.box({-.50f, -.04f, 1.60f}, {.50f, .06f, 1.70f}, l);
            s.g.box({-.66f, -.04f, .80f}, {.66f, .06f, .90f}, l);
            for (f32 q : {-1.f, 0.f, 1.f}) s.g.box({q * .62f - .05f, -.04f, .60f}, {q * .62f + .05f, .06f, .90f}, l);
            auto who = [&](f32 x, f32 z, f32 r, u32 col) {  // 額の中の顔
                s.coin(x, z, r, s.m(col, Pat::Plain, .4f), .16f, -.06f);
                s.coin(x, z, r * .74f, s.m(0xfbe6cc, Pat::Plain, .2f), .10f, -.20f);
                for (f32 q : {-1.f, 1.f}) s.ell(x + q * r * .28f, -.32f, z + .16f, r * .11f, .05f, r * .14f, k);
            };
            who(-.52f, .56f, .36f, 0xf08a4a);
            who(.52f, .56f, .36f, 0x5aa6f0);
            for (f32 q : {-1.f, 0.f, 1.f}) who(q * .62f, -.58f, .29f, 0x7acb5a);
        });
        S("trash", [](Sym& s) {
            M a = s.m(0x9aa8b4, Pat::Metal, .5f), d = s.m(0x6a7884, Pat::Metal, .4f);
            s.g.cyl({0, 0, .24f}, .54f, 1.30f, a);
            for (int i = 0; i < 9; i++) {
                const f32 t = PI + (f32)i * PI / 8;
                s.g.box(
                    {std::cos(t) * .56f - .03f, std::sin(t) * .56f - .03f, .34f}, {std::cos(t) * .56f + .03f, std::sin(t) * .56f + .03f, 1.44f}, d);
            }
            s.g.cyl({0, 0, 1.56f}, .66f, .14f, d);
            s.g.box({-.20f, -.06f, 1.70f}, {.20f, .06f, 1.86f}, d);
        });
        S("hand", [](Sym& s) {
            M sk = s.m(0xffe8c0, Pat::Plain, .3f), y = s.glow(0xffe07a);
            s.g.rbox({-.42f, -.20f, .32f}, {.42f, .20f, 1.08f}, .16f, sk);
            for (int i = 0; i < 4; i++) {
                const f32 L = i == 0 ? .52f : (i == 3 ? .46f : .66f);
                s.bar({-.30f + (f32)i * .20f, 0, -.08f}, {-.38f + (f32)i * .25f, 0, .0f + L}, .10f, sk);
            }
            s.bar({.32f, 0, -.42f}, {.72f, 0, .0f}, .11f, sk);
            s.ring(.98f, .035f, y);
        });
        S("calendar", [](Sym& s) {
            M w = s.m(0xfaf6ec), r = s.m(0xe0503c, Pat::Plain, .3f), k = s.m(0xa8b0b8), y = s.m(0xf0a03a);
            s.g.box({-.80f, -.12f, .28f}, {.80f, .12f, 1.80f}, w);
            s.g.box({-.80f, -.15f, 1.46f}, {.80f, .14f, 1.86f}, r);
            for (f32 q : {-.44f, .44f}) s.g.box({q - .06f, -.20f, 1.70f}, {q + .06f, .16f, 2.04f}, s.steel());
            for (int j = 0; j < 3; j++)
                for (int i = 0; i < 4; i++)
                    s.g.box({-.62f + (f32)i * .34f, -.16f, .42f + (f32)j * .34f}, {-.42f + (f32)i * .34f, -.10f, .62f + (f32)j * .34f},
                        i == 2 && j == 1 ? y : k);
        });
        S("news", [](Sym& s) {
            M w = s.m(0xf4efe2), k = s.m(0x5a5a60, Pat::Plain, 0), b = s.m(0x9aa0a8, Pat::Plain, 0);
            s.g.box({-.84f, -.02f, .24f}, {.84f, .14f, 2.04f}, s.m(0xd8d2c4));
            s.g.box({-.90f, -.14f, .20f}, {.72f, .02f, 1.98f}, w);
            s.g.box({-.76f, -.18f, 1.64f}, {.58f, -.13f, 1.84f}, k);
            s.g.box({-.76f, -.18f, .92f}, {-.14f, -.13f, 1.50f}, s.m(0x7ab0d8));
            for (int i = 0; i < 4; i++) s.g.box({-.02f, -.18f, .94f + (f32)i * .16f}, {.58f, -.13f, 1.02f + (f32)i * .16f}, b);
            for (int i = 0; i < 4; i++) s.g.box({-.76f, -.18f, .34f + (f32)i * .15f}, {.58f, -.13f, .41f + (f32)i * .15f}, b);
        });
        S("film", [](Sym& s) {
            M k = s.dark(), w = s.m(0xf4f8ff), b = s.m(0x5ab0e8, Pat::Plain, .3f);
            s.g.box({-.90f, -.10f, .46f}, {.90f, .10f, 1.80f}, k);
            for (int i = 0; i < 6; i++)
                for (f32 z : {.52f, 1.62f}) s.g.box({-.82f + (f32)i * .30f, -.14f, z}, {-.68f + (f32)i * .30f, -.08f, z + .12f}, w);
            s.g.box({-.74f, -.13f, .76f}, {.74f, -.09f, 1.50f}, b);
            s.plate(-.22f, -.12f, [&](f32 x, f32 z) {
                const f32 u = x + .22f;
                return u > 0 && u < .52f && std::fabs(z) < (.52f - u) * .62f ? (int)w : -1;
            });
        });
        S("battery", [](Sym& s) {
            M a = s.m(0x4a5460, Pat::Metal, .5f), g0 = s.glow(0x7af07a);
            s.g.rbox({-.50f, -.34f, .26f}, {.50f, .34f, 1.82f}, .10f, a);
            s.g.box({-.20f, -.18f, 1.80f}, {.20f, .18f, 2.02f}, s.steel());
            for (int i = 0; i < 3; i++) s.g.box({-.34f, -.40f, .42f + (f32)i * .44f}, {.34f, -.32f, .74f + (f32)i * .44f}, g0);
        });
        S("load", [](Sym& s) {
            M f0 = s.m(0xf0b84a, Pat::Plain, .3f), d = s.m(0xd89a34, Pat::Plain, .2f), w = s.m(0xfaf6ec);
            s.g.box({-.86f, .06f, .36f}, {.86f, .20f, 1.72f}, d);
            s.g.box({-.86f, .06f, 1.70f}, {-.14f, .20f, 1.90f}, d);
            s.g.box({-.70f, -.04f, .50f}, {.70f, .04f, 1.84f}, w);
            s.g.box({-.90f, -.18f, .34f}, {.90f, -.06f, 1.40f}, f0);
            s.arrowUp(0, -.16f, .40f, s.m(0xffffff));
        });
        S("people_all", [](Sym& s) {
            const u32 c[3] = {0xf0a05a, 0x6ab0f0, 0x8ad86a};
            const vec3 o[3] = {{-.52f, .1f, .06f}, {.52f, .1f, .06f}, {0, -.16f, -.08f}};
            for (int i = 0; i < 3; i++) {
                M b = s.m(c[i], Pat::Cloth), h = s.m(0xf6d8b0);
                s.ball(o[i].x, o[i].y, o[i].z + .42f, .28f, h);
                s.vol([&](vec3 q) {
                    const f32 z = q.z - o[i].z - .10f;
                    return z < 0 && z > -.80f && std::hypot((q.x - o[i].x) / .42f, (q.y - o[i].y) / .28f) < tmin(1.f, .55f - z * 1.6f) ? (int)b : -1;
                });
            }
        });
        S("speed", [](Sym& s) {
            for (int k = 0; k < 2; k++)
                s.plate(-.14f, .14f, [&](f32 x, f32 z) {
                    f32 u = x + .72f - (f32)k * .72f;
                    return u > 0 && u < .80f && std::fabs(z) < (.80f - u) * .85f ? (int)s.glow(0x7af0a0) : -1;
                });
        });
        S("aliens", [](Sym& s) {
            M a = s.m(0xb8c4d0, Pat::Panel, .7f), r = s.m(0x7a8aa0, Pat::Metal, .6f), y = s.glow(0xffe07a), b = s.glow(0xb8ffd8);
            s.vol([&](vec3 q) {  // 平たい皿
                const f32 x = q.x / .98f, z = (q.z - .16f) / .24f;
                return x * x + z * z < 1 && std::fabs(q.y) < .26f * std::sqrt(1 - x * x) ? (int)(std::fabs(z) < .28f ? r : a) : -1;
            });
            for (int i = -2; i <= 2; i++) s.ell((f32)i * .32f, -.26f + std::fabs((f32)i) * .04f, .20f, .07f, .06f, .07f, y);
            s.vol([&](vec3 q) {
                return q.z > .30f && std::hypot(q.x / .46f, (q.z - .30f) / .50f, q.y / .24f) < 1 ? (int)s.m(0x8af0d8, Pat::Plain, .9f) : -1;
            });
            s.plate(-.04f, .04f, [&](f32 x, f32 z) {
                return z < -.12f && z > -.94f && std::fabs(x) < .20f + (-.12f - z) * .52f && (int)((z + 2) * 9) % 2 ? (int)b : -1;
            });
        });
        S("age", [](Sym& s) {
            M b = s.m(0x4a5468, Pat::Metal, .6f);
            s.vol([&](vec3 q) {
                f32 r = std::hypot(q.x, q.z), a = std::atan2(q.z, q.x) + PI;
                if (r > .88f || std::fabs(q.y) > .16f) return -1;
                if (r > .76f || r < .16f) return (int)b;
                u32 c[6] = {0xf8c83a, 0x7ac85a, 0x4a9af0, 0xf0703a, 0x7a5ac8, 0xd8f0fa};
                return (int)s.m(c[(int)(a / TAU * 5.999f)], Pat::Plain, .4f);
            });
        });
        return v;
    }();
    return L;
}

// 種族の胸像: 住民スプライトと同じ部品を重ねて描く
void unitIcon(int race, int size, std::vector<u32>& out) {
    constexpr int OF[RACES] = {(int)Outfit::Tunic, (int)Outfit::Archer, (int)Outfit::Smith, (int)Outfit::Chief, (int)Outfit::Priest,
        (int)Outfit::Merchant, (int)Outfit::Noble, (int)Outfit::Tech};
    constexpr int HR[RACES] = {2, 6, 5, 14, 0, 4, 1, 2}, BD[RACES] = {-1, -1, 22, -1, -1, -1, -1, -1};
    constexpr u32 SK[RACES] = {0xf2c49a, 0xf6dcc0, 0xe8b088, 0x7a9a4e, 0x6ab07a, 0xf0c8a0, 0x7ac4dc, 0xb8c2cc},
                  HC[RACES] = {0x7a4a28, 0xf0d890, 0xb8582a, 0x2e2428, 0xd8703a, 0xe8a040, 0x2a5aa8, 0x6a7480},
                  D1[RACES] = {0x4a8ad0, 0x6aa850, 0xc88040, 0xb04030, 0x3aa898, 0xc85a90, 0x3a78c8, 0x8a6ad8};
    const int SS = 2, W = size * SS;
    f32 ppt = (f32)W * .92f;
    std::vector<u32> big((size_t)W * (size_t)W, 0);
    BodyShape b = bodyShape(race, 0, false);
    Pose p = poseOf(race, 0, false, 0, 0);
    f32 cy = (p.head.z + p.chest.z) * .5f + b.head * .42f;
    auto put = [&](int id, vec3 at) {
        Grid g;
        buildSprite(g, id, 104);
        RenderOpts o;
        o.ppt = (int)ppt;
        o.hd = true;
        o.ss = 1;
        o.aoRays = 20;
        o.aoDist = .5f;
        o.aoMin = .46f;
        o.ground = false;
        o.bevel = true;
        SpriteImg s;
        render(g, o, s);
        int X = W / 2 + (int)std::lround(at.x * ppt) + s.ox, Y = W / 2 - (int)std::lround((at.y + at.z - cy) * ppt) - s.oy - s.h;
        for (int y = 0; y < s.h; y++)
            for (int x = 0; x < s.w; x++) {
                int px = X + x, py = Y + y;
                if (px < 0 || py < 0 || px >= W || py >= W) continue;
                u32& d = big[(size_t)py * (size_t)W + (size_t)px];
                u32 c = litPixel(s, x, y, d ? d : 0xff403830u, toLin(Color(0x3a7ae0u)), toLin(Color(D1[race])), toLin(Color(0xe0a040u)),
                    toLin(Color(HC[race])), toLin(Color(SK[race])));
                if ((s.A[(size_t)y * (size_t)s.w + (size_t)x] >> 24) > 100) d = c;
            }
    };
    put(sprBody(race, 0, OF[race], 0, 0), {});
    put(sprHair(race, HR[race], 0), p.head);
    if (BD[race] >= 0) put(sprHair(race, BD[race], 0), p.head);
    out.assign((size_t)size * (size_t)size, 0);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            f32 r = 0, g = 0, bl = 0, a = 0;
            for (int j = 0; j < SS; j++)
                for (int i = 0; i < SS; i++) {
                    u32 c = big[(size_t)(y * SS + j) * (size_t)W + (size_t)(x * SS + i)];
                    f32 k = (f32)(c >> 24);
                    r += (f32)(c & 255) * k;
                    g += (f32)((c >> 8) & 255) * k;
                    bl += (f32)((c >> 16) & 255) * k;
                    a += k;
                }
            if (a > 0) out[(size_t)(y * size + x)] = (u32)(r / a) | ((u32)(g / a) << 8) | ((u32)(bl / a) << 16) | ((u32)(a / (SS * SS)) << 24);
        }
}

}  // namespace

// ゲーム内の昼の照明に近い見え方 (確認用の一覧とアイコン)
u32 litPixel(const SpriteImg& s, int x, int y, u32 bg, vec3 team, vec3 dye1, vec3 dye2, vec3 hairC, vec3 skinC) {
    size_t k = (size_t)y * (size_t)s.w + (size_t)x;
    u32 a = s.A[k], b = s.B[k];
    f32 al = (f32)(a >> 24) / 255.f;
    if (al <= 0) return bg;
    vec3 c{srgbToLin((f32)(a & 255) / 255.f), srgbToLin((f32)((a >> 8) & 255) / 255.f), srgbToLin((f32)((a >> 16) & 255) / 255.f)};
    vec3 n;
    n.x = (f32)(b & 255) / 127.5f - 1;
    n.y = (f32)((b >> 8) & 255) / 127.5f - 1;
    n.z = std::sqrt(tmax(0.f, 1 - n.x * n.x - n.y * n.y));
    f32 sp = (f32)(b >> 24) / 255.f;
    u8 code = s.C[k];
    f32 l = c.x * .3f + c.y * .59f + c.z * .11f;
    auto dye = [&](vec3 d, f32 k2) { c = lerp(c, d * (l * 1.9f), k2); };
    if (code >= 1 && code <= 7)
        dye(dye1, (f32)code / 7.f);
    else if (code >= 8 && code <= 15)
        dye(dye2, (f32)(code - 7) / 8.f);
    else if (code >= 16 && code < 80)
        dye(team, (f32)(code - 16) / 63.f);
    else if (code >= 96 && code < 104)
        dye(hairC, 1);
    else if (code >= 104 && code < 112)
        dye(skinC, 1);
    vec3 L = normalize(vec3{-.55f, -.55f, .85f});
    f32 nl = tmax(0.f, dot(n, L));
    vec3 li = vec3{1.62f, 1.52f, 1.34f} * nl + vec3{.38f, .46f, .60f} * (.55f + .45f * n.z);
    if (code >= 128) li = li * .8f + ((code & 127) < 8 ? vec3{1.1f, 1.f, .9f} : vec3{.06f, .05f, .03f});
    vec3 v = normalize(vec3{0, -1, 1}), hv = normalize(v + L);
    f32 spec = std::pow(tmax(0.f, dot(n, hv)), 40.f) * sp * 1.2f;
    c = c * li + vec3{1.f, .97f, .9f} * spec;
    vec3 bgc{srgbToLin((f32)(bg & 255) / 255.f), srgbToLin((f32)((bg >> 8) & 255) / 255.f), srgbToLin((f32)((bg >> 16) & 255) / 255.f)};
    c = lerp(bgc, c, al);
    auto q = [](f32 q2) {
        q2 = q2 / (1 + q2 * .22f) * 1.1f;
        return (u32)clamp((int)(linToSrgb(sat(q2)) * 255.f + .5f), 0, 255);
    };
    return q(c.x) | (q(c.y) << 8) | (q(c.z) << 16) | 0xff000000u;
}

int iconCount() { return (int)defs().size(); }
const char* iconName(int i) { return defs()[(size_t)i].name.c_str(); }
void renderIconById(int i, int size, std::vector<u32>& out) {
    const Def& d = defs()[(size_t)i];
    if (d.unit >= 0) {
        unitIcon(d.unit, size, out);
        return;
    }
    Grid g;
    g.reset(d.R, d.lo, d.hi, hash32((u32)i * 77u + 5u));
    d.fn(g);
    renderIcon(g, size, out, true);
}

}  // namespace gb::vox
