#include "game/world/world.h"

#include <queue>

namespace gb {
using art::Ground;

u8 World::ZT[256];
void World::initTables() {
    for (int h = 0; h < 256; h++) {
        f32 z = h < 104 ? 1.5f
                        : (h < H_HILL ? 3.f + (f32)(h - 104) / 46.f * 13.f
                                      : (h < H_MOUNT ? 17.f + (f32)(h - H_HILL) / 38.f * 23.f : 41.f + (f32)(h - H_MOUNT) / 67.f * 37.f));
        int step = h < H_MOUNT ? 4 : 3;
        ZT[h] = h < 104 ? 2 : (u8)clamp((int)(z / (f32)step) * step + 1, 2, 80);
    }
}

void World::alloc(int W, int H) {
    static const bool once = (initTables(), true);
    (void)once;
    w = W;
    h = H;
    cw = W / CHUNK;
    ch = H / CHUNK;
    size_t n = (size_t)W * (size_t)H;
    height.assign(n, 40);
    biome.assign(n, 0);
    over.assign(n, 0);
    flags.assign(n, 0);
    fire.assign(n, 0);
    burn.assign(n, 0);
    obj.assign(n, 0);
    occ.assign(n, 0);
    tdirty.assign((size_t)(cw * ch), 3);
    sea = SEA0;
}

Ground World::groundOf(int i) const {
    size_t k = (size_t)i;
    u8 fl = flags[k], hh = height[k];
    if (fl & TF_LAVA) return Ground::Lava;
    if (over[k]) return (Ground)(over[k] - 1);
    if (hh < sea) {
        if (fl & TF_ICE) return Ground::Ice;
        return biome[k] == (u8)Biome::Jungle || biome[k] == (u8)Biome::Blossom || biome[k] == (u8)Biome::Mangrove
                || (hash32((u32)(i / w / 9 * 977 + i % w / 9)) & 7) == 0
            ? Ground::Reef
            : Ground::Seabed;
    }
    Biome b = (Biome)biome[k];
    const BiomeDef& d = biomeDef(b);
    if (hh < 104 && !d.magic && b != Biome::Tundra && b != Biome::Swamp && b != Biome::Mangrove)
        return b == Biome::Blossom || b == Biome::Jungle || b == Biome::Meadow
            ? Ground::WhiteSand
            : (b == Biome::RedDesert ? Ground::RedDesert : (b == Biome::Barren ? Ground::Pebble : Ground::Sand));
    if (hh >= H_PEAK) return b == Biome::Ember ? Ground::Basalt : (b == Biome::Desert || b == Biome::RedDesert ? Ground::Peak : Ground::SnowDrift);
    if (hh >= H_MOUNT)
        return b == Biome::Ember
            ? Ground::Basalt
            : (b == Biome::Crystal ? Ground::Crystal : (b == Biome::Gear ? Ground::Slate : (hh > 208 ? Ground::Peak : Ground::Mountain)));
    if (hh >= H_HILL)
        return hh > 172
            ? (d.magic || b == Biome::Tundra ? d.hill
                                             : (b == Biome::Desert ? Ground::Limestone : (b == Biome::RedDesert ? Ground::Terracotta : Ground::Rock)))
            : d.hill;
    return d.low;
}

f32 World::tempAt(int x, int y) const {
    f32 lat = 1.f - (f32)y / (f32)h;
    int i = clampAt(x, y);
    return sat(climate - .5f + lat * .85f + .07f + (vnoise((f32)x * .011f, (f32)y * .011f, (u32)seed + 5) - .5f) * .22f
        - (f32)tmax(0, height[(size_t)i] - H_HILL) * .0035f);
}

u16 World::randomPlant(int i, Rng& r, bool treeOnly) const {
    const BiomeDef& d = biomeDef(biome[(size_t)i]);
    if (!treeOnly && !d.props.empty() && (d.trees.empty() || r.f() * (d.treeD + d.propD) > d.treeD)) {
        f32 s = 0;
        for (auto& p : d.props) s += p.w;
        s *= r.f();
        for (auto& p : d.props)
            if ((s -= p.w) <= 0) return objProp(p.p);
    }
    if (d.trees.empty()) return 0;
    f32 s = 0;
    for (auto& t : d.trees) s += t.w;
    s *= r.f();
    for (auto& t : d.trees)
        if ((s -= t.w) <= 0) return objTree((int)t.t, (int)r.below(4), 3);
    return 0;
}

// ------------------------------------------------------------ 世界の生成
static f32 maskOf(int t, f32 u, f32 v, u32 s) {  // u,v: -1..1
    f32 r = std::sqrt(u * u + v * v), edge = tmax(std::fabs(u), std::fabs(v));
    f32 rim = smoothstep(1.02f, .80f, edge);  // 端は海へ
    switch (t) {
        case 0: return (1.f - r * 1.15f) * 1.1f * rim - (1 - rim);
        case 1: return -.55f + 2.1f * vnoise(u * 5.5f + 9, v * 5.5f, s) - (1 - rim);
        case 2: {
            f32 a = std::hypot((u + .55f) * 1.5f, v * 1.05f), b = std::hypot((u - .55f) * 1.5f, v * 1.05f);
            return tmax(1 - a * 1.25f, 1 - b * 1.25f) - (1 - rim);
        }
        case 3: return .7f - edge * .3f - (1 - rim) * .8f;
        case 4: return smoothstep(.22f, .62f, r) * 1.3f - .55f - (1 - rim) * .6f;
        case 5: return .9f - std::fabs(r - .62f) * 5.f - (1 - rim);
        case 6:
        case 7:
        case 9:
        case 11: return .5f - (1 - rim) * .9f;
        case 8: return .55f - (1 - rim) * .9f;
        case 10: return (1.f - r * 1.05f) * .9f - (1 - rim);
        case 12: return .25f - std::fabs(gnoise(u * 5.5f, v * 5.5f, s + 3)) * -1.6f - (1 - rim) * .8f - .25f;
        case 13: return .9f - std::fabs(r - .55f) * 2.6f + (r < .30f ? (.30f - r) * -1.5f : 0) - (1 - rim);
        case 14: {
            f32 a = std::hypot(u, v), b = std::hypot(u - .42f, v - .1f);
            return (a < .82f ? .8f : .8f - (a - .82f) * 5) - smoothstep(.66f, .42f, b) * 1.8f - (1 - rim);
        }
        case 15: return (1.f - r * .95f) * .9f - (1 - rim);
        default: return 0;
    }
}

void World::generate(const GenParams& p, JobSystem& js, const std::function<void(f32, const char*)>& prog) {
    alloc(p.size, p.size);
    seed = p.seed;
    const u32 s = (u32)(p.seed ^ (p.seed >> 32));
    climate = p.temp;
    if (p.tmpl == 10) climate = p.temp - .46f;
    if (p.tmpl == 9) climate = p.temp + .30f;
    Rng rng(p.seed);
    if (p.tmpl == 16) {
        js.parallelFor(h, 16, [&](int a, int b, int) {
            for (int y = a; y < b; y++)
                for (int x = 0; x < w; x++) height[(size_t)at(x, y)] = (u8)(52 + 22 * vnoise((f32)x * .03f, (f32)y * .03f, s));
        });
        return;
    }
    const bool flat = p.tmpl == 17;
    prog(.02f, "大地をかたちづくっています");
    size_t N = (size_t)w * (size_t)h;
    std::vector<f32> V(N), M(N);
    const f32 as = (f32)(p.like > 0 ? p.like : w), cont = 3.1f / (f32)w * tmax(1.f, std::pow(as / 512.f, .55f)),
              warpA = 26.f * std::sqrt(as / 384.f) * ((f32)w / as);
    js.parallelFor(h, 8, [&](int a, int b, int) {
        for (int y = a; y < b; y++)
            for (int x = 0; x < w; x++) {
                f32 fx = (f32)x, fy = (f32)y, u = (fx + .5f) / (f32)w * 2 - 1, v = (fy + .5f) / (f32)h * 2 - 1;
                f32 wx = fbm(fx * cont * 1.4f, fy * cont * 1.4f, s + 21, 4) * warpA, wy = fbm(fx * cont * 1.4f, fy * cont * 1.4f, s + 22, 4) * warpA;
                f32 c = fbm((fx + wx) * cont, (fy + wy) * cont, s, 7);
                f32 m = maskOf(p.tmpl, u + wx / (f32)w, v + wy / (f32)h, s);
                f32 k = p.tmpl == 7 ? 1.5f : (p.tmpl == 1 || p.tmpl == 12 ? 1.25f : 1.f);
                size_t i = (size_t)at(x, y);
                V[i] = c * k * .95f + m * .62f;
                f32 rd = ridged((fx + wx * 1.4f) * cont * 1.55f, (fy + wy * 1.4f) * cont * 1.55f, s + 31, 6);
                if (p.tmpl == 8) {
                    f32 band = 1 - std::fabs(std::fmod(u * .7f + v * .7f + wx * .02f + 4.f, .9f) - .45f) / .45f;
                    rd = rd * .6f + band * band * .75f;
                }
                if (p.tmpl == 13) rd = rd * .4f + (1 - sat(std::fabs(std::sqrt(u * u + v * v) - .62f) * 7.f));
                M[i] = rd * .82f + tmax(0.f, c) * .35f + fbm(fx * .05f, fy * .05f, s + 33, 3) * .10f;
            }
    });
    // 海と山の割合は分布から決める
    auto quant = [&](const std::vector<f32>& d, f32 q, const std::vector<f32>* cond, f32 thr) {
        std::vector<f32> t;
        t.reserve(20000);
        for (size_t i = 7; i < N; i += tmax<size_t>(1, N / 20000))
            if (!cond || (*cond)[i] > thr) t.push_back(d[i]);
        if (t.empty()) return 0.f;
        size_t k = (size_t)(sat(q) * (f32)(t.size() - 1));
        std::nth_element(t.begin(), t.begin() + (long)k, t.end());
        return t[k];
    };
    f32 seaF = flat ? 0.f : clamp(TEMPLATES[p.tmpl].sea + (p.sea - .5f) * .7f, .02f, .94f);
    f32 T = quant(V, seaF, nullptr, 0), Vmin = quant(V, .002f, nullptr, 0), Vmax = quant(V, .998f, nullptr, 0);
    f32 hillF = flat ? 0.f : clamp((p.tmpl == 8 ? .46f : (p.tmpl == 11 ? .06f : .26f)) * (p.mountain * 2.f), 0.f, .75f);
    f32 Th = quant(M, 1 - hillF, &V, T), Tm = quant(M, .9995f, &V, T);
    std::vector<f32> H(N);
    js.parallelFor(h, 16, [&](int a, int b, int) {
        for (int y = a; y < b; y++)
            for (int x = 0; x < w; x++) {
                size_t i = (size_t)at(x, y);
                f32 v = V[i], o;
                if (flat)
                    o = 118 + 6 * vnoise((f32)x * .02f, (f32)y * .02f, s);
                else if (v <= T) {
                    f32 d = (T - v) / tmax(.05f, T - Vmin);
                    o = 99.f - std::pow(sat(d * 1.35f), .62f) * 72.f;
                } else {
                    f32 e = sat((v - T) / tmax(.05f, Vmax - T));
                    o = 101.5f + std::pow(e, .62f) * 40.f + fbm((f32)x * .035f, (f32)y * .035f, s + 41, 3) * 7.f;
                    f32 mm = (M[i] - Th) / tmax(.02f, Tm - Th);
                    if (hillF > 0 && mm > -.25f) {
                        f32 k = smoothstep(-.25f, .0f, mm), up = H_HILL + std::pow(sat(mm), 1.05f) * 98.f;
                        f32 inl = smoothstep(.0f, .10f, e);
                        o = lerp(o, tmax(o, up), k * inl);
                    }
                    o = tmax(o, 100.6f);
                }
                H[i] = o;
            }
    });
    // 川: 海から逆向きに広げた「最も低い出口への道」をたどる
    prog(.30f, "川を流しています");
    if (!flat && p.river > .01f) {
        const int S = 2, hw = w / S, hh = h / S;
        std::vector<f32> E((size_t)hw * (size_t)hh);
        std::vector<i32> dn(E.size(), -1);
        std::vector<u8> vis(E.size(), 0);
        for (int y = 0; y < hh; y++)
            for (int x = 0; x < hw; x++)
                E[(size_t)(y * hw + x)] = H[(size_t)at(x * S, y * S)] + fbm((f32)x * .045f, (f32)y * .045f, s + 51, 3) * 16.f;
        using Q = std::pair<f32, i32>;
        std::priority_queue<Q, std::vector<Q>, std::greater<>> q;
        std::vector<i32> dist(E.size(), 0);
        for (int y = 0; y < hh; y++)
            for (int x = 0; x < hw; x++) {
                int i = y * hw + x;
                bool sea0 = H[(size_t)at(x * S, y * S)] < 100;
                if (sea0) {
                    vis[(size_t)i] = 1;
                    bool rim = false;
                    for (int k = 0; k < 4; k++) {
                        int X = x + (k == 0) - (k == 1), Y = y + (k == 2) - (k == 3);
                        if (X >= 0 && Y >= 0 && X < hw && Y < hh && H[(size_t)at(X * S, Y * S)] >= 100) rim = true;
                    }
                    if (rim) q.push({E[(size_t)i], i});
                } else if (x == 0 || y == 0 || x == hw - 1 || y == hh - 1) {
                    vis[(size_t)i] = 1;
                    q.push({E[(size_t)i], i});
                }
            }
        while (!q.empty()) {
            auto [e, i] = q.top();
            q.pop();
            int x = i % hw, y = i / hw;
            for (int j = -1; j <= 1; j++)
                for (int k = -1; k <= 1; k++) {
                    int X = x + k, Y = y + j;
                    if (X < 0 || Y < 0 || X >= hw || Y >= hh) continue;
                    size_t n = (size_t)(Y * hw + X);
                    if (vis[n]) continue;
                    vis[n] = 1;
                    dn[n] = i;
                    dist[n] = dist[(size_t)i] + 1;
                    q.push({tmax(E[n], e + .02f), (i32)n});
                }
        }
        int want = (int)((f32)N / 26000.f * p.river * 2.f * (p.tmpl == 6 ? 2.4f : 1.f)), tries = want * 40;
        std::vector<ivec2> src;
        std::vector<u8> riv(E.size(), 0);
        std::vector<std::vector<i32>> paths;
        while (want > 0 && tries-- > 0) {
            int x = rng.irange(2, hw - 3), y = rng.irange(2, hh - 3), i = y * hw + x;
            f32 e = H[(size_t)at(x * S, y * S)];
            if (e < 118 || dist[(size_t)i] < 26) continue;
            bool near = false;
            for (auto& c : src)
                if (sq(c.x - x) + sq(c.y - y) < 32 * 32) {
                    near = true;
                    break;
                }
            if (near) continue;
            src.push_back({x, y});
            want--;
            std::vector<i32> pt;
            for (int k = i, g = 0; k >= 0 && g < 6000; k = dn[(size_t)k], g++) {
                pt.push_back(k);
                if (riv[(size_t)k] < 250) riv[(size_t)k] = (u8)tmin(250, riv[(size_t)k] + 1 + g / 90);
            }
            paths.push_back(std::move(pt));
        }
        for (auto& pt : paths) {  // 格子状の道筋をならして蛇行させ、谷をなだらかに削ってから川床を掘る
            int n = (int)pt.size();
            std::vector<vec2> q((size_t)n);
            for (int i = 0; i < n; i++) {
                vec2 c{};
                f32 ws = 0;
                for (int k = -8; k <= 8; k++) {
                    int j = clamp(i + k, 0, n - 1);
                    f32 wt = 9.f - (f32)std::abs(k);
                    c += vec2{(f32)(pt[(size_t)j] % hw * S), (f32)(pt[(size_t)j] / hw * S)} * wt;
                    ws += wt;
                }
                c = c / ws;
                f32 am = 10.f * smoothstep(0, 14, (f32)tmin(i, n - 1 - i));
                q[(size_t)i] = c + vec2{gnoise(c.x * .06f, c.y * .06f, s + 55), gnoise(c.x * .06f, c.y * .06f, s + 56)} * am;
            }
            for (int i = 0; i < n; i++)
                for (int hf = 0; hf < (i + 1 < n ? 3 : 1); hf++) {
                    vec2 c = hf ? lerp(q[(size_t)i], q[(size_t)i + 1], (f32)hf / 3.f) : q[(size_t)i];
                    f32 r =
                        clamp(.95f + std::sqrt((f32)riv[(size_t)pt[(size_t)i]]) * .46f + gnoise(c.x * .11f, c.y * .11f, s + 57) * .5f, 1.0f, 4.2f);
                    int R = (int)r + 8;
                    for (int y = tmax(0, (int)c.y - R); y <= tmin(h - 1, (int)c.y + R); y++)
                        for (int x = tmax(0, (int)c.x - R); x <= tmin(w - 1, (int)c.x + R); x++) {
                            f32 d = std::hypot((f32)x - c.x, (f32)y - c.y);
                            f32& o = H[(size_t)at(x, y)];
                            if (o < 99.5f && d > r * .5f) continue;
                            if (d <= r)
                                o = tmin(o, d < r * .45f && r > 2.2f ? 90.f : 96.f);
                            else
                                o = tmin(o, 101.5f + (d - r) * (d - r) * .9f + (d - r) * 2.2f);
                        }
                }
        }
    }
    js.parallelFor(h, 32, [&](int a, int b, int) {
        for (int y = a; y < b; y++)
            for (int x = 0; x < w; x++) {
                size_t i = (size_t)at(x, y);
                height[i] = (u8)clamp((int)(H[i] + .5f), 4, 255);
            }
    });
    // 気候とバイオーム
    prog(.55f, "気候と土地を決めています");
    const int DS = 8, dw = w / DS, dh = h / DS;
    std::vector<f32> wd((size_t)dw * (size_t)dh, 99.f);  // 水までの距離 (粗い)
    for (int y = 0; y < dh; y++)
        for (int x = 0; x < dw; x++) {
            bool wt = false;
            for (int j = 0; j < DS && !wt; j += 2)
                for (int i = 0; i < DS; i += 2)
                    if (height[(size_t)at(x * DS + i, y * DS + j)] < SEA0) {
                        wt = true;
                        break;
                    }
            if (wt) wd[(size_t)(y * dw + x)] = 0;
        }
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < dw * dh; k++) {
            int i = pass ? dw * dh - 1 - k : k, x = i % dw, y = i / dw, sg = pass ? 1 : -1;
            f32& d = wd[(size_t)i];
            auto t = [&](int X, int Y, f32 c) {
                if (X >= 0 && Y >= 0 && X < dw && Y < dh) d = tmin(d, wd[(size_t)(Y * dw + X)] + c);
            };
            t(x + sg, y, 1);
            t(x, y + sg, 1);
            t(x + sg, y + sg, 1.41f);
            t(x - sg, y + sg, 1.41f);
        }
    const f32 magicP = p.tmpl == 15 ? .85f : p.magic * .42f, dry = p.tmpl == 9 ? -.40f : (p.tmpl == 7 || p.tmpl == 6 ? .14f : 0.f),
              cell = 1.f / (92.f * std::pow((f32)w / 512.f, .25f));
    js.parallelFor(h, 8, [&](int a, int b, int) {
        for (int y = a; y < b; y++)
            for (int x = 0; x < w; x++) {
                size_t i = (size_t)at(x, y);
                f32 fx = (f32)x, fy = (f32)y;
                f32 jx = fbm(fx * .04f, fy * .04f, s + 61, 3) * 9.f, jy = fbm(fx * .04f, fy * .04f, s + 62, 3) * 9.f;
                f32 t = tempAt(x, y) + fbm(fx * .02f, fy * .02f, s + 63, 3) * .10f;
                f32 dw2 = wd[(size_t)(tmin(y / DS, dh - 1) * dw + tmin(x / DS, dw - 1))];
                f32 m = sat(
                    .5f + fbm((fx + jx) * .009f, (fy + jy) * .009f, s + 64, 4) * 1.05f + (p.moist - .5f) * .8f + dry + .20f - tmin(dw2, 9.f) * .038f);
                Worley c = worley((fx + jx * 1.5f) * cell, (fy + jy * 1.5f) * cell, s + 65);
                f32 r1 = h01(hash32(c.id ^ 0x51u)), r2 = h01(hash32(c.id ^ 0x92u));
                Biome bi;
                if (t < .17f)
                    bi = Biome::Tundra;
                else if (t < .36f)
                    bi = m > .66f ? Biome::Redwood
                                  : (m > .46f ? (r1 < .5f ? Biome::Forest : Biome::Autumn) : (m > .28f ? Biome::Birch : Biome::Plain));
                else if (t < .66f)
                    bi = m > .82f
                        ? (r1 < .55f ? Biome::Swamp : Biome::Bamboo)
                        : (m > .62f
                                  ? (r1 < .34f ? Biome::Forest : (r1 < .56f ? Biome::Wisteria : (r1 < .80f ? Biome::Blossom : Biome::Bamboo)))
                                  : (m > .40f ? (r1 < .50f ? Biome::Plain : (r1 < .72f ? Biome::Meadow : (r1 < .88f ? Biome::Forest : Biome::Autumn)))
                                              : (m > .22f ? Biome::Plain : Biome::Savanna)));
                else
                    bi = m > .70f
                        ? (height[i] < 108 && dw2 < 2 ? Biome::Mangrove : Biome::Jungle)
                        : (m > .42f ? Biome::Savanna
                                    : (m > .30f && t < .8f ? Biome::Plain
                                                           : (m < .10f && r1 < .4f ? Biome::Salt : (r1 < .62f ? Biome::Desert : Biome::RedDesert))));
                if (r2 < magicP && c.d1 < .52f) {
                    constexpr Biome MG[8] = {
                        Biome::Shroom, Biome::Crystal, Biome::Candy, Biome::Ember, Biome::Blight, Biome::Star, Biome::Gear, Biome::Clover};
                    bi = MG[hash32(c.id ^ 0x33u) & 7];
                    if (bi == Biome::Blight && p.tmpl != 15 && r1 > .5f) bi = Biome::Clover;
                }
                if (flat) bi = Biome::Barren;
                biome[i] = (u8)bi;
            }
    });
    if (flat) {
        std::fill(biome.begin(), biome.end(), (u8)Biome::Plain);
    }
    // 植物・岩・鉱石
    prog(.78f, "植物と鉱脈を育てています");
    js.parallelFor(ch, 1, [&](int a, int b, int) {
        for (int cy = a; cy < b; cy++)
            for (int cx = 0; cx < cw; cx++) {
                Rng r(p.seed * 31 + (u64)(cy * 4096 + cx) * 7919);
                for (int y = cy * CHUNK; y < (cy + 1) * CHUNK; y++)
                    for (int x = cx * CHUNK; x < (cx + 1) * CHUNK; x++) {
                        int i = at(x, y);
                        u8 hh = height[(size_t)i];
                        const BiomeDef& d = biomeDef(biome[(size_t)i]);
                        if (hh < SEA0) {
                            f32 q = r.f();
                            if (hh > 92 && q < .012f)
                                obj[(size_t)i] = objProp(biome[(size_t)i] == (u8)Biome::Tundra
                                        ? art::Prop::SeaRock
                                        : (q < .003f ? art::Prop::SeaRock
                                                     : (d.temp > .6f
                                                               ? (q < .006f ? art::Prop::Coral0 : (q < .009f ? art::Prop::Coral1 : art::Prop::Coral2))
                                                               : art::Prop::Kelp)));
                            else if (hh > 95 && q > .994f && (d.moist > .6f))
                                obj[(size_t)i] = objProp(art::Prop::LilyPad);
                            continue;
                        }
                        if (hh >= H_MOUNT) continue;
                        f32 cl = smoothstep(.34f, .66f,
                                vnoise((f32)x * .085f, (f32)y * .085f, s + 71) * .62f + vnoise((f32)x * .31f, (f32)y * .31f, s + 72) * .38f),
                            q = r.f();
                        if (hh < 104) {
                            if (q < .006f)
                                obj[(size_t)i] = objProp(q < .002f ? art::Prop::Shell : (q < .004f ? art::Prop::Driftwood : art::Prop::Boulder1));
                            else if (d.temp > .55f && q > .985f)
                                obj[(size_t)i] = objTree((int)art::Tree::Palm, (int)r.below(4), 3);
                            continue;
                        }
                        f32 hillK = hh >= H_HILL ? .35f : 1.f, td = d.treeD * (.15f + 1.75f * cl) * hillK,
                            pd = d.propD * (1.25f - cl * .6f) * (hh >= H_HILL ? .5f : 1.f);
                        if (q < td) {
                            obj[(size_t)i] = randomPlant(i, r, true);
                            if (isTree(obj[(size_t)i]) && r.chance(.12f)) obj[(size_t)i] = (u16)(obj[(size_t)i] - r.irange(1, 2));
                        } else if (q < td + pd && !d.props.empty()) {
                            f32 sm = 0;
                            for (auto& e : d.props) sm += e.w;
                            sm *= r.f();
                            for (auto& e : d.props)
                                if ((sm -= e.w) <= 0) {
                                    obj[(size_t)i] = objProp(e.p);
                                    break;
                                }
                        }
                        // 鉱脈: 丘と岩場に塊で出る
                        f32 ore = vnoise((f32)x * .16f, (f32)y * .16f, s + 81);
                        f32 lim = hh >= H_HILL ? .70f : .865f;
                        if (ore > lim && r.chance(hh >= H_HILL ? .22f : .16f)) {
                            f32 k = vnoise((f32)x * .033f, (f32)y * .033f, s + 82), z = r.f();
                            art::Prop o = art::Prop::OreStone;
                            if (k < .30f)
                                o = z < .5f ? art::Prop::OreCoal : (z < .8f ? art::Prop::OreStone : art::Prop::OreIron);
                            else if (k < .5f)
                                o = z < .45f ? art::Prop::OreIron : (z < .75f ? art::Prop::OreCopper : art::Prop::OreStone);
                            else if (k < .68f)
                                o = z < .5f ? art::Prop::OreCopper : (z < .8f ? art::Prop::OreStone : art::Prop::OreGold);
                            else if (k < .82f)
                                o = z < .4f ? art::Prop::OreGold : (z < .7f ? art::Prop::OreStone : art::Prop::OreGem);
                            else
                                o = z < .35f ? art::Prop::OreMythril : (z < .55f ? art::Prop::OreUranium : art::Prop::OreGem);
                            obj[(size_t)i] = objProp(o);
                        } else if (hh >= 140 && q > .985f)
                            obj[(size_t)i] = objProp(r.chance(.5f) ? art::Prop::Boulder0 : art::Prop::Boulder2);
                    }
            }
    });
    prog(1.f, "生き物を招いています");
}

}  // namespace gb
