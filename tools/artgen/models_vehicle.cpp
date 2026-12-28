// 乗り物 26 種 x 5 方向 (S, SE, E, NE, N)。船は z=0 が水面、空を飛ぶものは本体側で高度を足す
#include "tools/artgen/fig.h"

namespace gb::vox {
using namespace art;

namespace {
struct V {
    Fig f;
    Grid& g;
    f32 px;
    bool fine;
    V(Grid& gr, int dir) : f(gr, ((f32)dir - 2.f) * PI * .25f), g(gr) {
        px = f.px();
        fine = g.R > 24;
    }
    M m(u32 c, Pat p = Pat::Plain, u8 k = 0, f32 gl = 0, u32 c2 = 0, f32 sc = 1) { return mkm(g, c, p, k, c2, sc, gl); }
    M wood(u32 c = 0x8a5e38) { return m(c, Pat::PlankH, 0, 0, 0, .7f); }
    M steel(u32 c = 0x8c98a4) {
        Mat t;
        t.col = rgb(c);
        t.col2 = t.col * .7f;
        t.pat = Pat::Panel;
        t.gloss = .45f;
        t.rust = .12f;
        t.streak = .2f;
        t.grime = .25f;
        return g.mat(t);
    }
    M team(Pat p = Pat::Plain, f32 gl = .2f) { return m(0xc9c5bd, p, CODE_TEAM0 + 60, gl); }
    M dye(Pat p = Pat::Plain, f32 gl = .6f) { return m(0xd2d2d2, p, CODE_DYE1 + 6, gl); }
    M glass() { return m(0x2c4254, Pat::Plain, CODE_EMIS | 40, .9f); }
    M dark() { return m(0x2a2c32, Pat::Metal, 0, .2f); }
    M glow(u32 c, int k = 1) { return mkm(g, c, Pat::Plain, (u8)(CODE_EMIS | k), 0, 1, 0, .02f); }
    M cloth(u32 c = 0xf4ecd8) { return m(c, Pat::Cloth, 0, 0, 0, .8f); }
    f32 w(f32 v) const { return tmax(v, px * .62f); }  // 粗い解像度でも消えない太さ
    // 船体: 前後 L、半幅 W、舷側の高さ H。bow = 船首の尖り、sheer = 船首尾の反り
    void hull(f32 L, f32 W, f32 H, f32 bow, f32 sheer, M side, M deck, M rail, f32 stern = .75f, M low = 0) {
        f.fill({-L * 1.02f, -W, 0}, {L * 1.08f, W, H + sheer + px}, [&](vec3 q) {
            f32 u = q.x / L, top = H + sheer * (u > 0 ? std::pow(u, 2.2f) : std::pow(-u, 2.6f) * .8f);
            f32 rake = u > 0 ? q.z / top * .08f : 0;
            u -= rake;
            if (u < -1 || u > 1 || q.z > top) return -1;
            f32 hw = W * (u > 0 ? std::pow(tmax(0.f, 1 - std::pow(u, bow)), .8f) : lerp(1.f, stern, std::pow(-u, 3.f)))
                * (.80f + .20f * sat(q.z / top * 1.6f));
            f32 a = std::fabs(q.y);
            if (a > hw) return -1;
            bool shell = a > hw - tmax(px * 1.05f, W * .12f) || u > .96f || u < -.96f;
            if (q.z > top - tmax(px, H * .16f)) return shell ? (int)rail : -1;
            if (q.z > top - tmax(px, H * .16f) - px * 1.05f && !shell) return (int)deck;
            return low && q.z < H * .28f ? (int)low : (int)side;
        });
    }
    void sail(f32 x, f32 z0, f32 z1, f32 hw, f32 belly, M a, M b, bool emblem) {
        f.fill({x - .06f, -hw, z0}, {x + belly + .08f, hw, z1}, [&](vec3 q) {
            f32 u = (q.z - z0) / (z1 - z0), v = q.y / hw;
            if (u < 0 || u > 1 || std::fabs(v) > 1 - .12f * u) return -1;
            f32 bx = x + belly * (1 - v * v) * std::sin(u * PI * .85f + .2f);
            if (std::fabs(q.x - bx) > w(.03f)) return -1;
            return emblem && std::hypot(v, (u - .5f) * 1.6f) < .46f ? (int)b
                                                                    : (emblem ? (int)a : (((int)std::floor((v + 1) * 3.0f)) & 1 ? (int)b : (int)a));
        });
    }
    void mast(f32 x, f32 z0, f32 z1, f32 r, M a) { f.beam({x, 0, z0}, {x, 0, z1}, w(r), a, w(r * .7f)); }
    void flag(f32 x, f32 z, f32 s) {
        M t = team(Pat::Cloth, 0), d = dark();
        f.beam({x, 0, z}, {x, 0, z + s * 1.6f}, w(.012f), d);
        f.fill({x - s * 1.4f, -.05f, z + s * .8f}, {x, .05f, z + s * 1.6f}, [&](vec3 q) {
            f32 u = (x - q.x) / (s * 1.4f);
            return std::fabs(q.y - std::sin(u * 7) * .02f) < w(.012f) && std::fabs(q.z - z - s * 1.2f) < s * .40f * (1 - u * .25f) ? (int)t : -1;
        });
    }
    void funnel(f32 x, f32 z, f32 h, f32 r, M a) {
        M t = team(), d = dark();
        f.barrel(x, 0, z, z + h, r, r, r * .92f, r * .92f, a);
        f.barrel(x, 0, z + h * .55f, z + h * .78f, r * 1.03f, r * 1.03f, r * 1.03f, r * 1.03f, t);
        f.barrel(x, 0, z + h * .88f, z + h, r * 1.02f, r * 1.02f, r, r, d);
    }
    void turret(f32 x, f32 z, f32 s, int guns, f32 len, M a) {
        M d = dark();
        f.barrel(x, 0, z, z + s * .5f, s * .9f, s * .9f, s * .85f, s * .85f, a);
        f.rbox(x - s, -s * .85f, z + s * .3f, x + s * .85f, s * .85f, z + s * 1.05f, s * .25f, a);
        for (int i = 0; i < guns; i++) {
            f32 q = ((f32)i - (f32)(guns - 1) * .5f) * s * .52f;
            f.beam({x + s * .7f, q, z + s * .72f}, {x + s * .7f + len, q, z + s * .85f}, w(s * .13f), d);
        }
    }
    void wheel4(f32 x0, f32 x1, f32 y, f32 r) {
        M t = m(0x222226), h = m(0xb0b6bc, Pat::Metal, 0, .6f);
        for (f32 x : {x0, x1})
            for (f32 q : {-1.f, 1.f}) f.wheel(x, q * y, r, r, tmax(px * .9f, r * .38f), t, h);
    }
    void window(f32 x0, f32 x1, f32 y, f32 z0, f32 z1, int n, M gl) {
        for (int i = 0; i < n; i++) {
            f32 a = lerp(x0, x1, ((f32)i + .14f) / (f32)n), b = lerp(x0, x1, ((f32)i + .86f) / (f32)n);
            for (f32 q : {-1.f, 1.f}) f.box(a, q > 0 ? y - px * 1.2f : -y - px * .1f, z0, b, q > 0 ? y + px * .1f : -y + px * 1.2f, z1, gl);
        }
    }
    void track(f32 L, f32 y, f32 h, f32 wd) {
        M t = m(0x34343a, Pat::Shellrib, 0, .1f, 0x1c1c20, .4f), h2 = m(0x6a7078, Pat::Metal);
        for (f32 q : {-1.f, 1.f}) {
            f.fill({-L, q * y - wd, 0}, {L, q * y + wd, h}, [&](vec3 p) {
                f32 r = h * .5f, cx = clamp(p.x, -L + r, L - r);
                f32 d = std::hypot(p.x - cx, p.z - r);
                if (d > r || std::fabs(p.y - q * y) > wd) return -1;
                return d < r * .62f && std::fabs(p.y - q * y) > wd - px * 1.1f ? (std::fmod(p.x + L, r * 1.1f) < r * .8f ? (int)h2 : (int)t) : (int)t;
            });
        }
    }
    void lamp(f32 x, f32 y, f32 z, u32 c = 0xfff2c0) {
        M l = glow(c);
        f32 s = tmax(px * .6f, .022f);
        for (f32 q : {-1.f, 1.f}) f.box(x - s, q * y - s, z - s, x + s, q * y + s, z + s, l);
    }
};
}  // namespace

ModelInfo vehicleBounds(Vehicle v) {
    switch (v) {
        case Vehicle::TradeShip:
        case Vehicle::WarGalley: return {{-1.7f, -1.6f, 0}, {1.7f, 1.6f, 2.3f}};
        case Vehicle::SteamShip:
        case Vehicle::HoverShip:
        case Vehicle::Submarine: return {{-1.9f, -1.8f, 0}, {1.9f, 1.8f, 1.9f}};
        case Vehicle::Battleship: return {{-2.2f, -2.1f, 0}, {2.2f, 2.1f, 2.0f}};
        case Vehicle::Carrier: return {{-2.7f, -2.6f, 0}, {2.7f, 2.6f, 1.9f}};
        case Vehicle::Airship: return {{-2.0f, -1.9f, 0}, {2.0f, 1.9f, 1.9f}};
        case Vehicle::Bomber: return {{-1.7f, -1.7f, 0}, {1.7f, 1.7f, 1.0f}};
        case Vehicle::Fighter:
        case Vehicle::Helicopter: return {{-1.2f, -1.2f, 0}, {1.2f, 1.2f, 1.1f}};
        case Vehicle::Mech: return {{-1.0f, -.95f, 0}, {1.0f, .95f, 2.7f}};
        case Vehicle::Rocket: return {{-.6f, -.55f, 0}, {.6f, .55f, 3.0f}};
        case Vehicle::Raft:
        case Vehicle::FishBoat: return {{-1.0f, -.95f, 0}, {1.0f, .95f, 1.6f}};
        case Vehicle::Drone:
        case Vehicle::Satellite: return {{-.9f, -.85f, 0}, {.9f, .85f, 1.0f}};
        default: return {{-1.1f, -1.05f, 0}, {1.1f, 1.05f, 1.5f}};
    }
}

void vehicle(Grid& gr, Vehicle k, int dir) {
    V v(gr, dir);
    Fig& f = v.f;
    const f32 px = v.px;
    M dk = v.dark();
    switch (k) {
        case Vehicle::Raft: {
            M w = v.m(0x9a6e42, Pat::Bark), r = v.m(0xd8c08a);
            for (int i = 0; i < 6; i++)
                f.beam(
                    {-.52f - (f32)(i & 1) * .05f, -.30f + (f32)i * .12f, .06f}, {.54f + (f32)(i & 1) * .04f, -.30f + (f32)i * .12f, .06f}, .068f, w);
            for (f32 x : {-.35f, .35f}) f.box(x - .025f, -.36f, .09f, x + .025f, .36f, .14f, r);
            v.mast(.02f, .1f, 1.05f, .024f, w);
            v.sail(.04f, .38f, 1.0f, .34f, .12f, v.cloth(), v.team(Pat::Cloth, 0), true);
            f.box(-.42f, -.14f, .12f, -.20f, .10f, .28f, v.m(0xb98f52, Pat::Weave));
        } break;
        case Vehicle::FishBoat: {
            M w = v.wood(0x7a4e2c), r = v.m(0xe8dcc0), n = v.m(0x6a8a7a, Pat::Lattice, 0, 0, 0xc8d8c8);
            v.hull(.66f, .27f, .24f, 2.0f, .16f, w, v.wood(0xb08a5a), r);
            f.box(.0f, -.13f, .16f, .24f, .13f, .50f, v.m(0xf0ece0, Pat::PlankV));
            f.box(-.03f, -.17f, .50f, .28f, .17f, .56f, v.m(0xc8503a, Pat::PlankH, CODE_DYE2 + 6));
            v.window(.03f, .21f, .13f, .32f, .44f, 1, v.glass());
            v.mast(-.16f, .18f, 1.0f, .020f, w);
            f.beam({-.16f, 0, .92f}, {-.60f, 0, .60f}, v.w(.014f), w);
            f.ell(-.40f, 0, .24f, .16f, .16f, .10f, n);
            f.beam({-.60f, 0, .60f}, {-.60f, 0, .20f}, px * .4f, r);
            f.box(-.08f, -.20f, .17f, .0f, -.06f, .26f, v.m(0xb0c4d0, Pat::Scale));
        } break;
        case Vehicle::TradeShip: {
            M w = v.wood(0x86552e), d = v.wood(0xb98a58), r = v.m(0xd8a84a, Pat::Metal, 0, .3f), c = v.cloth(), t = v.team(Pat::Cloth, 0);
            v.hull(1.28f, .40f, .40f, 2.2f, .34f, w, d, v.wood(0x5e3a1e));
            f.box(-1.22f, -.30f, .5f, -.72f, .30f, .80f, w);
            f.box(-1.26f, -.33f, .80f, -.68f, .33f, .85f, v.wood(0x5e3a1e));
            v.window(-1.18f, -.76f, .30f, .60f, .74f, 3, v.glow(0xffd890, 30));
            f.box(-1.24f, -.26f, .56f, -1.20f, .26f, .74f, v.glow(0xffd890, 31));
            v.mast(-.42f, .4f, 1.85f, .035f, w);
            v.mast(.40f, .4f, 2.0f, .035f, w);
            v.sail(-.40f, .72f, 1.66f, .52f, .20f, c, t, false);
            v.sail(.42f, .68f, 1.30f, .58f, .22f, c, t, true);
            v.sail(.42f, 1.36f, 1.82f, .42f, .15f, c, t, false);
            f.beam({1.15f, 0, .72f}, {1.62f, 0, .92f}, v.w(.022f), w);
            v.flag(.40f, 1.95f, .14f);
            v.flag(-1.2f, .85f, .20f);
            for (int i = 0; i < 3; i++)
                f.box(-.15f + (f32)i * .16f, -.12f, .36f, -.02f + (f32)i * .16f, .06f, .48f, v.m(i & 1 ? 0xa87a48 : 0xc89a5a, Pat::PlankV));
            f.ell(1.24f, 0, .66f, .06f, .05f, .10f, r);
        } break;
        case Vehicle::WarGalley: {
            M w = v.wood(0x6a3f22), d = v.wood(0xa87a4a), t = v.team(Pat::Cloth, 0), s = v.m(0xc8d0d8, Pat::Metal, 0, .6f),
              g2 = v.m(0xe0b04a, Pat::Metal, 0, .5f);
            v.hull(1.42f, .31f, .30f, 2.8f, .30f, w, d, v.team());
            f.beam({1.35f, 0, .10f}, {1.66f, 0, .08f}, .055f, s, px * .5f);
            for (f32 q : {-1.f, 1.f})
                for (int i = 0; i < 9; i++) {
                    f32 x = -.85f + (f32)i * .19f;
                    f.beam({x, q * .28f, .26f}, {x - .16f, q * .72f, .02f}, v.w(.012f), v.m(0xc8a070));
                    f.ell(x + .08f, q * .32f, .33f, .075f, .02f + px * .4f, .075f, i & 1 ? s : g2);
                }
            v.mast(.05f, .3f, 1.62f, .034f, w);
            v.sail(.07f, .66f, 1.48f, .56f, .20f, v.cloth(), t, false);
            f.box(-1.32f, -.22f, .42f, -.95f, .22f, .62f, w);
            f.beam({-1.32f, 0, .6f}, {-1.52f, 0, 1.05f}, .05f, g2, .03f);
            f.beam({1.28f, 0, .55f}, {1.44f, 0, .98f}, .055f, g2, .04f);
            f.ell(1.50f, 0, 1.02f, .08f, .06f, .06f, g2);
            v.flag(.05f, 1.58f, .14f);
        } break;
        case Vehicle::SteamShip: {
            M h = v.steel(0x30343c), r = v.m(0xa8342c, Pat::Panel), wh = v.steel(0xf2f0ea), d = v.wood(0xb8905e);
            v.hull(1.62f, .42f, .44f, 2.4f, .16f, h, d, wh, .8f, r);
            f.rbox(-.95f, -.32f, .40f, .72f, .32f, .68f, .04f, wh);
            f.rbox(-.80f, -.27f, .68f, .58f, .27f, .90f, .04f, wh);
            f.rbox(.18f, -.24f, .90f, .52f, .24f, 1.08f, .03f, wh);
            v.window(-.90f, .68f, .32f, .50f, .60f, 10, v.glass());
            v.window(-.75f, .54f, .27f, .74f, .84f, 8, v.glass());
            f.box(.49f, -.20f, .94f, .54f, .20f, 1.04f, v.glass());
            v.funnel(-.10f, .88f, .52f, .12f, v.m(0xe8c05a, Pat::Panel));
            v.funnel(-.52f, .88f, .52f, .12f, v.m(0xe8c05a, Pat::Panel));
            v.mast(.95f, .4f, 1.3f, .022f, dk);
            v.mast(-1.12f, .4f, 1.2f, .022f, dk);
            v.flag(-1.5f, .5f, .18f);
            for (f32 q : {-1.f, 1.f})
                for (int i = 0; i < 4; i++) f.ell(-.62f + (f32)i * .30f, q * .33f, .74f, .10f, .045f, .04f, v.m(0xf08a3a));
        } break;
        case Vehicle::Battleship: {
            M h = v.steel(0x7a8690), d = v.steel(0x959f9a), t = v.steel(0x68747e), r = v.m(0x7a3028, Pat::Panel);
            v.hull(1.95f, .40f, .38f, 2.6f, .18f, h, d, t, .7f, r);
            v.turret(1.12f, .36f, .17f, 3, .42f, t);
            v.turret(.70f, .46f, .17f, 3, .42f, t);
            {
                Fig keep = f;
                f.fw = f.fw * -1.f;
                f.rt = f.rt * -1.f;
                v.turret(1.10f, .36f, .17f, 3, .42f, t);
                f.fw = keep.fw;
                f.rt = keep.rt;
            }
            f.rbox(-.70f, -.27f, .34f, .46f, .27f, .62f, .04f, h);
            f.rbox(.02f, -.20f, .62f, .40f, .20f, 1.00f, .04f, h);
            f.rbox(.08f, -.15f, 1.0f, .34f, .15f, 1.22f, .03f, t);
            f.box(.32f, -.13f, 1.06f, .36f, .13f, 1.15f, v.glass());
            v.mast(.16f, 1.2f, 1.72f, .026f, dk);
            f.box(.10f, -.20f, 1.50f, .20f, .20f, 1.56f, dk);
            f.ell(.16f, 0, 1.36f, .10f, .16f, .05f, dk);
            v.funnel(-.28f, .60f, .50f, .13f, h);
            for (f32 q : {-1.f, 1.f})
                for (int i = 0; i < 4; i++) {
                    f32 x = -.62f + (f32)i * .28f;
                    f.ell(x, q * .30f, .46f, .075f, .07f, .075f, t);
                    f.beam({x, q * .32f, .48f}, {x + .05f, q * .44f, .54f}, v.w(.014f), dk);
                }
            v.flag(-1.82f, .42f, .20f);
            f.fill({1.4f, -.2f, .36f}, {1.9f, .2f, .62f},
                [&](vec3 q) { return std::fabs(q.y) < px * .7f && q.z < .38f + (q.x - 1.4f) * .32f + px ? (int)v.team() : -1; });
        } break;
        case Vehicle::Carrier: {
            M h = v.steel(0x727e88), d = v.m(0x4a5058, Pat::Concrete), wh = v.m(0xf0f0ea), y = v.m(0xf0c43a), is = v.steel(0x98a2ac),
              r = v.m(0x7a3028, Pat::Panel);
            v.hull(2.3f, .44f, .40f, 3.2f, .06f, h, h, h, .85f, r);
            f.fill({-2.35f, -.78f, .44f}, {2.35f, .78f, .56f}, [&](vec3 q) {
                f32 lim = q.x > 1.5f ? .72f - (q.x - 1.5f) * .55f : .72f;
                f32 lo = -.72f + (q.x > .8f ? (q.x - .8f) * .30f : 0);
                if (q.y > lim || q.y < lo) return -1;
                if (q.z < .56f - px * 1.05f) return (int)h;
                f32 a = std::fabs(q.y + .18f + (q.x - .2f) * .13f);
                if (a < px * .8f && std::fmod(q.x + 4, .30f) < .18f) return (int)wh;
                if (std::fabs(a - .24f) < px * .55f) return (int)wh;
                if (std::fabs(q.y - lim) < px * 1.2f || std::fabs(q.y - lo) < px * 1.2f) return (int)y;
                return (int)d;
            });
            f.rbox(-.25f, .42f, .54f, .45f, .68f, .92f, .03f, is);
            f.rbox(-.10f, .44f, .92f, .30f, .66f, 1.18f, .03f, is);
            f.box(-.08f, .43f, 1.02f, .32f, .67f, 1.10f, v.glass());
            f.beam({.05f, .55f, 1.18f}, {.05f, .55f, 1.72f}, v.w(.025f), dk);
            f.ell(.05f, .55f, 1.42f, .06f, .14f, .07f, is);
            f.box(.42f, .47f, .62f, .47f, .63f, .82f, v.team());
            M jt = v.steel(0xb8c2cc);
            for (int i = 0; i < 6; i++) {
                f32 x = i < 4 ? -1.95f + (f32)i * .42f : 1.05f + (f32)(i - 4) * .36f, y2 = i < 4 ? .44f : .28f;
                f.beam({x - .15f, y2, .62f}, {x + .17f, y2 - .05f, .62f}, .035f, jt, px * .5f);
                f.fill({x - .16f, y2 - .17f, .60f}, {x + .10f, y2 + .17f, .65f}, [&](vec3 q) {
                    return std::fabs(q.y - y2) < (.08f - q.x + x) * .85f && q.x < x + .08f && std::fabs(q.z - .62f) < px * .6f ? (int)jt : -1;
                });
                f.box(x - .15f, y2 - px * .5f, .62f, x - .08f, y2 + px * .5f, .74f, v.team());
            }
        } break;
        case Vehicle::HoverShip: {
            M w = v.m(0xeef2f6, Pat::Panel, 0, .8f), t = v.team(Pat::Panel, .5f), l = v.glow(0x6af0ff),
              g2 = v.m(0x1e3242, Pat::Plain, CODE_EMIS | 22, .95f);
            f.o.z = .16f + 0;
            f.fill({-1.6f, -.55f, 0}, {1.75f, .55f, .75f}, [&](vec3 q) {
                f32 u = q.x / 1.6f, hw = .50f * std::pow(tmax(0.f, 1 - std::pow(std::fabs(u > 0 ? u * .95f : u * .98f), u > 0 ? 2.0f : 4.f)), .7f),
                    h = .42f + (u < 0 ? .10f : .02f);
                if (std::fabs(q.y) > hw * (.62f + .38f * sat(q.z / .22f)) || q.z > h - u * u * .14f) return -1;
                return q.z > .20f && q.z < .20f + tmax(px, .05f) ? (int)t : (int)w;
            });
            f.fill({-.75f, -.36f, .36f}, {.85f, .36f, .90f},
                [&](vec3 q) { return sq((q.x - .05f) / .78f) + sq(q.y / .33f) + sq((q.z - .38f) / .42f) < 1 ? (int)g2 : -1; });
            f.rbox(-1.25f, -.30f, .40f, -.55f, .30f, .72f, .08f, w);
            for (f32 q : {-1.f, 1.f}) {
                f.beam({-1.2f, q * .52f, .16f}, {.7f, q * .50f, .12f}, .085f, w, .06f);
                f.ell(-1.26f, q * .52f, .16f, .09f, .07f, .07f, l);
                f.fill({-1.45f, q * .30f - .05f, .6f}, {-.8f, q * .30f + .05f, 1.12f}, [&](vec3 p) {
                    return std::fabs(p.y - q * .30f) < px * .8f && p.x < -.85f - (p.z - .6f) * .35f && p.x > -1.25f - (p.z - .6f) * .40f ? (int)t
                                                                                                                                         : -1;
                });
            }
            f.o.z = 0;
            f.fill({-1.4f, -.42f, 0}, {1.3f, .42f, .16f},
                [&](vec3 q) { return std::fabs(q.y) < .34f * (1 - sq(q.x / 1.5f)) && q.z < tmax(px, .07f) ? (int)l : -1; });
        } break;
        case Vehicle::Submarine: {
            M h = v.m(0x2c343e, Pat::Hide, 0, .5f), d = v.m(0x1e242c, Pat::Panel), t = v.team();
            f.fill({-1.5f, -.3f, 0}, {1.5f, .3f, .36f}, [&](vec3 q) {
                f32 u = q.x / 1.45f, r = .27f * std::pow(tmax(0.f, 1 - std::pow(std::fabs(u), u > 0 ? 4.f : 2.2f)), .5f);
                return sq(q.y) + sq(q.z - .04f) < r * r ? (std::fabs(q.y) < .08f && q.z > .2f ? (int)d : (int)h) : -1;
            });
            f.fill({-.1f, -.1f, .2f}, {.52f, .1f, .74f},
                [&](vec3 q) { return sq((q.x - .2f) / .28f) + sq(q.y / .085f) < 1 && q.z < .70f ? (int)h : -1; });
            f.box(.30f, -.08f, .56f, .50f, .08f, .62f, t);
            f.beam({.15f, 0, .7f}, {.15f, 0, 1.02f}, v.w(.018f), dk);
            f.beam({.26f, .03f, .7f}, {.26f, .03f, .90f}, v.w(.018f), dk);
            for (f32 q : {-1.f, 1.f}) f.box(.10f, q > 0 ? .06f : -.26f, .50f, .28f, q > 0 ? .26f : -.06f, .50f + px, h);
            f.fill({-1.5f, -.05f, .1f}, {-1.15f, .05f, .52f},
                [&](vec3 q) { return std::fabs(q.y) < px * .8f && q.z < .5f - (q.x + 1.5f) * .6f ? (int)h : -1; });
        } break;
        case Vehicle::Cart: {
            M w = v.wood(0x8a5e38), wh = v.m(0x6a4426), hb = v.m(0xb08a5a), c = v.m(0xf0e8d6, Pat::Cloth), t = v.team(Pat::Cloth, 0);
            f.o = f.at(-.30f, 0, 0);
            f.box(-.42f, -.24f, .22f, .36f, .24f, .34f, w);
            f.fill({-.42f, -.26f, .34f}, {.34f, .26f, .84f}, [&](vec3 q) {
                f32 e = std::hypot(q.y / .25f, (q.z - .34f) / .44f);
                return e < 1 ? (e > .86f || std::fabs(q.x + .04f) > .36f ? (std::fmod(q.x + 2, .19f) < px * 1.1f ? (int)t : (int)c) : -1) : -1;
            });
            for (f32 x : {-.28f, .22f})
                for (f32 q : {-1.f, 1.f})
                    f.fill({x - .19f, q * .27f - px, 0}, {x + .19f, q * .27f + px, .38f}, [&](vec3 p) {
                        f32 d = std::hypot(p.x - x, p.z - .18f), a = std::atan2(p.z - .18f, p.x - x);
                        return std::fabs(p.y - q * .27f) < tmax(px * .7f, .022f) && d < .18f
                                && (d > .135f || d < .045f || std::fabs(std::sin(a * 3)) < .22f)
                            ? (int)(d < .045f ? hb : wh)
                            : -1;
                    });
            f.o = {0, 0, 0};
            f.beam({.05f, -.10f, .30f}, {.52f, -.10f, .34f}, v.w(.018f), w);
            f.beam({.05f, .10f, .30f}, {.52f, .10f, .34f}, v.w(.018f), w);
            M h = v.m(0x8a5430, Pat::Fur), mn = v.m(0x2a1e18, Pat::Fur);
            f.ell(.58f, 0, .46f, .26f, .115f, .135f, h);
            for (int i = 0; i < 4; i++) {
                f32 x = i < 2 ? .74f : .42f, q = i & 1 ? .07f : -.07f;
                f.beam({x, q, .42f}, {x + (i == 0 || i == 3 ? .06f : -.04f), q, .03f}, .034f, h, .026f);
            }
            f.beam({.76f, 0, .52f}, {.90f, 0, .78f}, .085f, h, .06f);
            f.beam({.88f, 0, .80f}, {1.04f, 0, .72f}, .060f, h, .040f);
            f.beam({.70f, 0, .64f}, {.84f, 0, .88f}, .035f, mn);
            f.beam({.34f, 0, .50f}, {.22f, 0, .24f}, .040f, mn, .03f);
        } break;
        case Vehicle::Car: {
            M b = v.dye(), g2 = v.glass(), c = v.m(0xd0d6dc, Pat::Metal, 0, .8f);
            f.rbox(-.46f, -.20f, .09f, .46f, .20f, .26f, .05f, b);
            f.fill({-.34f, -.19f, .24f}, {.26f, .19f, .44f}, [&](vec3 q) {
                f32 u = (q.z - .24f) / .19f;
                return u >= 0 && u < 1 && q.x > -.32f + u * .07f && q.x < .24f - u * .13f && std::fabs(q.y) < .185f - u * .025f
                    ? (u < .78f
                                  && (std::fabs(q.y) > .185f - u * .025f - px * 1.1f || q.x > .24f - u * .13f - px * 1.2f
                                      || q.x < -.32f + u * .07f + px * 1.2f)
                                  && std::fabs(q.x + .03f) > px * .6f
                              ? (int)g2
                              : (int)b)
                    : -1;
            });
            v.wheel4(-.28f, .28f, .19f, .095f);
            f.box(.45f, -.18f, .10f, .48f, .18f, .13f, c);
            f.box(-.48f, -.18f, .10f, -.45f, .18f, .13f, c);
            v.lamp(.46f, .14f, .20f);
            v.lamp(-.46f, .14f, .20f, 0xff4030);
        } break;
        case Vehicle::Truck: {
            M b = v.dye(), g2 = v.glass(), c = v.m(0xe8e8e4, Pat::Corrug, 0, .2f, 0, .4f), t = v.team();
            f.rbox(.24f, -.21f, .12f, .60f, .21f, .52f, .05f, b);
            f.box(.56f, -.18f, .32f, .61f, .18f, .46f, g2);
            v.window(.30f, .52f, .21f, .32f, .45f, 1, g2);
            f.box(-.62f, -.22f, .14f, .20f, .22f, .20f, dk);
            f.box(-.62f, -.22f, .20f, .18f, .22f, .66f, c);
            f.box(-.62f, -.225f, .40f, .18f, .225f, .48f, t);
            v.wheel4(-.42f, .40f, .20f, .105f);
            f.wheel(-.20f, .20f, .105f, .105f, tmax(px * .9f, .04f), v.m(0x222226), v.m(0xb0b6bc));
            f.wheel(-.20f, -.20f, .105f, .105f, tmax(px * .9f, .04f), v.m(0x222226), v.m(0xb0b6bc));
            v.lamp(.61f, .15f, .20f);
            v.lamp(-.62f, .17f, .24f, 0xff4030);
        } break;
        case Vehicle::Bus: {
            M b = v.m(0xf2f0ea, Pat::Panel, 0, .5f), s = v.dye(), g2 = v.glass();
            f.rbox(-.72f, -.22f, .10f, .72f, .22f, .56f, .05f, b);
            f.box(-.73f, -.225f, .10f, .73f, .225f, .22f, s);
            v.window(-.68f, .60f, .22f, .32f, .46f, 7, g2);
            f.box(.69f, -.18f, .28f, .73f, .18f, .47f, g2);
            f.box(-.60f, -.15f, .55f, .50f, .15f, .60f, s);
            v.wheel4(-.45f, .46f, .20f, .10f);
            v.lamp(.72f, .16f, .18f);
            v.lamp(-.72f, .17f, .20f, 0xff4030);
            f.box(.70f, -.12f, .48f, .74f, .12f, .53f, v.glow(0xffc040));
        } break;
        case Vehicle::Tank: {
            M a = v.m(0x6a7550, Pat::Camo), t = v.team(), d = v.m(0x545e40, Pat::Panel);
            v.track(.62f, .27f, .22f, .09f);
            f.rbox(-.58f, -.24f, .16f, .60f, .24f, .32f, .04f, a);
            f.fill({.3f, -.2f, .16f}, {.68f, .2f, .34f}, [&](vec3 q) { return q.x - .56f < (.32f - q.z) * .8f && q.z < .32f ? (int)a : -1; });
            f.barrel(-.05f, 0, .32f, .50f, .30f, .25f, .24f, .20f, d);
            f.ell(-.10f, .08f, .52f, .08f, .08f, .05f, dk);
            f.beam({.20f, 0, .42f}, {.88f, 0, .46f}, v.w(.036f), a);
            f.beam({.80f, 0, .455f}, {.92f, 0, .462f}, v.w(.05f), dk);
            f.box(-.32f, -.205f, .36f, -.14f, .205f, .46f, t);
            f.beam({-.25f, -.12f, .5f}, {-.32f, -.12f, .85f}, px * .4f, dk);
            v.lamp(.62f, .18f, .28f);
            f.box(-.60f, -.16f, .32f, -.42f, .16f, .38f, dk);
        } break;
        case Vehicle::HoverCar: {
            M b = v.dye(Pat::Panel, .8f), g2 = v.m(0x1e3242, Pat::Plain, CODE_EMIS | 26, .95f), l = v.glow(0x6af0ff),
              w = v.m(0xf0f4f8, Pat::Plain, 0, .8f);
            f.o.z = .14f;
            f.fill({-.50f, -.24f, 0}, {.54f, .24f, .22f}, [&](vec3 q) {
                f32 u = q.x / .5f;
                return std::fabs(q.y) < .22f * std::pow(tmax(0.f, 1 - std::pow(std::fabs(u) * .93f, 5.f)), .6f)
                        && q.z < .20f - sq(tmax(0.f, u)) * .10f
                    ? (q.z < .06f ? (int)w : (int)b)
                    : -1;
            });
            f.ell(-.02f, 0, .18f, .30f, .17f, .16f, g2);
            for (f32 x : {-.32f, .32f})
                for (f32 q : {-1.f, 1.f}) {
                    f.ell(x, q * .21f, .04f, .11f, .06f, .06f, w);
                    f.ell(x, q * .21f, -.02f, .09f, .05f, .035f, l);
                }
            f.box(-.52f, -.16f, .10f, -.47f, .16f, .10f + tmax(px, .03f), v.glow(0xff5a7a));
            f.box(.44f, -.15f, .08f, .52f, .15f, .08f + px, v.glow(0xe8ffff));
            f.o.z = 0;
        } break;
        case Vehicle::HoverTank: {
            M a = v.m(0xc8ced6, Pat::Panel, 0, .6f), t = v.team(Pat::Panel, .4f), l = v.glow(0x6af0ff), d = v.m(0x4a525c, Pat::Carbon, 0, .4f);
            f.o.z = .14f;
            f.fill({-.66f, -.36f, 0}, {.70f, .36f, .30f}, [&](vec3 q) {
                f32 u = q.x / .66f;
                return std::fabs(q.y) < .34f - tmax(0.f, u) * .10f && std::fabs(u) < 1 - std::fabs(q.z - .13f) * .8f && q.z < .28f
                    ? (q.z < .08f ? (int)d : (std::fabs(q.y) > .27f ? (int)t : (int)a))
                    : -1;
            });
            f.rbox(-.36f, -.19f, .26f, .22f, .19f, .46f, .06f, a);
            f.beam({.18f, -.07f, .38f}, {.82f, -.07f, .40f}, v.w(.030f), d);
            f.beam({.18f, .07f, .38f}, {.82f, .07f, .40f}, v.w(.030f), d);
            f.beam({.30f, 0, .39f}, {.76f, 0, .40f}, v.w(.018f), l);
            f.box(-.20f, -.20f, .34f, .04f, .20f, .34f + px * 1.2f, l);
            for (f32 x : {-.42f, .0f, .42f})
                for (f32 q : {-1.f, 1.f}) f.ell(x, q * .27f, -.03f, .13f, .06f, .05f, l);
            f.o.z = 0;
        } break;
        case Vehicle::Artillery: {
            M w = v.wood(0x6a4a2c), s = v.m(0x59626a, Pat::Metal, 0, .5f), wh = v.m(0x5a3a20), t = v.team();
            for (f32 q : {-1.f, 1.f}) {
                f.fill({-.22f, q * .22f - .04f, 0}, {.22f, q * .22f + .04f, .44f}, [&](vec3 p) {
                    f32 d = std::hypot(p.x, p.z - .21f), a = std::atan2(p.z - .21f, p.x);
                    return std::fabs(p.y - q * .22f) < tmax(px * .8f, .03f) && d < .21f
                            && (d > .155f || d < .05f || std::fabs(std::sin(a * 4)) < .28f)
                        ? (int)(d < .05f ? s : wh)
                        : -1;
                });
                f.beam({.0f, q * .08f, .22f}, {-.62f, q * .14f, .04f}, .035f, w);
            }
            f.beam({0, -.22f, .21f}, {0, .22f, .21f}, .03f, s);
            f.beam({-.22f, 0, .27f}, {.72f, 0, .50f}, .075f, s, .052f);
            f.beam({.66f, 0, .485f}, {.74f, 0, .505f}, .070f, s);
            f.ell(-.24f, 0, .265f, .085f, .085f, .085f, s);
            f.fill({.02f, -.24f, .18f}, {.14f, .24f, .54f},
                [&](vec3 q) { return std::fabs(q.x - .08f + (q.z - .3f) * .2f) < px * .8f && std::hypot(q.y, q.z - .36f) > .075f ? (int)t : -1; });
        } break;
        case Vehicle::Catapult: {
            M w = v.wood(0x7a5030), d = v.wood(0x5a3820), r = v.m(0xd8c08a), st = v.m(0x8a8a88, Pat::Rock);
            for (f32 q : {-1.f, 1.f}) {
                f.beam({-.56f, q * .22f, .16f}, {.56f, q * .22f, .16f}, .045f, w);
                f.beam({.0f, q * .22f, .16f}, {.10f, q * .20f, .72f}, .040f, w);
                f.beam({.42f, q * .22f, .18f}, {.12f, q * .20f, .66f}, .032f, d);
                for (f32 x : {-.40f, .40f}) f.wheel(x, q * .28f, .12f, .12f, tmax(px * .8f, .03f), d, w);
            }
            f.beam({.10f, -.24f, .70f}, {.10f, .24f, .70f}, .045f, d);
            for (f32 x : {-.5f, .5f}) f.beam({x, -.22f, .16f}, {x, .22f, .16f}, .04f, w);
            f.beam({.30f, 0, .34f}, {-.46f, 0, .98f}, .042f, w);
            f.ell(-.52f, 0, 1.03f, .12f, .11f, .07f, d);
            f.ell(-.52f, 0, 1.10f, .085f, .085f, .085f, st);
            f.beam({.12f, -.16f, .40f}, {.12f, .16f, .40f}, .06f, r);
            f.box(-.05f, -.23f, .48f, .05f, -.19f, .66f, v.team(Pat::Cloth, 0));
            f.box(-.05f, .19f, .48f, .05f, .23f, .66f, v.team(Pat::Cloth, 0));
        } break;
        case Vehicle::Mech: {
            M a = v.m(0xdfe4ea, Pat::Panel, 0, .7f), t = v.team(Pat::Panel, .5f), d = v.m(0x3a4048, Pat::Metal, 0, .5f), l = v.glow(0x6af0ff),
              y = v.m(0xf0b030, Pat::Panel, 0, .5f);
            for (f32 q : {-1.f, 1.f}) {
                vec3 h0{0, q * .22f, .98f}, kn{.14f, q * .27f, .56f}, ft{-.02f, q * .29f, .14f};
                f.beam(h0, kn, .13f, a, .11f);
                f.beam(kn, ft, .10f, d, .10f);
                f.rbox(ft.x - .14f, q * .29f - .12f, .18f, ft.x + .16f, q * .29f + .12f, .50f, .04f, a);
                f.rbox(ft.x - .20f, q * .29f - .13f, 0, ft.x + .30f, q * .29f + .13f, .14f, .04f, t);
                f.ell(kn.x + .04f, kn.y, kn.z, .12f, .12f, .12f, t);
            }
            f.rbox(-.20f, -.24f, .92f, .20f, .24f, 1.14f, .05f, d);
            f.rbox(-.26f, -.34f, 1.10f, .30f, .34f, 1.72f, .10f, a);
            f.rbox(.18f, -.22f, 1.28f, .36f, .22f, 1.60f, .05f, t);
            f.box(.34f, -.10f, 1.40f, .38f, .10f, 1.40f + tmax(px, .05f), l);
            for (f32 q : {-1.f, 1.f}) {
                f.rbox(-.22f, q * .48f - .16f, 1.46f, .22f, q * .48f + .16f, 1.84f, .07f, t);
                f.beam({0, q * .50f, 1.50f}, {.06f, q * .54f, 1.12f}, .095f, d);
                f.rbox(-.08f, q * .55f - .10f, .82f, .34f, q * .55f + .10f, 1.16f, .04f, a);
                f.beam({.30f, q * .55f, 1.0f}, {.68f, q * .55f, 1.0f}, q > 0 ? .055f : .035f, d);
                if (q > 0) f.ell(.70f, q * .55f, 1.0f, .04f, .06f, .06f, l);
                f.beam({-.30f, q * .16f, 1.5f}, {-.36f, q * .20f, 1.95f}, .06f, d);
                f.ell(-.32f, q * .17f, 1.16f, .06f, .07f, .06f, l);
            }
            f.rbox(-.10f, -.13f, 1.72f, .16f, .13f, 1.96f, .05f, a);
            f.box(.13f, -.11f, 1.81f, .19f, .11f, 1.81f + tmax(px, .05f), l);
            f.beam({0, 0, 1.94f}, {-.06f, 0, 2.22f}, v.w(.026f), y, px * .5f);
        } break;
        case Vehicle::Airship: {
            M a = v.m(0xf0e8d8, Pat::Cloth, 0, .1f), t = v.team(Pat::Cloth, .1f), w = v.wood(0x7a4e2c), b = v.m(0xc89a4a, Pat::Metal, 0, .6f),
              g2 = v.glow(0xffd890, 24);
            f32 z = 1.20f;
            f.fill({-1.75f, -.62f, z - .62f}, {1.75f, .62f, z + .62f}, [&](vec3 q) {
                f32 u = q.x / 1.7f, r = .58f * std::pow(tmax(0.f, 1 - std::pow(std::fabs(u), u > 0 ? 2.6f : 2.0f)), .55f),
                    d = std::hypot(q.y, q.z - z);
                if (d > r) return -1;
                f32 an = std::atan2(q.z - z, q.y);
                return std::fabs(u + .02f) < .10f || std::fabs(std::sin(an * 4)) < .10f ? (int)t : (int)a;
            });
            for (int i = 0; i < 4; i++) {
                f32 an = PI * .25f + (f32)i * PI * .5f;
                f.fill({-1.8f, -.8f, z - .8f}, {-1.0f, .8f, z + .8f}, [&](vec3 q) {
                    f32 c = std::cos(an), s = std::sin(an), along = q.y * c + (q.z - z) * s, off = std::fabs(-q.y * s + (q.z - z) * c);
                    return off < px * .8f && along > .15f && along < .72f && q.x < -1.02f - (along - .15f) * .4f && q.x > -1.68f ? (int)t : -1;
                });
            }
            f.rbox(-.62f, -.19f, .16f, .66f, .19f, .46f, .06f, w);
            f.box(-.66f, -.20f, .43f, .70f, .20f, .48f, b);
            v.window(-.54f, .56f, .19f, .28f, .39f, 5, g2);
            for (f32 x : {-.5f, .5f})
                for (f32 q : {-1.f, 1.f}) f.beam({x, q * .16f, .46f}, {x * 1.2f, q * .30f, .74f}, v.w(.014f), dk);
            for (f32 q : {-1.f, 1.f}) {
                f.beam({-.62f, q * .32f, .34f}, {-.36f, q * .32f, .34f}, .06f, b);
                f.fill({-.68f, q * .32f - .17f, .17f}, {-.64f, q * .32f + .17f, .51f}, [&](vec3 p) {
                    f32 y = p.y - q * .32f, zz = p.z - .34f;
                    return std::fabs(p.x + .66f) < px * .7f
                            && (std::fabs(y * .8f + zz * .6f) < v.w(.02f) || std::fabs(y * .6f - zz * .8f) < v.w(.02f)) && std::hypot(y, zz) < .16f
                        ? (int)dk
                        : -1;
                });
            }
            v.flag(-1.62f, 1.25f, .18f);
        } break;
        case Vehicle::Fighter: {
            M a = v.steel(0xa8b4c0), t = v.team(), g2 = v.m(0x2c4a5e, Pat::Plain, 0, .95f), l = v.glow(0xffa04a);
            f.o.z = .22f;
            f.beam({-.55f, 0, .08f}, {.62f, 0, .06f}, .095f, a, .070f);
            f.beam({.60f, 0, .06f}, {.94f, 0, .04f}, .068f, a, px * .4f);
            f.ell(.36f, 0, .15f, .19f, .062f, .065f, g2);
            f.fill({-.65f, -.74f, .02f}, {.45f, .74f, .10f}, [&](vec3 q) {
                f32 y = std::fabs(q.y);
                return std::fabs(q.z - .06f) < tmax(px * .55f, .022f) && q.x < .36f - y * 1.02f && q.x > -.46f - (y < .2f ? 0 : -(y - .2f) * .32f)
                    ? (y > .58f ? (int)t : (int)a)
                    : -1;
            });
            for (f32 q : {-1.f, 1.f}) {
                f.fill({-.72f, q * .13f - .05f, .06f}, {-.28f, q * .13f + .12f, .42f}, [&](vec3 p) {
                    return std::fabs(p.y - q * (.13f + (p.z - .06f) * .25f)) < px * .7f && p.x < -.34f - (p.z - .06f) * .55f
                            && p.x > -.62f - (p.z - .06f) * .28f
                        ? (int)t
                        : -1;
                });
                f.beam({-.62f, q * .055f, .08f}, {-.70f, q * .055f, .08f}, .05f, dk);
                f.ell(-.74f, q * .055f, .08f, .075f, .04f, .04f, l);
                f.beam({-.20f, q * .46f, .02f}, {.18f, q * .46f, .02f}, v.w(.024f), v.m(0xf0f0ec), px * .4f);
            }
            f.o.z = 0;
        } break;
        case Vehicle::Bomber: {
            M a = v.steel(0x5f6a62), t = v.team(), g2 = v.m(0x9ac4d8, Pat::Plain, 0, .9f), d = dk;
            f.o.z = .26f;
            f.beam({-1.15f, 0, .16f}, {.95f, 0, .10f}, .10f, a, .15f);
            f.ell(1.0f, 0, .10f, .20f, .13f, .13f, g2);
            f.ell(.72f, 0, .22f, .20f, .09f, .09f, g2);
            f.fill({-.4f, -1.42f, .08f}, {.6f, 1.42f, .24f}, [&](vec3 q) {
                f32 y = std::fabs(q.y);
                return std::fabs(q.z - .13f - y * .05f) < tmax(px * .6f, .035f) && q.x < .46f - y * .14f && q.x > -.12f + y * .06f && y < 1.38f
                    ? (y > 1.16f ? (int)t : (int)a)
                    : -1;
            });
            for (f32 y : {-.80f, -.40f, .40f, .80f}) {
                f.beam({.05f, y, .13f}, {.60f, y, .13f}, .065f, a);
                f.fill({.60f, y - .18f, -.05f}, {.66f, y + .18f, .32f}, [&](vec3 p) {
                    f32 yy = p.y - y, zz = p.z - .13f;
                    return std::fabs(p.x - .63f) < px * .6f && std::hypot(yy, zz) < .17f
                            && (std::fabs(yy - zz) < v.w(.02f) || std::fabs(yy + zz) < v.w(.02f))
                        ? (int)d
                        : -1;
                });
            }
            f.fill({-1.25f, -.52f, .14f}, {-.75f, .52f, .24f}, [&](vec3 q) {
                return std::fabs(q.z - .18f) < tmax(px * .6f, .025f) && std::fabs(q.y) < .50f && q.x < -.80f - std::fabs(q.y) * .12f ? (int)a : -1;
            });
            f.fill({-1.28f, -.05f, .16f}, {-.75f, .05f, .66f},
                [&](vec3 q) { return std::fabs(q.y) < px * .8f && q.x < -.82f - (q.z - .16f) * .4f && q.z < .64f ? (int)t : -1; });
            f.o.z = 0;
        } break;
        case Vehicle::Helicopter: {
            M a = v.m(0x5a6a4e, Pat::Panel, 0, .4f), t = v.team(), g2 = v.m(0x2c4a5e, Pat::Plain, 0, .95f), bl = v.m(0x3a3e44, Pat::Plain, 0, .2f);
            f.ell(.18f, 0, .34f, .36f, .18f, .20f, a);
            f.fill({.22f, -.17f, .24f}, {.56f, .17f, .54f}, [&](vec3 q) {
                return sq((q.x - .18f) / .37f) + sq(q.y / .185f) + sq((q.z - .34f) / .205f) < 1 && q.x > .28f && q.z > .30f ? (int)g2 : -1;
            });
            f.beam({-.05f, 0, .38f}, {-.86f, 0, .46f}, .085f, a, .035f);
            f.fill({-.98f, -.04f, .34f}, {-.74f, .04f, .74f}, [&](vec3 q) {
                return std::fabs(q.y) < px * .8f && q.x < -.76f - (q.z - .4f) * .35f && q.x > -.90f - (q.z - .4f) * .35f ? (int)t : -1;
            });
            f.box(-.08f, -.185f, .26f, .10f, .185f, .40f, t);
            f.rbox(-.05f, -.09f, .50f, .24f, .09f, .62f, .03f, a);
            f.beam({.10f, 0, .60f}, {.10f, 0, .72f}, v.w(.025f), dk);
            for (int i = 0; i < 4; i++) {
                f32 an = .5f + (f32)i * PI * .5f;
                f.beam({.10f, 0, .72f}, {.10f + std::cos(an) * .90f, std::sin(an) * .90f, .71f}, v.w(.022f), bl);
            }
            for (f32 q : {-1.f, 1.f}) {
                f.beam({-.16f, q * .17f, .05f}, {.46f, q * .17f, .05f}, v.w(.02f), dk);
                f.beam({.05f, q * .10f, .20f}, {.05f, q * .17f, .05f}, v.w(.014f), dk);
                f.beam({.26f, q * .10f, .20f}, {.26f, q * .17f, .05f}, v.w(.014f), dk);
                f.beam({.06f, q * .20f, .26f}, {.30f, q * .24f, .25f}, .04f, dk);
            }
        } break;
        case Vehicle::Drone: {
            M a = v.m(0xe8ecf0, Pat::Panel, 0, .7f), t = v.team(), l = v.glow(0x6aff9a), b = v.m(0x9aa4ae, Pat::Plain, 0, .4f);
            f.ell(0, 0, .22f, .17f, .13f, .09f, a);
            f.box(-.10f, -.05f, .28f, .10f, .05f, .33f, t);
            f.ell(.13f, 0, .17f, .05f, .05f, .05f, dk);
            f.ell(.17f, 0, .17f, .02f, .025f, .025f, v.glow(0xff5a4a));
            for (int i = 0; i < 4; i++) {
                f32 an = PI * .25f + (f32)i * PI * .5f;
                vec3 e{std::cos(an) * .36f, std::sin(an) * .36f, .27f};
                f.beam({0, 0, .23f}, e, v.w(.026f), a);
                f.fill({e.x - .19f, e.y - .19f, .28f}, {e.x + .19f, e.y + .19f, .36f}, [&](vec3 q) {
                    f32 d = std::hypot(q.x - e.x, q.y - e.y);
                    return std::fabs(q.z - .31f) < tmax(px * .6f, .012f) && d < .18f
                            && (d > .15f || std::fabs((q.x - e.x) * .7f + (q.y - e.y) * .7f) < v.w(.018f))
                        ? (int)b
                        : -1;
                });
                f.ell(e.x, e.y, .24f, .025f, .025f, .025f, l);
            }
        } break;
        case Vehicle::Rocket: {
            M a = v.m(0xf4f4f0, Pat::Panel, 0, .6f), t = v.team(), r = v.m(0xd8402c, Pat::Plain, 0, .5f), fl = v.glow(0xffb04a),
              fy = v.glow(0xfff0b0);
            f.barrel(0, 0, .62f, 2.05f, .17f, .17f, .165f, .165f, a);
            f.barrel(0, 0, 2.05f, 2.55f, .165f, .165f, .02f, .02f, r, .035f);
            f.barrel(0, 0, 1.0f, 1.16f, .176f, .176f, .176f, .176f, t);
            f.barrel(0, 0, 1.70f, 1.76f, .176f, .176f, .176f, .176f, dk);
            for (int i = 0; i < 4; i++) {
                f32 an = PI * .25f + (f32)i * PI * .5f;
                f.fill({-.42f, -.42f, .5f}, {.42f, .42f, 1.05f}, [&](vec3 q) {
                    f32 c = std::cos(an), s = std::sin(an), al = q.x * c + q.y * s, of = std::fabs(-q.x * s + q.y * c);
                    return of < tmax(px * .7f, .02f) && al > .14f && al < .14f + (1.02f - q.z) * .52f && q.z > .52f + (al - .14f) * .2f ? (int)t : -1;
                });
            }
            f.barrel(0, 0, .54f, .63f, .14f, .14f, .12f, .12f, dk);
            f.barrel(0, 0, .02f, .55f, .02f, .02f, .13f, .13f, fl, .03f);
            f.barrel(0, 0, .22f, .55f, .01f, .01f, .075f, .075f, fy, .02f);
        } break;
        case Vehicle::Satellite: {
            M a = v.m(0xe0c060, Pat::Quilt, 0, .8f), p = v.m(0x2a4a9a, Pat::Checker, 0, .9f, 0x1c2f66, .5f), w = v.m(0xe8ecf0, Pat::Metal, 0, .7f),
              l = v.glow(0xff5a6a);
            f.rbox(-.16f, -.15f, .28f, .16f, .15f, .62f, .03f, a);
            f.box(-.17f, -.16f, .42f, .17f, .16f, .47f, v.team());
            for (f32 q : {-1.f, 1.f}) {
                f.beam({0, q * .14f, .46f}, {0, q * .28f, .46f}, v.w(.018f), w);
                f.fill({-.17f, q > 0 ? .28f : -.80f, .38f}, {.17f, q > 0 ? .80f : -.28f, .54f},
                    [&](vec3 s) { return std::fabs(s.z - .46f - s.x * .35f) < tmax(px * .6f, .014f) ? (int)p : -1; });
            }
            f.fill({.10f, -.17f, .58f}, {.40f, .17f, .92f}, [&](vec3 q) {
                f32 d = std::hypot(q.y, q.z - .74f);
                return d < .16f && std::fabs(q.x - .18f - d * d * 3.f) < px * .8f ? (int)w : -1;
            });
            f.beam({.18f, 0, .74f}, {.34f, 0, .74f}, v.w(.012f), w);
            f.ell(.35f, 0, .74f, .025f, .025f, .025f, l);
        } break;
        default: break;
    }
}

}  // namespace gb::vox
