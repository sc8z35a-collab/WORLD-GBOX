// 公共施設 (17 種 x 4 時代) と世界遺産
#include "tools/artgen/parts.h"

namespace gb::vox {
using art::Civic;
using art::Wonder;

static M glassWall(Kit& k, f32 scale = 1.f) {
    Mat m;
    m.col = rgb(k.s.glass);
    m.col2 = rgb(k.s.modern2) * .8f;
    m.pat = Pat::Glass;
    m.scale = scale;
    m.code = art::CODE_EMIS;
    m.var = .02f;
    return k.g.mat(m);
}
static M shellMat(Kit& k) {
    Mat m;
    m.col = rgb(k.s.modern);
    m.col2 = rgb(k.s.modern2);
    m.pat = Pat::Panel;
    m.scale = 1.5f;
    m.var = .02f;
    m.gloss = .5f;
    return k.g.mat(m);
}
static M wallOf(Kit& k, int tier) {
    if (tier == 0) return k.race == 2 ? k.stone : (k.race == 7 ? k.brick : (k.race == 4 || k.race == 6 ? k.plaster : k.wood));
    if (tier == 1) return k.race == 1 || k.race == 4 || k.race == 6 ? k.plaster : k.stone;
    if (tier == 2) return k.race == 1 || k.race == 6 ? k.plaster : k.brick;
    return k.modern;
}
// 様式に合う屋根 (公共用)
static void roofOn(Kit& k, f32 x0, f32 y0, f32 x1, f32 y1, f32 z, f32 h, bool front = false, M gw = 0) {
    Grid& g = k.g;
    f32 o = .20f, cx = (x0 + x1) * .5f, cy = (y0 + y1) * .5f;
    switch (k.s.roofShape) {
        case 1: g.pagoda(x0 - .3f, y0 - .3f, x1 + .3f, y1 + .25f, z, h, .30f, k.roof); break;
        case 2:
            g.hip(x0 - o, y0 - o, x1 + o, y1 + o, z, h * .7f, tmin(x1 - x0, y1 - y0) * .32f, k.roof);
            g.box(x0 - o, y0 - o - .02f, z - .08f, x1 + o, y1 + o, z + .05f, k.metal);
            break;
        case 3:
            g.hip(x0 - o, y0 - o, x1 + o, y1 + o, z, h * 1.2f, tmin(x1 - x0, y1 - y0) * .46f, k.roof);
            g.beam({cx, cy, z + h}, {cx, cy, z + h * 1.6f}, .06f, k.bone, .02f);
            break;
        case 4:
            for (int i = 0; i < 3; i++) {
                f32 t = (f32)i * .28f;
                g.box(x0 + t, y0 + t, z + (f32)i * h * .25f, x1 - t, y1 - t, z + (f32)(i + 1) * h * .25f, i == 1 ? k.roof : k.plaster);
                g.box(x0 + t - .03f, y0 + t - .03f, z + (f32)(i + 1) * h * .25f - .06f, x1 - t + .03f, y0 + t + .02f, z + (f32)(i + 1) * h * .25f,
                    k.accent);
            }
            break;
        case 5:
            g.pagoda(x0 - .4f, y0 - .4f, x1 + .4f, y1 + .3f, z, h, .38f, k.roof);
            g.box(cx - (x1 - x0) * .3f, cy - .08f, z + h * .92f, cx + (x1 - x0) * .3f, cy + .08f, z + h * 1.06f, k.accent);
            break;
        case 6:
            g.dome(cx, cy, z, (x1 - x0) * .5f + .1f, (y1 - y0) * .5f + .1f, h * 1.05f, k.roof);
            g.ell(cx, cy, z + h * 1.08f, .12f, .12f, .12f, k.gold);
            break;
        case 7:
            g.box(x0 - .1f, y0 - .1f, z, x1 + .1f, y1 + .1f, z + .18f, k.roof);
            g.dome(cx, cy, z + .15f, (x1 - x0) * .24f, (y1 - y0) * .26f, h * .5f, k.glass);
            break;
        default:
            if (front) {
                g.gableY(x0, y0, x1, y1, z, h * .92f, gw ? gw : k.plaster);
                g.gableY(x0 - o, y0 - o, x1 + o, y1 + o, z - .08f, h + .08f, k.roof, .20f);
            } else
                g.gableX(x0 - o, y0 - o, x1 + o, y1 + o, z - .08f, h, k.roof);
    }
}
static void windowsRow(Kit& k, f32 x0, f32 x1, f32 y, f32 z, int n, f32 w, f32 h) {
    for (int i = 0; i < n; i++) window(k, n == 1 ? (x0 + x1) * .5f : lerp(x0, x1, (f32)i / (f32)(n - 1)), y, z, w, h);
}
static void clockFace(Kit& k, f32 x, f32 y, f32 z, f32 r) {
    M face = k.g.mat(0xfdf6da, Pat::Plain, 1, .01f, art::CODE_EMIS | 4);
    k.g.fill({x - r, y - .08f, z - r}, {x + r, y, z + r}, [&](vec3 p) {
        f32 d = std::sqrt(sq(p.x - x) + sq(p.z - z));
        if (p.y < y - .07f || p.y > y || d > r) return -1;
        if (d > r * .82f) return (int)k.gold;
        bool hand = (std::fabs(p.x - x) < .022f && p.z > z && p.z < z + r * .65f) || (std::fabs(p.z - z) < .022f && p.x > x && p.x < x + r * .5f);
        return hand ? (int)k.dark : (int)face;
    });
}

// ---------------------------------------------------------------- 政庁 (9x9)
static void hall(Kit& k, int t) {
    Grid& g = k.g;
    if (t == 0) {  // 広場の大屋敷と焚き火
        M w = wallOf(k, 0);
        g.box(-2.4f, 4.0f, 0, 2.4f, 7.2f, .2f, k.stoneD);
        g.box(-2.2f, 4.2f, .1f, 2.2f, 7.0f, 1.55f, w);
        for (f32 x = -2.2f; x < 2.3f; x += .88f) g.box(x - .07f, 4.12f, .1f, x + .07f, 4.26f, 1.6f, k.woodD);
        roofOn(k, -2.4f, 4.0f, 2.4f, 7.2f, 1.5f, 1.9f);
        door(k, 0, 4.2f, .16f, .84f, 1.12f, 0);
        window(k, -1.4f, 4.2f, .55f, .44f, .44f);
        window(k, 1.4f, 4.2f, .55f, .44f, .44f);
        campfire(k, 0, 1.7f, 2.1f);
        for (int i = 0; i < 5; i++) {
            f32 a = PI * .1f + (f32)i * .2f * PI * 1.0f + PI;
            log(k, std::cos(a) * 1.5f, 1.8f + std::sin(a) * .95f, .7f);
        }
        for (f32 x : {-3.2f, 3.2f}) {
            banner(k, x, 2.6f, .6f, 1.5f);
            g.box(x - .05f, 2.6f, 0, x + .05f, 2.7f, 2.2f, k.woodD);
            crate(k, x * .95f, 4.6f, 0, .5f);
            barrel(k, x * .78f, 4.0f, 0, 1.2f);
        }
        for (f32 x : {-3.4f, 3.4f}) smallTree(k, x, 6.4f, 2.0f);
        return;
    }
    if (t == 1) {  // 城
        M w = k.race == 1 || k.race == 6 ? k.plaster : k.stone;
        g.box(-3.7f, 1.4f, 0, 3.7f, 2.0f, 1.5f, w);
        battlement(k, -3.7f, 3.7f, 1.46f, 1.5f, w);
        g.box(-3.7f, 2.0f, 0, -3.1f, 7.6f, 1.5f, w);
        g.box(3.1f, 2.0f, 0, 3.7f, 7.6f, 1.5f, w);
        g.box(-.75f, 1.05f, 0, .75f, 2.2f, 2.1f, w);
        battlement(k, -.75f, .75f, 1.1f, 2.1f, w);
        door(k, 0, 1.05f, .05f, .84f, 1.22f, 1);
        g.box(-2.3f, 3.6f, 0, 2.3f, 7.4f, 3.1f, w);
        battlement(k, -2.3f, 2.3f, 3.66f, 3.1f, w);
        windowsRow(k, -1.6f, 1.6f, 3.6f, 1.9f, 4, .34f, .62f);
        g.box(-1.3f, 4.4f, 3.0f, 1.3f, 6.8f, 4.5f, w);
        roofOn(k, -1.3f, 4.4f, 1.3f, 6.8f, 4.5f, 1.5f);
        windowsRow(k, -.7f, .7f, 4.4f, 3.5f, 2, .32f, .56f);
        for (f32 x : {-3.4f, 3.4f})
            for (f32 y : {1.7f, 7.3f}) {
                g.cyl(x, y, 0, 2.9f, .62f, w);
                g.cyl(x, y, 2.9f, 3.05f, .74f, k.stoneD);
                g.cyl(x, y, 3.05f, 4.4f, .74f, k.roof, .04f);
                if (y < 3) {
                    window(k, x, y - .60f, 1.7f, .22f, .5f);
                }
            }
        for (f32 x : {-2.4f, 2.4f}) {
            g.cyl(x, 4.0f, 0, 4.3f, .55f, w);
            g.cyl(x, 4.0f, 4.3f, 5.8f, .68f, k.roof, .04f);
            flag(k, x, 4.0f, 5.6f, 1.1f);
        }
        flag(k, 0, 5.6f, 5.9f, 1.5f);
        banner(k, -1.0f, 3.58f, 1.3f, 1.4f);
        banner(k, 1.0f, 3.58f, 1.3f, 1.4f);
        for (f32 x : {-1.8f, 1.8f}) shrub(k, x, .9f, .3f);
        return;
    }
    if (t == 2) {  // 時計塔のある市庁舎
        M w = k.race == 1 || k.race == 6 || k.race == 4 ? k.plaster : k.brick;
        steps(k, -1.8f, 1.8f, 1.0f, 2.0f, .45f, 4, k.stone);
        g.box(-3.6f, 2.2f, 0, 3.6f, 6.4f, .45f, k.stoneD);
        g.box(-3.5f, 2.3f, .4f, 3.5f, 6.3f, 3.3f, w);
        for (int f = 0; f < 2; f++) {
            windowsRow(k, -3.05f, -1.75f, 2.3f, .85f + (f32)f * 1.2f, 3, .36f, .70f);
            windowsRow(k, 1.75f, 3.05f, 2.3f, .85f + (f32)f * 1.2f, 3, .36f, .70f);
        }
        g.box(-3.6f, 2.2f, 1.8f, 3.6f, 2.36f, 1.92f, k.stone);
        g.box(-3.65f, 2.15f, 3.25f, 3.65f, 6.4f, 3.42f, k.stone);
        g.hip(-3.6f, 2.2f, 3.6f, 6.4f, 3.4f, 1.0f, 1.2f, k.roof);
        g.box(-1.4f, 1.9f, .4f, 1.4f, 2.6f, 3.0f, k.stone);
        for (f32 x : {-1.15f, -.4f, .4f, 1.15f}) column(k, x, 1.82f, .45f, 2.3f, .14f, k.white);
        g.gableY(-1.55f, 1.62f, 1.55f, 2.8f, 2.8f, .75f, k.white);
        door(k, 0, 1.9f, .45f, .7f, 1.2f, 2);
        g.box(-.62f, 3.2f, 3.2f, .62f, 4.5f, 6.4f, w);
        clockFace(k, 0, 3.2f, 5.7f, .46f);
        g.box(-.72f, 3.1f, 6.35f, .72f, 4.6f, 6.55f, k.stone);
        g.prism(0, 3.85f, 6.5f, 8.1f, .95f, 4, k.roof, .04f, PI / 4);
        flag(k, 0, 3.85f, 7.9f, 1.2f);
        for (f32 x : {-3.0f, 3.0f}) {
            lampPost(k, x, .9f, 1);
            planter(k, x * .8f, 1.4f);
        }
        flag(k, -2.6f, 2.5f, 3.4f, 1.3f);
        flag(k, 2.4f, 2.5f, 3.4f, 1.3f);
        return;
    }
    // 未来政庁
    M gl = glassWall(k, 1.1f), sh = shellMat(k);
    g.cyl(0, 4.5f, 0, .35f, 4.1f, k.concrete);
    g.ring(0, 4.5f, .30f, .42f, 4.0f, .12f, k.neon);
    g.cyl(0, 4.5f, .35f, 2.0f, 3.1f, sh);
    g.ring(0, 4.5f, .7f, 1.6f, 3.14f, .1f, gl);
    g.cyl(0, 4.5f, 2.0f, 2.2f, 3.35f, k.white);
    g.prism(0, 4.5f, 2.2f, 8.4f, 1.7f, 6, gl, .95f, PI / 6);
    for (int i = 0; i < 6; i++) {
        f32 a = PI / 6 + (f32)i * TAU / 6;
        g.beam({std::cos(a) * 1.75f, 4.5f + std::sin(a) * 1.75f, 2.2f}, {std::cos(a) * 1.0f, 4.5f + std::sin(a) * 1.0f, 8.5f}, .10f, sh);
    }
    g.torus(0, 4.5f, 5.2f, 2.3f, .16f, sh);
    g.torus(0, 4.5f, 5.36f, 2.3f, .06f, k.neon);
    g.cyl(0, 4.5f, 8.4f, 8.7f, 1.3f, k.white, 1.1f);
    raceCrown(k, 0, 4.5f, 8.7f, 1.0f);
    g.beam({0, 4.5f, 8.8f}, {0, 4.5f, 11.0f}, .06f, k.neonW, .02f);
    for (f32 x : {-3.2f, 3.2f}) {
        flag(k, x, 1.4f, .3f, 1.8f);
        g.leaves(x * .8f, 1.6f, .7f, .4f, .4f, k.green, k.greenB);
    }
    steps(k, -1.0f, 1.0f, .4f, 1.5f, .35f, 3, k.white);
    door(k, 0, 1.45f, .35f, .9f, 1.0f, 3);
}

// ---------------------------------------------------------------- 倉庫
static void store(Kit& k, int t) {
    Grid& g = k.g;
    M w = wallOf(k, t);
    if (t == 0) {  // 高床の穀物倉
        for (f32 x : {-1.1f, 0.f, 1.1f})
            for (f32 y : {1.3f, 2.8f}) g.box(x - .08f, y - .08f, 0, x + .08f, y + .08f, .55f, k.woodD);
        g.box(-1.4f, 1.0f, .5f, 1.4f, 3.1f, .62f, k.woodD);
        g.box(-1.2f, 1.2f, .6f, 1.2f, 2.9f, 1.5f, w);
        roofOn(k, -1.3f, 1.1f, 1.3f, 3.0f, 1.5f, 1.2f);
        door(k, 0, 1.2f, .62f, .5f, .7f, 0);
        g.beam({-.3f, .4f, 0}, {-.3f, 1.0f, .6f}, .04f, k.wood);
        g.beam({.3f, .4f, 0}, {.3f, 1.0f, .6f}, .04f, k.wood);
        hay(k, -1.5f, .7f, .9f);
        crate(k, 1.5f, .8f, 0, .42f);
    } else if (t == 1) {
        g.box(-1.6f, .9f, 0, 1.6f, 3.3f, 1.6f, w);
        roofOn(k, -1.6f, .9f, 1.6f, 3.3f, 1.6f, 1.5f, true, k.plaster);
        door(k, 0, .9f, .05f, 1.0f, 1.1f, 1);
        window(k, 0, .88f, 1.85f, .4f, .4f);
        crate(k, -1.5f, .45f, 0, .45f);
        crate(k, -1.05f, .4f, 0, .36f);
        barrel(k, 1.35f, .5f, 0, 1.2f);
        barrel(k, 1.7f, .6f, 0, 1);
    } else if (t == 2) {
        g.box(-1.8f, .7f, 0, 1.8f, 3.4f, 2.0f, k.brick);
        g.box(-1.86f, .64f, 1.9f, 1.86f, 3.46f, 2.05f, k.stone);
        for (int i = 0; i < 3; i++) g.gableY(-1.8f + (f32)i * 1.2f, .7f, -.6f + (f32)i * 1.2f, 3.4f, 2.05f, .55f, k.roofPlain);
        for (f32 x : {-.9f, .9f}) {
            g.box(x - .55f, .62f, .05f, x + .55f, .74f, 1.15f, k.metalD);
            for (f32 z = .15f; z < 1.1f; z += .16f) g.box(x - .52f, .60f, z, x + .52f, .64f, z + .05f, k.metal);
        }
        windowsRow(k, -1.3f, 1.3f, .7f, 1.4f, 4, .4f, .3f);
        crate(k, 0, .35f, 0, .5f);
        crate(k, .1f, .35f, .5f, .36f);
    } else {
        M sh = shellMat(k), gl = glassWall(k);
        g.rbox(-1.85f, .6f, 0, 1.85f, 3.5f, 2.3f, .35f, sh);
        g.box(-1.5f, .55f, .3f, 1.5f, .70f, 1.0f, gl);
        g.box(-1.9f, .56f, 1.4f, 1.9f, .64f, 1.52f, k.neon);
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 2; j++)
                g.box(-1.5f + (f32)i * 1.05f, 1.3f + (f32)j * .9f, 2.3f, -.6f + (f32)i * 1.05f, 2.0f + (f32)j * .9f, 2.7f,
                    (i + j) & 1 ? k.accent : k.modern2);
        g.beam({1.5f, 3.0f, 2.2f}, {1.5f, 3.0f, 3.9f}, .06f, k.metal);
        g.beam({1.5f, 3.0f, 3.8f}, {-.2f, 3.0f, 3.8f}, .05f, k.accent);
    }
    banner(k, 1.25f, t == 0 ? 1.18f : (t == 1 ? .88f : .62f), .7f, .8f);
}

// ---------------------------------------------------------------- 市場
static void market(Kit& k, int t) {
    Grid& g = k.g;
    if (t <= 1) {
        int n = t == 0 ? 2 : 4;
        for (int i = 0; i < n; i++) {
            f32 x = (i & 1) ? .95f : -.95f, y = i < 2 ? .7f : 2.5f;
            for (f32 dx : {-.72f, .72f}) {
                g.box(x + dx - .04f, y - .4f, 0, x + dx + .04f, y - .32f, 1.15f, k.woodD);
                g.box(x + dx - .04f, y + .4f, 0, x + dx + .04f, y + .48f, 1.35f, k.woodD);
            }
            g.fill({x - .85f, y - .6f, 1.0f}, {x + .85f, y + .6f, 1.6f}, [&](vec3 p) {
                f32 tz = 1.12f + (p.y - y + .6f) * .28f;
                return p.z < tz + .08f && p.z >= tz ? (((int)std::floor((p.x + 9) / .22f)) & 1 ? (int)k.cloth : (int)k.white) : -1;
            });
            g.box(x - .7f, y - .35f, 0, x + .7f, y + .05f, .45f, k.wood);
            u32 cols[5] = {0xd8452f, 0xf0a030, 0x6cae3a, 0xe8d44a, 0x9a4fb0};
            for (int j = 0; j < 6; j++) {
                M f = g.mat(cols[(j + i) % 5], Pat::Plain, 1, .12f);
                g.ell(x - .55f + (f32)j * .22f, y - .15f, .52f, .10f, .12f, .10f, f);
            }
        }
        if (t == 1) {
            g.cyl(0, 1.9f, 0, .4f, .5f, k.stone);
            g.cyl(0, 1.9f, .3f, .42f, .4f, k.water);
            g.cyl(0, 1.9f, .3f, .9f, .1f, k.stoneD);
        }
        crate(k, 0, .4f, 0, .35f);
        barrel(k, 1.8f, 1.6f, 0, 1);
    } else if (t == 2) {  // 百貨店
        g.box(-1.8f, .7f, 0, 1.8f, 3.4f, 3.4f, k.race == 0 || k.race == 5 ? k.brick : k.plaster);
        for (int f = 0; f < 3; f++) {
            f32 z = .2f + (f32)f * 1.05f;
            for (int i = 0; i < 3; i++) window(k, -1.15f + (f32)i * 1.15f, .7f, z + .12f, .86f, .66f);
            g.box(-1.86f, .62f, z + .92f, 1.86f, .78f, z + 1.02f, k.stone);
        }
        awning(k, -1.75f, 1.75f, .66f, 1.12f, .45f);
        g.box(-1.95f, .55f, 3.35f, 1.95f, 3.5f, 3.6f, k.stone);
        g.dome(-1.35f, 1.2f, 3.6f, .5f, .5f, .7f, k.roof);
        g.dome(1.35f, 1.2f, 3.6f, .5f, .5f, .7f, k.roof);
        sign(k, 0, .7f, 3.55f, .55f);
        flag(k, 0, 2.4f, 3.6f, 1.2f);
    } else {  // 未来モール
        M gl = glassWall(k, 1.2f), sh = shellMat(k);
        g.cyl(0, 2.0f, 0, 2.2f, 1.85f, gl);
        g.cyl(0, 2.0f, 2.2f, 2.4f, 2.0f, k.white);
        g.dome(0, 2.0f, 2.4f, 1.6f, 1.6f, 1.2f, gl);
        for (int i = 0; i < 8; i++) {
            f32 a = (f32)i * TAU / 8 + .2f;
            g.beam({std::cos(a) * 1.9f, 2 + std::sin(a) * 1.9f, 0}, {std::cos(a) * .2f, 2 + std::sin(a) * .2f, 3.65f}, .07f, sh);
        }
        g.torus(0, 2.0f, 2.45f, 1.95f, .07f, k.neon);
        sign(k, 0, .1f, 1.3f, .5f);
        door(k, 0, .14f, .02f, .7f, .8f, 3);
    }
}

// ---------------------------------------------------------------- 工房 → 工場
static void workshop(Kit& k, int t) {
    Grid& g = k.g;
    if (t == 0) {
        for (f32 x : {-1.3f, 1.3f})
            for (f32 y : {1.0f, 2.9f}) g.box(x - .08f, y - .08f, 0, x + .08f, y + .08f, 1.3f, k.woodD);
        roofOn(k, -1.4f, .9f, 1.4f, 3.0f, 1.3f, 1.1f);
        g.box(-1.3f, 2.7f, 0, 1.3f, 2.9f, 1.3f, k.wood);
        g.cyl(.6f, 2.0f, 0, .7f, .4f, k.stone);
        campfire(k, .6f, 1.9f, 1.0f);
        g.box(-.9f, 1.3f, 0, -.4f, 1.7f, .4f, k.stoneD);
        g.box(-1.0f, 1.4f, .4f, -.3f, 1.6f, .52f, k.metalD);
        woodpile(k, -1.65f, 1.6f);
        crate(k, 1.6f, .6f, 0, .4f);
    } else if (t == 1) {
        g.box(-1.5f, 1.0f, 0, .7f, 3.2f, 1.5f, k.stone);
        roofOn(k, -1.5f, 1.0f, .7f, 3.2f, 1.5f, 1.3f);
        chimney(k, .2f, 2.6f, 1.6f, 1.9f, k.stoneD);
        for (f32 y : {1.05f, 2.9f}) g.box(1.62f, y, 0, 1.76f, y + .14f, 1.3f, k.woodD);
        g.fill({.7f, .9f, 1.2f}, {1.85f, 3.1f, 1.8f}, [&](vec3 p) {
            f32 z = 1.62f - (p.x - .7f) * .3f;
            return p.z < z && p.z > z - .12f ? (int)k.roofPlain : -1;
        });
        M hot = g.mat(0xff7a2a, Pat::Plain, 1, .05f, art::CODE_EMIS | 1);
        g.box(.85f, 1.9f, 0, 1.5f, 2.6f, .75f, k.stoneD);
        g.box(.95f, 1.86f, .25f, 1.4f, 1.95f, .55f, hot);
        g.box(.95f, 1.1f, 0, 1.2f, 1.4f, .35f, k.woodD);
        g.box(.82f, 1.15f, .35f, 1.36f, 1.35f, .48f, k.metalD);
        door(k, -.7f, 1.0f, .06f, .54f, .95f, 1);
        window(k, .15f, 1.0f, .55f, .4f, .4f);
        barrel(k, -1.7f, .8f, 0, 1.1f);
    } else if (t == 2) {
        g.box(-1.85f, .8f, 0, 1.85f, 3.4f, 2.0f, k.brick);
        for (int i = 0; i < 3; i++)
            g.fill({-1.85f + (f32)i * 1.23f, .8f, 2.0f}, {-.62f + (f32)i * 1.23f, 3.4f, 2.8f}, [&](vec3 p) {
                f32 u = (p.x - (-1.85f + (f32)i * 1.23f)) / 1.23f;
                return p.z < 2.0f + .75f * (1 - u) ? (int)(p.y < .92f ? k.brick : k.roofPlain) : -1;
            });
        windowsRow(k, -1.4f, 1.4f, .8f, .9f, 4, .5f, .7f);
        door(k, -.0f, .8f, .03f, .8f, .72f, 2);
        g.box(-1.9f, .74f, 1.92f, 1.9f, .86f, 2.04f, k.stone);
        smokestack(k, -1.3f, 2.9f, 1.8f, 2.6f, .24f);
        smokestack(k, 1.35f, 2.9f, 1.8f, 2.2f, .22f);
        g.box(1.35f, .3f, 0, 1.8f, .75f, .5f, k.metalD);
        g.beam({1.55f, .5f, .5f}, {1.55f, .9f, 1.7f}, .08f, k.metal);
        if (k.race == 7) gear(k, 0, .74f, 2.2f, .4f);
    } else {
        M sh = shellMat(k), gl = glassWall(k);
        g.box(-1.85f, .7f, 0, 1.85f, 3.4f, 1.9f, sh);
        g.box(-1.5f, .64f, .3f, 1.5f, .76f, 1.0f, gl);
        g.box(-1.88f, .66f, 1.3f, 1.88f, .72f, 1.42f, k.neon);
        for (f32 x : {-1.1f, 0.f, 1.1f}) {
            g.cyl(x, 2.3f, 1.9f, 3.2f, .40f, k.white);
            g.ring(x, 2.3f, 2.3f, 2.42f, .43f, .06f, k.neon);
            g.dome(x, 2.3f, 3.2f, .40f, .40f, .25f, k.metal);
        }
        g.beam({-1.6f, 1.2f, 1.9f}, {-1.0f, 1.2f, 2.9f}, .08f, k.accent);
        g.beam({-1.0f, 1.2f, 2.9f}, {-.2f, 1.1f, 2.6f}, .07f, k.accent);
    }
}

// ---------------------------------------------------------------- 兵舎 → 基地
static void barracks(Kit& k, int t) {
    Grid& g = k.g;
    if (t == 0) {
        for (int i = 0; i < 15; i++) {
            f32 x = -1.8f + (f32)i * .257f;
            if (std::fabs(x) < .4f) continue;
            g.cyl(x, .5f, 0, 1.0f + (i & 1 ? .08f : 0.f), .11f, k.wood);
            g.cyl(x, .5f, 1.0f, 1.28f, .11f, k.woodD, .01f);
        }
        g.box(-1.3f, 1.8f, 0, 1.3f, 3.3f, 1.0f, k.race == 3 ? k.cloth2 : k.wood);
        roofOn(k, -1.3f, 1.8f, 1.3f, 3.3f, 1.0f, 1.1f);
        door(k, 0, 1.8f, 0, .5f, .8f, 0);
        for (f32 x : {-1.3f, 1.3f}) {
            g.box(x - .03f, 1.2f, 0, x + .03f, 1.26f, .8f, k.woodD);
            g.ell(x, 1.23f, .72f, .2f, .06f, .2f, k.cloth);
        }
        flag(k, -1.75f, 2.6f, 0, 2.3f);
    } else if (t == 1) {
        g.box(-1.8f, .7f, 0, 1.8f, 3.4f, 1.9f, k.stone);
        battlement(k, -1.8f, 1.8f, .76f, 1.9f, k.stone);
        g.carve(-1.5f, 1.1f, 1.7f, 1.5f, 3.2f, 2.2f);
        g.box(-1.5f, 1.1f, 1.6f, 1.5f, 3.2f, 1.72f, k.roofPlain);
        for (f32 x : {-1.65f, 1.65f}) {
            g.box(x - .4f, .5f, 0, x + .4f, 1.4f, 2.6f, k.stone);
            battlement(k, x - .4f, x + .4f, .56f, 2.6f, k.stoneD);
            window(k, x, .5f, 1.6f, .2f, .5f);
        }
        door(k, 0, .7f, .04f, .9f, 1.15f, 1);
        banner(k, -.85f, .68f, .7f, 1.0f);
        banner(k, .85f, .68f, .7f, 1.0f);
        flag(k, 1.65f, 1.0f, 2.6f, 1.4f);
    } else if (t == 2) {
        g.box(-1.8f, 1.6f, 0, 1.8f, 3.4f, 1.5f, k.concrete);
        g.fill({-1.85f, 1.5f, 1.4f}, {1.85f, 3.5f, 2.4f}, [&](vec3 p) {
            f32 u = (p.y - 2.5f) / 1.0f;
            f32 z = 1.4f + .9f * std::sqrt(tmax(0.f, 1 - u * u));
            return p.z < z ? (int)k.roofPlain : -1;
        });
        g.box(-1.2f, 1.52f, .05f, 1.2f, 1.64f, 1.2f, k.metalD);
        g.box(-1.9f, .4f, 0, -1.2f, .55f, .4f, k.stoneD);
        g.box(1.2f, .4f, 0, 1.9f, .55f, .4f, k.stoneD);
        g.beam({-1.5f, 1.1f, 0}, {-1.5f, 1.1f, 2.6f}, .05f, k.metal);
        g.box(-1.85f, .85f, 2.5f, -1.15f, 1.4f, 2.95f, k.concrete);
        g.box(-1.75f, .82f, 2.6f, -1.25f, .9f, 2.85f, k.glass);
        flag(k, 1.5f, 1.2f, 0, 2.6f);
    } else {
        M sh = shellMat(k), gl = glassWall(k);
        g.prism(0, 2.0f, 0, 1.2f, 1.95f, 8, sh, 1.6f, PI / 8);
        g.prism(0, 2.0f, 1.2f, 2.0f, 1.3f, 8, gl, 1.2f, PI / 8);
        g.prism(0, 2.0f, 2.0f, 2.2f, 1.5f, 8, k.dark, -1, PI / 8);
        g.ring(0, 2.0f, 1.18f, 1.28f, 1.62f, .08f, k.neon);
        g.cyl(0, 2.0f, 2.2f, 2.6f, .5f, k.metal);
        g.beam({0, 2.0f, 2.6f}, {-.4f, .9f, 2.9f}, .10f, k.metalD);
        g.beam({.2f, 2.0f, 2.6f}, {.4f, .9f, 2.9f}, .10f, k.metalD);
        flag(k, 1.4f, 2.2f, 1.1f, 1.8f);
        door(k, 0, .32f, .02f, .7f, .8f, 3);
    }
}

// ---------------------------------------------------------------- 神殿
static void temple(Kit& k, int t) {
    Grid& g = k.g;
    M holy = g.mat(0xfff0b8, Pat::Plain, 1, .02f, art::CODE_EMIS | 2);
    if (t == 0) {  // 立石と祭壇
        for (int i = 0; i < 7; i++) {
            f32 a = PI * -.05f + (f32)i / 6.f * PI * 1.1f;
            f32 x = std::cos(a) * 1.55f, y = 2.0f + std::sin(a) * 1.25f;
            g.rbox(x - .18f, y - .13f, 0, x + .18f, y + .13f, 1.25f + (f32)(i % 3) * .2f, .08f, k.stone);
        }
        g.box(-.75f, 1.5f, 0, .75f, 2.2f, .45f, k.stoneD);
        g.box(-.85f, 1.42f, .45f, .85f, 2.28f, .58f, k.stone);
        campfire(k, 0, 1.85f, 1.0f);
        g.ell(0, 1.85f, 1.15f, .16f, .16f, .16f, holy);
        banner(k, -1.2f, .5f, .3f, 1.0f);
        banner(k, 1.2f, .5f, .3f, 1.0f);
    } else if (t == 1) {
        steps(k, -1.8f, 1.8f, .3f, 1.0f, .4f, 3, k.stone);
        g.box(-1.8f, .8f, 0, 1.8f, 3.5f, .4f, k.stone);
        g.box(-1.25f, 1.5f, .4f, 1.25f, 3.2f, 2.1f, k.plaster);
        for (int i = 0; i < 5; i++) column(k, -1.5f + (f32)i * .75f, 1.0f, .4f, 1.7f, .13f, k.white);
        g.box(-1.75f, .85f, 2.05f, 1.75f, 3.4f, 2.25f, k.stone);
        roofOn(k, -1.7f, .9f, 1.7f, 3.35f, 2.25f, 1.1f, true, k.white);
        door(k, 0, 1.5f, .4f, .7f, 1.2f, 0);
        g.ell(0, .72f, 2.75f, .18f, .08f, .18f, holy);
    } else if (t == 2) {  // 大聖堂
        g.box(-1.1f, .9f, 0, 1.1f, 3.6f, 3.0f, k.stone);
        g.gableY(-1.25f, .8f, 1.25f, 3.7f, 3.0f, 1.3f, k.roof);
        g.gableY(-1.1f, .78f, 1.1f, .95f, 3.0f, 1.1f, k.stone);
        g.box(-1.75f, 1.6f, 0, 1.75f, 3.4f, 1.7f, k.stone);
        for (f32 s : {-1.f, 1.f})
            g.fill({s > 0 ? 1.05f : -1.8f, 1.55f, 1.6f}, {s > 0 ? 1.8f : -1.05f, 3.45f, 2.4f}, [&](vec3 p) {
                f32 z = 2.35f - (std::fabs(p.x) - 1.05f) * .9f;
                return p.z < z ? (int)k.roof : -1;
            });
        for (f32 x : {-1.15f, 1.15f}) {
            g.box(x - .38f, .65f, 0, x + .38f, 1.4f, 4.2f, k.stone);
            g.box(x - .43f, .60f, 4.1f, x + .43f, 1.45f, 4.25f, k.stoneD);
            g.prism(x, 1.02f, 4.25f, 6.2f, .52f, 4, k.roof, .02f, PI / 4);
            window(k, x, .65f, 2.7f, .26f, .8f);
            window(k, x, .65f, 1.2f, .26f, .7f);
        }
        M rose = g.mat([&] {
            Mat m;
            m.col = {.55f, .35f, .85f};
            m.col2 = {.95f, .75f, .3f};
            m.pat = Pat::Crystal;
            m.scale = .5f;
            m.code = art::CODE_EMIS | 5;
            return m;
        }());
        g.fill({-.45f, .7f, 1.7f}, {.45f, .9f, 2.7f}, [&](vec3 p) { return sq(p.x) + sq(p.z - 2.2f) < .19f ? (int)rose : -1; });
        door(k, 0, .78f, .03f, .7f, 1.1f, 2);
        g.beam({0, .95f, 4.2f}, {0, .95f, 4.9f}, .04f, k.gold);
        g.ell(0, .95f, 4.95f, .09f, .09f, .09f, holy);
    } else {
        M sh = shellMat(k), gl = glassWall(k, 1.1f);
        g.cyl(0, 2.0f, 0, .3f, 1.9f, k.white);
        for (int i = 0; i < 8; i++) {
            f32 a = (f32)i * TAU / 8 + .39f;
            g.beam({std::cos(a) * 1.7f, 2 + std::sin(a) * 1.7f, .3f}, {std::cos(a) * .25f, 2 + std::sin(a) * .25f, 5.6f}, .16f, sh, .05f);
        }
        g.cyl(0, 2.0f, .3f, 4.6f, 1.05f, gl, .15f);
        g.ell(0, 2.0f, 6.0f, .42f, .42f, .42f, holy);
        g.torus(0, 2.0f, 6.0f, .85f, .06f, k.gold);
        g.torus(0, 2.0f, 6.0f, 1.15f, .04f, k.neonW, 1);
        door(k, 0, .7f, .3f, .7f, .9f, 3);
    }
}

// ---------------------------------------------------------------- 学び舎 → 研究所
static void school(Kit& k, int t) {
    Grid& g = k.g;
    if (t == 0) {
        for (f32 x : {-1.2f, 1.2f})
            for (f32 y : {1.0f, 2.8f}) g.box(x - .07f, y - .07f, 0, x + .07f, y + .07f, 1.3f, k.woodD);
        roofOn(k, -1.3f, .9f, 1.3f, 2.9f, 1.3f, 1.1f);
        g.box(-.6f, 2.5f, .3f, .6f, 2.6f, 1.1f, k.stoneD);
        for (int i = 0; i < 3; i++) log(k, -.7f + (f32)i * .7f, 1.4f, .5f);
        smallTree(k, 1.65f, .7f, 1.4f);
        g.box(-1.75f, .4f, 0, -1.3f, .5f, .9f, k.stone);
    } else if (t == 1) {  // 図書館
        g.box(-1.6f, .9f, 0, 1.6f, 3.3f, .3f, k.stoneD);
        g.box(-1.5f, 1.0f, .2f, 1.5f, 3.2f, 2.3f, k.stone);
        windowsRow(k, -1.1f, 1.1f, 1.0f, 1.3f, 4, .30f, .72f);
        door(k, 0, 1.0f, .3f, .6f, .85f, 1);
        roofOn(k, -1.5f, 1.0f, 1.5f, 3.2f, 2.3f, 1.3f);
        g.cyl(1.35f, 2.8f, 0, 3.8f, .48f, k.stone);
        g.dome(1.35f, 2.8f, 3.8f, .56f, .56f, .5f, k.metal);
        g.beam({1.35f, 2.6f, 4.1f}, {1.1f, 2.0f, 4.7f}, .09f, k.gold);
        shrub(k, -1.6f, .5f, .25f);
    } else if (t == 2) {  // 大学
        g.box(-1.85f, 1.1f, 0, 1.85f, 3.4f, 2.7f, k.race == 1 || k.race == 6 ? k.plaster : k.brick);
        for (int f = 0; f < 2; f++) windowsRow(k, -1.5f, 1.5f, 1.1f, .45f + (f32)f * 1.15f, 6, .3f, .66f);
        g.box(-1.92f, 1.02f, 2.6f, 1.92f, 3.45f, 2.78f, k.stone);
        g.hip(-1.85f, 1.1f, 1.85f, 3.4f, 2.76f, .7f, .8f, k.roof);
        steps(k, -.95f, .95f, .4f, .9f, .3f, 3, k.stone);
        g.box(-.9f, .8f, 0, .9f, 1.3f, 2.4f, k.stone);
        for (f32 x : {-.7f, -.25f, .25f, .7f}) column(k, x, .74f, .3f, 1.9f, .09f, k.white);
        g.gableY(-1.0f, .62f, 1.0f, 1.4f, 2.3f, .55f, k.white);
        door(k, 0, .8f, .3f, .5f, .95f, 2);
        g.box(-.35f, 2.0f, 3.3f, .35f, 2.7f, 4.4f, k.stone);
        g.dome(0, 2.35f, 4.4f, .45f, .45f, .55f, k.metal);
        clockFace(k, 0, 2.0f, 4.0f, .26f);
    } else {
        M sh = shellMat(k), gl = glassWall(k);
        g.rbox(-1.8f, .8f, 0, 1.8f, 3.4f, 1.5f, .3f, sh);
        g.box(-1.55f, .74f, .4f, 1.55f, .86f, 1.05f, gl);
        g.ell(-.55f, 2.0f, 2.35f, 1.0f, 1.0f, 1.0f, gl);
        g.torus(-.55f, 2.0f, 2.35f, 1.12f, .07f, k.neon);
        g.torus(-.55f, 2.0f, 2.35f, 1.12f, .05f, k.white, 1);
        g.cyl(1.1f, 2.5f, 1.4f, 4.2f, .34f, sh);
        g.fill({.4f, 1.6f, 3.9f}, {1.9f, 2.9f, 5.1f}, [&](vec3 p) {
            vec3 q = p - vec3{1.15f, 2.2f, 4.9f};
            f32 d = length(q);
            return d < .85f && d > .72f && q.z - q.y * .8f < -.1f ? (int)k.white : -1;
        });
        g.beam({1.15f, 2.2f, 4.2f}, {1.1f, 1.8f, 4.9f}, .04f, k.neon);
        door(k, .7f, .78f, .02f, .5f, .8f, 3);
    }
}

// ---------------------------------------------------------------- 酒場 → 娯楽
static void tavern(Kit& k, int t) {
    Grid& g = k.g;
    if (t <= 1) {
        M w = t ? k.stone : k.wood;
        f32 h = t ? 2.1f : 1.3f;
        g.box(-1.5f, .9f, 0, 1.5f, 3.2f, h, w);
        if (t) {
            g.box(-1.6f, .8f, 1.1f, 1.6f, 3.3f, 2.1f, k.plaster);
            windowsRow(k, -1.1f, 1.1f, .8f, 1.38f, 3, .42f, .46f);
        }
        roofOn(k, -1.55f, .85f, 1.55f, 3.25f, h, 1.4f);
        door(k, -.7f, .9f, .05f, .56f, .9f, t ? 1 : 0);
        window(k, .6f, .9f, .4f, .9f, .44f);
        g.beam({1.45f, .85f, 1.0f}, {1.45f, .4f, 1.0f}, .03f, k.metalD);
        g.box(1.25f, .36f, .55f, 1.65f, .44f, .95f, k.cloth);
        barrel(k, 1.5f, .55f, 0, 1);
        barrel(k, 1.1f, .5f, 0, .9f);
        g.box(-1.75f, .3f, .3f, -1.05f, .6f, .38f, k.wood);
        g.box(-1.45f, .42f, 0, -1.35f, .5f, .3f, k.woodD);
        if (k.race != 7) chimney(k, 1.0f, 2.7f, h + .3f, 1.3f, k.stoneD);
        lampPost(k, -.2f, .55f, 0);
    } else if (t == 2) {  // 劇場
        g.box(-1.75f, .8f, 0, 1.75f, 3.4f, 2.9f, k.plaster);
        g.box(-1.8f, .5f, 1.05f, 1.8f, .85f, 1.5f, k.roofPlain);
        for (int i = 0; i < 12; i++) g.ell(-1.65f + (f32)i * .3f, .49f, 1.12f, .05f, .05f, .05f, k.winLit);
        g.box(-1.3f, .46f, 1.2f, 1.3f, .52f, 1.42f, k.neonW);
        for (f32 x : {-1.2f, -.4f, .4f, 1.2f}) door(k, x, .8f, .03f, .5f, .85f, 2);
        windowsRow(k, -1.2f, 1.2f, .8f, 1.75f, 4, .4f, .75f);
        g.box(-1.85f, .72f, 2.8f, 1.85f, 3.45f, 2.98f, k.gold);
        g.dome(0, 2.2f, 2.95f, 1.2f, 1.0f, .9f, k.roof);
        g.box(-.26f, .45f, 1.5f, .26f, .62f, 3.4f, k.roofPlain);
        g.box(-.10f, .42f, 1.65f, .10f, .48f, 3.25f, k.neon);
    } else {
        M sh = shellMat(k), gl = glassWall(k);
        g.fill({-1.9f, .1f, 0}, {1.9f, 3.9f, 2.2f}, [&](vec3 p) {
            f32 d = sq(p.x / 1.85f) + sq((p.y - 2) / 1.8f);
            if (d > 1) return -1;
            f32 rim = 1.4f + .5f * std::sin(std::atan2(p.y - 2, p.x) * 2);
            return d > .55f ? (p.z < rim ? (int)(p.z > rim - .15f ? k.white : (p.z > rim * .5f && p.z < rim * .5f + .12f ? k.neon : sh)) : -1)
                            : (p.z < .5f ? (int)gl : -1);
        });
        g.torus(0, 2.0f, 2.4f, 1.3f, .06f, k.neon);
        g.beam({-1.5f, 3.2f, 1.2f}, {-1.5f, 3.2f, 3.2f}, .05f, k.metal);
        g.beam({1.5f, 3.2f, 1.2f}, {1.5f, 3.2f, 3.2f}, .05f, k.metal);
        g.box(-1.0f, 3.2f, 2.3f, 1.0f, 3.3f, 3.3f, k.neonW);
    }
}

// ---------------------------------------------------------------- 診療
static void clinic(Kit& k, int t) {
    Grid& g = k.g;
    M red = g.mat(0xe0423e, Pat::Plain, 1, .02f);
    auto cross = [&](f32 x, f32 y, f32 z, f32 s) {
        g.box(x - s, y - .06f, z - s * .33f, x + s, y, z + s * .33f, red);
        g.box(x - s * .33f, y - .06f, z - s, x + s * .33f, y, z + s, red);
    };
    if (t <= 1) {
        M w = t ? k.plaster : wallOf(k, 0);
        f32 h = t ? 1.7f : 1.15f;
        g.box(-1.3f, 1.0f, 0, 1.3f, 3.1f, h, w);
        roofOn(k, -1.35f, .95f, 1.35f, 3.15f, h, 1.25f);
        door(k, -.5f, 1.0f, .05f, .5f, .88f, t ? 1 : 0);
        window(k, .5f, 1.0f, .45f, .5f, .42f);
        g.box(.62f, .5f, 0, .68f, .56f, 1.2f, k.woodD);
        g.box(.42f, .46f, .95f, .88f, .52f, 1.4f, k.white);
        cross(.65f, .46f, 1.17f, .15f);
        garden(k, -1.8f, .3f, -.9f, .8f);
        garden(k, 1.0f, .3f, 1.85f, .8f);
    } else {
        M gl = glassWall(k), w = t == 2 ? k.white : shellMat(k);
        f32 h = t == 2 ? 3.6f : 5.0f;
        g.box(-1.8f, 1.2f, 0, 1.8f, 3.4f, h * .72f, w);
        g.box(-.75f, .7f, 0, .75f, 3.3f, h, w);
        for (f32 z = .5f; z < h * .72f - .4f; z += .78f) {
            g.box(-1.7f, 1.15f, z, -.85f, 1.25f, z + .42f, gl);
            g.box(.85f, 1.15f, z, 1.7f, 1.25f, z + .42f, gl);
        }
        for (f32 z = 1.2f; z < h - 1.0f; z += .78f) g.box(-.6f, .65f, z, .6f, .75f, z + .42f, gl);
        cross(0, .66f, h - .5f, .28f);
        g.box(-.9f, .1f, .75f, .9f, .8f, .85f, k.accent);
        door(k, 0, .7f, .03f, .7f, .65f, 3);
        helipad(k, 1.25f, 2.4f, h * .72f);
        if (t == 3) g.box(-.78f, .66f, h - 1.0f, .78f, .72f, h - .92f, k.neon);
        shrub(k, -1.4f, .6f, .25f);
        shrub(k, 1.4f, .6f, .25f);
    }
}

// ---------------------------------------------------------------- 農場
static void farm(Kit& k, int t) {
    Grid& g = k.g;
    if (t == 0) {
        g.box(-1.0f, 1.3f, 0, 1.2f, 3.1f, 1.0f, wallOf(k, 0));
        roofOn(k, -1.1f, 1.2f, 1.3f, 3.2f, 1.0f, 1.2f);
        door(k, .1f, 1.3f, 0, .6f, .8f, 0);
        hay(k, -1.4f, 1.0f, 1.1f);
        hay(k, -1.6f, 1.9f, .8f);
        fence(k, -1.9f, 1.9f, .4f, .35f);
        g.cyl(1.6f, 1.0f, 0, .28f, .24f, k.wood);
        g.cyl(1.6f, 1.0f, .2f, .3f, .18f, k.water);
    } else if (t == 1) {  // 風車
        g.prism(0, 2.2f, 0, .4f, 1.25f, 8, k.stone);
        g.prism(0, 2.2f, .3f, 3.1f, 1.1f, 8, k.plaster, .72f);
        g.cyl(0, 2.2f, 3.0f, 3.9f, .92f, k.roof, .08f);
        door(k, 0, 1.12f, .1f, .5f, .85f, 1);
        window(k, 0, 1.32f, 1.8f, .3f, .4f);
        f32 cz = 2.95f, cy = 1.12f;
        g.ell(0, cy + .1f, cz, .14f, .2f, .14f, k.woodD);
        for (int i = 0; i < 4; i++) {
            f32 a = (f32)i * PI / 2 + .42f;
            vec3 d{std::cos(a), 0, std::sin(a)}, s{-std::sin(a), 0, std::cos(a)};
            g.beam({0, cy, cz}, vec3{0, cy, cz} + d * 1.75f, .045f, k.woodD);
            g.fill({-1.9f, cy - .06f, cz - 1.9f}, {1.9f, cy + .04f, cz + 1.9f}, [&](vec3 p) {
                vec3 q = p - vec3{0, cy, cz};
                f32 u = dot(q, d), w = dot(q, s);
                return p.y > cy - .05f && p.y < cy + .03f && u > .35f && u < 1.7f && w > .02f && w < .42f
                    ? (((int)(u * 8)) & 1 ? (int)k.white : (int)k.cloth)
                    : -1;
            });
        }
        hay(k, -1.5f, .7f, 1);
        crate(k, 1.4f, .7f, 0, .4f);
    } else if (t == 2) {  // 赤い納屋とサイロ
        g.box(-1.5f, 1.0f, 0, .8f, 3.3f, 1.5f, k.brick);
        g.fill({-1.7f, .8f, 1.4f}, {1.0f, 3.5f, 3.0f}, [&](vec3 p) {
            f32 u = std::fabs(p.x + .35f);
            f32 z = u > .75f ? 2.35f - (u - .75f) * 1.7f : 2.85f - u * .66f;
            return p.z < z && p.z > z - (p.y > 1.0f && p.y < 3.3f ? 9.f : .16f) ? (int)(p.z > z - .16f ? k.roof : k.brick) : -1;
        });
        door(k, -.35f, 1.0f, .03f, .95f, 1.05f, 1);
        window(k, -.35f, .98f, 1.6f, .4f, .4f);
        for (int i = 0; i < 2; i++) {
            g.cyl(1.35f, 1.5f + (f32)i * 1.1f, 0, 2.6f, .45f, k.metal);
            g.dome(1.35f, 1.5f + (f32)i * 1.1f, 2.6f, .45f, .45f, .40f, k.metalD);
        }
        hay(k, 1.3f, .6f, .9f);
    } else {  // 垂直農園
        M gl = glassWall(k, 1.1f);
        g.box(-1.6f, .8f, 0, 1.6f, 3.3f, .5f, k.white);
        for (int i = 0; i < 5; i++) {
            f32 z = .5f + (f32)i * 1.05f;
            g.box(-1.5f, .9f, z, 1.5f, 3.2f, z + .14f, k.white);
            g.box(-1.4f, 1.6f, z + .14f, 1.4f, 3.1f, z + 1.05f, gl);
            g.box(-1.45f, .92f, z + .12f, 1.45f, 1.5f, z + .24f, k.soil);
            for (int j = 0; j < 8; j++) g.leaves(-1.25f + (f32)j * .36f, 1.2f, z + .42f, .19f, .22f, k.green, (i + j) % 3 == 0 ? k.accent : k.greenB);
            g.box(-1.5f, .88f, z + .02f, 1.5f, .92f, z + .10f, k.neon);
        }
        g.box(-1.6f, .85f, 5.7f, 1.6f, 3.3f, 5.85f, k.white);
        solar(k, -1.4f, 1.2f, 5.85f, 1.3f, 1.2f);
        solar(k, .1f, 1.2f, 5.85f, 1.3f, 1.2f);
        for (f32 x : {-1.55f, 1.47f}) g.box(x, .86f, 0, x + .08f, .96f, 5.8f, k.metal);
    }
}

// ---------------------------------------------------------------- 鉱山・製材
static void mine(Kit& k, int t) {
    Grid& g = k.g;
    M rk = g.mat(0x77706a, Pat::Rock);
    u32 oc[4] = {0xc77b46, 0xb9a08a, 0xf0c24c, 0x57d6e0};
    M ore = g.mat(oc[t], Pat::Metal, 1, .1f, t == 3 ? art::CODE_EMIS | 3 : 0);
    g.blob(0, 2.6f, .1f, 1.75f, 1.25f, 1.9f, .18f, rk);
    g.fill({-1.9f, .5f, -.1f}, {1.9f, 4, 0}, [](vec3) { return 0; });
    for (int i = 0; i < 9; i++) {
        f32 x = g.rng.range(-1.3f, 1.3f), z = g.rng.range(.2f, 1.5f);
        for (f32 y = 1.0f; y < 3.0f; y += .06f)
            if (g.topAt(x, y) > z) {
                g.ell(x, y, z, .13f, .13f, .12f, ore);
                break;
            }
    }
    M fr = t < 2 ? k.woodD : k.metalD;
    g.box(-.62f, 1.0f, 0, .62f, 2.0f, 1.12f, k.dark);
    g.box(-.72f, .92f, 0, -.56f, 1.2f, 1.2f, fr);
    g.box(.56f, .92f, 0, .72f, 1.2f, 1.2f, fr);
    g.box(-.82f, .88f, 1.12f, .82f, 1.22f, 1.30f, fr);
    g.ell(-.46f, .92f, .98f, .08f, .08f, .10f, k.winLit);
    for (f32 x : {-.26f, .22f}) g.box(x, 0, 0, x + .05f, 1.4f, .05f, k.metal);
    for (f32 y = .1f; y < 1.2f; y += .26f) g.box(-.42f, y, 0, .42f, y + .08f, .03f, k.woodD);
    g.box(-.34f, .28f, .10f, .34f, .72f, .42f, t < 2 ? k.wood : k.metal);
    g.ell(0, .5f, .44f, .28f, .20f, .14f, ore);
    if (t >= 2) {
        g.beam({1.3f, 1.4f, 0}, {1.0f, 2.0f, 3.0f}, .07f, k.metalD);
        g.beam({1.75f, 2.4f, 0}, {1.0f, 2.0f, 3.0f}, .07f, k.metalD);
        g.torus(1.0f, 1.95f, 3.0f, .30f, .05f, k.accent, 1);
    } else {
        crate(k, -1.5f, .5f, 0, .42f);
        barrel(k, 1.4f, .6f, 0, 1);
    }
    if (t == 3) {
        g.box(-1.75f, .5f, 0, -1.0f, 1.1f, .8f, k.white);
        g.box(-1.72f, .46f, .3f, -1.03f, .52f, .42f, k.neon);
    }
}
static void lumber(Kit& k, int t) {
    Grid& g = k.g;
    woodpile(k, -1.45f, 1.1f);
    woodpile(k, -1.45f, 2.0f);
    if (t <= 1) {
        for (f32 x : {-.7f, 1.4f})
            for (f32 y : {1.3f, 3.0f}) g.box(x - .08f, y - .08f, 0, x + .08f, y + .08f, 1.3f, k.woodD);
        if (t) g.box(-.7f, 2.8f, 0, 1.4f, 3.0f, 1.3f, k.wood);
        roofOn(k, -.8f, 1.2f, 1.5f, 3.1f, 1.3f, 1.1f);
        g.box(-.3f, 1.6f, 0, 1.0f, 2.1f, .4f, k.woodD);
        g.beam({-.4f, 1.85f, .52f}, {1.2f, 1.85f, .52f}, .14f, k.wood);
        g.box(.3f, .4f, 0, .7f, .8f, .28f, k.woodD);
        g.beam({.5f, .6f, .28f}, {.75f, .55f, .8f}, .03f, k.wood);
        g.box(.62f, .5f, .7f, .92f, .58f, .92f, k.metal);
    } else {
        M w = t == 2 ? k.brick : shellMat(k);
        g.box(-.8f, 1.0f, 0, 1.75f, 3.3f, 1.6f, w);
        if (t == 2)
            roofOn(k, -.8f, 1.0f, 1.75f, 3.3f, 1.6f, 1.0f);
        else {
            g.box(-.9f, .9f, 1.6f, 1.85f, 3.4f, 1.78f, k.white);
            solar(k, -.6f, 1.4f, 1.78f, 1.0f, .9f);
            solar(k, .6f, 1.4f, 1.78f, 1.0f, .9f);
            g.box(-.84f, .94f, 1.2f, 1.8f, 1.0f, 1.3f, k.neon);
        }
        g.box(-.2f, .94f, .03f, 1.2f, 1.06f, 1.0f, k.dark);
        g.fill({.1f, .5f, .2f}, {.95f, .7f, 1.1f}, [&](vec3 p) {
            f32 d = std::sqrt(sq(p.x - .5f) + sq(p.z - .55f));
            return d < .40f + (std::sin(std::atan2(p.z - .55f, p.x - .5f) * 14) > 0 ? .04f : 0.f) && p.y < .58f && p.y > .5f ? (int)k.metal : -1;
        });
        g.box(-.1f, .3f, 0, 1.1f, .85f, .3f, k.metalD);
        if (t == 2) smokestack(k, 1.4f, 2.9f, 1.6f, 1.6f, .18f);
    }
}

// ---------------------------------------------------------------- 港 (手前が水面)
static void dock(Kit& k, int t) {
    Grid& g = k.g;
    M dk = t <= 1 ? k.wood : k.concrete;
    f32 z = .22f;
    g.box(-1.9f, 0, z - .08f, 1.9f, 2.2f, z + .04f, dk);
    for (f32 x = -1.8f; x <= 1.9f; x += .72f)
        for (f32 y : {.1f, 1.1f, 2.0f}) g.cyl(x, y, 0, z + (y < .5f ? .28f : 0.f), .08f, t <= 1 ? k.woodD : k.stoneD);
    if (t == 0) {
        g.box(-1.4f, 1.6f, z, .2f, 3.2f, 1.2f, k.wood);
        roofOn(k, -1.5f, 1.5f, .3f, 3.3f, 1.2f, 1.0f);
        door(k, -.6f, 1.6f, z, .5f, .75f, 0);
        barrel(k, .8f, 1.8f, z, 1.1f);
        crate(k, 1.3f, 2.2f, z, .42f);
    } else if (t == 1) {
        g.box(-1.6f, 1.5f, z, .5f, 3.4f, 1.9f, k.stone);
        roofOn(k, -1.6f, 1.5f, .5f, 3.4f, 1.9f, 1.2f);
        door(k, -.6f, 1.5f, z, .6f, .9f, 1);
        windowsRow(k, -1.2f, .1f, 1.5f, 1.25f, 3, .28f, .4f);
        g.cyl(1.3f, 2.6f, 0, 3.0f, .45f, k.white, .34f);
        g.ring(1.3f, 2.6f, 1.2f, 1.6f, .43f, .08f, k.roofPlain);
        g.cyl(1.3f, 2.6f, 3.0f, 3.1f, .5f, k.stoneD);
        g.cyl(1.3f, 2.6f, 3.1f, 3.5f, .26f, k.winLit);
        g.cyl(1.3f, 2.6f, 3.5f, 3.9f, .42f, k.roof, .04f);
        crate(k, .9f, .8f, z, .4f);
    } else {
        M w = t == 2 ? k.brick : shellMat(k);
        g.box(-1.8f, 2.0f, z, .4f, 3.5f, 1.7f, w);
        g.box(-1.88f, 1.92f, 1.7f, .48f, 3.55f, 1.85f, t == 2 ? k.roofPlain : k.white);
        windowsRow(k, -1.4f, 0, 2.0f, .9f, 3, .4f, .4f);
        u32 cc[4] = {0xc8503c, 0x3c78b4, 0xe0a83c, 0x4c9a5c};
        for (int i = 0; i < 5; i++) {
            M c = g.mat(cc[i % 4], Pat::Stripe, .5f, .03f);
            g.mats[c].col2 = g.mats[c].col * .85f;
            g.box(.7f + (f32)(i % 2) * .62f, 2.1f + (f32)(i / 2 % 2) * .6f, z + (f32)(i / 4) * .45f, 1.25f + (f32)(i % 2) * .62f,
                2.6f + (f32)(i / 2 % 2) * .6f, z + .45f + (f32)(i / 4) * .45f, c);
        }
        for (f32 x : {-.4f, 1.0f}) {
            g.box(x - .07f, .7f, z, x + .07f, .84f, 2.6f, k.accent);
            g.box(x - .07f, 1.4f, z, x + .07f, 1.54f, 2.6f, k.accent);
        }
        g.box(-.5f, .7f, 2.5f, 1.1f, 1.54f, 2.7f, k.accent);
        g.box(.2f, -.2f, 2.7f, .4f, 2.0f, 2.85f, k.metalD);
        g.box(.28f, .1f, 1.5f, .32f, .14f, 2.7f, k.dark);
        g.box(.05f, -.02f, 1.2f, .55f, .26f, 1.5f, k.metal);
        if (t == 3) g.box(-1.84f, 1.94f, 1.4f, .44f, 2.0f, 1.5f, k.neon);
    }
}

// ---------------------------------------------------------------- 塔・発電・公園・銀行
static void watchtower(Kit& k, int t) {
    Grid& g = k.g;
    if (t == 0) {
        for (f32 x : {-.6f, .6f})
            for (f32 y : {1.4f, 2.6f}) g.beam({x * 1.35f, y, 0}, {x, y, 2.6f}, .07f, k.woodD);
        g.beam({-.75f, 1.4f, .4f}, {.65f, 1.4f, 2.2f}, .04f, k.wood);
        g.beam({.75f, 1.4f, .4f}, {-.65f, 1.4f, 2.2f}, .04f, k.wood);
        g.box(-.85f, 1.2f, 2.5f, .85f, 2.8f, 2.62f, k.wood);
        g.box(-.85f, 1.2f, 2.6f, .85f, 1.28f, 3.0f, k.wood);
        for (f32 x : {-.8f, .8f}) g.box(x - .04f, 1.22f, 2.6f, x + .04f, 1.3f, 3.6f, k.woodD);
        roofOn(k, -.9f, 1.15f, .9f, 2.85f, 3.5f, .9f);
        flag(k, 0, 2.0f, 4.2f, 1.0f);
    } else if (t == 1) {
        g.cyl(0, 2.0f, 0, 3.6f, .92f, k.stone, .80f);
        g.cyl(0, 2.0f, 3.5f, 3.8f, 1.05f, k.stoneD);
        for (int i = 0; i < 9; i++) {
            f32 a = (f32)i * TAU / 9;
            g.box(std::cos(a) * .95f - .12f, 2 + std::sin(a) * .95f - .12f, 3.8f, std::cos(a) * .95f + .12f, 2 + std::sin(a) * .95f + .12f, 4.1f,
                k.stone);
        }
        door(k, 0, 1.12f, .03f, .5f, .9f, 1);
        window(k, 0, 1.18f, 2.2f, .2f, .5f);
        g.box(-.12f, .9f, 3.95f, .12f, 1.9f, 4.2f, k.woodD);
        g.beam({-.6f, 1.2f, 4.15f}, {.6f, 1.2f, 4.15f}, .05f, k.wood);
        flag(k, 0, 2.6f, 3.8f, 1.5f);
    } else if (t == 2) {
        g.prism(0, 2.0f, 0, 1.2f, 1.5f, 8, k.concrete, 1.25f, PI / 8);
        g.prism(0, 2.0f, 1.2f, 1.4f, 1.35f, 8, k.stoneD, -1, PI / 8);
        g.dome(0, 2.0f, 1.4f, .8f, .8f, .7f, k.metalD);
        g.beam({-.2f, 1.6f, 1.8f}, {-.2f, .2f, 2.2f}, .10f, k.metal);
        g.beam({.2f, 1.6f, 1.8f}, {.2f, .2f, 2.2f}, .10f, k.metal);
        g.box(-.6f, .55f, .4f, .6f, .7f, .6f, k.dark);
        g.beam({1.2f, 2.6f, 1.2f}, {1.2f, 2.6f, 3.0f}, .05f, k.metalD);
        g.box(.9f, 2.5f, 2.9f, 1.5f, 2.7f, 3.2f, k.glass);
    } else {
        M sh = shellMat(k);
        g.prism(0, 2.0f, 0, .5f, 1.5f, 6, sh, 1.2f);
        g.cyl(0, 2.0f, .5f, 3.4f, .5f, sh, .34f);
        g.ring(0, 2.0f, 1.4f, 1.55f, .56f, .1f, k.neon);
        g.ring(0, 2.0f, 2.4f, 2.55f, .5f, .1f, k.neon);
        g.ell(0, 2.0f, 4.0f, .55f, .55f, .55f, k.neonW);
        for (int i = 0; i < 3; i++) {
            f32 a = (f32)i * TAU / 3 + PI * 1.5f;
            g.beam({std::cos(a) * .4f, 2 + std::sin(a) * .4f, 3.3f}, {std::cos(a) * .85f, 2 + std::sin(a) * .85f, 4.7f}, .08f, sh, .03f);
        }
        g.torus(0, 2.0f, 4.0f, .85f, .05f, k.neon);
    }
}
static void power(Kit& k, int t) {
    Grid& g = k.g;
    if (t == 0) {
        g.box(-1.5f, 1.4f, 0, .5f, 3.2f, 1.4f, k.stone);
        roofOn(k, -1.5f, 1.4f, .5f, 3.2f, 1.4f, 1.1f);
        g.torus(1.0f, 1.9f, 1.0f, .85f, .08f, k.woodD, 1);
        for (int i = 0; i < 8; i++) {
            f32 a = (f32)i * TAU / 8;
            g.beam({1.0f, 1.9f, 1.0f}, {1.0f + std::cos(a) * .85f, 1.9f, 1.0f + std::sin(a) * .85f}, .04f, k.wood);
            g.box(1.0f + std::cos(a) * .85f - .12f, 1.65f, 1.0f + std::sin(a) * .85f - .06f, 1.0f + std::cos(a) * .85f + .12f, 2.15f,
                1.0f + std::sin(a) * .85f + .06f, k.wood);
        }
        g.box(.4f, 1.0f, 0, 1.9f, 2.8f, .12f, k.water);
        door(k, -.6f, 1.4f, .03f, .5f, .9f, 1);
    } else if (t == 1) {
        for (f32 x : {-1.0f, .95f}) {
            f32 y = x < 0 ? 2.6f : 1.4f;
            g.cyl(x, y, 0, 3.4f, .15f, k.white, .09f);
            g.ell(x, y - .1f, 3.4f, .14f, .25f, .14f, k.white);
            for (int i = 0; i < 3; i++) {
                f32 a = (f32)i * TAU / 3 + (x < 0 ? .5f : 1.2f);
                g.beam({x, y - .3f, 3.4f}, {x + std::cos(a) * 1.15f, y - .3f, 3.4f + std::sin(a) * 1.15f}, .07f, k.white, .025f);
            }
        }
        g.box(-.3f, .5f, 0, .5f, 1.1f, .7f, k.concrete);
        g.box(-.25f, .46f, .2f, .45f, .52f, .5f, k.accent);
    } else if (t == 2) {
        g.box(-1.85f, .8f, 0, .4f, 3.3f, 2.2f, k.brick);
        g.box(-1.9f, .75f, 2.1f, .45f, 3.35f, 2.3f, k.stone);
        windowsRow(k, -1.5f, .05f, .8f, 1.1f, 4, .3f, .7f);
        smokestack(k, -1.35f, 2.6f, 2.2f, 3.2f, .27f);
        smokestack(k, -.45f, 2.6f, 2.2f, 3.2f, .27f);
        g.cyl(1.2f, 2.3f, 0, 2.4f, .72f, k.concrete, .5f);
        g.cyl(1.2f, 2.3f, 2.4f, 2.7f, .5f, k.concrete, .58f);
        g.cyl(1.2f, 2.3f, 2.55f, 2.75f, .46f, k.white);
        for (int i = 0; i < 3; i++) {
            g.box(.6f + (f32)i * .42f, .6f, 0, .85f + (f32)i * .42f, .9f, .55f, k.metal);
            g.box(.70f + (f32)i * .42f, .72f, .55f, .74f + (f32)i * .42f, .76f, .85f, k.metalD);
        }
    } else {
        M sh = shellMat(k);
        g.cyl(0, 2.0f, 0, .5f, 1.9f, sh, 1.7f);
        g.torus(0, 2.0f, 1.3f, 1.25f, .42f, sh);
        g.torus(0, 2.0f, 1.3f, 1.25f, .44f, sh);
        for (int i = 0; i < 10; i++) {
            f32 a = (f32)i * TAU / 10;
            g.torus(std::cos(a) * 1.25f, 2 + std::sin(a) * 1.25f, 1.3f, .47f, .05f, k.metal, std::fabs(std::cos(a)) > .7f ? 1 : 0);
        }
        g.torus(0, 2.0f, 1.76f, 1.25f, .08f, k.neon);
        M plasma = g.mat(k.s.neon, Pat::Plain, 1, 0, art::CODE_EMIS | 1);
        g.cyl(0, 2.0f, .4f, 3.6f, .28f, plasma, .10f);
        g.ell(0, 2.0f, 1.4f, .5f, .5f, .5f, k.neonW);
        for (f32 x : {-1.5f, 1.5f}) {
            g.cyl(x, 3.1f, 0, 2.9f, .22f, k.white);
            g.ell(x, 3.1f, 3.0f, .26f, .26f, .26f, k.neon);
        }
    }
}
static void park(Kit& k, int t) {
    Grid& g = k.g;
    M path = t <= 1 ? k.stone : k.concrete;
    M turf = g.mat(0x6fae48, Pat::Leaves, .7f, .06f, art::CODE_LEAF);
    g.box(-1.95f, .05f, 0, 1.95f, 3.95f, .05f, turf);
    g.cyl(0, 2.0f, 0, .08f, 1.25f, path);
    g.box(-.3f, .05f, 0, .3f, 3.95f, .08f, path);
    g.box(-1.95f, 1.75f, 0, 1.95f, 2.25f, .08f, path);
    if (t == 0) {
        g.cyl(0, 2.0f, 0, .5f, .55f, k.stoneD);
        g.cyl(0, 2.0f, .4f, .52f, .42f, k.water);
        for (f32 x : {-.5f, .5f}) g.box(x - .05f, 1.96f, .4f, x + .05f, 2.04f, 1.5f, k.woodD);
        g.box(-.65f, 1.7f, 1.45f, .65f, 2.3f, 1.55f, k.wood);
    } else if (t == 1) {
        g.cyl(0, 2.0f, 0, .35f, 1.0f, k.stone);
        g.cyl(0, 2.0f, .28f, .37f, .86f, k.water);
        g.cyl(0, 2.0f, .3f, 1.0f, .14f, k.stone);
        g.cyl(0, 2.0f, 1.0f, 1.12f, .5f, k.stone);
        g.cyl(0, 2.0f, 1.10f, 1.16f, .42f, k.water);
        g.cyl(0, 2.0f, 1.1f, 1.6f, .08f, k.stone);
        g.dome(0, 2.0f, 1.55f, .18f, .18f, .2f, k.water);
    } else if (t == 2)
        statue(k, 0, 2.0f, .08f, 1.6f, k.metal);
    else {
        g.cyl(0, 2.0f, 0, .3f, .9f, k.white);
        g.torus(0, 2.0f, 1.5f, .75f, .06f, k.neon, 1);
        g.torus(0, 2.0f, 1.5f, .75f, .06f, k.neonW, 0);
        g.ell(0, 2.0f, 1.5f, .25f, .25f, .25f, k.neonW);
    }
    for (f32 x : {-1.4f, 1.4f})
        for (f32 y : {.7f, 3.3f}) smallTree(k, x, y, 1.5f + g.rng.range(-.2f, .3f));
    for (f32 x : {-1.0f, 1.0f}) {
        g.box(x - .25f, 1.2f, .18f, x + .25f, 1.4f, .24f, k.wood);
        g.box(x - .22f, 1.25f, 0, x - .16f, 1.35f, .2f, k.woodD);
        g.box(x + .16f, 1.25f, 0, x + .22f, 1.35f, .2f, k.woodD);
    }
    lampPost(k, -.55f, .5f, tmin(t, 2));
    lampPost(k, .55f, 3.3f, tmin(t, 2));
    for (int i = 0; i < 7; i++) {
        M f = g.mat(i & 1 ? 0xf2a0b8 : 0xf6dc6a, Pat::Plain, 1, .1f);
        f32 x = g.rng.range(-1.7f, 1.7f), y = g.rng.chance(.5f) ? g.rng.range(.2f, 1.2f) : g.rng.range(2.7f, 3.7f);
        g.ell(x, y, .14f, .06f, .06f, .06f, f);
    }
}
static void bank(Kit& k, int t) {
    Grid& g = k.g;
    if (t == 0) {
        g.box(-1.2f, 1.1f, 0, 1.2f, 2.9f, 1.1f, k.stone);
        roofOn(k, -1.3f, 1.0f, 1.3f, 3.0f, 1.1f, 1.0f);
        door(k, 0, 1.1f, .03f, .5f, .8f, 0);
        g.box(-.9f, .4f, 0, -.2f, .7f, .4f, k.wood);
        g.ell(-.55f, .55f, .46f, .16f, .10f, .08f, k.gold);
        g.box(.7f, .5f, 0, 1.2f, .8f, .34f, k.woodD);
        g.box(.72f, .47f, .22f, 1.18f, .5f, .30f, k.gold);
    } else if (t <= 2) {
        f32 h = t == 1 ? 2.2f : 3.4f;
        steps(k, -1.7f, 1.7f, .3f, .9f, .35f, 3, k.stone);
        g.box(-1.7f, .8f, 0, 1.7f, 3.4f, .35f, k.stone);
        g.box(-1.5f, 1.3f, .3f, 1.5f, 3.3f, h, t == 1 ? k.stone : k.plaster);
        for (int i = 0; i < 6; i++) column(k, -1.45f + (f32)i * .58f, .98f, .35f, h - .5f, .12f, k.white);
        g.box(-1.7f, .8f, h - .15f, 1.7f, 3.4f, h + .08f, k.stone);
        g.gableY(-1.72f, .76f, 1.72f, 3.42f, h + .06f, .8f, k.white);
        g.ell(0, .74f, h + .38f, .22f, .06f, .22f, k.gold);
        door(k, 0, 1.3f, .35f, .7f, 1.1f, 2);
        if (t == 2) windowsRow(k, -1.1f, 1.1f, 1.3f, 2.0f, 4, .3f, .6f);
    } else {
        M gl = glassWall(k), sh = shellMat(k);
        g.box(-1.6f, .7f, 0, 1.6f, 3.3f, .7f, sh);
        g.fill({-1.3f, .8f, .7f}, {1.3f, 3.2f, 7.2f}, [&](vec3 p) {
            f32 t2 = (p.z - .7f) / 6.4f, w = 1.25f - t2 * .55f, tw = std::sin(t2 * 2.2f) * .22f;
            return std::fabs(p.x - tw) < w && std::fabs(p.y - 2.0f) < 1.12f - t2 * .35f && t2 < 1 ? (int)gl : -1;
        });
        for (f32 z = 1.4f; z < 7; z += 1.35f) {
            f32 t2 = (z - .7f) / 6.4f, w = 1.3f - t2 * .55f, tw = std::sin(t2 * 2.2f) * .22f;
            g.box(tw - w, .85f + t2 * .3f, z, tw + w, 1.0f + t2 * .3f, z + .10f, k.gold);
        }
        g.ell(.2f, 2.0f, 7.4f, .35f, .35f, .35f, k.gold);
        sign(k, 0, .7f, .5f, .4f);
    }
}

void civic(Kit& k, Civic c, int t) {
    k.g.depthY = c == Civic::Hall ? 1.0f : .5f;
    switch (c) {
        case Civic::Hall: hall(k, t); break;
        case Civic::Store: store(k, t); break;
        case Civic::Market:
            k.g.depthY = .2f;
            market(k, t);
            break;
        case Civic::Workshop: workshop(k, t); break;
        case Civic::Barracks: barracks(k, t); break;
        case Civic::Temple: temple(k, t); break;
        case Civic::School: school(k, t); break;
        case Civic::Tavern: tavern(k, t); break;
        case Civic::Clinic: clinic(k, t); break;
        case Civic::Farm: farm(k, t); break;
        case Civic::Mine: mine(k, t); break;
        case Civic::Lumber: lumber(k, t); break;
        case Civic::Dock:
            k.g.depthY = 1.0f;
            dock(k, t);
            break;
        case Civic::Tower: watchtower(k, t); break;
        case Civic::Power: power(k, t); break;
        case Civic::Park:
            k.g.depthY = 1.9f;
            park(k, t);
            break;
        case Civic::Bank: bank(k, t); break;
        default: break;
    }
}

// ================================================================ 世界遺産 (9x9)
void wonder(Kit& k, Wonder w) {
    Grid& g = k.g;
    g.depthY = 1.0f;
    M mar = g.mat(0xf0ead8, Pat::Block, 1.4f, .03f), gd = k.gold, holy = g.mat(0xfff2c0, Pat::Plain, 1, .02f, art::CODE_EMIS | 2);
    M gl = glassWall(k, 1.1f), sh = shellMat(k);
    switch (w) {
        case Wonder::GreatLibrary:
            steps(k, -3.9f, 3.9f, .6f, 1.8f, .8f, 6, mar);
            g.box(-3.7f, 1.6f, 0, 3.7f, 7.6f, .8f, mar);
            g.box(-3.0f, 2.6f, .8f, 3.0f, 7.0f, 3.6f, mar);
            for (int i = 0; i < 9; i++) column(k, -3.3f + (f32)i * .825f, 2.0f, .8f, 2.8f, .2f, k.white);
            g.box(-3.6f, 1.7f, 3.55f, 3.6f, 7.3f, 3.9f, mar);
            g.gableY(-3.65f, 1.65f, 3.65f, 7.3f, 3.9f, 1.3f, mar);
            g.ell(0, 1.62f, 4.4f, .5f, .08f, .4f, gd);
            g.cyl(0, 5.0f, 4.6f, 5.8f, 1.5f, mar);
            g.dome(0, 5.0f, 5.8f, 1.6f, 1.6f, 1.5f, gd);
            door(k, 0, 2.6f, .8f, 1.1f, 1.8f, 2);
            for (f32 x : {-3.3f, 3.3f}) statue(k, x, .9f, .1f, 1.5f, gd);
            break;
        case Wonder::Observatory:
            g.cyl(0, 4.5f, 0, .5f, 3.9f, k.stone);
            g.cyl(0, 4.5f, .5f, 3.4f, 2.6f, k.stone);
            g.ring(0, 4.5f, 3.2f, 3.5f, 2.8f, .3f, k.stoneD);
            g.dome(0, 4.5f, 3.4f, 2.5f, 2.5f, 2.6f, k.metal);
            g.fill({-.5f, 1.8f, 3.5f}, {.5f, 5.0f, 6.2f}, [&](vec3 p) {
                return std::fabs(p.x) < .45f && p.y < 4.6f
                        && g.get((int)((p.x - g.lo.x) * g.R), (int)((p.y - g.lo.y) * g.R), (int)((p.z - g.lo.z) * g.R))
                    ? (int)k.dark
                    : -1;
            });
            g.beam({0, 4.4f, 4.4f}, {0, 1.6f, 6.6f}, .34f, gd, .42f);
            g.ell(0, 1.5f, 6.68f, .40f, .10f, .40f, k.neonW);
            door(k, 0, 1.9f, .5f, .8f, 1.2f, 1);
            windowsRow(k, -1.6f, 1.6f, 2.35f, 1.6f, 2, .4f, .8f);
            for (int i = 0; i < 8; i++) {
                f32 a = (f32)i * TAU / 8 + .2f;
                g.box(std::cos(a) * 3.4f - .18f, 4.5f + std::sin(a) * 3.3f - .18f, .5f, std::cos(a) * 3.4f + .18f, 4.5f + std::sin(a) * 3.3f + .18f,
                    1.8f, k.stone);
                g.ell(std::cos(a) * 3.4f, 4.5f + std::sin(a) * 3.3f, 1.95f, .18f, .18f, .18f, i & 1 ? gd : k.neon);
            }
            break;
        case Wonder::WorldTree: {
            M bark = g.mat(0x8a6a4a, Pat::Bark, 1.5f), la = g.mat(0x4fa860, Pat::Leaves, 1.3f, .05f, art::CODE_LEAF),
              lb = g.mat(0x9be07a, Pat::Leaves, 1.3f, .05f, art::CODE_LEAF), gw = g.mat(0xc8ffb0, Pat::Plain, 1, 0, art::CODE_EMIS | 2);
            for (int i = 0; i < 9; i++) {
                f32 a = (f32)i * TAU / 9;
                g.beam({std::cos(a) * 3.2f, 4.5f + std::sin(a) * 3.0f, .1f}, {std::cos(a) * .6f, 4.5f + std::sin(a) * .6f, 1.9f}, .28f, bark, .5f);
            }
            g.cyl(0, 4.5f, .3f, 6.5f, 1.25f, bark, .8f);
            for (int i = 0; i < 8; i++) {
                f32 a = (f32)i * TAU / 8 + .3f;
                g.beam({0, 4.5f, 5.2f}, {std::cos(a) * 2.6f, 4.5f + std::sin(a) * 2.2f, 7.8f}, .45f, bark, .15f);
            }
            for (int i = 0; i < 15; i++) {
                f32 a = (f32)i * 2.4f, r = std::sqrt((f32)i / 15.f) * 3.0f;
                g.leaves(std::cos(a) * r, 4.6f + std::sin(a) * r * .9f, 8.6f + (3.f - r) * .75f, 1.5f, 1.25f, la, lb);
            }
            for (int i = 0; i < 26; i++) {
                f32 a = (f32)i * 2.4f, r = std::sqrt((f32)i / 26.f) * 3.9f;
                g.ell(std::cos(a) * r, 4.0f + std::sin(a) * r * .8f, 7.2f + g.rng.range(-.4f, 1.8f), .09f, .09f, .09f, gw);
            }
        } break;
        case Wonder::SunColossus:
            g.box(-2.6f, 2.2f, 0, 2.6f, 6.8f, 1.2f, mar);
            g.box(-2.2f, 2.6f, 1.2f, 2.2f, 6.4f, 2.0f, mar);
            steps(k, -1.0f, 1.0f, .9f, 2.4f, 1.2f, 6, mar);
            g.beam({-.6f, 4.5f, 2.0f}, {-.45f, 4.5f, 5.0f}, .52f, gd, .60f);
            g.beam({.6f, 4.5f, 2.0f}, {.45f, 4.5f, 5.0f}, .52f, gd, .60f);
            g.ell(0, 4.5f, 6.4f, 1.25f, .85f, 1.75f, gd);
            g.ell(0, 4.45f, 8.7f, .72f, .68f, .80f, gd);
            g.beam({1.1f, 4.4f, 7.4f}, {1.9f, 4.1f, 9.8f}, .30f, gd, .22f);
            g.beam({-1.1f, 4.4f, 7.4f}, {-1.7f, 3.8f, 5.6f}, .30f, gd, .22f);
            g.ell(1.95f, 4.1f, 10.4f, .55f, .55f, .55f, holy);
            for (int i = 0; i < 9; i++) {
                f32 a = PI * (.05f + (f32)i * .1125f);
                g.beam({std::cos(a) * .6f, 4.6f, 8.9f + std::sin(a) * .6f}, {std::cos(a) * 1.35f, 4.6f, 8.9f + std::sin(a) * 1.35f}, .08f, gd, .02f);
            }
            break;
        case Wonder::HangingGarden:
            for (int i = 0; i < 5; i++) {
                f32 r = 3.8f - (f32)i * .72f, z = (f32)i * 1.25f;
                g.box(-r, 4.8f - r, z, r, 4.8f + r * .8f, z + 1.25f, mar);
                for (int j = 0; j < 5 - i / 2; j++) {
                    f32 x = lerp(-r + .5f, r - .5f, (f32)j / (f32)(4 - i / 2));
                    g.box(x - .3f, 4.76f - r, z + .1f, x + .3f, 4.9f - r, z + .85f, k.dark);
                }
                for (f32 x = -r + .3f; x < r; x += .52f)
                    g.leaves(x, 4.8f - r + .12f, z + 1.32f, .36f, .34f, k.green, hash2((int)(x * 9), i) % 4 == 0 ? k.accent : k.greenB);
                g.box(-.28f, 4.78f - r - .06f, z, .28f, 4.9f - r, z + 1.25f, k.water);
            }
            smallTree(k, 0, 4.8f, 8.2f);
            break;
        case Wonder::OrbitalLift:
            g.cyl(0, 4.5f, 0, .6f, 3.9f, k.concrete);
            g.ring(0, 4.5f, .5f, .7f, 3.8f, .2f, k.neon);
            g.cyl(0, 4.5f, .6f, 2.6f, 2.2f, sh, 1.3f);
            g.ring(0, 4.5f, 1.2f, 1.9f, 1.95f, .2f, gl);
            for (int i = 0; i < 4; i++) {
                f32 a = (f32)i * PI / 2 + PI / 4;
                g.beam({std::cos(a) * 3.3f, 4.5f + std::sin(a) * 3.1f, .6f}, {std::cos(a) * .5f, 4.5f + std::sin(a) * .5f, 6.5f}, .22f, sh, .12f);
            }
            g.cyl(0, 4.5f, 2.6f, 15.8f, .22f, k.neonW);
            for (f32 z = 4; z < 15.5f; z += 1.6f) g.torus(0, 4.5f, z, .55f, .09f, sh);
            g.rbox(-.7f, 3.8f, 7.2f, .7f, 5.2f, 8.4f, .3f, sh);
            g.box(-.55f, 3.74f, 7.5f, .55f, 3.86f, 8.1f, gl);
            g.torus(0, 4.5f, 12.6f, 1.6f, .16f, sh);
            g.torus(0, 4.5f, 12.78f, 1.6f, .06f, k.neon);
            break;
        case Wonder::RiftGate: {
            M vd = g.mat([&] {
                Mat m;
                m.col = {.55f, .35f, 1.f};
                m.col2 = {.2f, .9f, 1.f};
                m.pat = Pat::Crystal;
                m.scale = .8f;
                m.code = art::CODE_EMIS | 1;
                return m;
            }());
            steps(k, -3.0f, 3.0f, 1.0f, 3.4f, .9f, 5, k.stoneD);
            g.box(-3.4f, 3.2f, 0, 3.4f, 6.4f, .9f, k.stoneD);
            g.torus(0, 4.8f, 4.3f, 2.9f, .48f, sh, 1);
            g.torus(0, 4.35f, 4.3f, 2.9f, .10f, k.neon, 1);
            g.fill({-2.6f, 4.7f, 1.6f}, {2.6f, 4.9f, 7.0f}, [&](vec3 p) { return sq(p.x) + sq(p.z - 4.3f) < sq(2.5f) ? (int)vd : -1; });
            for (int i = 0; i < 8; i++) {
                f32 a = (f32)i * TAU / 8;
                g.ell(std::cos(a) * 2.9f, 4.35f, 4.3f + std::sin(a) * 2.9f, .28f, .28f, .28f, k.neonW);
            }
        } break;
        default:  // 方舟ロケット
            g.cyl(0, 4.5f, 0, .5f, 3.6f, k.concrete);
            g.ring(0, 4.5f, .4f, .55f, 3.4f, .25f, k.accent);
            g.cyl(0, 4.5f, 1.0f, 8.8f, 1.05f, k.white);
            g.fill({-1.1f, 3.4f, 8.8f}, {1.1f, 5.6f, 11.6f}, [&](vec3 p) {
                f32 t = (p.z - 8.8f) / 2.7f;
                return t < 1 && sq(p.x) + sq(p.y - 4.5f) < sq(1.05f * std::sqrt(1 - t)) ? (int)k.roofPlain : -1;
            });
            g.ring(0, 4.5f, 5.6f, 6.4f, 1.08f, .1f, k.roofPlain);
            for (f32 z : {7.2f, 8.1f}) g.ell(0, 3.5f, z, .26f, .1f, .26f, gl);
            for (int i = 0; i < 4; i++) {
                f32 a = PI * 1.5f + (f32)i * PI / 2 + .5f;
                g.beam({std::cos(a) * 1.0f, 4.5f + std::sin(a) * 1.0f, 3.4f}, {std::cos(a) * 2.0f, 4.5f + std::sin(a) * 2.0f, .9f}, .26f, k.roofPlain,
                    .16f);
            }
            g.cyl(0, 4.5f, .5f, 1.1f, .55f, k.metalD, .85f);
            for (f32 y : {4.2f, 4.9f}) g.box(2.3f, y, .5f, 2.45f, y + .15f, 9.6f, k.metalD);
            for (f32 z = 1.0f; z < 9.5f; z += .8f) g.beam({2.38f, 4.25f, z}, {2.38f, 5.0f, z + .8f}, .05f, k.accent);
            g.box(1.0f, 4.3f, 7.8f, 2.4f, 4.8f, 7.95f, k.metal);
            g.box(1.0f, 4.3f, 4.6f, 2.4f, 4.8f, 4.75f, k.metal);
            break;
    }
}

}  // namespace gb::vox
