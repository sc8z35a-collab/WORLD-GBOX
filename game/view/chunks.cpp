#include "game/view/chunks.h"

#include "game/art/avg_colors.h"

namespace gb::view {
using namespace render;
using art::Ground;

u32 (*tileTint)(const World&, int) = nullptr;

int coldAt(const World& w, int x, int y) { return clamp((int)((1.f - w.tempAt(x, y)) * 255.f), 0, 254); }

int hideAt(const World& w, f32 x, f32 y, int z16) {
    int tx = (int)x, ty = (int)y;
    if (!w.in(tx, ty)) return 0;
    f32 me = y * 16.f + (f32)z16;
    int best = 0;
    for (int r = tmax(0, ty - 5); r < ty; r++) {
        int z = w.z16(w.at(tx, r));
        if (z > z16) best = tmax(best, (int)((f32)((r + 1) * 16 + z) - me));
    }
    return best;
}

static vec3 lin(u32 hex) { return toLin(Color(hex)); }

void buildTiles(const World& w, int cx, int cy, ChunkTiles& o) {
    o.cx = cx;
    o.cy = cy;
    constexpr int M = 9, N = CHUNK + M * 2;
    // 岸からの距離: 周囲 9 タイルまでを 2 回なめる
    i16 dl[N * N], dw[N * N];  // 陸まで / 水まで (1/8 タイル)
    const int X0 = cx * CHUNK - M, Y0 = cy * CHUNK - M;
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            int X = X0 + x, Y = Y0 + y;
            bool wt = w.in(X, Y) ? w.water(w.at(X, Y)) : true;
            dl[y * N + x] = wt ? 200 : 0;
            dw[y * N + x] = wt ? 0 : 200;
        }
    auto pass = [](i16* d) {
        for (int y = 0; y < N; y++)
            for (int x = 0; x < N; x++) {
                i16 v = d[y * N + x];
                if (x) v = tmin<i16>(v, (i16)(d[y * N + x - 1] + 8));
                if (y) {
                    v = tmin<i16>(v, (i16)(d[(y - 1) * N + x] + 8));
                    if (x) v = tmin<i16>(v, (i16)(d[(y - 1) * N + x - 1] + 11));
                    if (x + 1 < N) v = tmin<i16>(v, (i16)(d[(y - 1) * N + x + 1] + 11));
                }
                d[y * N + x] = v;
            }
        for (int y = N - 1; y >= 0; y--)
            for (int x = N - 1; x >= 0; x--) {
                i16 v = d[y * N + x];
                if (x + 1 < N) v = tmin<i16>(v, (i16)(d[y * N + x + 1] + 8));
                if (y + 1 < N) {
                    v = tmin<i16>(v, (i16)(d[(y + 1) * N + x] + 8));
                    if (x) v = tmin<i16>(v, (i16)(d[(y + 1) * N + x - 1] + 11));
                    if (x + 1 < N) v = tmin<i16>(v, (i16)(d[(y + 1) * N + x + 1] + 11));
                }
                d[y * N + x] = v;
            }
    };
    pass(dl);
    pass(dw);
    for (int y = 0; y < CHUNK; y++)
        for (int x = 0; x < CHUNK; x++) {
            int X = cx * CHUNK + x, Y = cy * CHUNK + y, i = w.at(X, Y), k = y * CHUNK + x;
            size_t t = (size_t)i;
            bool wt = w.water(i);
            Ground g = w.groundOf(i);
            int z = w.z16(i);
            o.tile[k] = (u16)((u32)g | (wt && !(w.flags[t] & TF_ICE) ? 64u : 0u) | (u32)z << 8);
            int sd = wt ? tmin<int>(dl[(y + M) * N + x + M] - 4, 120) : -tmin<int>(dw[(y + M) * N + x + M] - 4, 120);
            int dep = wt ? clamp((w.sea - w.height[t]) * 255 / 62, 0, 255) : 0, cold = coldAt(w, X, Y),
                burn = w.flags[t] & TF_LAVA ? 0 : w.burn[t];  // 溶岩の burn は焦げではなく熱さ
            o.aux[k] = (u32)dep | (u32)(128 + sd) << 8 | (u32)cold << 16 | (u32)burn << 24;
            // 遠景の色
            vec3 c;
            f32 glow = 0;
            if (wt && !(w.flags[t] & TF_ICE)) {
                f32 d = (f32)dep / 255.f;
                vec3 deep{.012f, .050f, .135f}, mid{.020f, .165f, .285f}, shal{.110f, .430f, .440f};
                c = d < .30f ? lerp(shal, mid, smoothstep(0, .30f, d)) : lerp(mid, deep, smoothstep(.30f, .95f, d));
                if (sd < 9 && dep < 26) c = lerp(c, vec3{.40f, .66f, .68f}, .22f);
            } else {
                c = lin(art::AVG_GROUND[(int)g]);
                int hr = w.in(X + 1, Y + 1) ? w.height[(size_t)w.at(X + 1, Y + 1)] : w.height[t],
                    hl = w.in(X - 1, Y - 1) ? w.height[(size_t)w.at(X - 1, Y - 1)] : w.height[t];
                f32 sh = clamp(1.f + (f32)(hr - hl) * .035f, .55f, 1.5f), n = .90f + .20f * vnoise((f32)X * .21f, (f32)Y * .21f, 7);
                c *= sh * n;
                u16 ob = w.obj[t];
                if (isTree(ob))
                    c = lerp(c, lin(art::AVG_TREE[treeType(ob)]) * sh, .72f);
                else if (isProp(ob))
                    c = lerp(c, lin(art::AVG_PROP[(int)propOf(ob)]), .42f);
                else if (isCrop(ob))
                    c = lerp(c, vec3{.42f, .40f, .10f}, .15f + .2f * (f32)((ob - 1024) & 3));
                if (cold > 217) c = lerp(c, vec3{.80f, .86f, .93f}, sat((f32)(cold - 217) / 38.f));
                if (g == Ground::Lava)
                    glow = 1;
                else if (g == Ground::Ember)
                    glow = .12f;
                c = lerp(c, vec3{.02f, .02f, .02f}, (f32)burn / 255.f * .8f);
            }
            if (w.fire[t]) {
                c = lerp(c, vec3{1.f, .35f, .05f}, .7f);
                glow = .9f;
            }
            if (tileTint)
                if (u32 q = tileTint(w, i)) {
                    f32 a = (f32)(q >> 24) / 255.f;
                    c = lerp(c, lin(q & 0xffffff), tmin(1.f, a * 2));
                    if (a > .5f) glow = tmax(glow, a - .5f);
                }
            auto q8 = [](f32 v) { return (u32)(linToSrgb(sat(v)) * 255.f + .5f); };
            o.color[k] = q8(c.x) | q8(c.y) << 8 | q8(c.z) << 16 | (u32)(sat(glow) * 255.f) << 24;
        }
}

void buildNature(const World& w, int cx, int cy, std::vector<Inst>& out) {
    using P = art::Prop;
    for (int y = CHUNK - 1; y >= 0; y--)
        for (int x = 0; x < CHUNK; x++) {
            int X = cx * CHUNK + x, Y = cy * CHUNK + y, i = w.at(X, Y);
            u16 ob = w.obj[(size_t)i];
            if (!ob) continue;
            u32 h = hash2(X, Y, 911);
            Inst I;
            int cold = cold15(coldAt(w, X, Y)), burn = w.flags[(size_t)i] & TF_LAVA ? 0 : w.burn[(size_t)i] >> 4, z16 = w.z16(i);
            f32 jx = (h01(h) - .5f) * .5f, jy = (h01(hash32(h + 1)) - .5f) * .44f, sc = .90f + h01(hash32(h + 2)) * .24f;
            bool flip = h & 1;
            if (isTree(ob)) {
                constexpr f32 G[4] = {.34f, .56f, .78f, 1.f};
                int g = treeGrow(ob);
                I.spr = (u32)art::sprTree(treeType(ob), treeVar(ob)) | IF_SWAY;
                sc *= G[g];
            } else if (isProp(ob)) {
                P p = propOf(ob);
                I.spr = (u32)art::sprProp(p);
                bool grassy = p <= P::GlowPlant && p != P::LilyPad;
                if (grassy) I.spr |= IF_SWAY;
                if (p >= P::OreStone && p <= P::OreUranium) {
                    jx *= .4f;
                    jy *= .4f;
                }
                if (p == P::Geyser || p == P::HotSpring || p == P::Volcano || p == P::RockArch) {
                    jx = jy = 0;
                    sc = 1;
                }
            } else if (isCrop(ob)) {
                int c = (ob - 1024) >> 2;
                I.spr = (u32)art::sprCrop(c, (ob - 1024) & 3) | IF_SWAY;
                jx = 0;
                jy = .0f;
                sc = 1;
                flip = false;
            } else
                continue;
            if (flip) I.spr |= IF_FLIP;
            I.pos = {(f32)X + .5f + jx, (f32)Y + .5f + jy};
            I.z = (f32)z16 / 16.f;
            I.team = packTeam(0, hideAt(w, I.pos.x, I.pos.y, z16));
            I.fx = packFx(cold, burn, 0, sc, h >> 7);
            out.push_back(I);
            if ((int)out.size() >= STATIC_CAP) return;
        }
}

}  // namespace gb::view
