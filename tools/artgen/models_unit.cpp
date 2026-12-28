// 住民: 体と服 37 種 x 8 種族 x 男女、髪・帽子・持ち物・背負い物
#include "tools/artgen/fig.h"

namespace gb::vox {
using namespace art;

constexpr f32 USY = .78f;  // 人物の奥行きの縮み

enum Low : u8 { Pants, Shorts, Skirt, LongSkirt, Robe, Loin, Puff, Slim, Mini };
enum Up : u8 { Bare, Tee, Long, Vest, CoatS, CoatL, Mail, Plate, Exo, Wrap };
enum Fl : u32 {
    Belt = 1,
    Apron = 2,
    Collar = 4,
    Tie = 8,
    Buttons = 16,
    Sash = 32,
    Pauld = 64,
    Shawl = 128,
    Straps = 256,
    Emblem = 512,
    Stripes = 1024,
    Glow = 2048,
    Fur = 4096,
    Gem = 8192,
    Medal = 16384,
    Tabard = 32768,
    Scarf = 65536,
    Epaul = 1u << 17,
    Tools = 1u << 18,
    HiVis = 1u << 19,
    Gloves = 1u << 20,
    Pouch = 1u << 21,
    Trim = 1u << 22,
    Bones = 1u << 23,
    Paint = 1u << 24,
    Cross = 1u << 25,
    Hood = 1u << 26,
    Knee = 1u << 27,
    Lapel = 1u << 28,
    Steth = 1u << 29,
    StarsF = 1u << 30
};
struct OD {
    Up upM, upF;
    Low loM, loF;
    u32 c0;
    Pat p0;
    u8 k0;
    u32 c1;
    Pat p1;
    u8 k1;
    u32 c2, boots;
    u32 fl, flF;
};
constexpr u8 D1 = CODE_DYE1 + 6, D1L = CODE_DYE1 + 4, D2 = CODE_DYE2 + 7, D2L = CODE_DYE2 + 5, TM = CODE_TEAM0 + 60, TMH = CODE_TEAM0 + 44;

static const OD& outfitDef(Outfit o) {
    static const OD T[OUTFITS] = {
        /*ChildA*/ {Long, Tee, Shorts, Mini, 0xd0d0d0, Pat::Cloth, D1, 0xb09070, Pat::Cloth, 0, 0xf0e6cc, 0x6b4a2e, Belt, Apron},
        /*ChildB*/ {Long, Long, Shorts, Mini, 0xd8d8d8, Pat::Knit, D1, 0x4a6a9a, Pat::Denim, 0, 0xfafafa, 0xf0f0f0, Stripes | Hood, Emblem | Hood},
        /*Hide*/ {Wrap, Wrap, Loin, Skirt, 0xa8784a, Pat::Fur, 0, 0x8d6238, Pat::Hide, 0, 0xeee4cc, 0x7a5636, Bones | Fur, Bones | Fur},
        /*Grass*/ {Bare, Wrap, Skirt, Skirt, 0x8aa64a, Pat::Thatch, 0, 0xb5a84e, Pat::Thatch, 0, 0xe8d8a0, 0, Paint, Bones},
        /*Tunic*/ {Long, Long, Pants, LongSkirt, 0xd0d0d0, Pat::Cloth, D1, 0x8a7458, Pat::Cloth, 0, 0x5e4228, 0x5a3f28, Belt | Pouch, Belt | Apron},
        /*Dress*/
        {Vest, Long, Slim, LongSkirt, 0xd4d4d4, Pat::Cloth, D1, 0xd0d0d0, Pat::Cloth, D2, 0xf4eee0, 0x5a3f28, Collar | Buttons,
            Collar | Trim | Apron},
        /*Noble*/
        {CoatS, Long, Slim, LongSkirt, 0xd2d2d2, Pat::Brocade, D1, 0xefe8d8, Pat::Cloth, 0, 0xf0c24c, 0x3a2a22, Collar | Trim | Medal,
            Collar | Trim | Gem},
        /*Shirt*/
        {Long, Long, Pants, LongSkirt, 0xf0ece2, Pat::Cloth, 0, 0xc8c8c8, Pat::Cloth, D2, 0x5e4228, 0x4a3626, Straps | Buttons,
            Belt | Buttons | Collar},
        /*Suit*/ {CoatS, CoatS, Pants, Skirt, 0x5a5f6e, Pat::Cloth, D1L, 0x4a4f5c, Pat::Cloth, D1L, 0xf4f2ee, 0x26262a, Lapel | Tie, Lapel},
        /*Coat*/
        {CoatL, CoatL, Pants, Slim, 0xcfcac0, Pat::Cloth, D1, 0x4a4a52, Pat::Cloth, 0, 0xb04a3a, 0x3a2f28, Belt | Lapel | Scarf,
            Belt | Lapel | Scarf},
        /*Casual*/ {Tee, Tee, Pants, Shorts, 0xe0e0e0, Pat::Knit, D1, 0x4f6fa0, Pat::Denim, 0, 0xfafafa, 0xf0f0f0, Emblem, Emblem | Stripes},
        /*Tech*/ {CoatS, CoatS, Slim, Slim, 0xd8dce4, Pat::Carbon, D1L, 0x3a404c, Pat::Carbon, 0, 0x6af0ff, 0xe8ecf0, Glow | Collar, Glow | Collar},
        /*HoloRobe*/
        {Long, Long, Robe, Robe, 0xe4e8f4, Pat::Holo, D1L, 0xc8d0e8, Pat::Holo, D2L, 0x8af0ff, 0xf0f4fa, Glow | Trim | Shawl, Glow | Trim | Shawl},
        /*Farmer*/
        {Long, Long, Pants, LongSkirt, 0xd8d8d8, Pat::Plaid, D1, 0x5a78a8, Pat::Denim, 0, 0x5a78a8, 0x6b4a2e, Straps | Knee, Apron | Straps},
        /*Miner*/
        {Vest, Vest, Pants, Pants, 0x8a6a48, Pat::Leather, 0, 0x6a6258, Pat::Cloth, 0, 0xd8c8a0, 0x3a3028, Belt | Gloves | Knee,
            Belt | Gloves | Knee},
        /*Builder*/
        {Tee, Tee, Pants, Pants, 0xf58a2a, Pat::Cloth, 0, 0x5a6a80, Pat::Denim, 0, 0xf7f0a0, 0xb08040, HiVis | Tools | Gloves,
            HiVis | Tools | Gloves},
        /*Smith*/
        {Tee, Tee, Pants, Pants, 0xb8b0a4, Pat::Cloth, 0, 0x5a4a3e, Pat::Cloth, 0, 0x7a4e30, 0x3a2a20, Apron | Gloves | Belt, Apron | Gloves | Belt},
        /*Fisher*/ {Long, Long, Pants, Pants, 0xf0eee8, Pat::Stripe, 0, 0x6a7a4a, Pat::Leather, 0, 0x4a7aa8, 0x55663a, Straps | Knee, Straps | Knee},
        /*Merchant*/
        {Vest, Vest, Puff, LongSkirt, 0xd4d4d4, Pat::Brocade, D1, 0xd0d0d0, Pat::Cloth, D2, 0xf0c24c, 0x7a4a2c, Sash | Pouch | Trim,
            Sash | Trim | Pouch},
        /*Scholar*/
        {Long, Long, Robe, Robe, 0x4e5a80, Pat::Cloth, D1L, 0x3f496a, Pat::Cloth, D1L, 0xe8dcc0, 0x4a3626, Shawl | Collar, Shawl | Collar},
        /*Priest*/
        {Long, Long, Robe, Robe, 0xf4f0e6, Pat::Cloth, 0, 0xf0eadc, Pat::Cloth, 0, 0xe0b24a, 0x8a6a48, Sash | Trim | Gem, Sash | Trim | Gem},
        /*Doctor*/ {CoatL, CoatL, Pants, Slim, 0xf8fafa, Pat::Cloth, 0, 0x5ab0a8, Pat::Cloth, 0, 0x5ab0a8, 0xf0f0f0, Steth | Lapel, Steth | Lapel},
        /*Cook*/
        {CoatS, CoatS, Pants, Skirt, 0xfafaf6, Pat::Cloth, 0, 0x9a9a9a, Pat::Checker, 0, 0xd8433a, 0x2e2e32, Apron | Buttons | Scarf,
            Apron | Buttons | Scarf},
        /*Guard*/
        {Mail, Mail, Pants, Pants, 0x9aa2aa, Pat::Chain, 0, 0x5a5048, Pat::Cloth, 0, 0xc9c5bd, 0x4a3828, Tabard | Belt | Pauld,
            Tabard | Belt | Pauld},
        /*Chief*/
        {Wrap, Wrap, Loin, Skirt, 0xc09058, Pat::Fur, 0, 0x9a6a40, Pat::Hide, 0, 0xc9c5bd, 0x7a5636, Bones | Fur | Paint | Sash | Gem,
            Bones | Fur | Paint | Sash | Gem},
        /*King*/
        {CoatL, Long, Slim, LongSkirt, 0xc9c5bd, Pat::Brocade, TM, 0xefe8d8, Pat::Cloth, 0, 0xf0c24c, 0x5a2a22, Fur | Trim | Medal | Belt | Gem,
            Fur | Trim | Gem | Collar},
        /*President*/
        {CoatS, CoatS, Pants, Skirt, 0x2e3a58, Pat::Cloth, 0, 0x2e3a58, Pat::Cloth, 0, 0xc9c5bd, 0x1e1e22, Lapel | Tie | Sash | Medal,
            Lapel | Sash | Medal},
        /*Overseer*/
        {Exo, Exo, Robe, Robe, 0xf2f4f8, Pat::Panel, 0, 0xc9c5bd, Pat::Holo, TMH, 0xf0c24c, 0xe8ecf0, Glow | Trim | Pauld | Gem,
            Glow | Trim | Pauld | Gem},
        /*Militia*/ {Long, Long, Pants, Pants, 0xc9c5bd, Pat::Quilt, TMH, 0x7a6248, Pat::Cloth, 0, 0x5e4228, 0x5a3f28, Belt | Straps, Belt | Straps},
        /*Archer*/
        {Vest, Vest, Slim, Slim, 0x5a7a44, Pat::Leather, 0, 0x6a5438, Pat::Cloth, 0, 0xc9c5bd, 0x5a3f28, Belt | Scarf | Gloves | Straps,
            Belt | Scarf | Gloves | Straps},
        /*Swordsman*/
        {Mail, Mail, Pants, Pants, 0xa8b0b8, Pat::Chain, 0, 0x5a4a3c, Pat::Leather, 0, 0xc9c5bd, 0x4a3828, Tabard | Belt | Pauld | Gloves,
            Tabard | Belt | Pauld | Gloves},
        /*Knight*/
        {Plate, Plate, Pants, Pants, 0xc8d0d8, Pat::Plate, 0, 0xb8c0c8, Pat::Plate, 0, 0xc9c5bd, 0xb0b8c0, Pauld | Tabard | Knee | Gloves | Belt,
            Pauld | Tabard | Knee | Gloves | Belt},
        /*Musketeer*/
        {CoatL, CoatL, Slim, Slim, 0xc9c5bd, Pat::Cloth, TM, 0xf0ece2, Pat::Cloth, 0, 0xf4f0e8, 0x26262a, Cross | Buttons | Epaul | Collar,
            Cross | Buttons | Epaul | Collar},
        /*Soldier*/
        {Long, Long, Pants, Pants, 0x6f7a52, Pat::Camo, 0, 0x6f7a52, Pat::Camo, 0, 0xc9c5bd, 0x2e2a26, HiVis | Tools | Knee | Gloves,
            HiVis | Tools | Knee | Gloves},
        /*Exo*/
        {Exo, Exo, Slim, Slim, 0xc9c5bd, Pat::Panel, TMH, 0x3a404a, Pat::Carbon, 0, 0x6af0ff, 0x50565f, Glow | Pauld | Knee | Gloves,
            Glow | Pauld | Knee | Gloves},
        /*Mage*/
        {Long, Long, Robe, Robe, 0xc9c5bd, Pat::Cloth, TM, 0xc9c5bd, Pat::Cloth, TMH, 0xf0d070, 0x4a3626, Gem | Trim | StarsF | Belt | Shawl,
            Gem | Trim | StarsF | Belt | Shawl},
        /*General*/
        {CoatS, CoatS, Pants, Skirt, 0x35405a, Pat::Cloth, 0, 0x2c3448, Pat::Cloth, 0, 0xc9c5bd, 0x1e1e22, Epaul | Sash | Medal | Buttons | Belt,
            Epaul | Sash | Medal | Buttons | Belt},
    };
    return T[(int)o];
}

struct SkinSet {
    M skin, dark, eyeW, eye, mouth;
};
static SkinSet skinSet(Grid& g, int race) {
    constexpr Pat P[RACES] = {Pat::Skin, Pat::Skin, Pat::Skin, Pat::Skin, Pat::Scale, Pat::Skin, Pat::Skin, Pat::Panel};
    constexpr u32 E[RACES] = {0x2a2430, 0x1f5a3a, 0x3a2c20, 0x7a1c10, 0xb8860a, 0x4a2a5a, 0x0a4a6a, 0x5af0ff};
    SkinSet s;
    s.skin = mkm(g, 0xdcdcdc, P[race], CODE_SKIN, 0xb0b0b0, race == 4 ? .8f : 1.f, race == 7 ? .5f : (race == 6 ? .35f : 0.f), .025f);
    s.dark = mkm(g, 0xb8b8b8, P[race], CODE_SKIN, 0x909090, race == 4 ? .8f : 1.f, 0, .02f);
    s.eyeW = mkm(g, race == 4 ? 0xf0d060 : 0xfafafa);
    s.eye = race == 7 ? mkm(g, E[7], Pat::Plain, CODE_EMIS | 1) : mkm(g, E[race]);
    s.mouth = mkm(g, race == 4 ? 0x5a7a50 : 0x9a5248);
    return s;
}

// 頭 (中心を fig.o に置いて呼ぶ)
static void headModel(Fig& f, int race, int sex, bool child, f32 hr, f32 hz, const SkinSet& s, Dir d) {
    Grid& g = f.g;
    f32 px = f.px(), z = hr * hz;
    f.ell(0, 0, 0, hr * .98f, hr * .94f, z, s.skin);
    if (race == 3)
        f.ell(hr * .12f, 0, -z * .42f, hr * .90f, hr * .82f, z * .58f, s.skin);  // 張った顎
    else
        f.ell(hr * .06f, 0, -z * .34f, hr * .82f, hr * .74f, z * .66f, s.skin);
    if (race == 4) {
        f.ell(hr * .82f, 0, -z * .20f, hr * .52f, hr * .50f, z * .40f, s.skin);
        f.ell(hr * 1.0f, 0, -z * .32f, hr * .36f, hr * .42f, z * .20f, s.dark);
        for (f32 q : {-1.f, 1.f}) f.box(hr * 1.24f, q * hr * .20f - px * .5f, -z * .06f, hr * 1.36f, q * hr * .20f + px * .5f, z * .06f, s.mouth);
    }
    if (race == 7) {
        M vis = mkm(g, 0x20262e, Pat::Plain, 0, 0, 1, .8f);
        f.box(hr * .55f, -hr * .74f, -z * .10f, hr * 1.02f, hr * .74f, z * .34f, vis);
        f.box(-hr * .2f, -hr * 1.08f, -z * .25f, hr * .2f, hr * 1.08f, z * .25f, s.dark);
    }
    if (d != Dir::N) {  // 顔
        // 1 ボクセル単位で置く。細かい解像度 (R > 40) では白目・虹彩・まつげ・眉まで描く
        const bool fine = g.R > 40;
        f32 u = px, ey = hr * (race == 4 ? .54f : .44f), ez = z * (child ? -.10f : -.02f);
        M brow = mkm(g, 0x8a8a8a, Pat::Plain, CODE_HAIR), lash = mkm(g, 0x3a2a26);
        auto surf = [&](f32 r, f32 uu) { return hr * .98f * std::sqrt(tmax(.02f, 1 - sq(r / (hr * .94f)) - sq(uu / z))); };
        for (f32 q : {-1.f, 1.f}) {
            f32 c = std::round(q * ey / u - .5f) * u + u * .5f;  // ボクセル格子に合わせる
            if (fine) {
                f32 w = u * 1.5f, hh = u * (child ? 4 : 3), fr = surf(std::fabs(c), ez) - u * 2.5f;
                f.box(fr, c - w, ez, hr * 1.2f > fr + u * 3.2f ? fr + u * 3.2f : hr * 1.2f, c + w, ez + hh, s.eyeW);
                f.box(fr, c - q * u * .5f - u, ez, fr + u * 3.7f, c - q * u * .5f + u, ez + hh, s.eye);
                f.box(fr, c - q * u * .5f - u * .5f + u * .5f, ez + hh - u, fr + u * 4.0f, c - q * u * .5f + u, ez + hh, mkm(g, 0xffffff));
                f.box(fr, c - w, ez + hh, fr + u * 4.0f, c + w, ez + hh + u, sex || child ? lash : s.dark);
                if (race != 4 && race != 7) f.box(fr - u, c - w - u * .5f, ez + hh + u * 2, fr + u * 3.4f, c + w + u * .5f, ez + hh + u * 3, brow);
            } else {
                f32 fr = surf(std::fabs(c), ez) - u * 2;
                f.box(fr, c - u * .5f, ez, fr + u * 2.9f, c + u * .5f, ez + u * 2, s.eye);
            }
        }
        if (d == Dir::E) {  // 横顔: 手前側の側面にも目を置く
            f32 c = std::round(hr * .50f / u - .5f) * u, r1 = hr * .94f * std::sqrt(tmax(.02f, 1 - sq((c + u) / hr)));
            f.box(c, r1 - u * 2.5f, ez, c + u * (fine ? 3.f : 1.f), r1 + u * .9f, ez + u * (fine ? 3.f : 2.f), s.eye);
            if (fine) {
                f.box(c, r1 - u * 2.5f, ez, c + u, r1 + u * 1.0f, ez + u * 3, s.eyeW);
                f.box(c - u, r1 - u * 2.5f, ez + u * 5, c + u * 3, r1 + u * .9f, ez + u * 6, brow);
            }
        }
        if (race != 4 && race != 7) {
            f32 nz = race == 2 ? .28f : .14f;
            f.ell(hr * .98f, 0, -z * .20f, hr * nz, hr * nz * .8f, z * nz, s.dark);
            if (fine) f.box(hr * .5f, -hr * .24f, -z * .54f, hr * .97f, hr * .24f, -z * .54f + u, s.mouth);
            if (fine && (sex == 1 || child)) {
                M ck = mkm(g, 0xf0a898, Pat::Plain, 0);
                for (f32 q : {-1.f, 1.f})
                    f.box(hr * .3f, q * hr * .60f - u, -z * .34f, surf(hr * .6f, -z * .34f) + u * .6f, q * hr * .60f + u, -z * .34f + u, ck);
            }
        }
        if (race == 3)
            for (f32 q : {-1.f, 1.f})
                f.beam({hr * .92f, q * hr * .34f, -z * .60f}, {hr * 1.06f, q * hr * .38f, -z * .26f}, px * (fine ? 1.3f : .7f), mkm(g, 0xf4ecd8),
                    px * .3f);  // 下顎の牙
    }
    // 耳
    if (race == 0 || race == 2 || race == 3)
        for (f32 q : {-1.f, 1.f}) f.ell(-hr * .05f, q * hr * .98f, -z * .02f, hr * .20f, hr * .14f, z * .24f, s.dark);
    if (race == 1)
        for (f32 q : {-1.f, 1.f}) f.beam({0, q * hr * .86f, 0}, {-hr * .55f, q * hr * 1.95f, z * .48f}, hr * .20f, s.skin, px * .3f);  // 長い耳
    if (race == 5) {
        M ot = mkm(g, 0x9a9a9a, Pat::Fur, CODE_HAIR), in = mkm(g, 0xe8a8a0);
        for (f32 q : {-1.f, 1.f}) {
            f.beam({0, q * hr * .55f, z * .72f}, {-hr * .05f, q * hr * .82f, z * 1.62f}, hr * .32f, ot, px * .4f);
            if (d != Dir::N) f.beam({hr * .16f, q * hr * .56f, z * .84f}, {hr * .10f, q * hr * .74f, z * 1.36f}, hr * .15f, in, px * .3f);
        }
    }
    if (race == 6) {
        M fin = mkm(g, 0xd0d0d0, Pat::Shellrib, CODE_DYE2 + 5, 0x808080);
        for (f32 q : {-1.f, 1.f})
            f.fill({-hr * .9f, q > 0 ? hr * .8f : -hr * 1.9f, -z * .5f}, {hr * .3f, q > 0 ? hr * 1.9f : -hr * .8f, z * .8f}, [&](vec3 p) {
                f32 a = (std::fabs(p.y) - hr * .8f) / (hr * 1.05f), h2 = std::fabs(p.z - z * .15f) / z;
                return a > 0 && a < 1 && h2 < .16f + a * .44f && std::fabs(p.x + hr * .2f + a * hr * .35f) < px * .9f ? (int)fin : -1;
            });
    }
}

void body(Grid& g, int race, int sex, Outfit of, Dir d, int frame) {
    const bool child = of == Outfit::ChildA || of == Outfit::ChildB;
    const BodyShape b = bodyShape(race, sex, child);
    const OD& od = outfitDef(of);
    Pose p = poseOf(race, sex, child, (int)d, frame == 7 ? 0 : frame);
    Fig f(g, d);
    f.sy = USY;
    const Up up = sex ? od.upF : od.upM;
    const Low lo = sex ? od.loF : od.loM;
    const u32 fl = sex ? od.flF : od.fl;
    SkinSet s = skinSet(g, race);
    M m0 = mkm(g, od.c0, od.p0, od.k0, of == Outfit::Fisher ? 0x3f6a9a : (of == Outfit::Farmer ? 0x8a8a8a : 0), of == Outfit::Fisher ? .35f : .8f,
        od.p0 == Pat::Plate || od.p0 == Pat::Chain || od.p0 == Pat::Panel ? .6f : 0.f);
    M m1 = mkm(g, od.c1, od.p1, od.k1, 0, .8f, od.p1 == Pat::Plate ? .6f : 0.f);
    bool teamTrim = od.c2 == 0xc9c5bd;
    M m2 = fl & Glow ? mkm(g, od.c2 == 0xf0c24c ? 0x8af0ff : od.c2, Pat::Plain, CODE_EMIS | 1) : mkm(g, od.c2, Pat::Cloth, teamTrim ? TM : 0);
    M gold = (fl & (Trim | Medal | Epaul | Buttons | Gem)) ? mkm(g, 0xf0c24c, Pat::Metal, 0, 0, 1, .5f) : m2;
    M bt = od.boots ? mkm(g, od.boots, Pat::Leather, 0, 0, 1, .2f) : s.skin;
    M belt = mkm(g, 0x4a3424, Pat::Leather);
    M glv = fl & Gloves ? mkm(g, od.p0 == Pat::Plate || of == Outfit::Exo ? od.boots : 0x5a4434, od.p0 == Pat::Plate ? Pat::Plate : Pat::Leather)
                        : s.skin;
    const f32 px = f.px(), torso = b.h * .30f, legH = p.hip.z;
    auto L = [&](vec3 w) { return f.loc(w); };
    vec3 hip = L(p.hip), ch = L(p.chest), hd = L(p.head), hL = L(p.handL), hR = L(p.handR), eL = L(p.elbL), eR = L(p.elbR), fL = L(p.footL),
         fR = L(p.footR), kL = L(p.kneeL), kR = L(p.kneeR);
    f32 sh = b.shoulder, wa = b.shoulder * (sex ? .66f : .80f), bk = b.bulk;
    // ---- 尾
    if (race == 4) {
        vec3 q{hip.x - bk * .6f, 0, hip.z};
        for (int i = 1; i <= 5; i++) {
            f32 u = (f32)i / 5.f;
            vec3 e{hip.x - bk * .6f - u * b.h * .34f, std::sin(u * 2.4f) * .06f * b.h, hip.z * (1 - u * .82f) + .02f};
            f.beam(q, e, b.limb * (1.35f - u), s.skin, b.limb * (1.15f - u));
            q = e;
        }
    }
    if (race == 5) {
        M ot = mkm(g, 0xa0a0a0, Pat::Fur, CODE_HAIR), tp = mkm(g, 0xf4f0e8, Pat::Fur);
        vec3 q{hip.x - bk * .7f, 0, hip.z + .02f};
        for (int i = 1; i <= 5; i++) {
            f32 u = (f32)i / 5.f;
            vec3 e{hip.x - bk * .7f - b.h * .22f * std::sin(u * 1.7f), .07f * b.h * std::sin(u * 3 + (f32)frame * .5f),
                hip.z + b.h * (.02f + .26f * u * u)};
            f.beam(q, e, b.limb * (.9f + std::sin(u * PI) * .7f), i == 5 ? tp : ot, b.limb * (.9f + std::sin(u * PI) * .6f));
            q = e;
        }
    }
    // ---- 脚
    M legM = lo == Pants || lo == Slim || lo == Puff ? m1 : s.skin;
    bool stock = (of == Outfit::Suit || of == Outfit::President || of == Outfit::General || of == Outfit::Cook) && sex;
    if (stock) legM = mkm(g, 0x4a4048, Pat::Cloth);
    f32 lr = b.limb * (lo == Slim ? .95f : (lo == Puff ? 1.65f : 1.18f));
    for (int i = 0; i < 2; i++) {
        vec3 fo = i ? fR : fL, kn = i ? kR : kL, h0{hip.x, (i ? 1.f : -1.f) * b.hip * .58f, hip.z};
        fo.z += b.limb * .7f;
        f.beam(h0, kn, lr * 1.08f, legM, lr);
        f.beam(kn, {fo.x, fo.y, fo.z + b.limb * .3f}, lr * (lo == Puff ? .95f : 1.f), legM, lr * (lo == Puff ? .7f : .86f));
        if (lo == Shorts) f.beam(h0, lerp(h0, kn, .92f), lr * 1.25f, m1, lr * 1.30f);
        if (od.boots) {
            f32 bh = of == Outfit::Casual || of == Outfit::ChildB || of == Outfit::Suit || of == Outfit::President ? .28f : .62f;
            f.beam({fo.x, fo.y, fo.z}, lerp(vec3{fo.x, fo.y, fo.z}, kn, bh), b.limb * 1.22f, bt, b.limb * 1.24f);
        }
        f.ell(fo.x + b.limb * .55f, fo.y, fo.z - b.limb * .05f, b.limb * 1.65f, b.limb * 1.05f, b.limb * .85f, bt);
        if (fl & Knee) f.ell(kn.x + b.limb * .5f, kn.y, kn.z, b.limb * 1.0f, b.limb * 1.05f, b.limb * 1.1f, od.p0 == Pat::Plate ? m0 : belt);
    }
    // ---- 胴
    M top = up == Bare || up == Wrap ? s.skin : m0, vestIn = up == Vest ? mkm(g, 0xf2ece0, Pat::Cloth) : top;
    f.barrel(hip.x, 0, hip.z - b.h * .035f, hip.z + torso * .42f, bk * 1.0f, b.hip * 1.18f, bk * .92f, wa,
        up == Bare || up == Wrap
            ? s.skin
            : (lo == Robe || up == Long || up == CoatS || up == CoatL || up == Mail || up == Plate || up == Exo || up == Tee ? m0 : vestIn));
    f.barrel(lerp(hip.x, ch.x, .5f), 0, hip.z + torso * .36f, hip.z + torso * .80f, bk * .94f, wa, bk * 1.08f, sh * .98f, top);
    f.barrel(ch.x, 0, hip.z + torso * .78f, hip.z + torso * 1.06f, bk * 1.08f, sh * .98f, bk * .62f, sh * .52f, top);
    if (sex == 1 && !child)
        f.ell(ch.x + bk * .52f, 0, hip.z + torso * .66f, bk * .72f, sh * .66f, torso * .22f, up == Wrap ? m0 : top);  // 女性の胸元 (服の形)
    if (up == Wrap) {                                                                                                 // 斜め掛けの毛皮
        f.fill({-bk * 1.6f, -sh * 1.2f, hip.z - .03f}, {bk * 1.8f, sh * 1.2f, hip.z + torso * 1.1f}, [&](vec3 q) {
            f32 t = (q.z - hip.z) / torso;
            vec3 w = f.at(q.x, q.y, q.z);
            u8 c = g.get((int)((w.x - g.lo.x) * g.R), (int)((w.y - g.lo.y) * g.R), (int)((w.z - g.lo.z) * g.R));
            return c == s.skin && (sex ? t < .84f : q.y * 1.f / sh > -1.0f + t * 1.05f - .15f) && t < 1.05f ? (int)m0 : -1;
        });
    }
    f.beam({ch.x, 0, hip.z + torso * .98f}, {hd.x, 0, hd.z - b.head * .6f}, b.limb * 1.05f, s.dark);  // 首
    // ---- 腕
    for (int i = 0; i < 2; i++) {
        f32 q = i ? 1.f : -1.f;
        vec3 h0{ch.x, q * sh * .96f, hip.z + torso * .90f}, el = i ? eR : eL, ha = i ? hR : hL;
        bool sleeveL = up == Long || up == CoatS || up == CoatL || up == Mail || up == Plate || up == Exo || up == Vest, sleeveS = up == Tee;
        M sl = up == Vest ? vestIn : m0;
        f32 ar = b.limb * (race == 3 ? 1.12f : 1.f);
        f.beam(h0, el, ar * 1.08f, sleeveL || sleeveS ? sl : s.skin, ar);
        f.beam(el, ha, ar * .98f, sleeveL ? sl : s.skin, ar * (lo == Robe ? 1.25f : .86f));
        if (sleeveS) f.beam(h0, lerp(h0, el, .8f), ar * 1.22f, sl, ar * 1.2f);
        f.ell(h0.x, h0.y, h0.z, ar * 1.25f, ar * 1.2f, ar * 1.2f, sleeveL || sleeveS ? sl : s.skin);
        f.ell(ha.x, ha.y, ha.z, ar * 1.08f, ar * .98f, ar * 1.05f, glv);
        if (fl & Pauld) {
            M pm = of == Outfit::Exo || of == Outfit::Overseer
                ? m0
                : mkm(g, of == Outfit::Guard ? 0x8a6a48 : 0xc0c8d0, of == Outfit::Guard ? Pat::Leather : Pat::Plate, 0, 0, 1, .5f);
            f.ell(h0.x, h0.y + q * ar * .25f, h0.z + ar * .35f, ar * 1.9f, ar * 1.6f, ar * 1.35f, pm);
            f.ell(h0.x, h0.y + q * ar * .3f, h0.z - ar * .55f, ar * 1.55f, ar * 1.35f, ar * .55f, m2);
        }
        if (fl & Epaul) {
            f.box(h0.x - ar * 1.1f, h0.y - ar * 1.2f, h0.z + ar * .75f, h0.x + ar * 1.1f, h0.y + ar * 1.3f, h0.z + ar * 1.35f, gold);
            f.box(h0.x - ar * 1.2f, h0.y + (q > 0 ? ar * .9f : -ar * 1.5f), h0.z + ar * .1f, h0.x + ar * 1.2f, h0.y + (q > 0 ? ar * 1.5f : -ar * .9f),
                h0.z + ar * .9f, gold);
        }
        if (fl & Trim) f.beam(lerp(ha, el, .22f), lerp(ha, el, .40f), ar * 1.16f, gold);
        if (fl & Glow) f.beam(lerp(el, ha, .1f), lerp(el, ha, .3f), ar * 1.12f, m2);
        if ((fl & HiVis) && of == Outfit::Soldier) f.beam(lerp(h0, el, .5f), lerp(h0, el, .85f), ar * 1.2f, m2);  // 国章の腕章
    }
    // ---- 下半身の布
    const f32 swing = frame >= 1 && frame <= 4 ? .02f : 0.f;
    if (lo == Robe) {
        f.barrel(hip.x * .5f, 0, b.limb * .5f, hip.z + torso * .30f, bk * 1.75f + swing, b.hip * 1.75f, bk * .95f, wa, m1);
        if (of == Outfit::Overseer) f.box(bk * 1.0f, -b.hip * .5f, b.limb * .5f, bk * 1.9f, b.hip * .5f, hip.z, m0);
        if (fl & Trim) f.barrel(hip.x * .5f, 0, b.limb * .4f, b.limb * 1.5f, bk * 1.82f + swing, b.hip * 1.82f, bk * 1.76f, b.hip * 1.74f, gold);
    }
    if (lo == LongSkirt) {
        f.barrel(hip.x * .5f, 0, b.limb * 1.1f, hip.z + torso * .22f, bk * 1.95f + swing, b.hip * 1.95f, bk * .92f, wa * 1.02f,
            od.loM == Pants && of != Outfit::Merchant ? (of == Outfit::Shirt || of == Outfit::Farmer ? m1 : m0)
                                                      : (of == Outfit::King || of == Outfit::Noble || of == Outfit::Dress ? m0 : m1),
            .012f);
        if (fl & Trim)
            f.barrel(hip.x * .5f, 0, b.limb * 1.0f, b.limb * 1.9f, bk * 2.02f + swing, b.hip * 2.02f, bk * 1.98f, b.hip * 1.96f,
                of == Outfit::Dress ? m2 : gold);
    }
    if (lo == Skirt || lo == Mini)
        f.barrel(hip.x * .7f, 0, hip.z * (lo == Mini ? .62f : .46f), hip.z + torso * .16f, bk * 1.55f + swing, b.hip * 1.55f, bk * .94f, wa * 1.04f,
            m1, .006f);
    if (lo == Loin) {
        f.box(-bk * 1.15f, -b.hip * .95f, hip.z - b.h * .02f, bk * 1.2f, b.hip * .95f, hip.z + torso * .16f, m1);
        f.box(bk * .7f, -b.hip * .5f, hip.z * .42f, bk * 1.28f, b.hip * .5f, hip.z, m1);
        f.box(-bk * 1.28f, -b.hip * .5f, hip.z * .42f, -bk * .7f, b.hip * .5f, hip.z, m1);
    }
    if (up == CoatL)
        f.fill({-bk * 2.0f, -b.hip * 1.8f, hip.z * .28f}, {bk * 2.0f, b.hip * 1.8f, hip.z + torso * .24f}, [&](vec3 q) {
            f32 t = (q.z - hip.z * .28f) / (hip.z * .72f + torso * .24f), rf = lerp(bk * 1.75f, bk * 1.05f, t),
                rr = lerp(b.hip * 1.62f, wa * 1.03f, t), e = sq((q.x - hip.x * t) / rf) + sq(q.y / rr);
            return e <= 1 && e > .55f && !(q.x > 0 && std::fabs(q.y) < b.hip * .34f * (1.1f - t)) ? (int)m0 : -1;
        });
    if (up == CoatS || up == Vest || (up == Long && lo != Robe && lo != LongSkirt))
        f.barrel(hip.x, 0, hip.z - b.h * (up == Long ? .10f : .05f), hip.z + torso * .10f, bk * 1.16f, b.hip * 1.26f, bk * 1.0f, wa * 1.04f, m0);
    if (up == Vest)
        f.fill({-bk * 1.4f, -sh * 1.1f, hip.z}, {bk * 1.6f, sh * 1.1f, hip.z + torso}, [&](vec3 q) {
            vec3 w = f.at(q.x, q.y, q.z);
            int c = g.get((int)((w.x - g.lo.x) * g.R), (int)((w.y - g.lo.y) * g.R), (int)((w.z - g.lo.z) * g.R));
            return c == top && q.x > 0 && std::fabs(q.y) < px * .8f + (q.z - hip.z) * .22f ? (int)vestIn : -1;
        });
    if (up == Plate) {
        f.ell(ch.x + bk * .22f, 0, hip.z + torso * .62f, bk * 1.15f, sh * .84f, torso * .40f, m0);
        for (int i = 0; i < 2; i++)
            f.barrel(hip.x, 0, hip.z - b.h * (.02f + .035f * (f32)i), hip.z + b.h * (.02f - .035f * (f32)i), bk * 1.32f, b.hip * 1.42f, bk * 1.22f,
                b.hip * 1.30f, i ? m1 : m0);
    }
    if (up == Exo) {
        f.rbox(ch.x - bk * 1.2f, -sh * .80f, hip.z + torso * .34f, ch.x + bk * 1.32f, sh * .80f, hip.z + torso * .98f, bk * .5f, m0);
        f.box(ch.x + bk * 1.1f, -sh * .42f, hip.z + torso * .66f, ch.x + bk * 1.36f, sh * .42f, hip.z + torso * .66f + px, m2);
        f.ell(ch.x + bk * 1.26f, 0, hip.z + torso * .52f, bk * .24f, bk * .34f, bk * .34f, m2);
    }
    // ---- 付属品 (胴の正面 fx に置く)
    f32 fx = ch.x + bk * 1.02f, zt = hip.z + torso, zb = hip.z;
    auto shirtFront = [&](f32 w0, f32 w1, f32 z0, f32 z1, M m, f32 dd = 0) {
        f.fill({bk * .3f, -sh, z0}, {fx + bk * .5f, sh, z1}, [&](vec3 q) {
            vec3 w = f.at(q.x + px * (1 + dd), q.y, q.z), v = f.at(q.x - px, q.y, q.z);
            f32 t = (q.z - z0) / (z1 - z0);
            if (q.z < z0 || q.z > z1 || std::fabs(q.y) > lerp(w0, w1, t)) return -1;
            auto G = [&](vec3 a) { return g.get((int)((a.x - g.lo.x) * g.R), (int)((a.y - g.lo.y) * g.R), (int)((a.z - g.lo.z) * g.R)); };
            return !G(w) && G(v) ? (int)m : -1;
        });
    };
    if (fl & Tabard) {
        f.box(-bk * 1.34f, -sh * .52f, hip.z * .45f, -bk * .9f, sh * .52f, zt - .01f, m2);
        f.fill({bk * .6f, -sh * .56f, hip.z * .42f}, {fx + bk * .42f, sh * .56f, zt}, [&](vec3 q) {
            return q.x > lerp(bk * 1.05f, fx, sat((q.z - zb) / torso)) && std::fabs(q.y) < sh * .54f && q.z > hip.z * .42f + std::fabs(q.y) * .5f
                ? (int)m2
                : -1;
        });
        M em = mkm(g, 0xf0d890, Pat::Plain);
        f.box(fx + bk * .2f, -px, zb + torso * .40f, fx + bk * .62f, px, zb + torso * .74f, em);
        f.box(fx + bk * .2f, -px * 2, zb + torso * .54f, fx + bk * .62f, px * 2, zb + torso * .54f + px * 1.4f, em);
    }
    if (fl & Lapel) {
        M wh = mkm(g, 0xf6f4f0, Pat::Cloth);
        shirtFront(px * .6f, sh * .36f, zb + torso * .42f, zt * 1.0f, of == Outfit::Doctor ? m2 : wh);
    }
    if (fl & Tie) {
        M t = mkm(g, 0xc84038, Pat::Cloth, D2);
        f.box(fx - bk * .3f, -px * .7f, zb + torso * .42f, fx + px * 1.2f, px * .7f, zt * .985f, t);
    }
    if (fl & Collar)
        f.barrel(ch.x, 0, zt - torso * .02f, zt + torso * .16f, b.head * .52f, b.head * .52f, b.head * .66f, b.head * .66f, fl & Glow ? m0 : m2);
    if (fl & Buttons)
        for (int i = 0; i < 4; i++)
            f.box(fx - bk * .3f, -px * .5f, zb + torso * (.18f + .20f * (f32)i), fx + bk * .24f, px * .5f, zb + torso * (.18f + .20f * (f32)i) + px,
                gold);
    if (fl & Straps)
        for (f32 q : {-1.f, 1.f}) {
            if (of == Outfit::Militia || of == Outfit::Archer) {
                if (q > 0)
                    for (int i = 0; i < 9; i++) {
                        f32 t = (f32)i / 8.f;
                        f.ell(fx - bk * .06f, lerp(-sh * .7f, wa * .7f, t), lerp(zt - .01f, zb + .02f, t), px * 1.1f, px * 1.1f, px * 1.4f, belt);
                    }
            } else {
                shirtFront(0, 0, 0, 0, belt);
                f.box(bk * .7f, q * sh * .48f - px * .8f, zb, fx + px * .9f, q * sh * .48f + px * .8f, zt * .985f, of == Outfit::Shirt ? belt : m2);
                f.box(-bk * 1.2f, q * sh * .48f - px * .8f, zb, -bk * .7f, q * sh * .48f + px * .8f, zt * .98f, of == Outfit::Shirt ? belt : m2);
            }
        }
    if ((of == Outfit::Farmer || of == Outfit::Fisher))
        f.box(bk * .5f, -sh * .48f, zb - .01f, fx + px * .8f, sh * .48f, zb + torso * .58f, of == Outfit::Farmer ? m2 : m1);  // 胸当て
    if (fl & Apron) {
        M ap = of == Outfit::Smith ? mkm(g, 0x7a4e30, Pat::Leather) : mkm(g, 0xf6f2e8, Pat::Cloth);
        f32 r0 = lo == LongSkirt ? bk * 1.95f : (lo == Mini || lo == Skirt ? bk * 1.6f : bk * 1.35f);
        f.fill({0, -b.hip * 1.1f, hip.z * .30f}, {r0 + .05f, b.hip * 1.1f, zb + torso * .72f}, [&](vec3 q) {
            f32 t = sat((zb + torso * .15f - q.z) / hip.z), surf = lerp(bk * 1.0f, r0, t) + px * .4f;
            if (q.z > zb + torso * .15f && std::fabs(q.y) > sh * .46f) return -1;
            f32 rr = b.hip * (1.0f + t * .5f);
            return q.x > surf * std::sqrt(tmax(0.f, 1 - sq(q.y / (rr * 1.35f)))) - px * .4f
                    && q.x < surf * std::sqrt(tmax(0.f, 1 - sq(q.y / (rr * 1.35f)))) + px * 1.1f
                ? (int)ap
                : -1;
        });
    }
    if (fl & Belt) {
        f.barrel(hip.x, 0, zb + torso * .10f, zb + torso * .10f + px * 1.6f, bk * 1.12f, wa * 1.12f, bk * 1.12f, wa * 1.12f, belt);
        f.box(bk * .9f, -px, zb + torso * .09f, bk * 1.3f, px, zb + torso * .10f + px * 1.8f, mkm(g, 0xd8b25a, Pat::Metal));
    }
    if (fl & Sash) {
        bool waist = of == Outfit::Merchant;
        if (waist)
            f.barrel(hip.x, 0, zb + torso * .02f, zb + torso * .26f, bk * 1.2f, wa * 1.18f, bk * 1.14f, wa * 1.12f, mkm(g, 0xd85a3a, Pat::Cloth, D2));
        else if (of == Outfit::Priest) {
            for (f32 q : {-1.f, 1.f}) f.box(bk * .8f, q * sh * .36f - px, hip.z * .45f, bk * 1.72f, q * sh * .36f + px, zt * .98f, m2);
        } else
            for (int i = 0; i < 12; i++) {
                f32 t = (f32)i / 11.f;
                f.ell(fx - bk * .06f, lerp(sh * .74f, -wa * .8f, t), lerp(zt * .985f, zb + .015f, t), px * 1.3f, px * 1.4f, px * 1.7f, m2);
                f.ell(-bk * 1.0f, lerp(sh * .74f, -wa * .8f, t), lerp(zt * .985f, zb + .015f, t), px * 1.2f, px * 1.4f, px * 1.7f, m2);
            }
    }
    if (fl & Cross)
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < 12; i++) {
                f32 t = (f32)i / 11.f, q = k ? 1.f : -1.f;
                f.ell(fx - bk * .05f, q * lerp(sh * .70f, -wa * .7f, t), lerp(zt * .98f, zb + .03f, t), px * 1.1f, px * .9f, px * 1.2f, m2);
            }
    if (fl & Emblem) f.box(fx - bk * .4f, -sh * .30f, zb + torso * .46f, fx + bk * .12f, sh * .30f, zb + torso * .74f, m2);
    if ((fl & Stripes) && of != Outfit::Fisher)
        for (int i = 0; i < 2; i++)
            f.barrel(ch.x, 0, zb + torso * (.34f + .24f * (f32)i), zb + torso * (.34f + .24f * (f32)i) + px, bk * 1.10f, sh * .96f, bk * 1.10f,
                sh * .98f, m2);
    if (fl & HiVis) {
        M v = of == Outfit::Soldier ? mkm(g, 0x4f5a3e, Pat::Quilt) : m0, rf = of == Outfit::Soldier ? mkm(g, 0x3c4430, Pat::Leather) : m2;
        f.barrel(ch.x, 0, zb + torso * .10f, zb + torso * .90f, bk * 1.26f, wa * 1.12f, bk * 1.30f, sh * .92f, v);
        if (of == Outfit::Soldier)
            for (int i = 0; i < 3; i++)
                f.box(bk * 1.0f, -sh * .60f + (f32)i * sh * .42f, zb + torso * .20f, bk * 1.55f, -sh * .26f + (f32)i * sh * .42f, zb + torso * .46f,
                    rf);
        else {
            f.barrel(ch.x, 0, zb + torso * .36f, zb + torso * .36f + px * 1.5f, bk * 1.34f, sh * 1.0f, bk * 1.34f, sh * 1.0f, rf);
            for (f32 q : {-1.f, 1.f}) f.box(-bk * 1.3f, q * sh * .5f - px, zb + torso * .4f, bk * 1.42f, q * sh * .5f + px, zb + torso * .88f, rf);
        }
    }
    if (fl & Tools) {
        f.barrel(hip.x, 0, zb + torso * .02f, zb + torso * .02f + px * 2, bk * 1.25f, wa * 1.18f, bk * 1.25f, wa * 1.18f, belt);
        for (f32 q : {-1.f, 1.f})
            f.box(-bk * .3f, q * b.hip * 1.35f - px * 1.4f, zb - .06f * b.h, bk * .6f, q * b.hip * 1.35f + px * 1.4f, zb + torso * .06f, belt);
    }
    if (fl & Pouch) {
        f.ell(bk * .4f, b.hip * 1.35f, zb - .02f, bk * .5f, px * 1.8f, .045f * b.h, belt);
    }
    if (fl & Shawl) {
        f.barrel(ch.x, 0, zb + torso * .74f, zt + torso * .08f, bk * 1.5f, sh * 1.24f, bk * .7f, sh * .56f, m2);
        for (f32 q : {-1.f, 1.f}) f.box(bk * .6f, q * sh * .34f - px, zb + torso * .10f, bk * 1.46f, q * sh * .34f + px, zb + torso * .8f, m2);
    }
    if (fl & Fur) {
        M fu = mkm(g, of == Outfit::King ? 0xf8f6f0 : 0x8a6a4a, Pat::Fur, 0, 0x3a3a3a);
        f.barrel(ch.x, 0, zb + torso * .80f, zt + torso * .12f, bk * 1.5f, sh * 1.20f, bk * .8f, sh * .60f, fu);
        if (of == Outfit::King && up == CoatL)
            for (f32 q : {-1.f, 1.f}) f.box(bk * .8f, q * b.hip * .52f - px, hip.z * .3f, bk * 1.7f, q * b.hip * .52f + px, zb + torso * .82f, fu);
        if (of == Outfit::Chief)
            for (f32 q : {-1.f, 1.f}) f.ell(ch.x, q * sh * 1.0f, zt - .01f, bk * .9f, sh * .34f, torso * .20f, fu);
    }
    if (fl & Bones) {
        M bo = mkm(g, 0xf0e6cc);
        for (int i = -3; i <= 3; i++) {
            f32 a = (f32)i / 3.f;
            f.ell(fx + bk * .1f - std::fabs(a) * bk * .3f, a * sh * .50f, zt - torso * (.20f - sq(a) * .16f), px * .8f, px * .8f,
                px * (1.1f + (f32)(i & 1) * .7f), i == 0 ? m2 : bo);
        }
    }
    if (fl & Paint) {
        M pt = mkm(g, 0xf4efe0, Pat::Plain);
        for (f32 q : {-1.f, 1.f})
            f.box(fx - bk * .4f, q * sh * .4f - px * .5f, zb + torso * .35f, fx + bk * .1f, q * sh * .4f + px * .5f, zb + torso * .7f, pt);
    }
    if (fl & Scarf)
        f.barrel(ch.x, 0, zt - torso * .04f, zt + torso * .18f, b.head * .74f, b.head * .74f, b.head * .66f, b.head * .66f, m2),
            f.box(bk * .8f, sh * .1f, zb + torso * .5f, bk * 1.42f, sh * .1f + px * 2, zt, m2);
    if (fl & Gem) {
        M gm = mkm(g, race == 1 ? 0x7dff9a : 0x6ad0ff, Pat::Crystal, CODE_EMIS | 5);
        f.ell(fx + bk * .18f, 0, zb + torso * .70f, px * 1.1f, px * 1.3f, px * 1.5f, gm);
        f.ell(fx + bk * .10f, 0, zb + torso * .70f + px * 1.9f, px * .8f, px * 1.0f, px * .8f, gold);
    }
    if (fl & Medal)
        for (int i = 0; i < 3; i++)
            f.box(fx - bk * .3f, -sh * .62f + (f32)i * px * 1.7f, zb + torso * .66f, fx + bk * .16f, -sh * .62f + (f32)i * px * 1.7f + px,
                zb + torso * .66f + px * 2, i == 1 ? m2 : gold);
    if (fl & Steth)
        for (int i = 0; i < 7; i++) {
            f32 a = (f32)i / 6.f * PI;
            f.ell(fx + bk * .1f, std::cos(a) * sh * .34f, zt - torso * (.12f + .34f * std::sin(a)), px * .7f, px * .6f, px * .8f, belt);
        }
    if (fl & StarsF) {
        for (int i = 0; i < 7; i++)
            f.ell(bk * (1.3f - (f32)(i % 3) * .1f), b.hip * ((f32)(i % 4) - 1.5f) * .62f, hip.z * (.25f + (f32)i * .11f), px * 2.2f, px * .7f,
                px * .8f, gold);
    }
    if ((fl & Glow) && up != Exo) {
        f.box(fx - bk * .3f, -px * .5f, zb + torso * .05f, fx + bk * .14f, px * .5f, zt * .97f, m2);
        for (int i = 0; i < 2; i++) {
            vec3 kn = i ? kR : kL, fo = i ? fR : fL;
            if (lo != Robe) f.beam({kn.x + b.limb * .5f, kn.y, kn.z}, {fo.x + b.limb * .5f, fo.y, fo.z + b.limb * 2}, px * .6f, m2);
        }
    }
    if (fl & Hood) f.barrel(ch.x - bk * .5f, 0, zt - torso * .06f, zt + torso * .14f, b.head * .9f, b.head * .86f, b.head * .7f, b.head * .78f, m0);
    // ---- 頭
    f.o = f.at(hd.x, hd.y, hd.z);
    headModel(f, race, sex, child, b.head, b.headZ, s, d);
    f.o = {0, 0, 0};
    (void)legH;
    // ---- 倒れた姿: 立ち姿を横に寝かせる
    if (frame == 7) {
        Grid t;
        t.R = g.R;
        t.nx = g.nx;
        t.ny = g.ny;
        t.nz = g.nz;
        t.v = g.v;
        std::fill(g.v.begin(), g.v.end(), 0);
        int ox = (int)((0 - g.lo.x) * g.R), oy = (int)((0 - g.lo.y) * g.R), hh = (int)(b.h * .52f * g.R), th = (int)(bk * 1.5f * g.R);
        for (int z = 0; z < t.nz; z++)
            for (int y = 0; y < t.ny; y++)
                for (int x = 0; x < t.nx; x++)
                    if (u8 m = t.v[t.at(x, y, z)]) {
                        int X = ox + (z - hh), Y = oy + (x - ox), Z = tmax(0, th - (y - oy));  // 上 → 右、手前 → 上
                        if (X >= 0 && X < g.nx && Y >= 0 && Y < g.ny && Z < g.nz) g.v[g.at(X, Y, Z)] = m;
                    }
    }
}

// ================================================================ 髪 (原点 = 頭の中心)
static M hideM(Grid& g) {
    Mat m;
    m.hole = true;
    return g.mat(m);
}
static void headHole(Fig& f, int race, bool torso) {  // 顔と肩で髪・帽子を切り抜く
    BodyShape b = bodyShape(race, 0, false);
    M h = hideM(f.g);
    f32 z = b.head * b.headZ;
    f.ell(0, 0, 0, b.head * .97f, b.head * .93f, z * .98f, h);
    f.ell(b.head * .06f, 0, -z * .34f, b.head * .80f, b.head * .72f, z * .64f, h);
    if (torso) {
        f32 t = b.h * .30f, u = -z * .92f;
        f.barrel(0, 0, u - t * 1.2f, u - t * .2f, b.bulk * 1.0f, b.shoulder * .85f, b.bulk * 1.05f, b.shoulder * .98f, h);
        f.barrel(0, 0, u - t * .22f, u + t * .06f, b.bulk * 1.05f, b.shoulder * .98f, b.bulk * .6f, b.shoulder * .5f, h);
    }
}
void hair(Grid& g, int race, int style, Dir d) {
    Fig f(g, d);
    f.sy = USY;
    BodyShape b = bodyShape(race, 0, false);
    const f32 r = b.head, z = r * b.headZ, px = f.px();
    M a = mkm(g, 0xc0c0c0, Pat::Fur, CODE_HAIR, 0x808080, .9f), c = mkm(g, 0xe8e8e8, Pat::Fur, CODE_HAIR, 0xa8a8a8, .9f),
      tie = mkm(g, 0xd85a5a, Pat::Cloth, D2);
    // 頭皮を覆う殻: front = 前髪の下端 (z 比)、side = 横の下端、back = 後ろの下端
    auto cap = [&](f32 th, f32 front, f32 side, f32 bk, f32 rough = 0) {
        th = tmax(th, px * 1.15f / (r * USY));  // 粗い解像度でも頭皮が透けない厚み
        f.fill({-r * 1.4f, -r * 1.4f, -z * 1.5f}, {r * 1.4f, r * 1.4f, z * 1.5f}, [&](vec3 q) {
            f32 e = std::sqrt(sq(q.x / r) + sq(q.y / (r * .96f)) + sq(q.z / z)),
                n = rough > 0 ? (vnoise(q.x * 17 + 3, q.y * 17 + q.z * 13, g.seed) - .5f) * rough : 0;
            f32 low = q.x > r * .35f ? lerp(side, front, sat((q.x / r - .35f) / .35f)) : lerp(bk, side, sat((q.x / r + .5f) / .85f));
            return e < 1 + th + n && e > .80f && q.z > low * z ? (vnoise(q.y * 23, q.z * 5 + q.x * 5, 3) > .62f ? (int)c : (int)a) : -1;
        });
    };
    auto lock = [&](vec3 p, vec3 q, f32 r0, f32 r1, bool hi = false) { f.beam(p, q, r0, hi ? c : a, r1); };
    auto finish = [&](bool torso) { headHole(f, race, torso); };
    if (race == 7) {  // オートマ: アンテナ・発光線・外装
        M m = mkm(g, 0xb0b8c0, Pat::Panel, CODE_HAIR, 0, 1, .5f), l = mkm(g, 0x6af0ff, Pat::Plain, CODE_EMIS | 1), k = mkm(g, 0x4a4e55, Pat::Metal),
          cu = mkm(g, 0xc98344, Pat::Metal);
        int t = style % 12;
        if (t != 5 && t != 9)
            f.fill({-r * 1.2f, -r * 1.2f, 0}, {r * 1.1f, r * 1.2f, z * 1.2f}, [&](vec3 q) {
                f32 e = std::sqrt(sq(q.x / r) + sq(q.y / (r * .96f)) + sq(q.z / z));
                return e < 1.09f && e > .8f && q.z > z * (t & 1 ? .46f : .56f) ? (int)m : -1;
            });
        switch (t) {
            case 0:
                f.beam({-r * .1f, 0, z}, {-r * .1f, 0, z * 1.7f}, px * .7f, k);
                f.ell(-r * .1f, 0, z * 1.78f, px * 1.3f, px * 1.3f, px * 1.3f, l);
                break;
            case 1:
                for (f32 s : {-1.f, 1.f}) {
                    f.beam({0, s * r * .9f, z * .3f}, {-r * .1f, s * r * 1.15f, z * 1.4f}, px * .8f, k);
                    f.ell(-r * .1f, s * r * 1.15f, z * 1.45f, px, px, px, l);
                }
                break;
            case 2:
                f.fill({-r, -px, z * .4f}, {r * .8f, px, z * 1.6f},
                    [&](vec3 q) { return std::hypot(q.x / r, q.z / z) < 1.34f && std::fabs(q.y) < px ? (int)l : -1; });
                break;
            case 3:
                f.barrel(-r * .1f, 0, z * .85f, z * 1.35f, r * .5f, r * .5f, r * .35f, r * .35f, k);
                f.barrel(-r * .1f, 0, z * 1.35f, z * 1.42f, r * .5f, r * .5f, r * .5f, r * .5f, cu);
                break;
            case 4:
                for (int i = -2; i <= 2; i++)
                    f.box(-r * .9f, (f32)i * r * .32f - px * .5f, z * .4f, r * .6f, (f32)i * r * .32f + px * .5f,
                        z * (1.22f - std::fabs((f32)i) * .10f), i & 1 ? cu : m);
                break;
            case 5:
                f.ell(0, 0, z * .55f, r * .9f, r * .9f, z * .85f, mkm(g, 0xa8e0f0, Pat::Plain, 0, 0, 1, .9f));
                f.ell(0, 0, z * .7f, r * .35f, r * .35f, z * .35f, l);
                break;
            case 6:
                for (int i = 0; i < 6; i++) {
                    f32 an = (f32)i * TAU / 6;
                    f.beam({std::cos(an) * r * .5f, std::sin(an) * r * .5f, z * .8f}, {std::cos(an) * r * .8f, std::sin(an) * r * .8f, z * 1.45f},
                        px * .7f, i & 1 ? cu : k);
                }
                break;
            case 7:
                f.box(-r * 1.0f, -r * .3f, z * .3f, r * .3f, r * .3f, z * 1.35f, m);
                f.box(-r * .9f, -r * .32f, z * 1.0f, r * .2f, r * .32f, z * 1.0f + px, l);
                break;
            case 8:
                for (f32 s : {-1.f, 1.f})
                    f.fill({-r * .7f, s > 0 ? r * .8f : -r * 1.3f, -z * .1f}, {r * .4f, s > 0 ? r * 1.3f : -r * .8f, z * 1.5f}, [&](vec3 q) {
                        return std::fabs(std::fabs(q.y) - r * 1.05f) < px * .9f && q.z < z * 1.4f - (q.x + r * .7f) * .9f ? (int)m : -1;
                    });
                break;
            case 9:
                for (int i = 0; i < 9; i++)
                    f.beam({-r * .5f, ((f32)i / 8.f - .5f) * r * 1.6f, z * .55f},
                        {-r * 1.15f, ((f32)i / 8.f - .5f) * r * 2.0f, -z * (.8f + (f32)(i & 1) * .4f)}, px * .8f, i % 3 ? k : l);
                break;
            case 10:
                f.fill({-r * 1.2f, -r * 1.2f, z * 1.1f}, {r * 1.2f, r * 1.2f, z * 1.5f}, [&](vec3 q) {
                    f32 e = std::hypot(q.x, q.y);
                    return std::fabs(e - r * .85f) < px && std::fabs(q.z - z * 1.3f) < px ? (int)l : -1;
                });
                break;
            default:
                f.box(-r * .6f, -r * 1.0f, z * .75f, r * .5f, r * 1.0f, z * 1.1f, k);
                for (int i = 0; i < 4; i++)
                    f.box(r * .45f, -r * .72f + (f32)i * r * .42f, z * .84f, r * .62f, -r * .54f + (f32)i * r * .42f, z * 1.0f, l);
                break;
        }
        if (style >= HAIR_BEARD) {
            f.box(r * .6f, -r * .42f, -z * .95f, r * 1.12f, r * .42f, -z * .34f, m);
            for (int i = 0; i < 3; i++)
                f.box(r * .9f, -r * .30f, -z * (.50f + (f32)i * .16f), r * 1.16f, r * .30f, -z * (.50f + (f32)i * .16f) + px * .8f, k);
        }
        finish(false);
        return;
    }
    if (race == 4 && style < HAIR_BEARD) {  // サウラ: とさか・角・ひれ
        M cr = mkm(g, 0xd0d0d0, Pat::Shellrib, CODE_HAIR, 0x8a8a8a), ho = mkm(g, 0xe8dcc0, Pat::Stripe, 0, 0xb0a080, .3f),
          pl = mkm(g, 0xd0d0d0, Pat::Feather, D2);
        int t = style % 10;
        auto crest = [&](f32 h, int n) {
            f.fill({-r * 1.6f, -px * 1.2f, -z * .4f}, {r * .6f, px * 1.2f, z * 2.2f}, [&](vec3 q) {
                f32 e = std::hypot(q.x / r, q.z / z), an = std::atan2(q.z / z, -q.x / r),
                    lim = 1 + h * (.55f + .45f * std::fabs(std::sin(an * (f32)n))) * std::sin(clamp(an + .3f, 0.f, PI));
                return e < lim && e > .8f && an > -.3f && an < 2.5f ? (int)cr : -1;
            });
        };
        switch (t) {
            case 0: crest(.55f, 3); break;
            case 1:
                for (f32 s : {-1.f, 1.f}) f.beam({-r * .2f, s * r * .5f, z * .75f}, {-r * 1.1f, s * r * .9f, z * 1.5f}, r * .20f, ho, px * .3f);
                break;
            case 2: crest(.9f, 2); break;
            case 3:
                for (int i = 0; i < 5; i++)
                    f.beam({-r * (.0f + (f32)i * .2f), 0, z * (1.0f - (f32)i * .16f)}, {-r * (.25f + (f32)i * .3f), 0, z * (1.45f - (f32)i * .22f)},
                        r * .13f, ho, px * .3f);
                break;
            case 4:
                f.fill({-r * .7f, -r * 1.9f, -z * .9f}, {-r * .3f, r * 1.9f, z * 1.6f}, [&](vec3 q) {
                    f32 e = std::hypot(q.y / (r * 1.7f), (q.z - z * .2f) / (z * 1.25f));
                    return e < 1 - .1f * std::fabs(std::sin(std::atan2(q.z, q.y) * 7)) && std::fabs(q.x + r * .5f) < px ? (int)cr : -1;
                });
                break;
            case 5:
                for (int i = 0; i < 6; i++) {
                    f32 s = ((f32)i - 2.5f) / 2.5f;
                    f.beam({-r * .3f, s * r * .6f, z * .8f}, {-r * .9f, s * r * 1.2f, z * (1.7f - sq(s) * .5f)}, r * .13f, pl, r * .08f);
                }
                break;
            case 6:
                f.beam({r * .5f, 0, z * .7f}, {r * .9f, 0, z * 1.5f}, r * .18f, ho, px * .3f);
                for (f32 s : {-1.f, 1.f}) f.beam({0, s * r * .6f, z * .7f}, {-r * .1f, s * r * .9f, z * 1.4f}, r * .15f, ho, px * .3f);
                break;
            case 7:
                for (f32 s : {-1.f, 1.f}) {
                    vec3 q0{-r * .3f, s * r * .7f, z * .5f};
                    for (int i = 1; i <= 6; i++) {
                        f32 an = (f32)i * .75f;
                        vec3 e{-r * .3f - std::sin(an) * r * .5f, s * r * (1.0f + (f32)i * .04f), z * .5f + (1 - std::cos(an)) * -z * .35f + z * .1f};
                        f.beam(q0, e, r * .17f, ho, r * .14f);
                        q0 = e;
                    }
                }
                break;
            case 8:
                crest(.3f, 6);
                for (f32 s : {-1.f, 1.f}) f.beam({-r * .4f, s * r * .8f, 0}, {-r * 1.1f, s * r * 1.3f, z * .2f}, r * .10f, cr, px * .3f);
                break;
            default:
                for (int i = 0; i < 9; i++) {
                    f32 an = (f32)i * 2.4f, e = std::sqrt((f32)i / 9.f) * .8f;
                    f.ell(-r * .1f + std::cos(an) * e * r, std::sin(an) * e * r, z * std::sqrt(tmax(0.f, 1 - e * e)) + px * .4f, px * 1.2f, px * 1.2f,
                        px * 1.4f, cr);
                }
                break;
        }
        finish(false);
        return;
    }
    if (race == 6 && style < HAIR_BEARD && style % 3 == 1) {  // ネレア: 触手髪とひれ冠
        M fn = mkm(g, 0xe0e0e0, Pat::Shellrib, D2, 0x909090);
        cap(.10f, .42f, .25f, -.3f);
        for (int i = 0; i < 9; i++) {
            f32 s = ((f32)i / 8.f - .5f) * 2;
            vec3 q{-r * .55f, s * r * .8f, z * .3f};
            for (int j = 1; j <= 4; j++) {
                f32 u = (f32)j / 4.f;
                vec3 e{-r * (.6f + u * .5f), s * r * (.85f + u * .35f) + std::sin(u * 4 + (f32)i) * r * .10f,
                    z * .3f - u * z * (1.4f + (f32)(i & 1) * .4f)};
                lock(q, e, r * .15f * (1.2f - u * .7f), r * .13f * (1.1f - u * .8f), i & 1);
                q = e;
            }
        }
        f.fill({-r, -px, z * .5f}, {r * .4f, px, z * 1.9f}, [&](vec3 q) {
            f32 e = std::hypot(q.x / r + .1f, q.z / z);
            return e < 1.55f - .15f * std::fabs(std::sin(q.x * 40)) ? (int)fn : -1;
        });
        finish(true);
        return;
    }
    bool longBack = false;
    auto backFall = [&](f32 len, f32 w, f32 wave) {
        longBack = true;
        f.fill({-r * 1.35f, -r * 1.3f, -z * 4.4f}, {r * .1f, r * 1.3f, z * .4f}, [&](vec3 q) {
            f32 u = (z * .3f - q.z) / (len * r * 1.0f + z * .3f);
            if (u < 0 || u > 1) return -1;
            f32 ww = r * w * (1 + .10f * std::sin(u * 3)) + std::sin(q.z * 30) * wave * r,
                bx = -r * (.35f + .30f * std::sin(tmin(1.f, u * 1.5f) * PI * .5f));
            f32 edge = (1 - .12f * (std::fabs(std::sin(q.y * 45)) > .5f ? 1.f : 0.f));
            return sq((q.x - bx) / (r * .62f)) + sq(q.y / ww) < 1 && u < edge ? (vnoise(q.y * 26, q.z * 4, 5) > .6f ? (int)c : (int)a) : -1;
        });
    };
    auto sides = [&](f32 len, f32 th) {
        for (f32 s : {-1.f, 1.f}) lock({r * .25f, s * r * .92f, z * .35f}, {r * .30f, s * r * .98f, z * .35f - len * z}, th * r, th * r * .6f);
    };
    switch (style) {
        case 0: cap(.12f, .46f, .12f, -.40f); break;
        case 1: cap(.05f, .52f, .22f, -.30f); break;
        case 2:
            cap(.13f, .50f, .10f, -.42f);
            f.ell(r * .55f, r * .30f, z * .82f, r * .55f, r * .72f, z * .30f, c);
            f.ell(r * .3f, -r * .5f, z * .74f, r * .5f, r * .4f, z * .28f, a);
            break;
        case 3:
            cap(.12f, .44f, .15f, -.35f);
            for (int i = 0; i < 15; i++) {
                f32 an = (f32)i * 2.4f, e = std::sqrt((f32)i / 15.f);
                vec3 n{std::cos(an) * e, std::sin(an) * e, std::sqrt(tmax(.05f, 1 - e * e))};
                lock({n.x * r * .8f, n.y * r * .8f, n.z * z * .8f}, {n.x * r * 1.45f + r * .06f, n.y * r * 1.42f, n.z * z * 1.55f}, r * .22f,
                    px * .3f, i & 1);
            }
            break;
        case 4: cap(.16f, .24f, -.10f, -.38f); break;
        case 5:
            cap(.15f, .34f, .02f, -.48f, .22f);
            for (int i = 0; i < 7; i++) {
                f32 an = (f32)i * 1.9f;
                f.ell(std::cos(an) * r * .6f, std::sin(an) * r * .7f, z * (.78f + (f32)(i & 1) * .14f), r * .30f, r * .30f, z * .24f, i & 1 ? c : a);
            }
            break;
        case 6:
            cap(.13f, .42f, -.1f, -.8f);
            backFall(2.5f, 1.02f, 0);
            sides(1.2f, .20f);
            break;
        case 7:
            cap(.16f, .40f, -.1f, -.8f, .1f);
            backFall(2.7f, 1.12f, .09f);
            sides(1.3f, .24f);
            break;
        case 8: {
            cap(.11f, .44f, .10f, -.1f);
            vec3 q{-r * 1.0f, 0, z * .45f};
            f.ell(q.x, 0, q.z, r * .22f, r * .26f, r * .22f, tie);
            for (int i = 1; i <= 5; i++) {
                f32 u = (f32)i / 5.f;
                vec3 e{-r * (1.05f + .35f * std::sin(u * 2.4f)), std::sin(u * 3) * r * .15f, z * (.5f - 2.0f * u)};
                lock(q, e, r * (.30f - .04f * u), r * (.28f - .16f * u), i & 1);
                q = e;
            }
        } break;
        case 9:
            cap(.12f, .40f, .05f, -.4f);
            for (f32 s : {-1.f, 1.f}) {
                f.ell(-r * .15f, s * r * 1.02f, z * .35f, r * .20f, r * .16f, r * .2f, tie);
                vec3 q{-r * .15f, s * r * 1.12f, z * .30f};
                for (int i = 1; i <= 5; i++) {
                    f32 u = (f32)i / 5.f;
                    vec3 e{-r * .15f, s * r * (1.12f + .42f * std::sin(u * 2.2f)), z * (.3f - 2.1f * u)};
                    lock(q, e, r * (.28f - .02f * u), r * (.26f - .18f * u), i & 1);
                    q = e;
                }
            }
            break;
        case 10:
            cap(.11f, .44f, .10f, -.4f);
            f.ell(-r * .45f, 0, z * 1.12f, r * .46f, r * .46f, r * .44f, a);
            f.fill({-r, -r * .5f, z * .8f}, {0, r * .5f, z * 1.0f},
                [&](vec3 q) { return std::hypot(q.x + r * .45f, q.y) < r * .42f && std::fabs(q.z - z * .84f) < px ? (int)tie : -1; });
            break;
        case 11: {
            cap(.12f, .42f, 0, -.5f);
            vec3 q{-r * .8f, r * .1f, -z * .2f};
            for (int i = 1; i <= 8; i++) {
                f32 u = (f32)i / 8.f;
                vec3 e{-r * (.95f - .1f * u), r * (.1f + (i & 1 ? .10f : -.10f)), -z * (.2f + 2.4f * u)};
                f.ell(e.x, e.y, e.z, r * .26f * (1.1f - u * .5f), r * .28f * (1.1f - u * .5f), r * .24f, i & 1 ? c : a);
                q = e;
            }
            f.ell(-r * .85f, r * .1f, -z * 2.7f, r * .16f, r * .18f, r * .13f, tie);
            longBack = true;
        } break;
        case 12: cap(.20f, .30f, -.85f, -.95f); break;
        case 13:
            f.fill({-r * 2, -r * 2, -z}, {r * 2, r * 2, z * 2.2f}, [&](vec3 q) {
                f32 e = std::sqrt(sq((q.x + r * .15f) / (r * 1.55f)) + sq(q.y / (r * 1.6f)) + sq((q.z - z * .38f) / (z * 1.42f)))
                    + (vnoise(q.x * 22, q.y * 22 + q.z * 17, 9) - .5f) * .16f;
                return e < 1 && (q.x < r * .55f || q.z > z * .52f) ? (vnoise(q.x * 30 + q.z * 9, q.y * 30, 8) > .58f ? (int)c : (int)a) : -1;
            });
            break;
        case 14:
            cap(.03f, .62f, .4f, .0f);
            f.fill({-r * 1.5f, -r * .22f, -z * .2f}, {r * .9f, r * .22f, z * 2.1f}, [&](vec3 q) {
                f32 e = std::hypot(q.x / r, q.z / z), an = std::atan2(q.z / z, -q.x / r);
                return e < 1.65f + .12f * std::sin(an * 18) && e > .8f && an > -.1f && an < 2.4f ? ((int)(an * 6) & 1 ? (int)c : (int)a) : -1;
            });
            break;
        case 15:
            cap(.14f, .40f, -.15f, -.6f);
            for (int i = 0; i < 26; i++) {
                f32 an = (f32)i * 2.4f, e = std::sqrt((f32)i / 26.f);
                f32 zz = 1 - e * 1.5f;
                if (std::cos(an) * e > .5f && zz < .42f) continue;
                f32 rr = std::sqrt(tmax(0.f, 1 - tmin(1.f, zz * zz)));
                f.ell(std::cos(an) * rr * r * 1.08f, std::sin(an) * rr * r * 1.08f, zz * z * 1.08f, r * .22f, r * .22f, r * .22f, i & 1 ? c : a);
            }
            break;
        case 16:
            cap(.07f, .50f, .25f, -.2f);
            f.ell(-r * .1f, 0, z * 1.22f, r * .24f, r * .24f, r * .34f, a);
            f.ell(-r * .1f, 0, z * 1.02f, r * .20f, r * .20f, r * .10f, tie);
            lock({-r * .1f, 0, z * 1.5f}, {-r * .5f, 0, z * 1.75f}, r * .15f, px * .4f, true);
            break;
        case 17:
            cap(.13f, .60f, .12f, -.55f);
            f.ell(-r * .15f, 0, z * .80f, r * .95f, r * .74f, z * .36f, a);
            for (int i = -2; i <= 2; i++) f.box(-r * .8f, (f32)i * r * .28f - px * .4f, z * .9f, r * .6f, (f32)i * r * .28f + px * .4f, z * 1.18f, c);
            break;
        case 18:
            cap(.13f, .16f, -.55f, -.8f);
            backFall(2.9f, .98f, 0);
            for (f32 s : {-1.f, 1.f}) f.box(r * .1f, s * r * .98f - px * 1.4f, -z * 1.15f, r * .72f, s * r * .98f + px * 1.4f, z * .4f, a);
            break;
        case 19:
            f.fill({-r * 1.2f, -r * 1.2f, -z * .6f}, {r * .4f, r * 1.2f, z * .45f}, [&](vec3 q) {
                f32 e = std::sqrt(sq(q.x / r) + sq(q.y / (r * .96f)) + sq(q.z / z));
                return e < 1.12f && e > .8f && q.x < r * .15f && q.z > -z * .5f && q.z < z * .36f ? (int)a : -1;
            });
            break;
        // ひげ
        case 20:
            f.fill({0, -r, -z * 1.1f}, {r * 1.2f, r, -z * .1f}, [&](vec3 q) {
                f32 e = std::sqrt(sq((q.x - r * .06f) / (r * .84f)) + sq(q.y / (r * .78f)) + sq((q.z + z * .34f) / (z * .68f)));
                return e < 1.10f && e > .8f && q.z < -z * .38f && !(std::fabs(q.y) < r * .24f && q.z > -z * .56f && q.z < -z * .42f) ? (int)a : -1;
            });
            break;
        case 21:
            f.fill({-r * .2f, -r * 1.1f, -z * 1.9f}, {r * 1.4f, r * 1.1f, 0}, [&](vec3 q) {
                f32 u = (-q.z / z - .22f) / 1.3f;
                if (u < 0 || u > 1) return -1;
                f32 w = r * (.92f - u * u * .62f), dx = r * (.62f + .30f * std::sin(u * PI));
                return std::fabs(q.y) < w && q.x > r * .05f && q.x < dx + r * .22f * std::cos(q.y / w * 1.4f)
                        && !(std::fabs(q.y) < r * .22f && u > .16f && u < .25f)
                    ? (vnoise(q.y * 26, q.z * 6, 6) > .6f ? (int)c : (int)a)
                    : -1;
            });
            break;
        case 22:
            f.fill({-r * .2f, -r * 1.1f, -z * 1.7f}, {r * 1.4f, r * 1.1f, 0}, [&](vec3 q) {
                f32 u = (-q.z / z - .20f) / 1.2f;
                if (u < 0 || u > 1) return -1;
                f32 w = r * (.95f - u * .5f);
                return std::fabs(q.y) < w && q.x > 0 && q.x < r * (1.0f - .1f * u) * std::cos(q.y / w * 1.1f) + r * .08f
                        && !(std::fabs(q.y) < r * .22f && u > .18f && u < .27f)
                    ? (int)a
                    : -1;
            });
            for (f32 s : {-.42f, .42f})
                for (int i = 0; i < 5; i++)
                    f.ell(r * .85f, s * r, -z * (1.35f + (f32)i * .24f), r * .16f, r * .17f, r * .14f, i == 4 ? tie : (i & 1 ? c : a));
            break;
        default:
            for (f32 s : {-1.f, 1.f}) {
                lock({r * 1.0f, 0, -z * .30f}, {r * .95f, s * r * .42f, -z * .40f}, r * .13f, r * .10f);
                lock({r * .95f, s * r * .42f, -z * .40f}, {r * .80f, s * r * .74f, -z * .20f}, r * .09f, px * .3f, true);
            }
            break;
    }
    if (race == 1 && style < HAIR_BEARD && style % 4 == 2) {
        M lf = mkm(g, 0x7ab548, Pat::Leaves), fl = mkm(g, 0xf7e6a0);
        for (int i = -3; i <= 3; i++)
            f.ell(r * .85f * std::cos((f32)i * .4f), std::sin((f32)i * .4f) * r * 1.05f, z * .60f, px * 1.4f, px * 1.5f, px * 1.1f, i == 0 ? fl : lf);
    }  // 葉の冠
    if (race == 2 && (style == 21 || style == 22)) f.ell(r * .9f, 0, -z * 1.3f, r * .12f, r * .30f, r * .10f, mkm(g, 0xd8b25a, Pat::Metal));
    finish(longBack);
}

// ================================================================ 帽子
void hat(Grid& g, int race, Hat h, Dir d) {
    Fig f(g, d);
    f.sy = USY;
    BodyShape b = bodyShape(race, 0, false);
    const f32 r = b.head * 1.10f, z = b.head * b.headZ * 1.08f, px = f.px();
    auto m = [&](u32 c, Pat p = Pat::Cloth, u8 k = 0, f32 gl = 0) { return mkm(g, c, p, k, 0, .9f, gl); };
    auto shell = [&](f32 th, f32 low, M mm, f32 frontCut = -9) {
        th = tmax(th, px * .75f / (r * USY));
        f.fill({-r * 1.5f, -r * 1.5f, -z * 1.6f}, {r * 1.5f, r * 1.5f, z * 1.6f}, [&](vec3 q) {
            f32 e = std::sqrt(sq(q.x / r) + sq(q.y / r) + sq(q.z / z));
            return e < 1 + th && e > .84f && q.z > low * z && !(frontCut > -5 && q.x > r * .42f && q.z < frontCut * z) ? (int)mm : -1;
        });
    };
    auto brim = [&](f32 u, f32 rad, f32 th, M mm, f32 fr = 0) {
        f.fill({-rad - fr, -rad, u * z - th}, {rad + fr, rad, u * z + th + rad * .2f}, [&](vec3 q) {
            f32 e = std::hypot(q.x > 0 ? q.x / (1 + fr) : q.x, q.y);
            return e < rad && std::fabs(q.z - u * z) < th ? (int)mm : -1;
        });
    };
    auto crownC = [&](f32 u0, f32 u1, f32 r0, f32 r1, M mm) { f.barrel(0, 0, u0 * z, u1 * z, r0 * r, r0 * r, r1 * r, r1 * r, mm); };
    auto band = [&](f32 u, f32 rr, M mm, f32 th = 1.2f) { f.barrel(0, 0, u * z, u * z + px * th, rr * r, rr * r, rr * r, rr * r, mm); };
    auto TEAM = [&] { return m(0xc9c5bd, Pat::Cloth, TM); };
    switch (h) {
        case Hat::Straw: {
            M s = m(0xe0c070, Pat::Weave);
            brim(.42f, r * 1.75f, px * .9f, s);
            crownC(.42f, 1.18f, 1.0f, .72f, s);
            band(.46f, 1.05f, m(0xb8503a), 2);
        } break;
        case Hat::Hood: {
            M c = m(0xd0d0d0, Pat::Cloth, D1);
            shell(.16f, -.9f, c, .52f);
            f.beam({-r * .8f, 0, z * .7f}, {-r * 1.5f, 0, z * .5f}, r * .35f, c, px * .5f);
        } break;
        case Hat::Cap: {
            M c = m(0xd8d8d8, Pat::Cloth, D2);
            shell(.09f, .42f, c);
            f.fill({0, -r, z * .38f}, {r * 1.8f, r, z * .56f}, [&](vec3 q) {
                return sq((q.x - r * .7f) / (r * .95f)) + sq(q.y / (r * .82f)) < 1 && q.z > z * .40f && q.z < z * .40f + px * 1.3f ? (int)c : -1;
            });
            f.ell(0, 0, z * 1.12f, px, px, px, c);
            f.box(r * .7f, -r * .3f, z * .62f, r * 1.12f, r * .3f, z * .86f, m(0xfafafa));
        } break;
        case Hat::Bandana: {
            M c = m(0xd4d4d4, Pat::Cloth, D2);
            shell(.07f, .40f, c);
            f.beam({-r * .95f, r * .1f, z * .4f}, {-r * 1.35f, r * .4f, z * .0f}, r * .16f, c, r * .06f);
            f.beam({-r * .95f, 0, z * .4f}, {-r * 1.3f, -r * .1f, -z * .1f}, r * .15f, c, r * .05f);
        } break;
        case Hat::Feather: {
            M c = m(0x7a4e30, Pat::Leather);
            band(.38f, 1.06f, c, 2.4f);
            u32 cs[5] = {0xf4f0e8, 0xd8402c, 0xf0a030, 0xd8402c, 0xf4f0e8};
            for (int i = 0; i < 5; i++) {
                f32 s = ((f32)i - 2) / 2;
                f.beam({-r * .75f, s * r * .5f, z * .6f}, {-r * 1.0f, s * r * 1.15f, z * (2.1f - std::fabs(s) * .4f)}, r * .13f,
                    m(cs[i], Pat::Feather), r * .07f);
            }
        } break;
        case Hat::Turban: {
            M c = m(0xe0e0e0, Pat::Cloth, D2);
            for (int i = 0; i < 4; i++) {
                f32 u = .40f + (f32)i * .22f, rr = 1.24f - sq((f32)i - 1.f) * .06f;
                f.barrel(0, 0, u * z, (u + .26f) * z, rr * r * .98f, rr * r * .98f, rr * r, rr * r, c, r * .04f);
            }
            f.ell(0, 0, z * 1.30f, r * .5f, r * .5f, z * .2f, c);
            f.ell(r * 1.22f, 0, z * .78f, r * .12f, r * .16f, r * .2f, mkm(g, 0x3ad0c0, Pat::Crystal, 0, 0, 1, .8f));
        } break;
        case Hat::Beret: {
            M c = m(0xc8c8c8, Pat::Cloth, D2);
            f.ell(-r * .10f, r * .18f, z * .80f, r * 1.32f, r * 1.32f, z * .38f, c);
            band(.42f, 1.05f, c, 1.6f);
            f.ell(-r * .1f, r * .18f, z * 1.2f, px * .8f, px * .8f, px * 1.4f, c);
        } break;
        case Hat::TopHat: {
            M c = m(0x2a2a30);
            brim(.50f, r * 1.42f, px * .9f, c);
            crownC(.50f, 1.85f, .92f, 1.0f, c);
            band(.60f, .99f, m(0xc04040, Pat::Cloth, D2), 2.4f);
        } break;
        case Hat::Bowler: {
            M c = m(0x3a3432);
            brim(.48f, r * 1.34f, px * .9f, c);
            f.fill({-r * 1.1f, -r * 1.1f, z * .48f}, {r * 1.1f, r * 1.1f, z * 1.5f},
                [&](vec3 q) { return sq(q.x / r) + sq(q.y / r) + sq((q.z - z * .48f) / (z * .86f)) < 1 && q.z > z * .48f ? (int)c : -1; });
            band(.54f, 1.04f, m(0x1e1c1c), 1.6f);
        } break;
        case Hat::Fedora: {
            M c = m(0xb8b0a0, Pat::Cloth, D1L);
            brim(.48f, r * 1.46f, px * .9f, c);
            crownC(.48f, 1.26f, .98f, .80f, c);
            f.box(-r * .7f, -r * .10f, z * 1.12f, r * .7f, r * .10f, z * 1.4f, 0);
            band(.54f, 1.02f, m(0x2e2a28), 2);
        } break;
        case Hat::Bonnet: {
            M c = m(0xf6f0e6);
            shell(.18f, -.25f, c, .50f);
            f.fill({r * .2f, -r * 1.4f, -z * .3f}, {r * .85f, r * 1.4f, z * 1.5f}, [&](vec3 q) {
                f32 e = std::hypot(q.y / r, q.z / z);
                return e > 1.1f && e < 1.36f + .05f * std::sin(std::atan2(q.z, q.y) * 16) && std::fabs(q.x - r * .5f) < px * 1.2f && q.z > -z * .25f
                    ? (int)c
                    : -1;
            });
            f.box(r * .6f, -r * .2f, -z * 1.0f, r * .95f, r * .2f, -z * .82f, m(0xe06a8a, Pat::Cloth, D2));
        } break;
        case Hat::ChefHat: {
            M c = m(0xfafafa);
            crownC(.45f, 1.0f, 1.02f, .96f, c);
            for (int i = 0; i < 7; i++) {
                f32 an = (f32)i * TAU / 7;
                f.ell(std::cos(an) * r * .55f, std::sin(an) * r * .55f, z * 1.35f, r * .56f, r * .56f, z * .42f, c);
            }
            f.ell(0, 0, z * 1.55f, r * .6f, r * .6f, z * .36f, c);
        } break;
        case Hat::NurseCap: {
            M c = m(0xfcfcfc), rd = m(0xe04040);
            f.fill({-r * .5f, -r * .9f, z * .7f}, {r * .7f, r * .9f, z * 1.45f}, [&](vec3 q) {
                return std::fabs(q.x - r * .1f) < r * .22f + (q.z - z * .7f) * .2f && std::fabs(q.y) < r * .78f && q.z < z * 1.4f ? (int)c : -1;
            });
            f.box(r * .2f, -px * .6f, z * .98f, r * .75f, px * .6f, z * 1.3f, rd);
            f.box(r * .2f, -px * 1.7f, z * 1.10f, r * .75f, px * 1.7f, z * 1.10f + px * 1.2f, rd);
        } break;
        case Hat::HardHat: {
            M c = m(0xf7c42e, Pat::Plain, 0, .5f);
            shell(.17f, .46f, c);
            f.box(-r * 1.1f, -px, z * 1.0f, r * 1.0f, px, z * 1.32f, c);
            brim(.46f, r * 1.24f, px * .9f, c, .22f);
        } break;
        case Hat::MinerLamp: {
            M c = m(0x7a6248, Pat::Leather), l = mkm(g, 0xffe8a0, Pat::Plain, CODE_EMIS | 1);
            shell(.15f, .44f, c);
            brim(.44f, r * 1.18f, px * .9f, c);
            f.box(r * .9f, -r * .26f, z * .66f, r * 1.3f, r * .26f, z * 1.0f, m(0x8f979f, Pat::Metal));
            f.ell(r * 1.32f, 0, z * .83f, r * .10f, r * .18f, z * .14f, l);
        } break;
        case Hat::FisherHat: {
            M c = m(0xb8a878);
            crownC(.46f, 1.12f, 1.0f, .84f, c);
            f.barrel(0, 0, z * .28f, z * .50f, r * 1.50f, r * 1.50f, r * 1.02f, r * 1.02f, c);
            band(.52f, 1.05f, m(0x5a7a8a), 1.8f);
            f.ell(r * .9f, r * .5f, z * .7f, px, px, px * 1.6f, m(0xe04a3a));
        } break;
        case Hat::MortarBoard: {
            M c = m(0x26262e), t = m(0xf0c24c);
            shell(.07f, .42f, c);
            f.box(-r * 1.25f, -r * 1.25f, z * 1.12f, r * 1.25f, r * 1.25f, z * 1.12f + px * 1.6f, c);
            f.beam({0, 0, z * 1.24f}, {r * 1.0f, r * 1.1f, z * 1.20f}, px * .5f, t);
            f.beam({r * 1.1f, r * 1.2f, z * 1.2f}, {r * 1.15f, r * 1.25f, z * .5f}, px * .9f, t);
        } break;
        case Hat::Mitre: {
            M c = m(0xf8f4e8), t = m(0xe0b24a, Pat::Metal);
            f.fill({-r, -r * 1.1f, z * .42f}, {r * 1.1f, r * 1.1f, z * 2.4f}, [&](vec3 q) {
                f32 u = (q.z / z - .42f) / 1.95f;
                f32 w = r * (u < .55f ? 1.0f + u * .1f : 1.06f * (1 - (u - .55f) / .45f));
                if (u < 0 || u > 1 || std::fabs(q.y) > w || std::fabs(q.x) > r * (1 - u * .7f)) return -1;
                return std::fabs(q.y) < px * 1.1f || u < .12f ? (int)t : (int)c;
            });
        } break;
        case Hat::WizardHat: {
            M c = TEAM(), t = m(0xf0d070, Pat::Metal);
            brim(.42f, r * 1.72f, px * .9f, c);
            vec3 q{0, 0, z * .42f};
            for (int i = 1; i <= 7; i++) {
                f32 u = (f32)i / 7.f;
                vec3 e{-r * .75f * u * u, r * .15f * std::sin(u * 3), z * (.42f + 2.2f * u)};
                f.beam(q, e, r * (1.02f - .92f * (u - .14f)), c, r * (1.0f - .94f * u));
                q = e;
            }
            band(.52f, 1.05f, t, 2);
            for (int i = 0; i < 4; i++)
                f.ell(r * (.75f - (f32)i * .22f), r * ((i & 1) ? .3f : -.25f), z * (.95f + (f32)i * .34f), px * 2, px * .8f, px * .9f, t);
        } break;
        case Hat::Crown: {
            M c = m(0xf5c542, Pat::Metal, 0, .7f), gm = mkm(g, 0xe03a5a, Pat::Crystal, 0, 0, 1, .8f),
              bl = mkm(g, 0x4a8af0, Pat::Crystal, 0, 0, 1, .8f), v = TEAM();
            f.fill({-r * 1.2f, -r * 1.2f, z * .55f}, {r * 1.2f, r * 1.2f, z * 1.75f}, [&](vec3 q) {
                f32 e = std::hypot(q.x, q.y) / r, an = std::atan2(q.y, q.x),
                    top = 1.02f + .42f * tmax(0.f, 1 - std::fabs(std::fmod(std::fabs(an), PI / 3) - PI / 6) / (PI / 7));
                if (q.z < z * .62f || q.z > z * top) return -1;
                if (e < 1.02f && e > .80f) return (int)c;
                return e < .8f && q.z < z * 1.14f ? (int)v : -1;
            });
            for (int i = 0; i < 6; i++) {
                f32 an = (f32)i * TAU / 6;
                f.ell(std::cos(an) * r * 1.02f, std::sin(an) * r * 1.02f, z * .82f, px * .9f, px * .9f, px * 1.1f, i & 1 ? bl : gm);
            }
        } break;
        case Hat::Tiara: {
            M c = m(0xf0e6c0, Pat::Metal, 0, .8f), gm = mkm(g, 0x6ad0ff, Pat::Crystal, 0, 0, 1, .8f);
            f.fill({-r * .1f, -r * 1.1f, z * .5f}, {r * 1.2f, r * 1.1f, z * 1.5f}, [&](vec3 q) {
                f32 e = std::sqrt(sq(q.x) + sq(q.y)) / r, t = std::fabs(q.y) / r;
                return e > .86f && e < 1.04f && q.x > 0 && q.z > z * .62f && q.z < z * (1.28f - t * .55f)
                        && (q.z < z * .74f || std::sin(q.y * 60) > -.2f)
                    ? (int)c
                    : -1;
            });
            f.ell(r * 1.02f, 0, z * .98f, px, px * 1.2f, px * 1.5f, gm);
        } break;
        case Hat::SkullHelm: {
            M c = m(0xf0e8d4, Pat::Noise), k = m(0x2e2620), ho = mkm(g, 0xd8c8a0, Pat::Stripe, 0, 0xa89878, .3f);
            shell(.16f, .30f, c, .40f);
            f.ell(r * .75f, 0, z * .62f, r * .55f, r * .5f, z * .36f, c);
            for (f32 s : {-1.f, 1.f}) {
                f.ell(r * 1.12f, s * r * .32f, z * .70f, px * 1.2f, px * 1.2f, px * 1.2f, k);
                f.beam({0, s * r * .8f, z * .9f}, {r * .1f, s * r * 1.7f, z * 1.2f}, r * .22f, ho, r * .15f);
                f.beam({r * .1f, s * r * 1.7f, z * 1.2f}, {r * .3f, s * r * 1.75f, z * 1.95f}, r * .15f, ho, px * .3f);
            }
        } break;
        case Hat::Circlet: {
            M c = m(0xd8dce4, Pat::Metal, 0, .8f), gm = mkm(g, 0x7dff9a, Pat::Crystal, CODE_EMIS | 5);
            band(.44f, 1.04f, c, 1.3f);
            f.ell(r * 1.02f, 0, z * .52f, px * 1.1f, px * 1.2f, px * 1.7f, gm);
        } break;
        case Hat::LeatherCap: {
            M c = m(0x7a5636, Pat::Leather);
            shell(.10f, .30f, c, .44f);
            for (f32 s : {-1.f, 1.f}) f.box(-r * .4f, s * r * 1.02f - px, -z * .5f, r * .35f, s * r * 1.02f + px, z * .35f, c);
            f.box(-r * .9f, -px * .6f, z * .5f, r * .9f, px * .6f, z * 1.16f, m(0x4a3424, Pat::Leather));
        } break;
        case Hat::ChainCoif: {
            M c = mkm(g, 0xa8b0b8, Pat::Chain, 0, 0, .8f, .5f);
            shell(.11f, -1.05f, c, .46f);
            f.barrel(0, 0, -z * 1.5f, -z * .8f, r * 1.25f, r * 1.4f, r * .95f, r * .95f, c);
        } break;
        case Hat::KnightHelm: {
            M c = mkm(g, 0xc8d0d8, Pat::Plate, 0, 0, 1, .7f), k = m(0x1e2026);
            shell(.13f, -.95f, c);
            f.box(r * .7f, -r * .72f, z * .06f, r * 1.3f, r * .72f, z * .06f + px * 1.4f, k);
            f.box(r * .8f, -px * .6f, -z * .8f, r * 1.2f, px * .6f, z * 1.1f, c);
            for (int i = 0; i < 6; i++)
                f.box(
                    r * .8f, -r * .5f + (f32)i * r * .2f - px * .3f, -z * .55f, r * 1.2f, -r * .5f + (f32)i * r * .2f + px * .3f, -z * .55f + px, k);
        } break;
        case Hat::PlumeHelm: {
            M c = mkm(g, 0xd0d8e0, Pat::Plate, 0, 0, 1, .7f), k = m(0x1e2026), t = TEAM();
            shell(.13f, -.7f, c, -.2f);
            f.box(r * .7f, -r * .72f, z * .08f, r * 1.25f, r * .72f, z * .08f + px * 1.3f, k);
            f.fill({-r * 1.8f, -r * .2f, -z * .5f}, {r * .7f, r * .2f, z * 2.2f}, [&](vec3 q) {
                f32 e = std::hypot(q.x / r + .1f, q.z / z), an = std::atan2(q.z / z, -q.x / r);
                return e > 1.08f && e < 1.62f + .06f * std::sin(an * 20) && an > -.3f && an < 2.2f ? (int)t : -1;
            });
        } break;
        case Hat::Tricorn: {
            M c = m(0x2e2a30), t = m(0xf0c24c, Pat::Metal), w = TEAM();
            crownC(.46f, 1.02f, .98f, .86f, c);
            f.fill({-r * 1.8f, -r * 1.8f, z * .4f}, {r * 1.8f, r * 1.8f, z * 1.25f}, [&](vec3 q) {
                f32 an = std::atan2(q.y, q.x), e = std::hypot(q.x, q.y) / r, lim = 1.22f + .42f * std::pow(std::fabs(std::cos(an * 1.5f)), 3.f),
                    up = z * (.44f + .62f * (1 - std::pow(std::fabs(std::cos(an * 1.5f)), 2.f)));
                if (e > lim || e < .9f) return -1;
                if (std::fabs(q.z - lerp(z * .46f, up, sat((e - .95f) / (lim - .95f)))) < px * 1.1f) return e > lim - .09f ? (int)t : (int)c;
                return -1;
            });
            f.ell(r * .3f, r * 1.12f, z * .95f, px * 1.5f, px, px * 1.6f, w);
        } break;
        case Hat::ArmyHelm: {
            M c = mkm(g, 0x5f6a46, Pat::Camo), s = m(0x3c4430, Pat::Leather);
            shell(.18f, .22f, c, .42f);
            brim(.40f, r * 1.26f, px * .8f, c);
            f.box(-r * .1f, -r * 1.14f, -z * .7f, r * .2f, -r * 1.02f, z * .3f, s);
            f.box(-r * .1f, r * 1.02f, -z * .7f, r * .2f, r * 1.14f, z * .3f, s);
            f.box(r * .8f, -r * .3f, z * .74f, r * 1.32f, r * .3f, z * 1.0f, TEAM());
        } break;
        case Hat::ExoHelm: {
            M c = mkm(g, 0xc9c5bd, Pat::Panel, TMH, 0, 1, .6f), l = mkm(g, 0x6af0ff, Pat::Plain, CODE_EMIS | 1), k = m(0x2a2e36);
            shell(.17f, -.95f, c);
            f.box(r * .6f, -r * .82f, -z * .15f, r * 1.24f, r * .82f, z * .38f, k);
            f.box(r * .7f, -r * .74f, z * .06f, r * 1.28f, r * .74f, z * .06f + px * 1.6f, l);
            f.box(-r * .8f, -px, z * .9f, r * .6f, px, z * 1.42f, k);
            for (f32 s : {-1.f, 1.f}) f.ell(0, s * r * 1.14f, 0, r * .3f, r * .12f, r * .3f, k);
        } break;
        case Hat::Visor: {
            M l = mkm(g, 0x6af0ff, Pat::Holo, CODE_EMIS | 2), k = m(0xe8ecf0, Pat::Plain, 0, .5f);
            f.fill({r * .3f, -r * 1.15f, -z * .1f}, {r * 1.3f, r * 1.15f, z * .5f}, [&](vec3 q) {
                f32 e = std::hypot(q.x, q.y) / r;
                return e > .98f && e < 1.14f && q.z > -z * .04f && q.z < z * .38f ? (int)l : -1;
            });
            for (f32 s : {-1.f, 1.f}) f.box(-r * .3f, s * r * 1.05f - px, -z * .08f, r * .4f, s * r * 1.05f + px, z * .42f, k);
        } break;
        case Hat::Halo: {
            M l = mkm(g, 0xfff0a0, Pat::Plain, CODE_EMIS | 1);
            f.fill({-r * 1.2f, -r * 1.2f, z * 1.4f}, {r * 1.2f, r * 1.2f, z * 1.9f}, [&](vec3 q) {
                f32 e = std::hypot(q.x, q.y);
                return std::fabs(e - r * .85f) < px * 1.2f && std::fabs(q.z - z * 1.65f) < px ? (int)l : -1;
            });
        } break;
        case Hat::Headphones: {
            M c = m(0xd0d0d0, Pat::Plain, D2, .4f), k = m(0x2e2e34);
            f.fill({-r * .3f, -r * 1.3f, 0}, {r * .3f, r * 1.3f, z * 1.5f}, [&](vec3 q) {
                f32 e = std::hypot(q.y / r, q.z / z);
                return e > 1.10f && e < 1.24f && std::fabs(q.x) < px * 1.2f ? (int)c : -1;
            });
            for (f32 s : {-1.f, 1.f}) {
                f.ell(0, s * r * 1.08f, 0, r * .34f, r * .22f, z * .36f, c);
                f.ell(0, s * r * 1.2f, 0, r * .20f, r * .12f, z * .22f, k);
            }
        } break;
        case Hat::Beanie: {
            M c = m(0xd8d8d8, Pat::Knit, D2);
            shell(.13f, .36f, c);
            band(.38f, 1.16f, c, 3);
            f.ell(-r * .05f, 0, z * 1.35f, r * .24f, r * .24f, r * .24f, m(0xf4f0e8, Pat::Fur));
        } break;
        case Hat::Glasses: {
            M k = m(0x2a2a30), gl = mkm(g, 0xd8eef8, Pat::Plain, 0, 0, 1, .9f);
            for (f32 s : {-1.f, 1.f}) {
                f.fill({r * .7f, s * r * .38f - r * .4f, -z * .2f}, {r * 1.1f, s * r * .38f + r * .4f, z * .4f}, [&](vec3 q) {
                    f32 e = std::hypot(q.y - s * r * .38f, (q.z - z * .12f));
                    return q.x > r * .86f && q.x < r * .98f && e < r * .31f ? (int)(e > r * .22f ? k : gl) : -1;
                });
                f.box(0, s * r * .96f - px * .5f, z * .12f, r * .9f, s * r * .96f + px * .5f, z * .12f + px, k);
            }
        } break;
        case Hat::FlowerCrown: {
            u32 cs[4] = {0xf28aa8, 0xf7d85a, 0xfaf6ea, 0xb08af0};
            M gr = m(0x5f9a3c, Pat::Leaves);
            for (int i = 0; i < 14; i++) {
                f32 an = (f32)i * TAU / 14;
                f.ell(std::cos(an) * r * 1.0f, std::sin(an) * r * 1.0f, z * .55f, px * 1.5f, px * 1.5f, px * 1.4f,
                    i & 1 ? m(cs[(i / 2) % 4], Pat::Plain) : gr);
            }
        } break;
        default: break;
    }
    headHole(f, race, false);
}

// ================================================================ 持ち物 (原点 = 手)
void held(Grid& g, Held h, Dir d, int pose) {
    Fig f(g, d);
    const f32 px = f.px();
    vec3 ax = pose == 0 ? normalize(vec3{.16f, .10f, 1})
                        : (pose == 1 ? normalize(vec3{-.45f, .18f, 1}) : normalize(vec3{1, .05f, .12f}));  // 道具の軸 (前, 右, 上)
    vec3 sd = normalize(cross(ax, vec3{0, 1, 0}));
    if (sd.x < 0) sd = sd * -1.f;  // 刃の向く側
    auto P = [&](f32 t, f32 s = 0, f32 r = 0) { return ax * t + sd * s + vec3{0, 1, 0} * r; };
    auto wd = [&] { return mkm(g, 0x7a5533, Pat::PlankV); };
    auto st = [&] { return mkm(g, 0xc4ccd4, Pat::Metal, 0, 0, 1, .7f); };
    auto dk = [&] { return mkm(g, 0x3a3e46, Pat::Metal, 0, 0, 1, .4f); };
    auto gd = [&] { return mkm(g, 0xf0c24c, Pat::Metal, 0, 0, 1, .6f); };
    auto lt = [&] { return mkm(g, 0x6b4a2e, Pat::Leather); };
    auto em = [&](u32 c) { return mkm(g, c, Pat::Plain, CODE_EMIS | 1); };
    auto bar = [&](f32 a, f32 b, f32 r0, M m, f32 r1 = -1) { f.beam(P(a), P(b), r0, m, r1); };
    auto plate = [&](vec3 c, f32 rf, f32 rr, f32 ru, M m) { f.ell(c.x, c.y, c.z, rf, rr, ru, m); };
    f32 u = px * .9f;
    switch (h) {
        case Held::Club:
            bar(-.08f, .22f, u, wd());
            bar(.18f, .46f, .045f, wd(), .075f);
            for (int i = 0; i < 4; i++) {
                vec3 q = P(.28f + (f32)(i / 2) * .10f, i & 1 ? .07f : -.07f);
                plate(q, px, px, px, st());
            }
            break;
        case Held::Spear:
            bar(-.34f, .62f, u, wd());
            bar(.60f, .80f, .045f, st(), px * .2f);
            bar(.56f, .62f, .035f, lt());
            break;
        case Held::Axe:
            bar(-.12f, .42f, u, wd());
            f.beam(P(.36f, .02f), P(.36f, .16f), .055f, st(), .10f);
            f.beam(P(.36f), P(.36f, -.07f), .04f, st());
            break;
        case Held::Pickaxe: {
            M w = wd(), s = st();
            bar(-.14f, .42f, u, w);
            for (int k = 0; k < 2; k++) {
                f32 q = k ? 1.f : -1.f;
                f.beam(P(.42f), P(.40f, q * .14f), .036f, s);
                f.beam(P(.40f, q * .14f), P(.32f, q * .27f), .032f, s, px * .2f);
            }
        } break;
        case Held::Hoe:
            bar(-.20f, .52f, u, wd());
            f.beam(P(.52f), P(.50f, .15f), .030f, st());
            f.beam(P(.50f, .15f), P(.42f, .17f), .045f, st());
            break;
        case Held::Hammer:
            bar(-.10f, .32f, u, wd());
            f.beam(P(.34f, -.12f), P(.34f, .12f), .070f, dk());
            break;
        case Held::FishingRod: {
            bar(-.12f, .30f, u * 1.2f, lt());
            f.beam(P(.28f), P(.86f, .16f), px * .55f, wd(), px * .3f);
            M ln = mkm(g, 0xe8f0f4);
            vec3 q = P(.86f, .16f);
            f.beam(q, {q.x + .10f, q.y, q.z - .62f}, px * .25f, ln);
            plate({q.x + .10f, q.y, q.z - .64f}, px, px, px * 1.3f, mkm(g, 0xe04a3a));
        } break;
        case Held::Basket: {
            M b = mkm(g, 0xb98f52, Pat::Weave);
            f.barrel(.03f, 0, -.24f, -.08f, .10f, .13f, .13f, .16f, b);
            f.fill({-.1f, -.2f, -.12f}, {.16f, .2f, .08f}, [&](vec3 q) {
                f32 e = std::hypot(q.y / .14f, (q.z + .08f) / .13f);
                return e > .86f && e < 1.12f && q.z > -.08f && std::fabs(q.x - .03f) < px ? (int)b : -1;
            });
            u32 cs[3] = {0xd9362f, 0x86c552, 0xf0a030};
            for (int i = 0; i < 6; i++)
                f.ell(.03f + (f32)(i % 2) * .06f - .03f, -.09f + (f32)(i % 3) * .09f, -.07f, .045f, .045f, .045f, mkm(g, cs[i % 3]));
        } break;
        case Held::Torch:
            bar(-.12f, .24f, u * 1.1f, wd());
            bar(.20f, .30f, .045f, lt());
            {
                vec3 q = P(.38f);
                f.ell(q.x, q.y, q.z, .065f, .065f, .10f, em(0xff8a2a));
                f.ell(q.x, q.y, q.z - .01f, .035f, .035f, .06f, em(0xffe07a));
            }
            break;
        case Held::Staff:
            bar(-.40f, .58f, u * 1.1f, wd());
            {
                vec3 q = P(.66f);
                plate(q, .065f, .065f, .075f, mkm(g, 0x8af0c8, Pat::Crystal, CODE_EMIS | 5));
                for (f32 s : {-1.f, 1.f}) f.beam(P(.56f), P(.70f, s * .08f), px * .7f, wd(), px * .4f);
            }
            break;
        case Held::Sword: {
            bar(-.09f, .03f, u, lt());
            f.beam(P(.04f, -.09f), P(.04f, .09f), px * .9f, gd());
            bar(.05f, .56f, px * 1.35f, st(), px * .5f);
            bar(-.11f, -.08f, px * 1.3f, gd());
        } break;
        case Held::Shield: {
            M t = mkm(g, 0xc9c5bd, Pat::PlankV, TM), r = st(), e = gd();
            f.fill({.02f, -.22f, -.28f}, {.12f, .22f, .22f}, [&](vec3 q) {
                f32 z = q.z + .02f, w = z > 0 ? .19f : .19f * (1 - sq(z / .26f));
                f32 a = std::fabs(q.y);
                if (a > w || z > .20f || z < -.25f) return -1;
                f32 cx = .085f - a * .18f;
                if (std::fabs(q.x - cx) > px * 1.1f) return -1;
                return a > w - px * 1.3f || z > .20f - px * 1.3f ? (int)r : (std::hypot(q.y, z - .02f) < .055f ? (int)e : (int)t);
            });
        } break;
        case Held::Bow: {
            M w = wd(), s = mkm(g, 0xf0ece0);
            vec3 q = P(-.36f, -.08f);
            for (int i = 1; i <= 10; i++) {
                f32 a = (f32)i / 10.f;
                vec3 e = P(-.36f + .72f * a, -.08f + .16f * std::sin(a * PI));
                f.beam(q, e, px * .9f, w);
                q = e;
            }
            f.beam(P(-.36f, -.08f), P(.36f, -.08f), px * .3f, s);
            if (pose == 2) f.beam(P(0, -.20f), P(0, .16f), px * .5f, w);
        } break;
        case Held::Halberd:
            bar(-.40f, .66f, u, wd());
            bar(.64f, .86f, .035f, st(), px * .2f);
            f.beam(P(.58f, .02f), P(.58f, .15f), .045f, st(), .09f);
            f.beam(P(.58f), P(.56f, -.10f), .028f, st(), px * .3f);
            break;
        case Held::Mace:
            bar(-.12f, .30f, u, dk());
            {
                vec3 q = P(.38f);
                M s = st();
                plate(q, .07f, .07f, .07f, s);
                for (int i = 0; i < 8; i++) {
                    f32 a = (f32)i * TAU / 8;
                    f.beam(q, {q.x + std::cos(a) * .10f, q.y + std::sin(a) * .10f, q.z + (i & 1 ? .05f : -.05f)}, px * .9f, s, px * .3f);
                }
            }
            break;
        case Held::Musket:
            bar(-.26f, .10f, .035f, wd());
            bar(-.30f, -.16f, .055f, wd(), .04f);
            bar(.0f, .74f, px * .85f, dk());
            bar(.08f, .44f, px * 1.2f, wd());
            bar(.72f, .88f, px * .5f, st());
            break;
        case Held::Rifle:
            bar(-.24f, .06f, .036f, dk());
            bar(-.02f, .22f, .045f, dk());
            bar(.20f, .52f, px * .9f, dk());
            f.beam(P(.06f), P(.02f, .14f), .03f, dk());
            f.beam(P(.02f, -.06f), P(.16f, -.06f), px * .9f, dk());
            break;
        case Held::LaserGun: {
            M w = mkm(g, 0xe8ecf0, Pat::Panel, 0, 0, 1, .5f), l = em(0x6af0ff);
            bar(-.18f, .10f, .055f, w);
            bar(.08f, .36f, .036f, dk());
            bar(.34f, .42f, .045f, l);
            f.beam(P(-.10f, -.05f), P(.10f, -.05f), px * .7f, l);
            f.beam(P(-.04f), P(-.08f, .12f), .032f, dk());
        } break;
        case Held::Wand:
            bar(-.06f, .24f, px * .8f, wd());
            {
                vec3 q = P(.28f);
                M l = em(0xffe07a);
                plate(q, .035f, .035f, .035f, l);
                for (int i = 0; i < 4; i++) {
                    f32 a = (f32)i * PI / 2 + .4f;
                    plate(q + vec3{std::cos(a) * .07f, 0, std::sin(a) * .07f}, px * .5f, px * .5f, px * .5f, l);
                }
            }
            break;
        case Held::Book: {
            M c = mkm(g, 0xd0d0d0, Pat::Leather, D2), p = mkm(g, 0xf6f0e0);
            f.box(.02f, -.10f, -.02f, .16f, .10f, .02f, c);
            f.box(.03f, -.09f, .015f, .15f, -.005f, .045f, p);
            f.box(.03f, .005f, .015f, .15f, .09f, .045f, p);
        } break;
        case Held::Mug: {
            M c = wd();
            f.barrel(.05f, 0, -.04f, .09f, .05f, .05f, .055f, .055f, c);
            f.barrel(.05f, 0, .085f, .115f, .055f, .055f, .05f, .05f, mkm(g, 0xfff8e8));
            f.box(.03f, .05f, 0, .07f, .085f, .06f, c);
        } break;
        case Held::Pan: {
            M c = dk();
            f.beam({0, 0, 0}, {.16f, 0, .03f}, px * .8f, c);
            f.barrel(.26f, 0, .01f, .06f, .10f, .10f, .115f, .115f, c);
            f.barrel(.26f, 0, .055f, .075f, .07f, .07f, .06f, .06f, mkm(g, 0xf7d64a));
        } break;
        case Held::Syringe:
            bar(-.03f, .12f, .028f, mkm(g, 0xd8f0f8, Pat::Plain, 0, 0, 1, .8f));
            bar(.12f, .20f, px * .35f, st());
            bar(-.08f, -.03f, px * .7f, st());
            break;
        case Held::Scythe:
            bar(-.36f, .52f, u, wd());
            {
                M s = st();
                vec3 q = P(.52f);
                for (int i = 1; i <= 6; i++) {
                    f32 a = (f32)i / 6.f;
                    vec3 e = P(.52f + .06f * std::sin(a * 2) - a * a * .16f, a * .36f);
                    f.beam(q, e, .032f * (1.1f - a * .7f), s);
                    q = e;
                }
            }
            break;
        case Held::Wrench:
            bar(-.08f, .18f, px * 1.0f, st());
            for (f32 s : {-1.f, 1.f}) f.beam(P(.18f), P(.27f, s * .05f), px * .9f, st());
            break;
        case Held::Briefcase: {
            M c = mkm(g, 0x6b4a2e, Pat::Leather);
            f.rbox(-.13f, -.045f, -.24f, .13f, .045f, -.05f, .02f, c);
            f.box(-.04f, -.015f, -.05f, .04f, .015f, 0, dk());
            f.box(-.02f, -.055f, -.14f, .02f, .055f, -.10f, gd());
        } break;
        case Held::Phone: {
            M c = mkm(g, 0x2a2e36), l = mkm(g, 0x9adcff, Pat::Plain, CODE_EMIS | 6);
            f.box(.03f, -.035f, -.02f, .055f, .035f, .12f, c);
            f.box(.015f, -.026f, 0, .03f, .026f, .105f, l);
        } break;
        case Held::Umbrella: {
            M c = mkm(g, 0xd8d8d8, Pat::Cloth, D2);
            bar(-.10f, .66f, px * .6f, dk());
            vec3 q = P(.52f);
            f.fill({q.x - .42f, q.y - .42f, q.z - .02f}, {q.x + .42f, q.y + .42f, q.z + .26f}, [&](vec3 w) {
                f32 e = std::hypot(w.x - q.x, w.y - q.y) / .40f, z = .20f * (1 - e * e);
                return e < 1 && std::fabs(w.z - q.z - z) < px * 1.1f ? (int)c : -1;
            });
        } break;
        case Held::Flag: {
            M t = mkm(g, 0xc9c5bd, Pat::Cloth, TM), e = gd();
            bar(-.36f, 1.02f, px * .8f, wd());
            plate(P(1.05f), px * 1.4f, px * 1.4f, px * 1.6f, e);
            f.fill({-.62f, -.12f, .3f}, {.12f, .30f, 1.1f}, [&](vec3 q) {
                vec3 b = P(tmax(0.f, q.z / tmax(.2f, ax.z)));
                f32 w = b.x - q.x;
                f32 wv = std::sin(w * 14) * .03f;
                return pose < 2 && w > 0 && w < .46f && q.z > .56f && q.z < .98f && std::fabs(q.y - b.y - wv) < px * .8f
                    ? (int)(std::hypot(w - .22f, q.z - .77f) < .07f ? e : t)
                    : -1;
            });
        } break;
        case Held::Bag: {
            M c = mkm(g, 0xb08a5a, Pat::Cloth);
            f.ell(.0f, 0, -.17f, .13f, .11f, .15f, c);
            f.beam({0, 0, 0}, {0, 0, -.06f}, .035f, lt());
        } break;
        case Held::Cane:
            bar(-.40f, .02f, px * .8f, wd());
            f.beam(P(.02f), P(.05f, -.08f), px * 1.0f, gd());
            break;
        case Held::Lute: {
            M w = mkm(g, 0xb8763a, Pat::PlankH), k = dk();
            f.ell(.10f, -.02f, -.08f, .06f, .13f, .12f, w);
            f.beam({.10f, .06f, -.02f}, {.08f, .34f, .18f}, px * 1.1f, lt());
            f.ell(.155f, -.02f, -.08f, .02f, .035f, .035f, k);
            f.beam({.08f, .32f, .17f}, {.08f, .40f, .20f}, px * 1.5f, w);
        } break;
        case Held::EnergyBlade:
            bar(-.10f, .06f, px * 1.2f, dk());
            bar(.06f, .66f, px * 1.25f, mkm(g, 0x8af8ff, Pat::Plain, CODE_EMIS | 1), px * .8f);
            break;
        case Held::Tablet: {
            M l = mkm(g, 0x8af0ff, Pat::Holo, CODE_EMIS | 3), c = mkm(g, 0xe8ecf0);
            f.box(.06f, -.11f, -.02f, .085f, .11f, .13f, c);
            f.box(.045f, -.095f, 0, .06f, .095f, .115f, l);
        } break;
        case Held::Bucket: {
            M m = mkm(g, 0x9aa2aa, Pat::Metal, 0, 0, 1, .4f);
            f.barrel(0, 0, -.24f, -.07f, .08f, .08f, .115f, .115f, m);
            f.barrel(0, 0, -.09f, -.06f, .09f, .09f, .09f, .09f, mkm(g, 0x5ac0ea));
            f.fill({-.02f, -.12f, -.07f}, {.02f, .12f, .02f}, [&](vec3 q) {
                f32 e = std::hypot(q.y / .11f, (q.z + .07f) / .075f);
                return e > .84f && e < 1.1f ? (int)m : -1;
            });
        } break;
        case Held::Flower: {
            bar(-.06f, .16f, px * .5f, mkm(g, 0x5f9a3c));
            vec3 q = P(.19f);
            for (int i = 0; i < 5; i++) {
                f32 a = (f32)i * TAU / 5;
                plate(q + vec3{0, std::cos(a) * .04f, std::sin(a) * .04f}, px, px, px, mkm(g, 0xf0607a, Pat::Plain, D2));
            }
            plate(q, px, px * .8f, px * .8f, mkm(g, 0xf7dc62));
        } break;
        default: break;
    }
}

// ================================================================ 背負い物 (原点 = 胸)
void back(Grid& g, Back b, Dir d) {
    Fig f(g, d);
    const f32 px = f.px();
    switch (b) {
        case Back::Cape: {
            M t = mkm(g, 0xc9c5bd, Pat::Cloth, TM), e = mkm(g, 0xf0c24c, Pat::Metal, 0, 0, 1, .5f);
            f.fill({-.34f, -.32f, -.62f}, {-.02f, .32f, .12f}, [&](vec3 q) {
                f32 u = (.10f - q.z) / .70f;
                if (u < 0 || u > 1) return -1;
                f32 w = .15f + .13f * u, bx = -.10f - .13f * u - .025f * std::cos(q.y * 26);
                return std::fabs(q.y) < w && std::fabs(q.x - bx) < px * 1.1f ? (int)(u > .94f || std::fabs(q.y) > w - px * 1.1f ? e : t) : -1;
            });
            f.box(-.12f, -.17f, .06f, .02f, .17f, .12f, t);
        } break;
        case Back::Backpack: {
            M c = mkm(g, 0xc8c8c8, Pat::Cloth, D2), l = mkm(g, 0x5a4030, Pat::Leather), r = mkm(g, 0xb0a080, Pat::Cloth);
            f.rbox(-.30f, -.14f, -.20f, -.09f, .14f, .13f, .04f, c);
            f.rbox(-.35f, -.10f, -.18f, -.26f, .10f, -.02f, .03f, c);
            f.beam({-.20f, -.16f, .17f}, {-.20f, .16f, .17f}, .05f, r);
            f.box(-.31f, -.08f, -.1f, -.10f, -.06f, .14f, l);
            f.box(-.31f, .06f, -.1f, -.10f, .08f, .14f, l);
        } break;
        case Back::Quiver: {
            M c = mkm(g, 0x7a5636, Pat::Leather), w = mkm(g, 0xd8c8a0), t = mkm(g, 0xc9c5bd, Pat::Feather, TM);
            f.beam({-.14f, -.07f, -.20f}, {-.15f, .09f, .12f}, .055f, c, .065f);
            for (int i = 0; i < 4; i++) {
                f32 s = (f32)(i % 2) * .05f - .02f, k = (f32)(i / 2) * .04f;
                f.beam({-.15f + k, .09f + s, .12f}, {-.15f + k, .12f + s, .24f}, px * .5f, w);
                f.beam({-.15f + k, .12f + s, .22f}, {-.15f + k, .13f + s, .28f}, px * .9f, t);
            }
        } break;
        case Back::Wings: {
            M a = mkm(g, 0xf6f4f0, Pat::Feather, 0, 0xc8d0dc, .8f);
            for (f32 s : {-1.f, 1.f})
                for (int i = 0; i < 9; i++) {
                    f32 u = (f32)i / 8.f;
                    vec3 r0{-.12f, s * (.05f + u * .34f), .05f + .24f * std::sin(u * 2.2f)};
                    f.beam(r0, {-.18f - u * .06f, s * (.10f + u * .52f), r0.z - .30f + u * .12f}, .040f, a, .018f);
                }
            for (f32 s : {-1.f, 1.f}) f.beam({-.10f, s * .05f, .05f}, {-.14f, s * .42f, .26f}, .035f, a, .02f);
        } break;
        case Back::Jetpack: {
            M m = mkm(g, 0xe0e4ea, Pat::Panel, 0, 0, 1, .5f), k = mkm(g, 0x3a3e46, Pat::Metal), l = mkm(g, 0x7af0ff, Pat::Plain, CODE_EMIS | 1),
              t = mkm(g, 0xc9c5bd, Pat::Panel, TM);
            for (f32 s : {-1.f, 1.f}) {
                f.barrel(-.19f, s * .085f, -.18f, .14f, .07f, .07f, .06f, .06f, m);
                f.ell(-.19f, s * .085f, .14f, .06f, .06f, .06f, t);
                f.barrel(-.19f, s * .085f, -.24f, -.18f, .06f, .06f, .045f, .045f, k);
                f.ell(-.19f, s * .085f, -.27f, .04f, .04f, .06f, l);
            }
            f.box(-.20f, -.06f, -.08f, -.10f, .06f, .10f, k);
        } break;
        case Back::Bundle: {
            M c = mkm(g, 0xb89868, Pat::Cloth), r = mkm(g, 0x6b4a2e), w = mkm(g, 0x8a6238, Pat::Bark);
            for (int i = 0; i < 5; i++)
                f.beam({-.20f - (f32)(i % 2) * .08f, -.24f, -.12f + (f32)(i / 2) * .10f},
                    {-.20f - (f32)(i % 2) * .08f, .24f, -.12f + (f32)(i / 2) * .10f}, .05f, i & 1 ? w : c);
            for (f32 s : {-.12f, .12f}) f.box(-.36f, s - px * .7f, -.18f, -.10f, s + px * .7f, .15f, r);
        } break;
        case Back::Tail: {
            M c = mkm(g, 0xc0c0c0, Pat::Fur, CODE_HAIR), t = mkm(g, 0xf4f0e8, Pat::Fur);
            vec3 q{-.10f, 0, -.26f};
            for (int i = 1; i <= 6; i++) {
                f32 u = (f32)i / 6.f;
                vec3 e{-.10f - .26f * std::sin(u * 1.8f), 0, -.26f + .42f * u * u};
                f.beam(q, e, .05f + .05f * std::sin(u * PI), i > 4 ? t : c, .05f + .04f * std::sin(u * PI));
                q = e;
            }
        } break;
        case Back::Shell: {
            M c = mkm(g, 0x5f8a6a, Pat::HexPanel, 0, 0x3a5a44, 1, .4f), e = mkm(g, 0xd8c890);
            f.ell(-.14f, 0, -.04f, .16f, .20f, .24f, c);
            f.ell(-.10f, 0, -.04f, .10f, .22f, .26f, e);
            f.ell(-.15f, 0, -.04f, .16f, .20f, .24f, c);
        } break;
        default: break;
    }
}

}  // namespace gb::vox
