// 住居 Lv1..8 (Lv9 以上は models_sky.cpp)
#include "tools/artgen/parts.h"

namespace gb::vox {
using art::HOUSE_VARIANTS;

void skyTower(Kit& k, int var);
void skyGarden(Kit& k, int var);
void futureMansion(Kit& k, int var);
void celestial(Kit& k, int var);

// ---------------------------------------------------------------- Lv1 天幕
void tentBody(Kit& k, f32 sx, f32 cy, f32 s) {
    Grid& g = k.g;
    auto X = [&](f32 v) { return sx + v * s; };
    auto Y = [&](f32 v) { return cy + v * s; };
    switch (k.s.tent) {
        case 0:  // 三角天幕
            g.gableY(X(-1.15f), Y(-1.1f), X(1.15f), Y(1.0f), 0, 1.75f * s, k.cloth2, .10f);
            g.gableY(X(-1.19f), Y(-1.16f), X(1.19f), Y(-.98f), 0, 1.80f * s, k.cloth, .14f);
            g.fill({X(-.9f), Y(-1.0f), 0}, {X(.9f), Y(.8f), 1.5f * s},
                [&](vec3 p) { return p.z < (1.5f - std::fabs(p.x - sx) / s * 1.55f) * s && p.y > Y(-.9f) ? (int)k.dark : -1; });
            g.gableY(X(-1.15f), Y(-1.1f), X(1.15f), Y(1.0f), 0, 1.75f * s, k.cloth2, .10f);
            g.beam({X(-.95f), Y(-1.14f), 0}, {X(.12f), Y(-1.14f), 1.95f * s}, .05f, k.woodD);
            g.beam({X(.95f), Y(-1.14f), 0}, {X(-.12f), Y(-1.14f), 1.95f * s}, .05f, k.woodD);
            for (f32 e : {-1.f, 1.f})
                for (f32 y : {-.7f, .3f}) {
                    g.beam({X(e * .8f), Y(y), .5f * s}, {X(e * 1.45f), Y(y - .05f), .02f}, .018f, k.wood);
                    g.box(X(e * 1.45f) - .03f, Y(y - .05f) - .03f, 0, X(e * 1.45f) + .03f, Y(y - .05f) + .03f, .12f, k.woodD);
                }
            g.box(X(-.4f), Y(-1.5f), 0, X(.4f), Y(-1.05f), .04f, k.cloth);  // 敷物
            break;
        case 1:  // 葉と若木の庵
            for (int i = 0; i < 9; i++) {
                f32 a = (f32)i / 8.f * PI;
                g.beam({X(std::cos(a) * 1.25f), Y(-.1f - std::sin(a) * 1.0f), 0}, {X(0), Y(-.05f), 1.85f * s}, .055f, k.woodD);
            }
            g.fill({X(-1.4f), Y(-1.4f), 0}, {X(1.4f), Y(1.3f), 1.9f * s}, [&](vec3 p) {
                f32 px = (p.x - sx) / s, py = (p.y - cy) / s, pz = p.z / s, d = std::sqrt(sq(px / 1.35f) + sq(py / 1.25f)),
                    top = 1.8f * std::sqrt(tmax(0.f, 1 - d));
                bool door = std::fabs(px) < .32f * (1.15f - pz) + .1f && pz < .95f && py < -.3f;
                return pz < top && pz > top - .22f && !door ? (int)k.thatch : -1;
            });
            g.box(X(-.30f), Y(-.8f), 0, X(.30f), Y(-.4f), .9f * s, k.dark);
            for (int i = 0; i < 5; i++) {
                f32 a = PI + (f32)(i + .5f) / 5.f * PI;
                g.ell(X(std::cos(a) * 1.0f), Y(std::sin(a) * .95f), (i & 1 ? .8f : .55f) * s, .07f, .07f, .07f, k.flower(i & 1));
            }
            break;
        case 2:  // 石積みの半地下
            g.ring(sx, cy, 0, .70f * s, 1.30f * s, .30f * s, k.stone);
            g.cyl(sx, cy, .60f * s, 1.35f * s, 1.42f * s, k.cloth2, .25f * s);
            g.cyl(sx, cy, 1.3f * s, 1.55f * s, .22f * s, k.stoneD);
            for (int i = 0; i < 6; i++) {
                f32 a = PI + (f32)i / 5.f * PI;
                g.beam({X(std::cos(a) * .3f), Y(std::sin(a) * .3f), 1.36f * s}, {X(std::cos(a) * 1.42f), Y(std::sin(a) * 1.42f), .66f * s}, .035f,
                    k.woodD);
            }
            g.box(X(-.30f), Y(-1.5f), 0, X(.30f), Y(-.9f), .62f * s, k.dark);
            for (f32 e : {-1.f, 1.f}) g.box(X(e * .35f) - .07f, Y(-1.38f), 0, X(e * .35f) + .07f, Y(-1.1f), .78f * s, k.stoneD);
            g.box(X(-.50f), Y(-1.42f), .70f * s, X(.50f), Y(-1.08f), .88f * s, k.stoneD);
            g.box(X(-.12f), Y(-1.45f), .74f * s, X(.12f), Y(-1.40f), .84f * s, k.gold);
            break;
        case 3: {  // 革と骨のとんがり天幕
            g.cyl(sx, cy, 0, 2.05f * s, 1.35f * s, k.cloth2, .12f * s);
            for (int i = 0; i < 6; i++) {
                f32 a = (f32)i * TAU / 6 + .3f;
                g.beam({X(-std::cos(a) * .10f), Y(-std::sin(a) * .1f), 1.9f * s}, {X(std::cos(a) * .36f), Y(std::sin(a) * .36f), 2.5f * s}, .045f,
                    k.bone);
            }
            g.fill({X(-.40f), Y(-1.5f), 0}, {X(.40f), Y(-.4f), 1.1f * s}, [&](vec3 p) {
                return std::fabs(p.x - sx) < .36f * s * (1 - p.z / (1.15f * s))
                        && g.get((int)((p.x - g.lo.x) * g.R), (int)((p.y - g.lo.y) * g.R), (int)((p.z - g.lo.z) * g.R))
                    ? (int)k.dark
                    : -1;
            });
            g.ring(sx, cy, .55f * s, .68f * s, 1.12f * s, .14f, k.cloth);
            g.ring(sx, cy, .45f * s, .50f * s, 1.15f * s, .10f, k.accent);
            for (f32 e : {-1.f, 1.f}) {
                g.beam({X(e * .5f), Y(-1.35f), 0}, {X(e * .78f), Y(-1.4f), .95f * s}, .06f, k.bone, .015f);
                g.beam({X(e * .5f), Y(-1.35f), 0}, {X(e * .3f), Y(-1.38f), 1.0f * s}, .05f, k.bone, .02f);
            }
        } break;
        case 4:  // 葦の丸屋根
            g.dome(sx, cy, 0, 1.35f * s, 1.15f * s, 1.35f * s, k.thatch);
            for (int i = 0; i < 3; i++) {
                f32 z = (.25f + (f32)i * .36f);
                g.torus(sx, cy, z * s, 1.32f * s * std::sqrt(1 - sq(z / 1.36f)), .045f, k.woodD);
            }
            g.box(X(-.30f), Y(-1.3f), 0, X(.30f), Y(-.7f), .74f * s, k.dark);
            g.box(X(-.44f), Y(-1.38f), .70f * s, X(.44f), Y(-.8f), .82f * s, k.cloth);
            for (f32 e : {-1.f, 1.f}) {
                g.box(X(e * .40f) - .04f, Y(-1.36f), 0, X(e * .40f) + .04f, Y(-1.26f), .74f * s, k.woodD);
                g.cyl(X(e * .8f), Y(-1.15f), 0, .3f, .13f, k.brick, .09f);
            }
            break;
        case 5:  // 丸い移動天幕
            g.cyl(sx, cy, 0, .90f * s, 1.28f * s, k.cloth2);
            g.cyl(sx, cy, .88f * s, 1.55f * s, 1.38f * s, k.cloth, .30f * s);
            g.cyl(sx, cy, 1.52f * s, 1.72f * s, .30f * s, k.woodD);
            g.ring(sx, cy, .28f * s, .40f * s, 1.31f * s, .10f, k.accent);
            g.ring(sx, cy, .74f * s, .82f * s, 1.31f * s, .10f, k.ridge);
            for (int i = 0; i < 9; i++) {
                f32 a = PI + (f32)i / 8.f * PI;
                g.beam({X(std::cos(a) * .3f), Y(std::sin(a) * .3f), 1.56f * s}, {X(std::cos(a) * 1.36f), Y(std::sin(a) * 1.36f), .92f * s}, .025f,
                    k.gold);
            }
            g.box(X(-.34f), Y(-1.38f), 0, X(.34f), Y(-1.0f), .84f * s, k.ridge);
            g.box(X(-.26f), Y(-1.42f), 0, X(.26f), Y(-1.3f), .74f * s, k.doorM);
            break;
        case 6:  // 貝殻の家
            g.fill({X(-1.45f), Y(-1.4f), 0}, {X(1.45f), Y(1.2f), 1.8f * s}, [&](vec3 p) {
                f32 px = (p.x - sx) / s, py = (p.y - cy) / s, pz = p.z / s, a = std::atan2(px, 1.0f - py), rib = std::fabs(std::sin(a * 7)) * .12f;
                return sq(px / 1.35f) + sq(py / 1.2f) + sq(pz / (1.45f + rib)) <= 1 ? (int)k.roof : -1;
            });
            g.fill({X(-.42f), Y(-1.4f), 0}, {X(.42f), Y(-.6f), .85f * s}, [&](vec3 p) {
                f32 d = sq((p.x - sx) / (.36f * s)) + sq(p.z / (.80f * s));
                return d < 1 && p.y > Y(-1.3f) ? (int)k.dark : -1;
            });
            g.ell(X(.95f), Y(-1.1f), .12f, .16f, .12f, .12f, k.accent);
            g.ell(X(-.95f), Y(-1.15f), .08f, .12f, .10f, .08f, k.white);
            for (int i = 0; i < 4; i++)
                g.beam({X(-1.25f), Y(-.6f + (f32)i * .1f), 0}, {X(-1.35f - (f32)i * .06f), Y(-.6f), .4f + (f32)(i & 1) * .15f}, .035f, k.flower(0));
            break;
        default:  // くず鉄の小屋
            g.box(X(-1.1f), Y(-.9f), 0, X(1.1f), Y(.8f), 1.15f * s, k.wood);
            g.fill({X(-1.25f), Y(-1.05f), 1.1f * s}, {X(1.25f), Y(.95f), 1.65f * s}, [&](vec3 p) {
                f32 z = 1.15f * s + (p.x - X(-1.25f)) * .14f;
                return p.z >= z && p.z < z + .10f ? (int)k.thatch : -1;
            });
            g.box(X(-.32f), Y(-.95f), 0, X(.32f), Y(-.8f), .86f * s, k.dark);
            g.box(X(-.40f), Y(-.98f), 0, X(-.30f), Y(-.85f), .92f * s, k.metal);
            g.box(X(.30f), Y(-.98f), 0, X(.40f), Y(-.85f), .92f * s, k.metal);
            g.cyl(X(.8f), Y(.4f), 1.2f * s, 2.1f * s, .10f, k.metalD);
            g.cyl(X(.8f), Y(.4f), 2.1f * s, 2.18f * s, .16f, k.metal);
            g.ell(X(-.65f), Y(-.92f), .74f * s, .12f, .07f, .12f, k.neon);
            g.torus(X(-.65f), Y(-.93f), .74f * s, .14f, .03f, k.accent, 1);
            for (int i = 0; i < 3; i++)
                g.box(X(.5f + (f32)i * .18f), Y(-.96f), .3f, X(.62f + (f32)i * .18f), Y(-.86f), .7f, i & 1 ? k.accent : k.metalD);
            break;
    }
}
static void tent(Kit& k, int var) {
    if (var == 2) {
        tentBody(k, -.75f, 2.7f, .72f);
        tentBody(k, .72f, 1.75f, .80f);
    } else
        tentBody(k, var ? -.15f : .1f, 2.0f, 1.f);
    campfire(k, var == 1 ? 1.35f : -1.45f, .45f, .8f);
    if (k.g.R >= 30) {
        f32 x = var == 1 ? 1.35f : -1.45f;
        for (f32 e : {-.26f, .26f}) k.g.beam({x + e, .45f, 0}, {x, .45f, .72f}, .02f, k.woodD);
        k.g.ell(x, .45f, .44f, .09f, .09f, .08f, k.metalD);
    }  // 吊り鍋
    if (var == 1) {
        crate(k, -1.55f, 1.1f, 0, .36f);
        log(k, -1.5f, .5f, .6f);
        hideRack(k, -1.2f, .35f);
    } else if (var == 0) {
        log(k, 1.35f, .55f, .7f);
        barrel(k, 1.6f, 1.3f, 0, .8f);
        jar(k, 1.0f, .35f, .8f);
    } else {
        jar(k, 1.6f, .5f, 1.f);
        jar(k, 1.35f, .35f, .7f);
        hideRack(k, .3f, .35f);
    }
}

// ---------------------------------------------------------------- Lv2 草ぶき
static void hut(Kit& k, int var) {
    Grid& g = k.g;
    f32 x = var ? .2f : -.15f;
    bool round = k.race == 3 || k.race == 4 || k.race == 6 || (k.race == 0 && var == 1) || (k.race == 5 && var == 0) || (k.race == 1 && var == 2);
    M wall = k.race == 2 ? k.stone : (k.race == 7 ? k.brick : (k.race == 4 || k.race == 3 || k.race == 1 ? k.plaster : k.wood));
    f32 b = 0;
    if (var == 2) {  // 高床
        b = .42f;
        for (f32 px : {-1.2f, -.4f, .4f, 1.2f})
            for (f32 y : {1.0f, 2.9f}) g.box(x + px - .06f, y - .06f, 0, x + px + .06f, y + .06f, b, k.woodD);
        g.box(x - 1.4f, .7f, b - .06f, x + 1.4f, 3.1f, b + .04f, k.wood);
        for (int i = 0; i < 4; i++) g.box(x - .75f, .34f + (f32)i * .09f, 0, x - .15f, .44f + (f32)i * .09f, b * (f32)(i + 1) / 4.f, k.woodD);
        fence(k, x - 1.35f, x + 1.35f, .76f, 0);  // 余白
        for (f32 px = x + .1f; px <= x + 1.36f; px += .21f) g.box(px - .025f, .72f, b, px + .025f, .77f, b + .26f, k.woodD);
        g.box(x + .1f, .72f, b + .24f, x + 1.36f, .77f, b + .29f, k.woodD);
    }
    if (round) {
        g.cyl(x, 2.0f, b, b + 1.05f, 1.18f, wall);
        g.ring(x, 2.0f, b, b + .14f, 1.24f, .1f, k.stoneD);
        if (k.race == 6) {
            g.dome(x, 2.0f, b + .95f, 1.45f, 1.35f, 1.25f, k.roof);
            g.ell(x, 2.0f, b + 2.2f, .14f, .14f, .14f, k.white);
        } else if (k.race == 4) {
            g.dome(x, 2.0f, b + .95f, 1.35f, 1.30f, .95f, k.thatch);
            g.cyl(x, 2.0f, b + 1.80f, b + 2.05f, .16f, k.accent);
            g.ring(x, 2.0f, b + .82f, b + .94f, 1.22f, .08f, k.accent);
        } else {
            g.cyl(x, 2.0f, b + .92f, b + 2.25f, 1.55f, k.thatch, .10f);
            g.cyl(x, 2.0f, b + 2.16f, b + 2.36f, .16f, k.woodD);
            g.ring(x, 2.0f, b + 1.42f, b + 1.48f, 1.02f, .08f, k.woodD);
            if (k.race == 3)
                for (int i = 0; i < 5; i++) {
                    f32 a = PI + (f32)i / 4.f * PI;
                    g.beam({x + std::cos(a) * 1.4f, 2 + std::sin(a) * 1.4f, b + 1.0f}, {x + std::cos(a) * 1.75f, 2 + std::sin(a) * 1.6f, b + 1.45f},
                        .06f, k.bone, .015f);
                }
        }
        door(k, x, .84f, b, .54f, .92f, 0);
        window(k, x + .72f, 1.05f, b + .42f, .26f, .30f);
        window(k, x - .74f, 1.07f, b + .42f, .24f, .28f);
    } else {
        g.box(x - 1.25f, 1.05f, b, x + 1.25f, 2.95f, b + 1.1f, wall);
        for (f32 px : {x - 1.25f, x + 1.17f}) g.box(px, .98f, b, px + .12f, 1.12f, b + 1.15f, k.woodD);
        g.box(x - 1.28f, .99f, b, x + 1.28f, 1.1f, b + .12f, k.stoneD);
        if (k.s.roofShape == 5 || k.s.roofShape == 1)
            g.pagoda(x - 1.6f, .62f, x + 1.6f, 3.35f, b + 1.05f, 1.2f, .22f, k.thatch);
        else if (k.s.roofShape == 7) {
            g.box(x - 1.4f, .85f, b + 1.1f, x + 1.4f, 3.1f, b + 1.24f, k.thatch);
            g.cyl(x + .8f, 2.4f, b + 1.2f, b + 2.1f, .13f, k.metal);
            g.dome(x - .4f, 2.0f, b + 1.2f, .45f, .45f, .4f, k.glass);
            g.torus(x - .4f, 2.0f, b + 1.24f, .47f, .05f, k.accent);
        } else if (var == 1) {
            g.gableY(x - 1.55f, .72f, x + 1.55f, 3.25f, b + 1.0f, 1.4f, k.thatch, .30f);
            g.gableY(x - 1.25f, 1.05f, x + 1.25f, 2.9f, b + 1.05f, 1.08f, wall);
            g.gableY(x - 1.58f, .68f, x + 1.58f, .82f, b + 1.0f, 1.44f, k.woodD, .12f);
        } else {
            g.gableX(x - 1.5f, .65f, x + 1.5f, 3.35f, b + .92f, 1.30f, k.thatch);
            g.box(x - 1.52f, 1.93f, b + 2.16f, x + 1.52f, 2.07f, b + 2.30f, k.thatch);
            for (int i = 0; i < 6; i++) {
                f32 px = x - 1.3f + (f32)i * .52f;
                g.beam({px, 1.86f, b + 2.24f}, {px + .06f, 2.14f, b + 2.24f}, .035f, k.woodD);
            }  // 棟押さえ
        }
        door(k, x - .45f, 1.05f, b, .52f, .94f, 0);
        window(k, x + .55f, 1.05f, b + .42f, .36f, .34f);
    }
    fence(k, -1.85f, 1.85f, .12f, .30f);
    if (var == 1) {
        hay(k, -1.45f, 1.0f, .8f);
        garden(k, 1.0f, .32f, 1.8f, .8f);
        jar(k, 1.65f, 1.3f, 1.f);
    } else {
        barrel(k, 1.62f, 1.2f, 0, 1);
        garden(k, -1.85f, .32f, -.95f, .8f);
        jar(k, 1.45f, .75f, .8f);
        woodpile(k, -1.72f, 1.9f);
    }
}

// ---------------------------------------------------------------- 様式ごとの本屋根
void mainRoof(Kit& k, f32 x0, f32 y0, f32 x1, f32 y1, f32 z, f32 h, bool gableFront, M gableWall) {
    Grid& g = k.g;
    f32 o = .22f, cx = (x0 + x1) * .5f, cy = (y0 + y1) * .5f;
    switch (k.s.roofShape) {
        case 0:
            if (gableFront) {
                g.gableY(x0, y0, x1, y1, z, h * .92f, gableWall);
                g.gableY(x0 - o, y0 - o, x1 + o, y1 + o, z - .10f, h + .10f, k.roof, .20f);
                g.gableY(x0 - o - .03f, y0 - o - .06f, x1 + o + .03f, y0 - o + .06f, z - .12f, h + .15f, k.trim, .13f);  // 破風板
                g.box(cx - .05f, y0 - o, z + h - .03f, cx + .05f, y1 + o, z + h + .06f, k.ridge);
                if (g.R >= 30) {
                    g.box(cx - .05f, y0 - .03f, z, cx + .05f, y0 + .03f, z + h * .85f, k.woodD);
                    g.box(lerp(x0, cx, .35f), y0 - .03f, z + h * .30f, lerp(x1, cx, .35f), y0 + .03f, z + h * .38f, k.woodD);
                }
            } else {
                g.gableX(x0 - o, y0 - o - .06f, x1 + o, y1 + o, z - .12f, h, k.roof);
                g.box(x0 - o - .02f, cy - .11f, z + h - .22f, x1 + o + .02f, cy + .05f, z + h - .06f, k.ridge);  // 棟
                g.box(x0 - o - .02f, y0 - o - .10f, z - .16f, x1 + o + .02f, y0 - o, z - .06f, k.trim);          // 鼻隠し
                for (f32 ex : {x0 - o - .04f, x1 + o - .05f}) g.gableX(ex, y0 - o - .08f, ex + .09f, y1 + o, z - .10f, h + .06f, k.trim, .10f);
            }
            break;
        case 1:
            g.pagoda(x0 - .35f, y0 - .35f, x1 + .35f, y1 + .3f, z - .04f, h * 1.05f, .34f, k.roof);
            g.beam({cx, cy, z + h * .9f}, {cx + .1f, cy, z + h * 1.5f}, .05f, k.woodD);
            g.leaves(cx + .12f, cy, z + h * 1.55f, .30f, .24f, k.green, k.greenB);
            for (int i = 0; i < 4; i++)
                g.leaves(lerp(x0, x1, ((f32)i + .4f) / 4.f), y0 - .24f + (f32)(i & 1) * .1f, z + .10f + (f32)(i & 1) * .22f, .15f, .10f, k.green,
                    k.flower(i & 1));
            for (f32 ex : {x0 - .33f, x1 + .33f})
                g.beam({ex, y0 - .33f, z + .28f}, {ex + (ex < cx ? -.14f : .14f), y0 - .38f, z + .62f}, .05f, k.woodD, .015f);
            break;
        case 2:
            g.hip(x0 - o, y0 - o, x1 + o, y1 + o, z, h * .62f, (y1 - y0) * .34f, k.roof);
            g.box(x0 - o - .03f, y0 - o - .03f, z - .10f, x1 + o + .03f, y1 + o + .03f, z + .06f, k.stoneD);
            g.box(cx - .45f, cy - .12f, z + h * .58f, cx + .45f, cy + .12f, z + h * .72f, k.metal);
            for (int i = 0; i < 5; i++) {
                f32 x = lerp(x0 - .1f, x1 + .1f, (f32)i / 4.f);
                g.box(x - .06f, y0 - o - .07f, z - .20f, x + .06f, y0 - o + .04f, z - .04f, k.woodD);
            }
            for (f32 s : {-1.f, 1.f})
                g.beam({cx + s * ((x1 - x0) * .5f + o), y0 - o, z + .06f},
                    {cx + s * ((x1 - x0) * .5f + o - (y1 - y0) * .34f), y0 - o + (y1 - y0) * .34f, z + h * .62f}, .05f, k.metal);
            break;
        case 3: {
            g.fill({x0 - o, y0 - o, z - .06f}, {x1 + o, y1 + o, z + h * 1.35f}, [&](vec3 p) {
                f32 t = sat((p.z - z) / (h * 1.35f)), w = std::pow(1 - t, 1.5f);
                return std::fabs(p.x - cx) <= ((x1 - x0) * .5f + o) * w && std::fabs(p.y - cy) <= ((y1 - y0) * .5f + o) * w ? (int)k.roof : -1;
            });
            g.beam({cx, cy, z + h * 1.1f}, {cx, cy, z + h * 1.6f}, .05f, k.bone, .02f);
            for (f32 sx : {x0 - .1f, x1 + .1f}) {
                g.beam({sx, y0 - .1f, z}, {sx + (sx < cx ? -.18f : .18f), y0 - .18f, z + .55f}, .07f, k.bone, .02f);
                g.beam({sx, y0 - .2f, z - .1f}, {cx + (sx - cx) * .25f, cy - (cy - y0) * .25f, z + h * .62f}, .045f, k.woodD);
            }
            g.box(x0 - o, y0 - o - .04f, z - .10f, x1 + o, y0 - o + .06f, z + .02f, k.woodD);
            if (g.R >= 30) {
                g.ell(cx, y0 - o - .03f, z + .02f, .12f, .09f, .12f, k.bone);
                for (f32 s : {-1.f, 1.f}) {
                    g.ell(cx + s * .045f, y0 - o - .11f, z + .03f, .025f, .03f, .03f, k.dark);
                    g.beam({cx + s * .09f, y0 - o - .02f, z + .08f}, {cx + s * .26f, y0 - o - .05f, z + .24f}, .03f, k.bone, .01f);
                }
            }  // 獣の頭骨飾り
        } break;
        case 4:
            g.box(x0 - .08f, y0 - .08f, z - .02f, x1 + .08f, y1 + .08f, z + .26f, k.plaster);
            g.box(x0 + .10f, y0 + .10f, z + .10f, x1 - .10f, y1 - .10f, z + .30f, k.roofPlain);
            g.box(x0 - .10f, y0 - .10f, z + .10f, x1 + .10f, y0 - .02f, z + .18f, k.accent);
            for (f32 sx = x0; sx < x1 + .05f; sx += .42f) g.box(sx - .07f, y0 - .1f, z + .24f, sx + .07f, y0 + .08f, z + .40f, k.plaster);
            g.dome(cx + .2f, cy + .25f, z + .24f, .58f, .58f, .50f, k.roof);
            g.cyl(cx + .2f, cy + .25f, z + .72f, z + .95f, .04f, k.gold);
            for (int i = 0; i < 6; i++)
                g.beam({lerp(x0, x1, ((f32)i + .5f) / 6.f), y0 - .24f, z - .10f}, {lerp(x0, x1, ((f32)i + .5f) / 6.f), y0 + .1f, z - .10f}, .045f,
                    k.woodD);  // 突き出た梁
            if (g.R >= 30) {
                for (f32 px : {x0 + .5f, x0 + .9f}) g.box(px - .02f, y0 + .3f, z + .3f, px + .02f, y0 + .34f, z + .8f, k.woodD);
                g.box(x0 + .35f, y0 + .2f, z + .78f, x0 + 1.05f, y0 + .8f, z + .83f, k.cloth);
            }
            break;
        case 5:
            g.pagoda(x0 - .42f, y0 - .42f, x1 + .42f, y1 + .35f, z - .04f, h, .36f, k.roof);
            g.box(x0 - .02f, cy - .08f, z + h * .96f, x1 + .02f, cy + .10f, z + h * 1.10f, k.ridge);
            for (f32 ex : {x0 - .02f, x1 + .02f})
                g.beam({ex, cy, z + h * 1.05f}, {ex + (ex < cx ? -.14f : .14f), cy, z + h * 1.32f}, .06f, k.gold, .02f);
            for (int i = 0; i < 9; i++) {
                f32 x = lerp(x0 - .3f, x1 + .3f, (f32)i / 8.f);
                g.box(x - .03f, y0 - .40f, z - .12f, x + .03f, y0, z - .04f, k.ridge);
            }  // 垂木
            for (f32 ex : {x0 - .36f, x1 + .36f}) {
                g.box(ex - .01f, y0 - .38f, z + .05f, ex + .01f, y0 - .36f, z + .22f, k.dark);
                g.ell(ex, y0 - .37f, z, .075f, .075f, .10f, k.winLit);
            }
            break;
        case 6: {
            f32 rx = (x1 - x0) * .5f + .15f, ry = (y1 - y0) * .5f + .15f;
            g.fill({cx - rx, cy - ry, z - .05f}, {cx + rx, cy + ry, z + h * 1.15f}, [&](vec3 p) {
                f32 a = std::atan2(p.x - cx, cy + ry - p.y), rib = std::fabs(std::sin(a * 6)) * .08f;
                return p.z >= z - .05f && sq((p.x - cx) / rx) + sq((p.y - cy) / ry) + sq((p.z - z) / (h * (1.05f + rib))) <= 1 ? (int)k.roof : -1;
            });
            g.box(x0 - .10f, y0 - .10f, z - .10f, x1 + .10f, y1 + .10f, z + .04f, k.white);
            g.ell(cx, cy, z + h * 1.08f, .13f, .13f, .13f, k.white);
            for (int i = 0; i < 7; i++) g.ell(lerp(x0, x1, (f32)i / 6.f), y0 - .10f, z - .04f, .07f, .05f, .07f, i & 1 ? k.accent : k.white);
        } break;
        default:
            g.box(x0 - .10f, y0 - .10f, z - .02f, x1 + .10f, y1 + .10f, z + .16f, k.roof);
            g.box(x0 + .25f, y0 + .45f, z + .16f, x1 - .55f, y1 - .35f, z + .46f, k.roof);
            g.dome(cx - .15f, cy, z + .42f, .42f, .42f, .42f, k.glass);
            g.torus(cx - .15f, cy, z + .46f, .44f, .05f, k.accent);
            g.cyl(x1 - .28f, y1 - .5f, z + .1f, z + .95f, .13f, k.metalD);
            g.cyl(x1 - .28f, y1 - .5f, z + .95f, z + 1.05f, .18f, k.accent);
            g.beam({x1 - .28f, y0 + .2f, z + .2f}, {x1 - .28f, y1 - .5f, z + .5f}, .06f, k.accent);
            gear(k, x0 + .35f, y0 - .10f, z + .10f, .26f);
            gear(k, x0 + .72f, y0 - .10f, z + .02f, .16f);
            break;
    }
}

void corbels(Kit& k, f32 x0, f32 x1, f32 y, f32 z, int n) {  // せり出しを支える持ち送り
    for (int i = 0; i < n; i++) {
        f32 x = lerp(x0, x1, ((f32)i + .5f) / (f32)n);
        k.g.box(x - .05f, y - .10f, z - .12f, x + .05f, y + .02f, z, k.woodD);
        k.g.box(x - .05f, y - .04f, z - .22f, x + .05f, y + .02f, z - .12f, k.woodD);
    }
}
M lowWallMat(Kit& k) { return k.race == 2 ? k.stone : (k.race == 7 ? k.brick : (k.race == 4 || k.race == 6 ? k.plaster : k.wood)); }

// ---------------------------------------------------------------- Lv3 木組み
static void cottage(Kit& k, int var) {
    Grid& g = k.g;
    f32 x0 = var == 1 ? -1.45f : -1.55f, x1 = var == 1 ? 1.15f : 1.35f, y0 = 1.05f, y1 = 2.95f, h = 1.45f;
    M wall = lowWallMat(k);
    g.box(x0 - .06f, y0 - .06f, 0, x1 + .06f, y1 + .06f, .18f, k.stoneD);
    g.box(x0, y0, .1f, x1, y1, h, wall);
    if (k.race == 0 || k.race == 5 || k.race == 1) {  // 柱と梁を見せる
        for (int i = 0; i <= 3; i++) {
            f32 x = lerp(x0, x1, (f32)i / 3.f);
            g.box(x - .06f, y0 - .04f, .1f, x + .06f, y0 + .04f, h, k.woodD);
        }
        g.box(x0, y0 - .04f, h - .12f, x1, y0 + .04f, h, k.woodD);
        g.box(x0, y0 - .04f, .18f, x1, y0 + .04f, .27f, k.woodD);
    }
    mainRoof(k, x0, y0, x1, y1, h, 1.25f, var == 1, k.plaster);
    if (var == 1 && k.s.roofShape == 0) window(k, (x0 + x1) * .5f - .42f, y0 - .02f, h + .20f, .28f, .30f);
    f32 dx = var == 1 ? .55f : -.85f;
    door(k, dx, y0, .16f, .54f, .98f, 1);
    window(k, var == 1 ? -.80f : .05f, y0, .58f, .44f, .46f, true);
    if (var != 1) window(k, .85f, y0, .58f, .38f, .46f, true);
    if (var == 0) {  // 玄関ポーチ
        for (f32 e : {-.46f, .46f}) g.box(dx + e - .04f, y0 - .55f, .05f, dx + e + .04f, y0 - .47f, 1.22f, k.woodD);
        g.fill({dx - .62f, y0 - .66f, 1.15f}, {dx + .62f, y0 + .02f, 1.6f}, [&](vec3 p) {
            f32 z = 1.20f + (p.y - (y0 - .66f)) * .42f;
            return p.z >= z && p.z < z + .09f ? (int)k.roof : -1;
        });
        g.box(dx - .60f, y0 - .62f, 0, dx + .60f, y0, .10f, k.wood);
    }
    if (var == 2) {  // 横の差し掛け小屋
        g.box(x1, y0 + .35f, 0, x1 + .55f, y1 - .1f, .95f, k.wood);
        g.fill({x1 - .05f, y0 + .2f, .9f}, {x1 + .68f, y1, 1.5f}, [&](vec3 p) {
            f32 z = 1.32f - (p.x - x1) * .55f;
            return p.z < z && p.z > z - .11f ? (int)k.roof : -1;
        });
        g.box(x1 + .10f, y0 + .29f, .1f, x1 + .44f, y0 + .37f, .74f, k.dark);
        woodpile(k, x1 + .3f, y0 - .1f);
    }
    if (k.race != 7 && k.race != 4) chimney(k, var == 1 ? x0 + .45f : x1 - .40f, 2.45f, h + .45f, 1.15f, k.race == 2 ? k.stoneD : k.stone);
    fence(k, -1.9f, 1.9f, .10f, .34f);
    if (var == 1) {
        shrub(k, 1.55f, 1.5f, .30f);
        garden(k, .95f, .28f, 1.8f, .78f);
        woodpile(k, -1.72f, 1.8f);
        jar(k, 1.3f, .95f, .8f);
    } else {
        shrub(k, 1.72f, .75f, .22f);
        garden(k, .0f, .28f, 1.4f, .72f);
        barrel(k, -1.72f, 1.2f, 0, .9f);
    }
}

// ---------------------------------------------------------------- Lv4 石造り 2 階
static void stoneHouse(Kit& k, int var) {
    Grid& g = k.g;
    f32 x0 = -1.5f, x1 = 1.5f, y0 = .95f, y1 = 3.0f;
    if (var == 1) {
        x0 = -1.6f;
        x1 = 1.05f;
    }
    g.box(x0 - .06f, y0 - .06f, 0, x1 + .06f, y1 + .06f, .20f, k.stoneD);
    g.box(x0, y0, .1f, x1, y1, 1.30f, k.stone);
    for (f32 x : {x0, x1})
        for (int i = 0; i < 5; i++) {
            f32 w = i & 1 ? .12f : .20f;
            g.box(
                x - w * (x < 0 ? .2f : .8f), y0 - .03f, .2f + (f32)i * .22f, x + w * (x < 0 ? .8f : .2f), y0 + .05f, .40f + (f32)i * .22f, k.stoneD);
        }  // 隅石
    f32 j = .13f, f2 = 1.30f, h = 2.45f;  // 2 階のせり出し
    M up = k.race == 2 ? k.stone : k.plaster;
    g.box(x0 - j, y0 - j, f2, x1 + j, y1 + j, h, up);
    g.box(x0 - j - .02f, y0 - j - .04f, f2 - .06f, x1 + j + .02f, y1 + j, f2 + .10f, k.race == 2 || k.race == 4 ? k.stoneD : k.woodD);
    corbels(k, x0, x1, y0, f2 - .04f, 6);
    if (k.race == 0 || k.race == 5 || k.race == 1) {
        int n = 4;
        for (int i = 0; i <= n; i++) {
            f32 x = lerp(x0 - j, x1 + j, (f32)i / (f32)n);
            g.box(x - .055f, y0 - j - .035f, f2, x + .055f, y0 - j + .03f, h, k.woodD);
        }
        for (int i = 0; i < n; i += 3) {
            f32 a = lerp(x0 - j, x1 + j, (f32)i / (f32)n), b = lerp(x0 - j, x1 + j, (f32)(i + 1) / (f32)n);
            g.beam({a, y0 - j - .01f, f2 + .1f}, {b, y0 - j - .01f, h - .05f}, .045f, k.woodD);
        }
        g.box(x0 - j, y0 - j - .03f, h - .10f, x1 + j, y0 - j + .03f, h, k.woodD);
    }
    if (var == 2 && k.s.roofShape == 0) {  // 双子の妻屋根
        f32 m = (x0 + x1) * .5f;
        mainRoof(k, x0 - j, y0 - j, m, y1 + j, h, 1.05f, true, up);
        mainRoof(k, m, y0 - j, x1 + j, y1 + j, h, 1.05f, true, up);
    } else
        mainRoof(k, x0 - j, y0 - j, x1 + j, y1 + j, h, 1.30f, var == 1, up);
    door(k, var == 1 ? -.95f : 0, y0, .16f, .60f, 1.0f, 1);
    if (var == 1) {
        window(k, .05f, y0, .58f, .44f, .50f);
        window(k, .65f, y0, .58f, .40f, .50f);
    } else {
        window(k, -.92f, y0, .58f, .46f, .50f);
        window(k, .92f, y0, .58f, .46f, .50f);
    }
    for (int i = 0; i < 3; i++) window(k, lerp(x0 + .35f, x1 - .35f, (f32)i / 2.f), y0 - j, f2 + .34f, .42f, .54f, true);
    if (k.race != 7 && k.race != 4) chimney(k, x1 - .45f, 2.6f, h + .4f, 1.2f, k.stoneD);
    if (var == 1) {  // 横の小塔
        g.cyl(1.45f, 2.3f, 0, 2.8f, .48f, k.stone);
        g.ring(1.45f, 2.3f, 1.3f, 1.42f, .52f, .06f, k.stoneD);
        g.cyl(1.45f, 2.3f, 2.72f, 2.86f, .56f, k.stoneD);
        if (k.race == 6)
            g.dome(1.45f, 2.3f, 2.8f, .62f, .62f, .85f, k.roof);
        else if (k.race == 4 || k.race == 2)
            battlement(k, 1.0f, 1.95f, 1.86f, 2.84f, k.stoneD);
        else
            g.cyl(1.45f, 2.3f, 2.8f, 4.0f, .64f, k.roof, .04f);
        window(k, 1.45f, 1.84f, 1.7f, .24f, .44f);
        flag(k, 1.45f, 2.3f, k.race == 2 || k.race == 4 ? 2.8f : 3.9f, .9f);
    }
    if (var == 2) {
        stairs(k, 1.0f, 1.95f, .35f, .85f, .0f, .0f);
        barrel(k, -1.72f, .62f, 0, 1.f);
        crate(k, 1.7f, .55f, 0, .36f);
    }
    lowWall(k, -1.9f, 1.9f, .08f, .30f);
    shrub(k, var == 1 ? 1.6f : -1.65f, .55f, .24f);
    if (var == 0) shrub(k, 1.68f, .55f, .24f);
    if (k.race == 1 || (k.race == 0 && var == 1)) vines(k, x0, x0 + .8f, y0, 1.25f);
    banner(k, var == 1 ? -.38f : (var ? -.46f : .46f), y0 - .16f, .85f, .42f);
}

// ---------------------------------------------------------------- Lv5 れんがの町家
static void townhouse(Kit& k, int var) {
    Grid& g = k.g;
    f32 x0 = -1.72f, x1 = 1.72f, y0 = .60f, y1 = 3.1f;
    M wall = k.race == 1 || k.race == 6 || k.race == 4 ? k.plaster : k.brick;
    f32 fl = 1.02f;
    int floors = 3;
    f32 h = .15f + fl * (f32)floors;
    g.box(x0, y0, 0, x1, y1, h, wall);
    g.box(x0 - .04f, y0 - .06f, 0, x1 + .04f, y0 + .1f, .14f, k.stoneD);
    g.box(x0, y0 - .03f, .1f, x1, y0 + .05f, fl + .05f, k.race == 7 ? k.metal : (k.race == 4 || k.race == 2 ? k.stone : k.woodD));
    f32 dx = var == 1 ? .98f : -.98f, wx = -dx * .52f;
    window(k, wx, y0 - .03f, .28f, 1.30f, .56f);
    door(k, dx, y0 - .03f, .10f, .56f, .88f, 2);
    awning(k, wx - .78f, wx + .78f, y0 - .04f, .98f, .42f);
    if (g.R >= 30) {  // 店先の品物と看板
        for (int i = 0; i < 3; i++) {
            f32 x = wx - .48f + (f32)i * .48f;
            g.box(x - .18f, y0 - .40f, 0, x + .18f, y0 - .14f, .22f, k.wood);
            for (int q = 0; q < 5; q++)
                g.ell(x - .13f + (f32)(q % 3) * .13f, y0 - .33f + (f32)(q / 3) * .11f, .25f, .06f, .06f, .055f, k.flower((i + q) & 1));
        }
        g.box(dx * .28f - .02f, y0 - .32f, .98f, dx * .28f + .02f, y0, 1.02f, k.metalD);
        g.cyl(dx * .28f, y0 - .22f, .68f, .96f, .11f, k.gold);
        g.cyl(dx * .28f, y0 - .22f, .74f, .90f, .12f, k.cloth);
    }
    for (int f = 1; f < floors; f++) {
        f32 z = .15f + fl * (f32)f;
        g.box(x0 - .05f, y0 - .07f, z - .06f, x1 + .05f, y0 + .05f, z + .05f, k.stone);
        if (var == 2) {  // 張り出し窓
            window(k, x0 + .42f, y0, z + .26f, .42f, .54f, true);
            window(k, x1 - .42f, y0, z + .26f, .42f, .54f, true);
            g.box(-.62f, y0 - .30f, z + .02f, .62f, y0 + .05f, z + .96f, wall);
            g.box(-.67f, y0 - .34f, z + .02f, .67f, y0, z + .12f, k.stone);
            g.box(-.67f, y0 - .34f, z + .86f, .67f, y0, z + .98f, k.stone);
            window(k, -.28f, y0 - .30f, z + .22f, .40f, .54f);
            window(k, .28f, y0 - .30f, z + .22f, .40f, .54f);
        } else
            for (int i = 0; i < 4; i++) window(k, lerp(x0 + .42f, x1 - .42f, (f32)i / 3.f), y0, z + .26f, .42f, .54f, true);
    }
    g.box(x0 - .10f, y0 - .13f, h - .06f, x1 + .10f, y1 + .06f, h + .12f, k.stone);
    for (int i = 0; i < 14; i++) {
        f32 x = lerp(x0, x1, ((f32)i + .5f) / 14.f);
        g.box(x - .045f, y0 - .12f, h - .14f, x + .045f, y0 - .02f, h - .05f, k.stone);
    }  // 歯飾り
    if (k.s.roofShape == 0 || k.s.roofShape == 2 || k.s.roofShape == 3) {
        g.hip(x0 - .04f, y0 - .04f, x1 + .04f, y1, h + .12f, .95f, .42f, k.roof);
        g.box(x0 + .36f, y0 + .36f, h + 1.0f, x1 - .36f, y1 - .4f, h + 1.12f, k.ridge);
        for (int i = 0; i < 2; i++) {
            f32 x = i ? .78f : -.78f;
            g.box(x - .30f, y0 - .02f, h + .14f, x + .30f, y0 + .55f, h + .68f, k.plaster);
            g.gableY(x - .38f, y0 - .08f, x + .38f, y0 + .7f, h + .64f, .36f, k.roof);
            g.gableY(x - .40f, y0 - .10f, x + .40f, y0 - .02f, h + .64f, .39f, k.trim, .09f);
            window(k, x, y0 - .02f, h + .24f, .32f, .38f);
        }
        chimney(k, x0 + .45f, 2.5f, h + .9f, .70f, k.brick);
        chimney(k, x1 - .45f, 2.5f, h + .9f, .70f, k.brick);
    } else
        mainRoof(k, x0, y0, x1, y1, h + .12f, 1.05f, false, wall);
    if (var == 1) {  // 角の塔屋
        f32 tx = -1.42f;
        g.cyl(tx, y0 + .25f, fl + .2f, h + .9f, .46f, wall);
        g.cyl(tx, y0 + .25f, fl + .05f, fl + .25f, .30f, k.stone, .50f);
        g.cyl(tx, y0 + .25f, h + .85f, h + 1.0f, .54f, k.stone);
        if (k.race == 6 || k.race == 4)
            g.dome(tx, y0 + .25f, h + 1.0f, .54f, .54f, .62f, k.roof);
        else
            g.cyl(tx, y0 + .25f, h + 1.0f, h + 2.0f, .56f, k.roof, .03f);
        for (int f = 1; f < 4; f++) window(k, tx, y0 - .21f, .15f + fl * (f32)f + .22f, .28f, .50f);
    }
    lampPost(k, var == 1 ? -1.85f : 1.85f, .14f, 0);
    planter(k, 0.f, .20f);
    if (var == 2) planter(k, -1.75f, .20f);
}

// ---------------------------------------------------------------- Lv6 産業住宅
static void tenement(Kit& k, int var) {
    Grid& g = k.g;
    f32 x0 = -1.82f, x1 = 1.82f, y0 = .55f, y1 = 3.2f, fl = .90f;
    int floors = 4;
    f32 h = .14f + fl * (f32)floors;
    M wall = k.race == 1 || k.race == 6 ? k.plaster : k.brick;
    g.box(x0, y0, 0, x1, y1, h, wall);
    g.box(x0 - .03f, y0 - .04f, 0, x1 + .03f, y0 + .05f, .16f, k.stoneD);
    for (f32 x : {x0, -.07f, x1 - .14f}) g.box(x, y0 - .06f, 0, x + .14f, y0 + .05f, h, k.stoneD);
    int di = var == 1 ? 3 : 1;
    for (int f = 0; f < floors; f++) {
        f32 z = .14f + fl * (f32)f;
        if (f) g.box(x0, y0 - .035f, z - .05f, x1, y0 + .04f, z + .03f, k.stone);
        for (int i = 0; i < 5; i++) {
            f32 x = lerp(x0 + .40f, x1 - .40f, (f32)i / 4.f);
            if (f == 0 && i == di) {
                door(k, x, y0, .06f, .50f, .78f, 2);
                g.box(x - .40f, y0 - .30f, .88f, x + .40f, y0, .95f, k.metalD);
                continue;
            }
            window(k, x, y0, z + .20f, .34f, .50f);
            if (g.R >= 30 && (hash3(f, i, var, (u32)k.race) % 5) == 0) {
                g.box(x - .22f, y0 - .24f, z + .06f, x + .22f, y0 - .03f, z + .10f, k.metalD);
                g.box(x - .14f, y0 - .22f, z + .10f, x + .14f, y0 - .06f, z + .30f, k.white);
                g.cyl(x, y0 - .22f, z + .17f, z + .19f, .07f, k.dark);
            }
        }
    }
    if (var == 2) {  // 鉄の回廊と大看板
        for (int f = 1; f < floors; f++) {
            f32 z = .14f + fl * (f32)f;
            g.box(x0, y0 - .36f, z - .03f, x1, y0, z + .03f, k.metalD);
            for (f32 x = x0; x <= x1 + .01f; x += .182f) g.box(x - .012f, y0 - .36f, z, x + .012f, y0 - .335f, z + .28f, k.metalD);
            g.box(x0, y0 - .36f, z + .26f, x1, y0 - .33f, z + .30f, k.metalD);
        }
        for (f32 x : {x0 + .05f, 0.f, x1 - .05f}) g.box(x - .035f, y0 - .37f, 0, x + .035f, y0 - .30f, h, k.metalD);
        laundry(k, -1.4f, -.3f, y0 - .28f, .14f + fl * 2.f - .1f);
    } else {
        f32 ex = var == 1 ? -1.0f : 1.0f;  // 外階段
        for (int f = 1; f < floors; f++) {
            f32 z = .14f + fl * (f32)f, s = f & 1 ? 1.f : -1.f;
            g.box(ex - .52f, y0 - .34f, z, ex + .52f, y0, z + .05f, k.metalD);
            for (int i = 0; i <= 6; i++) {
                f32 x = ex - .52f + 1.04f * (f32)i / 6.f;
                g.box(x - .012f, y0 - .34f, z, x + .012f, y0 - .31f, z + .28f, k.metalD);
            }
            g.box(ex - .52f, y0 - .34f, z + .26f, ex + .52f, y0 - .31f, z + .30f, k.metalD);
            for (int i = 0; i < 8; i++) {
                f32 t = ((f32)i + .5f) / 8.f, x = ex - s * .42f + s * .84f * t, zz = z - fl + .05f + fl * t;
                g.box(x - .055f, y0 - .30f, zz, x + .055f, y0 - .10f, zz + .03f, k.metalD);
            }
        }
    }
    g.box(x0 - .06f, y0 - .10f, h, x1 + .06f, y1 + .05f, h + .22f, k.stoneD);
    for (int i = 0; i < 12; i++) {
        f32 x = lerp(x0, x1, ((f32)i + .5f) / 12.f);
        g.box(x - .05f, y0 - .10f, h - .14f, x + .05f, y0, h, k.stoneD);
    }
    g.box(x0 + .10f, y0 + .10f, h + .08f, x1 - .10f, y1 - .10f, h + .22f, k.roofPlain);
    g.carve(x0 + .10f, y0 + .10f, h + .14f, x1 - .10f, y1 - .10f, h + .3f);
    smokestack(k, var == 1 ? 1.25f : -1.25f, 2.4f, h, 1.35f, .20f);
    if (k.race == 5)
        g.pagoda(.45f, 1.7f, 1.65f, 2.9f, h + .5f, .5f, .2f, k.roof), g.box(.6f, 1.85f, h, 1.5f, 2.75f, h + .55f, wall);
    else
        waterTank(k, var == 1 ? -1.0f : 1.05f, 2.2f, h + .14f, .42f);
    if (k.s.roofShape == 7) {
        gear(k, 0, y0 - .08f, h - .3f, .34f);
        g.beam({x1 - .1f, y0 - .1f, .2f}, {x1 - .1f, y0 - .1f, h}, .05f, k.accent);
    }
    g.box(-.35f, 2.1f, h + .1f, .35f, 2.8f, h + .66f, wall);
    g.box(-.40f, 2.05f, h + .64f, .40f, 2.85f, h + .74f, k.stoneD);
    g.box(-.18f, 2.06f, h + .14f, .10f, 2.14f, h + .54f, k.doorM);
    laundry(k, -.2f, 1.1f, 1.1f, h + .14f);
    antenna(k, x0 + .5f, 1.4f, h + .14f, .9f);
    if (g.R >= 30) {
        g.beam({x1 - .30f, y0 - .07f, .1f}, {x1 - .30f, y0 - .07f, h}, .03f, k.metalD);
        for (int i = 0; i < 3; i++) g.box(x1 - .36f, y0 - .11f, .6f + (f32)i * 1.1f, x1 - .24f, y0 - .02f, .66f + (f32)i * 1.1f, k.metalD);
    }  // 雨どい
    lampPost(k, var == 1 ? 1.88f : -1.88f, .14f, 1);
    if (k.race == 1) vines(k, x0, x1, y0, h * .8f);
}

// ---------------------------------------------------------------- Lv7 近代アパート
static void apartment(Kit& k, int var) {
    Grid& g = k.g;
    f32 x0 = -1.8f, x1 = 1.8f, y0 = .80f, y1 = 3.15f, fl = .86f;
    int floors = 5;
    f32 h = .14f + fl * (f32)floors;
    g.box(x0, y0, 0, x1, y1, h, k.modern);
    if (var == 2) {  // 外廊下型 (団地)
        f32 cx = 1.45f;
        g.box(cx - .36f, y0 - .42f, 0, cx + .36f, y0 + .3f, h + .55f, k.modern2);
        g.box(cx - .16f, y0 - .46f, .95f, cx + .16f, y0 - .38f, h + .25f, k.glassWall());
        door(k, cx, y0 - .42f, .04f, .50f, .80f, 3);
        for (int f = 0; f < floors; f++) {
            f32 z = .14f + fl * (f32)f;
            for (int i = 0; i < 3; i++) {
                f32 x = lerp(x0 + .45f, cx - .85f, (f32)i / 2.f);
                g.box(x - .30f, y0 - .02f, z + .02f, x - .04f, y0 + .06f, z + .60f, k.doorM);
                g.ell(x - .08f, y0 - .03f, z + .30f, .02f, .02f, .02f, k.metal);
                window(k, x + .18f, y0, z + .24f, .28f, .34f);
                g.box(x - .33f, y0 - .04f, z + .62f, x + .34f, y0 + .02f, z + .66f, k.winLit);
            }
            if (f) {
                g.box(x0 - .04f, y0 - .40f, z - .06f, cx - .36f, y0, z + .02f, k.modern2);
                g.box(x0 - .04f, y0 - .40f, z, cx - .36f, y0 - .35f, z + .28f, k.modern);
                g.box(x0 - .05f, y0 - .42f, z + .26f, cx - .36f, y0 - .33f, z + .31f, k.metal);
            }
        }
        for (f32 x : {x0 + .02f, x0 + 1.4f}) g.box(x - .04f, y0 - .40f, 0, x + .04f, y0 - .33f, h, k.modern2);
        g.box(x0 - .04f, y0 - .42f, h - .06f, x1 + .04f, y0, h + .04f, k.modern2);
    } else {
        f32 cx = var == 1 ? .95f : -.95f;  // 階段室
        g.box(cx - .38f, y0 - .10f, 0, cx + .38f, y0 + .3f, h + .46f, k.modern2);
        g.box(cx - .20f, y0 - .13f, 1.0f, cx + .20f, y0 - .05f, h + .1f, k.glassWall());
        door(k, cx, y0 - .10f, .04f, .54f, .80f, 3);
        g.box(cx - .52f, y0 - .58f, .90f, cx + .52f, y0 - .08f, 1.0f, k.accent);
        g.box(cx - .48f, y0 - .54f, .87f, cx + .48f, y0 - .12f, .90f, k.winLit);
        for (int f = 0; f < floors; f++) {
            f32 z = .14f + fl * (f32)f, a = var == 1 ? x0 + .05f : cx + .48f, b = var == 1 ? cx - .48f : x1 - .05f;
            for (int i = 0; i < 2; i++) {
                f32 u0 = lerp(a, b, (f32)i / 2.f) + .06f, u1 = lerp(a, b, (f32)(i + 1) / 2.f) - .06f;
                window(k, (u0 + u1) * .5f, y0, z + .08f, (u1 - u0) * .82f, .58f);
                if (f > 0) balcony(k, u0, u1, y0, z, .34f, k.modern2, (int)hash2(f, i, (u32)k.race + (u32)var * 7u));
            }
            g.box(x0 - .03f, y0 - .03f, z - .06f, x1 + .03f, y0 + .04f, z, k.modern2);
            window(k, var == 1 ? x1 - .24f : x0 + .24f, y0, z + .24f, .28f, .36f);
        }
    }
    rooftop(k, x0, y0, x1, y1, h, var);
    antenna(k, 1.4f, 1.2f, h + .1f, .8f);
    planter(k, var == 1 ? -1.2f : (var ? -.9f : 1.2f), .16f);
    planter(k, var == 1 ? -.4f : (var ? -.2f : .4f), .16f);
    shrub(k, var == 1 ? 1.78f : -1.78f, .30f, .20f);
    if (g.R >= 30) {
        f32 bx = var == 1 ? -1.6f : .75f;
        for (int i = 0; i < 2; i++) bicycle(k, bx + (f32)i * .42f, .42f);
    }
    raceDeco(k, x0, x1, y0, h);
    if (k.race == 1) vines(k, x0, x1, y0, h);
}

// ---------------------------------------------------------------- Lv8 マンション
static void mansion(Kit& k, int var) {
    Grid& g = k.g;
    f32 x0 = -1.85f, x1 = 1.85f, y0 = .90f, y1 = 3.2f, fl = .78f;
    int floors = 8;
    f32 h = .75f + fl * (f32)floors;
    // 低層部とエントランス
    g.box(x0 - .05f, y0 - .30f, 0, x1 + .05f, y1 + .1f, .80f, k.modern2);
    g.box(-.62f, y0 - .34f, .04f, .62f, y0 - .22f, .68f, k.glassWall());
    g.box(-.24f, y0 - .37f, .04f, .24f, y0 - .30f, .60f, k.glass);
    g.box(-.012f, y0 - .39f, .04f, .012f, y0 - .36f, .60f, k.metal);
    g.box(-.84f, y0 - .84f, .72f, .84f, y0 - .25f, .82f, k.white);
    g.box(-.78f, y0 - .80f, .69f, .78f, y0 - .30f, .72f, k.winLit);
    for (f32 x : {-.76f, .76f}) g.cyl(x, y0 - .76f, 0, .72f, .045f, k.metal);
    for (f32 x : {-1.38f, 1.38f}) window(k, x, y0 - .30f, .18f, .74f, .42f);
    if (var == 1 && k.race != 3) {  // 曲面の外観
        g.fill({x0, y0 - .3f, .8f}, {x1, y1, h}, [&](vec3 p) {
            f32 c = y0 + .30f * sq(p.x / x1);
            return p.y > c && p.y < y1 && std::fabs(p.x) < x1 ? (int)k.modern : -1;
        });
        for (int f = 0; f < floors; f++) {
            f32 z = .86f + fl * (f32)f;
            g.fill({x0, y0 - .45f, z - .06f}, {x1, y1, z + .60f}, [&](vec3 p) {
                f32 c = y0 + .30f * sq(p.x / x1), d = p.y - c;
                if (std::fabs(p.x) > x1 - .02f) return -1;
                if (d > -.02f && d < .05f && p.z > z + .04f && p.z < z + .58f)
                    return std::fabs(fract(p.x / .74f + .5f) - .5f) < .04f ? (int)k.modern : (int)k.glassWall();
                if (d > -.40f && d < 0 && p.z < z + .02f) return (int)k.white;
                if (d > -.40f && d < -.355f && p.z < z + .30f) return p.z > z + .26f ? (int)k.metal : (int)k.railM();
                return -1;
            });
            for (int i = 0; i < 4; i++)
                if (hash2(f, i, (u32)k.race) % 3 == 0) {
                    f32 x = -1.35f + (f32)i * .9f;
                    g.leaves(x, y0 + .30f * sq(x / x1) - .22f, z + .26f, .15f, .13f, k.green, k.flower(i & 1));
                }
        }
    } else if (var == 2) {  // 双塔と空中回廊
        for (f32 s : {-1.f, 1.f}) {
            f32 a = s < 0 ? x0 : .30f, b = s < 0 ? -.30f : x1, hh = s < 0 ? h : h - fl;
            g.box(a, y0, .7f, b, y1, hh, k.modern);
            for (int f = 0; f < floors - (s > 0); f++) {
                f32 z = .86f + fl * (f32)f;
                g.box(a + .06f, y0 - .02f, z + .04f, b - .06f, y0 + .06f, z + .56f, k.glassWall());
                glassBalcony(k, a + .03f, b - .03f, y0, z, .34f, (int)hash2(f, (int)s + 3, (u32)k.race * 5u));
            }
            g.box(a - .04f, y0 - .04f, hh, b + .04f, y1 + .04f, hh + .12f, k.modern2);
            g.box(a + .25f, 1.7f, hh + .1f, b - .25f, 2.6f, hh + .6f, k.modern);
            g.box(a + .3f, 1.66f, hh + .16f, b - .3f, 1.72f, hh + .5f, k.glass);
        }
        for (f32 z : {.86f + fl * 3.f, .86f + fl * 6.f}) {
            g.box(-.34f, y0 + .4f, z - .05f, .34f, y0 + 1.3f, z + .62f, k.glassWall());
            g.box(-.36f, y0 + .36f, z - .10f, .36f, y0 + 1.34f, z - .02f, k.white);
            g.box(-.36f, y0 + .36f, z + .60f, .36f, y0 + 1.34f, z + .68f, k.accent);
        }
        g.box(-.3f, 1.6f, .8f, .3f, 2.9f, .92f, k.soil);
        g.leaves(0, 2.0f, 1.15f, .26f, .28f, k.green, k.greenB);
    } else {
        g.box(x0, y0, .7f, x1, y1, h, k.modern);
        f32 ax = k.race & 1 ? .62f : -.62f;
        g.box(ax - .20f, y0 - .08f, .8f, ax + .20f, y0 + .1f, h + .5f, k.race == 1 ? k.wood : k.teamPanel());
        g.box(ax - .06f, y0 - .10f, 1.0f, ax + .06f, y0 - .04f, h + .4f, k.glass);
        for (int f = 0; f < floors; f++) {
            f32 z = .86f + fl * (f32)f;
            for (int side = 0; side < 2; side++) {
                f32 a = side ? ax + .24f : x0 + .04f, b = side ? x1 - .04f : ax - .24f;
                int n = (b - a) > 1.7f ? 2 : 1;
                for (int i = 0; i < n; i++) {
                    f32 u0 = lerp(a, b, (f32)i / (f32)n) + .04f, u1 = lerp(a, b, (f32)(i + 1) / (f32)n) - .04f;
                    g.box(u0 + .04f, y0 - .02f, z + .04f, u1 - .04f, y0 + .06f, z + .56f, k.glassWall());
                    glassBalcony(k, u0, u1, y0, z, .36f, (int)hash2(f, i + side * 3, (u32)k.race * 5u + (u32)var));
                }
            }
        }
        sign(k, ax, y0 - .09f, h + .12f, .30f);
    }
    if (var != 2) {  // 屋上: ペントハウスと庭園
        g.box(x0 - .04f, y0 - .04f, h, x1 + .04f, y1 + .04f, h + .14f, k.modern2);
        g.box(-.95f, 1.7f, h + .1f, .95f, 2.8f, h + .70f, k.modern);
        g.box(-.85f, 1.66f, h + .18f, .85f, 1.74f, h + .60f, k.glassWall());
        g.box(-1.05f, 1.55f, h + .68f, 1.05f, 2.9f, h + .78f, k.modern2);
        solar(k, -.7f, 1.8f, h + .78f, 1.4f, .7f);
        for (f32 x : {-1.45f, 1.45f}) {
            g.box(x - .32f, 1.05f, h + .12f, x + .32f, 1.5f, h + .24f, k.soil);
            g.leaves(x, 1.28f, h + .36f, .30f, .24f, k.green, k.greenB);
            g.ell(x + .1f, 1.1f, h + .44f, .06f, .06f, .06f, k.flower(0));
        }
        crown(k, x0, y0, x1, y1, h, var);
    }
    raceDeco(k, x0, x1, y0 - .30f, .8f);
    for (f32 x : {-1.6f, 1.6f}) {
        shrub(k, x, .24f, .22f);
    }
    lampPost(k, var == 1 ? -1.15f : 1.15f, .10f, 2);
    if (k.race == 1 && var != 1) vines(k, x0, x1, y0, h);
}

void house(Kit& k, int lv, int var) {
    k.g.depthY = .8f;
    if (var == HOUSE_VARIANTS) return richHouse(k, lv);  // D 型: 裕福な家
    switch (lv) {
        case 1: tent(k, var); break;
        case 2: hut(k, var); break;
        case 3: cottage(k, var); break;
        case 4: stoneHouse(k, var); break;
        case 5:
            k.g.depthY = .45f;
            townhouse(k, var);
            break;
        case 6:
            k.g.depthY = .35f;
            tenement(k, var);
            break;
        case 7:
            k.g.depthY = .5f;
            apartment(k, var);
            break;
        case 8:
            k.g.depthY = .5f;
            mansion(k, var);
            break;
        case 9:
            k.g.depthY = .3f;
            skyTower(k, var);
            break;
        case 10:
            k.g.depthY = .3f;
            skyGarden(k, var);
            break;
        case 11:
            k.g.depthY = .4f;
            futureMansion(k, var);
            break;
        default:
            k.g.depthY = .4f;
            celestial(k, var);
            break;
    }
}

}  // namespace gb::vox
