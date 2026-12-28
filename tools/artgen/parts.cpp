#include "tools/artgen/parts.h"

namespace gb::vox {

// 開口部の形: 0 四角 1 尖頭 2 小さな四角 3 台形 4 半円アーチ 5 丸 (月見) 6 舷窓 7 六角
static bool opening(int shape, f32 dx, f32 dz, f32 w, f32 h, f32 g) {  // dx: 中心から, dz: 下端から
    f32 hw = w * .5f + g;
    if (dz < -g || dz > h + g) return false;
    f32 ax = std::fabs(dx);
    switch (shape) {
        case 1: {
            f32 t = (dz - h * .52f) / (h * .48f + g);
            return ax < (t > 0 ? hw * (1 - t * t) : hw);
        }
        case 3: return ax < hw * lerp(1.08f, .62f, sat(dz / h));
        case 4: {
            f32 c = h - w * .5f;
            return dz < c ? ax < hw : ax * ax + sq(dz - c) < hw * hw;
        }
        case 5:
        case 6: {
            f32 r = tmin(w, h) * .5f + g;
            return ax * ax + sq(dz - h * .5f) < r * r;
        }
        case 7: {
            f32 d = std::fabs(dz - h * .5f) / (h * .5f + g);
            return ax < hw * lerp(1.12f, .62f, sat(d));
        }
        default: return ax < hw;
    }
}
static int windowShape(const Kit& k, f32 w, f32 h) {
    if (w > h * 1.5f) return 0;  // 横長の窓は四角のまま
    constexpr int S[8] = {0, 1, 2, 3, 4, 0, 6, 7};
    return S[k.race];
}

void window(Kit& k, f32 x, f32 y, f32 z, f32 w, f32 h, bool shutters) {
    Grid& g = k.g;
    f32 e = tmax(.05f, 1.f / g.R), px = 1.f / g.R;
    int sh = windowShape(k, w, h);
    bool fine = g.R >= 30;
    M fr = k.trim;
    g.fill({x - w * .5f - e * 2, y - .10f, z - e * 2}, {x + w * .5f + e * 2, y + .16f, z + h + e * 2}, [&](vec3 p) {
        f32 dx = p.x - x, dz = p.z - z;
        if (opening(sh, dx, dz, w, h, 0)) {
            if (p.y < y + .05f) {  // 奥まったガラスの手前に桟を残す
                if (p.y > y + .05f - tmax(px, .03f)) {
                    f32 t = tmax(px * .55f, .016f);
                    bool bar = false;
                    switch (k.race) {
                        case 1: bar = std::fabs(dx) < t; break;
                        case 2: bar = std::fabs(fract(dx / (w * .34f) + .5f) - .5f) * w * .34f < t || std::fabs(dz - h * .5f) < t; break;
                        case 3: bar = std::fabs(dz - h * .55f) < t; break;
                        case 4:
                            bar = dz < h * .42f
                                && (std::fabs(fract((dx + dz) / .085f) - .5f) > .36f || std::fabs(fract((dx - dz) / .085f) - .5f) > .36f);
                            break;
                        case 5:
                            bar = std::fabs(fract(dx / (w / 4) + .5f) - .5f) * (w / 4) < t || std::fabs(fract(dz / (h / 3)) - .5f) > .5f - t * 3 / h;
                            break;
                        case 6: bar = std::fabs(dx) < t || std::fabs(dz - h * .5f) < t; break;
                        case 7: bar = std::fabs(dz - h * .5f) < t; break;
                        default: bar = (w > .3f && std::fabs(dx) < t) || (h > .4f && std::fabs(dz - h * .62f) < t); break;
                    }
                    if (bar && (fine || w > .34f)) return (int)fr;
                }
                return 0;
            }
            return p.y < y + .14f ? (int)k.glass : -1;
        }
        if (opening(sh, dx, dz, w, h, e) && p.y > y - .055f && p.y < y + .10f) return (int)fr;
        if (fine && k.race == 4 && opening(sh, dx, dz, w, h, e * 1.9f) && p.y > y - .03f && p.y < y + .05f) return (int)k.accent;  // 色タイルの縁
        if (fine && k.race == 6 && opening(sh, dx, dz, w, h, e * 1.8f) && p.y > y - .035f && p.y < y + .05f) return (int)k.metal;
        return -1;
    });
    // 窓台・まぐさ
    f32 hw = w * .5f;
    switch (k.race) {
        case 2:
            g.box(x - hw - e * 1.8f, y - .09f, z + h + e * .3f, x + hw + e * 1.8f, y + .06f, z + h + e * 2.4f, k.stoneD);
            g.box(x - hw - e * 1.4f, y - .10f, z - e * 1.6f, x + hw + e * 1.4f, y, z - e * .3f, k.stoneD);
            break;
        case 3:
            g.box(x - hw - e * 1.6f, y - .10f, z + h, x + hw + e * 1.6f, y + .04f, z + h + e * 1.6f, k.woodD);
            for (f32 s : {-1.f, 1.f})
                g.beam({x + s * (hw * .7f), y - .06f, z + h + e}, {x + s * (hw + .07f), y - .11f, z + h + .17f}, .028f, k.bone, .01f);
            break;
        case 5: g.box(x - hw - e * 1.8f, y - .10f, z + h + e * .5f, x + hw + e * 1.8f, y + .02f, z + h + e * 1.7f, k.ridge); break;
        case 6: break;
        case 7: g.box(x - hw - e, y - .08f, z - e * 1.9f, x + hw + e, y - .01f, z - e * .9f, k.neon); break;
        default: g.box(x - hw - e * 1.6f, y - .11f, z - e * 1.6f, x + hw + e * 1.6f, y, z - e * .3f, k.race == 4 ? k.accent : fr); break;
    }
    u32 r = hash3((int)(x * 40), (int)(z * 40), k.race, g.seed);
    if (shutters) {
        M sm = k.race == 1 || k.race == 3 ? k.woodD : k.doorM;
        if (k.race == 0 || k.race == 1 || k.race == 3 || k.race == 4) {
            g.box(x - hw - e - .13f, y - .06f, z - .01f, x - hw - e, y + .02f, z + h, sm);
            g.box(x + hw + e, y - .06f, z - .01f, x + hw + e + .13f, y + .02f, z + h, sm);
        }
        if ((k.race == 0 || k.race == 1 || k.race == 6) && r % 3 != 0) {  // 花台
            g.box(x - hw - e, y - .20f, z - .15f, x + hw + e, y - .06f, z - e * 1.2f, k.woodD);
            for (int i = 0; i < 4; i++)
                g.leaves(x - hw + w * ((f32)i + .5f) / 4.f, y - .14f, z - .02f, .07f, .07f, i & 1 ? k.green : k.flower((int)(r >> 3) & 1), k.greenB);
        }
    }
    if (k.race == 5 && r % 4 == 0 && h > .4f) {
        g.ell(x + hw + .13f, y - .10f, z + h * .72f, .065f, .065f, .085f, k.winLit);
        g.box(x + hw + .11f, y - .12f, z + h * .85f, x + hw + .15f, y - .08f, z + h * .95f, k.dark);
    }  // 提灯
}

void door(Kit& k, f32 x, f32 y, f32 z, f32 w, f32 h, int kind) {
    Grid& g = k.g;
    f32 e = tmax(.06f, 1.f / g.R);
    bool fine = g.R >= 30;
    if (kind == 0) {  // 暗い入口と垂れ布
        g.box(x - w * .5f, y - .06f, z, x + w * .5f, y + .16f, z + h, k.dark);
        M post = k.race == 2 || k.race == 4 ? k.stoneD : (k.race == 3 ? k.bone : (k.race == 7 ? k.metalD : k.woodD));
        g.box(x - w * .5f - e, y - .08f, z, x - w * .5f, y + .1f, z + h, post);
        g.box(x + w * .5f, y - .08f, z, x + w * .5f + e, y + .1f, z + h, post);
        g.box(x - w * .5f - e * 1.8f, y - .10f, z + h - .05f, x + w * .5f + e * 1.8f, y + .1f, z + h + e, post);
        g.fill({x - w * .5f, y - .08f, z + h * .55f}, {x + w * .5f, y - .02f, z + h}, [&](vec3 p) {
            f32 t = std::fabs(fract((p.x - x) / (w * .34f)) - .5f);
            return p.z > z + h * (.58f + t * .18f) ? (int)k.cloth : -1;
        });
        return;
    }
    int sh = kind >= 3 ? 0 : (k.race == 4 || k.race == 6 ? 4 : (k.race == 1 ? 1 : (k.race == 3 ? 3 : 0)));
    M fr = kind >= 3 ? k.metal : (k.race == 2 || k.race == 4 ? k.stoneD : (k.race == 5 ? k.ridge : k.woodD));
    M leaf = kind >= 3 ? k.glass : (k.race == 7 ? k.metal : k.doorM);
    g.fill({x - w * .5f - e * 1.5f, y - .12f, z}, {x + w * .5f + e * 1.5f, y + .14f, z + h + e * 1.5f}, [&](vec3 p) {
        f32 dx = p.x - x, dz = p.z - z;
        if (opening(sh, dx, dz, w, h, 0)) {
            if (p.y < y - .08f || p.y > y + .04f) return -1;
            if (std::fabs(dx) < tmax(.013f, .5f / g.R)) return (int)k.dark;
            if (kind == 2 && dz > h * .62f && dz < h * .88f && std::fabs(dx) > w * .09f && std::fabs(dx) < w * .40f) return (int)k.glass;
            if (fine && kind < 3) {  // 鏡板と帯金具
                f32 u = std::fabs(dx) / (w * .5f);
                if (k.race == 2 || k.race == 3) {
                    if (std::fabs(dz - h * .25f) < .03f || std::fabs(dz - h * .72f) < .03f) return p.y < y - .055f ? (int)k.metalD : (int)leaf;
                } else if (p.y < y - .055f && u > .22f && u < .82f && ((dz > h * .08f && dz < h * .30f) || (dz > h * .36f && dz < h * .56f)))
                    return -1;
            }
            return (int)leaf;
        }
        if (opening(sh, dx, dz, w, h, e) && p.y > y - .06f && p.y < y + .12f) return (int)fr;
        return -1;
    });
    if (kind < 3) {
        g.ell(x + w * .16f, y - .10f, z + h * .45f, .030f, .030f, .030f, k.gold);
        g.ell(x - w * .16f, y - .10f, z + h * .45f, .030f, .030f, .030f, k.gold);
        if (k.race != 7) {
            f32 lx = x + w * .5f + e + .11f;
            g.box(lx - .045f, y - .13f, z + h * .74f, lx + .045f, y - .04f, z + h * .74f + .12f, k.winLit);
            g.box(lx - .06f, y - .14f, z + h * .74f + .12f, lx + .06f, y - .02f, z + h * .74f + .16f, k.dark);
        }  // 門灯
        else
            g.box(x - w * .5f - e * 1.4f, y - .09f, z + h + e, x + w * .5f + e * 1.4f, y - .02f, z + h + e * 1.9f, k.neon);
    }
    g.box(x - w * .5f - .14f, y - .30f, 0, x + w * .5f + .14f, y - .04f, tmax(z * .8f, .07f), k.stoneD);
    if (z > .1f) g.box(x - w * .5f - .20f, y - .42f, 0, x + w * .5f + .20f, y - .28f, z * .45f, k.stoneD);
}

void chimney(Kit& k, f32 x, f32 y, f32 z, f32 h, M m) {
    k.g.box(x - .17f, y - .17f, z, x + .17f, y + .17f, z + h, m);
    k.g.box(x - .22f, y - .22f, z + h - .12f, x + .22f, y + .22f, z + h, k.stoneD);
    k.g.carve(x - .09f, y - .09f, z + h - .10f, x + .09f, y + .09f, z + h + .05f);
}
void smokestack(Kit& k, f32 x, f32 y, f32 z, f32 h, f32 r) {
    k.g.cyl(x, y, z, z + h, r * 1.15f, k.brick, r * .85f);
    k.g.cyl(x, y, z + h - .16f, z + h, r * 1.05f, k.stoneD);
    k.g.cyl(x, y, z + h * .62f, z + h * .70f, r * 1.08f, k.metalD);
    k.g.cyl(x, y, z + h - .08f, z + h + .05f, r * .6f, k.dark);
}
void waterTank(Kit& k, f32 x, f32 y, f32 z, f32 r) {
    for (f32 dx : {-.7f, .7f})
        for (f32 dy : {-.7f, .7f}) k.g.box(x + dx * r - .03f, y + dy * r - .03f, z, x + dx * r + .03f, y + dy * r + .03f, z + .34f, k.metalD);
    k.g.cyl(x, y, z + .32f, z + .92f, r, k.wood);
    k.g.ring(x, y, z + .46f, z + .52f, r + .02f, .06f, k.metalD);
    k.g.ring(x, y, z + .74f, z + .80f, r + .02f, .06f, k.metalD);
    k.g.cyl(x, y, z + .92f, z + 1.18f, r + .06f, k.metalD, .05f);
}
void awning(Kit& k, f32 x0, f32 x1, f32 y, f32 z, f32 d) {
    M w = k.white;
    k.g.fill({x0, y - d, z - .22f}, {x1, y, z + .06f}, [&](vec3 p) {
        f32 t = (y - p.y) / d, top = z - t * .20f;
        if (p.x < x0 || p.x >= x1 || t < 0 || t > 1) return -1;
        bool hem = t > .90f && p.z > top - .13f && p.z < top;
        if (!hem && (p.z > top || p.z < top - .07f)) return -1;
        return ((int)std::floor((p.x - x0) / .16f)) & 1 ? (int)w : (int)k.cloth;
    });
}
void balcony(Kit& k, f32 x0, f32 x1, f32 y, f32 z, f32 d, M m, int deco) {
    Grid& g = k.g;
    g.box(x0, y - d, z - .04f, x1, y, z + .04f, m);
    g.box(x0, y - d, z + .02f, x1, y - d + .05f, z + .30f, m);
    g.box(x0, y - d, z + .02f, x0 + .05f, y, z + .30f, m);
    g.box(x1 - .05f, y - d, z + .02f, x1, y, z + .30f, m);
    g.box(x0 - .01f, y - d - .02f, z + .28f, x1 + .01f, y - d + .06f, z + .33f, k.metal);
    int t = deco & 7;
    if (t == 1) {
        g.leaves(x0 + .18f, y - d * .55f, z + .34f, .16f, .14f, k.green, k.greenB);
    }
    if (t == 2) {
        g.box(x1 - .36f, y - .20f, z + .04f, x1 - .10f, y - .06f, z + .24f, k.white);
    }  // 室外機
    if (t == 3)
        for (int i = 0; i < 3; i++)
            g.box(x0 + .12f + (f32)i * .17f, y - d + .10f, z + .26f, x0 + .24f + (f32)i * .17f, y - d + .13f, z + .50f,
                i == 1 ? k.cloth : k.white);                                                            // 洗濯物
    if (t == 5) g.box(x0 + .06f, y - d - .03f, z + .06f, lerp(x0, x1, .5f), y - d, z + .26f, k.cloth);  // 布団
}
void glassBalcony(Kit& k, f32 x0, f32 x1, f32 y, f32 z, f32 d, int deco) {
    Grid& g = k.g;
    g.box(x0 - .02f, y - d, z - .06f, x1 + .02f, y, z + .02f, k.white);
    M rail = k.railM();
    g.box(x0, y - d, z + .02f, x1, y - d + .04f, z + .27f, rail);
    g.box(x0 - .01f, y - d - .02f, z + .26f, x1 + .01f, y - d + .05f, z + .31f, k.metal);
    int t = deco & 7;
    if (t == 1 || t == 4) g.leaves(t == 1 ? x0 + .17f : x1 - .17f, y - d * .5f, z + .30f, .15f, .13f, k.green, k.greenB);
    if (t == 2) g.box(x1 - .34f, y - .18f, z + .02f, x1 - .10f, y - .05f, z + .22f, k.white);
    if (t == 3)
        for (int i = 0; i < 2; i++)
            g.box(x0 + .14f + (f32)i * .18f, y - d + .08f, z + .24f, x0 + .27f + (f32)i * .18f, y - d + .11f, z + .44f, i ? k.cloth : k.white);
}
void solar(Kit& k, f32 x, f32 y, f32 z, f32 w, f32 d) {
    M pv = k.solarM();
    k.g.fill({x, y, z}, {x + w, y + d, z + .4f}, [&](vec3 p) {
        f32 t = z + .06f + (p.y - y) * .45f;
        return p.x >= x && p.x < x + w && p.y >= y && p.y < y + d && p.z < t && p.z > t - .08f ? (int)pv : -1;
    });
    k.g.box(x + .05f, y + d - .1f, z, x + .1f, y + d - .05f, z + d * .4f, k.metalD);
    k.g.box(x + w - .1f, y + d - .1f, z, x + w - .05f, y + d - .05f, z + d * .4f, k.metalD);
}
void rooftop(Kit& k, f32 x0, f32 y0, f32 x1, f32 y1, f32 z, int var) {
    Grid& g = k.g;
    g.box(x0 - .05f, y0 - .05f, z, x1 + .05f, y1 + .05f, z + .24f, k.modern);
    g.carve(x0 + .06f, y0 + .06f, z + .08f, x1 - .06f, y1 - .06f, z + .3f);
    g.box(x0 + .06f, y0 + .06f, z + .04f, x1 - .06f, y1 - .06f, z + .10f, k.roofPlain);
    solar(k, var ? -1.4f : -.35f, 1.5f, z + .08f, .85f, .55f);
    solar(k, var ? -.45f : .6f, 1.5f, z + .08f, .85f, .55f);
    f32 tx = var ? -.9f : 1.2f;
    g.cyl(tx, 2.75f, z + .08f, z + .62f, .30f, k.white);
    g.dome(tx, 2.75f, z + .60f, .30f, .30f, .12f, k.white);
    g.beam({x0 + .4f, 2.9f, z + .1f}, {x0 + .4f, 2.9f, z + 1.15f}, .03f, k.metalD);
    for (int i = 0; i < 3; i++) g.box(x0 + .18f, 2.88f, z + .75f + (f32)i * .13f, x0 + .62f, 2.92f, z + .78f + (f32)i * .13f, k.metalD);
    for (int i = 0; i < 2; i++) g.box(-.2f + (f32)i * .4f, 2.75f, z + .08f, .08f + (f32)i * .4f, 3.0f, z + .34f, k.metal);
}
void crown(Kit& k, f32 x0, f32 y0, f32 x1, f32 y1, f32 z, int var) {  // マンション頂部の様式差
    Grid& g = k.g;
    switch (k.race) {
        case 0: g.box(x0 - .10f, y0 - .10f, z - .06f, x1 + .10f, y0 + .02f, z + .04f, k.roofPlain); break;
        case 1:
            for (int i = 0; i < 6; i++) g.leaves(lerp(x0, x1, ((f32)i + .5f) / 6.f), y0 + .05f, z + .16f, .26f, .20f, k.green, k.greenB);
            break;
        case 2:
            battlement(k, x0, x1, y0, z + .12f, k.stoneD);
            g.box(x0 - .06f, y0 - .08f, z - .16f, x1 + .06f, y0, z - .04f, k.metal);
            break;
        case 3:
            for (int i = 0; i < 5; i++) {
                f32 x = lerp(x0 + .1f, x1 - .1f, (f32)i / 4.f);
                g.beam({x, y0 + .05f, z + .1f}, {x, y0 - .05f, z + .62f}, .09f, k.accent, .02f);
            }
            break;
        case 4:
            g.box(x0 + .3f, y0 + .3f, z + .1f, x1 - .3f, y1 - .2f, z + .34f, k.modern);
            g.box(x0 - .05f, y0 - .07f, z - .02f, x1 + .05f, y0, z + .10f, k.accent);
            break;
        case 5: g.pagoda(-1.35f, 1.35f, 1.35f, 3.25f, z + .74f, .62f, .30f, k.roof); break;
        case 6: g.dome(0, 2.35f, z + .72f, .85f, .62f, .50f, k.roof); break;
        default:
            gear(k, x0 + .55f, y0 - .06f, z + .28f, .40f);
            g.cyl(x1 - .4f, 2.8f, z, z + .9f, .13f, k.metal);
            break;
    }
    (void)y1;
    (void)var;
}
void raceCrown(Kit& k, f32 cx, f32 cy, f32 z, f32 s) {
    Grid& g = k.g;
    switch (k.race) {
        case 0: g.prism(cx, cy, z, z + .9f * s, .75f * s, 4, k.roofPlain, .05f, PI / 4); break;
        case 1: g.leaves(cx, cy, z + .35f * s, .75f * s, .55f * s, k.green, k.greenB); break;
        case 2:
            g.box(cx - .6f * s, cy - .5f * s, z, cx + .6f * s, cy + .5f * s, z + .35f * s, k.metal);
            g.box(cx - .4f * s, cy - .35f * s, z + .35f * s, cx + .4f * s, cy + .35f * s, z + .6f * s, k.gold);
            break;
        case 3:
            for (int i = 0; i < 5; i++) {
                f32 a = PI + (f32)i / 4.f * PI;
                g.beam({cx + std::cos(a) * .6f * s, cy + std::sin(a) * .5f * s, z},
                    {cx + std::cos(a) * .85f * s, cy + std::sin(a) * .7f * s, z + 1.1f * s}, .10f * s, k.accent, .02f);
            }
            break;
        case 4:
            for (int i = 0; i < 4; i++) {
                f32 r = (.8f - (f32)i * .2f) * s;
                g.box(cx - r, cy - r * .8f, z + (f32)i * .2f * s, cx + r, cy + r * .8f, z + (f32)(i + 1) * .2f * s, i & 1 ? k.accent : k.modern);
            }
            break;
        case 5: g.pagoda(cx - .95f * s, cy - .8f * s, cx + .95f * s, cy + .8f * s, z, .75f * s, .32f * s, k.roof); break;
        case 6:
            g.ell(cx, cy, z + .35f * s, .55f * s, .5f * s, .55f * s, k.white);
            g.torus(cx, cy, z + .35f * s, .8f * s, .05f, k.neon);
            break;
        default: gear(k, cx, cy - .5f * s, z + .45f * s, .6f * s); break;
    }
}
void sign(Kit& k, f32 x, f32 y, f32 z, f32 s) {
    k.g.box(x - s, y - .05f, z, x + s, y + .05f, z + s * 1.1f, k.dark);
    k.g.box(x - s * .8f, y - .09f, z + s * .18f, x + s * .8f, y - .03f, z + s * .92f, k.cloth);
    k.g.box(x - s * .55f, y - .11f, z + s * .42f, x + s * .55f, y - .07f, z + s * .66f, k.neonW);
}
void helipad(Kit& k, f32 x, f32 y, f32 z) {
    if (z < 0) return;
    k.g.cyl(x, y, z, z + .08f, .55f, k.asphalt);
    k.g.ring(x, y, z + .06f, z + .10f, .50f, .07f, k.white);
}
void vines(Kit& k, f32 x0, f32 x1, f32 y, f32 h) {
    u32 s = k.g.rng.next();
    k.g.fill({x0, y - .16f, .1f}, {x1, y + .02f, h}, [&](vec3 p) {
        f32 n = vnoise(p.x * 3.2f, p.z * .9f, s) * .7f + vnoise(p.x * 11, p.z * 9, s + 1) * .3f;
        return n > .60f && p.y > y - .10f - (n - .6f) * .3f ? (int)(n > .7f ? k.greenB : k.green) : -1;
    });
}
void gear(Kit& k, f32 x, f32 y, f32 z, f32 r) {
    k.g.fill({x - r * 1.2f, y - .07f, z - r * 1.2f}, {x + r * 1.2f, y + .05f, z + r * 1.2f}, [&](vec3 p) {
        f32 dx = p.x - x, dz = p.z - z, d = std::sqrt(dx * dx + dz * dz), a = std::atan2(dz, dx);
        f32 rr = r * (1.f + (std::sin(a * 9) > 0 ? .16f : -.02f));
        return p.y > y - .07f && p.y < y + .05f && d < rr && d > r * .28f
            ? (int)(d > r * .74f || std::fabs(std::sin(a * 1.5f)) < .3f ? k.accent : k.metalD)
            : -1;
    });
}
void laundry(Kit& k, f32 x0, f32 x1, f32 y, f32 z) {
    k.g.box(x0, y - .02f, z, x0 + .04f, y + .02f, z + .5f, k.woodD);
    k.g.box(x1 - .04f, y - .02f, z, x1, y + .02f, z + .5f, k.woodD);
    k.g.box(x0, y - .01f, z + .46f, x1, y + .01f, z + .48f, k.dark);
    int n = 4;
    for (int i = 0; i < n; i++) {
        f32 x = lerp(x0 + .1f, x1 - .28f, (f32)i / (f32)(n - 1));
        k.g.box(x, y - .02f, z + (i & 1 ? .16f : .22f), x + .19f, y + .02f, z + .46f, i & 1 ? k.cloth : k.white);
    }
}

void fence(Kit& k, f32 x0, f32 x1, f32 y, f32 h) {
    if (k.race == 2 || k.race == 4) {
        lowWall(k, x0, x1, y, h * .8f);
        return;
    }
    M m = k.race == 7 ? k.metalD : (k.race == 3 ? k.bone : k.wood);
    for (f32 x = x0; x <= x1; x += .27f) {
        if (std::fabs(x) < .42f) continue;
        k.g.box(x - .035f, y - .03f, 0, x + .035f, y + .03f, h, m);
    }
    for (int s = 0; s < 2; s++) {
        f32 a = s ? .42f : x0, b = s ? x1 : -.42f;
        k.g.box(a, y - .015f, h * .62f, b, y + .015f, h * .62f + .05f, m);
    }
}
void lowWall(Kit& k, f32 x0, f32 x1, f32 y, f32 h) {
    k.g.box(x0, y - .08f, 0, -.45f, y + .08f, h, k.stone);
    k.g.box(.45f, y - .08f, 0, x1, y + .08f, h, k.stone);
    k.g.box(-.60f, y - .11f, 0, -.42f, y + .11f, h + .12f, k.stoneD);
    k.g.box(.42f, y - .11f, 0, .60f, y + .11f, h + .12f, k.stoneD);
}
void shrub(Kit& k, f32 x, f32 y, f32 r, f32 z) { k.g.leaves(x, y, z + r * .7f, r, r * .85f, k.green, k.greenB); }
void smallTree(Kit& k, f32 x, f32 y, f32 h) {
    k.g.beam({x, y, 0}, {x, y, h * .55f}, .06f, k.woodD);
    k.g.leaves(x, y, h * .72f, h * .32f, h * .34f, k.green, k.greenB);
}
void garden(Kit& k, f32 x0, f32 y0, f32 x1, f32 y1) {
    if (k.race == 7) {
        solar(k, x0, y0, 0, x1 - x0, y1 - y0);
        return;
    }
    k.g.box(x0, y0, 0, x1, y1, .06f, k.soil);
    int n = 0;
    for (f32 y = y0 + .10f; y < y1; y += .20f)
        for (f32 x = x0 + .10f; x < x1; x += .20f) {
            n++;
            k.g.leaves(x, y, .13f, .09f, .10f, k.green, (n * 7) % 5 == 0 ? k.accent : k.greenB);
        }
}
void planter(Kit& k, f32 x, f32 y) {
    k.g.box(x - .26f, y - .10f, 0, x + .26f, y + .10f, .14f, k.stoneD);
    k.g.leaves(x - .10f, y, .22f, .15f, .12f, k.green, k.greenB);
    k.g.leaves(x + .12f, y, .21f, .13f, .12f, k.green, k.accent);
}
void lampPost(Kit& k, f32 x, f32 y, int kind) {
    Grid& g = k.g;
    if (kind == 0) {
        g.box(x - .025f, y - .025f, 0, x + .025f, y + .025f, 1.0f, k.dark);
        g.box(x - .08f, y - .08f, .98f, x + .08f, y + .08f, 1.16f, k.winLit);
        g.box(x - .10f, y - .10f, 1.16f, x + .10f, y + .10f, 1.21f, k.dark);
    } else if (kind == 1) {
        g.box(x - .03f, y - .03f, 0, x + .03f, y + .03f, 1.25f, k.metalD);
        g.ell(x, y, 1.33f, .10f, .10f, .11f, k.winLit);
    } else {
        g.box(x - .03f, y - .03f, 0, x + .03f, y + .03f, 1.45f, k.metal);
        g.box(x - .22f, y - .05f, 1.42f, x + .06f, y + .05f, 1.48f, k.metal);
        g.box(x - .22f, y - .05f, 1.38f, x - .06f, y + .05f, 1.43f, k.neonW);
    }
}
void crate(Kit& k, f32 x, f32 y, f32 z, f32 s) {
    k.g.box(x - s * .5f, y - s * .5f, z, x + s * .5f, y + s * .5f, z + s, k.wood);
    k.g.box(x - s * .52f, y - s * .53f, z, x - s * .38f, y, z + s, k.woodD);
    k.g.box(x + s * .38f, y - s * .53f, z, x + s * .52f, y, z + s, k.woodD);
    k.g.box(x - s * .52f, y - s * .53f, z + s * .86f, x + s * .52f, y + s * .5f, z + s * 1.02f, k.woodD);
}
void barrel(Kit& k, f32 x, f32 y, f32 z, f32 s) {
    k.g.cyl(x, y, z, z + .22f * s, .15f * s, k.wood, .19f * s);
    k.g.cyl(x, y, z + .22f * s, z + .44f * s, .19f * s, k.wood, .15f * s);
    k.g.ring(x, y, z + .09f * s, z + .13f * s, .19f * s, .05f, k.metalD);
    k.g.ring(x, y, z + .32f * s, z + .36f * s, .19f * s, .05f, k.metalD);
}
void log(Kit& k, f32 x, f32 y, f32 w) { k.g.beam({x - w * .5f, y, .10f}, {x + w * .5f, y + .05f, .10f}, .10f, k.woodD); }
void woodpile(Kit& k, f32 x, f32 y) {
    for (int r = 0; r < 3; r++)
        for (int i = 0; i < 3 - r; i++)
            k.g.beam({x - .15f + (f32)i * .17f + (f32)r * .085f, y - .3f, .09f + (f32)r * .15f},
                {x - .15f + (f32)i * .17f + (f32)r * .085f, y + .3f, .09f + (f32)r * .15f}, .08f, r & 1 ? k.wood : k.woodD);
}
void hay(Kit& k, f32 x, f32 y, f32 s) {
    k.g.cyl(x, y, 0, .34f * s, .34f * s, k.thatch, .30f * s);
    k.g.dome(x, y, .32f * s, .32f * s, .32f * s, .28f * s, k.thatch);
}
void campfire(Kit& k, f32 x, f32 y, f32 s) {
    for (int i = 0; i < 6; i++) {
        f32 a = (f32)i * TAU / 6;
        k.g.ell(x + std::cos(a) * .22f * s, y + std::sin(a) * .2f * s, .05f * s, .07f * s, .07f * s, .07f * s, k.stoneD);
    }
    k.g.beam({x - .14f * s, y, .04f}, {x + .10f * s, y, .20f * s}, .04f * s, k.woodD);
    k.g.beam({x + .14f * s, y, .04f}, {x - .10f * s, y, .20f * s}, .04f * s, k.woodD);
    M f1 = k.fireM(0), f2 = k.fireM(1);
    k.g.cyl(x, y, .08f, .48f * s, .13f * s, f1, .02f);
    k.g.cyl(x, y - .03f, .08f, .30f * s, .08f * s, f2, .02f);
}
void banner(Kit& k, f32 x, f32 y, f32 z, f32 h) {
    k.g.box(x - .22f, y - .05f, z + h - .05f, x + .22f, y, z + h, k.woodD);
    k.g.fill({x - .18f, y - .06f, z}, {x + .18f, y, z + h}, [&](vec3 p) {
        f32 tail = std::fabs(p.x - x) * .8f;
        return p.y > y - .06f && p.z > z + .14f - tail && std::fabs(p.x - x) < .18f
            ? (int)(std::fabs(p.x - x) < .05f && p.z > z + h * .3f ? k.gold : k.cloth)
            : -1;
    });
}
void flag(Kit& k, f32 x, f32 y, f32 z, f32 h) {
    k.g.box(x - .03f, y - .03f, z, x + .03f, y + .03f, z + h, k.woodD);
    k.g.ell(x, y, z + h, .05f, .05f, .05f, k.gold);
    k.g.fill({x, y - .06f, z + h * .45f}, {x + h * .62f, y + .06f, z + h}, [&](vec3 p) {
        f32 t = (p.x - x) / (h * .60f), wv = std::sin(t * 7) * .035f, c = z + h * .76f + std::sin(t * 5) * h * .03f;
        return t > 0 && t < 1 && std::fabs(p.y - y - wv) < .5f / k.g.R + .015f && std::fabs(p.z - c) < h * .19f * (1 - t * .15f) ? (int)k.cloth : -1;
    });
}
void column(Kit& k, f32 x, f32 y, f32 z, f32 h, f32 r, M m) {
    k.g.cyl(x, y, z, z + h, r, m, r * .86f);
    k.g.box(x - r * 1.3f, y - r * 1.3f, z, x + r * 1.3f, y + r * 1.3f, z + .08f, m);
    k.g.box(x - r * 1.3f, y - r * 1.3f, z + h - .08f, x + r * 1.3f, y + r * 1.3f, z + h, m);
}
void steps(Kit& k, f32 x0, f32 x1, f32 y0, f32 y1, f32 z, int n, M m) {
    for (int i = 0; i < n; i++) k.g.box(x0 + (f32)i * .04f, lerp(y0, y1, (f32)i / (f32)n), 0, x1 - (f32)i * .04f, y1, z * (f32)(i + 1) / (f32)n, m);
}
void statue(Kit& k, f32 x, f32 y, f32 z, f32 s, M m) {
    Grid& g = k.g;
    g.box(x - .30f * s, y - .30f * s, z, x + .30f * s, y + .30f * s, z + .30f * s, k.stoneD);
    f32 b = z + .3f * s;
    g.beam({x - .09f * s, y, b}, {x - .07f * s, y, b + .45f * s}, .08f * s, m);
    g.beam({x + .09f * s, y, b}, {x + .07f * s, y, b + .45f * s}, .08f * s, m);
    g.ell(x, y, b + .70f * s, .20f * s, .13f * s, .30f * s, m);
    g.ell(x, y, b + 1.12f * s, .14f * s, .13f * s, .15f * s, m);
    g.beam({x + .18f * s, y, b + .85f * s}, {x + .34f * s, y - .05f * s, b + 1.35f * s}, .06f * s, m);
    g.beam({x - .18f * s, y, b + .85f * s}, {x - .26f * s, y - .05f * s, b + .5f * s}, .06f * s, m);
}
void battlement(Kit& k, f32 x0, f32 x1, f32 y, f32 z, M m) {
    for (f32 x = x0; x < x1 - .05f; x += .40f) k.g.box(x, y - .06f, z, x + .22f, y + .14f, z + .24f, m);
}

void jar(Kit& k, f32 x, f32 y, f32 s) {
    k.g.cyl(x, y, 0, .20f * s, .09f * s, k.brick, .15f * s);
    k.g.cyl(x, y, .20f * s, .34f * s, .15f * s, k.brick, .07f * s);
    k.g.ring(x, y, .34f * s, .38f * s, .09f * s, .04f, k.brick);
    k.g.ring(x, y, .18f * s, .22f * s, .155f * s, .04f, k.accent);
}
void hideRack(Kit& k, f32 x, f32 y) {
    Grid& g = k.g;
    for (f32 s : {-.34f, .34f}) {
        g.beam({x + s, y - .10f, 0}, {x + s, y, .72f}, .025f, k.woodD);
        g.beam({x + s, y + .10f, 0}, {x + s, y, .72f}, .025f, k.woodD);
    }
    g.beam({x - .40f, y, .70f}, {x + .40f, y, .70f}, .025f, k.woodD);
    if (k.race == 6 || k.race == 4)
        for (int i = 0; i < 4; i++) {
            f32 px = x - .25f + (f32)i * .17f;
            g.ell(px, y - .02f, .54f, .035f, .02f, .11f, k.metal);
            g.box(px - .04f, y - .03f, .40f, px + .04f, y, .44f, k.metal);
        }  // 干し魚
    else
        g.fill({x - .28f, y - .03f, .16f}, {x + .28f, y + .01f, .70f}, [&](vec3 p) {
            f32 w = .24f + .05f * std::sin(p.z * 14);
            return std::fabs(p.x - x) < w && p.y > y - .03f ? (int)k.cloth2 : -1;
        });
}
void stairs(Kit& k, f32 x0, f32 x1, f32 y0, f32 y1, f32 z0, f32 z1) {
    if (z1 <= z0) return;
    int n = tmax(2, (int)((z1 - z0) / .12f));
    for (int i = 0; i < n; i++) k.g.box(x0, lerp(y0, y1, (f32)i / (f32)n), z0, x1, y1, lerp(z0, z1, (f32)(i + 1) / (f32)n), k.stoneD);
}
void antenna(Kit& k, f32 x, f32 y, f32 z, f32 h) {
    k.g.beam({x, y, z}, {x, y, z + h}, .022f, k.metalD);
    for (int i = 0; i < 4; i++)
        k.g.box(x - .20f + (f32)i * .025f, y - .012f, z + h * (.62f + (f32)i * .10f), x + .20f - (f32)i * .025f, y + .012f,
            z + h * (.62f + (f32)i * .10f) + .025f, k.metalD);
}
void bicycle(Kit& k, f32 x, f32 y) {
    Grid& g = k.g;
    for (f32 s : {-.13f, .13f}) g.torus(x + s, y, .10f, .085f, .016f, k.dark, 1);
    g.beam({x - .13f, y, .10f}, {x - .02f, y, .21f}, .013f, k.cloth);
    g.beam({x + .11f, y, .21f}, {x - .02f, y, .21f}, .013f, k.cloth);
    g.beam({x + .13f, y, .10f}, {x + .09f, y, .27f}, .013f, k.metal);
    g.box(x - .07f, y - .02f, .24f, x + .01f, y + .02f, .265f, k.dark);
    g.box(x + .05f, y - .05f, .27f, x + .12f, y + .05f, .285f, k.dark);
}
void raceDeco(Kit& k, f32 x0, f32 x1, f32 y, f32 h) {
    Grid& g = k.g;
    f32 cx = (x0 + x1) * .5f;
    switch (k.race) {
        case 0: g.box(x0 - .02f, y - .03f, h - .30f, x1 + .02f, y + .02f, h - .20f, k.cloth); break;
        case 1:
            for (int i = 0; i < 5; i++) {
                f32 x = lerp(x0 + .2f, x1 - .2f, (f32)i / 4.f);
                g.leaves(x, y - .10f, h - .05f, .20f, .14f, k.green, i & 1 ? k.flower(0) : k.greenB);
            }
            break;
        case 2:
            for (f32 x : {x0, x1 - .16f}) {
                g.box(x, y - .07f, 0, x + .16f, y + .04f, h, k.metal);
                g.box(x - .03f, y - .10f, h - .24f, x + .19f, y + .04f, h - .06f, k.gold);
            }
            break;
        case 3:
            for (f32 x : {x0 + .05f, x1 - .05f}) {
                g.beam({x, y - .05f, h - .35f}, {x + (x < cx ? -.16f : .16f), y - .16f, h + .30f}, .07f, k.accent, .02f);
            }
            g.box(x0, y - .05f, h - .16f, x1, y + .02f, h - .04f, k.dark);
            break;
        case 4: g.box(x0, y - .05f, h - .24f, x1, y + .02f, h - .06f, k.accent); break;
        case 5:
            for (int i = 0; i < 6; i++) {
                f32 x = lerp(x0 + .2f, x1 - .2f, (f32)i / 5.f);
                g.box(x - .008f, y - .12f, h - .12f, x + .008f, y - .10f, h, k.dark);
                g.ell(x, y - .11f, h - .20f, .075f, .075f, .095f, k.winLit);
            }
            g.box(x0, y - .14f, h, x1, y, h + .05f, k.ridge);
            break;
        case 6:
            for (int i = 0; i < 9; i++)
                g.ell(lerp(x0 + .1f, x1 - .1f, (f32)i / 8.f), y - .03f, h - .08f, .12f, .05f, .10f, i & 1 ? k.white : k.accent);
            break;
        default:
            g.beam({x0 + .12f, y - .07f, .05f}, {x0 + .12f, y - .07f, h}, .045f, k.accent);
            g.beam({x0 + .24f, y - .06f, .05f}, {x0 + .24f, y - .06f, h}, .03f, k.metalD);
            gear(k, x1 - .35f, y - .06f, h - .36f, .26f);
            break;
    }
}

}  // namespace gb::vox
