// 樹木・小物・作物・地面素材
#include "tools/artgen/models.h"

namespace gb::vox {
void treeMore(Grid& g, art::Tree t, int var);
void propMore(Grid& g, art::Prop p);
using art::Crop;
using art::Ground;
using art::Prop;
using art::Tree;

static M leafMat(Grid& g, u32 c, bool season = true) { return g.mat(c, Pat::Leaves, 1, .07f, season ? art::CODE_LEAF : 0); }

void tree(Grid& g, Tree t, int var) {
    if (t >= Tree::Redwood) {
        treeMore(g, t, var);
        return;
    }
    Rng& r = g.rng;
    g.depthY = 0;
    f32 s = .86f + (f32)var * .11f;
    M bark = g.mat(0x76532f, Pat::Bark), barkD = g.mat(0x4d3826, Pat::Bark);
    auto trunk = [&](f32 h, f32 rad, M m) {
        f32 bend = r.range(-.10f, .10f);
        g.beam({0, 0, 0}, {bend, 0, h}, rad, m, rad * .6f);
        for (int i = 0; i < 4; i++) {
            f32 a = (f32)i * TAU / 4 + r.f();
            g.beam({std::cos(a) * rad * 1.9f, std::sin(a) * rad * 1.9f, 0}, {0, 0, rad * 2.2f}, rad * .5f, m, rad * .3f);
        }
        return bend;
    };
    auto crown = [&](f32 bx, f32 z, f32 rad, int n, M a, M b) {
        g.leaves(bx, 0, z, rad, rad * .82f, a, b);
        for (int i = 0; i < n; i++) {
            f32 an = (f32)i * TAU / (f32)n + r.f() * .6f, d = rad * r.range(.55f, .80f);
            g.leaves(bx + std::cos(an) * d, std::sin(an) * d * .85f, z + r.range(-.24f, .16f) * rad, rad * r.range(.50f, .66f),
                rad * r.range(.42f, .54f), a, b);
        }
        g.leaves(bx + r.range(-.1f, .1f), 0, z + rad * .45f, rad * .62f, rad * .50f, a, b);
    };
    switch (t) {
        case Tree::Oak: {
            M a = leafMat(g, 0x4c8a34), b = leafMat(g, 0x7ab548);
            f32 x = trunk(1.0f * s, .13f, bark);
            crown(x, 1.55f * s, .78f * s, 5, a, b);
        } break;
        case Tree::Maple: {
            M a = leafMat(g, 0xc2512a, false), b = leafMat(g, 0xeb9438, false);
            f32 x = trunk(1.0f * s, .12f, barkD);
            crown(x, 1.5f * s, .74f * s, 5, a, b);
        } break;
        case Tree::Cherry: {
            M a = leafMat(g, 0xe79ab8, false), b = leafMat(g, 0xfbd3df, false);
            f32 x = trunk(.9f * s, .12f, barkD);
            for (int i = 0; i < 3; i++) {
                f32 an = (f32)i * 2.1f;
                g.beam({x, 0, .8f * s}, {x + std::cos(an) * .5f, std::sin(an) * .35f, 1.4f * s}, .06f, barkD);
            }
            crown(x, 1.45f * s, .80f * s, 6, a, b);
        } break;
        case Tree::Birch: {
            M w = g.mat([] {
                Mat m;
                m.col = rgb(0xe8e4da);
                m.col2 = rgb(0x3a3632);
                m.pat = Pat::Bark;
                m.scale = 1;
                return m;
            }());
            M a = leafMat(g, 0x7fae3f), b = leafMat(g, 0xb4d45c);
            g.beam({0, 0, 0}, {.05f, 0, 1.7f * s}, .08f, w, .05f);
            for (f32 z = .2f; z < 1.5f * s; z += .27f) g.box(-.09f, -.10f, z, .06f, -.03f, z + .05f, barkD);
            g.leaves(.03f, 0, 1.75f * s, .50f, .85f * s, a, b);
            g.leaves(.18f, 0, 1.35f * s, .36f, .40f, a, b);
            g.leaves(-.16f, 0, 1.55f * s, .36f, .42f, a, b);
        } break;
        case Tree::Pine:
        case Tree::SnowPine: {
            M a = leafMat(g, 0x2c6244, false), b = leafMat(g, 0x4a8a58, false), sn = g.mat(0xf2f7fb, Pat::Snow);
            trunk(.7f * s, .10f, barkD);
            f32 h = 2.7f * s;
            int n = 5;
            for (int i = 0; i < n; i++) {
                f32 z = .42f * s + (f32)i * h * .165f, rad = (.74f - (f32)i * .125f) * s;
                u32 sd = r.next();
                g.fill({-rad, -rad, z - .1f}, {rad, rad, z + .85f * s}, [&](vec3 p) {
                    f32 d = std::sqrt(p.x * p.x + p.y * p.y), an = std::atan2(p.y, p.x),
                        jag = 1 + .16f * std::sin(an * 7 + (f32)i) + .10f * (vnoise(an * 5, p.z * 9, sd) - .5f);
                    f32 tt = (p.z - z) / (.78f * s), lim = rad * jag * (1 - tt);
                    f32 droop = z - .10f + d * .02f;
                    if (tt > 1 || p.z < droop || d > lim) return -1;
                    f32 k = vnoise(p.x * 11, (p.y + p.z) * 11, sd);
                    if (t == Tree::SnowPine && d < lim && d > lim - .16f * s && k > .30f) return (int)sn;
                    return k > .62f ? (int)b : (int)a;
                });
            }
        } break;
        case Tree::Palm: {
            M w = g.mat(0xa58458, Pat::Bark), a = leafMat(g, 0x4f9c3c, false), b = leafMat(g, 0x86c552, false), co = g.mat(0x7a4e2a);
            f32 bx = var & 1 ? .35f : -.35f;
            f32 h = 1.9f * s;
            vec3 pv{0, 0, 0};
            for (int i = 1; i <= 8; i++) {
                f32 q = (f32)i / 8.f;
                vec3 p{bx * q * q, 0, h * q};
                g.beam(pv, p, .09f - q * .03f, w);
                g.ring(p.x, 0, p.z - .03f, p.z + .02f, .10f, .04f, barkD);
                pv = p;
            }
            for (int i = 0; i < 9; i++) {
                f32 an = (f32)i * TAU / 9 + .2f;
                vec3 q = pv;
                for (int j = 1; j <= 6; j++) {
                    f32 u = (f32)j / 6.f;
                    vec3 p{pv.x + std::cos(an) * u * .95f, std::sin(an) * u * .85f, h + .22f * std::sin(u * 2.6f) - u * u * .55f};
                    g.beam(q, p, .09f * (1.1f - u) + .02f, i & 1 ? a : b);
                    q = p;
                }
            }
            for (int i = 0; i < 3; i++) g.ell(pv.x + std::cos((f32)i * 2.1f) * .12f, std::sin((f32)i * 2.1f) * .12f, h - .08f, .08f, .08f, .08f, co);
        } break;
        case Tree::Acacia: {
            M a = leafMat(g, 0x7d9a3c), b = leafMat(g, 0xaac25a);
            g.beam({0, 0, 0}, {.05f, 0, .8f * s}, .10f, bark, .07f);
            for (int i = 0; i < 4; i++) {
                f32 an = (f32)i * TAU / 4 + .5f;
                vec3 e{.05f + std::cos(an) * .6f, std::sin(an) * .4f, 1.45f * s + r.range(-.08f, .12f)};
                g.beam({.05f, 0, .75f * s}, e, .06f, bark, .04f);
                g.leaves(e.x, e.y, e.z + .10f, .56f * s, .20f, a, b);
            }
            g.leaves(.05f, 0, 1.68f * s, .70f * s, .20f, a, b);
        } break;
        case Tree::Jungle: {
            M a = leafMat(g, 0x2f7a35, false), b = leafMat(g, 0x5fae44, false), v = g.mat(0x5b8a3a, Pat::Leaves);
            f32 x = trunk(1.7f * s, .15f, bark);
            crown(x, 2.25f * s, .86f * s, 6, a, b);
            for (int i = 0; i < 5; i++) {
                f32 an = PI + (f32)i / 4.f * PI;
                f32 px = x + std::cos(an) * .62f, py = std::sin(an) * .5f;
                g.beam({px, py, 1.9f * s}, {px + r.range(-.05f, .05f), py, r.range(.5f, 1.1f)}, .025f, v);
            }
        } break;
        case Tree::Willow: {
            M a = leafMat(g, 0x6c8f45), b = leafMat(g, 0x93b25a);
            f32 x = trunk(1.1f * s, .15f, barkD);
            g.leaves(x, 0, 1.7f * s, .72f * s, .45f, a, b);
            for (int i = 0; i < 26; i++) {
                f32 an = r.f() * TAU, d = r.range(.45f, .85f) * s, l = r.range(.7f, 1.35f);
                vec3 p0{x + std::cos(an) * d, std::sin(an) * d * .8f, 1.65f * s};
                g.beam(p0, {p0.x + std::cos(an) * .10f, p0.y, p0.z - l}, .045f, r.chance(.4f) ? b : a, .02f);
            }
        } break;
        case Tree::Dead: {
            f32 x = trunk(1.0f * s, .11f, barkD);
            for (int i = 0; i < 6; i++) {
                f32 an = r.f() * TAU, z = r.range(.6f, 1.0f) * s;
                vec3 e{x + std::cos(an) * .5f, std::sin(an) * .3f, z + r.range(.4f, .8f)};
                g.beam({x * z, 0, z}, e, .05f, barkD, .025f);
                g.beam(e, {e.x + std::cos(an + .7f) * .25f, e.y, e.z + .25f}, .025f, barkD, .012f);
            }
        } break;
        case Tree::Cactus: {
            M c = g.mat(0x4f8f4a, Pat::Stripe, .35f, .05f), f = g.mat(0xf06a9a, Pat::Plain);
            g.mats[c].col2 = rgb(0x3b743c);
            f32 h = 1.2f * s;
            g.beam({0, 0, 0}, {0, 0, h}, .17f, c, .15f);
            if (var != 1) {
                g.beam({.1f, 0, h * .40f}, {.42f, 0, h * .46f}, .10f, c);
                g.beam({.42f, 0, h * .46f}, {.44f, 0, h * .85f}, .10f, c);
            }
            if (var != 2) {
                g.beam({-.1f, 0, h * .55f}, {-.38f, 0, h * .60f}, .09f, c);
                g.beam({-.38f, 0, h * .60f}, {-.40f, 0, h * .95f}, .09f, c);
            }
            g.ell(0, -.03f, h + .14f, .08f, .08f, .06f, f);
        } break;
        case Tree::Shroom: {
            u32 caps[4] = {0xd8493c, 0x8a5fd0, 0xe0a040, 0x4fa8c0};
            M st = g.mat(0xe9dcc4, Pat::Noise), cp = g.mat(caps[var], Pat::Noise, 1.3f), dt = g.mat(0xfff4e0, Pat::Plain),
              gl = g.mat(0xc9b89a, Pat::Stripe, .25f);
            f32 h = 1.25f * s;
            g.cyl(0, 0, 0, h, .20f, st, .14f);
            g.cyl(0, 0, h - .08f, h, .62f * s, gl);
            g.dome(0, 0, h, .80f * s, .74f * s, .58f * s, cp);
            for (int i = 0; i < 9; i++) {
                f32 an = (f32)i * 2.4f, q = std::sqrt(((f32)i + .5f) / 9.f);
                f32 x = std::cos(an) * q * .72f * s, y = std::sin(an) * q * .66f * s;
                g.ell(x, y, h + .58f * s * std::sqrt(tmax(0.f, 1 - q * q * .82f)), .09f, .09f, .06f, dt);
            }
        } break;
        case Tree::Crystal: {
            u32 cs[4] = {0x6fd8f0, 0xb08af5, 0x7af0c0, 0xf59ad8};
            M c = g.mat([&] {
                Mat m;
                m.col = rgb(cs[var]);
                m.pat = Pat::Crystal;
                m.scale = .7f;
                m.code = art::CODE_EMIS | 6;
                return m;
            }());
            M rk = g.mat(0x6d7488, Pat::Rock);
            g.blob(0, 0, 0, .5f, .4f, .25f, .2f, rk);
            for (int i = 0; i < 6; i++) {
                f32 an = (f32)i * TAU / 6 + r.f() * .5f, l = i == 0 ? 1.9f * s : r.range(.7f, 1.35f) * s, tl = i == 0 ? .05f : r.range(.30f, .55f);
                vec3 b0{std::cos(an) * (i ? .22f : 0.f), std::sin(an) * (i ? .16f : 0.f), 0},
                    d = normalize(vec3{std::cos(an) * tl, std::sin(an) * tl, 1});
                g.beam(b0, b0 + d * (l * .78f), .15f, c, .13f);
                g.beam(b0 + d * (l * .78f), b0 + d * l, .13f, c, .01f);
            }
        } break;
        case Tree::Candy: {
            u32 cs[4] = {0xf27aa5, 0x7ac8f2, 0xf2c84a, 0x9ae07a};
            M st = g.mat(0xfaf3ec, Pat::Stripe, .5f), c = g.mat(cs[var], Pat::Plain, 1, .04f), w = g.mat(0xfffafa, Pat::Plain);
            g.mats[st].col2 = rgb(0xe85a6a);
            g.beam({0, 0, 0}, {0, 0, 1.1f * s}, .09f, st);
            g.fill({-.75f, -.35f, .8f * s}, {.75f, .35f, 2.4f * s}, [&](vec3 p) {
                f32 dx = p.x, dz = p.z - 1.6f * s, d = std::sqrt(dx * dx + dz * dz);
                if (d > .68f * s || std::fabs(p.y) > .20f) return -1;
                f32 sw = fract(std::atan2(dz, dx) / TAU * 1.f + d * 2.1f);
                return sw < .5f ? (int)c : (int)w;
            });
        } break;
        case Tree::Ember: {
            M a = g.mat(0xff7a2e, Pat::Leaves, 1, .08f, art::CODE_EMIS | 5), b = g.mat(0xb03420, Pat::Leaves, 1, .08f),
              k = g.mat(0x2e2320, Pat::Bark);
            f32 x = trunk(1.0f * s, .13f, k);
            for (int i = 0; i < 4; i++) {
                f32 an = (f32)i * 1.6f;
                g.beam({x, 0, .8f * s}, {x + std::cos(an) * .5f, std::sin(an) * .35f, 1.5f * s}, .06f, k, .03f);
                g.leaves(x + std::cos(an) * .52f, std::sin(an) * .35f, 1.6f * s, .36f, .30f, b, a);
            }
            g.leaves(x, 0, 1.75f * s, .42f, .36f, b, a);
        } break;
        case Tree::Blight: {
            M k = g.mat(0x4a3858, Pat::Bark), a = g.mat(0x7c4a9a, Pat::Leaves), e = g.mat(0xc6ff5a, Pat::Plain, 1, 0, art::CODE_EMIS | 4);
            f32 x = trunk(1.1f * s, .15f, k);
            for (int i = 0; i < 6; i++) {
                f32 an = (f32)i * 1.1f;
                vec3 q{x + std::cos(an) * .55f, std::sin(an) * .35f, r.range(1.1f, 1.8f) * s};
                g.beam({x, 0, .7f * s}, q, .06f, k, .03f);
                g.blob(q.x, q.y, q.z, .20f, .18f, .20f, .25f, a);
                g.ell(q.x, q.y - .15f, q.z, .06f, .06f, .06f, e);
            }
        } break;
        case Tree::Bamboo: {
            M c = g.mat(0x7fae4a, Pat::Noise), n = g.mat(0x5f8a35, Pat::Plain), a = leafMat(g, 0x86bd4e, false), b = leafMat(g, 0xb2d873, false);
            for (int i = 0; i < 7; i++) {
                f32 x = r.range(-.45f, .45f), y = r.range(-.25f, .30f), h = r.range(1.7f, 2.6f) * s, bn = r.range(-.12f, .12f);
                g.beam({x, y, 0}, {x + bn, y, h}, .055f, c);
                for (f32 z = .25f; z < h; z += .30f) g.cyl(x + bn * z / h, y, z, z + .035f, .07f, n);
                g.leaves(x + bn, y, h - .05f, .28f, .22f, a, b);
                g.leaves(x + bn + .1f, y, h * .72f, .20f, .13f, a, b);
            }
        } break;
        case Tree::Gear: {
            M m = g.mat(0x8f9aa3, Pat::Metal), c = g.mat(0xc98344, Pat::Metal), e = g.mat(0x7df0ff, Pat::Plain, 1, 0, art::CODE_EMIS | 3);
            g.beam({0, 0, 0}, {0, 0, 1.3f * s}, .11f, m);
            g.ring(0, 0, .3f, .4f, .15f, .06f, c);
            g.ring(0, 0, .8f, .9f, .15f, .06f, c);
            for (int i = 0; i < 4; i++) {
                f32 z = (1.0f + (f32)i * .28f) * s, rad = (.62f - (f32)i * .11f) * s;
                g.fill({-rad * 1.2f, -rad * 1.2f, z}, {rad * 1.2f, rad * 1.2f, z + .10f}, [&](vec3 p) {
                    f32 d = std::sqrt(p.x * p.x + p.y * p.y);
                    f32 q = rad * (std::sin(std::atan2(p.y, p.x) * 10 + (f32)i) > 0 ? 1.12f : .96f);
                    return p.z >= z && p.z < z + .10f && d < q ? (int)(i & 1 ? c : m) : -1;
                });
            }
            g.ell(0, 0, 2.05f * s, .16f, .16f, .16f, e);
        } break;
        case Tree::Star: {
            M k = g.mat(0x56608f, Pat::Bark), a = g.mat(0x4a5fc0, Pat::Leaves), b = g.mat(0x8fb2ff, Pat::Leaves, 1, .05f, art::CODE_EMIS | 6),
              st = g.mat(0xfff6b0, Pat::Plain, 1, 0, art::CODE_EMIS | 1);
            f32 x = trunk(1.0f * s, .12f, k);
            crown(x, 1.55f * s, .74f * s, 5, a, b);
            for (int i = 0; i < 12; i++) {
                f32 an = r.f() * TAU, q = r.range(.3f, 1.f) * .85f * s;
                g.ell(x + std::cos(an) * q, std::sin(an) * q * .8f - .1f, 1.6f * s + r.range(-.4f, .7f), .05f, .05f, .05f, st);
            }
        } break;
        default: break;
    }
}

void prop(Grid& g, Prop p) {
    Rng& r = g.rng;
    g.depthY = 0;
    M rk = g.mat(0x8b8d90, Pat::Rock), rkD = g.mat(0x66686e, Pat::Rock), wd = g.mat(0x8a6238, Pat::PlankH), wdD = g.mat(0x5a3d24, Pat::Bark),
      a = leafMat(g, 0x55903a), b = leafMat(g, 0x86bd50), met = g.mat(0x8f979f, Pat::Metal), dark = g.mat(0x2c2f36, Pat::Plain),
      wht = g.mat(0xf3efe4, Pat::Noise);
    M lit = g.mat(0xffd98a, Pat::Plain, 1, 0, art::CODE_EMIS | 2), team = g.mat(0xc9c5bd, Pat::Cloth, 1, .05f, art::CODE_TEAM0 + 62);
    auto flower = [&](u32 c) {
        M f = g.mat(c, Pat::Plain, 1, .08f), y = g.mat(0xf6dc6a, Pat::Plain);
        for (int i = 0; i < 5; i++) {
            f32 x = r.range(-.32f, .32f), yy = r.range(-.2f, .25f), h = r.range(.16f, .30f);
            g.beam({x, yy, 0}, {x, yy, h}, .015f, a);
            g.ell(x, yy, h, .075f, .07f, .045f, f);
            g.ell(x, yy - .02f, h + .04f, .03f, .03f, .03f, y);
        }
    };
    auto ore = [&](u32 c, bool em, Pat pt = Pat::Metal) {
        M o = g.mat([&] {
            Mat m;
            m.col = rgb(c);
            m.pat = pt;
            m.scale = .5f;
            m.var = .08f;
            m.code = em ? art::CODE_EMIS | 5 : 0;
            m.gloss = .5f;
            return m;
        }());
        g.blob(-.05f, .1f, .05f, .56f, .42f, .52f, .22f, rk);
        g.blob(.34f, -.05f, 0, .28f, .24f, .28f, .25f, rkD);
        for (int i = 0; i < 9; i++) {
            f32 an = PI + r.f() * PI, e = r.range(.1f, .5f);
            vec3 q{-.05f + std::cos(an) * .50f, .1f + std::sin(an) * .38f, e};
            g.ell(q.x * .86f, q.y * .86f, q.z, r.range(.07f, .13f), .10f, r.range(.07f, .12f), o);
        }
        g.ell(.05f, .0f, .54f, .13f, .12f, .10f, o);
    };
    switch (p) {
        case Prop::BerryBush:
        case Prop::BerryBushRipe: {
            g.leaves(0, 0, .30f, .46f, .34f, a, b);
            g.leaves(.24f, .05f, .24f, .30f, .26f, a, b);
            if (p == Prop::BerryBushRipe) {
                M be = g.mat(0xd83a55, Pat::Plain, 1, .08f);
                for (int i = 0; i < 14; i++) {
                    f32 an = PI + r.f() * PI;
                    g.ell(std::cos(an) * r.range(.2f, .46f), std::sin(an) * .30f, r.range(.18f, .56f), .05f, .05f, .05f, be);
                }
            }
        } break;
        case Prop::Bush:
            g.leaves(0, 0, .28f, .42f, .32f, a, b);
            g.leaves(-.22f, .06f, .22f, .28f, .24f, a, b);
            break;
        case Prop::FlowerRed: flower(0xe04a3a); break;
        case Prop::FlowerYellow: flower(0xf5c63a); break;
        case Prop::FlowerBlue: flower(0x5a86e8); break;
        case Prop::FlowerWhite: flower(0xf6f4f0); break;
        case Prop::GrassTuft:
        case Prop::TallGrass: {
            f32 h = p == Prop::TallGrass ? .62f : .30f;
            int n = p == Prop::TallGrass ? 18 : 9;
            for (int i = 0; i < n; i++) {
                f32 x = r.range(-.35f, .35f), y = r.range(-.2f, .2f), l = r.range(.6f, 1.f) * h;
                g.beam({x, y, 0}, {x + r.range(-.10f, .10f), y, l}, .022f, r.chance(.4f) ? b : a, .008f);
            }
        } break;
        case Prop::Fern:
            for (int i = 0; i < 8; i++) {
                f32 an = (f32)i * TAU / 8;
                vec3 q{0, 0, .05f};
                for (int j = 1; j < 5; j++) {
                    f32 u = (f32)j / 4.f;
                    vec3 e{std::cos(an) * u * .42f, std::sin(an) * u * .32f, .05f + .34f * std::sin(u * 2.4f)};
                    g.beam(q, e, .05f * (1.2f - u), i & 1 ? a : b);
                    q = e;
                }
            }
            break;
        case Prop::Reed: {
            M h = g.mat(0x7a5230, Pat::Plain);
            for (int i = 0; i < 8; i++) {
                f32 x = r.range(-.32f, .32f), y = r.range(-.15f, .2f), l = r.range(.6f, 1.05f);
                g.beam({x, y, 0}, {x + r.range(-.06f, .06f), y, l}, .02f, a);
                if (i & 1) g.beam({x, y, l - .05f}, {x, y, l + .14f}, .045f, h);
            }
        } break;
        case Prop::LilyPad: {
            M l = g.mat(0x4f9a4a, Pat::Leaves, 2), f = g.mat(0xf7b8d4, Pat::Plain);
            for (int i = 0; i < 3; i++) {
                f32 x = (f32)(i - 1) * .30f, y = i & 1 ? .16f : -.10f;
                g.cyl(x, y, 0, .04f, .20f, l);
            }
            g.ell(0, .16f, .09f, .09f, .09f, .06f, f);
        } break;
        case Prop::MushroomSmall: {
            M c = g.mat(0xd9573f, Pat::Noise), s = g.mat(0xf0e4cc, Pat::Plain);
            for (int i = 0; i < 3; i++) {
                f32 x = (f32)(i - 1) * .24f, y = i & 1 ? .08f : -.06f, h = .16f + (f32)i * .06f;
                g.cyl(x, y, 0, h, .045f, s);
                g.dome(x, y, h - .02f, .13f, .12f, .11f, c);
                g.ell(x - .04f, y - .06f, h + .06f, .025f, .025f, .02f, s);
            }
        } break;
        case Prop::Boulder0: g.blob(0, 0, .06f, .50f, .40f, .46f, .20f, rk); break;
        case Prop::Boulder1:
            g.blob(-.12f, .05f, .04f, .40f, .34f, .62f, .22f, rk);
            g.blob(.30f, -.05f, 0, .26f, .22f, .26f, .2f, rkD);
            break;
        case Prop::Boulder2:
            for (int i = 0; i < 5; i++)
                g.blob(r.range(-.4f, .4f), r.range(-.2f, .25f), 0, r.range(.14f, .24f), .18f, r.range(.12f, .24f), .2f, i & 1 ? rk : rkD);
            break;
        case Prop::IceRock: {
            M ic = g.mat([] {
                Mat m;
                m.col = rgb(0xbfe6f7);
                m.pat = Pat::Crystal;
                m.gloss = .8f;
                return m;
            }());
            for (int i = 0; i < 4; i++) {
                f32 x = (f32)(i - 1) * .22f - .1f, l = i == 1 ? .95f : r.range(.35f, .65f);
                g.beam({x, r.range(-.1f, .15f), 0}, {x + r.range(-.12f, .12f), 0, l}, .16f, ic, .02f);
            }
        } break;
        case Prop::Bones: {
            for (int i = 0; i < 4; i++) {
                f32 x = -.25f + (f32)i * .16f;
                g.torus(x, 0, .02f, .20f, .03f, wht, 0);
            }
            g.ell(.42f, -.02f, .13f, .13f, .12f, .12f, wht);
            g.ell(.46f, -.12f, .15f, .03f, .04f, .035f, dark);
            g.beam({-.35f, 0, .18f}, {.35f, 0, .18f}, .03f, wht);
        } break;
        case Prop::Stump:
            g.cyl(0, 0, 0, .22f, .20f, wdD, .17f);
            g.cyl(0, 0, .20f, .24f, .15f, g.mat(0xc9a26a, Pat::Noise));
            break;
        case Prop::Log: g.beam({-.42f, 0, .13f}, {.42f, .08f, .13f}, .13f, wdD); break;
        case Prop::OreStone: ore(0xb9bcc0, false, Pat::Rock); break;
        case Prop::OreCopper: ore(0xd07a46, false); break;
        case Prop::OreIron: ore(0xc9ad98, false); break;
        case Prop::OreCoal: ore(0x26282d, false, Pat::Rock); break;
        case Prop::OreGold: ore(0xf5c542, false); break;
        case Prop::OreGem: ore(0xe0457a, false, Pat::Crystal); break;
        case Prop::OreMythril: ore(0x62e6e0, true, Pat::Crystal); break;
        case Prop::OreUranium: ore(0x9df542, true, Pat::Crystal); break;
        case Prop::CrystalShard: {
            M c = g.mat([] {
                Mat m;
                m.col = rgb(0x9ae6ff);
                m.pat = Pat::Crystal;
                m.scale = .6f;
                m.code = art::CODE_EMIS | 5;
                return m;
            }());
            for (int i = 0; i < 5; i++) {
                f32 an = (f32)i * 1.25f;
                g.beam({std::cos(an) * .16f, std::sin(an) * .1f, 0}, {std::cos(an) * .34f, std::sin(an) * .18f, r.range(.3f, .75f)}, .08f, c, .01f);
            }
        } break;
        case Prop::Obsidian: {
            M o = g.mat([] {
                Mat m;
                m.col = rgb(0x2a2433);
                m.pat = Pat::Crystal;
                m.gloss = .9f;
                return m;
            }());
            g.blob(0, 0, .05f, .44f, .34f, .5f, .26f, o);
            g.beam({.2f, 0, .1f}, {.34f, -.05f, .78f}, .12f, o, .02f);
        } break;
        case Prop::Rubble0:
        case Prop::Rubble1:
        case Prop::Rubble2: {
            M m = p == Prop::Rubble0 ? wd : (p == Prop::Rubble1 ? rk : g.mat(0xa8a8a6, Pat::Concrete));
            for (int i = 0; i < 16; i++) {
                f32 x = r.range(-1.5f, 1.5f), y = r.range(.3f, 3.2f), s = r.range(.14f, .40f);
                if (p == Prop::Rubble0)
                    g.beam({x, y, .08f}, {x + r.range(-.7f, .7f), y + r.range(-.4f, .4f), r.range(.08f, .7f)}, .07f, i & 1 ? wdD : m);
                else
                    g.blob(x, y, 0, s, s * .8f, s, .3f, i & 1 ? rkD : m);
            }
            if (p != Prop::Rubble0) {
                g.box(-1.5f, 2.6f, 0, -.6f, 2.9f, 1.0f, m);
                g.box(-1.5f, 1.5f, 0, -1.25f, 2.9f, .6f, m);
            }
            if (p == Prop::Rubble2)
                for (int i = 0; i < 5; i++) {
                    f32 x = r.range(-1.3f, 1.3f);
                    g.beam({x, 2.6f, .2f}, {x + r.range(-.3f, .3f), 2.4f, r.range(.8f, 1.6f)}, .03f, met);
                }
        } break;
        case Prop::RubbleBig: {
            M c = g.mat(0xa2a29f, Pat::Concrete);
            for (int i = 0; i < 40; i++)
                g.blob(
                    r.range(-3.6f, 3.6f), r.range(.8f, 7.6f), 0, r.range(.2f, .8f), r.range(.2f, .6f), r.range(.2f, .8f), .3f, i % 3 == 0 ? rkD : c);
            // 立ったまま残った壁: 上はぎざぎざに折れ、窓の穴があき、レンガの芯が見える
            M br = g.mat(0x9a5a48, Pat::Brick), in = g.mat(0xc8beb0, Pat::Noise);
            const u32 sd = (u32)r.below(9999);
            auto wall = [&](f32 x0, f32 x1, f32 y0, f32 h, u32 k) {
                g.fill({x0, y0, 0}, {x1, y0 + .42f, h + .5f}, [&](vec3 q) {
                    const f32 u = (q.x - x0) / (x1 - x0),
                              t = h * (.55f + .45f * std::sin(u * 2.6f + (f32)(k % 7))) + .50f * (vnoise(q.x * 3.1f, (f32)k, sd) - .5f)
                        + .22f * (vnoise(q.x * 9.f, (f32)k, sd + 7) - .5f);
                    if (q.z > t) return -1;
                    const f32 cx = std::fabs(fract((q.x - x0) / 1.15f) - .5f) * 1.15f;
                    if (cx < .26f && q.z > .62f && q.z < 1.32f) return -1;
                    const f32 e = vnoise(q.x * 2.3f, q.z * 2.3f, sd + k);
                    if (q.y < y0 + .10f) return e > .60f || q.z > t - .16f ? (int)br : (int)c;
                    return q.y > y0 + .32f ? (int)in : (int)br;
                });
            };
            wall(-3.4f, -.9f, 5.6f, 2.3f, 3);
            wall(.9f, 3.3f, 6.2f, 1.9f, 5);
            for (int i = 0; i < 10; i++) {
                f32 x = r.range(-3, 3);
                g.beam({x, 5, .3f}, {x + r.range(-.5f, .5f), 4.8f, r.range(1.0f, 2.4f)}, .04f, met);
            }
        } break;
        case Prop::Grave:
            g.rbox(-.17f, -.05f, 0, .17f, .07f, .48f, .06f, rk);
            g.box(-.03f, -.08f, .20f, .03f, -.04f, .42f, rkD);
            g.box(-.09f, -.08f, .31f, .09f, -.04f, .36f, rkD);
            g.box(-.22f, -.35f, 0, .22f, 0, .05f, g.mat(0x6e5238, Pat::Noise));
            break;
        case Prop::Campfire: {
            for (int i = 0; i < 7; i++) {
                f32 an = (f32)i * TAU / 7;
                g.ell(std::cos(an) * .28f, std::sin(an) * .24f, .06f, .08f, .08f, .08f, rkD);
            }
            g.beam({-.2f, 0, .04f}, {.12f, 0, .24f}, .05f, wdD);
            g.beam({.2f, 0, .04f}, {-.12f, 0, .24f}, .05f, wdD);
            M f1 = g.mat(0xff8a2a, Pat::Plain, 1, .05f, art::CODE_EMIS | 1), f2 = g.mat(0xffe07a, Pat::Plain, 1, .05f, art::CODE_EMIS | 1);
            g.cyl(0, 0, .1f, .62f, .16f, f1, .02f);
            g.cyl(.02f, -.05f, .1f, .38f, .10f, f2, .02f);
        } break;
        case Prop::Crate:
            g.box(-.24f, -.2f, 0, .24f, .2f, .44f, wd);
            g.box(-.26f, -.23f, 0, -.17f, .1f, .44f, wdD);
            g.box(.17f, -.23f, 0, .26f, .1f, .44f, wdD);
            g.box(-.26f, -.23f, .38f, .26f, .22f, .47f, wdD);
            break;
        case Prop::Barrel:
            g.cyl(0, 0, 0, .24f, .17f, wd, .21f);
            g.cyl(0, 0, .24f, .48f, .21f, wd, .17f);
            g.ring(0, 0, .10f, .15f, .21f, .05f, met);
            g.ring(0, 0, .34f, .39f, .21f, .05f, met);
            break;
        case Prop::HayBale: {
            M h = g.mat(0xd8b552, Pat::Thatch);
            g.rbox(-.40f, -.22f, 0, .40f, .22f, .40f, .06f, h);
            g.box(-.22f, -.24f, 0, -.17f, .24f, .42f, wdD);
            g.box(.17f, -.24f, 0, .22f, .24f, .42f, wdD);
        } break;
        case Prop::Scarecrow: {
            M st = g.mat(0xd8b552, Pat::Thatch);
            g.beam({0, 0, 0}, {0, 0, 1.0f}, .04f, wdD);
            g.beam({-.38f, 0, .72f}, {.38f, 0, .72f}, .04f, wdD);
            g.box(-.20f, -.10f, .42f, .20f, .10f, .80f, team);
            g.ell(0, 0, .98f, .13f, .12f, .13f, st);
            g.cyl(0, 0, 1.05f, 1.09f, .24f, wd);
            g.cyl(0, 0, 1.08f, 1.24f, .13f, wd, .08f);
        } break;
        case Prop::Lamp0:
            g.box(-.03f, -.03f, 0, .03f, .03f, 1.0f, dark);
            g.box(-.09f, -.09f, .98f, .09f, .09f, 1.18f, lit);
            g.box(-.11f, -.11f, 1.18f, .11f, .11f, 1.24f, dark);
            break;
        case Prop::Lamp1:
            g.box(-.03f, -.03f, 0, .03f, .03f, 1.3f, met);
            g.box(-.28f, -.04f, 1.26f, .04f, .04f, 1.33f, met);
            g.box(-.28f, -.05f, 1.20f, -.08f, .05f, 1.27f, lit);
            break;
        case Prop::Lamp2: {
            M n = g.mat(0x8ef0ff, Pat::Plain, 1, 0, art::CODE_EMIS | 1);
            g.box(-.03f, -.03f, 0, .03f, .03f, 1.2f, wht);
            g.torus(0, 0, 1.32f, .16f, .04f, n, 1);
        } break;
        case Prop::Banner:
            g.box(-.03f, -.02f, 0, .03f, .04f, 1.5f, wdD);
            g.box(-.26f, -.05f, 1.38f, .26f, 0, 1.44f, wdD);
            g.box(-.21f, -.06f, .62f, .21f, 0, 1.38f, team);
            break;
        case Prop::Bench:
            g.box(-.32f, -.10f, .16f, .32f, .10f, .22f, wd);
            g.box(-.32f, .08f, .22f, .32f, .13f, .42f, wd);
            for (f32 x : {-.26f, .20f}) g.box(x, -.08f, 0, x + .06f, .10f, .16f, dark);
            break;
        case Prop::Well: {
            M wt = g.mat(0x4db4e0, Pat::Plain);
            g.cyl(0, 0, 0, .38f, .42f, rk);
            g.cyl(0, 0, .30f, .40f, .31f, wt);
            for (f32 x : {-.38f, .38f}) g.box(x - .04f, -.04f, 0, x + .04f, .04f, 1.0f, wdD);
            g.gableX(-.52f, -.38f, .52f, .38f, .95f, .34f, wd);
            g.beam({0, 0, .5f}, {0, 0, .95f}, .02f, dark);
            g.cyl(0, 0, .46f, .62f, .10f, wd);
        } break;
        case Prop::Scaffold:
        case Prop::ScaffoldBig: {
            f32 w = p == Prop::Scaffold ? 1.75f : 3.8f, d0 = .5f, h = p == Prop::Scaffold ? 2.4f : 4.4f;
            int n = p == Prop::Scaffold ? 3 : 6;
            for (int i = 0; i <= n; i++) {
                f32 x = lerp(-w, w, (f32)i / (f32)n);
                g.box(x - .04f, d0, 0, x + .04f, d0 + .08f, h, wdD);
            }
            for (f32 z = .75f; z < h; z += .8f) {
                g.box(-w, d0 - .10f, z, w, d0 + .16f, z + .06f, wd);
            }
            for (int i = 0; i < n; i++) {
                f32 x = lerp(-w, w, (f32)i / (f32)n), x2 = lerp(-w, w, (f32)(i + 1) / (f32)n);
                g.beam({x, d0, (i & 1) ? .75f : 0.f}, {x2, d0, (i & 1) ? 1.55f : .75f}, .025f, wdD);
            }
        } break;
        case Prop::Coral0: {
            M c = g.mat(0xf07a6a, Pat::Noise);
            for (int i = 0; i < 7; i++) {
                f32 an = (f32)i * .9f;
                g.beam({0, 0, 0}, {std::cos(an) * .3f, std::sin(an) * .2f, r.range(.25f, .55f)}, .05f, c, .035f);
            }
        } break;
        case Prop::Coral1: {
            M c = g.mat(0xc98af0, Pat::Noise);
            for (int i = 0; i < 4; i++) g.dome((f32)(i - 1) * .2f - .1f, (f32)(i & 1) * .16f, 0, .18f, .16f, r.range(.12f, .30f), c);
        } break;
        case Prop::Kelp: {
            M c = g.mat(0x3f7d4a, Pat::Leaves);
            for (int i = 0; i < 5; i++) {
                f32 x = r.range(-.25f, .25f);
                vec3 q{x, 0, 0};
                for (int j = 1; j < 6; j++) {
                    vec3 e{x + std::sin((f32)j * 1.2f + (f32)i) * .08f, 0, (f32)j * .13f};
                    g.beam(q, e, .035f, c);
                    q = e;
                }
            }
        } break;
        case Prop::SeaRock:
            g.blob(0, 0, 0, .55f, .42f, .38f, .28f, rkD);
            g.blob(-.34f, .1f, 0, .26f, .22f, .5f, .3f, rkD);
            break;
        case Prop::Volcano: {
            M l = g.mat([] {
                Mat m;
                m.col = rgb(0xffa030);
                m.col2 = rgb(0x5a1c10);
                m.pat = Pat::Lava;
                m.code = art::CODE_EMIS | 1;
                return m;
            }()),
              v = g.mat(0x55484a, Pat::Rock);
            u32 sd = r.next();
            g.fill({-3.4f, .2f, 0}, {3.4f, 7.0f, 3.2f}, [&](vec3 q) {
                f32 d = std::sqrt(sq(q.x) + sq(q.y - 3.6f)), an = std::atan2(q.y - 3.6f, q.x);
                f32 h = 3.1f * std::pow(tmax(0.f, 1 - d / (3.3f + .35f * std::sin(an * 5) + .5f * vnoise(an * 3, 0, sd))), .75f);
                if (d < .85f) h = tmin(h, 2.0f);
                if (q.z > h) return -1;
                if (d < .85f && q.z > 1.9f) return (int)l;
                f32 rr = std::fabs(std::sin(an * 2.5f + d * .8f));
                return rr < .09f && h - q.z < .12f && d > .6f ? (int)l : (int)v;
            });
            g.depthY = .4f;
        } break;
        case Prop::Geyser: {
            M w = g.mat(0xbfe9ff, Pat::Plain);
            g.cyl(0, 0, 0, .22f, .55f, rk, .28f);
            g.cyl(0, 0, .15f, .24f, .20f, w);
        } break;
        case Prop::Nest: {
            M h = g.mat(0xa87f42, Pat::Thatch), e = g.mat(0xf2ead6, Pat::Plain);
            g.torus(0, 0, .12f, .32f, .12f, h);
            for (int i = 0; i < 3; i++) g.ell((f32)(i - 1) * .13f, (f32)(i & 1) * .08f, .16f, .08f, .08f, .11f, e);
        } break;
        case Prop::Hive: {
            M h = g.mat(0xe0a83a, Pat::Stripe, .4f);
            for (int i = 0; i < 5; i++) {
                f32 z = (f32)i * .13f;
                g.cyl(0, 0, z, z + .11f, .34f * std::sin(.8f + (f32)i * .45f), h);
            }
            g.ell(0, -.30f, .2f, .07f, .05f, .07f, dark);
        } break;
        case Prop::Monolith: {
            M s = g.mat(0x3b3f55, Pat::Block), e = g.mat(0x8ad0ff, Pat::Plain, 1, 0, art::CODE_EMIS | 1);
            g.fill({-.5f, -.3f, 0}, {.5f, .3f, 2.6f}, [&](vec3 q) {
                f32 t = q.z / 2.6f;
                return std::fabs(q.x) < .42f - t * .16f && std::fabs(q.y) < .26f - t * .1f ? (int)s : -1;
            });
            for (int i = 0; i < 4; i++)
                g.box(-.12f + (f32)(i & 1) * .08f, -.30f, .5f + (f32)i * .45f, .08f + (f32)(i & 1) * .08f, -.12f, .56f + (f32)i * .45f, e);
        } break;
        case Prop::Portal: {
            M v = g.mat([] {
                Mat m;
                m.col = rgb(0xa86aff);
                m.pat = Pat::Crystal;
                m.scale = .6f;
                m.code = art::CODE_EMIS | 1;
                return m;
            }());
            g.torus(0, 0, .95f, .75f, .15f, rkD, 1);
            g.fill({-.7f, -.05f, .3f}, {.7f, .05f, 1.7f}, [&](vec3 q) { return sq(q.x) + sq(q.z - .95f) < .44f ? (int)v : -1; });
        } break;
        case Prop::Totem: {
            M c1 = g.mat(0xc2512a, Pat::PlankH), c2 = g.mat(0x2f8f86, Pat::PlankH), y = g.mat(0xf0c24c, Pat::Plain);
            for (int i = 0; i < 3; i++) {
                f32 z = (f32)i * .55f;
                g.rbox(-.26f, -.22f, z, .26f, .22f, z + .55f, .06f, i == 1 ? c2 : (i ? wd : c1));
                g.box(-.17f, -.25f, z + .30f, -.05f, -.2f, z + .40f, y);
                g.box(.05f, -.25f, z + .30f, .17f, -.2f, z + .40f, y);
                g.box(-.12f, -.25f, z + .12f, .12f, -.2f, z + .19f, dark);
            }
            g.beam({-.25f, 0, 1.4f}, {-.62f, 0, 1.62f}, .07f, c2, .03f);
            g.beam({.25f, 0, 1.4f}, {.62f, 0, 1.62f}, .07f, c2, .03f);
        } break;
        case Prop::Tornado0: {
            M w = g.mat(0xb9bec4, Pat::Cloth);
            u32 sd = r.next();
            g.fill({-1.6f, -1.2f, 0}, {1.6f, 1.2f, 4.5f}, [&](vec3 q) {
                f32 t = q.z / 4.4f, rr = .14f + 1.25f * t * t + .15f * t, cx = std::sin(q.z * 1.9f) * .18f;
                f32 d = std::sqrt(sq(q.x - cx) + sq(q.y));
                f32 an = std::atan2(q.y, q.x - cx);
                return t < 1 && std::fabs(d - rr) < .12f + .1f * t && vnoise(an * 2 + q.z * 3.5f, q.z * 2, sd) > .34f ? (int)w : -1;
            });
        } break;
        case Prop::Meteor: {
            M l = g.mat([] {
                Mat m;
                m.col = rgb(0xffb040);
                m.col2 = rgb(0x4a2a20);
                m.pat = Pat::Lava;
                m.scale = .6f;
                m.code = art::CODE_EMIS | 1;
                return m;
            }());
            g.blob(0, 0, .75f, .66f, .60f, .66f, .22f, l);
        } break;
        default: propMore(g, p); break;
    }
}

void crop(Grid& g, Crop c, int st) {
    Rng& r = g.rng;
    g.depthY = 0;
    f32 k = ((f32)st + 1) / 4.f;
    M gr = g.mat(0x7fb54a, Pat::Plain, 1, .1f), gd = g.mat(0xe6bf4c, Pat::Plain, 1, .1f), ri = g.mat(0xd9c25a, Pat::Plain, 1, .1f),
      co = g.mat(0xf5cf3e, Pat::Plain, 1, .08f);
    if (c == Crop::Wheat || c == Crop::Rice) {
        for (int i = 0; i < 22; i++) {
            f32 x = r.range(-.46f, .46f), y = r.range(.05f, .95f), h = (.18f + .62f * k) * r.range(.85f, 1.1f);
            M m = st == 3 ? (c == Crop::Wheat ? gd : ri) : gr;
            g.beam({x, y, 0}, {x + r.range(-.05f, .05f), y, h}, .02f, st == 3 ? gd : gr);
            if (st >= 2) g.beam({x, y, h - .05f}, {x + (c == Crop::Rice ? .08f : .02f), y, h + (c == Crop::Rice ? .02f : .14f)}, .04f, m);
        }
    } else if (c == Crop::Corn) {
        for (int i = 0; i < 6; i++) {
            f32 x = -.33f + (f32)(i % 3) * .33f, y = .25f + (f32)(i / 3) * .5f, h = .25f + 1.0f * k;
            g.beam({x, y, 0}, {x, y, h}, .03f, gr);
            for (int j = 0; j < 4; j++) {
                f32 z = h * (.25f + (f32)j * .2f), s = j & 1 ? 1.f : -1.f;
                g.beam({x, y, z}, {x + s * .17f * k, y - .04f, z + .10f}, .035f, gr, .01f);
            }
            if (st == 3) {
                g.beam({x + .06f, y - .05f, h * .55f}, {x + .09f, y - .06f, h * .75f}, .055f, co);
                g.beam({x, y, h}, {x, y, h + .1f}, .03f, gd);
            }
        }
    } else {
        u32 vc[3] = {0xe8743a, 0xd8403a, 0x9a5fb0};
        for (int i = 0; i < 6; i++) {
            f32 x = -.33f + (f32)(i % 3) * .33f, y = .25f + (f32)(i / 3) * .5f;
            g.leaves(x, y, .08f + .10f * k, .07f + .13f * k, .06f + .12f * k, leafMat(g, 0x4f9a3c, false), leafMat(g, 0x86c552, false));
            if (st == 3) {
                M v = g.mat(vc[i % 3], Pat::Plain);
                g.ell(x + .03f, y - .12f, .10f, .10f, .09f, .10f, v);
            }
        }
    }
}

}  // namespace gb::vox
