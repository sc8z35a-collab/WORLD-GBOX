// 爆弾 31 種: 置き方 (すぐ・時間を決めて・ふれたら) と、1 つずつちがう起き方
// 国を丸ごと消す爆弾は作らない。どの爆弾も、このゲームの中だけの効果
#include "game/sim/powers.h"

namespace gb::sim {
using art::Beast;
using art::Ground;
using art::Prop;
using art::Race;
using art::Tree;

const f32 BOMB_DMG[6] = {0, .5f, .75f, 1, 1.5f, 2}, BOMB_R[6] = {0, .6f, .8f, 1, 1.25f, 1.5f};
const BombDef& bombDef(int kind) {  // 範囲と傷の量は、大きさ 3 のとき。傷は「建物の耐久度」の数で、端では半分になる
    static const BombDef D[BOMBS + 1] = {
        {"", "", 0, 0, 0},
        {"花火玉", "空に花が開き、みんなが笑顔になる", 1, 5, 0},
        {"小さな爆弾", "低い家を 1 軒こわす。高い建物は傷つくだけ", 1, 3, 400},
        {"大きな爆弾", "街の一角をこわす。Lv10 から先の高い建物は、1 度では残る", 1, 10, 3000},
        {"つらなり爆弾", "一列に、8 回続けて爆発する", 1, 4, 900},
        {"転がる火薬だる", "坂を転がり、ぶつかると爆発する", 1, 5, 700},
        {"時計爆弾", "決めた月に爆発する。見つけた兵が止めることもある", 1, 8, 2200},
        {"ふみつけ爆弾", "だれかが上を通ると爆発する", 1, 3, 500},
        {"もぐり爆弾", "地下で爆発し、建物が沈む", 1, 6, 2600},
        {"炎の海", "広く燃え、森に火が移る", 2, 12, 60},
        {"こおり爆弾", "水面と生き物が、しばらくこおる", 2, 10, 0},
        {"かみなり爆弾", "雷が何本も落ちる", 2, 8, 90},
        {"大水爆弾", "水があふれ、火事も消える", 2, 10, 200},
        {"突風爆弾", "生き物と物を外へ飛ばす", 2, 12, 60},
        {"どくぎり爆弾", "体が弱る霧が残り、風で流れる", 2, 8, 0},
        {"ひかり爆弾", "しばらく目が見えず、戦いが止まる", 2, 15, 0},
        {"おと爆弾", "窓が割れ、動物が逃げる", 2, 15, 0},
        {"山づくり爆弾", "地面が盛り上がり、山になる", 3, 8, 0},
        {"大穴爆弾", "深い穴があく。海の近くは湾になる", 3, 10, 2600},
        {"砂漠爆弾", "土地がかわき、砂漠になる", 3, 12, 0},
        {"森づくり爆弾", "一面に木が育つ", 3, 12, 0},
        {"溶岩爆弾", "溶岩が流れ、冷えると岩になる", 3, 8, 300},
        {"海づくり爆弾", "土地が沈み、海になる", 3, 15, 0},
        {"まったいら爆弾", "山も谷も平らになる", 3, 10, 0},
        {"橋かけ爆弾", "海や谷に、一本の道ができる", 3, 20, 0},
        {"重力爆弾", "まわりの物を中心に集める", 4, 10, 1200},
        {"時止め爆弾", "範囲の中だけ、時間が止まる", 4, 8, 0},
        {"いれかえ爆弾", "選んだ 2 つの場所の、土地と生き物を入れかえる。建物は動かない", 4, 8, 0},
        {"ちぢみ爆弾", "生き物が半年の間、小さくなる", 4, 6, 0},
        {"電気止め爆弾", "発電所、蓄電所、オートマが 3 か月止まる。ためた電気は消えない", 4, 20, 0},
        {"星落とし", "巨大な隕石が降り、めずらしい鉱石が残る", 4, 25, 20000},
        {"びっくり爆弾", "ニワトリが大量に出てくる", 4, 5, 0},
    };
    return D[clamp(kind, 0, BOMBS)];
}

namespace {
bool ore(u16 o) { return isProp(o) && propOf(o) >= Prop::OreStone && propOf(o) <= Prop::OreUranium; }
f32 hold(f32 e0, f32 e1, f32 d) {
    const f32 k = sat((d - e0) / (e1 - e0));
    return 1.f - k * k * (3 - 2 * k);
}  // e0 までは 1、e1 で 0
bool lands(int kind) { return kind >= 17 && kind <= 24; }
}  // namespace

// ------------------------------------------------------------ 置く
void Sim::dropBomb(int kind, vec2 at, int size, int mode, f32 wait, int nation, vec2 to) {
    if (kind < 1 || kind > BOMBS || !w.in((int)at.x, (int)at.y)) return;
    size = clamp(size, 1, 5);
    const bool god = nation == -1;
    const BombDef& d = bombDef(kind);
    const f32 r = d.r * BOMB_R[size];
    if (god && lands(kind) && rule(RU_CRATER)) {
        say("ルール「爆発で地形が変わる」で、土地は変わらないことになっています");
        return;
    }
    if (god && kind == 27 && to.x <= 0 && to.y <= 0) {
        say("入れかえる場所を、もう 1 つ選んでください");
        return;
    }
    auto put = [&](Hz k, f32 life, f32 rad, vec2 vel = {}) {
        const size_t n = hazards.size();
        hazard(k, at, life, rad, d.dmg * BOMB_DMG[size], vel, nation);
        if (hazards.size() == n) {
            if (god) say("爆弾や災いが多すぎます。少し待ってください");
            return;
        }
        Hazard& h = hazards.back();
        h.what = (u8)kind;
        h.size = (u8)size;
        h.to = to;
    };
    if (kind == 5) {
        const f32 a = rng.f() * TAU;
        put(Hz::Barrel, 420, r, to.x > 0 || to.y > 0 ? normalize(to - at + vec2{.01f, 0}) * .22f : vec2{std::cos(a), std::sin(a)} * .12f);
        return;
    }
    if (kind == 6) {
        put(Hz::Fuse, wait > 0 ? wait : 3.f * MONTH, r);
        return;
    }
    if (mode == 2 || kind == 7) {
        put(Hz::Mine, 20.f * YEAR, r);
        return;
    }
    if (mode == 1) {
        put(Hz::Fuse, tmax(2.f, wait), r);
        return;
    }
    blast(kind, at, size, nation, to);
}

// ------------------------------------------------------------ 起きる
void Sim::blast(int kind, vec2 at, int size, int nation, vec2 to) {
    if (kind < 1 || kind > BOMBS) return;
    size = clamp(size, 1, 5);
    const BombDef& d = bombDef(kind);
    const f32 r = d.r * BOMB_R[size], dmg = d.dmg * BOMB_DMG[size];
    const bool shape = rule(RU_CRATER) == 0;
    booms_++;
    auto spot = [&](f32 q) {
        const f32 a = rng.f() * TAU, l = std::sqrt(rng.f()) * q;
        return at + vec2{std::cos(a) * l, std::sin(a) * l};
    };
    auto many = [&](f32 life, f32 rad, vec2 vel = {}) {
        const size_t n = hazards.size();
        hazard(Hz::Boom, at, life, rad, dmg, vel, nation);
        if (hazards.size() > n) {
            Hazard& h = hazards.back();
            h.what = (u8)kind;
            h.size = (u8)size;
        }
    };
    auto daze = [&](f32 q, int man, int beast) {  // 動けなくする
        nearPeople(at, q, [&](int i) {
            Person& p = P[(size_t)i];
            if (!((p.flags & PF_GIFT) && status(p, ST_GUARD))) p.stun = (u8)tmax<int>(p.stun, tmin(250, man));
        });
        nearAnimals(at, q, [&](int i) {
            Animal& a = A[(size_t)i];
            if (!beastStatus(a, ST_GUARD)) a.stun = (u8)tmax<int>(a.stun, tmin(250, beastDef(a.kind).flags & BF_BOSS ? beast / 3 : beast));
        });
    };
    switch (kind) {
        // ======== 火と衝撃
        case 1:
            many(12.f * (f32)(4 + size * 2), r);
            for (int i : folkIn(at, r + 6)) {
                Person& p = P[(size_t)i];
                p.mood = (u8)tmin(255, p.mood + 26);
                p.fun = (u8)tmin(255, p.fun + 60);
            }
            if (const int c = cityNear(at, r + 20); c >= 0) C[(size_t)c].joy = tmin(100.f, C[(size_t)c].joy + 3);
            emit(Ev::Cheer, at, .5f, 1);
            break;
        case 2: explode(at, r, dmg, nation, true, 1.2f); break;
        case 3: explode(at, r, dmg, nation, true, 5.f); break;
        case 4: {
            const f32 a = rng.f() * TAU;
            const vec2 u = to.x > 0 || to.y > 0 ? normalize(to - at + vec2{.01f, 0}) : vec2{std::cos(a), std::sin(a)};
            many(12.f * 8 + 1, r, u * (r * 1.15f / 12.f));
            break;
        }
        case 5:
        case 6:
        case 7: explode(at, r, dmg, nation, true, kind == 6 ? 3.5f : 1.2f, kind == 5); break;
        case 8:
            explode(at, r, dmg, nation, false, 0, true);
            if (shape && rule(RU_LAND) == 0)
                disc(w, at, r, [&](int t, int, int, f32 q) {
                    if (!w.water(t)) setLand(t, tmax(w.sea + 1, (int)w.height[(size_t)t] - (int)(20.f * (1.f - q * q))));
                });
            for (int k = 0; k < 8; k++) emit(Ev::Dust, spot(r), .2f, 1.8f);
            break;
        // ======== 自然の力
        case 9:
            disc(w, at, r, [&](int t, int, int, f32) {
                if (rng.chance(.62f)) ignite(t, 95);
            });
            nearPeople(at, r, [&](int i) { damage(i, dmg * .4f, CA_FIRE, nation); });
            nearAnimals(at, r, [&](int i) { damageAnimal(i, dmg * .4f, -1, nation); });
            for (int b : buildsIn(at, r))
                if (B[(size_t)b].type && rng.chance(.6f)) damageBuilding(b, dmg, true, false, nation);
            for (int k = 0; k < 14; k++) emit(Ev::Fire, spot(r), .3f, 1.4f);
            break;
        case 10:
            disc(w, at, r, [&](int t, int, int, f32 q) {
                const size_t k = (size_t)t;
                extinguish(t);
                if (w.water(t)) {
                    if (!(w.flags[k] & TF_ICE) && (q < .85f || rng.chance(.5f))) {
                        w.flags[k] |= TF_ICE;
                        regDirty = true;
                        w.markI(t, 1);
                    }
                } else if (w.flags[k] & TF_LAVA) {
                    w.flags[k] &= (u8)~TF_LAVA;
                    w.biome[k] = (u8)Biome::Ember;
                    w.burn[k] = 100;
                    regDirty = true;
                    w.markI(t);
                } else if (isCrop(w.obj[k]) && rng.chance(.5f)) {
                    w.obj[k] = 0;
                    w.markI(t, 2);
                }
            });
            daze(r, 70 + size * 34, 70 + size * 34);
            for (int k = 0; k < 24; k++) emit(Ev::Snow, spot(r), rng.f() * 2, 1);
            emit(Ev::Ring, at, .4f, r * .4f, 0xbfe8ff);
            break;
        case 11: many(8.f * (f32)(5 + size * 3), r); break;
        case 12:
            disc(w, at, r, [&](int t, int, int, f32 q) {
                const size_t k = (size_t)t;
                extinguish(t);
                if (w.flags[k] & TF_LAVA) {
                    w.flags[k] &= (u8)~TF_LAVA;
                    w.biome[k] = (u8)Biome::Ember;
                    w.burn[k] = 60;
                    regDirty = true;
                    w.markI(t);
                } else if (w.burn[k]) {
                    w.burn[k] = 0;
                    w.flags[k] &= (u8)~TF_ASH;
                    w.markI(t, 1);
                }
                if (!w.occ[k] && w.obj[k] && !ore(w.obj[k]) && !w.water(t) && rng.chance(.55f * (1.f - q * .6f))) {
                    w.obj[k] = rng.chance(.06f) ? objProp(Prop::Driftwood) : (u16)0;
                    w.markI(t, 2);
                }
            });
            nearPeople(at, r, [&](int i) {
                const Person& p = P[(size_t)i];
                if (p.race != (u8)Race::Nerea && !power(p, 1)) damage(i, dmg * .12f, CA_WATER, nation);
            });
            shove(at, r, 3.5f);
            for (int b : buildsIn(at, r))
                if (B[(size_t)b].type) damageBuilding(b, dmg, false, true, nation);
            for (int k = 0; k < 26; k++) emit(Ev::Splash, spot(r), .3f, 1.8f);
            break;
        case 13:
            shove(at, r, 7.f);
            shove(at, r * .7f, 4.f);
            nearPeople(at, r, [&](int i) { damage(i, 7, CA_FALL, nation); });
            for (int b : buildsIn(at, r))
                if (B[(size_t)b].type) damageBuilding(b, dmg * (B[(size_t)b].floors <= 2 ? 1.f : .4f), false, false, nation);
            disc(w, at, r, [&](int t, int, int, f32 q) {
                const size_t k = (size_t)t;
                if (w.occ[k] || !w.obj[k] || ore(w.obj[k])) return;
                if (rng.chance(isTree(w.obj[k]) ? .22f * (1.f - q) : .5f)) {
                    w.obj[k] = isTree(w.obj[k]) && rng.chance(.4f) ? objProp(Prop::Log) : (u16)0;
                    w.markI(t, 2);
                }
            });
            emit(Ev::Ring, at, .4f, r * .45f, 0xe8f4ff);
            for (int k = 0; k < 16; k++) emit(Ev::Dust, spot(r), .5f, 1.6f);
            break;
        case 14: {
            const f32 a = rng.f() * TAU;
            const size_t n = hazards.size();
            hazard(Hz::Mist, at, 700, r, 1, vec2{std::cos(a), std::sin(a)} * .02f, nation);
            if (hazards.size() > n) {
                hazards.back().what = (u8)kind;
                hazards.back().size = (u8)size;
            }
            break;
        }
        case 15:
            emit(Ev::Ring, at, 1, r * .5f, 0xffffff);
            emit(Ev::BigBoom, at, 2, .6f, 0xffffff);
            daze(r, 60 + size * 22, 40 + size * 14);
            nearPeople(at, r, [&](int i) {
                Person& p = P[(size_t)i];
                if (p.act == (u8)Act::Fight) {
                    p.target = -1;
                    p.timer = 1;
                }
            });
            nearAnimals(at, r, [&](int i) {
                Animal& a = A[(size_t)i];
                if (a.state == BS_CHASE || a.state == BS_STRIKE || a.state == BS_RAID) {
                    a.state = BS_IDLE;
                    a.target = -1;
                }
            });
            for (City& c : C)
                if (c.alive && c.siegeBy >= 0 && dist2({(f32)c.cx, (f32)c.cy}, at) < sq(r + 8)) c.siege *= .4f;
            break;
        case 16:
            emit(Ev::Ring, at, 1, r * .5f, 0xffe0a0);
            emit(Ev::Note, at, 1, 3);
            nearAnimals(at, r, [&](int i) {
                if (!(beastDef(A[(size_t)i].kind).flags & BF_BOSS)) fleeFrom(i, at);
            });
            nearPeople(at, r * .7f, [&](int i) { runFrom(i, at); });
            for (int b : buildsIn(at, r))
                if (B[(size_t)b].type && B[(size_t)b].lv() >= 5) {
                    const vec2 m = B[(size_t)b].mid();
                    damageBuilding(b, (f32)B[(size_t)b].hpMax * .035f, false, false, nation);
                    emit(Ev::Crumble, m, 1.2f, .4f, 0xc0e0f0);
                }
            break;
        // ======== 地形を変える
        case 17:
            if (shape)
                disc(w, at, r, [&](int t, int x, int y, f32 q) {
                    const f32 k = hold(.12f, 1.f, q), top = 236.f + (vnoise((f32)x * .45f, (f32)y * .45f, 0x51u) - .5f) * 34.f;
                    const int h = (int)w.height[(size_t)t];
                    if (k > .02f && top > (f32)h) setLand(t, (int)lerp((f32)h, top, k));
                });
            emit(Ev::BigBoom, at, .5f, r * .3f, 0xc8b090);
            for (int k = 0; k < 14; k++) emit(Ev::Dust, spot(r), .4f, 2.2f);
            break;
        case 18: {
            bool sea = false;
            disc(w, at, r + 3, [&](int t, int, int, f32) { sea |= w.water(t); });
            explode(at, r, dmg, nation, true);
            if (shape)
                disc(w, at, r, [&](int t, int, int, f32 q) {
                    const int h = (int)w.height[(size_t)t], to2 = h - (int)(46.f * (1.f - q * q));
                    if (to2 < h && !(w.flags[(size_t)t] & TF_LAVA)) setLand(t, sea ? tmax(w.sea - 34, to2) : tmax(w.sea + 2, to2));
                });
            break;
        }  // 海につながらない所は、かわいた穴になる
        case 19:
            if (shape)
                disc(w, at, r, [&](int t, int x, int y, f32 q) {
                    if (w.water(t) || (q > .8f && rng.chance(.5f))) return;
                    w.fire[(size_t)t] = 0;
                    setBiome(t, vnoise((f32)x * .06f, (f32)y * .06f, 0x77u) > .62f ? Biome::RedDesert : Biome::Desert);
                });
            for (int k = 0; k < 16; k++) emit(Ev::Dust, spot(r), .3f, 1.6f, 0xe8d090);
            break;
        case 20:
            if (shape)
                disc(w, at, r, [&](int t, int x, int y, f32 q) {
                    const size_t k = (size_t)t;
                    if (w.water(t) || w.mountain(t) || w.occ[k] || (w.flags[k] & (TF_ROAD | TF_FARM | TF_LAVA))) return;
                    const Biome b = (Biome)w.biome[k];
                    w.burn[k] = 0;
                    w.flags[k] &= (u8)~TF_ASH;
                    if (b == Biome::Barren || b == Biome::Desert || b == Biome::RedDesert || b == Biome::Ember || b == Biome::Blight
                        || b == Biome::Salt || b == Biome::Plain)
                        setBiome(t, w.tempAt(x, y) < .2f ? Biome::Tundra : (w.tempAt(x, y) > .75f ? Biome::Jungle : Biome::Forest));
                    if ((!w.obj[k] || !ore(w.obj[k])) && rng.chance(.42f * (1.f - q * .4f)))
                        if (const u16 o = w.randomPlant(t, rng, true)) {
                            w.obj[k] = isTree(o) ? (u16)(o - treeGrow(o) + rng.irange(2, 3)) : o;
                            w.markI(t, 2);
                        }
                });
            emit(Ev::Harvest, at, .5f, 3);
            emit(Ev::Ring, at, .3f, r * .4f, 0xa0f0a0);
            break;
        case 21:
            explode(at, r * .6f, dmg, nation, true);
            if (shape)
                disc(w, at, r * .5f, [&](int t, int, int, f32 q) {
                    if (rng.chance(1.1f - q * .6f)) addLava(t, 255 - (int)(q * 60));
                });
            for (int k = 0; k < 10; k++) emit(Ev::Fire, spot(r), .6f, 1.6f);
            break;
        case 22:
            if (shape)
                disc(w, at, r, [&](int t, int x, int y, f32 q) {
                    const f32 e = q + (vnoise((f32)x * .3f, (f32)y * .3f, 0x33u) - .5f) * .18f, k = hold(.55f, .98f, e);
                    const int h = (int)w.height[(size_t)t];
                    const f32 low = (f32)w.sea - 34.f;
                    if (k > .02f && (f32)h > low) setLand(t, (int)lerp((f32)h, low, k));
                });
            for (int k = 0; k < 24; k++) emit(Ev::Splash, spot(r), .3f, 2);
            emit(Ev::Ring, at, .3f, r * .4f, 0x80d0ff);
            break;
        case 23: {
            i64 sum = 0;
            int n = 0;
            disc(w, at, r, [&](int t, int, int, f32) {
                if (!w.water(t)) {
                    sum += w.height[(size_t)t];
                    n++;
                }
            });
            const int h = clamp(n ? (int)(sum / n) : w.sea + 12, w.sea + 6, H_HILL - 8);
            if (shape)
                disc(w, at, r, [&](int t, int, int, f32 q) {
                    const f32 k = hold(.82f, 1.02f, q);
                    if (!(w.flags[(size_t)t] & TF_LAVA)) setLand(t, (int)(lerp((f32)w.height[(size_t)t], (f32)h, k) + .5f));
                });
            emit(Ev::Ring, at, .3f, r * .4f, 0xe0d0b0);
            for (int k = 0; k < 12; k++) emit(Ev::Dust, spot(r), .3f, 1.8f);
            break;
        }
        case 24:
            if (shape) bridgeOver(at, r, to, nation == -1);
            break;
        // ======== 未来とふしぎ
        case 25:
            for (int k = 0; k < 3; k++) shove(at, r, -4.f);
            disc(w, at, r, [&](int t, int, int, f32 q) {
                const size_t k = (size_t)t;
                if (!w.occ[k] && w.obj[k] && !ore(w.obj[k]) && rng.chance(.8f - q * .6f)) {
                    w.obj[k] = 0;
                    w.markI(t, 2);
                }
            });
            for (int b : buildsIn(at, r))
                if (B[(size_t)b].type) damageBuilding(b, dmg * .12f, false, true, nation);
            emit(Ev::Warp, at, .6f, r * .25f, 0x8060e0);
            explode(at, tmax(2.f, r * .32f), dmg, nation, false, 3);
            break;
        case 26: {
            const size_t n = hazards.size();
            hazard(Hz::Still, at, 250.f * (.5f + (f32)size * .25f), r, 1, {}, nation);
            if (hazards.size() > n) {
                hazards.back().what = (u8)kind;
                hazards.back().size = (u8)size;
            }
            emit(Ev::Ring, at, .6f, r * .45f, 0xc0b0ff);
            break;
        }
        case 27: swapLand(at, to, r); break;
        case 28: {
            std::vector<std::pair<u32, bool>> who;
            for (int i : folkIn(at, r)) who.push_back({P[(size_t)i].uid, false});
            nearAnimals(at, r, [&](int i) { who.push_back({A[(size_t)i].uid, true}); });
            int n = 0;
            for (auto [uid, beast] : who) {
                if (++n > 500) break;
                Gift& g = gifts[uid];
                g.beast = beast;
                if (g.until[ST_SMALL] >= 0) g.until[ST_SMALL] = tmax(g.until[ST_SMALL], month() + 6);
                g.until[ST_BIG] = 0;
                refreshGift(uid);
            }
            emit(Ev::Magic, at, .6f, r * .4f, 0xffa0e0);
            emit(Ev::Ring, at, .4f, r * .4f, 0xffb0f0);
            break;
        }
        case 29: {
            std::map<i32, int> hit;
            for (int b : buildsIn(at, r)) {
                const Building& q = B[(size_t)b];
                if (q.type) hit[q.city] += q.type == BT_FAC && (q.kind == F_POWER || q.kind == F_BATTERY) ? 10000 : 1;
            }
            int n = 0;
            for (auto [c, k] : hit)
                if (C[(size_t)c].alive && (k >= 10000 || k * 3 >= (int)C[(size_t)c].bld.size())) {
                    C[(size_t)c].dark = month() + 3;
                    if (C[(size_t)c].level >= 6) n++;
                }
            if (!n && nation == -1) say("この近くに、電気を使う街はありません");
            nearAnimals(at, r, [&](int i) {
                Animal& a = A[(size_t)i];
                if (a.kind == (u8)Beast::MechBeast || a.kind == (u8)Beast::Saucer) a.stun = 250;
            });
            nearPeople(at, r, [&](int i) {
                Person& p = P[(size_t)i];
                if (p.race == (u8)Race::Automa || (p.veh && p.veh - 1 >= (int)art::Vehicle::HoverCar)) p.stun = 250;
            });
            emit(Ev::Ring, at, 1, r * .5f, 0x80c0ff);
            for (int k = 0; k < 20; k++) emit(Ev::Spark, spot(r), 1, 1, 0xa0e0ff);
            break;
        }
        case 30: {
            const size_t n = hazards.size();
            hazard(Hz::Meteor, at, 70, r, dmg / 20000.f, {}, nation);
            if (hazards.size() > n) {
                hazards.back().what = (u8)kind;
                hazards.back().size = (u8)size;
            }
            break;
        }
        case 31: {
            int n = 0;
            for (int k = 0; k < 40 && n < 4 + size * 3 && beasts < beastCap; k++) {
                const vec2 q = spot(r);
                Animal probe;
                probe.kind = (u8)Beast::Chicken;
                if (!beastCan(probe, beastDef(probe.kind), q)) continue;
                if (spawnAnimal(probe.kind, q, 1.f + rng.f()) < 0) break;
                emit(Ev::Smoke, q, .4f, .6f, 0xffffff);
                n++;
            }
            emit(Ev::Cheer, at, .6f, 1.4f);
            if (!n && nation == -1) say("ここには出てこられません");
            break;
        }
        default: break;
    }
    if (nation == -1) {  // 神の行いとして、人々の心と神話に残る
        static const i8 HOLY[BOMBS + 1] = {-1, 0, 4, 4, 3, 1, 4, 4, 1, 0, 2, 3, 2, 3, 4, 0, 3, 1, 1, 0, 1, 1, 2, 1, 5, 4, 5, 5, 5, 5, 4, 0};
        const bool good = kind == 1 || kind == 20 || kind == 23 || kind == 24 || kind == 31;
        const f32 weight = kind == 30 ? 2.6f : (kind == 1 || kind == 31 ? .3f : (dmg >= 2000 || kind == 9 || kind == 22 ? 1.6f : .8f));
        witness(at, r, good, HOLY[kind], weight, 120 + d.cls, d.name, kind == 30 ? 4 : (kind == 1 || kind == 31 || kind == 7 ? 0 : 2));
    }
}

void Sim::bridgeOver(vec2 at, f32 r, vec2 to, bool god) {  // 海や谷、山をこえる一番短い所に、まっすぐな道を通す
    auto dry = [&](vec2 q) {
        if (!w.in((int)q.x, (int)q.y)) return false;
        const int t = w.at((int)q.x, (int)q.y);
        return !w.water(t) && !w.mountain(t);
    };
    auto in = [&](vec2 q) { return w.in((int)q.x, (int)q.y); };
    vec2 a = at, b = to;
    bool ok = false;
    if (to.x > 0 || to.y > 0) {
        const vec2 v = to - at;
        const f32 l = length(v);
        if (l > r * 3) b = at + v / l * r * 3.f;
        ok = l > 1.5f;
    } else {
        f32 best = r * 2 + 1;
        const bool here = dry(at);
        for (int k = 0; k < (here ? 32 : 16); k++) {
            const f32 g = (f32)k * TAU / 32.f;
            const vec2 u{std::cos(g), std::sin(g)};
            if (here) {
                f32 s = 0;
                while (s < r && dry(at + u * s)) s += .5f;
                if (s >= r) continue;
                f32 e = s;
                while (e < s + r * 1.6f && in(at + u * e) && !dry(at + u * e)) e += .5f;
                if (!dry(at + u * (e + 1.f)) || e + s * .5f >= best) continue;
                best = e + s * .5f;
                a = at + u * tmax(0.f, s - 1.f);
                b = at + u * (e + 1.f);
                ok = true;
            } else {
                f32 s = 0, e = 0;
                while (s < r * 1.6f && in(at + u * s) && !dry(at + u * s)) s += .5f;
                while (e < r * 1.6f && in(at - u * e) && !dry(at - u * e)) e += .5f;
                if (!dry(at + u * (s + .5f)) || !dry(at - u * (e + .5f)) || s + e >= best) continue;
                best = s + e;
                a = at + u * (s + 1.f);
                b = at - u * (e + 1.f);
                ok = true;
            }
        }
    }
    if (!ok) {
        if (god) say("橋をかけられる向こう岸が、近くにありません");
        return;
    }
    const vec2 v = b - a;
    const f32 l = length(v);
    const vec2 u = v / tmax(.01f, l);
    const int ci = cityNear(at, 60), lv = ci >= 0 ? C[(size_t)ci].level : 1;
    for (f32 s = 0; s <= l; s += .4f)
        for (int k = -1; k <= 1; k++) {
            const vec2 q = a + u * s + vec2{-u.y, u.x} * ((f32)k * .7f);
            if (!in(q)) continue;
            const int t = w.at((int)q.x, (int)q.y);
            const size_t z = (size_t)t;
            if (w.occ[z]) continue;
            if (w.mountain(t)) setLand(t, H_MOUNT - 4);
            if (w.flags[z] & TF_LAVA) clearTile(t);
            const bool sea = w.height[z] < w.sea;
            w.flags[z] = (u8)((w.flags[z] | TF_ROAD | (sea ? TF_BRIDGE : 0)) & ~(TF_ICE | TF_FARM));
            w.over[z] = (u8)((int)(lv >= 7 ? Ground::Paved : (sea ? Ground::Boardwalk : Ground::Dirt)) + 1);
            w.obj[z] = 0;
            w.fire[z] = 0;
            w.markI(t);
        }
    regDirty = true;
    emit(Ev::Build, a, .4f, 2);
    emit(Ev::Build, b, .4f, 2);
}
void Sim::swapLand(vec2 a, vec2 b, f32 r) {  // 2 つの円の土地・草木・道・生き物を入れかえる。どちらかに建物のあるマスは、そのまま
    const f32 far = length(b - a);
    if (far < 3) return;
    r = tmin(r, far * .5f - .5f);
    const int dx = (int)std::floor(b.x) - (int)std::floor(a.x), dy = (int)std::floor(b.y) - (int)std::floor(a.y);
    a = {std::floor(a.x) + .5f, std::floor(a.y) + .5f};
    b = a + vec2{(f32)dx, (f32)dy};
    disc(w, a, r, [&](int t, int x, int y, f32) {
        if (!w.in(x + dx, y + dy)) return;
        const int q = w.at(x + dx, y + dy);
        const size_t i = (size_t)t, j = (size_t)q;
        if (w.occ[i] || w.occ[j]) return;
        extinguish(t);
        extinguish(q);
        const u8 fi = w.flags[i], fj = w.flags[j];
        std::swap(w.height[i], w.height[j]);
        std::swap(w.biome[i], w.biome[j]);
        std::swap(w.obj[i], w.obj[j]);
        std::swap(w.over[i], w.over[j]);
        std::swap(w.burn[i], w.burn[j]);
        w.flags[i] = (u8)((fj & ~TF_WALLED) | (fi & TF_WALLED));
        w.flags[j] = (u8)((fi & ~TF_WALLED) | (fj & TF_WALLED));
        if ((fi ^ fj) & TF_LAVA) lava_.push_back(fi & TF_LAVA ? q : t);
        w.markI(t);
        w.markI(q);
    });
    std::vector<int> pa, pb, na, nb;
    nearPeople(a, r, [&](int i) { pa.push_back(i); });
    nearPeople(b, r, [&](int i) { pb.push_back(i); });
    nearAnimals(a, r, [&](int i) { na.push_back(i); });
    nearAnimals(b, r, [&](int i) { nb.push_back(i); });
    const vec2 d{(f32)dx, (f32)dy};
    auto man = [&](int i, vec2 v) {
        Person& p = P[(size_t)i];
        if (p.army >= 0 || (p.flags & PF_ABOARD)) return;
        const vec2 q = p.pos + v;
        if (!w.in((int)q.x, (int)q.y) || w.occ[(size_t)w.at((int)q.x, (int)q.y)]) return;
        p.pos = p.prev = q;
        stop(p);
        if (p.act != (u8)Act::Possessed && p.act != (u8)Act::Fight) goHome(i);
    };
    auto beast = [&](int i, vec2 v) {
        Animal& q = A[(size_t)i];
        const vec2 z = q.pos + v;
        if (!w.in((int)z.x, (int)z.y)) return;
        q.pos = q.prev = q.goal = z;
        if (q.state != BS_POSSESS) {
            q.state = BS_IDLE;
            q.target = -1;
            q.timer = 30;
        }
    };
    for (int i : pa) man(i, d);
    for (int i : pb) man(i, d * -1.f);
    for (int i : na) beast(i, d);
    for (int i : nb) beast(i, d * -1.f);
    regDirty = true;
    for (vec2 q : {a, b}) {
        emit(Ev::Warp, q, .4f, r * .3f);
        emit(Ev::Ring, q, .4f, r * .4f, 0xb0a0ff);
    }
}

void Sim::runFrom(int i, vec2 at) {  // あぶない所から走ってはなれる
    Person& p = P[(size_t)i];
    if (p.army >= 0 || p.at >= 0 || (p.flags & PF_ABOARD) || p.act == (u8)Act::Fight || p.act == (u8)Act::Flee || p.act == (u8)Act::Possessed
        || p.stun)
        return;
    stop(p);
    p.act = (u8)Act::Flee;
    p.phase = 1;
    p.timer = 14;
    p.goal = -1;
    X[(size_t)i].why = W_DANGER;
    const vec2 q = p.pos + normalize(p.pos - at + vec2{.01f, 0}) * 10.f;
    if (passable(i, (int)q.x, (int)q.y)) go(i, q);
}

// ------------------------------------------------------------ 置いた爆弾の、毎回の動き
bool Sim::bombStep(Hazard& h) {
    const vec2 at = h.pos;
    const f32 r = h.r;
    auto every = [&](int n) { return h.k % n == 0; };
    auto spot = [&](f32 q) {
        const f32 a = rng.f() * TAU, d = std::sqrt(rng.f()) * q;
        return at + vec2{std::cos(a) * d, std::sin(a) * d};
    };
    auto go2 = [&] {
        if (booms_ >= 12) {
            h.life = 2;
            h.k = 1;
            return true;
        }
        if (h.what)
            blast(h.what, at, h.size, h.nation, h.to);
        else {
            booms_++;
            explode(at, r, h.p, h.nation, true, h.p >= 2000 ? r * .8f : 0.f);
        }
        return false;
    };  // 1 回の計算で爆発するのは 12 個まで。残りは次へ回す
    auto touched = [&](f32 q) {  // 地面を歩く人か動物がふれたか
        bool hit = false;
        nearPeople(at, q, [&](int i) {
            hit |= !(h.nation >= 0 && ally(P[(size_t)i].nation, h.nation)) && !power(P[(size_t)i], 0)
                && !(P[(size_t)i].veh && P[(size_t)i].veh - 1 >= (int)art::Vehicle::Airship);
        });
        if (!hit)
            nearAnimals(at, q + 1.5f, [&](int i) {
                const Animal& a = A[(size_t)i];
                const BeastDef& d = beastDef(a.kind);
                hit |= !(d.flags & BF_AIR) && dist2(a.pos, at) < sq(q + d.size * .3f);
            });
        return hit;
    };
    switch (h.kind) {
        case Hz::Fuse:
            if (every(10)) emit(Ev::Spark, at, .6f, .4f);
            if (h.life < 120 && every(20))
                nearPeople(at, r + 1, [&](int i) {
                    if (rng.chance(.7f)) runFrom(i, at);
                });                                                // 気づいた人は、はなれる
            if (h.what == 6 && h.k % MONTH == 0 && h.life > 20) {  // 見つけた兵や見張りが、止めることがある
                int who = -1;
                nearPeople(at, 8, [&](int i) {
                    const Person& p = P[(size_t)i];
                    if (p.job == (u8)Job::Guard || p.job == (u8)Job::Soldier || p.job == (u8)Job::Engineer) who = i;
                });
                if (who >= 0 && rng.chance(.12f + .001f * (f32)X[(size_t)who].skill[K_CRAFT])) {
                    emit(Ev::Cheer, at, .6f, 1);
                    remember(who, Mem::Won, 50);
                    X[(size_t)who].renown = (u16)tmin(60000, X[(size_t)who].renown + 30);
                    noteW(LK_CUSTOM, 2, at, P[(size_t)who].nation, P[(size_t)who].city, nameOf(who) + "が、時計爆弾を見つけて止めた");
                    return false;
                }
            }
            return h.life <= 1 ? go2() : true;
        case Hz::Boom:  // 何回かに分けて起きる物
            if (h.what == 1) {
                if (every(12))
                    emit(Ev::Firework, spot(r), 5.f + rng.f() * 4.f, 1.f + (f32)h.size * .15f,
                        Color(rng.f(), .6f + rng.f() * .4f, 1.f - rng.f() * .5f).packed() & 0xffffff);
                return true;
            }
            if (h.what == 4) {
                if (h.k % 12 == 1) explode(at, r, h.p, h.nation, true, 1.5f);
                return true;
            }
            if (h.what == 11) {
                if (every(8)) bolt(spot(r), h.p, h.nation, h.nation == -1);
                return true;
            }
            if (every(10)) emit(Ev::Spark, at, .6f, .4f);
            return h.life <= 1 ? go2() : true;
        case Hz::Mine:
            if (h.k > 40 && every(4) && touched(1.1f)) return go2();
            return true;
        case Hz::Barrel: {  // 低い方へ転がる
            if (at.x < 2 || at.y < 2 || at.x > (f32)w.w - 2 || at.y > (f32)w.h - 2) return false;
            const int x = (int)at.x, y = (int)at.y, t = w.at(x, y);
            if (w.water(t)) {
                emit(Ev::Splash, at, 0, 1.4f);
                if (w.deep(t)) return false;
            }
            if (every(3)) {
                const vec2 g{(f32)(w.height[(size_t)w.clampAt(x + 1, y)] - w.height[(size_t)w.clampAt(x - 1, y)]),
                    (f32)(w.height[(size_t)w.clampAt(x, y + 1)] - w.height[(size_t)w.clampAt(x, y - 1)])};
                h.vel = h.vel * .985f - g * .010f;
                const f32 v = length(h.vel);
                if (v > .42f) h.vel = h.vel / v * .42f;
                if (every(9)) emit(Ev::Dust, at, .2f, .4f);
            }
            if (h.k > 14
                && (w.occ[(size_t)t] || w.fire[(size_t)t] || (isTree(w.obj[(size_t)t]) && treeGrow(w.obj[(size_t)t]) >= 2 && length(h.vel) > .2f)
                    || touched(.8f)))
                return go2();
            return h.life <= 1 ? go2() : true;
        }
        case Hz::Mist:  // 体が弱る霧。命までは取らない
            if (every(60)) h.vel = h.vel * .8f + vec2{rng.range(-.012f, .012f), rng.range(-.012f, .012f)};
            if (every(9)) emit(Ev::Curse, spot(r), .3f + rng.f(), 1, 0xa0d060);
            if (every(16)) {
                nearPeople(at, r, [&](int i) {
                    Person& p = P[(size_t)i];
                    if (p.race == (u8)Race::Automa || ((p.flags & PF_GIFT) && (status(p, ST_GUARD) || power(p, 5)))) return;
                    const int low = tmax(1, p.hpMax * 15 / 100);
                    if (p.hp > low) p.hp = (i16)tmax(low, p.hp - p.hpMax / 40 - 1);
                    if (rng.chance(.01f)) infect(i, 2);
                });
                nearAnimals(at, r, [&](int i) {
                    Animal& a = A[(size_t)i];
                    const BeastDef& d = beastDef(a.kind);
                    if ((d.flags & (BF_UNDEAD | BF_BOSS)) || beastStatus(a, ST_GUARD) || beastPower(a, 5)) return;
                    const int low = tmax(1, a.hpMax * 15 / 100);
                    if (a.hp > low) a.hp = (i16)tmax(low, a.hp - a.hpMax / 40 - 1);
                    if (a.state <= BS_EAT && rng.chance(.1f)) fleeFrom(i, at);
                });
            }
            return true;
        case Hz::Still: {  // 範囲の中は、人も動物も矢も災いも止まる
            nearPeople(at, r, [&](int i) { P[(size_t)i].stun = (u8)tmax<int>(P[(size_t)i].stun, 2); });
            nearAnimals(at, r, [&](int i) { A[(size_t)i].stun = (u8)tmax<int>(A[(size_t)i].stun, 2); });
            for (Shot& s : shots)
                if (dist2({s.pos.x, s.pos.y}, at) < r * r) {
                    s.pos.x -= s.vel.x;
                    s.pos.y -= s.vel.y;
                    s.pos.z -= s.vel.z;
                    s.life += 1;
                    const Sk k = (Sk)s.kind;
                    if (k == Sk::Arrow || k == Sk::Rock || k == Sk::Shell) {
                        s.vel.z += .036f;
                        s.pos.z -= .036f;
                    }
                }
            for (Hazard& q : hazards)
                if (q.seed != h.seed && q.kind != Hz::Still && q.kind != Hz::Ward && q.kind != Hz::Quell && q.life > 0 && dist2(q.pos, at) < r * r) {
                    q.life += 1;
                    q.pos -= q.vel;
                    q.k--;
                }
            if (every(40)) emit(Ev::Ring, at, .5f, r * .4f, 0xc0b0ff);
            return true;
        }
        case Hz::Ward:  // 守りの結界: 災いを早く終わらせ、魔物を遠ざける
            if (every(16))
                nearAnimals(at, r, [&](int i) {
                    Animal& a = A[(size_t)i];
                    const BeastDef& d = beastDef(a.kind);
                    if (a.owner >= 0 || !(d.flags & BF_MONSTER) || (d.flags & BF_GENTLE) || a.state == BS_POSSESS || a.state == BS_SLEEP) return;
                    if (const Gift* g = gift(a.uid); g && g->view == 1) return;
                    if (d.flags & BF_BOSS) {
                        damageAnimal(i, 30);
                        emit(Ev::Spark, a.pos, 1, 1, 0xbfe0ff);
                        if (a.alive() && a.state == BS_RAID) a.goal = a.pos + normalize(a.pos - at + vec2{.01f, 0}) * 24.f;
                    } else if (a.state != BS_FLEE)
                        fleeFrom(i, at);
                });
            if (every(125)) emit(Ev::Ring, at, .2f, r * .42f, 0xbfe0ff);
            return true;
        default: return true;
    }
}

void Sim::siegeBomb(Army& a) {  // 国が使う爆弾。火薬だる Lv5、小さい・大きい爆弾 Lv6、電気止め Lv9 から
    if (rule(RU_BOMB) != 0 || a.target < 0 || !C[(size_t)a.target].alive || a.men.empty()) return;
    const int ci = a.target,
              home = a.city >= 0 && C[(size_t)a.city].alive && C[(size_t)a.city].nation == a.nation ? a.city : N[(size_t)a.nation].capital;
    if (home < 0) return;
    City& c = C[(size_t)ci];
    City& from = C[(size_t)home];
    const int lv = from.level;
    if (lv < 5 || !rng.chance(.016f) || from.res[R_IRON] < 6 || from.res[R_COAL] < 3 || c.bld.empty()) return;
    int best = -1;
    f32 bd = 1e9f;
    for (int g = 0; g < 14; g++) {
        const int b = c.bld[rng.below((u32)c.bld.size())];
        const Building& q = B[(size_t)b];
        if (q.type == BT_WONDER || c.hall == b) continue;
        const f32 d = std::sqrt(dist2(q.mid(), a.pos))
            - (q.type == BT_FAC && (q.kind == F_TOWER || q.kind == F_BARRACKS || (lv >= 9 && q.kind == F_POWER)) ? 14.f : 0.f);
        if (d < bd) {
            bd = d;
            best = b;
        }
    }
    if (best < 0 || bd > 26) return;
    from.res[R_IRON] -= 4;
    from.res[R_COAL] -= 2;
    const vec2 to = B[(size_t)best].mid();
    const bool dark = lv >= 9 && c.level >= 6 && c.dark < month() && rng.chance(.6f);
    const int kind = lv == 5 ? 5 : (dark ? 29 : (rng.chance(.25f) ? 3 : 2));
    if (kind == 5) {
        const vec2 s = a.pos + normalize(to - a.pos + vec2{.01f, 0}) * 2.5f;
        dropBomb(5, s, 2, 0, 0, a.nation, to);
    } else {
        const f32 T = tmax(6.f, length(to - a.pos) / .6f);
        fire({a.pos.x, a.pos.y, 1.2f}, to, .8f, Sk::Bomb, 0, a.nation, -1, 0);
        dropBomb(kind, to, kind == 3 ? 1 : 2, 1, T, a.nation);
    }
    GodMark& m = mark_[125];
    if (month() - m.month > 5 * YM || dist2(m.at, to) > 60 * 60)
        noteW(LK_CUSTOM, 2, to, a.nation, ci, N[(size_t)a.nation].name + "が、" + c.name + "の戦いで「" + bombDef(kind).name + "」を使った", "", 0,
            a.war >= 0 ? wars[(size_t)a.war].log : 0u);
    m = {month(), to};
}

}  // namespace gb::sim
