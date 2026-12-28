// 向きを持つ造形 (f = 前, r = 本人の右, u = 上)。人・生き物・乗り物で使う
#pragma once
#include "tools/artgen/models.h"

namespace gb::vox {

struct Fig {
    Grid& g;
    vec3 fw{0, -1, 0}, rt{-1, 0, 0}, o{0, 0, 0};
    f32 sy = 1;  // 世界 y 方向の縮み (斜投影で縦に伸びて見える分を打ち消す)
    Fig(Grid& gr, art::Dir d) : g(gr) {
        if (d == art::Dir::N) {
            fw = {0, 1, 0};
            rt = {1, 0, 0};
        }
        if (d == art::Dir::E) {
            fw = {1, 0, 0};
            rt = {0, -1, 0};
        }
    }
    Fig(Grid& gr, f32 ang) : g(gr) {
        fw = {std::cos(ang), std::sin(ang), 0};
        rt = {std::sin(ang), -std::cos(ang), 0};
    }
    vec3 at(f32 f, f32 r, f32 u) const {
        vec3 d = fw * f + rt * r;
        return o + vec3{d.x, d.y * sy, u};
    }
    vec3 loc(vec3 p) const {
        vec3 d = p - o;
        d.y /= sy;
        return {dot(d, fw), dot(d, rt), d.z};
    }
    // 局所座標の箱 [a, b] を覆う世界座標の範囲で f(局所座標) を評価
    template<class F> void fill(vec3 a, vec3 b, F&& fn) {
        vec3 c = (a + b) * .5f, h = (b - a) * .5f, w = at(c.x, c.y, c.z);
        vec3 e{std::fabs(fw.x) * h.x + std::fabs(rt.x) * h.y, (std::fabs(fw.y) * h.x + std::fabs(rt.y) * h.y) * sy, h.z};
        g.fill(w - e, w + e, [&](vec3 p) { return fn(loc(p)); });
    }
    void ell(f32 f, f32 r, f32 u, f32 rf, f32 rr, f32 ru, M m) {
        fill({f - rf, r - rr, u - ru}, {f + rf, r + rr, u + ru},
            [&](vec3 q) { return sq((q.x - f) / rf) + sq((q.y - r) / rr) + sq((q.z - u) / ru) <= 1 ? (int)m : -1; });
    }
    void box(f32 f0, f32 r0, f32 u0, f32 f1, f32 r1, f32 u1, M m) {
        fill({f0, r0, u0}, {f1, r1, u1},
            [&](vec3 q) { return q.x >= f0 && q.x < f1 && q.y >= r0 && q.y < r1 && q.z >= u0 && q.z < u1 ? (int)m : -1; });
    }
    void rbox(f32 f0, f32 r0, f32 u0, f32 f1, f32 r1, f32 u1, f32 rad, M m) {
        fill({f0, r0, u0}, {f1, r1, u1}, [&](vec3 q) {
            vec3 c{clamp(q.x, f0 + rad, f1 - rad), clamp(q.y, r0 + rad, r1 - rad), clamp(q.z, u0 + rad, u1 - rad)};
            vec3 d = q - c;
            return dot(d, d) <= rad * rad ? (int)m : -1;
        });
    }
    void beam(vec3 a, vec3 b, f32 r0, M m, f32 r1 = -1) { g.beam(at(a.x, a.y, a.z), at(b.x, b.y, b.z), r0, m, r1); }
    // 上下で大きさの違う楕円筒 (服・胴)
    void barrel(f32 f, f32 r, f32 u0, f32 u1, f32 rf0, f32 rr0, f32 rf1, f32 rr1, M m, f32 bulge = 0) {
        f32 mf = tmax(rf0, rf1) + bulge, mr = tmax(rr0, rr1) + bulge;
        fill({f - mf, r - mr, u0}, {f + mf, r + mr, u1}, [&](vec3 q) {
            f32 t = (q.z - u0) / (u1 - u0);
            if (t < 0 || t > 1) return -1;
            f32 b = bulge * 4 * t * (1 - t);
            return sq((q.x - f) / (lerp(rf0, rf1, t) + b)) + sq((q.y - r) / (lerp(rr0, rr1, t) + b)) <= 1 ? (int)m : -1;
        });
    }
    void wheel(f32 f, f32 r, f32 u, f32 rad, f32 th, M tire, M hub) {
        fill({f - rad, r - th, u - rad}, {f + rad, r + th, u + rad}, [&](vec3 q) {
            f32 d = std::hypot(q.x - f, q.z - u);
            return d <= rad && std::fabs(q.y - r) <= th ? (int)(d < rad * .55f ? hub : tire) : -1;
        });
    }
    f32 px() const { return 1.f / g.R; }
};
GB_INLINE M mkm(Grid& g, u32 c, Pat p = Pat::Plain, u8 code = 0, u32 c2 = 0, f32 sc = 1, f32 gloss = 0, f32 var = .045f) {
    Mat m;
    m.col = rgb(c);
    m.col2 = c2 ? rgb(c2) : m.col * .58f;
    m.pat = p;
    m.scale = sc;
    m.var = var;
    m.code = code;
    m.gloss = gloss;
    m.grime = .08f;
    m.tone = .03f;
    return g.mat(m);
}

}  // namespace gb::vox
