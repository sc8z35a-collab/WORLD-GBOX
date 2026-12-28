// 家の D 型: 裕福な家。標準の家と同じ敷地 (4x4) に、段階ごとに別の設計で建てる
// 目じるしは 4 つ: 金の飾り・門と前庭・水 (噴水やプール)・ひとまわり凝った屋根
#include "tools/artgen/parts.h"

namespace gb::vox {

void richSky(Kit& k, int lv);  // Lv9〜12 (models_sky.cpp)

// ---------------------------------------------------------------- 共通の飾り
static void finial(Kit& k, f32 x, f32 y, f32 z, f32 s = 1) {  // 屋根の先の金の飾り
    k.g.cyl(x, y, z, z + .10f * s, .07f * s, k.gold);
    k.g.ell(x, y, z + .18f * s, .10f * s, .10f * s, .10f * s, k.gold);
    k.g.beam({x, y, z + .24f * s}, {x, y, z + .52f * s}, .035f * s, k.gold, .008f);
}
static void topiary(Kit& k, f32 x, f32 y, f32 s, int kind) {  // 刈りこんだ植木。0 玉 1 円すい 2 二段
    Grid& g = k.g;
    g.cyl(x, y, 0, .16f * s, .15f * s, k.stoneD, .18f * s);
    g.ring(x, y, .13f * s, .18f * s, .19f * s, .05f * s, k.gold);
    if (k.race == 7) {  // オートマは、金属の花
        g.cyl(x, y, .15f * s, .70f * s, .03f * s, k.metal);
        gear(k, x, y - .05f * s, .74f * s, .20f * s);
        g.ell(x, y - .08f * s, .74f * s, .07f * s, .05f * s, .07f * s, k.neon);
        return;
    }
    g.cyl(x, y, .15f * s, .34f * s, .035f * s, k.woodD);
    if (kind == 1)
        g.cyl(x, y, .28f * s, 1.05f * s, .22f * s, k.green, .03f * s);
    else {
        g.ell(x, y, .48f * s, .22f * s, .22f * s, .21f * s, k.green);
        if (kind == 2) g.ell(x, y, .84f * s, .15f * s, .15f * s, .15f * s, k.greenB);
    }
}
static void fountain(Kit& k, f32 x, f32 y, f32 s) {
    Grid& g = k.g;
    g.cyl(x, y, 0, .20f * s, .52f * s, k.white, .46f * s);
    g.cyl(x, y, .14f * s, .21f * s, .42f * s, k.water);
    g.ring(x, y, .18f * s, .24f * s, .50f * s, .07f * s, k.gold);
    g.cyl(x, y, .18f * s, .52f * s, .07f * s, k.white, .05f * s);
    g.cyl(x, y, .50f * s, .60f * s, .10f * s, k.white, .25f * s);
    g.cyl(x, y, .59f * s, .63f * s, .20f * s, k.water);
    g.beam({x, y, .60f * s}, {x, y, .90f * s}, .04f * s, k.white, .015f);
    for (int i = 0; i < 6; i++) {  // こぼれる水
        const f32 a = PI + (f32)i / 5.f * PI, c = std::cos(a), n = std::sin(a);
        g.beam({x + c * .22f * s, y + n * .22f * s, .60f * s}, {x + c * .34f * s, y + n * .34f * s, .20f * s}, .025f * s, k.waterfall());
    }
}
static void pool(Kit& k, f32 x0, f32 y0, f32 x1, f32 y1, f32 z) {
    k.g.box(x0, y0, z - .04f, x1, y1, z + .10f, k.white);
    k.g.box(x0 + .07f, y0 + .07f, z + .04f, x1 - .07f, y1 - .07f, z + .11f, k.water);
    for (f32 x : {x0 + .16f, x0 + .28f}) k.g.box(x - .015f, y1 - .10f, z + .08f, x + .015f, y1 - .06f, z + .26f, k.metal);
}
// 門と塀。真ん中が開いた門で、柱の上に金の玉
static void gate(Kit& k, f32 y, f32 h, bool iron) {
    Grid& g = k.g;
    for (f32 e : {-1.f, 1.f}) {
        const f32 a = e < 0 ? -2.0f : .50f, b = e < 0 ? -.50f : 2.0f;
        if (iron) {
            g.box(a, y - .05f, 0, b, y + .05f, .12f, k.stoneD);
            for (f32 x = a + .09f; x < b; x += .15f) {
                g.box(x - .016f, y - .016f, .1f, x + .016f, y + .016f, h, k.dark);
                g.ell(x, y, h + .02f, .032f, .032f, .05f, k.gold);
            }
            g.box(a, y - .02f, h * .80f, b, y + .02f, h * .80f + .04f, k.dark);
        } else {
            g.box(a, y - .07f, 0, b, y + .07f, h * .72f, k.stone);
            g.box(a, y - .10f, h * .70f, b, y + .10f, h * .82f, k.white);
        }
        for (f32 x : {e * .52f, e * 1.98f}) {
            g.box(x - .10f, y - .10f, 0, x + .10f, y + .10f, h + .06f, k.stoneD);
            g.box(x - .13f, y - .13f, h + .04f, x + .13f, y + .13f, h + .11f, k.white);
            g.ell(x, y, h + .19f, .085f, .085f, .085f, k.gold);
        }
    }
}
static void path(Kit& k, f32 y0, f32 y1, f32 w, M m) {  // 門から玄関への道
    k.g.box(-w, y0, 0, w, y1, .035f, m);
    for (f32 e : {-1.f, 1.f}) k.g.box(e * w - .03f, y0, 0, e * w + .03f, y1, .06f, k.white);
}
static void goldLine(Kit& k, f32 x0, f32 x1, f32 y, f32 z, f32 t = .035f) { k.g.box(x0, y - .03f, z - t, x1, y + .02f, z + t, k.gold); }
static void torch(Kit& k, f32 x, f32 y, f32 h) {
    k.g.box(x - .035f, y - .035f, 0, x + .035f, y + .035f, h, k.woodD);
    k.g.cyl(x, y, h - .04f, h + .10f, .07f, k.gold, .12f);
    k.g.ell(x, y, h + .17f, .085f, .085f, .12f, k.fireM(0));
    k.g.ell(x, y - .03f, h + .16f, .045f, .045f, .08f, k.fireM(1));
}

// ---------------------------------------------------------------- Lv1 族長の大天幕
static void richTent(Kit& k) {
    Grid& g = k.g;
    tentBody(k, -1.28f, 2.95f, .62f);  // 荷物の天幕
    tentBody(k, .28f, 2.35f, 1.10f);
    // 前の日よけ
    const f32 y = .62f, z = 1.02f;
    for (f32 e : {-1.f, 1.f}) {
        g.box(.28f + e * .72f - .04f, y - .04f, 0, .28f + e * .72f + .04f, y + .04f, z + .04f, k.race == 3 ? k.bone : k.woodD);
        g.ell(.28f + e * .72f, y, z + .10f, .075f, .075f, .075f, k.gold);
    }
    g.fill({.28f - .86f, y - .10f, z - .16f}, {.28f + .86f, 1.35f, z + .30f}, [&](vec3 p) {  // まん中がたるむ布
        const f32 t = (p.y - (y - .10f)) / 1.45f, s = z + t * .24f - .10f * (1 - sq((p.x - .28f) / .86f));
        return p.z < s && p.z > s - .055f ? (int)(p.y < y ? k.gold : (fract(p.x * 1.9f) < .5f ? k.cloth : k.cloth2)) : -1;
    });
    g.box(-.06f, .08f, 0, .62f, 1.15f, .035f, k.cloth);  // 赤じゅうたん
    for (f32 e : {-.06f, .59f}) g.box(e, .08f, 0, e + .03f, 1.15f, .045f, k.gold);
    torch(k, -.86f, .40f, .72f);
    torch(k, 1.42f, .40f, .72f);
    // 宝箱とつぼ
    g.rbox({1.40f, .92f, 0}, {1.88f, 1.24f, .26f}, .03f, k.woodD);
    g.fill({1.40f, .92f, .24f}, {1.88f, 1.24f, .42f}, [&](vec3 p) { return sq((p.y - 1.08f) / .16f) + sq((p.z - .24f) / .16f) < 1 ? (int)k.wood : -1; });
    for (f32 x : {1.46f, 1.78f}) g.box(x, .90f, 0, x + .05f, 1.25f, .40f, k.gold);
    g.box(1.60f, .88f, .20f, 1.68f, .94f, .30f, k.gold);
    jar(k, -1.72f, .75f, 1.1f);
    jar(k, -1.40f, .52f, .8f);
    jar(k, 1.76f, .60f, .8f);
    campfire(k, -1.62f, 1.60f, .6f);
    flag(k, -1.95f, 1.15f, 0, 1.9f);
}

// ---------------------------------------------------------------- Lv2 長の大屋敷
static void richHut(Kit& k) {
    Grid& g = k.g;
    const bool round = k.race == 3 || k.race == 4 || k.race == 6;
    const M wall = k.race == 2 ? k.stone : (k.race == 7 ? k.brick : (k.race == 0 || k.race == 5 ? k.wood : k.plaster));
    const f32 b = .22f;
    g.box(-1.62f, .95f, 0, 1.62f, 3.40f, b, k.stoneD);  // 石の土台
    steps(k, -.42f, .42f, .58f, .98f, b, 3, k.stone);
    if (round) {
        g.cyl(0, 2.20f, b, b + 1.15f, 1.36f, wall);
        g.ring(0, 2.20f, b + .30f, b + .38f, 1.38f, .05f, k.gold);
        g.ring(0, 2.20f, b + .92f, b + 1.06f, 1.40f, .07f, k.accent);
        if (k.race == 3) {
            g.cyl(0, 2.20f, b + 1.02f, b + 2.45f, 1.72f, k.thatch, .10f);
            g.ring(0, 2.20f, b + 1.50f, b + 1.58f, 1.12f, .08f, k.gold);
            for (int i = 0; i < 7; i++) {
                const f32 a = PI + (f32)i / 6.f * PI;
                g.beam({std::cos(a) * 1.55f, 2.2f + std::sin(a) * 1.45f, b + 1.08f}, {std::cos(a) * 1.92f, 2.2f + std::sin(a) * 1.65f, b + 1.62f}, .07f, k.bone, .015f);
            }
        } else {
            g.dome(0, 2.20f, b + 1.08f, 1.56f, 1.48f, 1.24f, k.race == 6 ? k.roof : k.thatch);
            g.ring(0, 2.20f, b + 1.06f, b + 1.16f, 1.52f, .09f, k.white);
            g.ring(0, 2.20f, b + 1.66f, b + 1.73f, 1.38f, .06f, k.gold);
        }
        finial(k, 0, 2.20f, b + 2.26f, .9f);
        for (f32 e : {-1.f, 1.f}) window(k, e * .82f, 1.10f, b + .46f, .30f, .36f);
    } else {
        g.box(-1.42f, 1.15f, b, 1.42f, 3.15f, b + 1.15f, wall);
        for (int i = 0; i <= 4; i++) {  // 塗り分けた柱
            const f32 x = lerp(-1.42f, 1.42f, (f32)i / 4.f);
            g.box(x - .07f, 1.07f, b, x + .07f, 1.18f, b + 1.15f, k.woodD);
            g.box(x - .08f, 1.05f, b + .88f, x + .08f, 1.18f, b + .98f, k.gold);
        }
        if (k.s.roofShape == 5 || k.s.roofShape == 1) {
            g.pagoda(-1.80f, .72f, 1.80f, 3.55f, b + 1.08f, 1.05f, .26f, k.thatch);
            g.box(-1.0f, 1.98f, b + 1.98f, 1.0f, 2.20f, b + 2.18f, k.ridge);
        } else if (k.s.roofShape == 7) {
            g.box(-1.55f, .95f, b + 1.15f, 1.55f, 3.30f, b + 1.32f, k.thatch);
            g.dome(0, 2.15f, b + 1.28f, .78f, .78f, .72f, k.glass);
            g.torus(0, 2.15f, b + 1.33f, .80f, .06f, k.gold);
            for (f32 x : {-1.2f, 1.2f}) g.cyl(x, 2.6f, b + 1.25f, b + 2.2f, .14f, k.metal), g.ring(x, 2.6f, b + 2.0f, b + 2.1f, .15f, .05f, k.gold);
        } else {
            g.gableX(-1.72f, .75f, 1.72f, 3.55f, b + .96f, 1.42f, k.thatch);
            g.box(-1.74f, 2.05f, b + 2.26f, 1.74f, 2.24f, b + 2.42f, k.ridge);
            for (f32 e : {-1.f, 1.f}) {  // 交差した破風の飾り
                g.beam({e * 1.70f, 2.40f, b + 2.0f}, {e * 1.70f, 2.02f, b + 2.72f}, .055f, k.gold, .03f);
                g.beam({e * 1.70f, 1.88f, b + 2.0f}, {e * 1.70f, 2.26f, b + 2.72f}, .055f, k.gold, .03f);
            }
        }
        finial(k, 0, 2.12f, b + (k.s.roofShape == 7 ? 1.98f : 2.30f), .9f);
        for (f32 e : {-1.f, 1.f}) window(k, e * 1.06f, 1.15f, b + .44f, .36f, .40f, true);
    }
    // 玄関のひさし
    for (f32 e : {-1.f, 1.f}) {
        g.cyl(e * .52f, .72f, 0, 1.14f, .065f, k.woodD);
        for (f32 z : {.34f, .92f}) g.ring(e * .52f, .72f, z, z + .07f, .085f, .05f, k.gold);
    }
    g.gableY(-.78f, .52f, .78f, 1.25f, 1.10f, .56f, k.race == 6 ? k.roof : k.thatch);
    g.gableY(-.80f, .48f, .80f, .58f, 1.08f, .62f, k.accent, .10f);
    door(k, 0, round ? .88f : 1.15f, b, .60f, .92f, 1);
    gate(k, .04f, .36f, false);
    garden(k, -1.85f, .24f, -.72f, .78f);
    garden(k, .72f, .24f, 1.85f, .78f);
    torch(k, -.62f, .30f, .62f);
    torch(k, .62f, .30f, .62f);
    jar(k, 1.78f, 1.10f, 1.f);
    jar(k, -1.78f, 1.10f, 1.f);
}

// ---------------------------------------------------------------- Lv3 L 字の荘園
static void richCottage(Kit& k) {
    Grid& g = k.g;
    const M wall = k.race == 2 || k.race == 7 ? lowWallMat(k) : k.plaster;
    const f32 h = 1.62f, y0 = 1.62f, y1 = 3.35f, w0 = -1.72f, w1 = -.28f, wy = .92f;
    g.box(-1.80f, y0 - .08f, 0, 1.76f, y1 + .06f, .22f, k.stoneD);
    g.box(-1.72f, y0, .1f, 1.68f, y1, h, wall);
    g.box(w0 - .08f, wy - .08f, 0, w1 + .08f, y0 + .2f, .22f, k.stoneD);
    g.box(w0, wy, .1f, w1, y0 + .2f, h, wall);
    if (k.race == 0 || k.race == 5 || k.race == 1) {
        for (f32 x : {w0, w1}) g.box(x - .07f, wy - .04f, .1f, x + .07f, wy + .04f, h, k.woodD);
        g.box(w0, wy - .04f, h - .12f, w1, wy + .04f, h, k.woodD);
        for (f32 x : {.36f, 1.02f, 1.66f}) g.box(x - .06f, y0 - .04f, .1f, x + .06f, y0 + .04f, h, k.woodD);
    }
    mainRoof(k, -1.72f, y0, 1.68f, y1, h, 1.30f, false, wall);
    mainRoof(k, w0, wy, w1, y0 + .55f, h, 1.05f, true, wall);  // 前へ出た棟
    // 張り出し窓
    const f32 bx = (w0 + w1) * .5f;
    g.box(bx - .44f, wy - .20f, .30f, bx + .44f, wy + .05f, 1.20f, k.white);
    window(k, bx - .20f, wy - .20f, .48f, .34f, .56f);
    window(k, bx + .20f, wy - .20f, .48f, .34f, .56f);
    g.box(bx - .50f, wy - .26f, 1.18f, bx + .50f, wy + .05f, 1.27f, k.roof);
    goldLine(k, bx - .50f, bx + .50f, wy - .26f, 1.29f, .025f);
    // 列柱のある縁側
    g.box(-.22f, y0 - .62f, 0, 1.76f, y0, .16f, k.stone);
    for (int i = 0; i < 4; i++) {
        const f32 x = -.10f + (f32)i * .59f;
        column(k, x, y0 - .52f, .16f, 1.10f, .062f, k.white);
        g.ring(x, y0 - .52f, 1.10f, 1.16f, .08f, .04f, k.gold);
    }
    g.fill({-.26f, y0 - .72f, 1.20f}, {1.84f, y0 + .05f, 1.72f}, [&](vec3 p) {
        const f32 z = 1.28f + (p.y - (y0 - .72f)) * .40f;
        return p.z > z - .02f && p.z < z + .09f ? (int)k.roof : -1;
    });
    goldLine(k, -.26f, 1.84f, y0 - .71f, 1.28f, .03f);
    door(k, .20f, y0, .16f, .58f, 1.02f, 2);
    window(k, .88f, y0, .58f, .42f, .50f, true);
    window(k, 1.40f, y0, .58f, .32f, .50f, true);
    if (k.race != 7 && k.race != 4) {
        chimney(k, 1.30f, 2.75f, h + .5f, 1.15f, k.stone);
        chimney(k, -1.25f, 2.75f, h + .5f, 1.15f, k.stone);
    }
    finial(k, bx, wy + (k.s.roofShape == 0 ? -.10f : .62f), h + (k.s.roofShape == 0 ? 1.12f : (k.s.roofShape == 4 || k.s.roofShape == 7 ? .50f : 1.10f)), .8f);
    gate(k, .02f, .40f, false);
    path(k, .10f, y0 - .60f, .24f, k.stone);
    fountain(k, 1.18f, .52f, .62f);
    topiary(k, -.52f, .38f, .62f, 2);
    topiary(k, .52f, .38f, .62f, 2);
    garden(k, -1.88f, .22f, -.82f, .60f);
    shrub(k, 1.88f, .86f, .20f);
}

// ---------------------------------------------------------------- Lv4 双塔の館
static void richStone(Kit& k) {
    Grid& g = k.g;
    const f32 x0 = -1.16f, x1 = 1.16f, y0 = 1.25f, y1 = 3.25f, f2 = 1.45f, h = 2.72f;
    const M up = k.race == 2 ? k.stone : k.plaster;
    g.box(-1.92f, y0 - .10f, 0, 1.92f, y1 + .08f, .26f, k.stoneD);
    g.box(x0, y0, .1f, x1, y1, f2, k.stone);
    g.box(x0, y0 - .06f, f2, x1, y1, h, up);
    g.box(x0 - .02f, y0 - .12f, f2 - .07f, x1 + .02f, y0 + .05f, f2 + .07f, k.white);
    goldLine(k, x0, x1, y0 - .12f, f2 + .09f, .02f);
    mainRoof(k, x0, y0 - .06f, x1, y1, h, 1.28f, true, up);
    for (int i = 0; i < 3; i++) window(k, (f32)(i - 1) * .72f, y0 - .06f, f2 + .36f, .42f, .62f, i != 1);
    for (f32 e : {-1.f, 1.f}) window(k, e * .74f, y0, .56f, .36f, .56f);
    // 塔
    for (f32 e : {-1.f, 1.f}) {
        const f32 x = e * 1.46f, y = 1.62f, th = 3.12f;
        g.cyl(x, y, 0, th, .52f, k.stone);
        g.ring(x, y, 0, .30f, .56f, .08f, k.stoneD);
        g.ring(x, y, 1.42f, 1.54f, .55f, .07f, k.white);
        g.ring(x, y, th - .16f, th, .60f, .12f, k.stoneD);
        g.ring(x, y, th - .02f, th + .04f, .61f, .06f, k.gold);
        for (f32 z : {.70f, 2.02f}) window(k, x, y - .50f, z, .24f, .52f);
        f32 top = th + 1.30f;
        if (k.race == 6)
            g.dome(x, y, th, .60f, .60f, .86f, k.roof), top = th + .82f;
        else if (k.race == 2 || k.race == 4) {
            g.cyl(x, y, th, th + .14f, .58f, k.stone);
            for (int i = 0; i < 8; i++) {
                const f32 a = (f32)i * TAU / 8 + .39f;
                g.box(x + std::cos(a) * .52f - .09f, y + std::sin(a) * .52f - .09f, th + .1f, x + std::cos(a) * .52f + .09f, y + std::sin(a) * .52f + .09f, th + .36f, k.stoneD);
            }
            g.dome(x, y, th + .12f, .36f, .36f, .52f, k.roof), top = th + .60f;
        } else if (k.race == 7) {
            g.cyl(x, y, th, th + .50f, .50f, k.metal, .34f);
            g.ell(x, y, th + .56f, .30f, .30f, .34f, k.glass), top = th + .86f;
        } else if (k.race == 5) {
            g.pagoda(x - .66f, y - .66f, x + .66f, y + .66f, th - .02f, .95f, .22f, k.roof), top = th + .92f;
        } else
            g.cyl(x, y, th, th + 1.32f, .66f, k.roof, .04f);
        finial(k, x, y, top - .06f, .95f);
        flag(k, x, y, top + .30f, .55f);
    }
    // 玄関とバルコニー
    steps(k, -.66f, .66f, .56f, y0, .30f, 4, k.stone);
    door(k, 0, y0, .30f, .72f, 1.02f, 2);
    for (f32 e : {-1.f, 1.f}) column(k, e * .52f, y0 - .42f, .26f, 1.10f, .075f, k.white);
    g.box(-.70f, y0 - .56f, 1.34f, .70f, y0, 1.44f, k.white);
    for (int i = 0; i < 9; i++) g.cyl(-.62f + (f32)i * .155f, y0 - .50f, 1.44f, 1.66f, .032f, k.white);
    g.box(-.70f, y0 - .56f, 1.64f, .70f, y0 - .44f, 1.71f, k.gold);
    for (f32 e : {-1.f, 1.f}) banner(k, e * .92f, y0 - .14f, 1.02f, .52f);
    gate(k, .02f, .44f, false);
    path(k, .10f, .60f, .34f, k.stone);
    statue(k, -1.20f, .56f, 0, .50f, k.gold);
    statue(k, 1.20f, .56f, 0, .50f, k.gold);
    topiary(k, -.62f, .34f, .56f, 1);
    topiary(k, .62f, .34f, .56f, 1);
    for (f32 e : {-1.f, 1.f}) shrub(k, e * 1.78f, .60f, .22f);
}

// ---------------------------------------------------------------- Lv5 列柱の邸宅
static void richVilla(Kit& k) {
    Grid& g = k.g;
    const f32 x0 = -1.80f, x1 = 1.80f, y0 = 1.10f, y1 = 3.40f, fl = 1.06f, h = .24f + fl * 3;
    const M wall = k.race == 7 ? k.metal : (k.race == 0 || k.race == 2 || k.race == 3 || k.race == 5 ? k.brick : k.plaster);
    g.box(x0, y0, 0, x1, y1, h, wall);
    g.box(x0 - .06f, y0 - .08f, 0, x1 + .06f, y0 + .1f, .26f, k.stone);
    for (f32 x : {x0 + .05f, x1 - .05f})  // 白い隅石
        for (int i = 0; i < 9; i++) g.box(x - (i & 1 ? .11f : .17f), y0 - .04f, .26f + (f32)i * .34f, x + (i & 1 ? .11f : .17f), y0 + .05f, .54f + (f32)i * .34f, k.white);
    for (int f = 0; f < 3; f++) {
        const f32 z = .24f + fl * (f32)f;
        if (f) {
            g.box(x0 - .05f, y0 - .08f, z - .06f, x1 + .05f, y0 + .05f, z + .05f, k.white);
            goldLine(k, x0 - .05f, x1 + .05f, y0 - .08f, z + .065f, .018f);
        }
        for (f32 x : {-1.42f, -.98f, .98f, 1.42f}) window(k, x, y0, z + .24f, .30f, .60f, f > 0);
        if (f) window(k, 0, y0, z + .20f, .62f, .66f);
    }
    // 2 階ぶんの列柱と三角の破風
    const f32 py = y0 - .52f, pz = .24f + fl * 2;
    g.box(-.92f, py - .10f, 0, .92f, y0, .24f, k.white);
    steps(k, -.62f, .62f, py - .42f, py - .08f, .24f, 3, k.white);
    for (int i = 0; i < 4; i++) {
        const f32 x = -.78f + (f32)i * .52f;
        column(k, x, py, .24f, pz - .28f, .075f, k.white);
        g.ring(x, py, pz - .16f, pz - .08f, .095f, .05f, k.gold);
    }
    g.box(-.94f, py - .14f, pz - .06f, .94f, y0, pz + .12f, k.white);
    goldLine(k, -.94f, .94f, py - .14f, pz + .03f, .03f);
    g.gableY(-.98f, py - .14f, .98f, y0 + .2f, pz + .10f, .50f, k.white);
    g.gableY(-1.02f, py - .20f, 1.02f, py - .08f, pz + .10f, .56f, k.gold, .07f);
    g.ell(0, py - .16f, pz + .28f, .13f, .05f, .13f, k.gold);
    door(k, 0, y0, .24f, .66f, 1.30f, 2);
    // 屋根: 手すり・像・マンサード
    g.box(x0 - .10f, y0 - .14f, h - .04f, x1 + .10f, y1 + .06f, h + .14f, k.white);
    if (k.s.roofShape == 0 || k.s.roofShape == 2 || k.s.roofShape == 3) {
        g.hip(x0 + .02f, y0 + .06f, x1 - .02f, y1, h + .12f, .92f, .44f, k.roof);
        g.box(x0 + .42f, y0 + .46f, h + .98f, x1 - .42f, y1 - .42f, h + 1.08f, k.gold);
        for (f32 x : {-1.10f, 1.10f}) {
            g.box(x - .28f, y0 + .10f, h + .12f, x + .28f, y0 + .70f, h + .66f, k.white);
            g.dome(x, y0 + .36f, h + .62f, .32f, .34f, .26f, k.roof);
            window(k, x, y0 + .10f, h + .22f, .32f, .40f);
        }
        chimney(k, x0 + .50f, 2.9f, h + .9f, .60f, k.brick);
        chimney(k, x1 - .50f, 2.9f, h + .9f, .60f, k.brick);
    } else
        mainRoof(k, x0 + .10f, y0 + .12f, x1 - .10f, y1 - .05f, h + .12f, .98f, false, wall);
    for (f32 x = x0; x <= x1 + .01f; x += .18f)
        if (std::fabs(x) > .60f) g.cyl(x, y0 - .06f, h + .12f, h + .34f, .030f, k.white);
    for (f32 e : {-1.f, 1.f}) g.box(e < 0 ? x0 - .04f : .56f, y0 - .12f, h + .32f, e < 0 ? -.56f : x1 + .04f, y0, h + .39f, k.white);
    for (f32 x : {-1.78f, -.58f, .58f, 1.78f}) {
        g.box(x - .08f, y0 - .14f, h + .10f, x + .08f, y0 + .02f, h + .44f, k.white);
        g.ell(x, y0 - .06f, h + .54f, .09f, .09f, .11f, k.gold);
    }
    gate(k, .02f, .50f, true);
    topiary(k, -1.12f, .62f, .80f, 1);
    topiary(k, 1.12f, .62f, .80f, 1);
    topiary(k, -1.72f, .56f, .66f, 2);
    topiary(k, 1.72f, .56f, .66f, 2);
    for (f32 e : {-1.f, 1.f}) garden(k, e < 0 ? -1.90f : .86f, .16f, e < 0 ? -.86f : 1.90f, .34f);
    if (k.race == 1) vines(k, x0, -1.0f, y0, h * .8f);
}

// ---------------------------------------------------------------- Lv6 時計塔とガラスの温室
static void richIron(Kit& k) {
    Grid& g = k.g;
    const f32 x0 = -1.86f, x1 = .62f, y0 = .98f, y1 = 3.40f, fl = .98f, h = .20f + fl * 3;
    const M wall = k.race == 1 || k.race == 6 ? k.plaster : k.brick;
    g.box(x0, y0, 0, x1, y1, h, wall);
    g.box(x0 - .05f, y0 - .06f, 0, x1 + .05f, y0 + .08f, .24f, k.stoneD);
    for (int f = 0; f < 3; f++) {
        const f32 z = .20f + fl * (f32)f;
        if (f) g.box(x0 - .04f, y0 - .06f, z - .05f, x1 + .04f, y0 + .05f, z + .05f, k.white);
        window(k, -.10f, y0, z + .24f, .34f, .56f, true);
        window(k, .34f, y0, z + .24f, .30f, .56f, true);
        // 張り出し窓の柱
        g.box(-1.74f, y0 - .28f, z + .02f, -1.02f, y0 + .05f, z + .94f, k.white);
        window(k, -1.56f, y0 - .28f, z + .22f, .28f, .58f);
        window(k, -1.20f, y0 - .28f, z + .22f, .28f, .58f);
        goldLine(k, -1.78f, -.98f, y0 - .29f, z + .95f, .022f);
    }
    g.box(x0 - .08f, y0 - .12f, h - .04f, x1 + .08f, y1 + .05f, h + .12f, k.white);
    if (k.s.roofShape == 4 || k.s.roofShape == 5 || k.s.roofShape == 6 || k.s.roofShape == 7)
        mainRoof(k, x0 + .06f, y0 + .06f, x1 - .06f, y1 - .05f, h + .10f, .95f, false, wall);
    else {
        g.hip(x0 - .02f, y0 - .04f, x1 + .02f, y1, h + .10f, .96f, .46f, k.roof);
        for (f32 x = x0 + .50f; x < x1 - .44f; x += .14f) g.beam({x, y0 + .48f, h + 1.02f}, {x, y0 + .48f, h + 1.22f}, .02f, k.gold, .006f);  // 棟の金の飾り
    }
    // 時計塔
    const f32 tx = -.62f, ty = y0 + .16f, tw = .40f, th = 4.62f;
    g.box(tx - tw, ty - tw, 0, tx + tw, ty + tw, th, wall);
    for (f32 e : {-1.f, 1.f}) g.box(tx + e * tw - .06f, ty - tw - .03f, .2f, tx + e * tw + .06f, ty - tw + .06f, th, k.white);
    g.box(tx - tw - .08f, ty - tw - .08f, th - .06f, tx + tw + .08f, ty + tw + .08f, th + .08f, k.white);
    goldLine(k, tx - tw - .08f, tx + tw + .08f, ty - tw - .08f, th + .09f, .025f);
    g.fill({tx - .30f, ty - tw - .07f, th - .78f}, {tx + .30f, ty - tw + .02f, th - .14f}, [&](vec3 p) {
        const f32 d = std::hypot(p.x - tx, p.z - (th - .46f));
        return d < .24f ? (int)k.winLit : (d < .29f ? (int)k.gold : -1);
    });
    g.beam({tx, ty - tw - .09f, th - .46f}, {tx, ty - tw - .09f, th - .29f}, .022f, k.dark);
    g.beam({tx, ty - tw - .09f, th - .46f}, {tx + .12f, ty - tw - .09f, th - .52f}, .022f, k.dark);
    door(k, tx, ty - tw, .10f, .52f, .98f, 2);
    g.box(tx - .46f, ty - tw - .34f, 1.16f, tx + .46f, ty - tw, 1.24f, k.metalD);
    goldLine(k, tx - .46f, tx + .46f, ty - tw - .33f, 1.24f, .022f);
    window(k, tx, ty - tw, 1.62f, .26f, .60f);
    window(k, tx, ty - tw, 2.70f, .26f, .60f);
    if (k.race == 6)
        g.dome(tx, ty, th + .06f, .46f, .46f, .80f, k.roof);
    else if (k.race == 4)
        g.dome(tx, ty, th + .06f, .44f, .44f, .62f, k.accent);
    else if (k.race == 5)
        g.pagoda(tx - .62f, ty - .62f, tx + .62f, ty + .62f, th + .04f, .84f, .24f, k.roof);
    else
        g.hip(tx - .50f, ty - .50f, tx + .50f, ty + .50f, th + .06f, .92f, .46f, k.roof);
    finial(k, tx, ty, th + (k.race == 4 ? .62f : .84f), .95f);
    // ガラスの温室
    const f32 gx = 1.30f, gy = 2.05f, gr = .66f;
    g.cyl(gx, gy, 0, .26f, gr + .06f, k.white);
    g.fill({gx - gr, gy - gr, .22f}, {gx + gr, gy + gr, 2.25f}, [&](vec3 p) {
        const f32 r = std::hypot(p.x - gx, p.y - gy), R = p.z < 1.35f ? gr : gr * std::sqrt(tmax(0.f, 1 - sq((p.z - 1.35f) / .78f)));
        if (r > R) return -1;
        const f32 a = std::atan2(p.y - gy, p.x - gx) * 16 / TAU;
        const bool frame = std::fabs(fract(a) - .5f) > .40f || std::fabs(p.z - 1.35f) < .05f || std::fabs(p.z - .80f) < .03f;
        return r > R - .09f ? (int)(frame ? k.white : k.glass) : -1;
    });
    finial(k, gx, gy, 2.10f, .8f);
    g.leaves(gx - .1f, gy - .60f, .42f, .20f, .16f, k.green, k.flower(0));
    g.leaves(gx + .3f, gy - .56f, .40f, .18f, .15f, k.green, k.flower(1));
    if (k.race != 7) chimney(k, -1.42f, 2.8f, h + .7f, .62f, k.brick);
    gate(k, .02f, .56f, true);
    lampPost(k, -.86f, .26f, 0);
    lampPost(k, .86f, .26f, 0);
    fountain(k, 1.36f, .74f, .66f);
    topiary(k, -1.40f, .42f, .66f, 2);
    topiary(k, .22f, .52f, .58f, 1);
    path(k, .10f, .60f, .22f, k.stone);
}

// ---------------------------------------------------------------- Lv7 段々の高級アパート
static void richDeco(Kit& k) {
    Grid& g = k.g;
    const f32 X[3] = {1.88f, 1.46f, .98f}, Y[3] = {.92f, 1.22f, 1.56f}, Z[4] = {.0f, 2.60f, 4.34f, 5.55f}, fl = .86f, y1 = 3.42f;
    for (int s = 0; s < 3; s++) {
        const f32 w = X[s], y = Y[s], z0 = Z[s], z1 = Z[s + 1];
        g.box(-w, y, z0, w, y1, z1, k.modern);
        const int n = s == 0 ? 4 : (s == 1 ? 3 : 2);
        for (int i = 0; i <= n; i++) {  // 金の縦線
            const f32 x = lerp(-w + .06f, w - .06f, (f32)i / (f32)n);
            g.box(x - .07f, y - .07f, z0, x + .07f, y + .05f, z1 + .16f, k.modern2);
            g.box(x - .022f, y - .10f, z0 + .1f, x + .022f, y - .05f, z1 + .24f, k.gold);
        }
        for (f32 z = z0 + (s ? .06f : .98f); z < z1 - .5f; z += fl)
            for (int i = 0; i < n; i++) {
                const f32 a = lerp(-w + .06f, w - .06f, (f32)i / (f32)n), b = lerp(-w + .06f, w - .06f, (f32)(i + 1) / (f32)n);
                g.box(a + .10f, y - .02f, z + .08f, b - .10f, y + .05f, z + .66f, k.glassWall());
                g.box(a + .08f, y - .05f, z + .66f, b - .08f, y + .03f, z + .72f, k.accent);
            }
        g.box(-w - .05f, y - .09f, z1 - .04f, w + .05f, y1 + .04f, z1 + .10f, k.white);
        goldLine(k, -w - .05f, w + .05f, y - .10f, z1 + .06f, .03f);
        if (s < 2)  // 段の上の庭
            for (int i = 0; i < 7; i++) {
                const f32 x = lerp(-w + .14f, w - .14f, (f32)i / 6.f);
                if (i % 3 == 1 && std::fabs(x) > X[s + 1])
                    k.g.leaves(x, y + .16f, z1 + .30f, .20f, .26f, k.green, k.greenB);
                else
                    k.g.leaves(x, y + .13f, z1 + .18f, .17f, .13f, k.green, k.flower(i & 1));
            }
    }
    // 玄関のひさしと車寄せ
    g.box(-.60f, Y[0] - .05f, .04f, .60f, Y[0] + .05f, .84f, k.glassWall());
    door(k, 0, Y[0] - .05f, .04f, .56f, .80f, 3);
    g.fill({-.86f, Y[0] - .66f, .86f}, {.86f, Y[0], 1.0f}, [&](vec3 p) { return sq(p.x / .86f) + sq((p.y - Y[0]) / .66f) < 1 ? (int)(p.z > .96f ? k.gold : k.white) : -1; });
    g.box(-.60f, Y[0] - .45f, .82f, .60f, Y[0], .86f, k.winLit);
    g.box(-.30f, .10f, 0, .30f, Y[0], .03f, k.cloth);
    for (f32 e : {-1.f, 1.f}) window(k, e * 1.22f, Y[0], .16f, .86f, .66f);
    // 頂上のプールと冠
    pool(k, -.80f, 1.72f, .20f, 2.40f, Z[3] + .10f);
    g.box(.34f, 2.0f, Z[3], .90f, 3.2f, Z[3] + .62f, k.glassWall());
    g.box(.30f, 1.96f, Z[3] + .60f, .94f, 3.24f, Z[3] + .70f, k.gold);
    raceCrown(k, -.30f, 2.9f, Z[3] + .08f, .55f);
    raceDeco(k, -X[0], X[0], Y[0], Z[1]);
    for (f32 e : {-1.f, 1.f}) {
        topiary(k, e * .84f, .50f, .72f, 1);
        lampPost(k, e * 1.92f, .16f, 1);
        planter(k, e * 1.38f, .30f);
    }
}

// ---------------------------------------------------------------- Lv8 空中プールの高級マンション
static void richTower(Kit& k) {
    Grid& g = k.g;
    const f32 fl = .80f, cy = 2.30f;
    g.box(-1.94f, .78f, 0, 1.94f, 3.62f, .92f, k.modern2);
    g.box(-1.80f, .74f, .10f, 1.80f, .84f, .74f, k.glassWall());
    g.box(-2.0f, .68f, .88f, 2.0f, 3.66f, 1.02f, k.white);
    goldLine(k, -2.0f, 2.0f, .67f, .95f, .03f);
    // 1 階ずつ向きのずれる丸い床と、ガラスの壁
    const int n = 9;
    for (int f = 0; f < n; f++) {
        const f32 z = 1.02f + fl * (f32)f, t = (f32)f / (f32)(n - 1), r = lerp(1.62f, 1.12f, t), ox = .24f * std::sin((f32)f * .75f), oy = cy + .10f * std::cos((f32)f * .75f);
        auto shape = [&](vec3 p, f32 R) {  // 角の丸い四角
            const f32 dx = tmax(0.f, std::fabs(p.x - ox) - R * .52f), dy = tmax(0.f, std::fabs(p.y - oy) - R * .36f);
            return dx * dx + dy * dy < sq(R * .48f);
        };
        g.fill({ox - r, oy - r, z}, {ox + r, oy + r, z + fl}, [&](vec3 p) { return shape(p, r - .22f) ? (int)k.glassWall() : -1; });
        g.fill({ox - r - .1f, oy - r - .1f, z - .08f}, {ox + r + .1f, oy + r + .1f, z + .05f}, [&](vec3 p) { return shape(p, r + .06f) ? (int)k.white : -1; });
        g.fill({ox - r - .1f, oy - r - .1f, z - .03f}, {ox + r + .1f, oy, z + .015f}, [&](vec3 p) { return shape(p, r + .09f) && !shape(p, r + .02f) ? (int)k.gold : -1; });
        g.fill({ox - r - .1f, oy - r - .1f, z + .05f}, {ox + r + .1f, oy, z + .27f}, [&](vec3 p) { return shape(p, r + .03f) && !shape(p, r - .02f) ? (int)k.railM() : -1; });
        for (int i = 0; i < 3; i++) {
            const u32 q = hash3(f, i, k.race, 61);
            const f32 x = ox + ((f32)i - 1) * r * .62f, y = oy - r * .84f + .16f + std::fabs((f32)i - 1) * .10f;
            if (q % 3 == 0) k.g.leaves(x, y, z + .20f, .15f, .15f, k.green, k.flower((int)(q >> 4) & 1));
        }
    }
    const f32 h = 1.02f + fl * n;
    g.fill({-1.3f, cy - 1.2f, h - .06f}, {1.3f, cy + 1.2f, h + .10f}, [&](vec3 p) { return sq(p.x / 1.22f) + sq((p.y - cy) / 1.05f) < 1 ? (int)k.white : -1; });
    pool(k, -.90f, cy - .72f, .30f, cy - .10f, h + .08f);
    g.leaves(.70f, cy - .40f, h + .34f, .24f, .26f, k.green, k.greenB);
    g.leaves(-.70f, cy + .30f, h + .38f, .26f, .30f, k.green, k.flower(0));
    raceCrown(k, .20f, cy + .42f, h + .08f, .72f);
    // 玄関と水の庭
    g.box(-.70f, .30f, .66f, .70f, .84f, .76f, k.white);
    g.box(-.64f, .34f, .63f, .64f, .80f, .66f, k.winLit);
    goldLine(k, -.70f, .70f, .30f, .71f, .035f);
    for (f32 e : {-.62f, .62f}) g.cyl(e, .36f, 0, .66f, .04f, k.gold);
    door(k, 0, .74f, .04f, .54f, .60f, 3);
    for (f32 e : {-1.f, 1.f}) {
        g.box(e < 0 ? -1.94f : .86f, .10f, 0, e < 0 ? -.86f : 1.94f, .52f, .10f, k.white);
        g.box(e < 0 ? -1.87f : .93f, .17f, .05f, e < 0 ? -.93f : 1.87f, .45f, .11f, k.water);
        topiary(k, e * 1.40f, .30f, .62f, 0);
    }
    sign(k, 0, .68f, 1.14f, .26f);
}

void richHouse(Kit& k, int lv) {
    Grid& g = k.g;
    switch (lv) {
        case 1: richTent(k); break;
        case 2: richHut(k); break;
        case 3: richCottage(k); break;
        case 4: richStone(k); break;
        case 5:
            g.depthY = .55f;
            richVilla(k);
            break;
        case 6:
            g.depthY = .5f;
            richIron(k);
            break;
        case 7:
            g.depthY = .5f;
            richDeco(k);
            break;
        case 8:
            g.depthY = .4f;
            richTower(k);
            break;
        default:
            g.depthY = .35f;
            richSky(k, lv);
            break;
    }
}

}  // namespace gb::vox
