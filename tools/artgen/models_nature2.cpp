// 樹木・自然物・人工物の追加分
#include "tools/artgen/models.h"

namespace gb::vox {
using art::Prop;
using art::Tree;

static M mk(Grid& g, u32 c, Pat p = Pat::Plain, f32 sc = 1, f32 var = .06f, u8 code = 0, u32 c2 = 0, f32 gloss = 0) {
    Mat m;
    m.col = rgb(c);
    m.col2 = c2 ? rgb(c2) : m.col * .55f;
    m.pat = p;
    m.scale = sc;
    m.var = var;
    m.code = code;
    m.gloss = gloss;
    return g.mat(m);
}
static M leaf(Grid& g, u32 c, bool season = true) { return g.mat(c, Pat::Leaves, 1, .07f, season ? art::CODE_LEAF : 0); }

void treeMore(Grid& g, Tree t, int var) {
    Rng& r = g.rng;
    g.depthY = 0;
    f32 s = .86f + (f32)var * .11f;
    auto roots = [&](f32 rad, M m, int n, f32 out) {
        for (int i = 0; i < n; i++) {
            f32 a = (f32)i * TAU / (f32)n + r.f() * .5f;
            g.beam({std::cos(a) * rad * out, std::sin(a) * rad * out, 0}, {0, 0, rad * 2.4f}, rad * .42f, m, rad * .3f);
        }
    };
    switch (t) {
        case Tree::Redwood: {
            M bk = mk(g, 0x8d4a2f, Pat::Bark, 1.2f), a = leaf(g, 0x2f6b3c, false), b = leaf(g, 0x5a9a4e, false);
            f32 h = 4.6f * s;
            g.beam({0, 0, 0}, {0, 0, h}, .30f, bk, .08f);
            roots(.30f, bk, 6, 1.7f);
            for (int i = 0; i < 9; i++) {
                f32 z = h * (.38f + (f32)i * .07f), rad = (.86f - (f32)i * .078f) * s;
                for (int j = 0; j < 5; j++) {
                    f32 an = (f32)j * TAU / 5 + (f32)i * .7f;
                    f32 x = std::cos(an) * rad * .6f, y = std::sin(an) * rad * .5f;
                    g.beam({0, 0, z + .1f}, {x, y, z}, .045f, bk, .03f);
                    g.leaves(x, y, z, rad * .42f, .22f, a, b);
                }
            }
            g.leaves(0, 0, h * 1.02f, .30f * s, .42f, a, b);
        } break;
        case Tree::Baobab: {
            M bk = mk(g, 0xa98a6a, Pat::Bark, 1.5f, .05f, 0, 0x7a5e46), a = leaf(g, 0x6f9a40), b = leaf(g, 0x9fc65c),
              fr = mk(g, 0xc9a86a, Pat::Noise);
            f32 h = 2.3f * s;
            g.cyl(0, 0, 0, h * .55f, .62f * s, bk, .72f * s);
            g.cyl(0, 0, h * .55f, h, .72f * s, bk, .34f * s);
            roots(.55f * s, bk, 7, 1.5f);
            for (int i = 0; i < 9; i++) {
                f32 an = (f32)i * TAU / 9 + r.f() * .3f, l = r.range(.75f, 1.1f) * s;
                vec3 e{std::cos(an) * l, std::sin(an) * l * .75f, h + r.range(.45f, .85f)};
                g.beam({std::cos(an) * .2f, std::sin(an) * .2f, h - .1f}, e, .10f, bk, .04f);
                g.leaves(e.x, e.y, e.z + .1f, .34f, .20f, a, b);
                if (i % 3 == 0) {
                    g.beam({e.x, e.y, e.z}, {e.x, e.y, e.z - .3f}, .012f, bk);
                    g.ell(e.x, e.y, e.z - .36f, .06f, .06f, .09f, fr);
                }
            }
            g.leaves(0, 0, h + .75f, .6f * s, .26f, a, b);
        } break;
        case Tree::Mangrove: {
            M bk = mk(g, 0x7d6148, Pat::Bark), a = leaf(g, 0x3a7a42, false), b = leaf(g, 0x74b04e, false);
            for (int i = 0; i < 11; i++) {
                f32 an = (f32)i * TAU / 11, d = r.range(.45f, .85f) * s;
                vec3 q{std::cos(an) * d, std::sin(an) * d * .75f, 0}, m{q.x * .62f, q.y * .62f, .55f * s};
                g.beam(q, m, .04f, bk);
                g.beam(m, {0, 0, .95f * s}, .05f, bk, .07f);
            }
            g.beam({0, 0, .8f * s}, {.05f, 0, 1.4f * s}, .12f, bk, .08f);
            for (int i = 0; i < 6; i++) {
                f32 an = (f32)i * TAU / 6;
                g.leaves(std::cos(an) * .52f * s, std::sin(an) * .40f * s, (1.65f + (i & 1 ? .16f : 0)) * s, .46f * s, .32f * s, a, b);
            }
            g.leaves(0, 0, 1.95f * s, .55f * s, .36f * s, a, b);
        } break;
        case Tree::Ginkgo: {
            M bk = mk(g, 0x8a7a66, Pat::Bark), a = leaf(g, 0xd9a92a, false), b = leaf(g, 0xf7db55, false);
            g.beam({0, 0, 0}, {0, 0, 2.2f * s}, .11f, bk, .05f);
            roots(.11f, bk, 4, 1.8f);
            for (int i = 0; i < 6; i++) {
                f32 z = (.95f + (f32)i * .32f) * s, rad = (.62f - std::fabs((f32)i - 1.5f) * .11f) * s;
                for (int j = 0; j < 4; j++) {
                    f32 an = (f32)j * TAU / 4 + (f32)i * .8f;
                    g.leaves(std::cos(an) * rad * .55f, std::sin(an) * rad * .45f, z, rad * .60f, .24f * s, a, b);
                }
            }
            g.leaves(0, 0, 2.75f * s, .26f, .36f, a, b);
        } break;
        case Tree::Cypress: {
            M bk = mk(g, 0x6e5238, Pat::Bark), a = leaf(g, 0x2f5f3e, false), b = leaf(g, 0x4f8450, false);
            f32 h = 3.1f * s;
            u32 sd = r.next();
            g.beam({0, 0, 0}, {0, 0, .5f}, .09f, bk);
            g.fill({-.5f, -.5f, .2f}, {.5f, .5f, h}, [&](vec3 p) {
                f32 q = (p.z - .2f) / (h - .2f), rad = .40f * s * std::pow(std::sin(sat(q * .92f + .10f) * PI), .75f) * (1 - q * .35f),
                    an = std::atan2(p.y, p.x);
                rad *= 1 + .16f * std::sin(an * 6 + p.z * 5) + .16f * (vnoise(an * 4, p.z * 7, sd) - .5f);
                return q < 1 && p.x * p.x + p.y * p.y < rad * rad ? (int)(vnoise(p.x * 12 + p.y * 9, p.z * 10, sd + 1) > .58f ? b : a) : -1;
            });
        } break;
        case Tree::Wisteria: {
            M bk = mk(g, 0x6b5240, Pat::Bark), a = leaf(g, 0x9a78d8, false), b = leaf(g, 0xcdb2f7, false), gr = leaf(g, 0x7aa84e, false),
              w = mk(g, 0xe9ddfb, Pat::Leaves);
            vec3 q{0, 0, 0};
            for (int i = 1; i <= 7; i++) {
                f32 u = (f32)i / 7.f;
                vec3 e{std::sin(u * 5) * .14f, 0, u * 1.25f * s};
                g.beam(q, e, .13f - u * .05f, bk);
                q = e;
            }
            for (int i = 0; i < 8; i++) {
                f32 an = (f32)i * TAU / 8;
                vec3 e{q.x + std::cos(an) * .85f * s, std::sin(an) * .62f * s, 1.55f * s};
                g.beam(q, e, .05f, bk, .03f);
                g.leaves(e.x * .8f, e.y * .8f, e.z + .08f, .38f, .16f, gr, a);
            }
            g.leaves(q.x, 0, 1.75f * s, .75f * s, .24f, gr, a);
            for (int i = 0; i < 44; i++) {
                f32 an = r.f() * TAU, d = std::sqrt(r.f()) * .98f * s;
                f32 x = q.x + std::cos(an) * d, y = std::sin(an) * d * .75f, l = r.range(.35f, .85f), z = 1.55f * s;
                g.beam({x, y, z}, {x, y, z - l}, .075f, i % 5 == 0 ? w : (i & 1 ? a : b), .018f);
            }
        } break;
        case Tree::Apple: {
            M bk = mk(g, 0x71502f, Pat::Bark), a = leaf(g, 0x3f8238), b = leaf(g, 0x74b448),
              ap = mk(g, var & 1 ? 0xe8b23a : 0xd9362f, Pat::Plain, 1, .10f, 0, 0, .4f);
            g.beam({0, 0, 0}, {.04f, 0, .85f * s}, .12f, bk, .08f);
            roots(.12f, bk, 4, 1.9f);
            for (int i = 0; i < 5; i++) {
                f32 an = (f32)i * TAU / 5 + .4f;
                g.beam({.04f, 0, .7f * s}, {std::cos(an) * .4f, std::sin(an) * .3f, 1.15f * s}, .05f, bk);
                g.leaves(std::cos(an) * .45f * s, std::sin(an) * .36f * s, 1.35f * s, .46f * s, .38f * s, a, b);
            }
            g.leaves(0, 0, 1.65f * s, .56f * s, .40f * s, a, b);
            for (int i = 0; i < 22; i++) {
                f32 an = PI + r.f() * PI, e = r.range(-.5f, .8f);
                f32 cr = std::cos(e) * .84f * s;
                g.ell(std::cos(an) * cr, std::sin(an) * cr * .82f, 1.42f * s + std::sin(e) * .56f * s, .065f, .065f, .068f, ap);
            }
        } break;
        case Tree::Dragon: {  // 竜血樹: 傘のように枝分かれする
            M bk = mk(g, 0xa28e78, Pat::Bark, 1.2f), a = leaf(g, 0x35704a, false), b = leaf(g, 0x6fae5e, false), rd = mk(g, 0xb8372e);
            g.beam({0, 0, 0}, {0, 0, 1.15f * s}, .15f, bk, .13f);
            roots(.15f, bk, 5, 1.7f);
            for (int i = 0; i < 9; i++) {
                f32 an = (f32)i * TAU / 9;
                vec3 m{std::cos(an) * .42f * s, std::sin(an) * .34f * s, 1.55f * s}, e{std::cos(an) * .86f * s, std::sin(an) * .66f * s, 1.82f * s};
                g.beam({0, 0, 1.1f * s}, m, .075f, bk, .05f);
                g.beam(m, e, .05f, bk, .035f);
                g.beam(m, {m.x * .7f, m.y * .7f, 1.95f * s}, .04f, bk, .03f);
            }
            for (int i = 0; i < 90; i++) {
                f32 an = r.f() * TAU, d = std::sqrt(r.f());
                vec3 q{std::cos(an) * d * .98f * s, std::sin(an) * d * .76f * s, (2.10f - d * d * .26f) * s};
                g.beam(q, {q.x * 1.10f, q.y * 1.10f, q.z + r.range(.14f, .28f)}, .035f, i & 1 ? a : b, .008f);
                g.beam(q, {q.x * 1.18f, q.y * 1.18f, q.z + .05f}, .03f, a, .008f);
            }
            for (int i = 0; i < 6; i++) {
                f32 an = PI + (f32)i / 5.f * PI;
                g.ell(std::cos(an) * .8f * s, std::sin(an) * .6f * s, 1.80f * s, .05f, .05f, .05f, rd);
            }
        } break;
        default: break;
    }
}

void propMore(Grid& g, Prop p) {
    Rng& r = g.rng;
    g.depthY = 0;
    // よく使う素材は使うものだけ作る
    auto rk = [&] { return mk(g, 0x8b8d90, Pat::Rock); };
    auto a = leaf(g, 0x55903a), b = leaf(g, 0x86bd50);
    auto wd = [&] { return mk(g, 0x8a6238, Pat::PlankH); };
    auto wdD = [&] { return mk(g, 0x5a3d24, Pat::PlankV); };
    auto met = [&] { return mk(g, 0x8f979f, Pat::Metal); };
    auto dk = [&] { return mk(g, 0x2c2f36); };
    auto team = [&] { return g.mat(0xc9c5bd, Pat::Cloth, 1, .05f, art::CODE_TEAM0 + 62); };
    auto lit = [&](u32 c, int id = 2) { return g.mat(c, Pat::Plain, 1, 0, (u8)(art::CODE_EMIS | id)); };
    auto stems = [&](int n, f32 h0, f32 h1, auto&& head) {
        for (int i = 0; i < n; i++) {
            f32 x = r.range(-.34f, .34f), y = r.range(-.2f, .22f), h = r.range(h0, h1);
            g.beam({x, y, 0}, {x, y, h}, .016f, a);
            g.beam({x, y, h * .3f}, {x + (i & 1 ? .08f : -.08f), y - .02f, h * .55f}, .025f, b, .008f);
            head(x, y, h, i);
        }
    };
    switch (p) {
        case Prop::ThornBush: {
            M t = mk(g, 0x7a6a4a, Pat::Bark), th = mk(g, 0xd9c9a0);
            for (int i = 0; i < 16; i++) {
                f32 an = r.f() * TAU;
                vec3 e{std::cos(an) * r.range(.25f, .48f), std::sin(an) * .30f, r.range(.12f, .50f)};
                g.beam({0, 0, .02f}, e, .025f, t, .015f);
                g.beam(e, {e.x + r.range(-.08f, .08f), e.y - .04f, e.z + .08f}, .012f, th, .003f);
            }
            for (int i = 0; i < 5; i++) g.leaves(r.range(-.3f, .3f), r.range(-.2f, .2f), r.range(.15f, .4f), .11f, .08f, a, b, .6f);
        } break;
        case Prop::FlowerPurple: {
            M f = mk(g, 0x9a62d8, Pat::Plain, 1, .1f);
            stems(7, .22f, .42f, [&](f32 x, f32 y, f32 h, int) {
                for (int j = 0; j < 4; j++) g.ell(x + (j & 1 ? .03f : -.03f), y - .01f, h - .02f - (f32)j * .05f, .04f, .04f, .03f, f);
            });
        } break;
        case Prop::Tulip: {
            u32 cs[4] = {0xe8413a, 0xf7c53a, 0xf07ab0, 0xfaf4ea};
            M f[4];
            for (int i = 0; i < 4; i++) f[i] = mk(g, cs[i], Pat::Plain, 1, .07f);
            stems(9, .20f, .32f, [&](f32 x, f32 y, f32 h, int i) {
                g.ell(x, y, h + .03f, .055f, .055f, .07f, f[i % 4]);
                g.beam({x - .035f, y - .02f, h + .06f}, {x - .045f, y - .02f, h + .11f}, .018f, f[i % 4], .006f);
                g.beam({x + .035f, y - .02f, h + .06f}, {x + .045f, y - .02f, h + .11f}, .018f, f[i % 4], .006f);
            });
        } break;
        case Prop::Sunflower: {
            M f = mk(g, 0xf7c42e, Pat::Plain, 1, .08f), c = mk(g, 0x5a3a1e, Pat::Noise);
            stems(4, .75f, 1.10f, [&](f32 x, f32 y, f32 h, int) {
                for (int j = 0; j < 12; j++) {
                    f32 an = (f32)j * TAU / 12;
                    g.ell(x + std::cos(an) * .13f, y - .05f, h + std::sin(an) * .13f, .05f, .025f, .05f, f);
                }
                g.ell(x, y - .07f, h, .09f, .035f, .09f, c);
            });
        } break;
        case Prop::RoseBush: {
            M f = mk(g, 0xd42a4a, Pat::Plain, 1, .10f), f2 = mk(g, 0xf58aa8, Pat::Plain, 1, .08f);
            g.leaves(0, 0, .30f, .46f, .32f, leaf(g, 0x356b34, false), a);
            for (int i = 0; i < 15; i++) {
                f32 an = PI + r.f() * PI, e = r.range(-.2f, 1.1f);
                vec3 q{std::cos(an) * std::cos(e) * .46f, std::sin(an) * std::cos(e) * .44f, .30f + std::sin(e) * .32f};
                g.ell(q.x, q.y, q.z, .065f, .06f, .06f, i & 3 ? f : f2);
                g.ell(q.x, q.y - .04f, q.z + .02f, .025f, .02f, .025f, i & 3 ? f2 : f);
            }
        } break;
        case Prop::Clover: {
            M w = mk(g, 0xf4f0f4, Pat::Noise);
            for (int i = 0; i < 26; i++) {
                f32 x = r.range(-.42f, .42f), y = r.range(-.3f, .3f), z = r.range(.05f, .13f);
                for (int j = 0; j < 3; j++)
                    g.ell(x + std::cos((f32)j * 2.1f) * .035f, y + std::sin((f32)j * 2.1f) * .03f, z, .035f, .03f, .015f, i & 1 ? a : b);
            }
            for (int i = 0; i < 5; i++) g.ell(r.range(-.35f, .35f), r.range(-.2f, .2f), .17f, .04f, .04f, .04f, w);
        } break;
        case Prop::Aloe: {
            M l = mk(g, 0x6fa67a, Pat::Noise, 1, .05f), tp = mk(g, 0xe0f0c0), fl = mk(g, 0xf0803a);
            for (int i = 0; i < 13; i++) {
                f32 an = (f32)i * 2.4f, t = .30f + (f32)(i % 4) * .10f;
                vec3 e{std::cos(an) * t, std::sin(an) * t * .75f, .52f - t * .55f + .1f};
                g.beam({0, 0, .04f}, e, .06f, l, .012f);
                g.ell(e.x, e.y, e.z, .014f, .014f, .014f, tp);
            }
            g.beam({.02f, .05f, .1f}, {.05f, .05f, .78f}, .016f, l);
            for (int i = 0; i < 5; i++) g.ell(.05f, .05f, .60f + (f32)i * .045f, .045f - (f32)i * .005f, .04f, .03f, fl);
        } break;
        case Prop::PitcherPlant: {
            M c = mk(g, 0x9ab84a, Pat::Stripe, .3f, .05f, 0, 0xb03a4a), lip = mk(g, 0xc83a55);
            g.leaves(0, 0, .12f, .36f, .10f, a, b);
            for (int i = 0; i < 4; i++) {
                f32 x = -.30f + (f32)i * .20f, y = i & 1 ? .08f : -.08f, h = .30f + (f32)(i & 1) * .14f;
                g.cyl(x, y, .05f, h, .05f, c, .095f);
                g.ring(x, y, h - .02f, h + .02f, .11f, .04f, lip);
                g.ell(x, y + .09f, h + .09f, .09f, .03f, .08f, c);
            }
        } break;
        case Prop::GlowPlant: {
            M l = lit(0x7af7e0, 5), l2 = lit(0xd8a0ff, 6), st = mk(g, 0x2f6a6a, Pat::Noise);
            for (int i = 0; i < 8; i++) {
                f32 an = (f32)i * TAU / 8, d = r.range(.14f, .36f), h = r.range(.25f, .60f);
                vec3 m{std::cos(an) * d * .6f, std::sin(an) * d * .5f, h}, e{std::cos(an) * d * 1.3f, std::sin(an) * d, h - .05f};
                g.beam({0, 0, 0}, m, .02f, st);
                g.beam(m, e, .016f, st);
                g.ell(e.x, e.y, e.z - .05f, .055f, .055f, .07f, i & 1 ? l : l2);
            }
            g.leaves(0, 0, .06f, .28f, .07f, st, a);
        } break;
        case Prop::MushroomCluster: {
            u32 cs[3] = {0xc98a4a, 0xe8d0a0, 0x8a5fd0};
            M st = mk(g, 0xf0e4cc, Pat::Noise);
            for (int i = 0; i < 9; i++) {
                f32 an = (f32)i * 2.4f, d = std::sqrt((f32)i / 9.f) * .36f, h = r.range(.14f, .42f), rr = r.range(.07f, .16f);
                f32 x = std::cos(an) * d, y = std::sin(an) * d * .7f;
                M c = mk(g, cs[i % 3], Pat::Fungus, .7f);
                g.cyl(x, y, 0, h, .035f, st);
                g.cyl(x, y, h - .02f, h, rr * .9f, st);
                g.dome(x, y, h, rr, rr * .92f, rr * .75f, c);
            }
        } break;
        case Prop::MossRock: {
            M m = g.mat([&] {
                Mat q;
                q.col = rgb(0x83868a);
                q.col2 = rgb(0x5a5d62);
                q.pat = Pat::Rock;
                q.moss = .95f;
                return q;
            }());
            g.blob(0, 0, .05f, .52f, .40f, .44f, .20f, m);
            g.blob(-.34f, -.08f, 0, .22f, .18f, .22f, .2f, m);
            g.leaves(.1f, 0, .46f, .24f, .07f, a, b);
            for (int i = 0; i < 6; i++) g.beam({r.range(-.5f, .5f), -.32f, 0}, {r.range(-.5f, .5f), -.34f, .14f}, .015f, b, .005f);
        } break;
        case Prop::SandRock: {
            M m = mk(g, 0xcfa468, Pat::Stripe, .5f, .05f, 0, 0xb0804a);
            g.fill({-.6f, -.5f, 0}, {.6f, .5f, .95f}, [&](vec3 q) {
                f32 w = .42f + .10f * std::sin(q.z * 13) + .08f * (q.z > .62f ? 1.f : 0.f), n = vnoise(std::atan2(q.y, q.x) * 2, q.z * 3, 7) * .14f;
                return q.z < .92f && sq(q.x / (w + n)) + sq(q.y / (w * .8f + n)) < 1 ? (int)m : -1;
            });
        } break;
        case Prop::RockArch: {
            M m = mk(g, 0xb98a62, Pat::Rock, 1, .05f, 0, 0x8a5e40);
            g.fill({-1.2f, -.4f, 0}, {1.2f, .5f, 1.8f}, [&](vec3 q) {
                f32 d = std::sqrt(sq(q.x) + sq(q.z * .85f)), n = (vnoise(q.x * 4 + q.y * 3, q.z * 4, 11) - .5f) * .26f;
                return d > .62f + n * .6f && d < 1.08f + n && std::fabs(q.y) < .30f + n * .6f ? (int)m : -1;
            });
            g.blob(.95f, -.1f, 0, .30f, .30f, .4f, .2f, m);
            g.blob(-.95f, 0, 0, .34f, .3f, .3f, .2f, m);
        } break;
        case Prop::BasaltColumns: {
            M m = mk(g, 0x4e5158, Pat::Rock, .8f, .05f), tp = mk(g, 0x6e727a, Pat::Noise);
            for (int j = -2; j <= 2; j++)
                for (int i = -2; i <= 2; i++) {
                    f32 x = ((f32)i + (j & 1 ? .5f : 0.f)) * .20f, y = (f32)j * .17f,
                        h = tmax(.08f, .85f - std::hypot(x, y) * 1.3f + r.range(-.18f, .20f));
                    if (std::hypot(x, y) > .58f) continue;
                    g.prism(x, y, 0, h, .108f, 6, m);
                    g.prism(x, y, h - .03f, h, .10f, 6, tp);
                }
        } break;
        case Prop::SnowRock: {
            M s = mk(g, 0xf2f7fb, Pat::Snow), k = rk();
            g.blob(0, 0, .05f, .52f, .40f, .42f, .2f, k);
            g.blob(.34f, -.1f, 0, .2f, .18f, .2f, .2f, k);
            g.fill({-.6f, -.5f, .05f}, {.6f, .5f, .6f}, [&](vec3 q) {
                int x = (int)((q.x - g.lo.x) * g.R), y = (int)((q.y - g.lo.y) * g.R), z = (int)((q.z - g.lo.z) * g.R);
                return g.get(x, y, z) && !g.get(x, y, z + (int)(g.R * .10f)) ? (int)s : -1;
            });
        } break;
        case Prop::Stalagmite: {
            M m = mk(g, 0xa3988a, Pat::Stripe, .6f, .05f, 0, 0x7d7266);
            const f32 P[6][3] = {
                {0, .05f, .95f}, {-.28f, -.04f, .55f}, {.27f, .0f, .66f}, {.10f, -.20f, .34f}, {-.14f, .20f, .72f}, {.42f, -.12f, .26f}};
            for (auto& q : P) g.beam({q[0], q[1], 0}, {q[0] + .02f, q[1], q[2]}, .13f, m, .012f);
        } break;
        case Prop::MossLog: {
            M bk = mk(g, 0x5e4630, Pat::Bark), ms = mk(g, 0x6fa04a, Pat::Moss), in = mk(g, 0xb08a58, Pat::Noise), mu = mk(g, 0xe0a85a);
            g.beam({-.48f, .05f, .15f}, {.48f, -.02f, .15f}, .16f, bk);
            g.beam({.47f, -.02f, .15f}, {.50f, -.02f, .15f}, .12f, in);
            g.fill({-.5f, -.2f, .2f}, {.5f, .25f, .36f}, [&](vec3 q) {
                return vnoise(q.x * 5, q.y * 5, 3) > .42f
                        && g.get((int)((q.x - g.lo.x) * g.R), (int)((q.y - g.lo.y) * g.R), (int)((q.z - g.lo.z) * g.R))
                    ? (int)ms
                    : -1;
            });
            for (int i = 0; i < 4; i++) g.dome(-.3f + (f32)i * .18f, -.14f, .14f + (f32)(i & 1) * .06f, .06f, .06f, .04f, mu);
            g.leaves(-.25f, 0, .34f, .10f, .06f, a, b);
        } break;
        case Prop::Driftwood: {
            M w = mk(g, 0xc0ae96, Pat::Bark, 1, .05f, 0, 0x8f7d68);
            g.beam({-.50f, 0, .08f}, {.20f, .05f, .16f}, .09f, w, .07f);
            g.beam({.20f, .05f, .16f}, {.52f, -.02f, .34f}, .06f, w, .02f);
            g.beam({-.1f, .02f, .12f}, {.05f, -.18f, .30f}, .04f, w, .012f);
            g.beam({-.3f, 0, .1f}, {-.38f, .10f, .36f}, .035f, w, .01f);
        } break;
        case Prop::Coral2: {
            M c = mk(g, 0xf7c04a, Pat::CoralP, 1, .05f, 0, 0xd98a2a), c2 = mk(g, 0x4ad0c0, Pat::CoralP, 1, .05f, 0, 0x2a9a90);
            for (int i = 0; i < 3; i++) {
                f32 x = (f32)(i - 1) * .27f, h = .28f + (f32)(i & 1) * .16f;
                g.fill({x - .22f, -.06f, 0}, {x + .22f, .06f, h}, [&](vec3 q) {
                    f32 d = std::hypot(q.x - x, q.z);
                    return d < h && std::sin(std::atan2(q.z, q.x - x) * 16) * .1f + .92f > d / h && std::fabs(q.y) < .035f ? (int)(i & 1 ? c2 : c)
                                                                                                                           : -1;
                });
            }
        } break;
        case Prop::Shell: {
            M w = mk(g, 0xf7dcc8, Pat::Shellrib, 1, .04f, 0, 0xe0a088), w2 = mk(g, 0xf5f0e8), pe = mk(g, 0xd8f0ff, Pat::Plain, 1, .03f, 0, 0, .8f);
            g.fill({-.30f, -.16f, 0}, {.10f, .16f, .30f}, [&](vec3 q) {
                f32 dx = q.x + .10f, d = std::hypot(dx, q.z);
                return d < .23f * (1 + .06f * std::sin(std::atan2(q.z, dx) * 14)) && std::fabs(q.y) < .06f + (.23f - d) * .2f ? (int)w : -1;
            });
            for (int i = 0; i < 6; i++)
                g.ell(.18f + (f32)i * .055f, -.06f, .10f - (f32)i * .004f, .06f - (f32)i * .008f, .09f - (f32)i * .013f, .10f - (f32)i * .015f,
                    i & 1 ? w : w2);
            g.ell(-.02f, -.16f, .05f, .05f, .05f, .05f, pe);
        } break;
        case Prop::HotSpring: {
            M w = mk(g, 0x6fd0d8, Pat::Plain, 1, .04f, 0, 0, .9f), k = rk(), sul = mk(g, 0xe0c060, Pat::Noise);
            for (int i = 0; i < 15; i++) {
                f32 an = (f32)i * TAU / 15;
                g.blob(std::cos(an) * .62f, std::sin(an) * .48f, 0, r.range(.11f, .19f), .13f, r.range(.10f, .20f), .2f, i % 4 == 0 ? sul : k);
            }
            g.fill({-.6f, -.46f, 0}, {.6f, .46f, .07f}, [&](vec3 q) { return sq(q.x / .56f) + sq(q.y / .42f) < 1 && q.z < .06f ? (int)w : -1; });
        } break;
        case Prop::TermiteMound: {
            M m = mk(g, 0xb5713f, Pat::Adobe, 1, .05f, 0, 0x7a4526), h = mk(g, 0x3e2417);
            const f32 P[5][4] = {
                {0, 0, 1.25f, .26f}, {-.24f, .04f, .85f, .18f}, {.24f, -.02f, .95f, .17f}, {.08f, -.18f, .55f, .16f}, {-.12f, -.16f, .42f, .15f}};
            for (auto& q : P) g.beam({q[0], q[1], 0}, {q[0] * .8f, q[1] * .8f, q[2]}, q[3], m, .035f);
            for (int i = 0; i < 9; i++) {
                f32 z = r.range(.1f, .7f), x = r.range(-.24f, .24f);
                g.ell(x, -.24f + z * .12f, z, .028f, .06f, .028f, h);
            }
        } break;
        case Prop::Tumbleweed: {
            M t = mk(g, 0xb08d55, Pat::Plain, 1, .10f), t2 = mk(g, 0x8a6a3c, Pat::Plain, 1, .10f);
            for (int i = 0; i < 34; i++) {
                f32 u = r.f() * TAU, v = r.f() * PI, u2 = u + r.range(.8f, 1.6f), v2 = clamp(v + r.range(-.7f, .7f), .1f, 3.f);
                auto P = [&](f32 q, f32 w) {
                    return vec3{std::cos(q) * std::sin(w) * .31f, std::sin(q) * std::sin(w) * .29f, .31f + std::cos(w) * .30f};
                };
                g.beam(P(u, v), P(u2, v2), .017f, i & 1 ? t : t2);
            }
        } break;
        case Prop::CandyRock: {
            M c = mk(g, 0xf7a8c8, Pat::Noise, 1, .05f), w = mk(g, 0xfffaf4, Pat::Snow), s[3] = {mk(g, 0x7ad0f2), mk(g, 0xf7d64a), mk(g, 0x9ae07a)};
            g.blob(0, 0, .04f, .48f, .38f, .42f, .12f, c);
            g.dome(0, 0, .26f, .40f, .32f, .22f, w);
            for (int i = 0; i < 16; i++) {
                f32 an = PI + r.f() * PI, e = r.range(.1f, 1.2f);
                g.ell(std::cos(an) * std::cos(e) * .45f, std::sin(an) * std::cos(e) * .36f, .1f + std::sin(e) * .38f, .04f, .03f, .025f, s[i % 3]);
            }
            g.ell(0, -.02f, .54f, .09f, .09f, .09f, mk(g, 0xe0303a, Pat::Plain, 1, .03f, 0, 0, .7f));
        } break;
        case Prop::EmberVent: {
            M k = mk(g, 0x3a3034, Pat::Rock), l = g.mat([] {
                Mat m;
                m.col = rgb(0xffa030);
                m.col2 = rgb(0x5a1c10);
                m.pat = Pat::Lava;
                m.scale = .5f;
                m.code = art::CODE_EMIS | 1;
                return m;
            }());
            g.cyl(0, 0, 0, .34f, .52f, k, .24f);
            g.cyl(0, 0, .22f, .36f, .17f, l);
            for (int i = 0; i < 5; i++) {
                f32 an = PI + (f32)i / 4.f * PI;
                g.beam({std::cos(an) * .24f, std::sin(an) * .22f, .30f}, {std::cos(an + .2f) * .52f, std::sin(an + .2f) * .46f, .03f}, .03f, l, .02f);
            }
            g.blob(.42f, .1f, 0, .2f, .16f, .24f, .3f, k);
        } break;
        case Prop::BlightPod: {
            M v = mk(g, 0x6a3f86, Pat::Fungus, .8f, .06f, 0, 0x3f2454), e = lit(0xc6ff5a, 4), t = mk(g, 0x4a3858, Pat::Bark);
            for (int i = 0; i < 7; i++) {
                f32 an = (f32)i * TAU / 7;
                g.beam({0, 0, .06f}, {std::cos(an) * .5f, std::sin(an) * .38f, .03f}, .05f, t, .02f);
            }
            g.blob(0, 0, .30f, .30f, .27f, .34f, .12f, v);
            for (int i = 0; i < 4; i++) {
                f32 an = PI + ((f32)i + .5f) / 4.f * PI;
                g.ell(std::cos(an) * .27f, std::sin(an) * .25f, .26f + (f32)(i & 1) * .18f, .06f, .05f, .075f, e);
            }
            g.blob(.36f, -.1f, .1f, .13f, .12f, .15f, .15f, v);
        } break;
        // ---- 人工物 ----
        case Prop::Statue: {
            M s = mk(g, 0xb4b1a8, Pat::Marble), d = mk(g, 0x7d7f84, Pat::Block);
            g.box(-.36f, -.30f, 0, .36f, .30f, .18f, d);
            g.box(-.27f, -.22f, .18f, .27f, .22f, .58f, d);
            g.box(-.31f, -.26f, .56f, .31f, .26f, .64f, d);
            f32 z = .64f;
            g.beam({-.09f, 0, z}, {-.07f, 0, z + .42f}, .07f, s);
            g.beam({.09f, 0, z}, {.07f, 0, z + .42f}, .07f, s);
            g.ell(0, 0, z + .66f, .19f, .12f, .28f, s);
            g.ell(0, -.01f, z + 1.05f, .12f, .11f, .13f, s);
            g.beam({.16f, 0, z + .82f}, {.30f, -.05f, z + 1.30f}, .05f, s);
            g.beam({.30f, -.05f, z + 1.1f}, {.30f, -.05f, z + 1.75f}, .028f, s, .012f);
            g.beam({-.16f, 0, z + .80f}, {-.24f, -.08f, z + .48f}, .05f, s);
            g.box(-.30f, .10f, z + .1f, .30f, .16f, z + .86f, s);
        } break;
        case Prop::FlowerBed: {
            M bd = mk(g, 0xa3a097, Pat::Block), so = mk(g, 0x6e5238, Pat::Noise);
            g.box(-.52f, -.26f, 0, .52f, .26f, .13f, bd);
            g.box(-.46f, -.20f, .06f, .46f, .20f, .15f, so);
            u32 cs[4] = {0xe8413a, 0xf7c53a, 0xf07ab0, 0x7a8af0};
            M f[4];
            for (int i = 0; i < 4; i++) f[i] = mk(g, cs[i], Pat::Plain, 1, .08f);
            for (int j = 0; j < 3; j++)
                for (int i = 0; i < 8; i++) {
                    f32 x = -.40f + (f32)i * .114f, y = -.13f + (f32)j * .13f;
                    g.ell(x, y, .18f, .05f, .05f, .05f, i & 1 ? a : b);
                    g.ell(x, y - .01f, .235f, .045f, .045f, .03f, f[(i + j) % 4]);
                }
        } break;
        case Prop::Fountain: {
            M s = mk(g, 0xc4c1b8, Pat::Ashlar), w = mk(g, 0x58bfe8, Pat::Plain, 1, .05f, 0, 0, .8f), f = mk(g, 0xdff4ff, Pat::Stripe, .2f);
            g.cyl(0, 0, 0, .28f, .82f, s);
            g.ring(0, 0, .24f, .32f, .86f, .12f, s);
            g.cyl(0, 0, .16f, .25f, .74f, w);
            g.carve(-.01f, -.01f, .26f, .01f, .01f, .27f);
            g.cyl(0, 0, .2f, .72f, .10f, s);
            g.cyl(0, 0, .70f, .80f, .20f, s, .44f);
            g.cyl(0, 0, .78f, .82f, .38f, w);
            g.cyl(0, 0, .8f, 1.12f, .06f, s);
            g.cyl(0, 0, 1.10f, 1.18f, .10f, s, .20f);
            g.cyl(0, 0, 1.18f, 1.42f, .05f, f, .02f);
            for (int i = 0; i < 9; i++) {
                f32 an = PI + (f32)i / 8.f * PI;
                vec3 e{std::cos(an) * .44f, std::sin(an) * .42f, .78f};
                g.beam(e, {e.x * 1.18f, e.y * 1.18f, .25f}, .022f, f);
            }
        } break;
        case Prop::Stall: {
            M w = wd(), d = wdD(), t = team(), wh = mk(g, 0xf3efe4, Pat::Cloth);
            g.box(-.62f, -.22f, 0, .62f, .10f, .40f, w);
            g.box(-.66f, -.27f, .38f, .66f, .14f, .45f, d);
            for (f32 x : {-.60f, .56f}) {
                g.box(x, -.26f, .4f, x + .05f, -.21f, 1.15f, d);
                g.box(x, .30f, 0, x + .05f, .35f, 1.32f, d);
            }
            g.fill({-.72f, -.42f, 1.0f}, {.72f, .42f, 1.5f}, [&](vec3 q) {
                f32 z = 1.12f + (q.y + .42f) * .27f;
                return q.z >= z && q.z < z + .07f ? (((int)std::floor((q.x + .72f) / .18f)) & 1 ? (int)wh : (int)t) : -1;
            });
            u32 cs[4] = {0xe8743a, 0x86c552, 0xd8403a, 0xf0c24c};
            for (int i = 0; i < 4; i++) {
                M c = mk(g, cs[i], Pat::Plain, 1, .1f);
                f32 x = -.45f + (f32)i * .30f;
                g.box(x - .12f, -.22f, .45f, x + .12f, .06f, .50f, d);
                for (int j = 0; j < 6; j++) g.ell(x - .07f + (f32)(j % 3) * .07f, -.16f + (f32)(j / 3) * .10f, .53f, .042f, .042f, .042f, c);
            }
        } break;
        case Prop::Cart: {
            M w = wd(), d = wdD(), h = mk(g, 0xd8b552, Pat::Thatch), i_ = dk();
            g.box(-.46f, -.20f, .24f, .40f, .20f, .30f, w);
            for (f32 y : {-.22f, .18f}) g.box(-.46f, y, .24f, .40f, y + .04f, .44f, w);
            g.box(-.48f, -.22f, .24f, -.44f, .22f, .46f, d);
            for (f32 y : {-.27f, .27f}) {
                g.torus(-.05f, y, .22f, .20f, .028f, d, 1);
                for (int j = 0; j < 3; j++) {
                    f32 an = (f32)j * PI / 3;
                    g.beam({-.05f - std::cos(an) * .19f, y, .22f - std::sin(an) * .19f}, {-.05f + std::cos(an) * .19f, y, .22f + std::sin(an) * .19f},
                        .014f, d);
                }
                g.ell(-.05f, y, .22f, .04f, .03f, .04f, i_);
            }
            g.beam({.38f, -.12f, .28f}, {.78f, -.10f, .12f}, .025f, d);
            g.beam({.38f, .12f, .28f}, {.78f, .10f, .12f}, .025f, d);
            g.dome(-.04f, 0, .30f, .36f, .19f, .26f, h);
        } break;
        case Prop::Signpost: {
            M w = wd(), d = wdD(), k = mk(g, 0xf0e6cc);
            g.box(-.03f, -.03f, 0, .03f, .03f, .92f, d);
            auto arrow = [&](f32 z, f32 s) {
                g.fill({-.40f, -.06f, z}, {.40f, -.02f, z + .15f}, [&](vec3 q) {
                    f32 x = q.x * s;
                    return x > -.24f && x < .38f - std::fabs(q.z - z - .075f) * 1.6f && q.y < -.02f
                        ? (int)(std::fabs(q.z - z - .075f) < .015f && x > -.16f && x < .18f && q.y < -.045f ? k : w)
                        : -1;
                });
            };
            arrow(.68f, 1);
            arrow(.46f, -1);
            g.box(-.05f, -.05f, .90f, .05f, .05f, .96f, d);
        } break;
        case Prop::Shrine: {
            M s = mk(g, 0xa3a097, Pat::Block), rd = mk(g, 0xc23a2c), k = dk(), gd = mk(g, 0xf0c24c, Pat::Metal), l = lit(0xffd98a, 1), w = wd();
            g.box(-.95f, -.25f, 0, .95f, .7f, .08f, s);
            for (f32 x : {-.72f, .72f}) {
                g.cyl(x, -.05f, 0, 1.72f, .075f, rd);
                g.cyl(x, -.05f, 0, .18f, .11f, k);
            }
            g.box(-.80f, -.10f, 1.32f, .80f, 0, 1.44f, rd);
            g.fill({-1.15f, -.16f, 1.6f}, {1.15f, .06f, 2.1f}, [&](vec3 q) {
                f32 z = 1.70f + sq(q.x / 1.1f) * .17f;
                return q.z > z && q.z < z + .16f ? (int)(q.z > z + .10f ? k : rd) : -1;
            });
            g.box(-.12f, -.12f, 1.40f, .12f, -.02f, 1.74f, gd);
            g.box(-.30f, .28f, .08f, .30f, .62f, .62f, w);
            g.pagoda(-.46f, .12f, .46f, .8f, .58f, .34f, .12f, mk(g, 0x5a6a72, Pat::Tile));
            g.box(-.10f, .26f, .14f, .10f, .30f, .46f, l);
            for (f32 x : {-.48f, .48f}) {
                g.box(x - .05f, .05f, .08f, x + .05f, .15f, .36f, s);
                g.box(x - .07f, .03f, .36f, x + .07f, .17f, .46f, l);
                g.pagoda(x - .12f, -.01f, x + .12f, .22f, .46f, .10f, .04f, s);
            }
        } break;
        case Prop::Lantern: {
            M s = mk(g, 0x9a9c98, Pat::Rock), l = lit(0xffd98a, 1);
            g.box(-.17f, -.15f, 0, .17f, .15f, .07f, s);
            g.cyl(0, 0, .07f, .40f, .06f, s);
            g.box(-.14f, -.12f, .40f, .14f, .12f, .46f, s);
            g.box(-.09f, -.08f, .46f, .09f, .08f, .62f, l);
            for (f32 x : {-.11f, .08f}) g.box(x, -.10f, .46f, x + .03f, .10f, .62f, s);
            g.pagoda(-.21f, -.19f, .21f, .19f, .60f, .14f, .06f, s);
            g.ell(0, 0, .77f, .04f, .04f, .05f, s);
        } break;
        case Prop::Hydrant: {
            M c = mk(g, 0xd8372c, Pat::Plain, 1, .04f, 0, 0, .4f), m = met();
            g.cyl(0, 0, 0, .05f, .11f, c);
            g.cyl(0, 0, .05f, .30f, .08f, c);
            g.cyl(0, 0, .28f, .32f, .10f, c);
            g.dome(0, 0, .32f, .085f, .085f, .08f, c);
            g.beam({-.13f, 0, .21f}, {.13f, 0, .21f}, .035f, m);
            g.ell(0, -.08f, .19f, .05f, .04f, .05f, m);
        } break;
        case Prop::Vending: {
            M c = mk(g, 0xd8372c, Pat::Plain, 1, .02f, 0, 0, .3f), w = lit(0xeaf6ff, 2), k = dk();
            g.rbox(-.24f, -.16f, 0, .24f, .16f, .86f, .03f, c);
            g.box(-.20f, -.19f, .40f, .20f, -.15f, .80f, w);
            u32 cs[4] = {0x3a8ae0, 0x4ab04a, 0xf0a030, 0xe04a6a};
            for (int j = 0; j < 3; j++)
                for (int i = 0; i < 5; i++)
                    g.box(-.17f + (f32)i * .072f, -.21f, .45f + (f32)j * .12f, -.125f + (f32)i * .072f, -.18f, .54f + (f32)j * .12f,
                        mk(g, cs[(i + j) % 4]));
            g.box(-.16f, -.19f, .10f, .10f, -.14f, .20f, k);
            g.box(.13f, -.19f, .24f, .19f, -.14f, .34f, k);
        } break;
        case Prop::Billboard: {
            M m = met(), t = team(), l = lit(0xfff0c8, 2), w = mk(g, 0xf4f2ec), c1 = mk(g, 0xf0a030), c2 = mk(g, 0x3a9ae0);
            for (f32 x : {-.70f, .62f}) g.box(x, 0, 0, x + .08f, .08f, .95f, m);
            g.box(-.98f, -.03f, .85f, .98f, .05f, 1.95f, m);
            g.box(-.92f, -.07f, .91f, .92f, -.01f, 1.89f, t);
            g.fill({-.92f, -.09f, .91f}, {.92f, -.06f, 1.89f}, [&](vec3 q) {
                f32 d = std::hypot(q.x + .45f, (q.z - 1.38f));
                if (q.y < -.085f) return -1;
                if (d < .28f) return d < .17f ? (int)c1 : (int)w;
                if (q.x > 0 && std::fabs(q.z - 1.58f) < .07f && q.x < .75f) return (int)w;
                if (q.x > 0 && std::fabs(q.z - 1.36f) < .04f && q.x < .60f) return (int)w;
                if (q.z < 1.08f) return (int)c2;
                return -1;
            });
            for (f32 x : {-.6f, 0.f, .6f}) {
                g.beam({x, 0, 1.95f}, {x, -.24f, 2.05f}, .015f, m);
                g.box(x - .07f, -.29f, 2.0f, x + .07f, -.20f, 2.05f, l);
            }
        } break;
        case Prop::TrafficLight: {
            M k = dk(), m = met();
            g.box(-.03f, 0, 0, .03f, .06f, 1.35f, m);
            g.box(-.42f, .01f, 1.26f, .03f, .05f, 1.31f, m);
            g.rbox(-.52f, -.05f, 1.14f, -.14f, .05f, 1.32f, .03f, k);
            M c[3] = {lit(0x4af08a, 1), mk(g, 0x7a6a2a), mk(g, 0x7a2a2a)};
            for (int i = 0; i < 3; i++) g.ell(-.45f + (f32)i * .12f, -.06f, 1.23f, .045f, .025f, .045f, c[i]);
            g.rbox(-.07f, -.06f, .70f, .07f, .02f, .98f, .02f, k);
            g.ell(0, -.07f, .90f, .04f, .02f, .04f, mk(g, 0x7a2a2a));
            g.ell(0, -.07f, .78f, .04f, .02f, .04f, c[0]);
        } break;
        case Prop::BusStop: {
            M m = met(), gl = mk(g, 0xa8d4e6, Pat::Plain, 1, .02f, 0, 0, .7f), t = team(), l = lit(0xeaf6ff, 2), w = wd();
            for (f32 x : {-.66f, .60f})
                for (f32 y : {-.18f, .24f}) g.box(x, y, 0, x + .05f, y + .05f, 1.12f, m);
            g.box(-.62f, .25f, .22f, .62f, .28f, 1.02f, gl);
            g.box(-.74f, -.32f, 1.10f, .74f, .36f, 1.18f, t);
            g.box(-.60f, -.24f, 1.07f, .60f, -.18f, 1.10f, l);
            g.box(-.44f, .06f, .24f, .30f, .20f, .29f, w);
            g.box(-.40f, .10f, 0, -.36f, .16f, .24f, m);
            g.box(.22f, .10f, 0, .26f, .16f, .24f, m);
            g.box(.60f, -.20f, .25f, .64f, .24f, 1.0f, l);
            g.box(.82f, -.22f, 0, .86f, -.18f, 1.05f, m);
            g.cyl(.84f, -.20f, .86f, 1.08f, .12f, t);
        } break;
        case Prop::HoloSign: {
            M m = met(), l = lit(0x7af0ff, 1), l2 = lit(0xff8af0, 1);
            g.cyl(0, 0, 0, .12f, .28f, m, .20f);
            g.ring(0, 0, .11f, .15f, .19f, .05f, l);
            g.fill({-.6f, -.05f, .4f}, {.6f, .05f, 1.7f}, [&](vec3 q) {
                if (std::fabs(q.y) > .5f / g.R + .008f) return -1;
                f32 z = q.z - 1.05f, d = std::hypot(q.x, z);
                if (std::fabs(d - .50f) < .035f) return (int)l;
                if (std::fabs(d - .40f) < .018f && std::sin(std::atan2(z, q.x) * 8) > 0) return (int)l2;
                f32 st = std::cos(5 * std::atan2(z, q.x) - PI * .5f) * .07f + .20f;
                return d < st ? (int)l2 : (fract(q.z * 14) < .22f && d < .36f ? (int)l : -1);
            });
        } break;
        case Prop::Kiosk: {
            M sh = mk(g, 0xe9ecef, Pat::Panel, 1, .02f, 0, 0, .4f), l = lit(0x7af0ff, 1), t = team(),
              gl = mk(g, 0x5f87a8, Pat::Window, 1, .02f, art::CODE_EMIS);
            g.prism(0, 0, 0, .42f, .58f, 8, sh, -1, PI / 8);
            g.prism(0, 0, .42f, .92f, .50f, 8, gl, -1, PI / 8);
            g.prism(0, 0, .92f, 1.02f, .74f, 8, t, -1, PI / 8);
            g.prism(0, 0, 1.02f, 1.24f, .55f, 8, sh, .2f, PI / 8);
            g.torus(0, 0, .90f, .72f, .03f, l);
            g.box(-.34f, -.66f, .36f, .34f, -.48f, .42f, sh);
            g.box(-.20f, -.72f, 1.05f, .20f, -.66f, 1.22f, l);
        } break;
        case Prop::Anvil: {
            M w = wdD(), m = mk(g, 0x4e545c, Pat::Metal), h = lit(0xff9a3a, 1);
            g.cyl(0, 0, 0, .20f, .19f, w);
            g.box(-.10f, -.07f, .20f, .10f, .07f, .28f, m);
            g.box(-.20f, -.10f, .28f, .20f, .10f, .38f, m);
            g.beam({.18f, 0, .33f}, {.34f, 0, .35f}, .05f, m, .012f);
            g.box(-.10f, -.03f, .38f, .10f, .03f, .405f, h);
        } break;
        case Prop::Dummy: {
            M s = mk(g, 0xd8b552, Pat::Thatch), w = wdD(), t = team(), rd = mk(g, 0xd4452f);
            g.beam({0, 0, 0}, {0, 0, .9f}, .04f, w);
            g.beam({-.34f, 0, .64f}, {.34f, 0, .64f}, .035f, w);
            g.cyl(0, 0, .26f, .76f, .17f, s, .19f);
            g.ring(0, 0, .36f, .41f, .20f, .05f, w);
            g.ell(0, 0, .90f, .12f, .12f, .13f, s);
            g.fill({-.15f, -.24f, .40f}, {.15f, -.1f, .72f}, [&](vec3 q) {
                f32 d = std::hypot(q.x, q.z - .56f);
                return d < .12f && q.y > -.215f && q.y < -.15f ? (int)(d < .04f ? rd : (d < .08f ? s : rd)) : -1;
            });
            g.cyl(0, 0, .98f, 1.08f, .13f, t, .04f);
        } break;
        case Prop::Cannon: {
            M m = mk(g, 0x40464e, Pat::Metal), w = wd(), d = wdD();
            g.beam({.30f, 0, .24f}, {-.10f, 0, .30f}, .11f, m, .13f);
            g.beam({.30f, 0, .24f}, {.46f, 0, .22f}, .09f, m, .10f);
            g.beam({.46f, 0, .22f}, {.48f, 0, .22f}, .05f, dk());
            g.ell(-.14f, 0, .31f, .06f, .06f, .06f, m);
            g.beam({-.05f, -.1f, .18f}, {-.46f, -.08f, .06f}, .04f, w);
            g.beam({-.05f, .1f, .18f}, {-.46f, .08f, .06f}, .04f, w);
            for (f32 y : {-.18f, .18f}) {
                g.torus(.06f, y, .17f, .15f, .028f, d, 1);
                for (int j = 0; j < 4; j++) {
                    f32 an = (f32)j * PI / 4;
                    g.beam({.06f - std::cos(an) * .14f, y, .17f - std::sin(an) * .14f}, {.06f + std::cos(an) * .14f, y, .17f + std::sin(an) * .14f},
                        .012f, d);
                }
            }
            for (int i = 0; i < 4; i++) g.ell(-.44f + (f32)(i % 3) * .11f + (i == 3 ? .055f : 0), .30f, i == 3 ? .15f : .06f, .055f, .055f, .055f, m);
        } break;
        case Prop::CampTent: {
            M t = team(), c = mk(g, 0xd9cdb4, Pat::Cloth), w = wdD(), k = dk();
            g.gableY(-.72f, -.55f, .72f, .60f, 0, .98f, c, .07f);
            g.gableY(-.74f, -.60f, .74f, -.50f, 0, 1.0f, t, .11f);
            g.fill({-.5f, -.52f, 0}, {.5f, .5f, .8f}, [&](vec3 q) { return q.z < .80f - std::fabs(q.x) * 1.45f && q.y > -.42f ? (int)k : -1; });
            g.gableY(-.72f, -.55f, .72f, .60f, 0, .98f, c, .07f);
            g.box(-.02f, -.60f, 0, .02f, -.56f, 1.12f, w);
            for (f32 s : {-1.f, 1.f}) g.beam({s * .5f, -.3f, .30f}, {s * .92f, -.36f, .02f}, .012f, w);
        } break;
        case Prop::Flagpole: {
            M m = met(), t = team(), s = rk(), gd = mk(g, 0xf0c24c, Pat::Metal);
            g.box(-.16f, -.14f, 0, .16f, .14f, .12f, s);
            g.cyl(0, 0, .1f, 2.3f, .025f, m);
            g.ell(0, 0, 2.33f, .05f, .05f, .05f, gd);
            g.fill({0, -.08f, 1.55f}, {.95f, .08f, 2.3f}, [&](vec3 q) {
                f32 u = q.x / .88f, y = std::sin(u * 7) * .04f, z = 1.93f + std::sin(u * 5) * .03f;
                return u > .02f && u < 1 && std::fabs(q.y - y) < .5f / g.R + .012f && std::fabs(q.z - z) < .27f
                    ? (int)(std::hypot(q.x - .42f, q.z - z) < .11f ? gd : t)
                    : -1;
            });
        } break;
        case Prop::Woodpile: {
            M w = mk(g, 0x7a5533, Pat::Bark), e = mk(g, 0xd9b27a, Pat::Noise), d = wdD();
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 5 - (j & 1); i++) {
                    f32 x = -.34f + (f32)i * .17f + (j & 1 ? .085f : 0), z = .09f + (f32)j * .145f;
                    g.beam({x, -.22f, z}, {x, .24f, z}, .078f, w);
                    g.beam({x, -.24f, z}, {x, -.215f, z}, .062f, e);
                }
            for (f32 x : {-.47f, .43f}) g.box(x, -.10f, 0, x + .05f, -.04f, .66f, d);
            g.gableX(-.56f, -.34f, .56f, .34f, .66f, .16f, d);
        } break;
        case Prop::Laundry: {
            M d = wdD(), l = mk(g, 0xe8e0d0), t = team(), w = mk(g, 0xf6f4f0, Pat::Cloth),
              c = mk(g, 0x6a9ad8, Pat::Cloth, 1, .05f, art::CODE_DYE1 + 2);
            for (f32 x : {-.72f, .68f}) {
                g.box(x, 0, 0, x + .04f, .04f, .98f, d);
                g.box(x - .10f, .01f, .90f, x + .14f, .03f, .94f, d);
            }
            g.fill({-.70f, .0f, .8f}, {.70f, .04f, 1.f}, [&](vec3 q) {
                f32 z = .90f - .06f * (1 - sq(q.x / .7f));
                return std::fabs(q.z - z) < .010f + .4f / g.R ? (int)l : -1;
            });
            M cs[5] = {w, t, c, w, t};
            for (int i = 0; i < 5; i++) {
                f32 x = -.58f + (f32)i * .25f, h = i & 1 ? .30f : .42f;
                g.box(x, .0f, .84f - h, x + .19f, .03f, .85f, cs[i]);
                if (i == 2) {
                    g.box(x - .05f, 0, .70f, x + .24f, .03f, .84f, cs[i]);
                }
            }
        } break;
        case Prop::SolarLamp: {
            M m = met(), l = lit(0xf4fbff, 1), pv = mk(g, 0x27406e, Pat::Window, 1.1f, .02f, 0, 0x9fb4cf, .8f);
            g.box(-.025f, -.025f, 0, .025f, .025f, 1.4f, m);
            g.fill({-.26f, -.2f, 1.36f}, {.26f, .2f, 1.7f}, [&](vec3 q) {
                f32 z = 1.44f + (q.y + .2f) * .55f;
                return q.z > z && q.z < z + .05f ? (int)pv : -1;
            });
            g.box(-.30f, -.03f, 1.18f, 0, .03f, 1.22f, m);
            g.box(-.32f, -.05f, 1.13f, -.12f, .05f, 1.18f, l);
        } break;
        case Prop::Bollard: {
            M m = mk(g, 0x4e545c, Pat::Metal), l = lit(0xffe08a, 1);
            for (f32 x : {-.38f, 0.f, .38f}) {
                g.cyl(x, 0, 0, .26f, .055f, m);
                g.ring(x, 0, .17f, .21f, .06f, .03f, l);
                g.dome(x, 0, .26f, .06f, .06f, .05f, m);
            }
            for (f32 x : {-.38f, 0.f})
                g.fill({x, -.02f, .05f}, {x + .38f, .02f, .3f}, [&](vec3 q) {
                    f32 z = .22f - .08f * std::sin((q.x - x) / .38f * PI);
                    return std::fabs(q.z - z) < .014f + .3f / g.R ? (int)m : -1;
                });
        } break;
        case Prop::TrashBin: {
            M m = mk(g, 0x4a7a5a, Pat::Corrug), k = dk(), y = mk(g, 0xf0e6cc);
            g.cyl(0, 0, 0, .36f, .14f, m, .17f);
            g.ring(0, 0, .34f, .39f, .18f, .04f, k);
            g.dome(0, 0, .38f, .17f, .17f, .10f, m);
            g.box(-.08f, -.19f, .40f, .08f, -.10f, .45f, k);
            g.ell(.22f, -.08f, .04f, .05f, .04f, .04f, y);
        } break;
        default: break;
    }
}

}  // namespace gb::vox
