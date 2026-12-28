// 種族ごとの建築様式と素材一式
#include "tools/artgen/models.h"

namespace gb::vox {

const Style& styleOf(int race) {
    static const Style S[art::RACES] = {
        // wood     woodD     stone     plaster   brick     thatch    roof      metal     accent    cloth     glass     modern    modern2   neon      形 天幕 国色
        {0x9a6b3f, 0x5f3f24, 0xa3a097, 0xeee5d0, 0xb0583f, 0xcaa75a, 0x9a8f86, 0x8f979f, 0xd8a13a, 0xd9cdb4, 0x5f87a8, 0xd9d6ce, 0xa9b0b8, 0x55e0ff,
            0, 0, .62f},  // Huma
        {0xb89a72, 0x6d5436, 0xb9bfae, 0xf0eedd, 0xa9a47e, 0x8fae4f, 0x8fa583, 0xb8c4a6, 0xe3d27a, 0xcfe0b8, 0x6fa79a, 0xe3e8da, 0xa9c49b, 0x7dff9a,
            1, 1, .50f},  // Sylva
        {0x7b5a3c, 0x46311f, 0x8d8f96, 0xb5b0a6, 0x8a6a5a, 0xa58d5c, 0x84868c, 0xb87a45, 0xd98b3a, 0xb69a78, 0x7a8ea0, 0x7f848d, 0x595e67, 0xffb347,
            2, 2, .55f},  // Gard
        {0x8a5a38, 0x4a2c1c, 0x9c7f6c, 0xc98f63, 0xa8503a, 0xb79055, 0x9d8476, 0x5d5753, 0xd4452f, 0xb98d62, 0x8a7a70, 0xa55f49, 0x3c3a3d, 0xff6a3c,
            3, 3, .60f},  // Orga
        {0xa98452, 0x6b4e2e, 0xd3bd8c, 0xeed9a8, 0xc99a63, 0xb7a467, 0xb4ab98, 0xa8a48a, 0x2fb3a5, 0xe8d9a8, 0x3f9d9a, 0xe3cf9f, 0x86ada3, 0x3ff5d6,
            4, 4, .55f},  // Saura
        {0xa24e34, 0x5e2a20, 0xb8a99a, 0xf3e4cf, 0xc26a4a, 0xd0a65a, 0x9c9189, 0xc99a4a, 0xf0b23e, 0xe9b35c, 0x86a0b8, 0xe9dac8, 0xb4473a, 0xff5fc4,
            5, 5, .66f},  // Feria
        {0x9fb0b0, 0x5f7a80, 0xc9d6d6, 0xe8f3f3, 0xa8c0c4, 0xb9c9a8, 0x93adb4, 0xa9c4cc, 0xf08a7a, 0xcfeaf0, 0x3fa2c9, 0xe8f1f3, 0x93c4d4, 0x48f0ff,
            6, 6, .55f},  // Nerea
        {0x8c7a68, 0x4d443d, 0x8c9196, 0xb9bfc4, 0x9a6f52, 0x9a9a92, 0x90959b, 0xa9b2b9, 0xc98344, 0xa8b0b8, 0x6fa3c4, 0xbcc3ca, 0x6d757e, 0xb98cff,
            7, 7, .48f},  // Automa
    };
    return S[race];
}

static Mat make(u32 c, Pat p, f32 sc, f32 var, u8 code, u32 c2, f32 gloss) {
    Mat m;
    m.col = rgb(c);
    m.col2 = c2 ? rgb(c2) : m.col * .55f;
    m.pat = p;
    m.scale = sc;
    m.var = var;
    m.code = code;
    m.gloss = gloss;
    return m;
}

Kit::Kit(Grid& gr, int r) : g(gr), s(styleOf(r)), race(r) {
    auto mk = [&](u32 c, Pat p, f32 sc = 1, f32 var = .05f, u8 code = 0, u32 c2 = 0, f32 gloss = 0) {
        return g.mat(make(c, p, sc, var, code, c2, gloss));
    };
    auto aged = [&](M m, f32 grime, f32 streak, f32 wear, f32 moss = 0, f32 rust = 0) {
        Mat& q = g.mats[m];
        q.grime = grime;
        q.streak = streak;
        q.wear = wear;
        q.moss = moss;
        q.rust = rust;
        return m;
    };
    u8 team = (u8)(art::CODE_TEAM0 + (int)(s.teamRoof * 63));
    f32 mossy = race == 1 ? .85f : (race == 6 ? .30f : (race == 3 || race == 4 || race == 7 ? 0.f : .42f));
    constexpr Pat woodPat[8] = {Pat::PlankH, Pat::PlankV, Pat::LogWall, Pat::LogWall, Pat::Weave, Pat::PlankV, Pat::PlankH, Pat::Corrug};
    wood = aged(mk(s.wood, woodPat[r]), .45f, .3f, .35f, mossy * .5f, r == 7 ? .7f : 0.f);
    woodD = aged(mk(s.woodD, Pat::PlankV), .3f, .2f, .5f);
    constexpr Pat stonePat[8] = {Pat::Block, Pat::Cobble, Pat::Ashlar, Pat::Cobble, Pat::Ashlar, Pat::Block, Pat::Block, Pat::Rivet};
    stone = aged(mk(s.stone, stonePat[r]), .5f, .45f, .5f, mossy, r == 7 ? .5f : 0.f);
    stoneD = aged(mk(((s.stone >> 1) & 0x7f7f7f) + 0x181818, r == 7 ? Pat::Rivet : Pat::Block), .4f, .3f, .4f, mossy * .8f);
    constexpr Pat plPat[8] = {Pat::Plaster, Pat::Wattle, Pat::Plaster, Pat::Adobe, Pat::Adobe, Pat::Plaster, Pat::Plaster, Pat::Panel};
    plaster = aged(mk(s.plaster, plPat[r], 1, .035f, (u8)(art::CODE_DYE1 + (r == 7 ? 2 : 3)), r == 1 ? 0xa98d62 : 0), .5f, .35f, .2f, mossy * .35f,
        r == 7 ? .4f : 0.f);
    constexpr Pat brPat[8] = {Pat::Brick, Pat::Block, Pat::Brick, Pat::Brick, Pat::Brick, Pat::Brick, Pat::Mosaic, Pat::Rust};
    brick = aged(mk(s.brick, brPat[r], 1, .05f, 0, r == 0 ? 0xcdbfae : (r == 6 ? 0xe6f2f4 : (r == 7 ? 0x6a4630 : 0))), .45f, .5f, .25f, mossy * .5f);
    constexpr Pat thPat[8] = {Pat::Thatch, Pat::Turf, Pat::Thatch, Pat::Hide, Pat::Thatch, Pat::Thatch, Pat::Thatch, Pat::Corrug};
    thatch = aged(mk(s.thatch, thPat[r], 1, .05f, 0, r == 1 ? 0x557a34 : 0), .1f, .2f, .2f, mossy, r == 7 ? .8f : 0.f);
    constexpr Pat rfPat[8] = {Pat::Shingle, Pat::Scale, Pat::Slate, Pat::Hide, Pat::Tile, Pat::Tile, Pat::Shellrib, Pat::Rivet};
    roof = aged(mk(s.roof, rfPat[r], r == 6 ? 1.2f : (r == 1 ? 1.3f : 1.f), .05f, team), .1f, .25f, .35f, mossy * .75f, r == 7 ? .45f : 0.f);
    roofPlain = aged(mk(s.roof, Pat::Plaster, 1, .04f, team), .2f, .3f, .2f);
    constexpr u32 ridgeC[8] = {0x6e5a4a, 0x7a6a42, 0x5a5c62, 0x4a2c1c, 0x2fb3a5, 0xb03a2c, 0xf4efe6, 0xc98344};
    ridge = aged(mk(ridgeC[r], r == 5 ? Pat::Plain : (r == 7 ? Pat::Metal : Pat::PlankH), 1, .05f), .1f, .2f, .5f, mossy * .4f);
    metal = aged(mk(s.metal, Pat::Metal), .2f, .2f, .3f, 0, r == 7 || r == 3 ? .45f : .15f);
    metalD = aged(mk(0x4a4e55, Pat::Metal), .2f, .2f, .3f, 0, .30f);
    accent = mk(s.accent, r == 4 ? Pat::Mosaic : Pat::Plain, 1, .04f, 0, r == 4 ? 0xf4e2b0 : 0);
    cloth = mk(0xc9c5bd, Pat::Cloth, 1, .05f, art::CODE_TEAM0 + 62);
    constexpr Pat clPat[8] = {Pat::Cloth, Pat::Weave, Pat::Hide, Pat::Hide, Pat::Weave, Pat::Quilt, Pat::Shellrib, Pat::Rust};
    cloth2 = aged(mk(s.cloth, clPat[r]), .5f, .3f, 0);
    glass = mk(s.glass, Pat::Window, 1, .02f, art::CODE_EMIS, 0x39414a);
    winLit = mk(0xffd98a, Pat::Plain, 1, .02f, art::CODE_EMIS | 6);
    modern = aged(mk(s.modern, r == 7 ? Pat::Panel : (r == 5 ? Pat::Herring : Pat::Concrete), 1, .02f, art::CODE_DYE1 + 1), .35f, .45f, .1f);
    modern2 = aged(mk(s.modern2, Pat::Concrete, 1, .03f), .35f, .4f, .1f);
    concrete = aged(mk(0xa9aaa8, Pat::Concrete, 1, .04f), .5f, .5f, .3f);
    dark = mk(0x2e3138, Pat::Plain, 1, .06f);
    white = aged(mk(0xe9e9e4, Pat::Plaster, 1, .02f), .3f, .4f, .1f);
    neon = mk(s.neon, Pat::Plain, 1, 0, art::CODE_EMIS | 1);
    neonW = mk(0xf4fbff, Pat::Plain, 1, 0, art::CODE_EMIS | 2);
    green = mk(0x4f8f3a, Pat::Leaves, 1, .06f, art::CODE_LEAF);
    greenB = mk(0x7cb84f, Pat::Leaves, 1, .06f, art::CODE_LEAF);
    soil = mk(0x6e5238, Pat::Noise);
    gold = mk(0xf0c24c, Pat::Metal, 1, .03f, 0, 0, .3f);
    asphalt = mk(0x55585e, Pat::Noise);
    water = mk(0x4db4e0, Pat::Plain, 1, .05f, 0, 0, .8f);
    bone = mk(0xeee4cc, Pat::Noise);
    constexpr u32 trimC[8] = {0xefeadf, 0x8a6c46, 0x6f7178, 0x4a2c1c, 0xf0dfb4, 0x7a2e22, 0xf2f8f8, 0xb87a45};
    trim = mk(trimC[r], Pat::Plain, 1, .04f);
    doorM = aged(mk(0xb8b2a8, Pat::PlankV, .8f, .05f, art::CODE_DYE2 + 7), .4f, .2f, .4f);
    curtain = mk(0xf0e8dc, Pat::Cloth, 1, .03f, art::CODE_DYE2 + 3);
}
M Kit::solarM() {
    if (!pv) {
        Mat m = make(0x27406e, Pat::Window, 1.1f, .02f, 0, 0x9fb4cf, .8f);
        m.grime = 0;
        pv = g.mat(m);
    }
    return pv;
}
M Kit::railM() {
    if (!rail) {
        Mat m = make(0xb3d1e0, Pat::Plain, 1, .02f, 0, 0, .6f);
        m.grime = 0;
        rail = g.mat(m);
    }
    return rail;
}
M Kit::fireM(int i) {
    if (!fire1) {
        fire1 = g.mat(0xff8a2a, Pat::Plain, 1, .05f, art::CODE_EMIS | 1);
        fire2 = g.mat(0xffdf70, Pat::Plain, 1, .05f, art::CODE_EMIS | 1);
    }
    return i ? fire2 : fire1;
}
M Kit::flower(int i) {
    constexpr u32 A[8] = {0xf28aa8, 0xf6f0d8, 0xe08a3a, 0xd8402c, 0xf0a030, 0xf5a0c0, 0xf08a7a, 0x9a8cff},
                  B[8] = {0xf6d85a, 0xc9a8f0, 0xf5d060, 0xf0a030, 0xe85a8a, 0xe04848, 0xffe0a8, 0x8ef0ff};
    if (!flowerA) {
        flowerA = g.mat(A[race], Pat::Leaves, .8f, .1f);
        flowerB = g.mat(B[race], Pat::Leaves, .8f, .1f);
    }
    return i ? flowerB : flowerA;
}
M Kit::glassWall() {
    if (!gl) {
        constexpr u32 frame[8] = {0xb9c0c8, 0xd8e4c8, 0x6a5a48, 0x3a3234, 0xe0cfa0, 0x8a3226, 0xeef8fb, 0x59606a};
        Mat m = make(s.glass, Pat::Glass, race == 2 ? 1.25f : (race == 6 ? .9f : 1.05f), .02f, art::CODE_EMIS, frame[race], .2f);
        gl = g.mat(m);
    }
    return gl;
}
M Kit::shellM() {
    if (!shell) {
        constexpr Pat P[8] = {Pat::Panel, Pat::Feather, Pat::Rivet, Pat::Plate, Pat::Mosaic, Pat::Brocade, Pat::Shellrib, Pat::HexPanel};
        constexpr u32 C[8] = {0xe9ecef, 0xe0ead2, 0x8c919a, 0x6a4a44, 0xeedcae, 0xe8dccc, 0xf2f8fa, 0xc2c9d0};
        Mat m = make(C[race], P[race], 1.5f, .02f, 0, race == 4 ? 0x2fb3a5 : (race == 5 ? 0xe0b24a : s.modern2), .45f);
        shell = g.mat(m);
    }
    return shell;
}
M Kit::teamPanel() {
    if (!teamP) teamP = g.mat(make(0xb4b4b8, Pat::Panel, 1.4f, .02f, art::CODE_TEAM0 + 55, 0, .45f));
    return teamP;
}
M Kit::crystalM() {
    if (!crystalM_) {
        Mat m = make(0, Pat::Crystal, 1.6f, .02f, art::CODE_EMIS | 3, s.neon, .5f);
        m.col = lerp(rgb(s.glass), vec3{1, 1, 1}, .25f);
        crystalM_ = g.mat(m);
    }
    return crystalM_;
}
M Kit::waterfall() {
    if (!fall) {
        Mat m = make(0x9fdcf2, Pat::Stripe, .22f, .04f, 0, 0x5fb8e0, .7f);
        m.grime = 0;
        fall = g.mat(m);
    }
    return fall;
}

}  // namespace gb::vox
