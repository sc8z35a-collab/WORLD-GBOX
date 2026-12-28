// 生き物 69 種 x 3 方向 x 6 コマ (0..3 移動, 4 溜め, 5 攻撃)
#include "tools/artgen/fig.h"

namespace gb::vox {
using namespace art;

namespace {

enum Ear : u8 { ENone, ERound, EPoint, ELong, EFlop, EBig, ETuft };
enum TailT : u8 { TNone, TShort, TPuff, TThin, TBushy, TLong, TThick, TCurl, TTuft, THorse };
enum Horn : u8 { HNone, HAntler, HBull, HGoat, HRam, HRhino, HTusk, HUnicorn, HGiraffe, HKirin };
enum QF : u32 {
    Trunk = 1,
    Hump = 2,
    Beard = 4,
    LionMane = 8,
    HorseMane = 16,
    Udder = 32,
    Mask = 64,
    PigNose = 128,
    Belly = 256,
    Socks = 512,
    Muzzle = 1024,
    EyePatch = 2048,
    Wings = 4096,
    GlowHoof = 8192,
    Wool = 16384,
    TailTip = 32768,
    Cheeks = 65536,
    Beak = 1u << 17,
    Whisker = 1u << 18,
    Collar = 1u << 19,
    ScaleMane = 1u << 20,
    Legs2 = 1u << 21
};
// 長さ, 胴半径, 脚長, 脚太さ, 首長, 首角度(0 水平..1 垂直), 頭半径, 鼻先の長さ, 鼻先の太さ
struct QD {
    f32 len, rad, leg, lw, neck, nup, hr, sn, sw;
    u32 c0;
    Pat p0;
    u32 c0b, c1, c2;
    Ear ear;
    u32 earC;
    TailT tail;
    Horn horn;
    u32 fl;
    f32 ps = 1;
};

struct B {
    Fig f;
    Grid& g;
    int fr;
    f32 px;
    bool fine;
    f32 sw = 0, up = 0, atk = 0, wind = 0;
    B(Grid& gr, Dir d, int frame) : f(gr, d), g(gr), fr(frame) {
        f.sy = .82f;
        px = f.px();
        fine = g.R > 32;
        constexpr f32 S[4] = {0, 1, 0, -1};
        if (fr < 4) {
            sw = S[fr];
            up = fr == 1 || fr == 3 ? .012f : 0;
        }
        wind = fr == 4 ? 1.f : 0.f;
        atk = fr == 5 ? 1.f : 0.f;
    }
    M m(u32 c, Pat p = Pat::Plain, u32 c2 = 0, f32 sc = 1, f32 gl = 0, u8 k = 0, f32 var = .05f) { return mkm(g, c, p, k, c2, sc, gl, var); }
    M glow(u32 c, int code = 1) { return mkm(g, c, Pat::Plain, (u8)(CODE_EMIS | code), 0, 1, 0, .02f); }
    M eyeM(u32 c = 0x1c1a20) { return m(c, Pat::Plain, 0, 1, .4f, 0, 0); }
    // 前からも横からも見える位置に左右の目を置く
    void eyes(vec3 c, vec3 r, f32 az = .80f, f32 el = .22f, u32 col = 0x1c1a20, f32 s = 1, bool lit = false) {
        M e = lit ? glow(col) : eyeM(col), w = m(0xffffff);
        for (f32 q : {-1.f, 1.f}) {
            vec3 n{std::cos(az) * std::cos(el), q * std::sin(az) * std::cos(el), std::sin(el)}, p = c + vec3{n.x * r.x, n.y * r.y, n.z * r.z};
            f32 h = px * (fine ? 1.35f : .60f) * s;
            f.box(p.x - h, p.y - h, p.z - h, p.x + h, p.y + h, p.z + h, e);
            if (fine && !lit)
                f.box(p.x - h * .1f, p.y - h * .1f - (q < 0 ? h : 0), p.z + h * .1f, p.x + h * 1.05f, p.y + h * 1.05f - (q < 0 ? h * .1f : 0),
                    p.z + h * 1.02f, w);
        }
    }
    // 既に置いた素材 a だけを塗り替える
    template<class F> void paint(vec3 a, vec3 b, F&& fn) {
        f.fill(a, b, [&](vec3 q) {
            vec3 w = f.at(q.x, q.y, q.z);
            u8 c = g.get((int)std::floor((w.x - g.lo.x) * g.R), (int)std::floor((w.y - g.lo.y) * g.R), (int)std::floor((w.z - g.lo.z) * g.R));
            return c ? fn(q, c) : -1;
        });
    }
    void chain(vec3 a, vec3 d0, f32 len, f32 r0, f32 r1, int n, M mm, f32 curlU, f32 curlR = 0, M tip = 0) {
        vec3 p = a, d = normalize(d0);
        for (int i = 0; i < n; i++) {
            f32 t0 = (f32)i / (f32)n, t1 = (f32)(i + 1) / (f32)n;
            vec3 e = p + d * (len / (f32)n);
            f.beam(p, e, lerp(r0, r1, t0), tip && i >= n - 1 ? tip : mm, lerp(r0, r1, t1));
            p = e;
            d = normalize(d + vec3{0, curlR, curlU});
        }
    }
    void wing(vec3 a, f32 span, f32 chord, f32 flap, M mm, M edge, bool feather = true) {
        for (f32 q : {-1.f, 1.f})
            for (int i = 0; i < (fine ? 22 : 12); i++) {
                f32 t = ((f32)i + .5f) / (fine ? 22.f : 12.f);
                f32 yy = a.y + q * t * span, zz = a.z + std::sin(t * 1.4f) * flap * span,
                    ch = chord * (feather ? (1 - t * t * .65f) : (1 - t * .5f) * (.72f + .28f * std::fabs(std::cos(t * PI * 2.5f))));
                f32 w = span / (fine ? 22.f : 12.f) * .75f;
                f.box(
                    a.x - ch, yy - w, zz - px * .6f, a.x + chord * .12f * (1 - t), yy + w, zz + px * .6f, feather && ((int)(t * 9) & 1) ? edge : mm);
                f.box(a.x, yy - w, zz - px * .7f, a.x + chord * .16f * (1 - t * .5f), yy + w, zz + px * 1.1f, edge);
            }
    }
    void quad(const QD& d);
    void bird(f32 s, u32 body, Pat p, u32 b2, u32 belly, u32 beakC, u32 legC, f32 neck, f32 beakL, f32 legL, u32 crest, int kind);
};

void B::quad(const QD& d) {
    M a = m(d.c0, d.p0, d.c0b, d.ps), b = m(d.c1, d.p0 == Pat::Spots || d.p0 == Pat::Tiger ? Pat::Fur : d.p0, 0, d.ps), c = m(d.c2, Pat::Plain),
      ec = m(d.earC ? d.earC : d.c0, Pat::Fur);
    f32 L = d.len, r = d.rad, z = d.leg + r * .92f + up, w = r * .88f, sh = atk * L * .14f - wind * L * .06f;
    // 脚
    for (int i = 0; i < 4; i++) {
        bool front = i < 2;
        f32 q = i & 1 ? 1.f : -1.f,
            ph = ((i == 0 || i == 3) ? 1.f : -1.f) * sw * d.leg * .42f + (front ? sh + atk * d.leg * .30f : sh * .3f - atk * d.leg * .15f);
        vec3 h{(front ? 1.f : -1.f) * L * .36f + sh * .6f, q * (w - d.lw * .85f), z - r * .35f},
            ft{(front ? 1.f : -1.f) * L * .37f + ph, q * (w - d.lw * .9f),
                d.lw * .7f + ((fr == 1 && ph > 0) || (fr == 3 && ph > 0) ? d.leg * .10f : 0)};
        vec3 k = lerp(h, ft, .52f);
        k.x += (front ? .10f : -.16f) * d.leg;
        f.beam(h, k, d.lw * 1.45f, a, d.lw * 1.05f);
        f.beam(k, ft, d.lw * 1.02f, d.fl & Socks ? b : a, d.lw * .9f);
        f.ell(ft.x + d.lw * .25f, ft.y, d.lw * .55f, d.lw * 1.35f, d.lw * 1.15f, d.lw * .75f, d.fl & GlowHoof ? glow(0xffd27a) : c);
    }
    // 胴
    M body = d.fl & Wool ? b : a;
    f.ell(-L * .24f + sh * .6f, 0, z, L * .30f + r * .25f, w * 1.02f, r * 1.0f, body);
    f.ell(L * .22f + sh * .8f, 0, z + r * .05f, L * .28f + r * .28f, w * 1.0f, r * 1.05f, body);
    f.ell(sh * .7f, 0, z - r * .03f, L * .46f, w * .98f, r * .95f, body);
    if (d.fl & Wool)
        for (int i = 0; i < 34; i++) {
            f32 t = g.rng.f() * TAU, u = (g.rng.f() - .5f) * L * 1.1f;
            f.ell(u, std::cos(t) * w * .92f, z + std::sin(t) * r * .92f, r * .34f, r * .34f, r * .34f, b);
        }
    if (d.fl & Hump) {
        f.ell(-L * .02f + sh * .6f, 0, z + r * 1.05f, L * .20f, w * .62f, r * .72f, a);
    }
    if (d.fl & Belly)
        paint({-L, -r, 0}, {L, r, z + r},
            [&](vec3 q, u8 v) { return v == a && q.z < z - r * .42f && q.z > d.leg * .75f && std::fabs(q.x) < L * .52f ? (int)b : -1; });
    if (d.fl & Mask)
        paint({-L, -r * 1.4f, 0}, {L, r * 1.4f, z + r * 2},
            [&](vec3 q, u8 v) { return v == a && (q.x > L * .10f || q.z < d.leg * .95f) ? (int)b : -1; });  // パンダの前半身
    if (d.fl & Udder) f.ell(-L * .20f, 0, z - r * .95f, r * .34f, r * .36f, r * .28f, m(0xf0b0a8));
    // 首と頭
    f32 na = d.nup * PI * .5f + wind * .20f - atk * .35f;
    vec3 n0{L * .40f + sh, 0, z + r * .30f}, hd = n0 + vec3{std::cos(na), 0, std::sin(na)} * (d.neck + d.hr * .55f);
    hd.z = tmax(hd.z, d.hr);
    if (d.neck > .02f) f.beam({n0.x - r * .15f, 0, n0.z - r * .1f}, hd, r * .62f, a, d.hr * .78f);
    M hm = d.fl & (Mask) ? m(0xf6f4f0, Pat::Fur) : a;
    f.ell(hd.x, 0, hd.z, d.hr * 1.05f, d.hr * .92f, d.hr * .95f, hm);
    vec3 sn{hd.x + d.hr * .72f + d.sn * .5f, 0, hd.z - d.hr * .28f - d.sn * .22f};
    M sm = d.fl & Muzzle ? b : hm;
    if (d.sn > .001f) {
        f.beam({hd.x + d.hr * .3f, 0, hd.z - d.hr * .18f}, {sn.x + d.sn * .30f, 0, sn.z}, d.sw * 1.15f, sm, d.sw * .92f);
        if (d.fl & PigNose)
            f.ell(sn.x + d.sn * .5f, 0, sn.z, d.sw * .5f, d.sw * .95f, d.sw * .85f, m(0xf0a0a0));
        else
            f.ell(sn.x + d.sn * .42f + d.sw * .6f, 0, sn.z + d.sw * .35f, d.sw * .42f, d.sw * .55f, d.sw * .40f, m(0x2e2624));
    }
    if (atk > 0 && d.sn > .001f) f.box(sn.x, -d.sw * .6f, sn.z - d.sw * 1.15f, sn.x + d.sn * .6f, d.sw * .6f, sn.z - d.sw * .7f, m(0xa83a34));
    if (d.fl & EyePatch)
        for (f32 q : {-1.f, 1.f}) f.ell(hd.x + d.hr * .55f, q * d.hr * .52f, hd.z + d.hr * .16f, d.hr * .48f, d.hr * .36f, d.hr * .36f, c);
    if (d.fl & Cheeks)
        for (f32 q : {-1.f, 1.f}) f.ell(hd.x + d.hr * .3f, q * d.hr * .62f, hd.z - d.hr * .35f, d.hr * .55f, d.hr * .42f, d.hr * .45f, b);
    // たてがみ
    if (d.fl & LionMane) {
        M mn = m(d.c2, Pat::Fur);
        f.fill({hd.x - d.hr * 1.3f, -d.hr * 2, hd.z - d.hr * 2}, {hd.x + d.hr * .55f, d.hr * 2, hd.z + d.hr * 2}, [&](vec3 q) {
            f32 e = std::hypot(q.y, q.z - hd.z + d.hr * .15f) / d.hr, t = (q.x - hd.x) / d.hr;
            f32 lim = 1.62f + .12f * std::sin(std::atan2(q.z - hd.z, q.y) * 11);
            return e < lim && e > (t > .0f ? .82f : 0.f) && t > -1.2f && t < .42f ? (int)mn : -1;
        });
    }
    if (d.fl & (HorseMane | ScaleMane)) {
        M mn = d.fl & ScaleMane ? glow(d.c1, 3) : m(d.c2, Pat::Fur);
        for (int i = 0; i < 9; i++) {
            f32 t = (f32)i / 8.f;
            vec3 p = lerp(vec3{n0.x - r * .5f, 0, n0.z + r * .5f}, vec3{hd.x - d.hr * .2f, 0, hd.z + d.hr * 1.05f}, t);
            f.ell(p.x - d.hr * .35f, 0, p.z, d.hr * .42f, d.hr * .30f, d.hr * .55f, mn);
        }
    }
    if (d.fl & Collar) f.beam(lerp(n0, hd, .35f), lerp(n0, hd, .50f), d.hr * .98f, m(0xd8433a, Pat::Leather));
    // 耳
    for (f32 q : {-1.f, 1.f}) switch (d.ear) {
            case ERound: f.ell(hd.x - d.hr * .15f, q * d.hr * .72f, hd.z + d.hr * .82f, d.hr * .22f, d.hr * .36f, d.hr * .36f, ec); break;
            case EPoint:
                f.beam({hd.x - d.hr * .1f, q * d.hr * .52f, hd.z + d.hr * .6f}, {hd.x - d.hr * .18f, q * d.hr * .74f, hd.z + d.hr * 1.55f},
                    d.hr * .34f, ec, px * .45f);
                if (fine)
                    f.beam({hd.x + d.hr * .08f, q * d.hr * .55f, hd.z + d.hr * .75f}, {hd.x, q * d.hr * .70f, hd.z + d.hr * 1.30f}, d.hr * .16f,
                        m(0xe8b0a0), px * .4f);
                break;
            case ELong:
                f.beam({hd.x - d.hr * .15f, q * d.hr * .38f, hd.z + d.hr * .6f},
                    {hd.x - d.hr * .55f - sw * .01f, q * d.hr * .62f, hd.z + d.hr * 2.55f}, d.hr * .26f, ec, d.hr * .20f);
                f.beam({hd.x + d.hr * .02f, q * d.hr * .40f, hd.z + d.hr * .9f}, {hd.x - d.hr * .35f, q * d.hr * .60f, hd.z + d.hr * 2.3f},
                    d.hr * .13f, m(0xf0b8b0), px * .4f);
                break;
            case EFlop:
                f.beam({hd.x - d.hr * .1f, q * d.hr * .75f, hd.z + d.hr * .45f}, {hd.x + d.hr * .05f, q * d.hr * 1.25f, hd.z - d.hr * .35f},
                    d.hr * .30f, ec, d.hr * .26f);
                break;
            case EBig:
                f.fill({hd.x - d.hr * 1.1f, q > 0 ? d.hr * .6f : -d.hr * 2.5f, hd.z - d.hr * 1.4f},
                    {hd.x + d.hr * .1f, q > 0 ? d.hr * 2.5f : -d.hr * .6f, hd.z + d.hr * 1.2f}, [&](vec3 p) {
                        f32 y = (std::fabs(p.y) - d.hr * 1.45f) / (d.hr * .92f), zz = (p.z - hd.z + d.hr * .1f) / (d.hr * 1.15f);
                        return y * y + zz * zz < 1 && std::fabs(p.x - hd.x + d.hr * (.4f + .25f * y)) < px * 1.3f ? (int)ec : -1;
                    });
                break;
            case ETuft:
                f.beam({hd.x - d.hr * .2f, q * d.hr * .8f, hd.z + d.hr * .3f}, {hd.x - d.hr * .4f, q * d.hr * 1.5f, hd.z + d.hr * .55f}, d.hr * .22f,
                    ec, px * .5f);
                break;
            default: break;
        }
    // 角
    M ho = m(0xe8dcc0, Pat::Stripe, 0xa89878, .3f);
    for (f32 q : {-1.f, 1.f}) switch (d.horn) {
            case HAntler: {
                M an = m(0x9a7a52, Pat::Bark);
                vec3 p0{hd.x - d.hr * .1f, q * d.hr * .45f, hd.z + d.hr * .7f}, p1{hd.x - d.hr * .5f, q * d.hr * 1.5f, hd.z + d.hr * 2.0f},
                    p2{hd.x + d.hr * .1f, q * d.hr * 1.9f, hd.z + d.hr * 3.2f};
                f32 t = tmax(px * .6f, d.hr * .15f);
                f.beam(p0, p1, t, an);
                f.beam(p1, p2, t, an, px * .4f);
                f.beam(p1, {hd.x + d.hr * .8f, q * d.hr * 1.3f, hd.z + d.hr * 2.6f}, t * .9f, an, px * .4f);
                f.beam(lerp(p0, p1, .5f), {hd.x + d.hr * .8f, q * d.hr * .8f, hd.z + d.hr * 1.8f}, t * .8f, an, px * .4f);
            } break;
            case HBull:
                f.beam({hd.x, q * d.hr * .7f, hd.z + d.hr * .7f}, {hd.x + d.hr * .1f, q * d.hr * 1.45f, hd.z + d.hr * .95f}, d.hr * .22f, ho,
                    d.hr * .18f);
                f.beam({hd.x + d.hr * .1f, q * d.hr * 1.45f, hd.z + d.hr * .95f}, {hd.x + d.hr * .2f, q * d.hr * 1.5f, hd.z + d.hr * 1.6f},
                    d.hr * .17f, ho, px * .4f);
                break;
            case HGoat:
                chain({hd.x, q * d.hr * .4f, hd.z + d.hr * .7f}, {-.3f, q * .15f, 1}, d.hr * 2.2f, d.hr * .22f, px * .5f, 5, ho, -.38f);
                break;
            case HRam: {
                vec3 p{hd.x - d.hr * .1f, q * d.hr * .6f, hd.z + d.hr * .6f};
                for (int i = 1; i <= 8; i++) {
                    f32 t = (f32)i * .72f;
                    vec3 e{hd.x - d.hr * .1f - std::sin(t) * d.hr * .75f, q * d.hr * (.75f + (f32)i * .07f),
                        hd.z + d.hr * .1f + std::cos(t) * d.hr * .62f};
                    f.beam(p, e, d.hr * (.30f - (f32)i * .020f), ho);
                    p = e;
                }
            } break;
            case HRhino:
                if (q > 0) {
                    f.beam({sn.x + d.sn * .3f, 0, sn.z + d.sw * .6f}, {sn.x + d.sn * .85f, 0, sn.z + d.hr * 1.55f}, d.hr * .30f, ho, px * .5f);
                    f.beam({sn.x - d.sn * .3f, 0, sn.z + d.sw * .8f}, {sn.x - d.sn * .05f, 0, sn.z + d.hr * 1.15f}, d.hr * .22f, ho, px * .5f);
                }
                break;
            case HTusk:
                chain({sn.x + d.sn * .1f, q * d.sw * .95f, sn.z - d.sw * .3f}, {.8f, q * .2f, -.1f}, d.hr * 1.5f, d.hr * .15f, px * .5f, 4,
                    m(0xf6f0e0), .34f);
                break;
            case HUnicorn:
                if (q > 0)
                    f.beam({hd.x + d.hr * .55f, 0, hd.z + d.hr * .65f}, {hd.x + d.hr * 1.5f, 0, hd.z + d.hr * 2.7f}, d.hr * .24f,
                        mkm(g, 0xfff0c0, Pat::Stripe, CODE_EMIS | 4, 0xe0b860, .3f), px * .4f);
                break;
            case HGiraffe:
                f.beam({hd.x, q * d.hr * .35f, hd.z + d.hr * .7f}, {hd.x - d.hr * .1f, q * d.hr * .42f, hd.z + d.hr * 1.6f}, d.hr * .14f, a);
                f.ell(hd.x - d.hr * .1f, q * d.hr * .42f, hd.z + d.hr * 1.7f, d.hr * .2f, d.hr * .2f, d.hr * .2f, c);
                break;
            case HKirin:
                f.beam({hd.x + d.hr * .1f, q * d.hr * .4f, hd.z + d.hr * .6f}, {hd.x - d.hr * .6f, q * d.hr * 1.0f, hd.z + d.hr * 2.1f}, d.hr * .20f,
                    glow(0xffe08a, 2), px * .5f);
                break;
            default: break;
        }
    if (d.fl & Trunk) {
        vec3 p{hd.x + d.hr * .8f, 0, hd.z - d.hr * .2f};
        f32 cu = atk > 0 ? .34f : (wind > 0 ? .2f : .10f);
        chain(p, atk > 0 ? vec3{1, 0, -.2f} : vec3{.55f, 0, -1}, d.hr * 2.6f, d.hr * .36f, d.hr * .17f, 7, a, cu, sw * .04f);
    }
    if (d.fl & Beard) f.beam({sn.x, 0, sn.z - d.sw * .8f}, {sn.x - d.hr * .1f, 0, sn.z - d.sw * .8f - d.hr * .8f}, d.hr * .24f, b, px * .5f);
    if (d.fl & Whisker && fine)
        for (f32 q : {-1.f, 1.f})
            for (int i = 0; i < 2; i++)
                f.beam({sn.x + d.sn * .2f, q * d.sw * .8f, sn.z}, {sn.x + d.sn * .1f, q * d.hr * 1.5f, sn.z + d.hr * (.12f - (f32)i * .25f)},
                    px * .4f, m(0xf4f4f4));
    eyes({hd.x, 0, hd.z}, {d.hr * 1.06f, d.hr * .94f, d.hr * .97f}, .86f, .26f, d.fl & GlowHoof ? 0x2a6ad0 : 0x1c1a20);
    // 尾
    vec3 t0{-L * .48f - r * .10f + sh * .3f, 0, z + r * .45f};
    f32 wag = sw * .10f;
    switch (d.tail) {
        case TShort: f.beam(t0, {t0.x - r * .45f, wag * r, t0.z + r * .30f}, r * .24f, a, r * .12f); break;
        case TPuff: f.ell(t0.x - r * .15f, 0, t0.z - r * .2f, r * .42f, r * .42f, r * .42f, b); break;
        case TThin: chain(t0, {-1, wag, -.5f}, L * .55f, px * .8f, px * .6f, 5, a, -.18f, wag); break;
        case TBushy: chain(t0, {-1, wag, .1f}, L * .62f, r * .30f, r * .36f, 5, a, .10f, wag, d.fl & TailTip ? b : 0); break;
        case TLong: chain(t0, {-1, wag, .2f}, L * .70f, r * .22f, r * .16f, 6, a, .16f, wag, d.fl & TailTip ? c : 0); break;
        case TThick: chain({t0.x + r * .2f, 0, z}, {-1, wag, -.12f}, L * .85f, r * .72f, px * .6f, 6, a, -.02f, wag * 1.6f); break;
        case TCurl: {
            vec3 p = t0;
            for (int i = 1; i <= 7; i++) {
                f32 t = (f32)i * .95f;
                vec3 e{t0.x - r * .22f - std::sin(t) * r * .18f, (f32)i * r * .04f, t0.z + (1 - std::cos(t)) * r * .20f};
                f.beam(p, e, tmax(px * .55f, r * .08f), a);
                p = e;
            }
        } break;
        case TTuft:
            chain(t0, {-1, wag, -.6f}, L * .55f, px * .8f, px * .7f, 5, a, -.16f, wag);
            {
                vec3 e{t0.x - L * .33f, wag * .3f, t0.z - L * .40f};
                f.ell(e.x, e.y, e.z, r * .20f, r * .18f, r * .28f, c);
            }
            break;
        case THorse: chain(t0, {-1, wag, .1f}, L * .55f, r * .24f, r * .20f, 6, m(d.fl & ScaleMane ? d.c1 : d.c2, Pat::Fur), -.34f, wag); break;
        default: break;
    }
}

// kind: 0 普通 1 猛禽 2 ふくろう 3 ペンギン 4 オウム
void B::bird(f32 s, u32 bodyC, Pat p, u32 b2, u32 belly, u32 beakC, u32 legC, f32 neck, f32 beakL, f32 legL, u32 crest, int kind) {
    M a = m(bodyC, p, b2), b = m(belly, Pat::Feather), bk = m(beakC, Pat::Plain, 0, 1, .2f), lg = m(legC);
    bool fly = kind == 1 || kind == 4 || kind == 0;
    f32 lift = fly && neck < .05f ? s * 1.6f : 0;  // 飛ぶ鳥は地面から離す
    if (neck < 0) lift = s * 1.9f;
    f32 z = legL + s * .9f + lift + up, hx = s * .75f + atk * s * .5f, hz = z + s * .75f + tmax(0.f, neck) - atk * s * .3f;
    if (kind == 3) {  // 直立
        z = s * 1.35f;
        f.ell(0, 0, z, s * .78f, s * .82f, s * 1.35f, a);
        f.ell(s * .30f, 0, z - s * .1f, s * .62f, s * .66f, s * 1.15f, b);
        hz = z + s * 1.45f;
        hx = s * .08f + atk * s * .3f;
        f.ell(hx, 0, hz, s * .62f, s * .60f, s * .58f, a);
        for (f32 q : {-1.f, 1.f}) {
            f.ell(hx + s * .30f, q * s * .34f, hz - s * .12f, s * .34f, s * .26f, s * .30f, m(crest));
            f.beam({0, q * s * .74f, z + s * .7f}, {s * .1f * sw, q * s * (1.10f + atk * .5f), z - s * .45f + atk * s * .6f}, s * .22f, a, s * .12f);
            f.ell(s * .28f + q * sw * s * .22f, q * s * .36f, s * .10f, s * .42f, s * .28f, s * .14f, lg);
        }
        f.beam({hx + s * .45f, 0, hz - s * .08f}, {hx + s * 1.05f, 0, hz - s * .14f}, s * .18f, bk, px * .45f);
        eyes({hx, 0, hz}, {s * .64f, s * .62f, s * .60f}, .72f, .24f);
        return;
    }
    f.ell(0, 0, z, s * 1.05f, s * .76f, s * .80f, a);
    f.ell(s * .28f, 0, z - s * .20f, s * .75f, s * .62f, s * .62f, b);
    if (neck > .02f) f.beam({s * .6f, 0, z + s * .3f}, {hx, 0, hz}, s * .42f, a, s * .36f);
    f32 hr = kind == 2 ? s * .74f : s * .54f;
    f.ell(hx, 0, hz, hr, hr * (kind == 2 ? 1.05f : .92f), hr * .95f, kind == 1 ? m(crest, Pat::Feather) : a);
    if (kind == 2) {
        M disc = m(crest, Pat::Feather);
        for (f32 q : {-1.f, 1.f}) {
            f.ell(hx + hr * .62f, q * hr * .42f, hz + hr * .08f, hr * .40f, hr * .42f, hr * .46f, disc);
            f.beam({hx, q * hr * .6f, hz + hr * .6f}, {hx, q * hr * .85f, hz + hr * 1.35f}, hr * .22f, a, px * .4f);
        }
    }
    f.beam({hx + hr * .7f, 0, hz - hr * .05f}, {hx + hr * .8f + beakL, 0, hz - hr * .15f - (kind == 1 || kind == 4 ? beakL * .4f : 0)},
        s * (kind == 4 ? .26f : .20f), bk, px * .5f);
    eyes({hx, 0, hz}, {hr * 1.04f, hr * .96f, hr}, kind == 2 ? .48f : .84f, .20f, kind == 2 ? 0xf0b020 : 0x1c1a20, kind == 2 ? 1.5f : 1.f);
    if (kind == 2) eyes({hx + px * .8f, 0, hz}, {hr * 1.04f, hr * .96f, hr}, .48f, .20f, 0x1c1a20, .7f);
    if (crest && kind == 0)
        for (int i = 0; i < 3; i++) f.ell(hx - s * .1f + (f32)i * s * .18f, 0, hz + hr * 1.0f, s * .13f, s * .10f, s * .22f, m(crest));
    if (kind == 4)
        for (int i = 0; i < 3; i++)
            f.beam({hx - hr * .2f, 0, hz + hr * .7f}, {hx - hr * (.6f + (f32)i * .3f), 0, hz + hr * (1.7f - (f32)i * .3f)}, s * .10f,
                m(crest, Pat::Feather), px * .4f);
    if (lift > 0) {  // 羽ばたき
        constexpr f32 F[6] = {.55f, .05f, -.35f, .10f, .75f, -.45f};
        wing({s * .35f, 0, z + s * .35f}, s * 2.35f, s * .95f, F[fr], a, m(b2 ? b2 : bodyC, Pat::Feather));
    } else
        for (f32 q : {-1.f, 1.f})
            f.ell(-s * .12f, q * s * .68f, z + s * .05f + atk * s * .3f, s * .78f, s * .22f, s * .48f, m(b2 ? b2 : bodyC, Pat::Feather));
    chain({-s * .8f, 0, z + s * .15f}, {-1, 0, kind == 0 && crest ? .8f : .12f}, s * (kind == 4 ? 1.9f : 1.0f), s * .36f, s * .22f, 3,
        kind == 1 ? m(crest, Pat::Feather) : (kind == 4 ? m(b2, Pat::Feather) : a), 0);
    if (lift > 0)
        for (f32 q : {-1.f, 1.f}) f.beam({-s * .1f, q * s * .25f, z - s * .6f}, {-s * .4f + atk * s * .8f, q * s * .28f, z - s * .95f}, px * .7f, lg);
    else
        for (f32 q : {-1.f, 1.f}) {
            f32 x = q * sw * legL * .5f;
            f.beam({0, q * s * .32f, z - s * .6f}, {x, q * s * .32f, px}, tmax(px * .55f, s * .09f), lg);
            f.box(x - s * .1f, q * s * .32f - s * .16f, 0, x + s * .32f, q * s * .32f + s * .16f, tmax(px, s * .10f), lg);
        }
}

const QD* quadDef(Beast b) {
    static QD t[BEASTS];
    static bool ok = [] {
        auto S = [](Beast k, QD q) { t[(int)k] = q; };
        //                    len   rad   leg   lw    neck  nup  hr    sn    sw
        S(Beast::Rabbit,
            {.17f, .095f, .055f, .028f, .01f, .6f, .080f, .020f, .036f, 0xbb9468, Pat::Fur, 0, 0xf4ece0, 0x8a6a4a, ELong, 0xbb9468, TPuff, HNone,
                Belly | Muzzle});
        S(Beast::Deer,
            {.50f, .150f, .36f, .038f, .20f, .78f, .092f, .085f, .042f, 0xb67a44, Pat::Spots, 0xf4e6cc, 0xf6ecd8, 0x3e2e22, ETuft, 0xb67a44, TShort,
                HAntler, Belly | Muzzle});
        S(Beast::Boar,
            {.46f, .175f, .15f, .042f, .02f, .1f, .130f, .120f, .062f, 0x5e4838, Pat::Fur, 0, 0x7a604a, 0x2a2220, EPoint, 0x4a382c, TThin, HTusk,
                PigNose});
        S(Beast::Sheep,
            {.40f, .160f, .17f, .036f, .04f, .5f, .092f, .060f, .046f, 0x4e443e, Pat::Fur, 0, 0xf2ece0, 0x2a2422, EFlop, 0x4e443e, TNone, HRam,
                Wool});
        S(Beast::Cow,
            {.66f, .225f, .28f, .055f, .08f, .42f, .130f, .110f, .078f, 0xf4f0ea, Pat::Spots, 0x3a2e2a, 0xf0c0b0, 0x3a322e, EFlop, 0x4a3c36, TTuft,
                HBull, Udder | Muzzle, 2.6f});
        S(Beast::Horse,
            {.66f, .195f, .42f, .046f, .28f, .66f, .100f, .160f, .062f, 0x8a5430, Pat::Fur, 0, 0xf0e6d8, 0x2a1e18, EPoint, 0x8a5430, THorse, HNone,
                HorseMane | Socks});
        S(Beast::Goat,
            {.40f, .140f, .22f, .034f, .12f, .62f, .088f, .070f, .042f, 0xe8e0d2, Pat::Fur, 0, 0xc8b89c, 0x4a4038, EFlop, 0xd8ccb8, TShort, HGoat,
                Beard});
        S(Beast::Elephant,
            {.95f, .400f, .46f, .125f, .06f, .35f, .270f, 0, 0, 0x8e9298, Pat::Hide, 0x5f646c, 0xa8acb2, 0xd8d0c4, EBig, 0x9a9ea6, TTuft, HTusk,
                Trunk});
        S(Beast::Capybara,
            {.38f, .150f, .09f, .036f, .02f, .25f, .105f, .080f, .066f, 0x9a6a40, Pat::Fur, 0, 0xb08458, 0x3e2e22, ERound, 0x7a5232, TNone, HNone,
                Muzzle});
        S(Beast::Camel,
            {.70f, .210f, .50f, .052f, .34f, .62f, .105f, .110f, .056f, 0xd2a566, Pat::Fur, 0, 0xb98a50, 0x6a4c30, ERound, 0xc09258, TTuft, HNone,
                Hump | Collar});
        S(Beast::Panda,
            {.46f, .220f, .13f, .075f, .02f, .5f, .170f, .050f, .066f, 0xf6f4f0, Pat::Fur, 0, 0x26242a, 0x26242a, ERound, 0x26242a, TShort, HNone,
                Mask | EyePatch});
        S(Beast::Pig,
            {.42f, .170f, .11f, .042f, .01f, .1f, .125f, .055f, .056f, 0xf2aea6, Pat::Skin, 0xd88a84, 0xf8c8c0, 0xb06a64, EFlop, 0xe89a92, TCurl,
                HNone, PigNose});
        S(Beast::Giraffe,
            {.62f, .215f, .66f, .052f, .78f, .80f, .105f, .130f, .056f, 0xf0c878, Pat::Spots, 0xa8642e, 0xf6e2b8, 0x5a3c22, ETuft, 0xe0b868, TTuft,
                HGiraffe, Muzzle, 1.8f});
        S(Beast::Zebra,
            {.60f, .185f, .38f, .044f, .24f, .64f, .098f, .140f, .058f, 0xf6f4f0, Pat::Tiger, 0x26242a, 0x26242a, 0x26242a, EPoint, 0xf6f4f0, TTuft,
                HNone, HorseMane | Muzzle});
        S(Beast::Rhino,
            {.86f, .320f, .28f, .095f, .06f, .08f, .185f, .180f, .120f, 0x84868a, Pat::Hide, 0x55585e, 0x9a9ca0, 0x4a4a50, EPoint, 0x74767a, TThin,
                HRhino, 0});
        S(Beast::Wolf,
            {.52f, .150f, .27f, .040f, .10f, .52f, .108f, .120f, .046f, 0x7c828c, Pat::Fur, 0, 0xdcdfe4, 0x3a3e46, EPoint, 0x5c626c, TBushy, HNone,
                Belly | Muzzle | Socks | TailTip});
        S(Beast::Fox,
            {.40f, .112f, .18f, .030f, .06f, .5f, .092f, .095f, .034f, 0xe0772c, Pat::Fur, 0, 0xfaf4ea, 0x2e2220, EPoint, 0x3a2420, TBushy, HNone,
                Belly | Muzzle | TailTip | Cheeks});
        S(Beast::Bear,
            {.62f, .265f, .22f, .080f, .04f, .4f, .165f, .110f, .078f, 0x74492a, Pat::Fur, 0, 0xb98a5c, 0x2e211a, ERound, 0x5c3820, TShort, HNone,
                Muzzle});
        S(Beast::Lion,
            {.62f, .185f, .28f, .054f, .08f, .5f, .130f, .085f, .070f, 0xdba558, Pat::Fur, 0, 0xf4dcb0, 0x8c4a1e, ERound, 0xdba558, TTuft, HNone,
                LionMane | Muzzle | Whisker});
        S(Beast::Croc,
            {.80f, .155f, .07f, .045f, .04f, .02f, .120f, .300f, .078f, 0x5b7a40, Pat::Scale, 0x35502a, 0xc8c890, 0x2e4022, ENone, 0, TThick, HNone,
                Belly});
        S(Beast::Tiger,
            {.66f, .185f, .26f, .058f, .06f, .48f, .135f, .080f, .070f, 0xec8a30, Pat::Tiger, 0x2a1e1a, 0xfaf4ea, 0x2a1e1a, ERound, 0xec8a30, TLong,
                HNone, Belly | Muzzle | TailTip | Whisker | Cheeks});
        S(Beast::Hyena,
            {.50f, .155f, .25f, .042f, .12f, .55f, .108f, .095f, .054f, 0xb09a72, Pat::Spots, 0x4a3c2c, 0x5a4a38, 0x2e2620, ERound, 0x5a4a38, TBushy,
                HNone, Muzzle | Socks | HorseMane, .7f});
        S(Beast::Cat,
            {.26f, .075f, .11f, .021f, .04f, .55f, .078f, .022f, .030f, 0xe8a452, Pat::Tiger, 0xb06a28, 0xfaf4ea, 0xc88040, EPoint, 0xe8a452, TLong,
                HNone, Belly | Muzzle | Whisker, .5f});
        S(Beast::Dog,
            {.36f, .100f, .16f, .029f, .06f, .55f, .090f, .070f, .040f, 0xc8904e, Pat::Fur, 0, 0xfaf4ea, 0x3a2a20, EFlop, 0x8a5a30, TBushy, HNone,
                Belly | Muzzle | Socks | Collar});
        S(Beast::Unicorn,
            {.66f, .195f, .42f, .046f, .28f, .66f, .100f, .160f, .062f, 0xf8f6fc, Pat::Fur, 0, 0xc8a0f0, 0xb888e8, EPoint, 0xf8f6fc, THorse, HUnicorn,
                HorseMane | GlowHoof});
        S(Beast::Griffin,
            {.70f, .200f, .32f, .055f, .20f, .62f, .125f, .060f, .058f, 0xc8955a, Pat::Fur, 0, 0xf4f0e6, 0x5a4028, EPoint, 0xf4f0e6, TTuft, HNone,
                Beak | Wings});
        S(Beast::Kirin,
            {.72f, .200f, .42f, .050f, .30f, .68f, .112f, .150f, .064f, 0x3fae9c, Pat::Scale, 0x1f6a68, 0xffc860, 0xf0b040, EPoint, 0x3fae9c, THorse,
                HKirin, ScaleMane | GlowHoof | Beard});
        return true;
    }();
    (void)ok;
    return t[(int)b].len > 0 ? &t[(int)b] : nullptr;
}

// 人型の魔物。s = 身長
struct HD {
    f32 h, sh, bulk, limb, hr;
};
void humanoid(B& b, const HD& d, M sk, M top, M low, vec3& hd, vec3& hL, vec3& hR, bool legs = true) {
    f32 leg = d.h * .40f, tor = d.h * .34f, st = d.h * .13f * b.sw;
    Fig& f = b.f;
    if (legs)
        for (f32 q : {-1.f, 1.f}) {
            vec3 ft{q * st, q * d.sh * .45f, d.limb * .8f}, h0{0, q * d.sh * .42f, leg};
            vec3 k = lerp(h0, ft, .5f) + vec3{d.limb * .8f, 0, 0};
            f.beam(h0, k, d.limb * 1.2f, low, d.limb);
            f.beam(k, ft, d.limb, low, d.limb * .9f);
            f.ell(ft.x + d.limb * .5f, ft.y, d.limb * .6f, d.limb * 1.6f, d.limb * 1.15f, d.limb * .8f, sk);
        }
    f32 ln = b.atk * d.h * .08f - b.wind * d.h * .04f;
    f.barrel(ln * .5f, 0, leg - d.limb, leg + tor, d.bulk * .95f, d.sh * .66f, d.bulk * 1.05f, d.sh, top);
    for (f32 q : {-1.f, 1.f}) {
        vec3 s0{ln, q * d.sh, leg + tor * .92f}, ha{ln - q * st * .9f + d.limb * .5f, q * (d.sh + d.limb * 1.1f), leg + tor * .92f - d.h * .34f};
        if (b.wind > 0) ha = {ln - d.limb, q * (d.sh + d.limb), leg + tor + d.h * .24f};
        if (b.atk > 0) ha = {ln + d.h * .32f, q * d.sh * .7f, leg + tor * .62f};
        vec3 el = lerp(s0, ha, .5f) + vec3{-d.limb * .5f, q * d.limb * .6f, 0};
        f.beam(s0, el, d.limb * 1.05f, top, d.limb * .95f);
        f.beam(el, ha, d.limb * .95f, sk, d.limb * .85f);
        f.ell(ha.x, ha.y, ha.z, d.limb * 1.15f, d.limb * 1.1f, d.limb * 1.15f, sk);
        (q < 0 ? hL : hR) = ha;
    }
    hd = {ln * 1.4f + d.bulk * .15f, 0, leg + tor + d.hr * .95f};
    f.ell(hd.x, 0, hd.z, d.hr, d.hr * .94f, d.hr * .98f, sk);
}

void special(B& b, Beast k) {
    Fig& f = b.f;
    const f32 px = b.px;
    const int fr = b.fr;
    const f32 sw = b.sw, atk = b.atk, wind = b.wind;
    const f32 T = (f32)fr / 4.f * TAU;
    vec3 hd, hL, hR;
    switch (k) {
        case Beast::Chicken:
            b.bird(.115f, 0xfaf6ee, Pat::Feather, 0xe8dcc8, 0xfffaf0, 0xf0a030, 0xe8a040, .07f, .045f, .07f, 0xd8342c, 0);
            f.ell(.13f, 0, .24f, .02f, .02f, .03f, b.m(0xd8342c));
            break;
        case Beast::Duck:
            b.bird(.110f, 0x8a6a4a, Pat::Feather, 0x5a6a8a, 0xe8dcc8, 0xf0b030, 0xf09030, .08f, .075f, .035f, 0, 0);
            f.ell(.095f, 0, .275f, .055f, .052f, .050f, b.m(0x2a7a4a, Pat::Feather, 0, 1, .4f));
            b.eyes({.095f, 0, .275f}, {.058f, .054f, .053f});
            break;
        case Beast::Eagle: b.bird(.135f, 0x5a4028, Pat::Feather, 0x3e2c1c, 0x6a4c30, 0xf0b030, 0xf0b030, -1, .07f, 0, 0xf8f4ec, 1); break;
        case Beast::Crow: b.bird(.100f, 0x2a2a34, Pat::Feather, 0x1c1c24, 0x32323e, 0x3a3a3e, 0x3a3a3e, -1, .07f, 0, 0x2a2a34, 1); break;
        case Beast::Owl: b.bird(.120f, 0x8a6a48, Pat::Feather, 0x5e4630, 0xe8d8b8, 0x3e342c, 0xd0a040, -1, .02f, 0, 0xf0e4cc, 2); break;
        case Beast::Parrot: b.bird(.100f, 0xe03a30, Pat::Feather, 0x2a6ad8, 0xf0b030, 0x2e2a28, 0x5a5048, -1, .045f, 0, 0xf0c030, 4); break;
        case Beast::Penguin: b.bird(.125f, 0x2a3040, Pat::Feather, 0, 0xfafafa, 0xf0a030, 0xf0a030, 0, 0, 0, 0xf6c84a, 3); break;
        case Beast::Phoenix: {
            M a = b.m(0xff8a2a, Pat::Feather, 0xd8341c, 1, 0, CODE_EMIS | 3), y = b.glow(0xffe07a, 2),
              r = b.m(0xd8341c, Pat::Feather, 0xff8a2a, 1, 0, CODE_EMIS | 5);
            f32 z = 1.75f + (fr & 1 ? .06f : 0);
            constexpr f32 F[6] = {.55f, .15f, -.22f, .20f, .80f, -.30f};
            f.ell(0, 0, z, .62f, .40f, .46f, a);
            f.ell(.18f, 0, z - .08f, .46f, .34f, .36f, y);
            b.wing({.30f, 0, z + .18f}, 2.35f, .95f, F[fr], a, r);
            b.wing({.36f, 0, z + .22f}, 1.5f, .45f, F[fr] * .95f, y, a);
            f.beam({.4f, 0, z + .2f}, {.72f + atk * .3f, 0, z + .75f - atk * .3f}, .22f, a, .17f);
            vec3 h{.80f + atk * .35f, 0, z + .88f - atk * .35f};
            f.ell(h.x, 0, h.z, .24f, .20f, .21f, a);
            f.beam({h.x + .18f, 0, h.z - .02f}, {h.x + .48f, 0, h.z - .12f}, .085f, b.m(0x5a3a20), px * .5f);
            b.eyes(h, {.25f, .21f, .22f}, .8f, .2f, 0xffffff, 1.4f, true);
            for (int i = 0; i < 4; i++)
                f.beam({h.x - .05f, 0, h.z + .15f}, {h.x - .35f - (f32)i * .09f, ((f32)i - 1.5f) * .10f, h.z + .62f - (f32)i * .08f}, .05f,
                    i & 1 ? y : r, px * .6f);
            for (int i = 0; i < 5; i++) {
                f32 q = ((f32)i - 2) * .22f;
                b.chain({-.45f, q * .4f, z + .05f}, {-1, q, -.20f}, 1.7f - std::fabs(q), .12f, .09f, 6, i & 1 ? r : a, -.05f,
                    std::sin(T + (f32)i) * .05f, y);
            }
            if (atk > 0)
                for (int i = 0; i < 6; i++)
                    f.ell(h.x + .55f + (f32)i * .14f, 0, h.z - .15f - (f32)i * .05f, .08f + (f32)i * .025f, .08f + (f32)i * .025f,
                        .08f + (f32)i * .025f, i & 1 ? y : r);
        } break;
        case Beast::Frog: {
            f32 j = fr == 1 || fr == 3 ? .06f : (atk > 0 ? .05f : 0);
            M a = b.m(0x6ab03c, Pat::Spots, 0x3f7a26, .5f, .4f), y = b.m(0xf0eaa8);
            f.ell(0, 0, .085f + j, .125f, .100f, .075f, a);
            f.ell(.03f, 0, .06f + j, .10f, .085f, .05f, y);
            for (f32 q : {-1.f, 1.f}) {
                f.ell(.06f, q * .055f, .155f + j, .032f, .030f, .032f, a);
                f.ell(-.06f, q * .10f, .05f + j * .5f, .085f, .035f, .042f, a);
                f.beam({-.08f, q * .11f, .03f}, {.0f - j, q * .15f, .015f}, .020f, a);
                f.beam({.07f, q * .07f, .06f + j}, {.11f, q * .10f, .015f}, .017f, a);
            }
            b.eyes({.065f, 0, .155f + j}, {.03f, .075f, .03f}, .95f, .1f);
            if (atk > 0) f.beam({.12f, 0, .08f}, {.42f, 0, .10f}, .012f, b.m(0xe86a7a));
        } break;
        case Beast::Turtle: {
            M sh = b.m(0x5f7a3a, Pat::HexPanel, 0x34481f, .5f, .3f), a = b.m(0x9aa85a, Pat::Scale, 0x6a7a3a), e = b.m(0xd8c890);
            f.ell(0, 0, .10f, .20f, .16f, .035f, e);
            f.fill({-.2f, -.17f, .10f}, {.2f, .17f, .26f},
                [&](vec3 q) { return sq(q.x / .20f) + sq(q.y / .165f) + sq((q.z - .10f) / .135f) < 1 && q.z > .10f ? (int)sh : -1; });
            f.ell(.24f + atk * .05f, 0, .13f, .062f, .05f, .05f, a);
            b.eyes({.24f + atk * .05f, 0, .13f}, {.065f, .053f, .053f});
            for (int i = 0; i < 4; i++) {
                f32 q = i & 1 ? 1.f : -1.f, s = i < 2 ? 1.f : -1.f;
                f.beam({s * .13f, q * .11f, .08f}, {s * .18f + ((i == 0 || i == 3) ? sw : -sw) * .03f, q * .16f, .025f}, .034f, a);
            }
        } break;
        case Beast::Crab: {
            M a = b.m(0xe05a3a, Pat::Shellrib, 0xb03a22, .6f, .4f), l = b.m(0xf2a080);
            f.ell(0, 0, .10f, .10f, .15f, .062f, a);
            f.ell(0, 0, .075f, .09f, .13f, .04f, l);
            for (f32 q : {-1.f, 1.f}) {
                for (int i = 0; i < 3; i++) {
                    f32 x = ((f32)i - 1) * .06f - .02f;
                    vec3 kn{x, q * .20f, .12f + ((i + fr) & 1 ? .02f : 0)};
                    f.beam({x, q * .12f, .09f}, kn, .014f, a);
                    f.beam(kn, {x, q * .25f, .01f}, .012f, a);
                }
                f32 o = atk * .06f + wind * .03f;
                f.beam({.06f, q * .12f, .10f}, {.13f + o, q * .19f, .14f + o}, .022f, a);
                f.ell(.17f + o, q * .18f, .16f + o, .055f, .042f, .042f, a);
                f.box(.18f + o, q * .18f - .008f, .15f + o, .25f + o, q * .18f + .008f, .18f + o, 0);
                f.beam({.07f, q * .05f, .14f}, {.09f, q * .055f, .20f}, .010f, a);
                f.ell(.09f, q * .055f, .21f, .016f, .016f, .016f, b.eyeM());
            }
        } break;
        case Beast::Seal: {
            M a = b.m(0x7a8494, Pat::Spots, 0x565f70, .7f, .5f), y = b.m(0xd0d6de, Pat::Hide);
            b.chain({.12f, 0, .15f + b.up}, {-1, 0, -.12f}, .62f, .150f, .05f, 5, a, .02f, sw * .06f);
            f.ell(.18f, 0, .20f, .15f, .13f, .15f, a);
            f.ell(.22f, 0, .16f, .12f, .11f, .10f, y);
            f.ell(.25f + atk * .07f, 0, .33f, .10f, .088f, .088f, a);
            f.ell(.33f + atk * .07f, 0, .30f, .05f, .055f, .04f, y);
            f.ell(.38f + atk * .07f, 0, .315f, .016f, .018f, .014f, b.eyeM());
            b.eyes({.25f + atk * .07f, 0, .33f}, {.105f, .092f, .092f}, .75f, .25f);
            for (f32 q : {-1.f, 1.f}) {
                f.beam({.12f, q * .11f, .10f}, {.14f + sw * q * .04f, q * .25f, .02f}, .036f, a, .024f);
                f.beam({-.42f, q * .02f, .05f}, {-.56f, q * .11f, .03f}, .032f, a, .02f);
            }
        } break;
        case Beast::Butterfly: {
            constexpr f32 F[6] = {.9f, .3f, -.2f, .4f, .9f, -.2f};
            f32 z = .42f + (fr & 1 ? .03f : 0);
            M a = b.m(0x4a8af0, Pat::Plain, 0, 1, .2f), e = b.m(0x26243a), y = b.m(0xf7e070);
            f.beam({-.05f, 0, z}, {.06f, 0, z + .01f}, .012f, e);
            for (f32 q : {-1.f, 1.f}) {
                f.fill({-.13f, q > 0 ? 0 : -.18f, z - .1f}, {.14f, q > 0 ? .18f : 0, z + .2f}, [&](vec3 p) {
                    f32 y2 = std::fabs(p.y), zz = z + y2 * F[fr];
                    if (std::fabs(p.z - zz) > px * .75f) return -1;
                    f32 u = std::hypot((p.x - .045f) / .075f, (y2 - .085f) / .085f), l = std::hypot((p.x + .055f) / .055f, (y2 - .065f) / .062f);
                    if (u > 1 && l > 1) return -1;
                    f32 k2 = tmin(u, l);
                    return k2 > .74f ? (int)e : (k2 < .34f ? (int)y : (int)a);
                });
                f.beam({.06f, 0, z}, {.12f, q * .035f, z + .05f}, px * .4f, e);
            }
        } break;
        case Beast::Bee: {
            f32 z = .40f + (fr & 1 ? .025f : 0);
            M a = b.m(0xf6c02c, Pat::Fur), k2 = b.m(0x2a2420, Pat::Fur), w = b.m(0xe8f4fa, Pat::Plain, 0, 1, .7f);
            for (int i = 0; i < 6; i++) {
                f32 x = .05f - (f32)i * .024f;
                f.ell(x, 0, z, .022f, .058f - std::fabs((f32)i - 2.5f) * .007f, .054f - std::fabs((f32)i - 2.5f) * .007f, i & 1 ? k2 : a);
            }
            f.ell(.075f, 0, z, .034f, .038f, .036f, k2);
            f.beam({-.09f, 0, z}, {-.13f - atk * .04f, 0, z - .02f}, .010f, k2, px * .3f);
            for (f32 q : {-1.f, 1.f}) f.ell(-.01f, q * .075f, z + .055f + (fr & 1 ? .02f : -.005f), .034f, .055f, px * .8f, w);
        } break;
        case Beast::Monkey: {
            M a = b.m(0x7a5232, Pat::Fur), s = b.m(0xe8bc92);
            humanoid(b, {.62f, .095f, .075f, .032f, .100f}, a, a, a, hd, hL, hR);
            f.ell(hd.x + .045f, 0, hd.z - .015f, .066f, .072f, .066f, s);
            for (f32 q : {-1.f, 1.f}) f.ell(hd.x, q * .100f, hd.z + .01f, .022f, .030f, .034f, s);
            f.ell(hd.x + .095f, 0, hd.z - .035f, .030f, .042f, .030f, s);
            b.eyes(hd, {.108f, .097f, .10f}, .42f, .18f);
            b.chain({-.06f, 0, .27f}, {-1, 0, .2f}, .42f, .020f, .016f, 7, a, .42f);
            f.ell(hR.x, hR.y, hR.z, .036f, .034f, .036f, s);
            f.ell(hL.x, hL.y, hL.z, .036f, .034f, .036f, s);
        } break;
        case Beast::Snake: {
            M a = b.m(0x6a9a3a, Pat::Scale, 0x3a5a1e, .8f, .3f), a2 = b.m(0xc8b040, Pat::Scale), be = b.m(0xe8e0a8);
            vec3 p{.18f, 0, .05f};
            for (int i = 0; i < 16; i++) {
                f32 u = (f32)i / 15.f;
                vec3 e{.16f - u * .62f, std::sin(u * 9.5f + T) * .085f * (1 - u * .4f), .042f};
                f.beam(p, e, .046f * (1.05f - u * .80f), i % 3 == 1 ? a2 : a);
                p = e;
            }
            vec3 h{.24f + atk * .16f, 0, atk > 0 ? .13f : .19f};
            f.beam({.16f, 0, .05f}, h, .044f, a);
            f.ell(h.x + .03f, 0, h.z, .062f, .050f, .038f, a);
            f.ell(h.x + .045f, 0, h.z - .02f, .05f, .042f, .022f, be);
            b.eyes({h.x + .03f, 0, h.z}, {.064f, .052f, .042f}, .8f, .4f, 0xe0b020);
            f.beam({h.x + .09f, 0, h.z - .01f}, {h.x + .15f + atk * .05f, 0, h.z}, px * .4f, b.m(0xd8343c));
        } break;
        case Beast::Fish: {
            f32 z = .10f;
            M a = b.m(0xf08a3a, Pat::Scale, 0xd05a1a, .6f, .5f), w = b.m(0xfaf6ee), e = b.m(0x2a2626);
            f.ell(0, 0, z, .125f, .050f, .068f, a);
            f.ell(.02f, 0, z - .02f, .10f, .044f, .045f, w);
            f.fill({-.22f, -.03f, z - .08f}, {-.09f, .03f, z + .10f}, [&](vec3 q) {
                f32 u = (-.09f - q.x) / .12f;
                return u > 0 && u < 1 && std::fabs(q.z - z) < .018f + u * .062f && std::fabs(q.y - std::sin(T) * u * .03f) < px * .7f
                        && std::fabs(q.z - z) > (u - .7f) * .1f
                    ? (int)a
                    : -1;
            });
            f.box(-.04f, -px * .6f, z + .05f, .05f, px * .6f, z + .10f, a);
            for (f32 q : {-1.f, 1.f}) f.beam({.03f, q * .045f, z - .01f}, {-.02f, q * .085f, z - .03f}, .014f, a);
            b.eyes({.02f, 0, z}, {.105f, .054f, .07f}, .5f, .25f);
            (void)e;
        } break;
        case Beast::Shark:
        case Beast::Dolphin:
        case Beast::Whale: {
            bool wh = k == Beast::Whale, dl = k == Beast::Dolphin;
            f32 s = wh ? 1.05f : (dl ? .42f : .52f);
            u32 c = wh ? 0x3f5a7e : (dl ? 0x6a8eb8 : 0x6a7884);
            M a = b.m(c, Pat::Hide, 0, 1, .5f), w = b.m(0xf0f4f6, wh ? Pat::Stripe : Pat::Hide, 0xb8c4cc, .3f, .4f);
            f32 z = s * (wh ? .30f : .26f) + (dl && (fr & 1) ? .05f : 0);
            f.ell(0, 0, z, s * .98f, s * (wh ? .36f : .24f), s * (wh ? .34f : .25f), a);
            f.ell(s * .08f, 0, z - s * .07f, s * .86f, s * (wh ? .33f : .21f), s * (wh ? .26f : .18f), w);
            b.chain({-s * .75f, 0, z + s * .02f}, {-1, std::sin(T) * .25f, .10f}, s * .55f, s * .15f, s * .05f, 4, a, .03f);
            vec3 t{-s * 1.30f, std::sin(T) * s * .12f, z + s * .10f};
            if (k == Beast::Shark) {
                f.fill({t.x - s * .22f, t.y - .04f, t.z - s * .22f}, {t.x + s * .12f, t.y + .04f, t.z + s * .34f}, [&](vec3 q) {
                    f32 u = (q.z - t.z) / (s * .32f);
                    return std::fabs(q.y - t.y) < px * .9f && u > -.6f && u < 1 && q.x < t.x + s * .06f - std::fabs(u) * s * .08f
                            && q.x > t.x - s * .06f - std::fabs(u) * s * .15f
                        ? (int)a
                        : -1;
                });
            } else
                for (f32 q : {-1.f, 1.f}) f.beam({t.x + s * .08f, t.y, t.z}, {t.x - s * .16f, t.y + q * s * .30f, t.z}, s * .07f, a, s * .03f);
            if (!wh)
                f.fill({-s * .25f, -.05f, z + s * .15f}, {s * .20f, .05f, z + s * .62f}, [&](vec3 q) {
                    f32 u = (q.z - z - s * .18f) / (s * .38f);
                    return u > -.2f && u < 1 && q.x < s * .16f - u * s * .30f && q.x > -s * .16f - u * s * .10f && std::fabs(q.y) < px * 1.1f ? (int)a
                                                                                                                                              : -1;
                });
            for (f32 q : {-1.f, 1.f})
                f.beam({s * .32f, q * s * .20f, z - s * .08f}, {s * .12f, q * s * (wh ? .62f : .48f), z - s * .15f}, s * .075f, a, s * .03f);
            if (dl) f.beam({s * .85f, 0, z - s * .02f}, {s * 1.18f, 0, z - s * .06f}, s * .075f, a, s * .05f);
            if (k == Beast::Shark) {
                M te = b.m(0xffffff), mo = b.m(0x8a2a30);
                f.box(s * .55f, -s * .17f, z - s * .14f, s * .98f, s * .17f, z - s * .14f + tmax(px, s * .05f) * (1 + atk), mo);
                for (int i = 0; i < 5; i++)
                    f.box(s * (.62f + (f32)i * .06f), -s * .18f, z - s * .10f, s * (.64f + (f32)i * .06f), s * .18f, z - s * .10f + px, te);
            }
            b.eyes({s * .35f, 0, z}, {s * .52f, s * (wh ? .34f : .22f), s * .22f}, .72f, .1f, 0x14161c, wh ? 1.4f : 1.f);
            if (wh && fr < 4) {
                M sp = b.m(0xd8f0fa, Pat::Plain, 0, 1, .6f);
                f32 hh = .25f + (f32)(fr & 1) * .12f;
                f.beam({s * .25f, 0, z + s * .30f}, {s * .25f, 0, z + s * .30f + hh}, .035f, sp, .06f);
                for (int i = 0; i < 6; i++) {
                    f32 an = (f32)i * TAU / 6;
                    f.ell(s * .25f + std::cos(an) * .15f, std::sin(an) * .15f, z + s * .30f + hh, .05f, .05f, .05f, sp);
                }
            }
        } break;
        case Beast::Jelly: {
            f32 z = .30f + (fr & 1 ? .03f : 0);
            M a = b.m(0xe8a0f0, Pat::Plain, 0, 1, .8f, CODE_EMIS | 4), i2 = b.glow(0xffe0ff, 2);
            f.fill({-.17f, -.17f, z}, {.17f, .17f, z + .2f}, [&](vec3 q) {
                f32 e = sq(q.x / .165f) + sq(q.y / .165f) + sq((q.z - z) / .16f);
                return e < 1 && q.z > z ? (e < .28f ? (int)i2 : (int)a) : -1;
            });
            for (int i = 0; i < 8; i++) {
                f32 an = (f32)i * TAU / 8;
                b.chain({std::cos(an) * .11f, std::sin(an) * .11f, z}, {std::cos(an) * .15f, std::sin(an) * .15f, -1}, .26f + (f32)(i & 1) * .06f,
                    .014f, .008f, 5, i & 1 ? i2 : a, 0, std::sin(T + (f32)i) * .22f);
            }
        } break;
        case Beast::Squid: {
            f32 z = .20f;
            M a = b.m(0xd86a5a, Pat::Spots, 0xa84038, .6f, .5f), w = b.m(0xf6dcd0);
            b.chain({.02f, 0, z}, {-1, 0, .12f}, .40f, .085f, .02f, 5, a, 0);
            for (f32 q : {-1.f, 1.f}) f.beam({-.26f, q * .02f, z + .05f}, {-.34f, q * .13f, z + .05f}, .05f, a, .02f);
            f.ell(.05f, 0, z, .085f, .080f, .075f, a);
            b.eyes({.05f, 0, z}, {.09f, .084f, .078f}, 1.1f, .1f, 0x1c1a20, 1.3f);
            for (int i = 0; i < 8; i++) {
                f32 an = ((f32)i / 7.f - .5f) * 2.2f;
                b.chain({.11f, std::sin(an) * .05f, z - .02f}, {1, std::sin(an) * .8f, -.25f}, .30f + atk * .12f, .020f, .009f, 5, i & 1 ? w : a,
                    .10f, std::sin(T + (f32)i) * .25f);
            }
        } break;
        case Beast::Slime: {
            f32 sq2 = fr == 1 ? .82f : (fr == 3 ? 1.16f : 1.f);
            if (wind > 0) sq2 = .70f;
            if (atk > 0) sq2 = 1.25f;
            M a = mkm(b.g, 0x6ad86a, Pat::Plain, 0, 0, 1, .95f), i2 = b.m(0xa8f0a0, Pat::Plain, 0, 1, .9f), co = b.glow(0xd8ffb0, 3);
            f32 rr = .23f / std::sqrt(sq2), hh = .30f * sq2;
            f.fill({-rr * 1.2f, -rr * 1.2f, 0}, {rr * 1.2f, rr * 1.2f, hh * 1.1f}, [&](vec3 q) {
                f32 u = q.z / hh, lim = rr * std::sqrt(tmax(0.f, 1 - std::pow(u, 2.6f))) * (1 + .06f * (1 - u));
                f32 e = std::hypot(q.x, q.y);
                return u < 1 && e < lim ? (e > lim * .80f && u > .55f && q.y > 0 ? (int)i2 : (int)a) : -1;
            });
            f.ell(-.08f, -.08f, hh * .82f, .05f, .05f, .035f, i2);
            f.ell(.05f, .1f, hh * .5f, .03f, .03f, .03f, co);
            b.eyes({0, 0, hh * .48f}, {rr * .94f, rr * .94f, hh * .5f}, .50f, .10f, 0x1c2a1c, 1.4f);
            f.box(rr * .8f, -.03f, hh * .30f, rr * 1.06f, .03f, hh * .30f + px, b.eyeM(0x2a5a2a));
        } break;
        case Beast::Skeleton: {
            M a = b.m(0xf0ead8, Pat::Noise, 0xb8ac90), k2 = b.m(0x26221e), r = b.glow(0xff6a4a, 1), sw2 = b.m(0xa8b0b8, Pat::Rust, 0x8a5a3a),
              wd = b.m(0x6a4a2c, Pat::PlankV);
            humanoid(b, {.98f, .125f, .040f, .024f, .125f}, a, k2, a, hd, hL, hR);
            f32 z0 = .98f * .40f;
            for (int i = 0; i < 5; i++)
                f.fill({-.10f, -.14f, z0 + .07f + (f32)i * .055f}, {.10f, .14f, z0 + .10f + (f32)i * .055f}, [&](vec3 q) {
                    f32 e = std::hypot(q.x / .072f, q.y / .115f);
                    return e < 1.1f && e > .72f ? (int)a : -1;
                });
            f.beam({0, 0, z0 - .02f}, {0, 0, z0 + .36f}, .026f, a);
            f.ell(0, 0, z0 - .01f, .06f, .09f, .04f, a);
            for (f32 q : {-1.f, 1.f}) {
                f.ell(hd.x + .088f, q * .050f, hd.z + .01f, .035f, .032f, .036f, k2);
                f.ell(hd.x + .11f, q * .050f, hd.z + .01f, .014f, .014f, .014f, r);
            }
            f.box(hd.x + .06f, -.055f, hd.z - .10f, hd.x + .13f, .055f, hd.z - .10f + px, k2);
            f.beam(hR, {hR.x + .30f, hR.y, hR.z + (atk > 0 ? .02f : .30f)}, .020f, sw2, .010f);
            f.barrel(hL.x + .03f, hL.y, hL.z - .10f, hL.z + .10f, .02f, .10f, .02f, .10f, wd);
        } break;
        case Beast::Zombie: {
            M a = b.m(0x8ab07a, Pat::Hide, 0x5a7a50), t = b.m(0x5a6a8a, Pat::Cloth, 0, 1, 0, CODE_DYE1 + 3), l = b.m(0x5a4a3a, Pat::Denim);
            humanoid(b, {.98f, .150f, .095f, .050f, .135f}, a, t, l, hd, hL, hR);
            if (fr < 4)
                for (f32 q : {-1.f, 1.f}) f.beam({.02f, q * .15f, .70f}, {.34f, q * .13f, .68f + q * sw * .03f}, .045f, a);
            b.eyes(hd, {.142f, .132f, .138f}, .42f, .1f, 0xf0e060, 1.1f);
            f.box(hd.x + .09f, -.05f, hd.z - .08f, hd.x + .15f, .05f, hd.z - .05f, b.m(0x5a2a2a));
            f.fill({hd.x - .15f, -.15f, hd.z + .03f}, {hd.x + .1f, .15f, hd.z + .16f}, [&](vec3 q) {
                return sq((q.x - hd.x) / .145f) + sq(q.y / .137f) + sq((q.z - hd.z) / .143f) < 1 && vnoise(q.x * 30, q.y * 30, 4) > .45f
                    ? (int)b.m(0x3a3228, Pat::Fur)
                    : -1;
            });
        } break;
        case Beast::Ghost: {
            f32 z = .28f + (fr & 1 ? .04f : 0);
            M a = b.m(0xe8f0ff, Pat::Cloth, 0xb0c0e8, 1, 0, CODE_EMIS | 6), k2 = b.m(0x2a2a4a);
            f.fill({-.2f, -.22f, z - .2f}, {.24f, .22f, z + .52f}, [&](vec3 q) {
                f32 u = (q.z - z) / .5f;
                f32 rr = u > .5f ? .175f * std::sqrt(tmax(0.f, 1 - sq((u - .5f) / .5f))) : .175f * (1.0f + (.5f - u) * .30f);
                f32 low = -.06f * (1 + std::sin(std::atan2(q.y, q.x) * 5 + T));
                return u > low * 3 && u < 1 && std::hypot(q.x + (.5f - u) * .06f, q.y) < rr ? (int)a : -1;
            });
            for (f32 q : {-1.f, 1.f}) {
                f.ell(.145f, q * .060f, z + .32f, .04f, .028f, .042f, k2);
                f.beam({.05f, q * .16f, z + .20f}, {.16f + atk * .18f, q * .22f, z + .18f + (wind + atk) * .12f}, .040f, a, .022f);
            }
            f.ell(.165f, 0, z + .21f, .03f, .026f, .02f + atk * .03f, k2);
        } break;
        case Beast::Imp: {
            M a = b.m(0xd8423a, Pat::Skin, 0x8a1e20), d = b.m(0x6a1a22), ho = b.m(0xf0e0c0);
            f32 fl = .16f + (fr & 1 ? .03f : 0);
            f.o.z = fl;
            humanoid(b, {.60f, .100f, .075f, .034f, .115f}, a, a, d, hd, hL, hR);
            constexpr f32 F[6] = {.7f, .2f, -.2f, .2f, .9f, -.1f};
            b.wing({-.06f, 0, .40f}, .42f, .20f, F[fr], d, a, false);
            for (f32 q : {-1.f, 1.f}) {
                f.beam({hd.x, q * .06f, hd.z + .08f}, {hd.x + .03f, q * .12f, hd.z + .21f}, .026f, ho, px * .4f);
                f.beam({hd.x - .01f, q * .10f, hd.z + .02f}, {hd.x - .04f, q * .19f, hd.z + .06f}, .026f, a, px * .4f);
            }
            b.eyes(hd, {.12f, .112f, .115f}, .45f, .12f, 0xffe060, 1.2f, true);
            f.box(hd.x + .07f, -.045f, hd.z - .055f, hd.x + .13f, .045f, hd.z - .055f + px, b.m(0xfff4e0));
            b.chain({-.06f, 0, .24f}, {-1, 0, -.1f}, .32f, .018f, .012f, 5, a, .25f);
            f.beam(hR, {hR.x + (atk > 0 ? .28f : .02f), hR.y, hR.z + (atk > 0 ? 0 : .30f)}, .012f, b.m(0x3a3036));
            if (atk > 0) f.ell(hL.x + .10f, hL.y, hL.z, .06f, .06f, .06f, b.glow(0xffa040));
            f.o.z = 0;
        } break;
        case Beast::Golem:
        case Beast::IceGolem: {
            bool ic = k == Beast::IceGolem;
            M a = b.m(ic ? 0xa8dcf4 : 0x8c8478, ic ? Pat::Ice : Pat::Rock, ic ? 0x5aa8d8 : 0x5a5248, 1, ic ? .8f : 0),
              d = b.m(ic ? 0x6ab4e0 : 0x6a6258, ic ? Pat::Ice : Pat::Rock), r = b.glow(ic ? 0xd8f8ff : 0xffb04a), ms = b.m(0x6a9a3c, Pat::Moss);
            humanoid(b, {1.55f, .32f, .22f, .115f, .16f}, a, a, d, hd, hL, hR);
            f.ell(.02f, 0, 1.02f, .27f, .40f, .24f, a);
            for (f32 q : {-1.f, 1.f}) {
                f.ell(0, q * .38f, 1.14f, .18f, .16f, .16f, d);
                f.ell((q < 0 ? hL : hR).x, (q < 0 ? hL : hR).y, (q < 0 ? hL : hR).z, .17f, .15f, .17f, d);
                if (ic)
                    for (int i = 0; i < 3; i++)
                        f.beam({-.05f, q * (.32f + (f32)i * .06f), 1.24f}, {-.10f, q * (.36f + (f32)i * .09f), 1.50f - (f32)i * .08f}, .045f, a,
                            px * .4f);
            }
            f.box(.20f, -.02f, .95f, .32f, .02f, 1.12f, r);
            f.box(.20f, -.07f, 1.01f, .31f, .07f, 1.05f, r);
            b.eyes(hd, {.168f, .16f, .165f}, .45f, .08f, ic ? 0xd8f8ff : 0xffb04a, 1.5f, true);
            if (!ic)
                for (int i = 0; i < 10; i++) f.ell(-.12f + b.g.rng.f() * .2f, (b.g.rng.f() - .5f) * .75f, 1.22f, .07f, .07f, .03f, ms);
        } break;
        case Beast::Spider: {
            M a = b.m(0x3a2e38, Pat::Fur, 0x1e161e), r = b.m(0xc83a3a), l = b.m(0x2a2028, Pat::Fur);
            f32 z = .17f + (fr & 1 ? .01f : 0);
            f.ell(-.15f, 0, z + .05f, .17f, .15f, .14f, a);
            f.ell(-.17f, 0, z + .17f, .06f, .05f, .03f, r);
            f.ell(.05f + atk * .05f, 0, z, .10f, .09f, .075f, a);
            for (f32 q : {-1.f, 1.f})
                for (int i = 0; i < 4; i++) {
                    f32 x0 = .10f - (f32)i * .055f, sp = .20f - (f32)i * .13f, ph = ((i + (q > 0)) & 1 ? sw : -sw) * .035f;
                    vec3 kn{x0 + sp * .6f + ph, q * .23f, z + .16f};
                    if (i == 0 && (wind + atk) > 0) kn = {x0 + .18f, q * .15f, z + .28f};
                    f.beam({x0, q * .06f, z}, kn, .022f, l);
                    f.beam(kn,
                        i == 0 && (wind + atk) > 0 ? vec3{x0 + .34f, q * .12f, z + .18f - atk * .1f} : vec3{x0 + sp * 1.1f + ph, q * .37f, .01f},
                        .017f, l, .010f);
                }
            b.eyes({.05f + atk * .05f, 0, z}, {.106f, .095f, .08f}, .35f, .25f, 0xff4a4a, 1, true);
            b.eyes({.05f + atk * .05f, 0, z}, {.106f, .095f, .08f}, .75f, .35f, 0xff4a4a, .8f, true);
            for (f32 q : {-1.f, 1.f})
                f.beam({.14f + atk * .05f, q * .03f, z - .03f}, {.17f + atk * .05f, q * .025f, z - .10f}, .014f, b.m(0xe8d8c0), px * .3f);
        } break;
        case Beast::Worm: {
            M a = b.m(0xc88a6a, Pat::Shellrib, 0x8a5240, .5f, .3f), t = b.m(0xf6eedc), d = b.m(0x5a1e22), di = b.m(0x7a5a3c, Pat::Sand);
            f32 hh = 1.05f + wind * .15f, bx = .12f + atk * .55f, bz = hh - atk * .55f;
            vec3 p{-.1f, 0, -.05f};
            for (int i = 1; i <= 8; i++) {
                f32 u = (f32)i / 8.f;
                vec3 e{-.1f + bx * u * u + std::sin(u * 4 + T) * .05f, std::sin(u * 3 + T) * .05f, bz * std::sin(u * PI * .5f)};
                f.beam(p, e, .19f - .02f * u, a);
                p = e;
            }
            f.ell(p.x + .06f, p.y, p.z + .02f, .19f, .19f, .19f, a);
            f.ell(p.x + .19f, p.y, p.z + .03f, .10f, .13f, .13f, d);
            for (int i = 0; i < 9; i++) {
                f32 an = (f32)i * TAU / 9;
                f.beam({p.x + .20f, p.y + std::cos(an) * .14f, p.z + .03f + std::sin(an) * .14f},
                    {p.x + .29f, p.y + std::cos(an) * .08f, p.z + .03f + std::sin(an) * .08f}, .020f, t, px * .3f);
            }
            for (int i = 0; i < 12; i++) {
                f32 an = (f32)i * TAU / 12;
                f.ell(-.1f + std::cos(an) * .27f, std::sin(an) * .27f, .02f, .09f, .09f, .06f, di);
            }
        } break;
        case Beast::Treant: {
            M a = b.m(0x6a4c30, Pat::Bark, 0x3e2c1c), lf = b.m(0x5a9a3a, Pat::Leaves, 0x2f6a22, 1, 0, CODE_LEAF + 8), gl = b.glow(0xd8ff7a);
            humanoid(b, {1.45f, .24f, .20f, .080f, .17f}, a, a, a, hd, hL, hR);
            f.barrel(.0f, 0, .5f, 1.15f, .20f, .22f, .22f, .26f, a);
            for (int i = 0; i < 5; i++) {
                f32 an = (f32)i * TAU / 5;
                f.beam({0, 0, .12f}, {std::cos(an) * .30f, std::sin(an) * .30f, .02f}, .055f, a, .02f);
            }
            for (int i = 0; i < 16; i++) {
                f32 an = (f32)i * 2.4f, e = std::sqrt((f32)i / 16.f) * .42f;
                f.ell(hd.x - .05f + std::cos(an) * e, std::sin(an) * e, hd.z + .28f - e * .35f, .17f, .17f, .14f, lf);
            }
            for (f32 q : {-1.f, 1.f}) {
                vec3 h = q < 0 ? hL : hR;
                for (int i = 0; i < 3; i++) f.beam(h, {h.x + .10f, h.y + ((f32)i - 1) * .06f, h.z - .10f}, .025f, a, px * .4f);
                f.ell(0, q * .30f, 1.12f, .11f, .11f, .09f, lf);
            }
            b.eyes(hd, {.178f, .168f, .172f}, .45f, -.05f, 0xd8ff7a, 1.5f, true);
            f.box(hd.x + .12f, -.06f, hd.z - .10f, hd.x + .19f, .06f, hd.z - .07f, b.m(0x26180e));
            (void)gl;
        } break;
        case Beast::Wisp: {
            f32 z = .48f + (fr & 1 ? .04f : 0);
            M a = b.glow(0xb8f8ff), o = b.m(0x5ac8f0, Pat::Plain, 0, 1, 0, CODE_EMIS | 3);
            f.ell(0, 0, z, .10f, .10f, .10f, a);
            for (int i = 0; i < 14; i++) {
                f32 an = (f32)i * 2.4f + T, u = (f32)i / 14.f;
                f.ell(std::cos(an) * (.13f + u * .05f), std::sin(an) * (.13f + u * .05f), z + (u - .5f) * .30f + atk * .1f, .022f, .022f, .030f,
                    i & 1 ? a : o);
            }
            b.chain({0, 0, z + .06f}, {-.3f, 0, 1}, .24f, .075f, .01f, 5, o, .1f, std::sin(T) * .3f);
            b.eyes({0, 0, z}, {.105f, .105f, .105f}, .45f, .1f, 0x1a4a6a, 1.2f);
        } break;
        case Beast::Lich: {
            M a = b.m(0xe8e4d0, Pat::Noise), r = b.m(0x3a2a56, Pat::Cloth, 0x1e1432), t = b.m(0xd8b04a, Pat::Metal, 0, 1, .5f), gl = b.glow(0x7affb0);
            f32 z = .10f + (fr & 1 ? .03f : 0);
            f.o.z = z;
            f.barrel(0, 0, .0f, .62f, .23f, .26f, .10f, .14f, r, .01f);
            f.barrel(0, 0, .58f, .84f, .11f, .15f, .13f, .21f, r);
            f.barrel(0, 0, .80f, .90f, .15f, .24f, .10f, .14f, t);
            hd = {.03f, 0, 1.00f};
            f.ell(hd.x, 0, hd.z, .125f, .115f, .125f, a);
            f.fill({-.2f, -.2f, .86f}, {.1f, .2f, 1.2f}, [&](vec3 q) {
                f32 e = std::sqrt(sq((q.x + .01f) / .16f) + sq(q.y / .155f) + sq((q.z - 1.0f) / .175f));
                return e < 1 && e > .74f && q.x < .08f ? (int)r : -1;
            });
            for (int i = 0; i < 5; i++) {
                f32 an = ((f32)i - 2) * .55f;
                f.beam({std::cos(an) * .10f, std::sin(an) * .12f, 1.11f}, {std::cos(an) * .12f, std::sin(an) * .15f, 1.25f}, .018f, t, px * .4f);
            }
            b.eyes(hd, {.132f, .122f, .132f}, .42f, .06f, 0x7affb0, 1.4f, true);
            f.box(hd.x + .08f, -.045f, hd.z - .085f, hd.x + .13f, .045f, hd.z - .085f + px, b.m(0x26202e));
            for (f32 q : {-1.f, 1.f}) {
                vec3 h{.10f + (atk + wind) * .15f, q * .30f, .64f + (atk + wind) * .25f};
                f.beam({0, q * .20f, .82f}, h, .055f, r, .065f);
                f.ell(h.x + .03f, h.y, h.z - .02f, .032f, .03f, .032f, a);
                if (q > 0) {
                    f.beam({h.x + .05f, h.y, h.z - .62f}, {h.x + .05f, h.y, h.z + .55f}, .018f, b.m(0x4a3a5a, Pat::PlankV));
                    f.ell(h.x + .05f, h.y, h.z + .62f, .070f, .070f, .075f, gl);
                } else if (atk > 0)
                    f.ell(h.x + .15f, h.y, h.z, .09f, .09f, .09f, gl);
            }
            f.o.z = 0;
        } break;
        case Beast::Seraph: {
            M a = b.m(0xf6dcc4, Pat::Skin), r = b.m(0xfaf8f4, Pat::Cloth, 0xd8dcec), t = b.m(0xf0c850, Pat::Metal, 0, 1, .6f),
              w = b.m(0xffffff, Pat::Feather, 0xc8d4ec), gl = b.glow(0xfff0a0);
            f32 z = .24f + (fr & 1 ? .03f : 0);
            f.o.z = z;
            constexpr f32 F[6] = {.60f, .30f, .0f, .30f, .85f, -.10f};
            b.wing({-.09f, 0, .74f}, .86f, .36f, F[fr], w, w);
            b.wing({-.10f, 0, .62f}, .60f, .28f, F[fr] - .5f, w, w);
            f.barrel(0, 0, 0, .56f, .17f, .19f, .09f, .11f, r, .01f);
            f.barrel(0, 0, .54f, .80f, .09f, .11f, .10f, .16f, r);
            f.barrel(0, 0, .52f, .57f, .10f, .125f, .10f, .125f, t);
            hd = {.01f, 0, .95f};
            f.ell(hd.x, 0, hd.z, .125f, .118f, .12f, a);
            f.fill({-.18f, -.17f, .62f}, {.12f, .17f, 1.12f}, [&](vec3 q) {
                f32 e = std::sqrt(sq((q.x + .01f) / .142f) + sq(q.y / .138f) + sq((q.z - .96f) / .142f));
                return (e < 1 && e > .8f && (q.x < .04f || q.z > 1.01f))
                        || (q.x < -.05f && q.z < .96f && std::hypot((q.x + .09f) / .05f, q.y / .11f) < 1)
                    ? (int)b.m(0xf4d878, Pat::Fur)
                    : -1;
            });
            b.eyes(hd, {.13f, .122f, .125f}, .42f, .02f, 0x3a7ad0);
            f.fill({-.16f, -.16f, 1.14f}, {.16f, .16f, 1.24f}, [&](vec3 q) {
                return std::fabs(std::hypot(q.x, q.y) - .12f) < tmax(.018f, px * .6f) && std::fabs(q.z - 1.19f) < px * .8f ? (int)gl : -1;
            });
            for (f32 q : {-1.f, 1.f}) {
                vec3 h{.10f + atk * .16f, q * .22f, .56f + (atk + wind) * .18f};
                f.beam({0, q * .15f, .77f}, h, .042f, r, .045f);
                f.ell(h.x + .02f, h.y, h.z - .02f, .032f, .03f, .032f, a);
                if (q > 0) f.beam(h, {h.x + (atk > 0 ? .55f : .05f), h.y, h.z + (atk > 0 ? .05f : .52f)}, .022f, gl, .010f);
            }
            f.o.z = 0;
        } break;
        case Beast::Saucer: {
            f32 z = 1.55f + (fr & 1 ? .05f : 0);
            M a = b.m(0xb8c4d0, Pat::Panel, 0x7a8696, 1, .7f), d = b.m(0x6a7686, Pat::Metal, 0, 1, .6f),
              gs = b.m(0x9af0d0, Pat::Plain, 0, 1, .9f, CODE_EMIS | 4);
            f.fill({-.85f, -.85f, z - .2f}, {.85f, .85f, z + .25f}, [&](vec3 q) {
                f32 e = std::hypot(q.x, q.y) / .82f;
                f32 h2 = .15f * std::sqrt(tmax(0.f, 1 - e * e));
                return e < 1 && q.z - z < h2 && q.z - z > -h2 * .9f ? (e > .93f ? (int)d : (int)a) : -1;
            });
            f.fill({-.34f, -.34f, z + .08f}, {.34f, .34f, z + .46f},
                [&](vec3 q) { return sq(q.x / .32f) + sq(q.y / .32f) + sq((q.z - z - .10f) / .32f) < 1 && q.z > z + .08f ? (int)gs : -1; });
            for (int i = 0; i < 12; i++) {
                f32 an = (f32)i * TAU / 12 + (f32)fr * .26f;
                f.ell(std::cos(an) * .66f, std::sin(an) * .66f, z - .01f, .05f, .05f, .075f,
                    b.glow(i % 3 == 0 ? 0xff6a8a : (i % 3 == 1 ? 0xffe07a : 0x7af0ff)));
            }
            if (atk > 0)
                f.fill({-.3f, -.3f, 0}, {.3f, .3f, z - .1f}, [&](vec3 q) {
                    f32 u = 1 - q.z / z;
                    f32 e = std::hypot(q.x, q.y);
                    return e < .10f + u * .18f && ((int)(q.z * 22 + e * 9) % 3 == 0) ? (int)b.glow(0xa8ffd8) : -1;
                });
        } break;
        case Beast::Alien: {
            M a = b.m(0x9ad88a, Pat::Skin, 0x5a9a5a, 1, .4f), s = b.m(0xc8d0dc, Pat::Carbon, 0x6a7484, 1, .5f), l = b.glow(0x7af0ff);
            humanoid(b, {.86f, .10f, .070f, .032f, .15f}, a, s, s, hd, hL, hR);
            f.ell(hd.x - .02f, 0, hd.z + .05f, .175f, .165f, .155f, a);
            for (f32 q : {-1.f, 1.f}) {
                f.fill({hd.x, q > 0 ? 0 : -.2f, hd.z - .08f}, {hd.x + .22f, q > 0 ? .2f : 0, hd.z + .14f}, [&](vec3 p) {
                    f32 y = std::fabs(p.y) - .070f, zz = p.z - hd.z - .025f;
                    f32 e = sq((y * .8f + zz * .55f) / .052f) + sq((zz * .8f - y * .55f) / .036f);
                    return e < 1 && p.x > hd.x + .10f && sq((p.x - hd.x + .02f) / .19f) + sq(p.y / .178f) + sq((p.z - hd.z - .05f) / .168f) < 1
                        ? (int)b.m(0x14101e, Pat::Plain, 0, 1, .9f)
                        : -1;
                });
                f.beam({hd.x, q * .05f, hd.z + .18f}, {hd.x - .02f, q * .12f, hd.z + .33f}, px * .5f, a);
                f.ell(hd.x - .02f, q * .12f, hd.z + .35f, .024f, .024f, .024f, l);
            }
            f.box(.05f, -.03f, .54f, .09f, .03f, .58f, l);
            f.beam(hR, {hR.x + .16f, hR.y, hR.z + .02f}, .024f, b.m(0xe8ecf0, Pat::Panel));
            f.ell(hR.x + .18f, hR.y, hR.z + .02f, .026f, .026f, .026f, l);
            if (atk > 0) f.beam({hR.x + .2f, hR.y, hR.z + .02f}, {hR.x + .9f, hR.y, hR.z}, .016f, l);
        } break;
        case Beast::MechBeast: {
            M a = b.m(0xaab4be, Pat::Panel, 0x6a7480, 1, .7f), d = b.m(0x3a4048, Pat::Metal, 0, 1, .4f), l = b.glow(0xff4a3a),
              o = b.m(0xe88a2a, Pat::Panel);
            f32 z = .52f;
            for (int i = 0; i < 4; i++) {
                f32 q = i & 1 ? 1.f : -1.f, s = i < 2 ? 1.f : -1.f, ph = ((i == 0 || i == 3) ? sw : -sw) * .10f;
                vec3 kn{s * .42f, q * .30f, z + .12f}, ft{s * .44f + ph, q * .32f, .05f};
                f.beam({s * .26f, q * .18f, z}, kn, .060f, d);
                f.beam(kn, ft, .055f, a, .040f);
                f.ell(ft.x + .02f, ft.y, .04f, .095f, .075f, .045f, d);
                f.ell(kn.x, kn.y, kn.z, .075f, .075f, .075f, o);
            }
            f.rbox(-.42f, -.21f, z - .12f, .40f, .21f, z + .20f, .07f, a);
            f.rbox(-.36f, -.13f, z + .18f, .12f, .13f, z + .32f, .05f, o);
            for (f32 q : {-1.f, 1.f}) {
                f.beam({-.2f, q * .24f, z + .26f}, {.32f + atk * .05f, q * .24f, z + .28f}, .045f, d);
                f.ell(.34f + atk * .05f, q * .24f, z + .28f, .03f, .03f, .03f, l);
            }
            f.rbox(.36f, -.14f, z + .02f, .66f + atk * .1f, .14f, z + .26f, .05f, a);
            f.box(.60f, -.12f, z + .14f, .69f + atk * .1f, .12f, z + .18f, l);
            f.box(.42f, -.11f, z - .05f - atk * .04f, .64f + atk * .1f, .11f, z + .01f, d);
            b.chain({-.42f, 0, z + .1f}, {-1, 0, .5f}, .5f, .045f, .02f, 6, d, .10f, sw * .1f, l);
        } break;
        case Beast::Dragon: {
            M a = b.m(0xb8332c, Pat::Scale, 0x6a1618, 1.2f, .4f), y = b.m(0xf0b860, Pat::Shellrib, 0xc88430),
              w = b.m(0x8a2028, Pat::Leather, 0x4a1016), ho = b.m(0xf0e4c8, Pat::Stripe, 0xb8a480, .4f), d = b.m(0x3a1416);
            f32 z = 1.35f + (fr & 1 ? .04f : 0);
            constexpr f32 F[6] = {.62f, .25f, -.12f, .25f, .85f, .10f};
            for (int i = 0; i < 4; i++) {
                f32 q = i & 1 ? 1.f : -1.f, s = i < 2 ? 1.f : -1.f, ph = ((i == 0 || i == 3) ? sw : -sw) * .28f;
                vec3 h0{s * .75f, q * .42f, z - .15f}, kn{s * .75f + (s > 0 ? .10f : -.25f) + ph * .4f, q * .62f, .72f},
                    ft{s * .85f + ph, q * .62f, .12f};
                f.beam(h0, kn, .30f, a, .20f);
                f.beam(kn, ft, .19f, a, .15f);
                f.ell(ft.x + .10f, ft.y, .10f, .27f, .20f, .12f, a);
                for (int j = -1; j <= 1; j++)
                    f.beam({ft.x + .30f, ft.y + (f32)j * .11f, .08f}, {ft.x + .44f, ft.y + (f32)j * .12f, .03f}, .045f, ho, px * .4f);
            }
            f.ell(0, 0, z, 1.15f, .56f, .60f, a);
            f.ell(.45f, 0, z + .08f, .72f, .55f, .60f, a);
            f.ell(.18f, 0, z - .20f, 1.0f, .44f, .45f, y);
            b.wing({.35f, 0, z + .45f}, 2.75f, 1.45f, F[fr], w, a, false);
            for (f32 q : {-1.f, 1.f}) f.beam({.35f, q * .3f, z + .45f}, {.45f, q * 2.7f, z + .45f + std::sin(1.35f) * F[fr] * 2.7f}, .10f, a, .05f);
            vec3 p{.95f, 0, z + .25f};
            f32 up2 = atk > 0 ? .35f : 1.f;
            for (int i = 1; i <= 6; i++) {
                f32 u = (f32)i / 6.f;
                vec3 e{.95f + u * (.75f + atk * .5f), std::sin(u * 3 + T) * .05f, z + .25f + std::sin(u * PI * .55f) * 1.15f * up2 + wind * u * .25f};
                f.beam(p, e, .34f - .13f * u, a);
                f.beam({p.x + .1f, p.y, p.z - .1f}, {e.x + .1f, e.y, e.z - .1f}, .25f - .10f * u, y);
                f.beam({e.x - .18f, 0, e.z + .12f}, {e.x - .34f, 0, e.z + .34f}, .07f, d, px * .5f);
                p = e;
            }
            vec3 h{p.x + .18f, 0, p.z + .05f};
            f.ell(h.x, 0, h.z, .34f, .27f, .24f, a);
            f.beam({h.x + .15f, 0, h.z}, {h.x + .62f, 0, h.z - .08f}, .19f, a, .14f);
            f.beam({h.x + .1f, 0, h.z - .16f - (atk + wind) * .10f}, {h.x + .55f, 0, h.z - .24f - (atk + wind) * .22f}, .11f, y, .08f);
            for (f32 q : {-1.f, 1.f}) {
                b.chain({h.x - .12f, q * .16f, h.z + .15f}, {-1, q * .35f, .55f}, .72f, .085f, px * .6f, 5, ho, .12f);
                f.ell(h.x + .66f, q * .07f, h.z, .04f, .03f, .035f, d);
                f.beam({h.x - .1f, q * .24f, h.z - .05f}, {h.x - .4f, q * .42f, h.z + .02f}, .06f, w, px * .5f);
                for (int i = 0; i < 3; i++)
                    f.beam(
                        {h.x + .30f + (f32)i * .13f, q * .12f, h.z - .16f}, {h.x + .31f + (f32)i * .13f, q * .12f, h.z - .26f}, .025f, ho, px * .3f);
            }
            b.eyes({h.x, 0, h.z}, {.36f, .285f, .25f}, .75f, .38f, 0xffe04a, 1.7f, true);
            p = {-1.0f, 0, z - .02f};
            for (int i = 1; i <= 9; i++) {
                f32 u = (f32)i / 9.f;
                vec3 e{-1.0f - u * 1.55f, std::sin(u * 3.6f + T) * .22f, z - .02f - std::sin(u * PI * .5f) * 1.05f + u * u * .45f};
                f.beam(p, e, .36f * (1.06f - u * .92f), a);
                f.beam({e.x, e.y, e.z + .2f * (1 - u)}, {e.x - .12f, e.y, e.z + .42f * (1.1f - u)}, .06f, d, px * .5f);
                p = e;
            }
            f.beam(p, {p.x - .3f, p.y, p.z + .05f}, .15f, d, px * .5f);
            for (int i = 0; i < 7; i++)
                f.beam({.7f - (f32)i * .27f, 0, z + .52f}, {.6f - (f32)i * .27f, 0, z + .82f - std::fabs((f32)i - 3) * .03f}, .08f, d, px * .5f);
            if (atk > 0)
                for (int i = 0; i < 9; i++)
                    f.ell(h.x + .75f + (f32)i * .13f, 0, h.z - .22f - (f32)i * .10f, .08f + (f32)i * .028f, .08f + (f32)i * .028f,
                        .08f + (f32)i * .028f, b.glow(i & 1 ? 0xff7a2a : 0xffe07a));
        } break;
        case Beast::Kraken: {
            M a = b.m(0x8a3a6a, Pat::Spots, 0x5a1e48, 1.6f, .6f), w = b.m(0xf0c0d0, Pat::Shellrib), e2 = b.m(0xf6e05a), k2 = b.m(0x14101a),
              wa = b.m(0x7ac4e0, Pat::Plain, 0, 1, .7f);
            f32 z = .55f;
            b.chain({-.05f, 0, z}, {-.25f, 0, 1}, 1.75f, .74f, .28f, 7, a, -.06f, std::sin(T) * .03f);
            for (f32 q : {-1.f, 1.f}) f.beam({-.35f, q * .3f, 1.75f}, {-.55f, q * .85f, 2.05f}, .24f, a, .06f);
            for (int i = 0; i < 8; i++) {
                f32 an = ((f32)i + .5f) * TAU / 8, lift = (i & 1 ? 1.f : .3f) + (i < 2 || i > 5 ? atk * 1.1f + wind * .7f : 0);
                b.chain({std::cos(an) * .55f, std::sin(an) * .55f, .30f}, {std::cos(an), std::sin(an), .28f + lift * .55f}, 1.9f, .20f, .05f, 9,
                    i & 1 ? a : a, -.16f + (i & 1 ? .20f : .02f) + std::sin(T + (f32)i) * .05f, std::sin(T + (f32)i * 2) * .10f);
                for (int j = 0; j < 4; j++)
                    f.ell(
                        std::cos(an) * (.9f + (f32)j * .20f), std::sin(an) * (.9f + (f32)j * .20f), .36f + (f32)j * .10f * lift, .05f, .05f, .05f, w);
            }
            b.eyes({.05f, 0, .78f}, {.76f, .74f, .5f}, .62f, .1f, 0xf6e05a, 2.4f, true);
            b.eyes({.12f, 0, .78f}, {.76f, .74f, .5f}, .62f, .1f, 0x14101a, 1.1f);
            f.beam({.62f, 0, .42f}, {.86f + atk * .1f, 0, .34f}, .13f, k2, .03f);
            (void)e2;
            for (int i = 0; i < 18; i++) {
                f32 an = (f32)i * TAU / 18;
                f.ell(std::cos(an) * .92f, std::sin(an) * .92f, .02f, .16f, .16f, .05f, wa);
            }
        } break;
        case Beast::Colossus: {
            M a = b.m(0x9a9284, Pat::Ashlar, 0x5e574c, 1), d = b.m(0x756d60, Pat::Rock, 0x4a443a), g2 = b.glow(0x6af0ff),
              ms = b.m(0x5f8a3a, Pat::Moss), t = b.m(0xc8a04a, Pat::Metal, 0, 1, .4f);
            humanoid(b, {4.4f, .92f, .62f, .32f, .46f}, a, a, d, hd, hL, hR);
            f.ell(.05f, 0, 2.95f, .78f, 1.12f, .70f, a);
            f.rbox(-.62f, -.72f, 1.62f, .62f, .72f, 1.98f, .15f, t);
            for (f32 q : {-1.f, 1.f}) {
                f.ell(0, q * 1.12f, 3.22f, .52f, .48f, .46f, d);
                vec3 h = q < 0 ? hL : hR;
                f.ell(h.x, h.y, h.z, .48f, .44f, .48f, d);
                f.beam(lerp(vec3{0, q * 1.0f, 3.0f}, h, .55f), lerp(vec3{0, q * 1.0f, 3.0f}, h, .70f), .40f, t);
                for (int i = 0; i < 6; i++) f.ell(b.g.rng.f() * .4f - .3f, q * (.9f + b.g.rng.f() * .4f), 3.58f, .20f, .20f, .10f, ms);
                f.box(.10f, q * .28f - .06f, .5f, .52f, q * .28f + .06f, 1.4f, 0);
            }
            f.box(.55f, -.10f, 2.65f, .92f, .10f, 3.25f, g2);
            f.box(.55f, -.34f, 2.88f, .90f, .34f, 3.02f, g2);
            f.box(hd.x + .3f, -.34f, hd.z - .02f, hd.x + .52f, .34f, hd.z + .12f, g2);
            f.box(hd.x - .4f, -.10f, hd.z + .3f, hd.x + .35f, .10f, hd.z + .78f, t);
        } break;
        case Beast::Hydra: {
            M a = b.m(0x3f8a6a, Pat::Scale, 0x1e4a3c, 1.1f, .4f), y = b.m(0xd8d088, Pat::Shellrib), ho = b.m(0xf0e4c8), d = b.m(0x1e3a30);
            f32 z = .85f;
            for (int i = 0; i < 4; i++) {
                f32 q = i & 1 ? 1.f : -1.f, s = i < 2 ? 1.f : -1.f, ph = ((i == 0 || i == 3) ? sw : -sw) * .2f;
                f.beam({s * .6f, q * .4f, z - .1f}, {s * .7f + ph, q * .60f, .15f}, .28f, a, .19f);
                f.ell(s * .76f + ph, q * .60f, .10f, .26f, .21f, .12f, a);
            }
            f.ell(-.1f, 0, z, 1.05f, .60f, .55f, a);
            f.ell(.05f, 0, z - .15f, .92f, .50f, .42f, y);
            for (int n = 0; n < 5; n++) {
                f32 q = ((f32)n - 2) / 2.f, ph = T + (f32)n * 1.3f, lu = (n == (fr == 5 ? 2 : -1) || (atk > 0 && (n & 1))) ? 1.f : 0.f;
                vec3 p{.55f, q * .32f, z + .15f};
                for (int i = 1; i <= 7; i++) {
                    f32 u = (f32)i / 7.f;
                    vec3 e{.55f + u * (.45f + lu * .75f) + std::sin(u * PI) * .12f, q * (.32f + u * .95f) + std::sin(u * 3 + ph) * .07f,
                        z + .15f + std::sin(u * PI * .52f) * (1.75f - std::fabs(q) * .45f) * (1 - lu * .55f)};
                    f.beam(p, e, .20f - .07f * u, a);
                    p = e;
                }
                f.ell(p.x + .10f, p.y, p.z + .04f, .20f, .15f, .14f, a);
                f.beam({p.x + .18f, p.y, p.z + .02f}, {p.x + .42f, p.y, p.z - .03f}, .11f, a, .08f);
                f.beam({p.x + .16f, p.y, p.z - .09f - lu * .06f}, {p.x + .38f, p.y, p.z - .13f - lu * .12f}, .06f, y);
                for (f32 s : {-1.f, 1.f}) {
                    f.beam({p.x, p.y + s * .08f, p.z + .14f}, {p.x - .20f, p.y + s * .15f, p.z + .36f}, .045f, ho, px * .5f);
                    vec3 ey{p.x + .24f, p.y + s * .10f, p.z + .12f};
                    f32 h = tmax(px * .7f, .03f);
                    f.box(ey.x - h, ey.y - h, ey.z - h, ey.x + h, ey.y + h, ey.z + h, b.glow(0xffd04a));
                }
                if (lu > 0)
                    for (int i = 0; i < 4; i++)
                        f.ell(p.x + .5f + (f32)i * .12f, p.y, p.z - .1f - (f32)i * .05f, .06f + (f32)i * .02f, .06f + (f32)i * .02f,
                            .06f + (f32)i * .02f, b.glow(0xa8f04a));
            }
            b.chain({-.95f, 0, z}, {-1, 0, -.35f}, 1.6f, .36f, .05f, 8, a, .05f, std::sin(T) * .08f);
            for (int i = 0; i < 6; i++) f.beam({.4f - (f32)i * .26f, 0, z + .5f}, {.3f - (f32)i * .26f, 0, z + .72f}, .06f, d, px * .5f);
        } break;
        default: f.ell(0, 0, .2f, .2f, .2f, .2f, b.m(0xff00ff)); break;
    }
}

}  // namespace

bool isBoss(Beast b) { return b >= Beast::Dragon; }

ModelInfo beastBounds(Beast b) {
    switch (b) {
        case Beast::Dragon: return {{-3.2f, -2.9f, -.1f}, {3.4f, 2.9f, 5.0f}};
        case Beast::Kraken: return {{-2.7f, -2.4f, -.1f}, {2.7f, 2.4f, 3.8f}};
        case Beast::Phoenix: return {{-2.7f, -2.3f, 0}, {2.7f, 2.3f, 4.4f}};
        case Beast::Colossus: return {{-2.4f, -2.2f, 0}, {2.6f, 2.2f, 5.4f}};
        case Beast::Hydra: return {{-2.7f, -2.4f, 0}, {2.7f, 2.4f, 3.6f}};
        case Beast::Whale: return {{-1.7f, -1.5f, -.1f}, {1.5f, 1.4f, 1.6f}};
        case Beast::Elephant: return {{-1.4f, -1.2f, 0}, {1.5f, 1.2f, 2.0f}};
        case Beast::Giraffe: return {{-1.1f, -1.0f, 0}, {1.3f, 1.1f, 2.6f}};
        case Beast::Golem:
        case Beast::IceGolem:
        case Beast::Treant: return {{-.95f, -.85f, 0}, {.95f, .85f, 2.3f}};
        case Beast::Saucer: return {{-1.0f, -.9f, 0}, {1.0f, .9f, 2.2f}};
        case Beast::Griffin: return {{-1.4f, -1.2f, 0}, {1.4f, 1.2f, 2.2f}};
        case Beast::Seraph: return {{-1.1f, -.9f, 0}, {1.1f, .9f, 2.4f}};
        case Beast::Eagle:
        case Beast::Crow:
        case Beast::Owl:
        case Beast::Parrot: return {{-.6f, -.5f, 0}, {.6f, .5f, 1.1f}};
        case Beast::Rabbit:
        case Beast::Chicken:
        case Beast::Duck:
        case Beast::Frog:
        case Beast::Turtle:
        case Beast::Crab:
        case Beast::Butterfly:
        case Beast::Bee:
        case Beast::Cat:
        case Beast::Fish:
        case Beast::Slime:
        case Beast::Jelly:
        case Beast::Penguin:
        case Beast::Snake:
        case Beast::Squid: return {{-.62f, -.55f, -.05f}, {.62f, .55f, .85f}};
        case Beast::Rhino:
        case Beast::Camel:
        case Beast::Cow:
        case Beast::Horse:
        case Beast::Zebra:
        case Beast::Bear:
        case Beast::Lion:
        case Beast::Tiger:
        case Beast::Unicorn:
        case Beast::Kirin:
        case Beast::Croc: return {{-1.35f, -1.15f, 0}, {1.35f, 1.15f, 1.85f}};
        default: return {{-1.0f, -.9f, -.1f}, {1.05f, .9f, 1.75f}};
    }
}

void beast(Grid& g, Beast k, Dir d, int frame) {
    B b(g, d, frame);
    if (const QD* q = quadDef(k)) {
        if (q->fl & Wings) {
            constexpr f32 F[6] = {.75f, .55f, .35f, .55f, 1.0f, .15f};
            M w = b.m(0xf4f0e6, Pat::Feather, 0xb89a70), e = b.m(0xa87a48, Pat::Feather);
            b.wing({.10f, 0, q->leg + q->rad * 1.75f}, 1.0f, .52f, F[frame], w, e);
        }
        b.quad(*q);
        if (k == Beast::Griffin) {
            M bk = b.m(0xf0b030, Pat::Plain, 0, 1, .4f), w = b.m(0xf8f4ea, Pat::Feather);
            f32 na = q->nup * PI * .5f + b.wind * .2f - b.atk * .35f, sh = b.atk * q->len * .14f - b.wind * q->len * .06f;
            vec3 hd = vec3{q->len * .40f + sh, 0, q->leg + q->rad * 1.22f + b.up} + vec3{std::cos(na), 0, std::sin(na)} * (q->neck + q->hr * .55f);
            b.f.ell(hd.x, 0, hd.z, q->hr * 1.10f, q->hr * .98f, q->hr * 1.02f, w);
            b.f.beam({hd.x + q->hr * .7f, 0, hd.z - q->hr * .05f}, {hd.x + q->hr * 1.8f, 0, hd.z - q->hr * .6f}, q->hr * .36f, bk, b.px * .5f);
            b.eyes(hd, {q->hr * 1.12f, q->hr, q->hr * 1.05f}, .8f, .25f, 0xe0a020);
            for (f32 s : {-1.f, 1.f})
                b.f.beam({hd.x - q->hr * .1f, s * q->hr * .5f, hd.z + q->hr * .7f}, {hd.x - q->hr * .4f, s * q->hr * .8f, hd.z + q->hr * 1.6f},
                    q->hr * .25f, w, b.px * .4f);
        }
    } else
        special(b, k);
}

}  // namespace gb::vox
