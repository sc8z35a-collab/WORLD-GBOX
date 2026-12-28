// 限界突破の住居 Lv9 高層タワー / Lv10 空中庭園 / Lv11 未来マンション / Lv12 天空都市核
// 断面の形・外板・頂部を種族ごとに変え、さらに 3 つの構成を持つ
#include "tools/artgen/parts.h"

namespace gb::vox {

// 平面形: 中心からの角度 → 半径の倍率
static f32 sect(int race, f32 a) {
    auto poly = [&](int n, f32 rot) {
        f32 s = TAU / (f32)n, t = std::fmod(a + rot + TAU * 4, s) - s * .5f;
        return std::cos(s * .5f) / std::cos(t);
    };
    switch (race) {
        case 0: return tmin(1.16f * poly(4, PI / 4 + PI / 4), 1.02f);            // 隅切りの四角
        case 1: return .92f + .13f * std::cos(3 * (a + PI / 2));                 // 三つ葉
        case 2: return poly(6, PI / 6) * 1.06f;                                  // 六角
        case 3: return .80f + .30f * std::pow(std::fabs(std::cos(2 * a)), 3.f);  // 星形
        case 4: {
            f32 q = poly(4, PI / 2) * 1.18f;
            return std::fabs(std::sin(2 * a)) > .93f ? tmin(q, 1.0f) * .9f : tmin(q, 1.08f);
        }  // 段欠きの四角
        case 5: return poly(8, PI / 8) * 1.04f;                       // 八角
        case 6: return .97f + .05f * std::cos(10 * a);                // 波形
        default: return .96f + (std::sin(a * 8) > .1f ? .07f : 0.f);  // 歯車
    }
}
template<class F> static void shaft(Kit& k, f32 cx, f32 cy, f32 z0, f32 z1, F&& rad, f32 tw0, f32 tw1, M m, f32 hollow = 0) {
    f32 rm = 0;
    for (int i = 0; i <= 8; i++) rm = tmax(rm, rad((f32)i / 8.f));
    rm *= 1.2f;
    f32 inv = 1.f / tmax(1e-3f, z1 - z0);
    k.g.fill({cx - rm, cy - rm, z0}, {cx + rm, cy + rm, z1}, [&](vec3 p) {
        if (p.z < z0 || p.z > z1) return -1;
        f32 dx = p.x - cx, dy = p.y - cy, d2 = dx * dx + dy * dy;
        if (d2 > rm * rm) return -1;
        f32 t = (p.z - z0) * inv, r = rad(t) * sect(k.race, std::atan2(dy, dx) - lerp(tw0, tw1, t));
        if (d2 > r * r) return -1;
        if (hollow > 0 && d2 < sq(r - hollow)) return -1;
        return (int)m;
    });
}
static void slab(Kit& k, f32 cx, f32 cy, f32 z0, f32 z1, f32 r, f32 tw, M m, f32 hollow = 0) {
    shaft(k, cx, cy, z0, z1, [&](f32) { return r; }, tw, tw, m, hollow);
}
static void greens(Kit& k, f32 cx, f32 cy, f32 z, f32 r, f32 tw, int n, int seed, f32 s = 1) {
    for (int j = 0; j < n; j++) {
        u32 h = hash3(seed, j, k.race, 77);
        if (h % 6 == 0) continue;
        f32 a = PI + (f32)j / (f32)(n - 1) * PI, rr = r * sect(k.race, a - tw) - .14f * s, q = (.75f + (f32)(h >> 8 & 255) / 512.f) * s;
        f32 x = cx + std::cos(a) * rr, y = cy + std::sin(a) * rr;
        if (h % 5 == 1)
            k.g.leaves(x, y, z + .07f * s, .16f * q, .12f * q, k.green, k.flower((int)(h >> 5) & 1));
        else
            k.g.leaves(x, y, z + .10f * s, .19f * q, .20f * q, k.green, k.greenB);
        if (h % 4 == 0)
            k.g.fill({x - .10f, y - .12f, z - .45f * s}, {x + .10f, y - .02f, z},
                [&](vec3 p) { return vnoise(p.x * 17, p.z * 7, h) > .52f ? (int)k.greenB : -1; });  // しだれる蔦
    }
}
static void falls(Kit& k, f32 x, f32 y, f32 z0, f32 z1, f32 w) {
    k.g.box(x - w * .5f, y - .06f, z0, x + w * .5f, y + .04f, z1, k.waterfall());
    k.g.box(x - w * .8f, y - .16f, z0 - .02f, x + w * .8f, y + .06f, z0 + .08f, k.white);
}
static void podium(Kit& k, int var) {
    Grid& g = k.g;
    M sh = k.shellM();
    switch (k.race) {
        case 0:
        case 5:
        case 4:
            g.box(-1.92f, .32f, 0, 1.92f, 3.6f, .86f, k.modern2);
            g.box(-1.72f, .27f, .10f, 1.72f, .38f, .74f, k.glassWall());
            g.box(-1.96f, .24f, .82f, 1.96f, 3.64f, .96f, k.race == 5 ? k.ridge : (k.race == 4 ? k.accent : k.white));
            if (k.race == 5) g.pagoda(-1.95f, .15f, 1.95f, 3.8f, .92f, .40f, .22f, k.roof);
            if (k.race == 4)
                for (int i = 0; i < 4; i++)
                    g.box(-1.9f + (f32)i * .10f, .32f + (f32)i * .1f, .9f + (f32)i * .11f, 1.9f - (f32)i * .10f, 3.6f, 1.02f + (f32)i * .11f,
                        i & 1 ? k.accent : k.modern);
            break;
        case 2:
        case 3:
            g.box(-1.92f, .32f, 0, 1.92f, 3.6f, .92f, k.stone);
            battlement(k, -1.92f, 1.9f, .34f, .92f, k.stoneD);
            g.box(-.9f, .27f, .1f, .9f, .38f, .7f, k.glassWall());
            for (f32 x : {-1.86f, 1.86f}) g.beam({x, .34f, 0}, {x, .34f, 1.5f}, .10f, k.race == 3 ? k.accent : k.metal, k.race == 3 ? .02f : .08f);
            break;
        default:
            g.cyl(0, 2.0f, 0, .60f, 1.90f, sh);
            g.ring(0, 2.0f, .14f, .46f, 1.92f, .08f, k.glassWall());
            g.ring(0, 2.0f, .54f, .66f, 1.96f, .16f, k.race == 1 ? k.wood : k.white);
            break;
    }
    g.box(-.60f, .02f, .68f, .60f, .34f, .77f, k.white);
    g.box(-.55f, .05f, .64f, .55f, .30f, .68f, k.neonW);  // 車寄せのひさし
    for (f32 x : {-.52f, .52f}) g.box(x - .025f, .06f, 0, x + .025f, .11f, .66f, k.metal);
    g.box(-.26f, .22f, .04f, .26f, .33f, .56f, k.glass);
    g.box(-.012f, .20f, .04f, .012f, .26f, .56f, k.metal);
    for (f32 x : {-1.72f, 1.72f}) shrub(k, x, .12f, .18f);
    for (f32 x : {-1.15f, 1.15f}) planter(k, x, .12f);
    (void)var;
}
static void topper(Kit& k, f32 x, f32 y, f32 z, f32 s, f32 mast) {  // 種族ごとの頂部と航空灯
    raceCrown(k, x, y, z, s);
    if (mast > 0) {
        k.g.beam({x, y + .1f, z}, {x, y + .1f, z + mast}, .055f, k.metal, .02f);
        k.g.ell(x, y + .1f, z + mast, .07f, .07f, .07f, k.neon);
    }
}
static void ribs(Kit& k, f32 cx, f32 cy, f32 z0, f32 z1, f32 r0, f32 r1, f32 tw0, f32 tw1, int n, f32 th, M m) {  // 外骨格
    int seg = tmax(2, (int)((z1 - z0) * 2.2f));
    for (int i = 0; i < n; i++)
        for (int j = 0; j < seg; j++) {
            auto at = [&](f32 t) {
                f32 tw = lerp(tw0, tw1, t), a = PI * 1.5f + ((f32)i + .5f - (f32)n * .5f) * TAU / (f32)n + tw,
                    r = lerp(r0, r1, t) * sect(k.race, a - tw);
                return vec3{cx + std::cos(a) * r, cy + std::sin(a) * r, lerp(z0, z1, t)};
            };
            k.g.beam(at((f32)j / (f32)seg), at((f32)(j + 1) / (f32)seg), th, m);
        }
}

// ================================================================ Lv9
void skyTower(Kit& k, int var) {
    Grid& g = k.g;
    M gl = k.glassWall(), sh = k.modern;
    podium(k, var);
    f32 cy = 2.05f;
    if (var == 0) {  // 段状に細くなる塔
        const f32 zs[4] = {.9f, 5.6f, 8.6f, 10.4f}, rs[3] = {1.52f, 1.18f, .82f};
        for (int i = 0; i < 3; i++) {
            slab(k, 0, cy, zs[i], zs[i + 1], rs[i], 0, gl);
            slab(k, 0, cy, zs[i + 1] - .10f, zs[i + 1] + .08f, rs[i] + .09f, 0, k.race == 5 ? k.ridge : (k.race == 2 ? k.metal : sh));
            ribs(k, 0, cy, zs[i], zs[i + 1], rs[i] + .02f, rs[i] + .02f, 0, 0, k.race == 2 || k.race == 3 ? 6 : 8, .055f,
                k.race == 3 ? k.accent : (k.race == 2 ? k.metal : sh));
            if (k.race == 5 && i < 2) {
                f32 r = rs[i] + .30f;
                g.pagoda(-r, cy - r, r, cy + r, zs[i + 1], .42f, .26f, k.roof);
            }
            if (k.race == 1 || k.race == 4) greens(k, 0, cy, zs[i + 1] + .06f, rs[i], 0, 8, i);
            if (k.race == 6) g.torus(0, cy, zs[i + 1], rs[i] + .10f, .09f, k.white);
            if (k.race == 7) {
                gear(k, -rs[i] * .4f, cy - rs[i] - .02f, zs[i + 1] - .45f, .32f);
                g.beam({rs[i] * .8f, cy - rs[i] * .72f, zs[i]}, {rs[i] * .8f, cy - rs[i] * .72f, zs[i + 1]}, .07f, k.accent);
            }
        }
        g.box(-.15f, cy - 1.60f, .95f, .15f, cy - 1.30f, 5.5f, k.neon);
        topper(k, 0, cy, zs[3], 1.0f, 2.1f);
    } else if (var == 1) {  // ねじれながら細る一本柱
        f32 h = 11.0f, tw = k.race == 0 || k.race == 4 ? .55f : 1.0f;
        shaft(k, 0, cy, .9f, h, [&](f32 t) { return lerp(1.50f, .72f, std::pow(t, 1.3f)); }, 0, tw, gl);
        ribs(k, 0, cy, .9f, h, 1.53f, .74f, 0, tw, k.race == 3 ? 8 : 6, .065f,
            k.race == 3 || k.race == 7 ? k.accent : (k.race == 2 || k.race == 5 ? k.metal : k.white));
        for (int i = 1; i < 5; i++) {
            f32 t = (f32)i / 5.f, z = lerp(.9f, h, t);
            slab(k, 0, cy, z - .06f, z + .05f, lerp(1.50f, .72f, std::pow(t, 1.3f)) + .06f, tw * t, i & 1 ? k.neon : sh);
        }
        topper(k, 0, cy, h, .85f, 1.9f);
    } else {  // 双塔と空中回廊
        for (int s = 0; s < 2; s++) {
            f32 x = s ? .92f : -.92f, h = s ? 8.8f : 10.6f, r = .82f;
            shaft(k, x, cy, .9f, h, [&](f32 t) { return r * (1 - .12f * t); }, 0, 0, gl);
            ribs(k, x, cy, .9f, h, r + .02f, r * .9f, 0, 0, 5, .05f, k.race == 3 ? k.accent : (k.race == 2 ? k.metal : sh));
            for (int i = 1; i <= 3; i++) slab(k, x, cy, lerp(.9f, h, (f32)i / 3.f) - .08f, lerp(.9f, h, (f32)i / 3.f) + .06f, r + .06f, 0, sh);
            topper(k, x, cy, h, .62f, s ? .9f : 1.7f);
        }
        for (f32 z : {4.0f, 6.7f}) {
            g.box(-.60f, cy - .45f, z, .60f, cy + .45f, z + .55f, gl);
            g.box(-.62f, cy - .50f, z - .09f, .62f, cy + .5f, z, k.white);
            g.box(-.62f, cy - .50f, z + .55f, .62f, cy + .5f, z + .64f, k.teamPanel());
            greens(k, 0, cy, z + .62f, .5f, 0, 4, (int)z, .8f);
        }
    }
    g.box(-1.0f, .30f, .98f, 1.0f, .36f, 1.10f, k.cloth);
}

// ================================================================ Lv10
void skyGarden(Kit& k, int var) {
    Grid& g = k.g;
    M gl = k.glassWall();
    podium(k, var);
    f32 cy = 2.0f, base = k.race == 0 || k.race == 4 || k.race == 5 || k.race == 2 || k.race == 3 ? .9f : .6f, h = 12.2f;
    M deck = k.race == 5 ? k.ridge : (k.race == 2 ? k.metal : (k.race == 4 ? k.modern : k.white));
    int tiers = var == 2 ? 6 : 7;
    for (int i = 0; i < tiers; i++) {
        f32 t0 = (f32)i / (f32)tiers, t1 = (f32)(i + 1) / (f32)tiers, z0 = lerp(base, h, t0), z1 = lerp(base, h, t1);
        f32 r = var == 2 ? lerp(1.62f, .62f, std::pow(t0, .8f)) : lerp(1.46f, .92f, t0), ang = var == 1 ? (f32)i * .24f : 0.f;
        f32 ox = var == 2 ? (i & 1 ? .16f : -.16f) * (1 - t0) : 0.f;
        if (k.race == 6)
            shaft(k, ox, cy, z0, z1 - .16f, [&](f32 t) { return r * (.86f + .14f * std::sin(t * PI)); }, ang, ang, gl);  // ふくらんだ泡の階
        else if (k.race == 3)
            shaft(k, ox, cy, z0, z1 - .16f, [&](f32 t) { return r * (1.02f - .16f * t); }, ang, ang, gl);  // 反り返る牙の階
        else
            slab(k, ox, cy, z0, z1 - .16f, r, ang, gl);
        ribs(k, ox, cy, z0, z1 - .16f, r + .02f, r + .02f, ang, ang, 6, .045f,
            k.race == 1 ? k.wood : (k.race == 3 ? k.accent : (k.race == 2 || k.race == 7 ? k.metal : k.modern)));
        f32 tr = r + .28f;
        slab(k, ox, cy, z1 - .18f, z1 - .04f, tr, ang, deck);
        slab(k, ox, cy, z1 - .04f, z1 + .06f, tr, ang, k.railM(), .05f);
        if (k.race == 5) g.pagoda(ox - tr - .1f, cy - tr - .1f, ox + tr + .1f, cy + tr, z1 - .30f, .22f, .20f, k.roof);
        if (k.race == 1)
            for (int j = 0; j < 5; j++) {
                f32 a = PI + ((f32)j + .5f) / 5.f * PI;
                g.beam({ox + std::cos(a) * r * .8f, cy + std::sin(a) * r * .8f, z0 + .3f}, {ox + std::cos(a) * tr, cy + std::sin(a) * tr, z1 - .12f},
                    .055f, k.wood);
            }
        greens(k, ox, cy, z1, tr, ang, 11, i + var * 10, 1.05f);
        if (i % 2 == 0) slab(k, ox, cy, z0 + .02f, z0 + .09f, r + .05f, ang, k.neon);
        if (k.race == 7) {
            f32 a = PI * 1.5f + (i & 1 ? .5f : -.5f);
            gear(k, ox + std::cos(a) * tr, cy + std::sin(a) * tr - .02f, z1 - .1f, .24f);
        }
        if (i && (i + var) % 3 == 0) falls(k, ox + (i & 1 ? .45f : -.45f), cy - tr * .93f, z0 - .06f, z1 - .10f, .16f);
    }
    if (k.race == 6 || k.race == 0 || k.race == 7) g.dome(0, cy, h - .05f, .72f, .72f, .72f, gl);
    if (k.race == 1) {
        g.beam({0, cy, h - .2f}, {0, cy, h + .7f}, .12f, k.woodD);
        g.leaves(0, cy, h + 1.0f, .85f, .62f, k.green, k.greenB);
    } else
        g.leaves(0, cy, h + .12f, .55f, .40f, k.green, k.greenB);
    topper(k, 0, cy, h + (k.race == 1 ? 1.3f : .55f), .62f, .9f);
}

// ================================================================ Lv11
static void module(Kit& k, f32 cx, f32 cy, f32 z, f32 w, f32 d, f32 h, int i, bool team) {  // 住居モジュール
    Grid& g = k.g;
    M sh = team ? k.teamPanel() : k.shellM(), gl = k.glassWall();
    switch (k.race) {
        case 1:
            g.ell(cx, cy, z + h * .5f, w, d, h * .62f, sh);
            g.fill({cx - w, cy - d - .05f, z + h * .22f}, {cx + w, cy, z + h * .78f}, [&](vec3 p) {
                f32 e = sq((p.x - cx) / w) + sq((p.y - cy) / d) + sq((p.z - z - h * .5f) / (h * .62f));
                return e > .90f && e < 1.03f ? (int)gl : -1;
            });
            break;  // 種子
        case 2:
            g.prism(cx, cy, z, z + h * .5f, w * .88f, 6, sh, w * 1.06f);
            g.prism(cx, cy, z + h * .5f, z + h, w * 1.06f, 6, sh, w * .88f);
            g.box(cx - w * .62f, cy - d * 1.02f, z + h * .26f, cx + w * .62f, cy - d * .7f, z + h * .74f, gl);
            break;  // 削り出しの宝石
        case 3:
            g.fill({cx - w * 1.1f, cy - d, z}, {cx + w * 1.1f, cy + d, z + h}, [&](vec3 p) {
                f32 t = (p.z - z) / h;
                return std::fabs(p.x - cx) < w * (1.06f - .28f * t) && p.y > cy - d * (.78f + .28f * t) && p.y < cy + d * .9f ? (int)sh : -1;
            });
            g.box(cx - w * .72f, cy - d * 1.0f, z + h * .30f, cx + w * .72f, cy - d * .72f, z + h * .72f, gl);
            for (f32 s : {-1.f, 1.f})
                g.beam({cx + s * w * .95f, cy - d * .7f, z + h * .2f}, {cx + s * w * 1.28f, cy - d * .9f, z + h * 1.2f}, .08f, k.accent, .02f);
            break;
        case 4:
            for (int j = 0; j < 3; j++) {
                f32 e = (f32)j * .13f;
                g.box(cx - w + e, cy - d + e, z + h * (f32)j / 3.f, cx + w - e, cy + d - e, z + h * (f32)(j + 1) / 3.f, j == 1 ? gl : sh);
            }
            g.box(cx - w * .98f, cy - d - .02f, z + h * .30f, cx + w * .98f, cy - d + .06f, z + h * .36f, k.accent);
            break;
        case 5:
            g.box(cx - w, cy - d, z, cx + w, cy + d, z + h * .78f, sh);
            g.box(cx - w * .86f, cy - d - .03f, z + h * .18f, cx + w * .86f, cy - d + .08f, z + h * .66f, gl);
            g.pagoda(cx - w - .16f, cy - d - .16f, cx + w + .16f, cy + d + .1f, z + h * .74f, h * .34f, .16f, team ? k.roof : k.ridge);
            break;
        case 6:
            g.ell(cx, cy, z + h * .5f, w * 1.02f, d * 1.02f, h * .60f, sh);
            g.fill({cx - w, cy - d * 1.1f, z}, {cx + w, cy, z + h}, [&](vec3 p) {
                f32 e = sq((p.x - cx) / (w * .74f)) + sq((p.z - z - h * .5f) / (h * .34f));
                return e < 1 && p.y < cy - d * .45f && g.get((int)((p.x - g.lo.x) * g.R), (int)((p.y - g.lo.y) * g.R), (int)((p.z - g.lo.z) * g.R))
                    ? (int)gl
                    : -1;
            });
            g.torus(cx, cy, z + h * .04f, w * .7f, .05f, k.neon);
            break;
        case 7:
            g.prism(cx, cy, z, z + h, w * 1.02f, 8, sh, -1, PI / 8);
            g.box(cx - w * .52f, cy - d * 1.04f, z + h * .24f, cx + w * .52f, cy - d * .8f, z + h * .76f, gl);
            for (f32 s : {-1.f, 1.f}) {
                g.cyl(cx + s * w * .82f, cy - d * .55f, z - .06f, z + h + .1f, .10f, k.accent);
            }
            break;
        default:
            g.rbox(cx - w, cy - d, z, cx + w, cy + d, z + h, tmin(.26f, h * .4f), sh);
            g.box(cx - w + .14f, cy - d - .04f, z + h * .22f, cx + w - .14f, cy - d + .10f, z + h * .74f, gl);
            break;
    }
    g.box(cx - w * .72f, cy - d * .8f, z - .05f, cx + w * .72f, cy + d * .7f, z + .01f, k.neon);
    g.box(cx - .40f, cy - d - .30f, z + .12f, cx + .40f, cy - d + .04f, z + .18f, k.white);  // 飛行艇の発着デッキ
    g.box(cx - .38f, cy - d - .29f, z + .18f, cx + .38f, cy - d - .26f, z + .20f, k.neonW);
    if (i % 2) {
        g.leaves(cx - w * .5f, cy - d * .45f, z + h + .05f, .24f, .18f, k.green, k.greenB);
        g.leaves(cx + w * .5f, cy - d * .3f, z + h + .05f, .20f, .16f, k.green, k.flower(i & 1));
    }
}
void futureMansion(Kit& k, int var) {
    Grid& g = k.g;
    f32 cy = 2.0f, h = 11.4f;
    M sh = k.shellM(), gl = k.glassWall();
    slab(k, 0, cy, 0, .34f, 1.85f, 0, sh);
    slab(k, 0, cy, .34f, .42f, 1.80f, 0, k.neon, .10f);
    slab(k, 0, cy, .30f, .36f, 1.70f, 0, k.modern2);
    greens(k, 0, cy, .36f, 1.68f, 0, 8, 3, .8f);
    g.box(-.42f, .10f, .30f, .42f, .55f, .36f, k.white);
    if (var == 0) {  // 互い違いに浮かぶ
        shaft(k, 0, cy, .3f, h, [&](f32) { return .42f; }, 0, 0, gl);
        ribs(k, 0, cy, .3f, h, .46f, .46f, 0, 0, 4, .05f, k.metal);
        for (int i = 0; i < 6; i++) module(k, i & 1 ? .44f : -.44f, cy, 1.05f + (f32)i * 1.68f, 1.26f - (f32)i * .05f, .98f, 1.12f, i, i % 3 == 1);
        g.torus(0, cy, h * .56f, 1.80f, .05f, k.neonW);
    } else if (var == 1) {  // 芯に巻きつくらせん
        shaft(k, 0, cy, .3f, h, [&](f32 t) { return lerp(.62f, .44f, t); }, 0, 2.2f, gl);
        ribs(k, 0, cy, .3f, h, .64f, .46f, 0, 2.2f, 5, .05f, k.metal);
        for (int i = 0; i < 11; i++) {
            f32 a = PI * 1.5f + (f32)i * 1.05f, z = .85f + (f32)i * .92f;
            module(k, std::cos(a) * .98f, cy + std::sin(a) * .80f, z, .74f, .62f, .74f, i, i % 4 == 1);
            g.beam({0, cy, z + .3f}, {std::cos(a) * .8f, cy + std::sin(a) * .7f, z + .3f}, .10f, k.metal);
        }
    } else {  // 枝分かれする居住樹
        for (int i = 0; i < 3; i++) {
            f32 x = (f32)(i - 1) * .95f, y = cy + (i == 1 ? .35f : -.1f), hh = i == 1 ? h - .6f : 7.4f + (f32)i * .9f;
            g.beam({x * .25f, cy, .3f}, {x * .8f, y, hh * .35f}, .26f, sh, .20f);
            g.beam({x * .8f, y, hh * .35f}, {x, y, hh}, .20f, sh, .13f);
        }
        const f32 P[9][3] = {{-.95f, 2.3f, .80f}, {.95f, 3.1f, .80f}, {0, 4.2f, .86f}, {-1.0f, 5.0f, .76f}, {1.0f, 5.9f, .76f}, {0, 7.0f, .84f},
            {-.92f, 7.7f, .66f}, {.92f, 8.6f, .66f}, {0, 9.7f, .80f}};
        for (int i = 0; i < 9; i++) module(k, P[i][0], cy + (i % 3 == 2 ? .3f : -.05f), P[i][1], P[i][2], P[i][2] * .86f, 1.0f, i, i % 3 == 0);
        g.torus(0, cy + .1f, 6.5f, 1.72f, .05f, k.neon);
    }
    g.torus(0, cy, h - .1f, 1.15f, .07f, k.neon);
    topper(k, 0, cy, h, .75f, 1.6f);
}

// ================================================================ Lv12
static void island(Kit& k, f32 cx, f32 cy, f32 z, f32 r, int seed) {  // 浮遊島と小さな街
    Grid& g = k.g;
    g.fill({cx - r * 1.1f, cy - r * 1.1f, z - r * 1.5f}, {cx + r * 1.1f, cy + r * 1.1f, z}, [&](vec3 p) {
        f32 t = (z - p.z) / (r * 1.4f),
            rr = r * (1 - std::pow(sat(t), .7f)) * (1 + .28f * (vnoise(p.x * 3.3f + (f32)seed, p.y * 3.3f + p.z * 2.1f, 5) - .5f));
        return t >= 0 && sq(p.x - cx) + sq(p.y - cy) < rr * rr ? (int)(t < .10f ? k.green : k.stone) : -1;
    });
    slab(k, cx, cy, z - .02f, z + .07f, r * .92f, 0, k.white);
    for (int i = 0; i < 5; i++) {
        f32 a = (f32)i * 2.4f + (f32)seed, rr = i ? r * .52f : 0, hh = (i ? .55f : 1.25f) * r * (1 + .25f * std::sin(a * 3)),
            x = cx + std::cos(a) * rr, y = cy + std::sin(a) * rr * .8f;
        slab(k, x, y, z + .05f, z + hh, r * .20f, 0, i & 1 ? k.glassWall() : k.shellM());
        slab(k, x, y, z + hh, z + hh + .06f, r * .23f, 0, i ? k.teamPanel() : k.neon);
        if (!i) g.beam({x, y, z + hh}, {x, y, z + hh + r * .6f}, .035f, k.neonW, .015f);
    }
    greens(k, cx, cy, z + .05f, r * .95f, 0, 8, seed, .62f);
    falls(k, cx + r * .5f, cy - r * .80f, z - r * 1.0f, z, .11f);
}
void celestial(Kit& k, int var) {
    Grid& g = k.g;
    f32 cy = 2.0f, h = 14.0f;
    M sh = k.shellM(), cr = k.crystalM(), gl = k.glassWall();
    slab(k, 0, cy, 0, .28f, 1.92f, 0, sh);
    slab(k, 0, cy, .26f, .38f, 1.94f, 0, k.neon, .08f);
    shaft(k, 0, cy, .28f, .62f, [&](f32 t) { return lerp(1.62f, 1.15f, t); }, 0, 0, sh);
    greens(k, 0, cy, .30f, 1.82f, 0, 10, 9, .8f);
    if (var == 0) {  // 花弁の外殻と三重の輪
        int petals = k.race == 1 ? 7 : (k.race == 3 ? 6 : 5);
        M pm = k.race == 3 ? k.teamPanel() : (k.race == 5 ? k.ridge : sh);
        for (int i = 0; i < petals; i++) {
            f32 a = PI * 1.5f + ((f32)i - (f32)(petals - 1) * .5f) * (TAU / (f32)petals);
            vec3 a0{std::cos(a) * 1.35f, cy + std::sin(a) * 1.25f, .4f},
                a1{std::cos(a) * (k.race == 6 ? 1.35f : 1.0f), cy + std::sin(a) * .95f, h * .42f},
                a2{std::cos(a) * .22f, cy + std::sin(a) * .22f, h * .78f};
            auto bz = [&](f32 t) { return lerp(lerp(a0, a1, t), lerp(a1, a2, t), t); };
            for (int j = 0; j < 18; j++) {
                f32 t0 = (f32)j / 18.f, t1 = (f32)(j + 1) / 18.f;
                g.beam(bz(t0), bz(t1), lerp(.34f, .10f, t0), pm, lerp(.34f, .10f, t1));
                if (j % 3 == 1) {
                    vec3 q = bz(t0);
                    g.ell(q.x, q.y - lerp(.32f, .09f, t0), q.z, .05f, .05f, .10f, k.neon);
                }
            }
        }
        shaft(k, 0, cy, .5f, h * .72f, [&](f32 t) { return lerp(.86f, .52f, t); }, 0, 1.2f, gl);
        shaft(k, 0, cy, h * .72f, h, [&](f32 t) { return lerp(.50f, .04f, t); }, 1.2f, 2.2f, cr);
        for (int i = 0; i < 3; i++) {
            f32 z = h * (.34f + .20f * (f32)i), r = 1.72f - (f32)i * .28f;
            g.torus(0, cy, z, r, .10f, sh);
            g.torus(0, cy, z + .11f, r, .045f, k.neon);
            for (int j = 0; j < 7; j++) {
                f32 a = PI + (f32)j / 6.f * PI;
                g.leaves(std::cos(a) * r, cy + std::sin(a) * r, z + .17f, .14f, .13f, k.green, k.greenB);
            }
        }
    } else if (var == 1) {  // 二重らせんの光塔
        shaft(k, 0, cy, .5f, h * .80f, [&](f32 t) { return lerp(.60f, .40f, t); }, 0, 2.5f, cr);
        int seg = 90;
        for (int s = 0; s < 2; s++)
            for (int j = 0; j < seg; j++) {
                auto at = [&](f32 t) {
                    f32 a = t * TAU * 2.1f + (f32)s * PI, r = lerp(1.42f, .62f, t);
                    return vec3{std::cos(a) * r, cy + std::sin(a) * r, lerp(.5f, h * .86f, t)};
                };
                f32 t0 = (f32)j / (f32)seg, t1 = (f32)(j + 1) / (f32)seg;
                vec3 p = at(t0), q = at(t1);
                g.beam(p, q, lerp(.30f, .15f, t0), s ? k.teamPanel() : sh, lerp(.30f, .15f, t1));
                if (j % 2 == 0) g.box(p.x - .10f, p.y - lerp(.33f, .17f, t0), p.z - .07f, p.x + .10f, p.y, p.z + .07f, gl);
                if (j % 9 == 4) g.leaves(p.x, p.y, p.z + lerp(.32f, .17f, t0), .17f, .14f, k.green, k.greenB);
                if (j % 6 == 0 && s == 0) {
                    vec3 o = at(t0);
                    g.beam({o.x, o.y, o.z}, {-o.x, 2 * cy - o.y, o.z}, .045f, k.metal);
                }
            }
        g.torus(0, cy, h * .86f, .86f, .09f, sh);
        g.torus(0, cy, h * .86f + .10f, .86f, .04f, k.neon);
        g.ell(0, cy, h * .93f, .44f, .44f, .52f, cr);
    } else {  // 光柱に浮かぶ三つの島
        shaft(k, 0, cy, .5f, h * .90f, [&](f32 t) { return lerp(.42f, .16f, t); }, 0, 3.0f, cr);
        for (int i = 0; i < 4; i++) g.torus(0, cy, 1.6f + (f32)i * 1.0f, 1.15f - (f32)i * .14f, .05f, i & 1 ? k.neonW : k.neon);
        island(k, -.42f, cy + .15f, h * .46f, 1.32f, 1);
        island(k, .62f, cy - .1f, h * .67f, 1.05f, 2);
        island(k, -.18f, cy + .1f, h * .88f, .80f, 3);
        for (int i = 0; i < 3; i++) g.beam({(f32)(i - 1) * 1.5f, cy - .6f, .4f}, {(f32)(i - 1) * .5f, cy - .2f, 2.2f}, .12f, sh, .04f);
    }
    topper(k, 0, cy, var == 2 ? h * .98f : h - .1f, .42f, 0);
    g.beam({0, cy, h - .3f}, {0, cy, h + 1.0f}, .05f, k.neonW, .03f);
}

// ================================================================ D 型 (裕福な家)
static void halo(Kit& k, f32 cx, f32 cy, f32 z, f32 r, f32 th) {  // 金と光の輪
    k.g.torus(cx, cy, z, r, th, k.gold);
    k.g.torus(cx, cy, z + th * 1.15f, r, th * .42f, k.neonW);
}
void richSky(Kit& k, int lv) {
    Grid& g = k.g;
    const f32 cy = 2.05f;
    M gl = k.glassWall(), sh = k.shellM();
    if (lv == 9) {  // 金の斜め格子の塔。空中庭園のロビーが 2 つ
        podium(k, 0);
        const f32 zs[4] = {.9f, 4.6f, 8.0f, 11.0f}, rs[4] = {1.50f, 1.30f, 1.06f, .70f};
        for (int i = 0; i < 3; i++) {
            const f32 a = zs[i] + (i ? .55f : 0.f), b = zs[i + 1];
            shaft(k, 0, cy, a, b, [&](f32 t) { return lerp(rs[i], rs[i + 1] + .08f, t); }, 0, 0, gl);
            ribs(k, 0, cy, a, b, rs[i] + .03f, rs[i + 1] + .11f, 0, .80f, 6, .050f, k.gold);
            ribs(k, 0, cy, a, b, rs[i] + .03f, rs[i + 1] + .11f, 0, -.80f, 6, .050f, k.gold);
            if (i < 2) {  // 庭のロビー
                shaft(k, 0, cy, b, b + .55f, [&](f32) { return rs[i + 1] * .72f; }, 0, 0, k.winLit);
                slab(k, 0, cy, b - .06f, b + .08f, rs[i + 1] + .26f, 0, k.white);
                slab(k, 0, cy, b - .02f, b + .03f, rs[i + 1] + .30f, 0, k.gold, .06f);
                greens(k, 0, cy, b + .08f, rs[i + 1] + .24f, 0, 11, i + 3);
                slab(k, 0, cy, b + .50f, b + .62f, rs[i + 1] + .12f, 0, k.white);
            }
        }
        falls(k, .55f, cy - 1.36f, 1.0f, 4.6f, .24f);
        halo(k, 0, cy, 11.1f, .86f, .07f);
        topper(k, 0, cy, 11.05f, 1.05f, 2.3f);
        g.box(-1.0f, .30f, .98f, 1.0f, .36f, 1.10f, k.gold);
    } else if (lv == 10) {  // らせんに重なる丸い庭の宮殿
        podium(k, 1);
        shaft(k, 0, cy, .8f, 12.6f, [&](f32 t) { return lerp(.58f, .34f, t); }, 0, 1.2f, gl);
        ribs(k, 0, cy, .8f, 12.6f, .62f, .38f, 0, 1.2f, 5, .05f, k.gold);
        for (int i = 0; i < 8; i++) {
            const f32 a = (f32)i * 1.05f - PI * .5f, z = 1.75f + (f32)i * 1.32f, r = lerp(1.12f, .70f, (f32)i / 7.f), x = std::cos(a) * .74f, y = cy + std::sin(a) * .56f;
            g.fill({x - r, y - r, z - .42f}, {x + r, y + r, z}, [&](vec3 p) {  // 花の器のような、下がすぼむ床
                const f32 t = (z - p.z) / .42f;
                return std::hypot(p.x - x, p.y - y) < r * (1 - .62f * t * t) ? (int)sh : -1;
            });
            g.torus(x, y, z - .02f, r, .055f, k.gold);
            g.cyl(x, y + .10f, z, z + .50f, r * .52f, k.glass);
            g.cyl(x, y + .10f, z + .48f, z + .58f, r * .66f, k.white);
            for (int j = 0; j < 6; j++) {
                const f32 b = PI + ((f32)j + .5f) / 6.f * PI, q = r * .80f;
                g.leaves(x + std::cos(b) * q, y + std::sin(b) * q, z + .14f, .17f, .16f, k.green, j % 3 == 1 ? k.flower(i & 1) : k.greenB);
            }
            if (i % 3 == 1) falls(k, x + r * .30f, y - r * .92f, z - 1.25f, z - .02f, .18f);
        }
        halo(k, 0, cy, 12.6f, .74f, .07f);
        topper(k, 0, cy, 12.6f, .85f, 1.8f);
    } else if (lv == 11) {  // 真珠の部屋が枝のように付く塔
        slab(k, 0, cy, 0, .36f, 1.88f, 0, sh);
        slab(k, 0, cy, .32f, .42f, 1.92f, 0, k.gold, .10f);
        greens(k, 0, cy, .36f, 1.80f, 0, 12, 21, .9f);
        g.fill({-.34f, .06f, 0}, {.34f, .40f, .70f}, [&](vec3 p) { return sq(p.x / .34f) + sq(p.z / .70f) < 1 ? (int)k.neonW : -1; });
        shaft(k, 0, cy, .36f, 12.4f, [&](f32 t) { return lerp(.66f, .30f, t); }, 0, 2.0f, sh);
        ribs(k, 0, cy, .36f, 12.4f, .70f, .34f, 0, 2.0f, 4, .055f, k.neon);
        for (int i = 0; i < 11; i++) {
            const f32 a = (f32)i * 2.4f + .5f, z = 1.75f + (f32)i * .93f, r = lerp(.62f, .40f, (f32)i / 10.f), d = lerp(1.12f, .72f, (f32)i / 10.f);
            const vec3 c{std::cos(a) * d, cy + std::sin(a) * d * .85f, z};
            g.beam({0, cy, z - .35f}, {c.x, c.y, z - .1f}, .11f, k.gold, .07f);
            g.fill({c.x - r, c.y - r, c.z - r}, {c.x + r, c.y + r, c.z + r}, [&](vec3 p) {
                const vec3 q = p - c;
                if (dot(q, q) > r * r) return -1;
                return std::fabs(q.z) < r * .34f ? (int)gl : (int)(q.z > 0 && std::fabs(std::fmod(std::atan2(q.y, q.x) + TAU, TAU / 6) - TAU / 12) < .07f ? k.gold : sh);
            });
            g.torus(c.x, c.y, c.z + r * .34f, r * .96f, .045f, k.gold);
            if (i % 3 == 0) g.leaves(c.x, c.y - r * .2f, c.z + r * 1.05f, .22f, .16f, k.green, k.flower(i & 1));
        }
        halo(k, 0, cy, 12.2f, 1.02f, .07f);
        halo(k, 0, cy, 12.7f, .70f, .06f);
        topper(k, 0, cy, 12.4f, .9f, 1.5f);
    } else {  // Lv12: 天球の宮殿。大きな水晶の庭を、金の輪が囲む
        M cr = k.crystalM();
        slab(k, 0, cy, 0, .30f, 1.92f, 0, sh);
        slab(k, 0, cy, .27f, .38f, 1.95f, 0, k.gold, .10f);
        greens(k, 0, cy, .30f, 1.82f, 0, 12, 31, .85f);
        for (int i = 0; i < 6; i++) {  // すそから立ち上がる金の柱
            const f32 a = PI * 1.5f + ((f32)i - 2.5f) * TAU / 6;
            vec3 p{std::cos(a) * 1.55f, cy + std::sin(a) * 1.45f, .3f};
            for (int j = 1; j <= 12; j++) {
                const f32 t = (f32)j / 12.f, r = lerp(1.55f, .34f, std::pow(t, .55f));
                const vec3 q{std::cos(a + t * .9f) * r, cy + std::sin(a + t * .9f) * r * .94f, .3f + t * 6.4f};
                g.beam(p, q, lerp(.16f, .08f, t), i & 1 ? k.gold : sh);
                p = q;
            }
        }
        shaft(k, 0, cy, .3f, 6.9f, [&](f32 t) { return lerp(.62f, .36f, t); }, 0, 2.2f, cr);
        const f32 sz = 8.9f, R = 1.72f;  // 水晶の玉と、中の庭
        g.fill({-R, cy - R, sz - R}, {R, cy + R, sz + R}, [&](vec3 p) {
            const f32 d = std::sqrt(sq(p.x) + sq(p.y - cy) + sq(p.z - sz));
            if (d > R) return -1;
            if (p.z < sz - .55f) return (int)(p.z < sz - .72f ? sh : k.white);  // 下の器
            const f32 a = std::atan2(p.y - cy, p.x) * 12 / TAU;
            const bool bar = std::fabs(fract(a) - .5f) > .45f;
            return d > R - .10f && (bar || p.z < sz - .46f) ? (int)(bar ? k.gold : k.white) : -1;
        });
        g.cyl(0, cy, sz - .56f, sz - .44f, R * .92f, k.green);
        g.cyl(0, cy + .2f, sz - .45f, sz + .55f, .42f, gl, .34f);
        g.dome(0, cy + .2f, sz + .52f, .46f, .46f, .50f, k.gold);
        for (int i = 0; i < 7; i++) {
            const f32 a = PI + (f32)i / 6.f * PI;
            g.leaves(std::cos(a) * 1.18f, cy + std::sin(a) * 1.10f, sz - .22f, .26f, i & 1 ? .34f : .22f, k.green, i % 3 == 0 ? k.flower(i & 1) : k.greenB);
        }
        falls(k, 0, cy - 1.50f, sz - 2.9f, sz - .55f, .30f);
        halo(k, 0, cy, sz - .60f, 1.98f, .08f);
        halo(k, 0, cy, sz + 1.10f, 1.66f, .06f);
        halo(k, 0, cy, 4.4f, 1.24f, .07f);
        shaft(k, 0, cy, sz + 1.55f, 13.6f, [&](f32 t) { return lerp(.40f, .05f, t); }, 0, 2.0f, cr);
        topper(k, 0, cy, 13.4f, .42f, 0);
        g.beam({0, cy, 13.4f}, {0, cy, 15.0f}, .05f, k.neonW, .02f);
    }
}

}  // namespace gb::vox
