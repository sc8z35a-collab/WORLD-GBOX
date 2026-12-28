// 素材エンジン: 模様 62 種 + 経年変化の層。すべて数式だけで作る
#include "tools/artgen/vox.h"

namespace gb::vox {

static f32 linePat(f32 v, f32 w) {  // v の小数部が端から w 以内なら 1
    f32 f = fract(v);
    return f < w || f > 1 - w ? 1.f : 0.f;
}
static f32 lum(vec3 c) { return c.x * .30f + c.y * .59f + c.z * .11f; }

Shade evalMat(const Mat& m, vec3 p, vec3 n, const MatCtx& cx) {
    const f32 R = cx.R;
    const bool hd = cx.hd;
    const u32 seed = cx.seed;
    vec3 c = m.col;
    f32 h = 0, sp = m.gloss;
    f32 s = m.scale;
    bool top = n.z > .55f;
    f32 u = p.x, w = top ? p.y : p.z;  // 面内座標
    f32 slope = p.z + p.y;             // 屋根の流れ方向
    f32 px = 1.f / R;                  // 1 画素の大きさ
    auto H = [&](f32 a, f32 b, f32 f, u32 k) { return vnoise(a * f, b * f, seed + k); };
    auto gap = [&](f32 amt) { c = lerp(c, m.col2, amt); };
    auto thin = [&](f32 size, f32 hdw) { return hd ? hdw : px / size * .5f; };  // 通常画質では 1 画素の線にする
    switch (m.pat) {
        case Pat::Plain: break;
        case Pat::Noise: {
            f32 t = H(u, w, 7 / s, 1) * .6f + H(u, w, 19 / s, 2) * .4f;
            c = c * lerp(.92f, 1.07f, t);
            h = t * .3f;
        } break;
        case Pat::PlankH:
        case Pat::PlankV: {
            f32 a = m.pat == Pat::PlankH ? w : u, b = m.pat == Pat::PlankH ? u : w;
            f32 pw = tmax(.16f * s, px * 3);
            f32 row = std::floor(a / pw);
            f32 t = h01(hash2((int)row, 3, seed));
            c = c * lerp(.86f, 1.10f, t);
            c = lerp(c, vec3{c.x * 1.04f, c.y * .97f, c.z * .90f}, h01(hash2((int)row, 4, seed)));
            f32 g = linePat(a / pw, thin(pw, .055f));
            gap(g * (hd ? .8f : .42f));
            h = 1 - g;
            f32 grain = vnoise(a * 46, b * 3.5f + t * 50, seed + 5);
            c = c * lerp(.92f, 1.06f, grain);
            h += grain * .15f;
            if (hd) {
                f32 cut = linePat((b + t * 1.7f) / (.9f * s), .018f);
                gap(cut * .6f);
                h -= cut * .5f;
                // 節と釘
                f32 bb = (b + t * 3.1f) / (.62f * s), kn = h01(hash2((int)std::floor(bb), (int)row, seed + 7));
                f32 dx = (fract(bb) - .5f) * .62f * s, dy = (fract(a / pw) - .5f) * pw, d = std::sqrt(dx * dx * .4f + dy * dy);
                if (kn > .62f && d < .030f) {
                    c = c * lerp(.55f, .9f, d / .030f);
                    h -= .25f;
                }
                f32 nb = fract((b + t * 1.7f) / (.9f * s)), ndx = tmin(nb, 1 - nb) * .9f * s - .035f,
                    ndy = (std::fabs(fract(a / pw) - .5f) - .24f) * pw;
                if (std::fabs(ndx) < .010f && std::fabs(ndy) < .010f) {
                    c = c * .55f;
                    h += .4f;
                    sp += .3f;
                }
            }
        } break;
        case Pat::Brick: {
            f32 bh = tmax(.105f * s, px * 2), bw = bh * 2.4f;
            f32 row = std::floor(w / bh);
            f32 uu = u / bw + (std::fmod(row, 2.f) != 0 ? .5f : 0.f);
            u32 id = hash2((int)std::floor(uu), (int)row, seed);
            f32 t = h01(id), t2 = h01(hash32(id));
            c = c * lerp(.78f, 1.14f, t);
            c = lerp(c, vec3{c.x * 1.10f, c.y * .92f, c.z * .84f}, t2 * .6f);
            if (t > .93f) c = lerp(c, m.col2, .35f);
            if (t2 > .94f) c = c * .72f;  // 焼き過ぎの黒いれんが
            f32 g = tmax(linePat(w / bh, thin(bh, .09f) * .9f), linePat(uu, thin(bw, .045f) * .9f));
            gap(g * (hd ? .88f : .34f));
            h = 1 - g;
            h += t * .12f;
            c = c * lerp(.94f, 1.05f, H(u, w, 40, 4));
            if (hd && g == 0) {
                f32 pit = H(u, w, 90, 6);
                if (pit > .86f) {
                    c = c * .82f;
                    h -= .25f;
                }
            }
        } break;
        case Pat::Block: {
            f32 bh = tmax(.24f * s, px * 3), bw = bh * 1.75f;
            f32 row = std::floor(w / bh);
            f32 uu = u / bw + h01(hash2((int)row, 11, seed));
            u32 id = hash2((int)std::floor(uu), (int)row, seed + 1);
            f32 t = h01(id);
            c = c * lerp(.82f, 1.12f, t);
            c = lerp(c, vec3{c.x * 1.05f, c.y, c.z * .90f}, h01(hash32(id)));
            f32 g = tmax(linePat(w / bh, thin(bh, .05f)), linePat(uu, thin(bw, .028f)));
            gap(g * (hd ? .78f : .40f));
            h = 1 - g;
            f32 k = fbm(u * 9, w * 9, seed + 6, 3);
            c = c * (1 + k * .11f);
            h += k * .25f;
            if (hd) {
                f32 e = tmin(tmin(fract(w / bh), 1 - fract(w / bh)) * bh, tmin(fract(uu), 1 - fract(uu)) * bw);
                c = c * lerp(1.07f, 1.f, sat(e * 28));
            }
        } break;
        case Pat::Cobble: {
            Worley q = worley(u * 5.2f / s, w * 5.2f / s, seed);
            f32 e = sat((q.d2 - q.d1) * (hd ? 5.f : 3.f));
            f32 t = h01(q.id);
            c = c * lerp(.80f, 1.14f, t);
            c = lerp(c, vec3{c.x * 1.06f, c.y * .98f, c.z * .88f}, h01(hash32(q.id)));
            gap((1 - e) * .75f);
            h = std::sqrt(e);
            c = c * lerp(1.08f, .96f, q.d1);
        } break;
        case Pat::Shingle: {
            f32 rh = tmax(.15f * s, px * 2.5f), rw = tmax(.13f * s, px * 3);
            f32 row = std::floor(slope / rh), f = fract(slope / rh);
            f32 uu = u / rw + (std::fmod(row, 2.f) != 0 ? .5f : 0.f);
            u32 id = hash2((int)std::floor(uu), (int)row, seed);
            f32 t = h01(id);
            c = c * lerp(.80f, 1.14f, t);
            if (h01(hash32(id)) > .95f) c = c * .74f;  // 割れて差し替えた板
            c = c * lerp(.78f, 1.12f, 1 - f);          // 各段の下端が暗い
            f32 g = linePat(uu, hd ? .05f : px / rw * .3f);
            gap(g * (hd ? .55f : .22f));
            h = (1 - f) * .9f * (1 - g);
            if (hd) c = c * lerp(.92f, 1.06f, vnoise(u * 70, slope * 9, seed + 8));
        } break;
        case Pat::Tile: {  // 丸瓦の列
            f32 rw = tmax(.18f * s, px * 3), rh = tmax(.20f * s, px * 3);
            f32 f = fract(u / rw), row = std::floor(slope / rh), fr = fract(slope / rh);
            f32 round = std::sin(f * PI);
            f32 t = h01(hash2((int)std::floor(u / rw), (int)row, seed));
            c = c * lerp(.68f, 1.16f, round) * lerp(.88f, 1.08f, t) * lerp(.84f, 1.06f, 1 - fr);
            h = round * .9f + (1 - fr) * .2f;
            sp += .14f;
        } break;
        case Pat::Slate: {  // 薄い石板の屋根
            f32 rh = tmax(.12f * s, px * 2.5f), rw = tmax(.20f * s, px * 3);
            f32 row = std::floor(slope / rh), f = fract(slope / rh), uu = u / rw + h01(hash2((int)row, 2, seed));
            f32 t = h01(hash2((int)std::floor(uu), (int)row, seed));
            c = c * lerp(.80f, 1.16f, t) * lerp(.84f, 1.08f, 1 - f);
            c = lerp(c, vec3{c.x * .92f, c.y, c.z * 1.10f}, t);
            f32 g = linePat(uu, hd ? .025f : px / rw * .3f);
            gap(g * .5f);
            h = (1 - f) * .7f;
            sp += .18f;
        } break;
        case Pat::Thatch: {
            f32 t = vnoise(u * 34, slope * 5.5f, seed) * .6f + vnoise(u * 80, slope * 9, seed + 1) * .4f;
            f32 lay = fract(slope / (.34f * s) + vnoise(u * 5, 0, seed + 2) * .25f);
            c = c * lerp(.66f, 1.18f, t) * lerp(.78f, 1.06f, 1 - lay);
            h = t + (1 - lay) * .4f;
            if (hd && t > .72f) c = lerp(c, vec3{.95f, .86f, .58f}, .25f);
        } break;
        case Pat::Turf: {  // 草屋根
            f32 t = noise3(p * 15.f, seed) * .6f + noise3(p * 34.f, seed + 1) * .4f;
            c = lerp(m.col2, c, sat(t * 1.5f - .15f)) * lerp(.86f, 1.14f, noise3(p * 60.f, seed + 2));
            h = t;
        } break;
        case Pat::Plaster: {
            f32 t = fbm(u * 5, w * 5, seed, 4);
            c = c * (1 + t * .07f);
            h = t * .35f;
            if (hd) {
                f32 tr = vnoise(u * 18 + fbm(u * 3, w * 3, seed + 3, 2) * 6, w * 46, seed + 4);
                c = c * lerp(.975f, 1.02f, tr);
                h += tr * .12f;
                f32 cr = std::fabs(fbm(u * 4 + 7, w * 4, seed + 9, 3));
                if (cr < .010f) {
                    c = c * .84f;
                    h -= .3f;
                }
            }
        } break;
        case Pat::Adobe: {
            f32 t = fbm(u * 4, w * 4, seed, 4), st = vnoise(u * 40, w * 12, seed + 1);
            c = c * (1 + t * .13f) * lerp(.94f, 1.05f, st);
            h = t * .5f + st * .3f;
            if (hd && st > .82f && H(u, w, 13, 2) > .5f) c = lerp(c, vec3{.88f, .76f, .46f}, .4f);  // 混ぜ込んだ藁
        } break;
        case Pat::Concrete: {
            f32 t = fbm(u * 6, w * 6, seed, 4);
            c = c * (1 + t * .06f);
            h = t * .15f;
            f32 st = H(u, 0, 14, 3) * sat(H(u, w, 3, 4));
            c = c * lerp(1.f, .90f, sat(st - .35f));
            f32 g = tmax(linePat(w / (.72f * s), hd ? .012f : px * .45f), linePat(u / (.95f * s), hd ? .010f : 0.f));
            gap(g * .3f);
            h -= g * .5f;
            if (hd) {
                f32 hx = (fract(u / (.95f * s)) - .5f) * .95f * s, hz = (fract(w / (.72f * s)) - .5f) * .72f * s;
                f32 d = std::sqrt(sq(std::fabs(hx) - .28f * s) + sq(std::fabs(hz) - .20f * s));
                if (d < .018f) {
                    c = c * .66f;
                    h -= .5f;
                }
            }
        } break;
        case Pat::Panel: {
            f32 pw = .42f * s, ph = .36f * s;
            f32 t = h01(hash2((int)std::floor(u / pw), (int)std::floor(w / ph), seed));
            c = c * lerp(.90f, 1.08f, t);
            f32 g = tmax(linePat(u / pw, thin(pw, .025f)), linePat(w / ph, thin(ph, .03f)));
            gap(g * (hd ? .7f : .4f));
            h = 1 - g;
            sp += .25f;
            if (hd) {
                f32 fx = (std::fabs(fract(u / pw) - .5f)) * pw, fy = (std::fabs(fract(w / ph) - .5f)) * ph;
                if (sq(fx - pw * .42f) + sq(fy - ph * .40f) < sq(.012f)) {
                    c = c * .7f;
                    h += .3f;
                }
                if (t > .82f && fy < ph * .08f && fx < pw * .3f) {
                    gap(.55f);
                    h -= .3f;
                }
            }
        } break;
        case Pat::HexPanel: {
            f32 k = .24f * s;
            vec2 a{u / k, w / (k * .866f)};
            f32 row = std::floor(a.y);
            a.x += std::fmod(row, 2.f) != 0 ? .5f : 0.f;
            f32 fx = std::fabs(fract(a.x) - .5f), fy = std::fabs(fract(a.y) - .5f);
            f32 d = tmax(fx, fy * .9f + fx * .35f);
            f32 t = h01(hash2((int)std::floor(a.x), (int)row, seed));
            c = c * lerp(.88f, 1.08f, t);
            f32 g = d > .45f ? 1.f : 0.f;
            gap(g * .7f);
            h = 1 - g;
            sp += .35f;
        } break;
        case Pat::Metal: {
            f32 t = vnoise(u * 3, w * 60, seed) * .5f + vnoise(u * 11, w * 11, seed + 2) * .5f;
            c = c * lerp(.88f, 1.10f, t);
            h = t * .1f;
            sp += .45f;
            if (hd) {
                f32 fu = fract(u * 4 / s) - .5f, fw = fract(w * 4 / s) - .5f, r = std::sqrt(fu * fu + fw * fw);
                if (r < .06f) {
                    h += .8f;
                    c = c * 1.14f;
                } else if (r < .09f)
                    c = c * .78f;
                f32 sc = vnoise(u * 5 + w * 40, w * 3, seed + 4);
                if (sc > .90f) c = c * 1.10f;  // 引っかき傷
            }
        } break;
        case Pat::Rivet: {
            f32 pw = tmax(.36f * s, px * 5), ph = tmax(.30f * s, px * 5);
            f32 fx = fract(u / pw), fy = fract(w / ph);
            f32 t = h01(hash2((int)std::floor(u / pw), (int)std::floor(w / ph), seed));
            c = c * lerp(.84f, 1.10f, t) * lerp(.94f, 1.05f, H(u, w, 30, 1));
            f32 g = tmax(linePat(u / pw, thin(pw, .03f)), linePat(w / ph, thin(ph, .035f)));
            gap(g * .65f);
            h = 1 - g;
            sp += .4f;
            f32 ex = tmin(fx, 1 - fx) * pw - .045f, ey = tmin(fy, 1 - fy) * ph;
            f32 ry = (fract(ey / .075f) - .5f) * .075f;
            f32 d = std::sqrt(ex * ex + ry * ry);
            if (hd && d < .015f) {
                c = c * 1.2f;
                h += .6f;
            }
        } break;
        case Pat::Corrug: {
            f32 f = std::sin(u / (.055f * s) * PI);
            c = c * lerp(.74f, 1.12f, f * .5f + .5f);
            f32 row = linePat(w / (.8f * s), thin(.8f * s, .015f));
            gap(row * .5f);
            h = f * .5f + .5f;
            sp += .3f;
        } break;
        case Pat::Rust: {
            f32 t = fbm(u * 7 / s, w * 7 / s, seed, 5) * .5f + .5f;
            c = lerp(c, m.col2, sat(t * 2.2f - .7f));
            c = c * lerp(.84f, 1.12f, H(u, w, 48, 2));
            h = t * .5f;
            sp += .1f;
        } break;
        case Pat::Carbon: {
            f32 k = tmax(.035f * s, px * 2);
            int a = (int)std::floor(u / k), b = (int)std::floor(w / k);
            f32 f = ((a + b) & 3) < 2 ? 1.f : 0.f;
            c = c * lerp(.78f, 1.22f, f);
            h = f * .2f;
            sp += .5f;
        } break;
        case Pat::LedGrid: {
            f32 k = tmax(.10f * s, px * 2), fx = fract(u / k) - .5f, fy = fract(w / k) - .5f;
            u32 id = hash2((int)std::floor(u / k), (int)std::floor(w / k), seed);
            f32 on = h01(id) > .35f ? 1.f : .35f;
            f32 d = std::sqrt(fx * fx + fy * fy);
            c = lerp(m.col2, c * lerp(.8f, 1.3f, h01(hash32(id))), d < .36f ? on : .12f);
            h = d < .36f ? .5f : 0.f;
        } break;
        case Pat::Leaves: {
            Worley q = worley(p.x * 13 / s + p.z * 3, (p.y + p.z) * 13 / s, seed);
            f32 t = h01(q.id);
            c = c * lerp(.74f, 1.24f, t);
            h = 1 - q.d1;
            c = lerp(c, vec3{c.x * 1.18f, c.y * 1.04f, c.z * .72f}, h01(hash32(q.id)) * .5f);
            if (hd) {
                c = c * lerp(1.14f, .76f, sat(q.d1 * 1.3f));
                vec2 q2{p.x * 13 / s + p.z * 3 - q.center.x, (p.y + p.z) * 13 / s - q.center.y};
                if (std::fabs(q2.x * .7f + q2.y * .7f) < .05f && q.d1 < .4f) c = c * 1.12f;
            }  // 葉脈
        } break;
        case Pat::Bark: {
            f32 t = vnoise(u * 28, w * 4.5f, seed) * .7f + vnoise(u * 55, w * 9, seed + 1) * .3f;
            c = c * lerp(.62f, 1.22f, t);
            h = t;
            if (m.col.x > .8f) {
                f32 k = vnoise(u * 9, w * 26, seed + 3);
                if (k > .68f) c = m.col2 * lerp(.9f, 1.3f, t);
            }  // 白樺の黒い筋
        } break;
        case Pat::LogWall: {  // 丸太を積んだ壁
            f32 pw = tmax(.20f * s, px * 4), row = std::floor(w / pw), f = fract(w / pw), rd = std::sin(f * PI);
            f32 t = h01(hash2((int)row, 3, seed));
            c = c * lerp(.86f, 1.10f, t) * lerp(.55f, 1.10f, std::sqrt(rd));
            f32 grain = vnoise(w * 40, u * 3 + t * 40, seed + 1);
            c = c * lerp(.90f, 1.08f, grain);
            h = rd + grain * .15f;
        } break;
        case Pat::Wattle: {  // 編み枝に土を塗った壁
            f32 k = .09f * s;
            f32 a = std::sin(w / k * PI + (std::fmod(std::floor(u / (.22f * s)), 2.f) != 0 ? PI : 0.f));
            f32 t = fbm(u * 5, w * 5, seed, 4);
            f32 mud = sat(t * 4 + .85f);
            c = lerp(m.col2 * lerp(.7f, 1.1f, a * .5f + .5f), c * (1 + t * .16f), mud);
            h = lerp(a * .5f + .5f, .8f, mud);
        } break;
        case Pat::Ashlar: {  // 精密に切った大石
            f32 bh = tmax(.34f * s, px * 4), bw = bh * 1.6f;
            f32 row = std::floor(w / bh), uu = u / bw + (std::fmod(row, 2.f) != 0 ? .5f : 0.f);
            f32 t = h01(hash2((int)std::floor(uu), (int)row, seed));
            c = c * lerp(.92f, 1.06f, t) * (1 + fbm(u * 12, w * 12, seed + 1, 3) * .05f);
            f32 g = tmax(linePat(w / bh, thin(bh, .022f)), linePat(uu, thin(bw, .014f)));
            gap(g * (hd ? .6f : .35f));
            h = 1 - g;
            sp += .06f;
        } break;
        case Pat::Marble: {
            f32 v = std::fabs(fbm(u * 2.2f / s + fbm(u * 5, w * 5, seed + 2, 3) * .8f, w * 2.2f / s, seed, 4)),
                v2 = std::fabs(fbm(u * 5 / s, w * 5 / s + 9, seed + 5, 3));
            c = lerp(c, m.col2, sat(1 - v * 9) * .55f + sat(1 - v2 * 16) * .25f);
            f32 g = tmax(linePat(w / (.5f * s), thin(.5f * s, .010f)), linePat(u / (.7f * s), thin(.7f * s, .008f)));
            c = c * (1 - g * .16f);
            h = .5f - g * .3f;
            sp += .5f;
        } break;
        case Pat::Mosaic: {
            f32 k = tmax(.075f * s, px * 2);
            int a = (int)std::floor(u / k), b = (int)std::floor(w / k);
            u32 id = hash2(a, b, seed);
            int q = ((a % 8 + 8) % 8) - 4, r = ((b % 8 + 8) % 8) - 4;
            int d = std::abs(q * 2 + 1) / 2 + std::abs(r * 2 + 1) / 2;
            c = (d == 3 || d == 4) ? m.col2 : (d < 2 ? lerp(c, vec3{.98f, .86f, .48f}, .7f) : c);
            c = c * lerp(.84f, 1.14f, h01(id));
            f32 g = tmax(linePat(u / k, hd ? .07f : 0.f), linePat(w / k, hd ? .07f : 0.f));
            c = c * (1 - g * .45f);
            h = 1 - g;
            sp += .4f;
        } break;
        case Pat::Herring: {
            f32 k = tmax(.09f * s, px * 2);
            f32 a = (u + w) / k, b = (u - w) / k;
            f32 ia = std::floor(a), ib = std::floor(b);
            bool f = (((int)ia + (int)ib) & 3) < 2;
            f32 t = h01(hash2((int)std::floor(f ? a : ia / 2), (int)std::floor(f ? ib / 2 : b), seed));
            c = c * lerp(.80f, 1.12f, t);
            f32 g = tmax(f ? linePat(a, .08f) : 0.f, f ? 0.f : linePat(b, .08f));
            gap(g * .6f);
            h = 1 - g;
        } break;
        case Pat::Lattice: {  // 障子・格子
            f32 kx = tmax(.17f * s, px * 3), ky = tmax(.20f * s, px * 3);
            f32 g = tmax(linePat(u / kx, thin(kx, .09f)), linePat(w / ky, thin(ky, .07f)));
            c = c * lerp(.96f, 1.03f, H(u, w, 30, 1));
            gap(g);
            h = g * .8f;
        } break;
        case Pat::Gild: {  // 金の装飾紋
            f32 k = .20f * s, fx = fract(u / k) - .5f, fy = fract(w / k) - .5f;
            f32 r = std::sqrt(fx * fx + fy * fy), a = std::atan2(fy, fx);
            f32 f = std::sin(a * 4 + r * 14) * .5f + .5f;
            bool on = r < .42f && f > .35f;
            c = on ? c * lerp(.9f, 1.25f, f) : m.col2;
            h = on ? .8f : .2f;
            sp += on ? .7f : .1f;
        } break;
        case Pat::Cloth: {
            f32 t = H(u, w, 6 / s, 1);
            c = c * lerp(.88f, 1.10f, t);
            f32 fold = std::sin((u * 9 + H(u, w, 3, 2) * 4) / s);
            c = c * (1 + fold * .08f);
            h = fold * .4f + .5f;
            if (hd) {
                f32 k = std::sin(u * 260) * std::sin(w * 260);
                c = c * (1 + k * .03f);
            }
        } break;
        case Pat::Knit: {
            f32 k = tmax(.045f * s, px * 2), fx = fract(u / k) - .5f, fy = fract(w / k + std::fabs(fx) * .9f) - .5f;
            f32 f = sat(1 - std::fabs(fy) * 2) * sat(1.3f - std::fabs(fx) * 1.8f);
            c = c * lerp(.72f, 1.14f, f);
            h = f;
        } break;
        case Pat::Denim: {
            f32 f = fract((u + w) / tmax(.022f * s, px * 2));
            c = c * lerp(.86f, 1.10f, f) * lerp(.90f, 1.10f, H(u, w, 16, 1));
            h = f * .3f;
        } break;
        case Pat::Leather: {
            Worley q = worley(u * 30 / s, w * 30 / s, seed);
            f32 e = sat((q.d2 - q.d1) * 4);
            c = c * lerp(.80f, 1.08f, e) * lerp(.88f, 1.10f, H(u, w, 7, 1));
            h = e * .5f;
            sp += .16f;
            if (hd) {
                f32 st = linePat(w / (.20f * s), .03f) * (fract(u / .035f) < .55f ? 1.f : 0.f);
                c = lerp(c, m.col2 * 1.7f, st * .6f);
            }
        } break;
        case Pat::Chain: {
            f32 k = tmax(.040f * s, px * 2);
            f32 row = std::floor(w / k), fx = fract(u / k + (std::fmod(row, 2.f) != 0 ? .5f : 0.f)) - .5f, fy = fract(w / k) - .5f;
            f32 r = std::sqrt(fx * fx + fy * fy);
            f32 on = std::fabs(r - .33f) < .17f ? 1.f : 0.f;
            c = lerp(m.col2, c * lerp(.85f, 1.2f, fy + .5f), on);
            h = on;
            sp += .35f * on;
        } break;
        case Pat::Plate: {
            f32 k = .17f * s, f = fract(w / k);
            c = c * lerp(.74f, 1.16f, f) * lerp(.95f, 1.05f, H(u, w, 20, 1));
            f32 g = linePat(w / k, thin(k, .07f));
            gap(g * .7f);
            h = f;
            sp += .7f;
        } break;
        case Pat::Quilt: {
            f32 k = .12f * s, a = (u + w) / k, b = (u - w) / k;
            f32 q = std::sin(fract(a) * PI) * std::sin(fract(b) * PI);
            c = c * lerp(.68f, 1.10f, std::sqrt(q));
            h = q;
        } break;
        case Pat::Camo: {
            f32 a = fbm(u * 7 / s, w * 7 / s, seed, 3), b = fbm(u * 9 / s + 9, w * 9 / s, seed + 1, 3);
            c = a > .10f ? m.col2 : (b > .14f ? lerp(m.col, m.col2, .5f) * .62f : c);
            c = c * lerp(.94f, 1.05f, H(u, w, 50, 2));
            h = .3f;
        } break;
        case Pat::Plaid: {
            f32 k = .20f * s, fx = fract(u / k), fy = fract(w / k);
            f32 a = fx < .45f ? 1.f : 0.f, b = fy < .45f ? 1.f : 0.f;
            c = lerp(c, m.col2, (a + b) * .38f);
            if (std::fabs(fx - .72f) < .05f || std::fabs(fy - .72f) < .05f) c = lerp(c, vec3{1, 1, 1}, .45f);
            c = c * lerp(.95f, 1.04f, H(u, w, 40, 1));
            h = .3f;
        } break;
        case Pat::Brocade: {
            f32 k = .16f * s, fx = fract(u / k + (std::fmod(std::floor(w / k), 2.f) != 0 ? .5f : 0.f)) - .5f, fy = fract(w / k) - .5f;
            f32 r = std::fabs(fx) + std::fabs(fy);
            bool on = std::fabs(r - .32f) < .07f || r < .11f;
            c = on ? m.col2 : c * lerp(.92f, 1.06f, H(u, w, 8, 1));
            h = on ? .7f : .3f;
            sp += on ? .4f : .1f;
        } break;
        case Pat::Holo: {
            f32 f = std::sin((u * 6 + w * 10 + fbm(u * 3, w * 3, seed, 2) * 3) / s);
            c = lerp(c, m.col2, f * .5f + .5f);
            f32 g = linePat(w / (.08f * s), thin(.08f * s, .12f));
            c = c * (1 + g * .25f);
            sp += .5f;
        } break;
        case Pat::Hide: {
            f32 t = fbm(u * 5 / s, w * 5 / s, seed, 4);
            c = c * (1 + t * .24f);
            h = t * .5f + .5f;
            f32 seam = linePat((u + w * .3f) / (.55f * s), hd ? .018f : px * .5f);
            gap(seam * .5f);
            h -= seam * .5f;
            if (hd && seam < .5f) {
                f32 e = fract((u + w * .3f) / (.55f * s));
                if (tmin(e, 1 - e) < .06f && fract(w / .05f) < .3f) c = lerp(c, m.col2, .6f);
            }  // 縫い目
        } break;
        case Pat::Rock: {
            f32 t = fbm(p.x * 4.5f / s + p.z * 1.7f, (p.y + p.z * 1.3f) * 4.5f / s, seed, 5);
            f32 cr = std::fabs(fbm(p.x * 3 / s, (p.y + p.z) * 3 / s, seed + 4, 3));
            c = c * (1 + t * .26f);
            h = t * .9f + .5f;
            c = lerp(c, vec3{c.x * 1.08f, c.y, c.z * .86f}, sat(fbm(p.x * 2, (p.y + p.z) * 2, seed + 6, 3) + .3f));
            if (cr < .040f) {
                c = c * .70f;
                h -= .5f;
            }
            if (hd) {
                f32 sp2 = vnoise(p.x * 60, (p.y + p.z) * 60, seed + 8);
                if (sp2 > .86f)
                    c = c * 1.14f;
                else if (sp2 < .12f)
                    c = c * .86f;
            }
        } break;
        case Pat::Glass: {
            f32 fw = fract(w / (.36f * s));
            u32 id = hash2((int)std::floor(u / (.30f * s)), (int)std::floor(w / (.36f * s)), seed);
            c = lerp(c, vec3{.80f, .90f, .98f}, .08f + .22f * fw);
            c = c * lerp(.90f, 1.08f, h01(id));
            if (h01(hash32(id)) > .72f && fw > .45f) c = lerp(c, vec3{.90f, .88f, .82f}, .35f);  // 降ろしたブラインド
            f32 g = tmax(linePat(u / (.30f * s), thin(.30f * s, .05f) * .9f), linePat(w / (.36f * s), thin(.36f * s, .05f) * .9f));
            gap(g * .75f);
            h = 1 - g * .8f;
            sp += g > 0 ? .3f : 1.f;
        } break;
        case Pat::Window: {
            f32 g = tmax(linePat(u / (.16f * s), hd ? .07f : 0.f), linePat(w / (.20f * s), hd ? .06f : 0.f));
            f32 rf = sat(.5f + .5f * std::sin((u - w) * 9));
            c = lerp(c, vec3{.86f, .93f, 1.f}, rf * .16f);
            u32 id = hash2((int)std::floor((u + 50) / .42f), (int)std::floor((p.z + p.y * .2f) / .36f), seed);
            f32 cu = fract((u + 50) / .42f);
            if (h01(id) > .45f && (cu < .22f || cu > .80f)) c = lerp(c, vec3{.93f, .90f, .84f}, .55f);  // カーテン
            gap(g * .8f);
            h = 1 - g;
            sp += g > 0 ? .2f : 1.f;
        } break;
        case Pat::Stripe: {
            f32 t = fract(u / (.30f * s)) < .5f ? 1.f : 0.f;
            c = t > 0 ? c : m.col2;
            c = c * lerp(.93f, 1.05f, H(u, w, 9, 1));
        } break;
        case Pat::Checker: {
            int k = (int)std::floor(u / (.25f * s)) + (int)std::floor(w / (.25f * s));
            c = (k & 1) ? c : m.col2;
            c = c * lerp(.94f, 1.05f, H(u, w, 11, 1));
        } break;
        case Pat::Scale: {
            f32 rh = .10f * s, row = std::floor((p.z + p.y) / rh);
            f32 uu = u / (.12f * s) + (std::fmod(row, 2.f) != 0 ? .5f : 0.f), f = fract((p.z + p.y) / rh);
            f32 r = std::fabs(fract(uu) - .5f) * 2;
            f32 k = sat(1.1f - r * r - f * .5f);
            c = c * lerp(.70f, 1.18f, k) * lerp(.92f, 1.08f, h01(hash2((int)std::floor(uu), (int)row, seed)));
            h = k;
            sp += .1f;
        } break;
        case Pat::Fur: {
            f32 t = vnoise(p.x * 26, (p.y + p.z) * 11, seed) * .6f + vnoise(p.x * 60, (p.y + p.z) * 24, seed + 1) * .4f;
            c = c * lerp(.76f, 1.16f, t);
            h = t;
        } break;
        case Pat::Spots: {
            Worley q = worley(p.x * 9 / s + p.y * 3, (p.z + p.y) * 9 / s, seed);
            f32 r = .26f + h01(q.id) * .16f;
            f32 k = q.d1 < r ? 1.f : 0.f;
            c = lerp(c, m.col2, k * .9f);
            c = c * lerp(.90f, 1.08f, vnoise(p.x * 40, (p.y + p.z) * 30, seed + 2));
            h = .4f;
        } break;
        case Pat::Tiger: {
            f32 f = std::sin((p.x + p.y) * 26 / s + fbm(p.x * 4, (p.z + p.y) * 4, seed, 3) * 5);
            c = f > .42f ? m.col2 : c;
            c = c * lerp(.90f, 1.08f, vnoise(p.x * 40, (p.y + p.z) * 30, seed + 2));
            h = .4f;
        } break;
        case Pat::Feather: {
            f32 rh = .085f * s, row = std::floor((p.z + p.y) / rh), uu = u / (.10f * s) + (std::fmod(row, 2.f) != 0 ? .5f : 0.f),
                f = fract((p.z + p.y) / rh);
            f32 r = std::fabs(fract(uu) - .5f) * 2;
            c = c * lerp(.74f, 1.14f, sat(1.2f - r - f * .4f));
            if (r < .10f) c = c * .86f;
            h = 1 - f;
        } break;
        case Pat::Shellrib: {
            f32 a = std::fabs(std::sin(u * 14 / s));
            c = c * lerp(.76f, 1.12f, a);
            c = lerp(c, m.col2, sat(fract(slope / (.4f * s)) * 1.4f - .9f));
            h = a;
            sp += .35f;
        } break;
        case Pat::CoralP: {
            Worley q = worley(p.x * 16 / s, (p.y + p.z) * 16 / s, seed);
            c = c * lerp(1.18f, .72f, sat(q.d1 * 1.4f));
            h = 1 - q.d1;
        } break;
        case Pat::Fungus: {
            Worley q = worley(p.x * 6 / s, (p.y + p.z) * 6 / s, seed);
            f32 k = q.d1 < .24f ? 1.f : 0.f;
            c = lerp(c * lerp(.9f, 1.08f, noise3(p * 20.f, seed)), m.col2, k);
            h = .4f + k * .4f;
        } break;
        case Pat::Skin: {
            c = c * lerp(.96f, 1.04f, noise3(p * 14.f, seed));
            h = .3f;
        } break;
        case Pat::Moss: {
            f32 t = noise3(p * 18.f, seed) * .6f + noise3(p * 40.f, seed + 1) * .4f;
            c = lerp(m.col2, c, t) * lerp(.8f, 1.15f, noise3(p * 64.f, seed + 2));
            h = t;
        } break;
        case Pat::Ice: {
            f32 cr = std::fabs(fbm(p.x * 3 / s, (p.y + p.z) * 3 / s, seed, 4));
            c = lerp(c, vec3{1, 1, 1}, sat(1 - cr * 18) * .65f);
            c = c * lerp(.92f, 1.06f, noise3(p * 6.f, seed + 2));
            h = .5f;
            sp += .85f;
        } break;
        case Pat::Snow: {
            f32 t = fbm(p.x * 5, (p.y + p.z) * 5, seed, 3);
            c = c * (1 + t * .05f);
            h = t * .5f + .5f;
            sp += .1f;
            if (hd && vnoise(p.x * 90, (p.y + p.z) * 90, seed + 1) > .90f) {
                c = vec3{1, 1, 1};
                sp += .5f;
            }
        } break;
        case Pat::Sand: {
            f32 t = std::sin((p.y + p.z) * 22 + fbm(p.x * 3, p.y * 3, seed, 2) * 6);
            c = c * (1 + t * .05f) * lerp(.95f, 1.05f, H(u, w, 50, 1));
            h = t * .4f + .5f;
        } break;
        case Pat::Lava: {
            f32 t = std::fabs(fbm(p.x * 4 / s, (p.y + p.z) * 4 / s, seed, 4));
            f32 k = sat(1 - t * 5);
            c = lerp(m.col2, m.col, k);
            h = 1 - k;
        } break;
        case Pat::Crystal: {
            f32 t = std::fabs(fract(p.x * 3.1f / s + p.z * 1.4f / s) - .5f) * 2, t2 = std::fabs(fract(p.z * 1.9f / s - p.x * 2.2f / s) - .5f) * 2;
            c = lerp(c, vec3{1, 1, 1}, sq(t) * .30f + (t2 > .92f ? .35f : 0.f));
            h = t;
            sp += .8f;
        } break;
        case Pat::Circuit: {
            f32 a = linePat(u / (.21f * s), thin(.21f * s, .05f)), b = linePat(w / (.27f * s), thin(.27f * s, .04f));
            f32 g = tmax(a * (h01(hash2((int)std::floor(w / .27f), 5, seed)) > .4f), b);
            gap(g * .6f);
            h = 1 - g;
            sp += .4f;
        } break;
        case Pat::Weave: {
            f32 a = u / (.12f * s), b = w / (.12f * s);
            int k = ((int)std::floor(a) + (int)std::floor(b)) & 1;
            f32 r = std::sin(fract(k ? a : b) * PI);
            c = c * lerp(.70f, 1.12f, r);
            h = r;
        } break;
    }
    // ---------------------------------------------------------------- 経年変化の層
    bool emis = m.code >= art::CODE_EMIS;
    if (!emis) {
        if (m.tone > 0) {
            f32 t = noise3(p * 1.7f, seed + 21) - .5f, t2 = noise3(p * 4.1f, seed + 22) - .5f;
            c = c * (1 + (t * 1.3f + t2 * .7f) * m.tone * 1.6f);
            c = lerp(c, vec3{c.x * 1.05f, c.y * .99f, c.z * .92f}, sat(t + .5f) * m.tone * 3);
        }
        if (m.streak > 0 && !top) {
            f32 a = vnoise(p.x * 17, p.z * 1.1f, seed + 31) * .7f + vnoise(p.x * 41, p.z * 2.2f, seed + 32) * .3f;
            c = c * (1 - sat(a * 2.2f - 1.05f) * m.streak * .42f);
        }
        if (m.rust > 0) {
            f32 a = noise3(p * 6.f, seed + 41) * .6f + noise3(p * 17.f, seed + 42) * .4f;
            f32 k = sat((a - (1.f - m.rust * .55f)) * 7.f);
            c = lerp(c, lerp(vec3{.52f, .27f, .13f}, vec3{.70f, .40f, .20f}, noise3(p * 30.f, seed + 43)), k);
            sp *= 1 - k;
        }
        if (m.wear > 0 && cx.edge > 0) {
            f32 a = noise3(p * 13.f, seed + 51);
            f32 k = sat((a + cx.edge * .55f - 1.f + m.wear * .5f) * 6.f);
            c = lerp(c, lerp(c, vec3{1, 1, 1} * (lum(c) * .5f + .52f), .55f), k * .8f);
            h -= k * .3f;
        }
        if (m.grime > 0) {
            f32 low = sat(.42f - p.z) * 1.9f, a = noise3(p * 7.f, seed + 61) * .6f + noise3(p * 19.f, seed + 62) * .4f;
            f32 k = sat(low * a * 1.7f + cx.cav * (.35f + a * .5f)) * m.grime;
            c = lerp(c, vec3{.24f, .19f, .14f} * (.5f + lum(c)), k);
        }
        if (m.moss > 0) {
            f32 a = noise3(p * 5.f, seed + 71) * .55f + noise3(p * 15.f, seed + 72) * .45f;
            f32 up = top ? .16f : (sat(.9f - p.z) * .16f - .03f);
            f32 k = sat((a + up - (1.f - m.moss * .55f)) * 8.f);
            c = lerp(c, lerp(vec3{.22f, .34f, .13f}, vec3{.47f, .60f, .22f}, noise3(p * 34.f, seed + 73)), k);
            h += k * .4f;
        }
    }
    return {c, h * m.bump, sat(sp)};
}

}  // namespace gb::vox
