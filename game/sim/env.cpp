// 自然と災い: 天気・火事・爆発・溶岩・土地の移り変わり・災害・残骸・遺跡
#include "game/sim/powers.h"

namespace gb::sim {
using art::Prop;
using art::Tree;

namespace {
constexpr int FIRE_STEP = 4;     // 火を進める間かく (tick)
constexpr int LAND_ROUND = 500;  // 土地を一回りする長さ (2 か月)
bool rubble(u16 o) { return isProp(o) && propOf(o) >= Prop::Rubble0 && propOf(o) <= Prop::RubbleBig; }
bool ore(u16 o) { return isProp(o) && propOf(o) >= Prop::OreStone && propOf(o) <= Prop::OreUranium; }
bool wooden(Prop p) {
    switch (p) {
        case Prop::Log:
        case Prop::MossLog:
        case Prop::Crate:
        case Prop::Barrel:
        case Prop::HayBale:
        case Prop::Scarecrow:
        case Prop::Stall:
        case Prop::Cart:
        case Prop::Woodpile:
        case Prop::CampTent:
        case Prop::Laundry:
        case Prop::Banner:
        case Prop::Bench:
        case Prop::Stump: return true;
        default: return false;
    }
}
}  // namespace

// ------------------------------------------------------------ 寒さと天気
f32 Sim::coldNow(int x, int y) const { return sat(1.f - w.tempAt(x, y) - warmth); }

void Sim::updateWeather() {
    if (tick % 10 == 0) {  // 季節と時代の暖かさ。冬の真ん中がいちばん寒い
        const f32 s = std::cos((seasonF() - 1.5f) * (TAU / 4.f)) * .15f;
        warmth += (s + AGE_DEF[(int)age].temp - warmth) * .05f;
        rainK += clamp(rainTo - rainK, -.02f, .02f);
        if (rule(RU_WEATHER) == 2) rainK = 0;
        stormK = tmax(0.f, stormK - .004f);
    }
    if (tick % 125 == 0 && tick >= skyEnd) {  // 半月ごとに空もようが変わる (神が決めた空は、しばらく続く)
        const int r = rule(RU_WEATHER);
        const f32 p = (.18f + .10f * (season() == 0 || season() == 2)) * AGE_DEF[(int)age].rain * (r == 1 ? .5f : 1.f);
        rainTo = r == 2 ? 0.f : (rng.chance(tmin(.8f, p)) ? rng.range(.25f, r == 1 ? .5f : 1.f) : 0.f);
        if (rainTo > .85f && r == 0 && rng.chance(.35f)) stormK = 1;
    }
    if (stormK > .2f && rng.chance(.02f * stormK)) {
        const vec2 at{rng.range(2, (f32)w.w - 2), rng.range(2, (f32)w.h - 2)};
        if (rng.chance(.12f))
            bolt(at, 40);
        else
            emit(Ev::Bolt, at, 0, .7f);
    }
}

void Sim::seasonIce() {  // 冬の初めに海がこおり、春の初めにとける
    const bool on = moy() == 9 || (rule(RU_SEASON) == 4 && tick < 10);
    bool any = false;
    for (int y = 0; y < w.h; y++)
        for (int x = 0; x < w.w; x++) {
            const int t = w.at(x, y);
            const size_t k = (size_t)t;
            const bool ice = w.flags[k] & TF_ICE;
            if (w.height[k] >= w.sea) {
                if (ice) {
                    w.flags[k] &= (u8)~TF_ICE;
                    w.mark(x, y, 1);
                }
                continue;
            }
            const f32 cold = 1.f - w.tempAt(x, y) - AGE_DEF[(int)age].temp + (on ? .15f : -.02f);
            const bool want = cold > .97f;
            if (want != ice) {
                w.flags[k] ^= TF_ICE;
                w.mark(x, y, 1);
                any = true;
            }
        }
    if (any) regDirty = true;
}

void Sim::changeAge(Age a) {
    age = a;
    ageEnd = month() + (i32)(rng.range(20, 60) * YM);
    note(LK_AGE, 4, {(f32)w.w * .5f, (f32)w.h * .5f}, -1, -1, -1, -1, -1, (i32)a);
}

// ------------------------------------------------------------ 土地を変える
void Sim::clearTile(int t) {
    const size_t k = (size_t)t;
    const bool walk = w.flags[k] & (TF_BRIDGE | TF_LAVA);
    w.obj[k] = 0;
    w.over[k] = 0;
    w.fire[k] = 0;
    w.burn[k] = 0;
    w.flags[k] &= (u8) ~(TF_ROAD | TF_FARM | TF_BRIDGE | TF_LAVA | TF_ASH | TF_WALLED);
    if (walk) regDirty = true;
    w.markI(t);
}
void Sim::setBiome(int t, Biome b) {
    const size_t k = (size_t)t;
    if (w.biome[k] == (u8)b) return;
    w.biome[k] = (u8)b;
    w.burn[k] = 0;
    w.flags[k] &= (u8)~TF_ASH;
    if (!w.occ[k] && !(w.flags[k] & (TF_ROAD | TF_FARM)) && !ore(w.obj[k]) && !rubble(w.obj[k])) {  // その土地に合う草木へ入れかえる
        const BiomeDef& d = biomeDef(b);
        const f32 r = rng.f();
        w.obj[k] = w.water(t) ? 0 : (r < d.treeD ? w.randomPlant(t, rng, true) : (r < d.treeD + d.propD ? w.randomPlant(t, rng) : (u16)0));
    }
    w.markI(t);
}
void Sim::setLand(int t, int h) {  // 高さを変える。海になった所の物はなくなる
    const size_t k = (size_t)t;
    const bool was = w.water(t), wasLand = w.land(t);
    w.height[k] = (u8)clamp(h, 0, 255);
    if (w.flags[k] & TF_ICE) w.flags[k] &= (u8)~TF_ICE;
    const bool wet = w.water(t);
    if (wet != was) {
        w.fire[k] = 0;
        if (wet) {
            w.obj[k] = 0;
            w.over[k] = 0;
            w.flags[k] &= (u8) ~(TF_ROAD | TF_FARM | TF_ASH);
            w.burn[k] = 0;
        } else if (!was || w.obj[k])
            w.obj[k] = 0;
    }
    if (w.occ[k] && (wet || w.mountain(t))) removeBuilding((int)w.occ[k] - 1, true);
    if (w.mountain(t) && (w.flags[k] & (TF_ROAD | TF_FARM))) {
        w.flags[k] &= (u8) ~(TF_ROAD | TF_FARM);
        w.over[k] = 0;
    }
    if (wet != was || w.land(t) != wasLand) regDirty = true;
    w.markI(t);
}
void Sim::addLava(int t, int heat) {  // heat: 熱さ。流れるほど冷め、冷めると岩になる
    const size_t k = (size_t)t;
    if (w.flags[k] & TF_LAVA) return;
    if (w.water(t)) {
        setLand(t, w.sea + 2);
        setBiome(t, Biome::Ember);
        w.obj[k] = 0;
        emit(Ev::Smoke, {(f32)(t % w.w) + .5f, (f32)(t / w.w) + .5f}, .3f, 1.2f);
        return;
    }  // 海に落ちて岩になる
    if (w.occ[k]) removeBuilding((int)w.occ[k] - 1, true);
    w.obj[k] = 0;
    w.over[k] = 0;
    w.fire[k] = 0;
    w.flags[k] = (u8)((w.flags[k] & ~(TF_ROAD | TF_FARM | TF_ASH)) | TF_LAVA);
    w.burn[k] = (u8)clamp(heat, 1, 255);
    lava_.push_back(t);
    regDirty = true;
    w.markI(t);
}
void Sim::lavaStep() {  // 低い方へ流れ、冷えると岩になる
    const bool flows = rule(RU_LAVA) == 0;
    const size_t n = lava_.size();
    size_t q = 0;
    std::vector<std::pair<i32, int>> next;
    for (size_t i = 0; i < n; i++) {
        const int t = lava_[i], x = t % w.w, y = t / w.w;
        const size_t k = (size_t)t;
        if (!(w.flags[k] & TF_LAVA)) continue;
        const int heat = w.burn[k];
        if (heat > 1) w.burn[k]--;
        if (rng.chance((heat < 70 ? .04f : .002f) + (w.sea > w.height[k] ? .2f : 0.f))) {
            w.flags[k] &= (u8)~TF_LAVA;
            if (rule(RU_LAND) == 0) w.height[k] = (u8)tmin(255, w.height[k] + 1);
            w.biome[k] = (u8)Biome::Ember;
            w.burn[k] = 160;
            regDirty = true;
            w.mark(x, y);
            continue;
        }
        lava_[q++] = t;
        if (rng.chance(heat > 120 ? .12f : .02f)) {
            const int g = w.clampAt(x + rng.irange(-2, 2), y + rng.irange(-2, 2));
            if (!(w.flags[(size_t)g] & TF_LAVA)) ignite(g, 30);
        }
        if (!flows || heat < 95 || n + next.size() > 2600 || !rng.chance(.10f)) continue;
        int best = -1, bh = w.height[k];
        for (int d = 0; d < 4; d++) {
            const int X = x + (d == 0) - (d == 1), Y = y + (d == 2) - (d == 3);
            if (!w.in(X, Y)) continue;
            const int z = w.at(X, Y);
            if (w.flags[(size_t)z] & TF_LAVA) continue;
            const int h = w.height[(size_t)z] - (int)rng.below(3);
            if (h <= bh) {
                bh = h;
                best = z;
            }
        }
        if (best >= 0) next.push_back({best, heat - rng.irange(3, 13)});
    }
    lava_.resize(q);
    for (auto [t, heat] : next) addLava(t, heat);
}
void Sim::shove(vec2 at, f32 r, f32 k) {  // まわりへ押しとばす (k が負なら引きよせる)
    auto push = [&](vec2& p) {
        const vec2 d = p - at;
        const f32 l = tmax(.3f, length(d));
        const vec2 q = p + d / l * k * (1.f - l / (r + .5f));
        if (w.in((int)q.x, (int)q.y) && q.x > 1 && q.y > 1) p = q;
    };
    nearPeople(at, r, [&](int i) {
        Person& p = P[(size_t)i];
        if (p.flags & PF_ABOARD) return;
        push(p.pos);
        stop(p);
    });
    nearAnimals(at, r, [&](int i) {
        if (beastDef(A[(size_t)i].kind).size < 3) push(A[(size_t)i].pos);
    });
}

// ------------------------------------------------------------ 火
f32 Sim::burnable(int t) const {
    const size_t k = (size_t)t;
    if (w.water(t) || (w.flags[k] & (TF_LAVA | TF_ROAD))) return 0;
    const u16 o = w.obj[k];
    const Biome b = (Biome)w.biome[k];
    if (isTree(o)) {
        const Tree g = (Tree)treeType(o);
        return g == Tree::Crystal || g == Tree::Gear || g == Tree::Ember || g == Tree::Star ? 0.f
                                                                                            : (g == Tree::Cactus || g == Tree::SnowPine ? .35f : .9f);
    }
    if (isCrop(o)) return .7f;
    if (isProp(o) && wooden(propOf(o))) return .85f;
    if (w.burn[k] > 60) return 0;  // もう焼けた所
    switch (b) {
        case Biome::Savanna: return .34f;
        case Biome::Plain:
        case Biome::Meadow:
        case Biome::Autumn:
        case Biome::Forest:
        case Biome::Birch:
        case Biome::Redwood:
        case Biome::Bamboo: return .16f;
        case Biome::Clover:
        case Biome::Blossom:
        case Biome::Wisteria: return .13f;
        case Biome::Jungle: return .10f;
        default: return .02f;
    }
}
void Sim::ignite(int t, int power) {
    if (t < 0 || t >= w.w * w.h) return;
    const size_t k = (size_t)t;
    if (w.water(t) || (w.flags[k] & TF_LAVA)) return;
    if (w.occ[k]) {
        const int b = (int)w.occ[k] - 1;
        if (!B[(size_t)b].burning) damageBuilding(b, 1, true);
        return;
    }
    if (w.fire[k]) return;
    w.fire[k] = (u8)clamp((int)((f32)power * (.35f + burnable(t))), 3, 250);
    burning_.push_back(t);
    w.markI(t, 2);
}
void Sim::extinguish(int t) {
    const size_t k = (size_t)t;
    if (w.fire[k]) {
        w.fire[k] = 0;
        w.markI(t, 2);
        emit(Ev::Smoke, {(f32)(t % w.w) + .5f, (f32)(t / w.w) + .5f}, .3f, .6f);
    }
    if (w.occ[k]) {
        Building& b = B[(size_t)w.occ[k] - 1];
        if (b.burning) {
            b.burning = 0;
            w.markI(t, 2);
        }
    }
}
void Sim::updateFire() {
    if (burning_.empty()) return;
    const bool spread = rule(RU_FIRE) == 0;
    const f32 wet = rainK;
    const size_t n = burning_.size();
    size_t q = 0;
    std::vector<i32> cur;
    cur.swap(burning_);  // 進めている間に増えた分は、次の回から
    for (size_t i = 0; i < n; i++) {
        const int e = cur[i];
        if (e < 0) {  // 燃えている建物
            const int b = -1 - e;
            Building& h = B[(size_t)b];
            if (!h.type || !h.burning) continue;
            const City& c = C[(size_t)h.city];
            const vec2 at = h.mid();
            const f32 help = c.alive && c.fac[F_WATER] ? .012f * c.flowOk[FL_WATER] * (1.f + (f32)c.level * .3f) : .002f;
            if (rng.chance(.004f + help + wet * .05f)) {
                h.burning = 0;
                w.mark(h.x + 2, h.y + 2, 2);
                emit(Ev::Smoke, at, 1, 1.4f);
                continue;
            }
            if (((tick / FIRE_STEP + b) & 3) == 0) {
                emit(Ev::Smoke, at, 1.4f, 1);
                damageBuilding(b, (f32)h.hpMax * (h.lv() <= 5 ? .045f : .022f));
                if (!B[(size_t)b].type || !B[(size_t)b].burning) continue;
                if (spread && rng.chance(h.lv() <= 5 ? .10f : .04f)) {
                    const int x = h.x + rng.irange(-3, h.size + 2), y = h.y + rng.irange(-3, h.size + 2);
                    if (w.in(x, y)) {
                        const int o = (int)w.occ[(size_t)w.at(x, y)];
                        if (o && o != b + 1) {
                            if (rng.chance(B[(size_t)o - 1].lv() <= 5 ? .5f : .15f)) damageBuilding(o - 1, 1, true);
                        } else if (!o)
                            ignite(w.at(x, y), 30);
                    }
                }
            }
            cur[q++] = e;
            continue;
        }
        const size_t k = (size_t)e;
        const int x = e % w.w, y = e / w.w;
        if (!w.fire[k]) continue;
        const int drop = 1 + (wet > .1f && rng.chance(wet) ? 3 : 0);
        if (w.fire[k] > drop) {
            w.fire[k] = (u8)(w.fire[k] - drop);
            cur[q++] = e;
            if (spread && rng.chance(.16f * (1.f - wet * .85f))) {
                const int X = x + rng.irange(-1, 1), Y = y + rng.irange(-1, 1);
                if (w.in(X, Y)) {
                    const int z = w.at(X, Y);
                    if (w.occ[(size_t)z]) {
                        const int b = (int)w.occ[(size_t)z] - 1;
                        if (!B[(size_t)b].burning && rng.chance(B[(size_t)b].lv() <= 5 ? .10f : .02f)) damageBuilding(b, 1, true);
                    } else if (!w.fire[(size_t)z] && rng.chance(burnable(z)))
                        ignite(z, 40);
                }
            }
            continue;
        }
        // 燃えつきた
        w.fire[k] = 0;
        w.burn[k] = 255;
        w.flags[k] |= TF_ASH;
        const u16 o = w.obj[k];
        if (isTree(o))
            w.obj[k] = treeGrow(o) < 2
                ? (u16)0
                : (rng.chance(.45f) ? objTree((int)Tree::Dead, treeVar(o), tmin(3, treeGrow(o))) : (rng.chance(.4f) ? objProp(Prop::Stump) : (u16)0));
        else if (isCrop(o) || (isProp(o) && !ore(o) && !rubble(o) && propOf(o) != Prop::Grave))
            w.obj[k] = 0;
        w.mark(x, y);
    }
    cur.resize(q);
    cur.insert(cur.end(), burning_.begin(), burning_.end());
    burning_.swap(cur);
}

// ------------------------------------------------------------ 爆発と雷
std::vector<int> Sim::buildsIn(vec2 at, f32 r) const {  // 円にかかる建物
    std::vector<int> v;
    const int x0 = (int)std::floor(at.x - r), x1 = (int)std::ceil(at.x + r), y0 = (int)std::floor(at.y - r), y1 = (int)std::ceil(at.y + r);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            if (w.in(x, y))
                if (const u32 o = w.occ[(size_t)w.at(x, y)])
                    if (dist2({(f32)x + .5f, (f32)y + .5f}, at) <= (r + .5f) * (r + .5f)) v.push_back((int)o - 1);
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}
void Sim::explode(vec2 at, f32 r, f32 dmg, int byNation, bool fire, f32 dig, bool low) {
    emit(r >= 5 ? Ev::BigBoom : Ev::Boom, at, .5f, r / 3.f);
    if (dmg <= 0) return;
    const bool chain = rule(RU_CHAIN) == 0;
    if (warded(at)) dmg *= .4f;  // 守りの結界の中では弱まる
    if (chain)
        for (Hazard& q : hazards)
            if ((q.kind == Hz::Fuse || q.kind == Hz::Mine || q.kind == Hz::Barrel) && q.life > 10 && dist2(q.pos, at) < sq(r + 2)) {
                q.life = 4.f + (f32)rng.below(7);
                if (q.kind == Hz::Mine) q.kind = Hz::Fuse;
            }  // 近くの爆弾にも火がつく
    auto fall = [&](vec2 p) { return 1.f - .5f * clamp(std::sqrt(dist2(p, at)) / r, 0.f, 1.f); };  // 端では半分
    const int cr = rule(RU_CRATER), civil = byNation >= 0 ? rule(RU_CIVIL) : 0;
    nearPeople(at, r, [&](int i) {
        const Person& p = P[(size_t)i];
        const bool arms = p.job == (u8)Job::Soldier || (p.flags & PF_MILITIA);
        damage(i, dmg * .3f * fall(p.pos) * (arms ? 1.f : (civil == 0 ? 1.f : (civil == 1 ? .3f : 0.f))), CA_BLAST, byNation);
    });
    nearAnimals(at, r, [&](int i) { damageAnimal(i, dmg * .3f * fall(A[(size_t)i].pos), -1, byNation); });
    if (cr != 2)
        for (int b : buildsIn(at, r)) {
            const Building& h = B[(size_t)b];
            if (!h.type) continue;
            const vec2 p{clamp(at.x, (f32)h.x, (f32)(h.x + h.size)), clamp(at.y, (f32)h.y, (f32)(h.y + h.size))}, m = h.mid();
            const bool powder = h.type == BT_FAC && h.kind == F_BARRACKS && h.done && h.lv() >= 5;
            damageBuilding(b, dmg * fall(p), fire, low, byNation);
            if (chain && powder && !B[(size_t)b].type) hazard(Hz::Boom, m, 8, 4.5f, 500, {}, byNation);
        }  // 兵舎の火薬庫
    const int R0 = (int)std::ceil(r);
    for (int j = -R0; j <= R0; j++)
        for (int i = -R0; i <= R0; i++) {
            const int x = (int)at.x + i, y = (int)at.y + j;
            if (!w.in(x, y)) continue;
            const f32 d = std::sqrt((f32)(i * i + j * j)) / r;
            if (d > 1) continue;
            const int t = w.at(x, y);
            const size_t k = (size_t)t;
            if (w.occ[k]) continue;
            if (!w.water(t)) {
                if (w.obj[k] && !ore(w.obj[k]) && rng.chance(d < .5f ? .95f : .5f)) {
                    w.obj[k] = 0;
                    w.mark(x, y, 2);
                }
                if ((w.flags[k] & (TF_ROAD | TF_FARM)) && d < .6f && dmg >= 200 && rng.chance(.6f)) {
                    w.flags[k] &= (u8) ~(TF_ROAD | TF_FARM);
                    w.over[k] = 0;
                    w.mark(x, y);
                }
                if (fire && rng.chance(.12f))
                    ignite(t, 34);
                else if (dmg >= 100 && d < .8f && !(w.flags[k] & TF_LAVA)) {
                    w.burn[k] = (u8)tmax<int>(w.burn[k], (int)(230 * (1 - d * .7f)));
                    w.mark(x, y, 1);
                }
            }
            if (dig > 0 && cr == 0 && rule(RU_LAND) == 0) {
                const int h = (int)(dig * (1.f - d * d) + .5f);
                if (h > 0) setLand(t, tmax(w.sea - 30, (int)w.height[k] - h));
            }
        }
}
void Sim::bolt(vec2 at, f32 dmg, int nation, bool god) {
    emit(Ev::Bolt, at, 0, 1.2f);
    const int t = w.clampAt((int)at.x, (int)at.y);
    nearPeople(at, 1.4f, [&](int i) { damage(i, dmg, god ? CA_GOD : CA_FALL, nation); });
    nearAnimals(at, 1.4f, [&](int i) { damageAnimal(i, dmg, -1, nation); });
    if (const u32 o = w.occ[(size_t)t])
        damageBuilding((int)o - 1, dmg * 2.f, true, false, nation);
    else if (burnable(t) > .3f || rng.chance(.3f))
        ignite(t, 40);
}

// ------------------------------------------------------------ 動く災い
void Sim::hazard(Hz k, vec2 at, f32 life, f32 r, f32 p, vec2 vel, int nation, u32 cause) {
    if (hazards.size() >= 240) return;
    Hazard h;
    h.kind = k;
    h.pos = at;
    h.vel = vel;
    h.life = life;
    h.r = r;
    h.p = p;
    h.nation = nation;
    h.cause = cause;
    h.seed = uidNext++;
    hazards.push_back(h);
}
void Sim::updateHazards() {  // 途中で新しい災いが増えることがあるので、写しで進めて書き戻す
    const size_t n = hazards.size();
    for (size_t k = 0; k < n; k++) {
        Hazard h = hazards[k];
        h.k++;
        h.life -= 1;
        h.pos += h.vel;
        if (!hazardStep(h)) h.life = -1;
        hazards[k] = h;
    }
    std::erase_if(hazards, [](const Hazard& h) { return h.life <= 0; });
}
bool Sim::hazardStep(Hazard& h) {
    const vec2 at = h.pos;
    const f32 r = h.r;
    const int t0 = w.clampAt((int)at.x, (int)at.y);
    if (at.x < -r || at.y < -r || at.x > (f32)w.w + r || at.y > (f32)w.h + r) return false;
    auto every = [&](int n) { return h.k % n == 0; };
    auto spot = [&](f32 q) {
        const f32 a = rng.f() * TAU, d = std::sqrt(rng.f()) * q;
        return at + vec2{std::cos(a) * d, std::sin(a) * d};
    };
    auto tile = [&](vec2 q) { return w.clampAt((int)q.x, (int)q.y); };
    auto hurtB = [&](f32 share, f32 flat, int maxLv) {
        for (int b : buildsIn(at, r)) {
            const Building& q = B[(size_t)b];
            if (q.type && q.lv() <= maxLv) damageBuilding(b, (f32)q.hpMax * share + flat, false, false, h.nation);
        }
    };
    const bool shape = rule(RU_LAND) == 0;
    if (h.kind != Hz::Heal && h.kind != Hz::Rain && h.kind != Hz::Quell && h.kind < Hz::Fuse && h.kind != Hz::Meteor && every(4) && warded(at))
        h.life -= 12;  // 守りの結界は、災いを早く終わらせる
    switch (h.kind) {
        case Hz::Tornado: {
            const f32 a = (vnoise((f32)h.k * .012f, 3.f, h.seed) - .5f) * 7.f;
            h.vel = {std::cos(a) * .09f, std::sin(a) * .07f};
            if (every(3)) shove(at, r + 1.5f, .8f);
            if (every(12)) {
                nearPeople(at, r, [&](int i) { damage(i, 9 * h.p, CA_FALL); });
                nearAnimals(at, r, [&](int i) { damageAnimal(i, 9 * h.p); });
                hurtB(.05f, 6 * h.p, 7);
            }
            if (every(4)) {
                const int t = tile(spot(r));
                const size_t k = (size_t)t;
                if (w.obj[k] && !w.occ[k] && !ore(w.obj[k])) {
                    w.obj[k] = isTree(w.obj[k]) && rng.chance(.3f) ? objProp(Prop::Log) : (u16)0;
                    w.markI(t, 2);
                }
                emit(Ev::Dust, spot(r), .4f, .8f);
            }
            break;
        }
        case Hz::Meteor:
            h.z = h.life * 1.1f;
            if (h.life <= 1) {
                const f32 q = tmax(1.f, r);
                explode(at, q, 20000.f * h.p, h.nation, true, q * 1.6f);
                if (h.what == 30)
                    disc(w, at, r * .8f, [&](int t, int, int, f32 d) {
                        static const Prop O[4] = {Prop::OreMythril, Prop::OreGem, Prop::OreUranium, Prop::OreGold};
                        if (!w.water(t) && !w.occ[(size_t)t] && !w.mountain(t) && rng.chance(.045f * (1.3f - d))) {
                            w.obj[(size_t)t] = objProp(O[rng.below(4)]);
                            w.markI(t, 2);
                        }
                    });  // 星落とし: めずらしい鉱石が残る
                if (w.in((int)at.x, (int)at.y) && w.land(t0) && !w.water(t0) && !w.occ[(size_t)t0]) {
                    w.obj[(size_t)t0] = objProp(rng.chance(.3f) ? Prop::OreMythril : Prop::Meteor);
                    w.markI(t0, 2);
                }
                return false;
            }
            break;
        case Hz::Quake:
            if (every(5)) emit(Ev::Dust, spot(r), .2f, 1);
            if (every(10))
                for (int b : buildsIn(spot(r * .7f), 2.f + r * .2f))
                    if (B[(size_t)b].type)
                        damageBuilding(b, (f32)B[(size_t)b].hpMax * rng.range(.02f, .16f) * h.p * (B[(size_t)b].lv() >= 8 ? .6f : 1.f),
                            rng.chance(.03f), true, h.nation);
            if (every(8) && shape) {
                const int t = tile(spot(r));
                if (!w.occ[(size_t)t]) setLand(t, (int)w.height[(size_t)t] + (rng.chance(.5f) ? -2 : 2));
            }
            break;
        case Hz::BlackHole:
            if (every(2)) shove(at, r * 2.2f, -.35f);
            if (every(6)) {
                nearPeople(at, r * .5f, [&](int i) { damage(i, 60, CA_VANISH, h.nation); });
                nearAnimals(at, r * .5f, [&](int i) { damageAnimal(i, 80); });
                for (int b : buildsIn(at, r * .8f))
                    if (B[(size_t)b].type) damageBuilding(b, 220 * h.p, false, true, h.nation);
            }
            for (int g = 0; g < 3; g++) {
                const int t = tile(spot(r));
                const size_t k = (size_t)t;
                if (w.occ[k]) continue;
                if (w.obj[k]) {
                    w.obj[k] = 0;
                    w.markI(t, 2);
                }
                if (shape && rng.chance(.4f)) setLand(t, (int)w.height[k] - 2);
            }
            break;
        case Hz::Cloud:
        case Hz::Rain: {  // 雨: 火を消し、芽を出させる
            for (int g = 0; g < 1 + (int)(r * .4f); g++) {
                const int t = tile(spot(r));
                const size_t k = (size_t)t;
                if (w.fire[k] || w.occ[k])
                    extinguish(t);
                else if (w.burn[k]) {
                    w.burn[k] = (u8)tmax(0, w.burn[k] - 40);
                    w.markI(t, 1);
                } else if (h.kind == Hz::Rain && !w.obj[k] && !w.flags[k] && w.land(t) && !w.water(t) && rng.chance(.02f)) {
                    w.obj[k] = w.randomPlant(t, rng);
                    if (isTree(w.obj[k])) w.obj[k] -= 3;
                    w.markI(t, 2);
                }
            }
            if (every(6)) emit(Ev::Splash, spot(r), 0, .3f);
            break;
        }
        case Hz::Storm:
            if (every(3)) extinguish(tile(spot(r)));
            if (rng.chance(.03f * h.p)) bolt(spot(r), 60, h.nation);
            if (every(9)) {
                hurtB(.004f, 1, 5);
                shove(at, r, .12f);
            }
            break;
        case Hz::Laser:
            emit(Ev::Beam, at, 0, r);
            if (every(2)) {
                nearPeople(at, r, [&](int i) { damage(i, 60 * h.p, CA_GOD, h.nation); });
                nearAnimals(at, r, [&](int i) { damageAnimal(i, 60 * h.p, -1, h.nation); });
                for (int b : buildsIn(at, r))
                    if (B[(size_t)b].type) damageBuilding(b, 180 * h.p, true, false, h.nation);
            }
            {
                const int t = tile(spot(r));
                if (!w.occ[(size_t)t]) {
                    if (w.obj[(size_t)t]) {
                        w.obj[(size_t)t] = 0;
                        w.markI(t, 2);
                    }
                    if (shape && every(4)) setLand(t, (int)w.height[(size_t)t] - 1);
                    ignite(t, 16);
                }
            }
            break;
        case Hz::Tsunami: {  // 波の壁が進み、低い土地をさらう
            const f32 v = length(h.vel);
            const vec2 u = v > .01f ? h.vel / v : vec2{1, 0}, side{-u.y, u.x};
            if (!w.water(t0) && w.height[(size_t)t0] > w.sea + 26) return false;
            if (!w.water(t0)) h.life -= 1.5f;
            for (int g = 0; g < 4; g++) {
                const vec2 q = at + side * rng.range(-r, r);
                const int t = tile(q);
                extinguish(t);
                if (every(3)) emit(Ev::Splash, q, .3f, 1.6f);
                if (!w.water(t) && !w.occ[(size_t)t] && w.height[(size_t)t] < w.sea + 24 && w.obj[(size_t)t] && !ore(w.obj[(size_t)t])
                    && rng.chance(.4f)) {
                    w.obj[(size_t)t] = rng.chance(.05f) ? objProp(Prop::Driftwood) : (u16)0;
                    w.markI(t, 2);
                }
            }
            if (every(5)) {
                const f32 low = 1.f;
                nearPeople(at, r, [&](int i) {
                    Person& p = P[(size_t)i];
                    if (std::fabs(dot(p.pos - at, u)) > 2.2f || w.height[(size_t)tile(p.pos)] > w.sea + 26) return;
                    if (p.race != (u8)Race::Nerea) damage(i, 16 * h.p * low, CA_WATER);
                    if (p.alive() && w.in((int)(p.pos.x + u.x), (int)(p.pos.y + u.y))) {
                        p.pos += u;
                        stop(p);
                    }
                });
                for (int b : buildsIn(at, r)) {
                    const Building& q = B[(size_t)b];
                    if (q.type && std::fabs(dot(q.mid() - at, u)) < 3 && w.height[(size_t)w.clampAt(q.x, q.y)] < w.sea + 24)
                        damageBuilding(b, (f32)q.hpMax * .10f * h.p + 6, false, true);
                }
            }
            break;
        }
        case Hz::Volcano:
            if (h.k == 1 && shape)
                for (int j = -4; j <= 4; j++)
                    for (int i = -4; i <= 4; i++) {
                        const f32 d = std::sqrt((f32)(i * i + j * j));
                        if (d <= 4 && w.in(t0 % w.w + i, t0 / w.w + j)) {
                            const int t = w.at(t0 % w.w + i, t0 / w.w + j);
                            setLand(t, tmax<int>(w.height[(size_t)t], (int)(208 - d * 14)));
                            setBiome(t, Biome::Ember);
                        }
                    }
            if (every(7)) {
                addLava(tile(spot(1.4f)));
                emit(Ev::Smoke, at, 5, 3);
            }
            if (every(26) && shots.size() < 2800) {
                const vec2 to = spot(r);
                const f32 T = 46;
                Shot s;
                s.pos = {at.x, at.y, 6};
                s.vel = {(to.x - at.x) / T, (to.y - at.y) / T, .018f * T - 6.f / T};
                s.kind = (u8)Sk::Rock;
                s.dmg = 160 * h.p;
                s.life = T;
                s.rad = 1.6f;
                shots.push_back(s);
                emit(Ev::Fire, at, 6, 2);
            }
            if (h.life < 2 && h.p >= 1) hazard(Hz::Ash, at, 500, 26, .5f);
            break;
        case Hz::Portal:
            if (every(50)) {
                static const art::Beast K[6] = {
                    art::Beast::Imp, art::Beast::Skeleton, art::Beast::Ghost, art::Beast::Spider, art::Beast::Zombie, art::Beast::Slime};
                if (rule(RU_MONSTER) != 2 && beasts < beastCap) spawnAnimal((int)K[hash32(h.seed + (u32)h.k) % 6], spot(1.5f), 1, h.nation);
                emit(Ev::Curse, at, 1, 1.5f);
            }
            break;
        case Hz::Heal:
            if (every(8)) {
                nearPeople(at, r, [&](int i) {
                    Person& p = P[(size_t)i];
                    p.hp = (i16)tmin<int>(p.hpMax, p.hp + 20);
                    if (p.flags & PF_SICK) {
                        p.flags &= (u16)~PF_SICK;
                        X[(size_t)i].sick = 0;
                        remember(i, Mem::Cured, 30);
                    }
                });
                nearAnimals(at, r, [&](int i) { A[(size_t)i].hp = (i16)tmin<int>(A[(size_t)i].hpMax, A[(size_t)i].hp + 20); });
                emit(Ev::Heal, spot(r), .5f, 1);
            }
            break;
        case Hz::Virus:
            if (every(10)) {
                nearPeople(at, r, [&](int i) {
                    if (rng.chance(.25f * h.p)) infect(i, 6);
                });
                emit(Ev::Curse, spot(r), .5f, .6f, 0x90c050);
            }
            break;
        case Hz::Locust: {
            if (every(30)) {
                vec2 to = at;
                f32 bd = 1e9f;
                for (int g = 0; g < 30; g++) {
                    const vec2 q = spot(26);
                    const int t = tile(q);
                    if (!isCrop(w.obj[(size_t)t])) continue;
                    const f32 d = dist2(q, at);
                    if (d < bd) {
                        bd = d;
                        to = q;
                    }
                }
                if (bd > 1e8f) to = spot(20);
                h.vel = normalize(to - at + vec2{.01f, 0}) * .10f;
            }
            for (int g = 0; g < 2; g++) {
                const int t = tile(spot(r));
                const u16 o = w.obj[(size_t)t];
                if (isCrop(o) || o == objProp(Prop::GrassTuft) || o == objProp(Prop::TallGrass)) {
                    if (isCrop(o))
                        if (const int c = cityAt(t % w.w, t / w.w); c >= 0) C[(size_t)c].res[R_GRAIN] *= .996f;
                    w.obj[(size_t)t] = 0;
                    w.markI(t, 2);
                }
            }
            break;
        }
        case Hz::Snow:
            if (every(20))
                nearPeople(at, r, [&](int i) {
                    if (P[(size_t)i].home < 0 && add(i, M_COLD) <= 0) damage(i, 4, CA_COLD);
                });
            if (every(5)) emit(Ev::Snow, spot(r), 2, 1);
            break;
        case Hz::Acid: {
            if (every(8)) {
                nearPeople(at, r, [&](int i) { damage(i, 5 * h.p, CA_POISON); });
                nearAnimals(at, r, [&](int i) {
                    if (!(beastDef(A[(size_t)i].kind).flags & BF_BOSS)) damageAnimal(i, 5 * h.p);
                });
                hurtB(.006f, 1, 8);
            }
            const int t = tile(spot(r));
            const size_t k = (size_t)t;
            if (!w.occ[k] && w.obj[k] && !ore(w.obj[k]) && rng.chance(.5f)) {
                w.obj[k] = 0;
                w.markI(t, 2);
            }
            if (every(5)) emit(Ev::Splash, spot(r), 0, .4f, 0x98d048);
            break;
        }
        case Hz::Ash: {
            const int t = tile(spot(r));
            const size_t k = (size_t)t;
            if (!w.water(t) && !w.occ[k] && w.burn[k] < 90) {
                w.burn[k] = (u8)(w.burn[k] + 30);
                w.markI(t, 1);
            }
            if (every(9)) emit(Ev::Smoke, spot(r), 3, 1.4f);
            break;
        }
        case Hz::Quell:
            for (Hazard& q : hazards)
                if (q.seed != h.seed && dist2(q.pos, at) < sq(r + q.r) && q.kind != Hz::Heal && q.kind != Hz::Ward && q.kind != Hz::Rain
                    && q.kind != Hz::Quell) {
                    if (q.kind == Hz::Meteor || q.kind == Hz::Fuse || q.kind == Hz::Boom || q.kind == Hz::Mine || q.kind == Hz::Barrel) {
                        q.kind = Hz::Cloud;
                        q.life = tmin(q.life, 20.f);
                        q.what = 0;
                    } else
                        q.life = tmin(q.life, 1.f);
                }
            break;  // 爆弾や隕石は、雨雲に変わる
        case Hz::Fuse:
        case Hz::Boom:
        case Hz::Mine:
        case Hz::Barrel:
        case Hz::Mist:
        case Hz::Still:
        case Hz::Ward: return bombStep(h);
        default: break;
    }
    return true;
}

// ------------------------------------------------------------ 土地の移り変わり。区切りごとに順番に見て回る
void Sim::updateLand() {
    if (!lava_.empty() && tick % 8 == 0) lavaStep();
    if (tick % MONTH == 5 && (moy() == 9 || moy() == 0)) seasonIce();
    const int chunks = w.cw * w.ch, from = (int)((i64)chunks * (tick % LAND_ROUND) / LAND_ROUND),
              to = (int)((i64)chunks * (tick % LAND_ROUND + 1) / LAND_ROUND);
    if (from == to) return;
    const int plant = rule(RU_PLANT);
    const f32 grow = plant == 2 ? 0.f : (plant == 1 ? 3.f : 1.f) * (.4f + .6f * (season() != 3)) * AGE_DEF[(int)age].farm;
    const bool magic = rule(RU_MAGICLAND) == 0, blight = rule(RU_BLIGHT) == 0;
    auto treesAt = [&](int x, int y) {
        int n = 0;
        for (int j = -2; j <= 2; j++)
            for (int i = -2; i <= 2; i++)
                if (w.in(x + i, y + j)) n += isTree(w.obj[(size_t)w.at(x + i, y + j)]);
        return n;
    };
    js->parallelFor(to - from, 1, [&](int a, int b, int) {
        for (int c = from + a; c < from + b; c++) {  // 自分の区切りの中だけを書きかえる
            Rng r = at((u32)c, 0x1a4du);
            const int cx = c % w.cw * CHUNK, cy = c / w.cw * CHUNK;
            u8 dirty = 0;
            for (int y = cy; y < cy + CHUNK; y++)
                for (int x = cx; x < cx + CHUNK; x++) {
                    const int t = w.at(x, y);
                    const size_t k = (size_t)t;
                    if (w.height[k] < w.sea || w.occ[k]) continue;
                    if (w.burn[k] && !w.fire[k]) {
                        const int was = w.burn[k];
                        w.burn[k] = (u8)tmax(0, was - 14);
                        if (!w.burn[k]) w.flags[k] &= (u8)~TF_ASH;
                        if (was >> 5 != w.burn[k] >> 5) dirty |= 1;
                    }
                    const u32 q = r.next();
                    const u16 o = w.obj[k];
                    const f32 u = (f32)(q >> 8) / 16777216.f;
                    const bool wild = !(w.flags[k] & (TF_ROAD | TF_FARM | TF_LAVA));
                    if (isTree(o)) {
                        const int g = treeGrow(o);
                        if (w.fire[k]) continue;
                        if ((Tree)treeType(o) == Tree::Dead && w.biome[k] != (u8)Biome::Barren && w.biome[k] != (u8)Biome::Ember) {
                            if (u < .08f) {
                                w.obj[k] = 0;
                                dirty |= 2;
                            }
                        }  // 焼けた幹は 2 年ほどで土にかえる
                        else if (g < 3) {
                            if (u < .055f * grow) {
                                w.obj[k] = (u16)(o + 1);
                                dirty |= 2;
                            }
                        } else if (u < .0011f && wild) {
                            w.obj[k] = r.chance(.25f) ? objProp(Prop::Log) : (u16)0;
                            dirty |= 2;
                        }
                        continue;
                    }
                    if (isProp(o)) {
                        const Prop p = propOf(o);
                        if (p == Prop::BerryBush) {
                            if (u < .16f * grow && season() != 3) {
                                w.obj[k] = objProp(Prop::BerryBushRipe);
                                dirty |= 2;
                            }
                        } else if (((p == Prop::Stump || p == Prop::Log) && u < .055f)
                            || (p == Prop::Bones && u < .14f && w.biome[k] != (u8)Biome::Desert) || (p == Prop::Campfire && u < .03f && wild)) {
                            w.obj[k] = 0;
                            dirty |= 2;
                        }
                        continue;
                    }
                    if (o || !wild) continue;
                    const BiomeDef& d = biomeDef(w.biome[k]);
                    if (grow > 0 && w.burn[k] < 90) {
                        const f32 pt = d.treeD * .030f * grow, pp = d.propD * .06f * grow;
                        if (u < pt) {
                            if ((f32)treesAt(x, y) < d.treeD * 27.f + .4f)
                                if (const u16 n = w.randomPlant(t, r, true)) {
                                    w.obj[k] = (u16)(isTree(n) ? n - treeGrow(n) : n);
                                    dirty |= 2;
                                }
                        } else if (u < pt + pp) {
                            int n = 0;
                            for (int e = 0; e < 9; e++) {
                                const int X = x + e % 3 - 1, Y = y + e / 3 - 1;
                                n += w.in(X, Y) && w.obj[(size_t)w.at(X, Y)];
                            }
                            if ((f32)n < 1.f + d.propD * 8.f)
                                if (const u16 v = w.randomPlant(t, r))
                                    if (isProp(v) && !ore(v)) {
                                        w.obj[k] = v;
                                        dirty |= 2;
                                    }
                        }
                    }
                    // となりの土地が少しずつ広がる
                    if (u > .985f) {
                        const int e = (int)(q & 3), X = clamp(x + (e == 0) - (e == 1), cx, cx + CHUNK - 1),
                                  Y = clamp(y + (e == 2) - (e == 3), cy, cy + CHUNK - 1);
                        const Biome nb = (Biome)w.biome[(size_t)w.at(X, Y)], me = (Biome)w.biome[k];
                        if (nb == me || w.height[(size_t)w.at(X, Y)] < w.sea) continue;
                        const f32 v = r.f();
                        const bool nm = biomeDef(nb).magic, mm = biomeDef(me).magic;
                        const bool gets = (nb == Biome::Blight && blight && v < .42f)
                            || (me == Biome::Blight && nb != Biome::Blight && !nm && v < .40f)
                            || (nm && nb != Biome::Blight && magic && !mm && v < .3f)
                            || ((me == Biome::Barren || me == Biome::Ember) && !nm && nb != Biome::Barren && v < .35f);
                        if (gets) {
                            w.biome[k] = (u8)nb;
                            dirty |= 3;
                        }
                    }
                }
            if (dirty) {
                u8& m = w.tdirty[(size_t)c];
                m |= dirty;
            }
        }
    });
}

// ------------------------------------------------------------ 自然の出来事 (月 1 回)
void Sim::disaster() {
    const vec2 at{rng.range(12, (f32)w.w - 12), rng.range(12, (f32)w.h - 12)};
    const int t = w.at((int)at.x, (int)at.y);
    const bool sea = w.water(t);
    const f32 cold = coldNow((int)at.x, (int)at.y);
    const int s = season();
    f32 v[17] = {};
    auto set = [&](Hz h, f32 k) { v[(int)h] = k; };
    if (sea) {
        set(Hz::Tsunami, 1.6f);
        set(Hz::Storm, 1);
        set(Hz::Tornado, .3f);
    } else {
        set(Hz::Tornado, s == 1 || s == 0 ? 2.2f : .8f);
        set(Hz::Quake, w.hill(t) ? 2.4f : 1.5f);
        set(Hz::Storm, 2.4f);
        set(Hz::Rain, s == 0 || s == 2 ? 1.8f : .6f);
        set(Hz::Locust, s == 1 || s == 2 ? 1.2f : 0.f);
        set(Hz::Snow, cold > .55f && s == 3 ? 3.f : 0.f);
        set(Hz::Volcano, w.mountain(t) ? 2.f : (w.biome[(size_t)t] == (u8)Biome::Ember ? 1.5f : 0.f));
        set(Hz::Meteor, .25f);
        if (smog > 60) {
            v[(int)Hz::Acid] = 1.2f;
            v[(int)Hz::Storm] *= 1.6f;
        }
    }
    f32 sum = 0;
    for (f32 q : v) sum += q;
    f32 q = rng.f() * sum;
    int k = 0;
    while (k < 16 && (q -= v[k]) > 0) k++;
    const f32 a = rng.f() * TAU;
    vec2 vel{std::cos(a), std::sin(a)};
    f32 life = 400, r = 6, p = 1;
    switch ((Hz)k) {
        case Hz::Tornado:
            r = rng.range(2, 3.4f);
            life = rng.range(300, 700);
            break;
        case Hz::Quake:
            r = rng.range(9, 18);
            life = 90;
            p = rng.range(.5f, 1.3f);
            break;
        case Hz::Storm:
            r = rng.range(9, 16);
            life = 500;
            vel = vel * .05f;
            p = .8f;
            break;
        case Hz::Tsunami: {
            const ivec2 l = shoreNear(at, 60, true);
            if (l.x < 0) return;
            vel = normalize(vec2{(f32)l.x, (f32)l.y} - at + vec2{.01f, 0}) * .32f;
            r = rng.range(8, 16);
            life = 420;
            p = rng.range(.5f, 1.2f);
            break;
        }
        case Hz::Volcano:
            r = 16;
            life = 380;
            break;
        case Hz::Meteor:
            r = rng.range(2.5f, 4.5f);
            life = 50;
            p = .3f;
            break;
        case Hz::Locust:
            r = 6;
            life = 700;
            break;
        case Hz::Snow:
            r = 26;
            life = 600;
            break;
        case Hz::Rain:
            r = 22;
            life = 700;
            break;
        case Hz::Acid:
            r = 9;
            life = 400;
            p = .4f;
            break;
        default: break;
    }
    if ((Hz)k != Hz::Tornado && (Hz)k != Hz::Storm && (Hz)k != Hz::Tsunami) vel = {};
    const int c = cityNear(at, (Hz)k == Hz::Tsunami ? 70.f : r + 26.f);
    u32 id = 0;
    if (c >= 0 || (Hz)k == Hz::Volcano || (Hz)k == Hz::Meteor)
        id = note(LK_DISASTER, (Hz)k == Hz::Rain || (Hz)k == Hz::Storm || (Hz)k == Hz::Snow ? 1 : (c >= 0 ? 3 : 2), at, -1, -1, c, -1, -1, k);
    hazard((Hz)k, at, life, r, p, vel, -1, id);
}

void Sim::monstersCome() {  // 人里はなれた所に魔物が現れる
    const int most = tmax(6, (int)((f32)(w.w * w.h) / 14000.f * AGE_DEF[(int)age].aggr));
    if (foes_ >= most || !rng.chance(.35f * AGE_DEF[(int)age].aggr)) return;
    for (int g = 0; g < 12; g++) {
        const int x = rng.irange(8, w.w - 9), y = rng.irange(8, w.h - 9), t = w.at(x, y);
        if (!w.land(t) || w.water(t) || w.occ[(size_t)t] || cityNear({(f32)x, (f32)y}, 34) >= 0) continue;
        const u32 bio = 1u << w.biome[(size_t)t];
        f32 v[art::BEASTS] = {}, sum = 0;
        const bool eclipse = age == Age::Eclipse;
        for (int k = 0; k < art::BEASTS; k++) {
            const BeastDef& d = beastDef(k);
            if (!(d.flags & BF_MONSTER) || (d.flags & BF_BOSS) || !(d.biomes & bio)) continue;
            f32 q = d.biomes == ~0u ? .35f : 1.6f;
            const Beast b = (Beast)k;
            if (b == Beast::Saucer || b == Beast::Alien) q = topLevel >= 7 ? .12f : 0.f;
            if (b == Beast::Lich) q = eclipse ? .3f : .05f;
            if (b == Beast::Seraph) q = age == Age::Calm || age == Age::Stars ? .2f : .02f;
            if (d.flags & BF_UNDEAD && b != Beast::Lich) q *= eclipse ? 2.f : 1.f;
            if (b == Beast::Treant) q = .2f;
            if (b == Beast::Golem) q = w.hill(t) ? 1.f : .1f;
            v[k] = q;
            sum += q;
        }
        if (sum <= 0) continue;
        f32 q = rng.f() * sum;
        int k = 0;
        while (k + 1 < art::BEASTS && (q -= v[k]) > 0) k++;
        const BeastDef& d = beastDef(k);
        if (!v[k]) continue;
        herdAt(k, {(f32)x + .5f, (f32)y + .5f}, d.size >= 1.5f || d.hp > 250 ? 1 : ((d.flags & BF_GENTLE) ? 2 : rng.irange(2, 5)));
        return;
    }
}

void Sim::bossCome() {  // 何十年かに一度
    for (auto& a : A)
        if (a.alive() && (beastDef(a.kind).flags & BF_BOSS)) return;
    if (year() < 30 || !rng.chance(1.f / (55.f * YM) * AGE_DEF[(int)age].aggr)) return;
    static const Beast K[5] = {Beast::Dragon, Beast::Kraken, Beast::Phoenix, Beast::Colossus, Beast::Hydra};
    for (int g = 0; g < 200; g++) {
        const int x = rng.irange(12, w.w - 13), y = rng.irange(12, w.h - 13), t = w.at(x, y);
        const Beast b = K[rng.below(5)];
        const Biome m = (Biome)w.biome[(size_t)t];
        if (cityNear({(f32)x, (f32)y}, 40) >= 0) continue;
        const bool ok = b == Beast::Kraken
            ? w.height[(size_t)t] < w.sea - 20
            : (b == Beast::Hydra ? !w.water(t) && w.land(t) && (m == Biome::Swamp || m == Biome::Mangrove || m == Biome::Jungle)
                                 : (b == Beast::Phoenix
                                           ? !w.water(t) && (m == Biome::Desert || m == Biome::RedDesert || m == Biome::Ember || m == Biome::Savanna)
                                           : (b == Beast::Colossus ? w.hill(t) && w.land(t) : w.hill(t))));
        if (ok) {
            spawnAnimal((int)b, {(f32)x + .5f, (f32)y + .5f}, 0);
            return;
        }
    }
}

void Sim::naturalEvents() {
    if (ageEnd <= 0) ageEnd = month() + (i32)(rng.range(20, 60) * YM);
    if (rule(RU_AGE) == 0 && month() >= ageEnd) {
        Age a = age;
        while (a == age) a = (Age)rng.below(AGES);
        changeAge(a);
    }
    const int d = rule(RU_DISASTER);
    if (d != 2 && rng.chance((d == 0 ? .11f : .035f) * tmin(2.5f, (f32)w.w / 384.f))) disaster();
    if (rule(RU_MONSTER) != 2 && (rule(RU_MONSTER) == 0 || night() > .5f)) monstersCome();
    if (rule(RU_BOSS) == 0 && rule(RU_MONSTER) != 2) bossCome();
}

// ------------------------------------------------------------ 残骸と遺跡
void Sim::remain(Rm k, int x, int y, int size, int stage, const u16* left, bool burnt, int city) {
    const int how = rule(RU_DEBRIS);
    if (how == 1) return;
    auto put = [&](int X, int Y, Prop p) {
        if (!w.in(X, Y)) return;
        const size_t t = (size_t)w.at(X, Y);
        if (w.water((int)t) || w.occ[t] || ore(w.obj[t])) return;
        w.obj[t] = objProp(p);
        w.mark(X, Y, 2);
    };
    if (k == Rm::Bone) {
        put(x, y, Prop::Bones);
        return;
    }
    if (k == Rm::Stump || k == Rm::Burnt) {
        put(x, y, Prop::Stump);
        return;
    }
    static const Prop R3[3] = {Prop::Rubble0, Prop::Rubble1, Prop::Rubble2};
    const int c = size / 2;
    if (k == Rm::Wood) {
        put(x + c, y + c, Prop::Rubble0);
        if (rng.chance(.5f)) put(x + 1, y + 1, Prop::Log);
    } else {
        const int big = k == Rm::Rubble ? 1 : (k == Rm::Big ? 2 : 4);
        for (int g = 0; g < big; g++)
            put(x + 1 + (int)rng.below((u32)tmax(1, size - 1)), y + 1 + (int)rng.below((u32)tmax(1, size - 1)), Prop::RubbleBig);
        for (int g = 0; g < size - 1; g++) put(x + (int)rng.below((u32)size), y + (int)rng.below((u32)size), R3[rng.below(3)]);
    }
    if (burnt)
        for (int j = 0; j < size; j++)
            for (int i = 0; i < size; i++)
                if (w.in(x + i, y + j)) {
                    const size_t t = (size_t)w.at(x + i, y + j);
                    w.burn[t] = 200;
                    w.flags[t] |= TF_ASH;
                }
    if (remains.size() >= 20000) {  // いっぱいになったら、古くて小さい物から地面の跡にする
        size_t old = 0;
        for (size_t i = 1; i < remains.size(); i++)
            if (remains[i].kind != Rm::Ruin && (remains[old].kind == Rm::Ruin || remains[i].born < remains[old].born)) old = i;
        const Remain q = remains[old];
        for (int j = 0; j < q.size; j++)
            for (int i = 0; i < q.size; i++)
                if (w.in(q.x + i, q.y + j)) {
                    const size_t t = (size_t)w.at(q.x + i, q.y + j);
                    if (rubble(w.obj[t])) {
                        w.obj[t] = 0;
                        w.mark(q.x + i, q.y + j, 2);
                    }
                }
        remains[old] = remains.back();
        remains.pop_back();
    }
    Remain m;
    m.kind = k;
    m.size = (u8)size;
    m.stage = (u8)stage;
    m.burnt = burnt;
    m.x = x;
    m.y = y;
    m.born = month();
    m.city = city;
    if (left)
        for (int i = 0; i < 3; i++) m.left[i] = left[i];
    remains.push_back(m);
}

void Sim::updateRemains() {  // 月 1 回。片づけた物は材料になる
    digMonth();
    if (remains.empty()) return;
    const int how = rule(RU_DEBRIS);
    std::vector<int> cnt(C.size(), 0);
    for (auto& r : remains) {
        const int c = cityAt(r.x + r.size / 2, r.y + r.size / 2);
        r.city = c >= 0 && C[(size_t)c].alive && C[(size_t)c].pop > 0 ? c : -1;
        if (r.city >= 0) cnt[(size_t)r.city]++;
    }
    auto clean = [&](const Remain& r) {
        for (int j = 0; j < r.size; j++)
            for (int i = 0; i < r.size; i++)
                if (w.in(r.x + i, r.y + j)) {
                    const size_t t = (size_t)w.at(r.x + i, r.y + j);
                    if (rubble(w.obj[t]) || w.obj[t] == objProp(Prop::Log)) {
                        w.obj[t] = 0;
                        w.mark(r.x + i, r.y + j, 2);
                    }
                }
    };
    std::erase_if(remains, [&](Remain& r) {
        const int old = month() - r.born, lv = STAGE_DEF[r.stage].lv;
        bool gone = how == 1;
        if (!gone && r.city >= 0 && how != 2) {
            City& c = C[(size_t)r.city];
            const f32 need = r.kind == Rm::Wood ? 1.f : (r.kind == Rm::Rubble ? 3.f : (r.kind == Rm::Big ? 12.f : 30.f)),
                      hands = tmax(.25f, tmin(1.f, c.pow[(int)Job::Builder] / (2.f * (f32)cnt[(size_t)r.city])));
            r.digging = true;
            if (old >= 1 && rng.chance(hands / need * (r.kind == Rm::Big ? 1.6f : 1.f)) && (r.kind != Rm::Big || old >= 8)) {
                f32 k = lv <= 1 ? .10f : (lv <= 3 ? .30f : (lv <= 5 ? .40f : (lv <= 7 ? .35f : (lv <= 9 ? .30f : .25f))));
                if (r.burnt) k *= .5f;
                c.res[R_WOOD] += r.burnt ? 0.f : (f32)r.left[0] * k;
                c.res[R_STONE] += (f32)r.left[1] * k;
                c.res[R_IRON] += (f32)r.left[2] * k;
                if (r.kind != Rm::Wood)
                    for (int i : c.folk)
                        if (P[(size_t)i].job == (u8)Job::Builder && rng.chance(.2f)) growSkill(i, K_BUILD, .3f);
                gone = true;
            }
        } else if (!gone && how != 2) {
            if (r.kind == Rm::Wood ? old > 12 : (r.kind == Rm::Ruin ? old > 300 * YM : old > 60 && rng.chance(.02f))) gone = true;
        }
        if (gone) clean(r);
        return gone;
    });
}

void Sim::digMonth() {  // 5 年たった廃村は遺跡になり、学び舎のある街が調べに来る
    for (auto& r : ruins) {
        if (!r.alive) continue;
        const int old = month() - r.born;
        const vec2 at{(f32)r.x, (f32)r.y};
        if (rule(RU_RUIN) == 1) {
            r.alive = false;
            continue;
        }
        if (old == 60) {
            r.log = noteW(LK_RUIN, 2, at, -1, -1, "", "", 0);
            log.rec.back().city = r.city;
            static const Prop K[4] = {Prop::Monolith, Prop::RubbleBig, Prop::Statue, Prop::Shrine};
            for (int g = 0; g < 5; g++) {
                const int x = r.x + rng.irange(-5, 5), y = r.y + rng.irange(-4, 4);
                if (!w.in(x, y)) continue;
                const size_t t = (size_t)w.at(x, y);
                if (w.land((int)t) && !w.water((int)t) && !w.occ[t]) {
                    w.obj[t] = objProp(K[g & 3]);
                    w.mark(x, y, 2);
                }
            }
        }
        if (old < 60) continue;
        if (cityAt(r.x, r.y) >= 0 && r.dug) {
            r.alive = false;
            continue;
        }
        if (!r.dug && rule(RU_MONSTER) != 2 && rng.chance(.004f) && cityNear(at, 30) < 0)
            herdAt((int)(rng.chance(.5f) ? Beast::Skeleton : Beast::Ghost), at, 3);  // 魔物がすみつく
        if (r.dug) continue;
        int best = -1;
        f32 bs = 0;
        for (size_t k = 0; k < C.size(); k++) {
            const City& c = C[k];
            if (!c.alive || c.level < 3 || !c.fac[F_SCHOOL] || c.siegeBy >= 0) continue;
            const f32 d = dist2({(f32)c.cx, (f32)c.cy}, at);
            if (d > 90 * 90) continue;
            const f32 s = c.pow[(int)Job::Scholar] / (1.f + std::sqrt(d) * .02f);
            if (s > bs) {
                bs = s;
                best = (int)k;
            }
        }
        if (best < 0) continue;
        r.prog = (u8)tmin(100, r.prog + 1 + (int)tmin(9.f, bs * .8f));
        if (r.prog < 100) continue;
        City& c = C[(size_t)best];
        r.dug = true;
        int v = 3;
        const bool more = r.level > c.level && rule(RU_TECH) != 3 && c.level < rule(RU_LVMAX) + 1;
        if (more && rng.chance(.6f)) {
            v = 2;
            learn(best, c.level + 1, 5);
        } else if (rng.chance(.4f)) {
            v = 0;
            c.gold += 60.f * (f32)r.level;
        } else if (rng.chance(.5f))
            v = 1;
        const u32 id = note(LK_DIG, v == 2 ? 3 : 2, at, c.nation, -1, best, -1, -1, v, r.log);
        log.rec.back().city = r.city;
        (void)id;
        if (v == 1 && !c.folk.empty()) {
            int who = -1;
            f32 low = 1e9f;
            for (int i : c.folk)
                if (P[(size_t)i].adult() && (P[(size_t)i].job == (u8)Job::Soldier || X[(size_t)i].title)) {
                    const f32 q = itemPower(E_WEAPON, X[(size_t)i].gear[0]) - (X[(size_t)i].title ? 20.f : 0.f);
                    if (q < low) {
                        low = q;
                        who = i;
                    }
                }
            if (who >= 0) {
                Item it;
                it.kind = 3;
                it.mat = (u8)clamp(r.level + 2, 3, 12);
                it.qual = 6;
                it.mod = (u8)rng.irange(1, 11);
                if (itemPower(E_WEAPON, it) > itemPower(E_WEAPON, X[(size_t)who].gear[0])) X[(size_t)who].gear[0] = it;
            }
        }
    }
}

// ------------------------------------------------------------ タイムラプス 1 枚。1 マス = 国 (9 ビット) と土地の種類 (7 ビット)
void Sim::takeLapse() {
    std::vector<u16> cell((size_t)(LAPSE * LAPSE));
    js->parallelFor(LAPSE, 16, [&](int a, int b, int) {
        for (int y = a; y < b; y++)
            for (int x = 0; x < LAPSE; x++) {
                const int X = (int)(((f32)x + .5f) * (f32)w.w / LAPSE), Y = (int)(((f32)y + .5f) * (f32)w.h / LAPSE), t = w.at(X, Y);
                const size_t k = (size_t)t;
                const int n = nationAt(X, Y);
                const int cls = w.flags[k] & TF_LAVA
                    ? 4
                    : (w.deep(t)
                              ? 0
                              : (w.water(t)
                                        ? 1
                                        : (w.occ[k]
                                                  ? 5
                                                  : (w.height[k] >= H_PEAK ? 3 : (w.mountain(t) ? 2 : (w.flags[k] & TF_ICE ? 6 : 8 + w.biome[k]))))));
                cell[(size_t)(y * LAPSE + x)] = (u16)((n + 1) | cls << 9);
            }
    });
    std::vector<u32> cols(N.size() + 1, 0);
    for (size_t i = 0; i < N.size(); i++) cols[i + 1] = N[i].col0;
    log.addLapse((i32)year(), cell, std::move(cols));
}

}  // namespace gb::sim
