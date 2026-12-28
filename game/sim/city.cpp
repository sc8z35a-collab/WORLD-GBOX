// 街: 月 1 回の営み。調べる → 作る → 食べて使う → ためる → 働き手を分ける → 工事 → 気持ち → 来月の仕事を決める
#include "game/sim/path.h"
#include "game/sim/sim.h"

namespace gb::sim {
using art::Prop;

namespace {
//                                     0   1   2     3     4     5    6    7     8     9  10  11  12
constexpr f32 MECH[MAX_LEVEL + 1] = {1, 1, 1.15f, 1.35f, 1.6f, 2.f, 3.f, 4.2f, 5.5f, 8, 11, 15, 20};  // 道具と機械で、1 人が作れる量
constexpr f32 HARVEST[YM] = {0, 0, .10f, .12f, .10f, .08f, .20f, .25f, .15f, 0, 0, 0};  // 1 年の実りを月に分ける。早い畑は春の終わり、遅い畑は秋
constexpr f32 GATHER[YM] = {.6f, .8f, 1.f, 1.1f, 1.2f, 1.3f, 1.5f, 1.5f, 1.2f, .5f, .35f, .4f},
              FISHING[YM] = {.9f, 1.f, 1.1f, 1.1f, 1.f, 1.f, 1.1f, 1.1f, 1.f, .8f, .7f, .8f};
constexpr f32 POWER_OUT[MAX_LEVEL + 1] = {0, 0, 0, 0, 0, 0, 10000, 12000, 20000, 50000, 50000, 100000, 150000},
                                    GAS_OUT[MAX_LEVEL + 1] = {0, 0, 0, 0, 0, 0, 5000, 20000, 22000, 22000, 32000, 32000, 32000};
f32 elecUse(int stage) {
    const int l = STAGE_DEF[stage].lv;
    constexpr f32 U[13] = {0, 0, 0, 0, 0, 0, 0, 2, 3, 4, 5, 6, 8};
    return l == 6 ? (stage >= 11 ? 1.f : 0.f) : U[l] * (l == 11 ? .7f : 1.f);
}  // 未来マンションは電気の 3 割を自分で作る
f32 waterUse(int stage) {
    const int l = STAGE_DEF[stage].lv;
    return l <= 5 ? 1.f : (l == 6 ? (stage >= 11 ? 2.f : 1.f) : (l == 7 ? 3.f : (l <= 9 ? 4.f : 3.f)));
}
f32 gasUse(int stage) {
    const int l = STAGE_DEF[stage].lv;
    return l <= 5 ? 0.f : (l == 6 ? (stage >= 9 ? 1.f : 0.f) : (l <= 8 ? 2.f : 1.f));
}
const f32* useOf(int lv) {  // 1 人が 1 か月に使う資源
    //                              穀 果 肉 魚  木    石    銅    鉄    石炭  金 宝石 ミス  ウラン 日用品 道具  薬    酒    部品
    static const f32 U[4][RES] = {{0, 0, 0, 0, .30f, .04f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, .30f, .12f, .02f, .03f, .04f, 0, 0, 0, 0, .10f, .02f, .005f, .03f, 0},
        {0, 0, 0, 0, .10f, .14f, .03f, .10f, .28f, .001f, 0, 0, 0, .16f, .03f, .01f, .04f, 0},
        {0, 0, 0, 0, .06f, .14f, .03f, .12f, .08f, .001f, .001f, .003f, .002f, .20f, .03f, .012f, .04f, .04f}};
    return U[lv <= 2 ? 0 : (lv <= 5 ? 1 : (lv <= 8 ? 2 : 3))];
}
}  // namespace

// ------------------------------------------------------------ 人口の条件と段階
f32 Sim::cityNeed(int stage) const {
    const int l = STAGE_DEF[stage].lv;
    if (l < 8) return 0;
    constexpr f32 K[5] = {.03f, .08f, .10f, .12f, .14f}, LO[5] = {500, 800, 1150, 1700, 4000}, HI[5] = {1500, 4000, 5000, 6000, 7000};
    const f32 v = clamp((f32)pop * K[l - 8], LO[l - 8], HI[l - 8]);
    return l == 12 ? v : tmax(v, (f32)STAGE_DEF[stage].cap * 1.3f);
}
int Sim::buildStage(const City& c) const {
    int s = stageOf(c.level, c.step);
    while (s > STAGE0[7] && STAGE_DEF[s].lv >= 8 && (f32)c.pop < cityNeed(s)) s--;
    return s;
}
int Sim::houseStage(const City& c, int need) const {  // 街の大きさに合う家を選ぶ。天空都市核は別に建てる
    int s = tmin(buildStage(c), STAGE0[12] - 1);
    const f32 lim = tmax(6.f, tmax((f32)c.pop * .30f, (f32)need * 1.2f));
    while (s > 1 && (f32)STAGE_DEF[s].cap > lim) s--;
    return s;
}
int Sim::coresOf(int nation) const {
    int n = 0;
    if (nation >= 0)
        for (int c : N[(size_t)nation].cities)
            for (int b : C[(size_t)c].bld)
                if (B[(size_t)b].type == BT_HOUSE && (B[(size_t)b].next ? STAGE_DEF[B[(size_t)b].next].lv : B[(size_t)b].lv()) == 12) n++;
    return n;
}

// ------------------------------------------------------------ 近くの土地を調べる (3 か月に 1 回)
void Sim::cityScan(int ci) {
    City& c = C[(size_t)ci];
    c.trees.clear();
    c.ores.clear();
    c.bush.clear();
    c.shore.clear();
    c.soil.clear();
    std::fill(std::begin(c.oreN), std::end(c.oreN), (u16)0);
    const int zw = w.w / ZONE, zh = w.h / ZONE;
    if (zstamp_.size() != zone.size()) zstamp_.assign(zone.size(), 0);
    zgen_++;
    std::vector<i32> zs = c.land;
    for (int z : zs) zstamp_[(size_t)z] = zgen_;
    const size_t own = zs.size();
    size_t lo = 0;
    for (int ring = 0; ring < 3; ring++) {  // だれの物でもない隣の土地も、少し先まで使う
        const size_t hi = zs.size();
        for (size_t k = lo; k < hi; k++) {
            const int zx = zs[k] % zw, zy = zs[k] / zw;
            for (int d = 0; d < 4; d++) {
                const int x = zx + (d == 0) - (d == 1), y = zy + (d == 2) - (d == 3);
                if (x < 0 || y < 0 || x >= zw || y >= zh) continue;
                const size_t q = (size_t)(y * zw + x);
                if (zstamp_[q] == zgen_ || zone[q]) continue;
                zstamp_[q] = zgen_;
                zs.push_back((i32)q);
            }
        }
        lo = hi;
    }
    for (size_t k = 0; k < zs.size(); k++) {
        const int x0 = zs[k] % zw * ZONE, y0 = zs[k] / zw * ZONE;
        for (int y = y0; y < y0 + ZONE; y++)
            for (int x = x0; x < x0 + ZONE; x++) {
                const int t = w.at(x, y);
                const size_t z = (size_t)t;
                const u16 o = w.obj[z];
                if (w.water(t)) continue;
                if (w.flags[z] & TF_FARM) {
                    if (k < own) c.soil.push_back(t);
                    continue;
                }
                if (isTree(o)) {
                    if (treeGrow(o) >= 2) c.trees.push_back(t);
                } else if (isProp(o)) {
                    const Prop p = propOf(o);
                    if (p >= Prop::OreStone && p <= Prop::OreUranium) {
                        c.ores.push_back(t);
                        u16& n = c.oreN[(int)p - (int)Prop::OreStone];
                        if (n < 60000) n++;
                    } else if (p == Prop::BerryBushRipe || p == Prop::BerryBush || p == Prop::MushroomCluster)
                        c.bush.push_back(t);
                }
                if (w.height[z] < w.sea + 6 && k < own + 200 && ((x + y) & 1) == 0)
                    for (int d = 0; d < 4; d++) {
                        const int X = x + ((d == 0) - (d == 1)) * 2, Y = y + ((d == 2) - (d == 3)) * 2;
                        if (w.in(X, Y) && w.water(w.at(X, Y))) {
                            c.shore.push_back(t);
                            break;
                        }
                    }
            }
    }
    c.fields = (int)c.soil.size() / 16;
    int g = 0;
    nearAnimals({(f32)c.cx, (f32)c.cy}, 44, [&](int i) {
        const BeastDef& d = beastDef(A[(size_t)i].kind);
        if (d.meat && !(d.flags & (BF_MONSTER | BF_WATER | BF_AIR)) && A[(size_t)i].owner < 0) g++;
    });
    c.game = (u16)tmin(g, 60000);
}

// ------------------------------------------------------------ 数える
void Sim::cityCensus(int ci) {
    City& c = C[(size_t)ci];
    c.pop = (int)c.folk.size();
    c.adults = c.kids = c.soldiers = c.jobless = c.homeless = c.sick = c.beds = 0;
    std::fill(std::begin(c.jobs), std::end(c.jobs), 0);
    std::fill(std::begin(c.pow), std::end(c.pow), 0.f);
    std::fill(std::begin(c.fac), std::end(c.fac), 0);
    i64 mood = 0, money = 0;
    for (int b : c.bld) {
        const Building& q = B[(size_t)b];
        if (!q.done) continue;
        if (q.type == BT_HOUSE)
            c.beds += q.cap;
        else if (q.type == BT_FAC)
            c.fac[q.kind]++;
    }
    for (int i : c.folk) {
        const Person& p = P[(size_t)i];
        mood += p.mood;
        money += X[(size_t)i].money;
        if (p.flags & PF_SICK) c.sick++;
        if (p.home < 0) c.homeless++;
        if (!p.adult()) {
            c.kids++;
            continue;
        }
        c.adults++;
        if (p.job) {
            c.jobs[p.job]++;
            if (p.army < 0) c.pow[p.job] += workOf(i, (Job)p.job);
        } else if (!(p.flags & PF_OLD))
            c.jobless++;
        if (p.job == (u8)Job::Soldier) c.soldiers++;
    }
    const f32 n = (f32)tmax(1, c.pop);
    c.joy = (f32)mood / n / 2.55f;
    c.wealth = lerp(c.wealth, (f32)money / n * .02f + c.gold / n * .1f, .2f);
    c.crowd = n / (f32)tmax(1, c.beds);
    c.peak = tmax(c.peak, c.pop);
    static const f32 AK[4] = {2.5f, 3.f, 4.f, 6.f};
    if (c.level >= 9) {
        const f32 k = AK[c.level - 9];
        static const Job J[7] = {Job::Farmer, Job::Crafter, Job::Builder, Job::Merchant, Job::Doctor, Job::Scholar, Job::Guard};
        for (int t = 0; t < 7; t++) c.pow[(int)J[t]] += c.dark > month() ? 0.f : (f32)c.automa[t] * k * (.3f + .7f * c.flowOk[FL_ELEC]);
    }  // オートマは人の数人分働く
    auto svc = [&](Svc s, f32 cover) { c.svc[s] = lerp(c.svc[s], clamp(cover / n, 0.f, 1.f), .5f); };
    auto fc = [&](Fac f, Job j) {
        const f32 k = (f32)c.fac[f] * (f32)FAC_DEF[f].popPer;
        return j == Job::None ? k : k * clamp(c.pow[(int)j] / tmax(1.f, (f32)c.fac[f] * 2.f), .25f, 1.6f);
    };  // 建物の数と、そこで働く人の両方がいる
    svc(SV_FUN, fc(F_TAVERN, Job::Artist) + fc(F_PARK, Job::None) * .6f);
    svc(SV_FAITH, fc(F_TEMPLE, Job::Priest));
    svc(SV_HEALTH, fc(F_CLINIC, Job::Doctor));
    svc(SV_LEARN, fc(F_SCHOOL, Job::Scholar) * 1.4f);
    svc(SV_SHOP, fc(F_MARKET, Job::Merchant) * clamp(c.res[R_GOODS] / tmax(1.f, n * .2f), .2f, 1.f));
    svc(SV_SAFE, fc(F_TOWER, Job::Guard) * .8f + c.pow[(int)Job::Guard] * 60.f);
}

// ------------------------------------------------------------ 作る・食べる・使う
f32 Sim::pileOf(const City& c, int r) const {  // 工事のために外へ積んでおける材料。古い倉庫しかない街でも、次の建物を建てられるように
    if (r != R_WOOD && r != R_STONE && r != R_IRON && r != R_COPPER && r != R_GOODS && r != R_PARTS && r != R_MYTHRIL) return 0;
    const int s = buildStage(c);
    const Cost k = buildCost(s, facPeople(BT_FAC, F_HALL, s));
    const f32 v = r == R_WOOD
        ? k.wood
        : (r == R_STONE ? k.stone
                        : (r == R_IRON ? k.metal : (r == R_COPPER ? k.metal * .4f : (r == R_GOODS ? k.goods : (r == R_PARTS ? k.parts : k.rare)))));
    return v * (1.3f + (f32)c.pop * .0015f);
}
f32 Sim::farmFeed(const Building& q, int lv) const {  // 農場 1 軒が養う人数。街の知恵が進むと、古い農場でも少し多く取れる
    const f32 a = (f32)FARM_FEED[q.stage];
    return q.lv() >= 9 || lv >= 9 ? a : tmax(a, (a + (f32)FARM_FEED[STAGE0[lv]]) * .5f);
}
f32 Sim::storeGoal(const City& c, int r) const {  // ふだん集めておく量。Lv5 までは上限まで、Lv6 からは 6 割
    f32 cap = 30;
    for (int b : c.bld)
        if (B[(size_t)b].type == BT_FAC && B[(size_t)b].kind == F_STORE && B[(size_t)b].store >= 0) cap += (f32)S[(size_t)B[(size_t)b].store].cap;
    const int lv = c.level;
    const f32 months = (f32)STORE_CAP[lv] / (f32)STORE_FOLK[lv];
    cap = tmin(cap, tmax(30.f, (f32)c.pop * months));
    const bool worry = c.siegeBy >= 0 || (c.nation >= 0 && N[(size_t)c.nation].threat > 1.2f);
    if (lv >= 6 && !worry) cap *= .6f;
    return r < FOODS ? cap : tmax(cap * RES_SHARE[lv >= 6][r], pileOf(c, r));
}

void Sim::cityMake(int ci) {
    City& c = C[(size_t)ci];
    Nation& n = N[(size_t)c.nation];
    const int lv = c.level, m = moy();
    const f32 mech = MECH[lv], pop0 = (f32)tmax(1, c.pop), short_ = rule(RU_SHORT) == 2 ? 0.f : (rule(RU_SHORT) == 1 ? .5f : 1.f),
              elec = lv >= 6 ? 1.f - .5f * short_ * (1.f - c.flowOk[FL_ELEC]) : 1.f;
    std::fill(std::begin(c.made), std::end(c.made), 0.f);
    auto put = [&](int r, f32 v) {
        c.res[r] += v;
        c.made[r] += v;
    };
    auto pw = [&](Job j) { return c.pow[(int)j]; };
    const bool fixed = ruleW[RU_SEASON] != 0;
    const int ss = season();
    // 畑と農園
    f32 feed = 0, lite = 0;
    int farms = 0;
    for (int b : c.bld) {
        const Building& q = B[(size_t)b];
        if (q.type != BT_FAC || q.kind != F_FARM || !q.done) continue;
        farms++;
        const f32 f = farmFeed(q, lv) * (.5f + .5f * (f32)q.hp / (f32)q.hpMax);
        if (q.lv() >= 9)
            lite += f;
        else
            feed += f;
    }
    if (farms) {
        const f32 staff = clamp(pw(Job::Farmer) / (6.f * (f32)farms), 0.f, 1.15f),
                  good = AGE_DEF[(int)age].farm * (1.f + .12f * n.fx[FX_FARM]) * (1.f + tmin(2.f, n.wfx[WX_FOOD] * .1f));
        const f32 soil = clamp((f32)c.soil.size() / (32.f * (f32)farms), .15f, 1.f);
        const f32 share = fixed ? (ss == 3 ? .02f : (ss == 2 ? .1f : .085f)) : HARVEST[m];
        put(R_GRAIN, (feed * 12.f * share * soil * good + lite * tmax(.8f, good) * elec) * staff);
    }
    const f32 gs = fixed ? (ss == 3 ? .4f : 1.1f) : GATHER[m], fs = fixed ? (ss == 3 ? .75f : 1.f) : FISHING[m];
    // 畑の仕事がない冬は、農家の人も海や森へ出る
    const f32 spare = lv <= 5 && farms && (fixed ? ss == 3 : HARVEST[m] <= 0) ? pw(Job::Farmer) * .85f : 0.f,
              eF = c.shore.empty() ? 0.f : spare * .5f, eG = (spare - eF) * .6f, eH = spare - eF - eG;
    if (pw(Job::Gatherer) + eG > 0)
        put(R_FRUIT,
            (pw(Job::Gatherer) + eG) * 3.3f * gs
                * clamp(((f32)c.bush.size() * .5f + (f32)c.trees.size() * .03f + 4.f) / tmax(1.f, (f32)c.jobs[(int)Job::Gatherer] + eG), .2f, 1.f));
    if (pw(Job::Hunter) + eH > 0)
        put(R_MEAT, (pw(Job::Hunter) + eH) * 3.3f * clamp((f32)c.game / tmax(1.f, ((f32)c.jobs[(int)Job::Hunter] + eH) * 2.f), .4f, 1.f));
    if (pw(Job::Fisher) + eF > 0)
        put(R_FISH,
            (pw(Job::Fisher) + eF) * 3.4f * fs * tmin(4.f, .8f + .2f * mech) * (1.f + .25f * n.fx[FX_FISH]) * (c.fac[F_DOCK] ? 1.25f : 1.f)
                * (c.shore.empty() ? .1f : 1.f));
    if (lv >= 10) {
        f32 own = 0;
        for (int b : c.bld)
            if (B[(size_t)b].type == BT_HOUSE && B[(size_t)b].lv() == 10) own += (f32)B[(size_t)b].folk;
        put(R_FRUIT, own * .3f);
    }  // 空中庭園ビルは食料の 3 割を自分で作る
    // 木と石と鉱石。掘りつくしても、Lv6 の深い鉱山、Lv9 の自動の鉱山、Lv11 の地底が助ける
    if (pw(Job::Lumber) > 0)
        put(R_WOOD,
            pw(Job::Lumber) * 4.2f * mech * (1.f + .5f * n.fx[FX_WOOD])
                * clamp((f32)c.trees.size() / tmax(1.f, (f32)c.jobs[(int)Job::Lumber] * 4.f), lv >= 7 ? .8f : .25f, 1.f) * elec);
    if (pw(Job::Miner) > 0) {
        static const u8 RR[8] = {R_STONE, R_COPPER, R_IRON, R_COAL, R_GOLD, R_GEM, R_MYTHRIL, R_URANIUM};
        constexpr f32 BASE[8] = {.6f, .18f, .25f, .25f, .02f, .02f, .02f, .02f}, HARDK[8] = {1, .8f, .75f, 1.1f, .12f, .10f, .09f, .09f};
        constexpr u8 FROM[8] = {1, 2, 3, 3, 2, 3, 8, 8};
        const f32 deep = c.fac[F_MINE] ? (lv >= 11 ? 1.f : (lv >= 9 ? .8f : (lv >= 6 ? .55f : .15f))) : 0.f;
        f32 wt[8], sum = 0;
        for (int k = 0; k < 8; k++) {
            const f32 have = c.oreN[k] ? tmin(1.f, .5f + (f32)c.oreN[k] * .05f) : 0.f, goal = tmax(1.f, storeGoal(c, RR[k]));
            wt[k] = lv < FROM[k] ? 0.f
                                 : tmax(have, tmax(BASE[k], deep)) * (.08f + tmax(0.f, 1.15f - c.res[RR[k]] / goal))
                    * (k == 0 ? 1.2f : (k == 2 || k == 3 ? 1.f : .5f));
            sum += wt[k];
        }
        const f32 tot = pw(Job::Miner) * 3.6f * mech * (1.f + .5f * n.fx[FX_MINE]) * elec * (rule(RU_RES) == 0 ? .7f : 1.f)
            * (1.f + tmin(1.5f, n.wfx[WX_RES] * .1f));
        if (sum > 0)
            for (int k = 0; k < 8; k++)
                if (wt[k] > 0) {
                    const f32 rich = c.oreN[k] ? 1.f : tmax(BASE[k], deep);
                    put(RR[k], tot * wt[k] / sum * HARDK[k] * (k == 0 ? tmax(rich, .7f) : rich));
                }
    }
    // 材料から物を作る
    auto craft = [&](int out, f32 amt, int in, f32 per) {
        if (amt <= 0) return;
        if (in >= 0) {
            amt = tmin(amt, c.res[in] / per);
            c.res[in] -= amt * per;
            c.used[in] += amt * per;
        }
        put(out, amt);
    };
    std::fill(std::begin(c.used), std::end(c.used), 0.f);
    const f32 ck = mech * (1.f + .5f * n.fx[FX_CRAFT]) * elec * (1.f + tmin(2.f, n.wfx[WX_MAKE] * .1f)),
              room = tmax(0.f, storeGoal(c, R_GOODS) * 1.3f - c.res[R_GOODS]);
    craft(R_GOODS, tmin(room, pw(Job::Crafter) * 2.6f * ck), lv >= 6 ? R_IRON : R_WOOD, lv >= 6 ? .12f : .2f);
    craft(R_TOOLS, tmin(tmax(0.f, storeGoal(c, R_TOOLS) * 1.2f - c.res[R_TOOLS]), pw(Job::Smith) * 1.6f * ck),
        lv >= 4 ? R_IRON : (lv >= 3 ? R_COPPER : R_STONE), .25f);
    craft(R_MEDICINE, tmin(tmax(0.f, storeGoal(c, R_MEDICINE) * 1.2f - c.res[R_MEDICINE]), pw(Job::Doctor) * .6f * mech), -1, 0);
    if (c.food() > pop0 * 1.5f) craft(R_ALE, tmin(tmax(0.f, storeGoal(c, R_ALE) - c.res[R_ALE]), pw(Job::Artist) * .8f), R_GRAIN, .6f);
    if (lv >= 8)
        craft(R_PARTS, tmin(tmax(0.f, storeGoal(c, R_PARTS) * 1.3f - c.res[R_PARTS]), (pw(Job::Engineer) + pw(Job::Crafter) * .2f) * .35f * ck),
            R_IRON, .5f);
    if (lv >= 9 && c.fac[F_WORKSHOP] && rule(RU_AUTOMA) == 0 && automaN < 10000) {  // オートマを組み立てる
        static const f32 WANT[4] = {.10f, .18f, .26f, .36f}, TW[7] = {.16f, .22f, .14f, .18f, .08f, .12f, .10f};
        int have = 0;
        for (u16 q : c.automa) have += q;
        int make = tmin(1 + c.fac[F_WORKSHOP] * (lv - 8), (int)(c.res[R_PARTS] / 2.f));
        make = tmin(make, (int)(pop0 * WANT[lv - 9]) - have);
        if (make > 0) {
            if (!have) {
                bool first = true;
                for (int k : n.cities)
                    for (u16 q : C[(size_t)k].automa)
                        if (q) first = false;
                if (first) note(LK_AUTOMA, 4, {(f32)c.cx, (f32)c.cy}, c.nation, -1, ci);
            }
            for (int g = 0; g < make; g++) {
                int best = 0;
                f32 bs = 1e9f;
                for (int t = 0; t < 7; t++) {
                    const f32 s = (f32)c.automa[t] / TW[t];
                    if (s < bs) {
                        bs = s;
                        best = t;
                    }
                }
                c.automa[best]++;
            }
            c.res[R_PARTS] -= (f32)make * 2;
            automaN += make;
        } else if (rule(RU_ARMY, c.nation, c.race) != 2 && c.automa[7] < c.pop / 1500 && c.res[R_PARTS] > 60) {
            c.automa[7]++;
            c.res[R_PARTS] -= 60;
        }
    }
    // 暮らしで使う
    const f32* use = useOf(lv);
    for (int r = FOODS; r < RES; r++)
        if (use[r] > 0) {
            const f32 v = tmin(c.res[r] * .5f, use[r] * pop0);
            c.res[r] -= v;
            c.used[r] += v;
        }  // 少ないときは節約し、使い切らない
    const f32 inc = pw(Job::Merchant) * 2.2f * (.6f + .12f * mech) * GOV_DEF[(int)n.gov].trade * n.fxOf(FX_TRADE) + pop0 * .02f * (f32)lv
        + pw(Job::Clerk) * .5f * (f32)lv;
    c.gold += inc;
    // 食べる。次の収穫までもたないと分かったら、食べる量を 7 割にする
    int eaters = 0;
    for (int i : c.folk)
        if (P[(size_t)i].race != (u8)Race::Automa) eaters++;
    if (rule(RU_HUNGER, c.nation, c.race) == 2) eaters = 0;
    const f32 all = (f32)eaters, side = c.made[R_FRUIT] + c.made[R_MEAT] + c.made[R_FISH] + (lite > 0 ? c.made[R_GRAIN] : 0.f), gap = all - side;
    int toH = 0;
    if (!fixed)
        while (toH < YM && HARVEST[(m + 1 + toH) % YM] <= 0) toH++;
    const bool poor = eaters && gap > 0 && c.food() < gap * (f32)(toH + 1) * .9f && c.food() < all * 2.5f;
    c.eat = poor ? .7f : 1.f;
    const f32 need = all * c.eat, got = tmin(need, c.food());
    c.fed = need > 0 ? got / need : 1.f;
    f32 left = got;
    for (int r : {R_FRUIT, R_FISH, R_MEAT, R_GRAIN}) {
        const f32 v = tmin(left, c.res[r]);
        c.res[r] -= v;
        c.used[r] += v;
        left -= v;
    }
    c.foodMonths = eaters ? c.food() / all : 99.f;
    if (c.fed < .75f && c.pop >= 20) {
        if (++c.famine == 4) note(LK_FAMINE, c.pop > 300 ? 3 : 2, {(f32)c.cx, (f32)c.cy}, c.nation, -1, ci);
    } else if (c.famine > 0)
        c.famine--;
}

void Sim::cityStore(int ci) {  // 傷む分を引き、入りきらない分を捨て、倉庫 1 つずつに同じ割合で分ける
    City& c = C[(size_t)ci];
    f32 cap = 0;
    std::vector<i32> st;
    for (int b : c.bld)
        if (B[(size_t)b].store >= 0 && B[(size_t)b].kind == F_STORE) {
            st.push_back(B[(size_t)b].store);
            cap += (f32)S[(size_t)st.back()].cap;
        }
    const f32 rot = 1.f - STORE_ROT[c.level] * (c.level >= 7 && c.flowOk[FL_ELEC] < .5f ? 3.f : 1.f), base = 30.f + (f32)c.pop * .3f;
    for (int r = 0; r < FOODS; r++) c.res[r] *= rot;
    const f32 fd = c.food(), fc = cap + base;
    if (fd > fc)
        for (int r = 0; r < FOODS; r++) c.res[r] *= fc / fd;
    for (int r = FOODS; r < RES; r++) c.res[r] = clamp(c.res[r], 0.f, tmax((cap + base) * RES_SHARE[c.level >= 6][r], pileOf(c, r) * 1.3f) + 2.f);
    if (st.empty()) return;
    const f32 in = cap / (cap + base);
    for (int s : st) {
        Store& q = S[(size_t)s];
        const f32 k = in * (f32)q.cap / cap;
        for (int r = 0; r < RES; r++) q.amt[r] = (u32)tmin(c.res[r] * k, (f32)q.cap * (r < FOODS ? 1.f : RES_SHARE[c.level >= 6][r]));
    }
}

void Sim::cityFlow(int ci) {  // 水・電気・ガス: 作る → 使う → 余りをためる。足りなければ、たくわえから出す
    City& c = C[(size_t)ci];
    Nation& n = N[(size_t)c.nation];
    f32 use[FLOWS] = {}, in[FLOWS] = {}, cap[FLOWS] = {};
    const int lv = c.level, ss = season();
    static const Fac F[FLOWS] = {F_WATER, F_BATTERY, F_GAS};
    const f32 wk = AGE_DEF[(int)age].rain;
    const bool dark = c.dark > month();  // dark: 電気止め爆弾のせいで、作る所もためた所も動かない
    int housed = 0;
    for (int b : c.bld) {
        const Building& q = B[(size_t)b];
        if (!q.done) continue;
        const f32 h = (f32)q.hp / (f32)q.hpMax < .3f ? .5f : 1.f;
        const int l = q.lv();
        if (q.type == BT_HOUSE) {
            housed += q.folk;
            use[0] += (f32)q.folk * waterUse(q.stage);
            use[1] += (f32)q.folk * elecUse(q.stage);
            use[2] += (f32)q.folk * gasUse(q.stage);
        } else if (q.type == BT_FAC) {
            if (q.kind == F_POWER && dark) {
            } else if (q.kind == F_POWER) {
                f32 o = POWER_OUT[l];
                if (l == 6 && q.stage < 10) o = 0;
                if (l == 6 || l == 7) {
                    const f32 k = tmin(1.f, c.res[R_COAL] / 90.f);
                    c.res[R_COAL] -= 90.f * k;
                    o *= k > .3f ? k : .3f;
                }
                in[1] += o * h * (1.f + tmin(2.f, n.wfx[WX_ELEC] * .15f));
            } else if (q.kind == F_GAS && q.stage >= 9) {
                f32 o = GAS_OUT[l];
                if (l == 6) {
                    const f32 k = tmin(1.f, c.res[R_COAL] / 40.f);
                    c.res[R_COAL] -= 40.f * k;
                    o *= k > .3f ? k : .3f;
                }
                in[2] += o * h;
            } else if (q.kind == F_WATER)
                in[0] += (f32)STORE_FOLK[l] * waterUse(STAGE0[l + 1] - 1) * 1.3f * h * clamp(wk, .7f, 1.2f);
            if (l >= 6 && q.stage >= 10) use[1] += 40.f + 30.f * (f32)(l - 6);
            for (int f = 0; f < FLOWS; f++)
                if (q.kind == F[f] && q.store >= 0) cap[f] += (f32)S[(size_t)q.store].cap;
        }
    }
    use[0] += (f32)(c.pop - housed);
    use[1] += c.level >= 7 ? c.food() * .01f : 0.f;
    for (int t = 0; t < 8; t++) use[1] += (f32)c.automa[t] * (t == 7 ? 200.f : 5.f);
    use[2] *= ss == 3 ? 2.f : (ss == 1 ? .5f : .75f);
    if (lv <= 5) in[0] += (f32)c.pop * (1.05f + (c.shore.empty() ? 0.f : .3f)) * clamp(wk, .75f, 1.3f);  // 井戸と川
    static const f32 LOSS[2] = {.001f, .01f};
    const int weak = rule(RU_SHORT);
    for (int f = 0; f < FLOWS; f++) {
        const f32 months = lv >= 6 ? .6f : 1.f;
        const f32 goal = tmin(cap[f], cap[f] * months), give = dark && f == FL_ELEC ? 0.f : tmin(use[f], in[f] + c.flow[f]);
        c.flowIn[f] = in[f];
        c.flowOut[f] = use[f];
        f32 ok = use[f] > .5f ? give / use[f] : 1.f;
        if (weak == 1) ok = .5f + .5f * ok;
        if (weak == 2) ok = 1;
        if (dark && f == FL_ELEC && use[f] > .5f) ok = 0;
        const f32 was = c.flowOk[f];
        c.flowOk[f] = ok;
        f32 left = c.flow[f] + in[f] - give;
        const f32 top = tmax(c.flow[f] < goal ? goal : c.flow[f], goal);
        left = tmin(left, tmin(cap[f] + 20.f, top + 20.f));
        c.flow[f] = tmax(0.f, left * (1.f - (f == 1 && lv >= 9 ? .002f : LOSS[f == 1])));
        if (ok < .5f && was >= .5f && c.pop >= 60) note(LK_SHORT, c.pop > 1500 ? 3 : 2, {(f32)c.cx, (f32)c.cy}, c.nation, -1, ci, -1, -1, f);
        if (cap[f] > 0)
            for (int b : c.bld) {
                const Building& q = B[(size_t)b];
                if (q.type == BT_FAC && q.kind == F[f] && q.store >= 0)
                    S[(size_t)q.store].amt[0] = (u32)(c.flow[f] * (f32)S[(size_t)q.store].cap / cap[f]);
            }
    }
}

// ------------------------------------------------------------ 仕事を分ける
void Sim::cityJobs(int ci) {
    City& c = C[(size_t)ci];
    Nation& n = N[(size_t)c.nation];
    const StratDef& st = STRAT_DEF[(int)n.strat];
    const int lv = c.level;
    const f32 P0 = (f32)c.pop, A0 = (f32)c.adults, mech = MECH[lv];
    int left = c.adults;
    std::fill(std::begin(c.want), std::end(c.want), 0);
    auto want = [&](Job j, f32 v) {
        int k = clamp((int)(v + .5f), 0, left);
        c.want[(int)j] += k;
        left -= k;
    };
    auto seats = [&](Fac f) { return (f32)(c.fac[f] * FAC_DEF[f].jobs); };
    auto lack = [&](int r) { return clamp(1.25f - c.res[r] / tmax(1.f, storeGoal(c, r)), .08f, 1.25f); };
    want(Job::Clerk, tmin(1.f + P0 / 160.f, seats(F_HALL) + seats(F_BANK) + P0 / 400.f));
    if (rule(RU_BUILD, c.nation, c.race) != 2) {
        int bw = 0;
        for (int b : c.bld)
            if (B[(size_t)b].work) bw += workers(B[(size_t)b]);
        want(Job::Builder, tmin(A0 * (lv >= 6 ? .14f : .20f), 1.f + (f32)bw));
    }
    // 木と石: 食べ物が苦しいときも、少しは集め続ける。止めると畑も倉庫も新しくできない
    const f32 woodN = (P0 * useOf(lv)[R_WOOD] + storeGoal(c, R_WOOD) * .10f) * lack(R_WOOD) * 1.15f / (4.2f * mech) + .5f;
    f32 mineN = 0;
    {
        f32 u = 0, l = 0;
        int k = 0;
        for (int r : {R_STONE, R_COPPER, R_IRON, R_COAL}) {
            if (lv < 3 && r != R_STONE) continue;
            u += P0 * useOf(lv)[r];
            l += lack(r) * (storeGoal(c, r) * .10f + P0 * useOf(lv)[r]);
            k++;
        }
        if (k) mineN = tmin(A0 * .16f, (l + u * .2f) / (3.2f * mech) + .5f);
    }
    const f32 wood0 = tmin(woodN, A0 * .08f), mine0 = tmin(mineN, A0 * (lv >= 3 ? .09f : .04f));
    want(Job::Lumber, wood0);
    want(Job::Miner, mine0);
    // 食べ物: 足りない分から順に人を送る
    const f32 full = storeGoal(c, 0), rich = c.food() / tmax(1.f, full);
    f32 foodN = P0 * (rich < .3f ? 1.45f : (rich < .7f ? 1.2f : (rich < 1.f ? 1.03f : .75f)));
    f32 farmIn = 0;
    int farms = 0;
    for (int b : c.bld) {
        const Building& q = B[(size_t)b];
        if (q.type == BT_FAC && q.kind == F_FARM && q.done) {
            farmIn += farmFeed(q, lv);
            farms++;
        }
    }
    if (farms) {
        const f32 k = tmin(1.f, foodN * .95f / farmIn);
        want(Job::Farmer, 6.f * (f32)farms * tmax(k, .35f));
        foodN -= farmIn * tmax(k, .35f) * .92f;
    }
    if (foodN > 0) {
        const f32 fish = c.shore.empty()
            ? 0.f
            : tmin(foodN * .55f / (3.4f * tmin(4.f, .8f + .2f * mech)), 2.f + seats(F_DOCK) * 1.6f + (f32)c.shore.size() * .15f);
        want(Job::Fisher, fish);
        foodN -= fish * 3.4f * tmin(4.f, .8f + .2f * mech);
        const f32 hunt = lv <= 5 ? tmin(tmax(0.f, foodN) * .4f / 3.3f, 1.f + (f32)c.game * .5f) : 0.f;
        want(Job::Hunter, hunt);
        foodN -= hunt * 3.f;
        if (foodN > 0) want(Job::Gatherer, tmin(foodN / 3.f, (f32)c.bush.size() * .5f + (f32)c.trees.size() * .03f + 4.f));
    }
    const bool danger = c.siegeBy >= 0 || n.threat > 1.2f;
    const int army = rule(RU_ARMY, c.nation, c.race);
    want(Job::Lumber, woodN - wood0);
    want(Job::Miner, mineN - mine0);
    if (army != 2) want(Job::Soldier, A0 * n.draft * st.army * GOV_DEF[(int)n.gov].army * (army == 1 ? .4f : 1.f) * (danger ? 1.6f : 1.f));
    want(Job::Guard, A0 * .015f + (f32)c.fac[F_TOWER] * .8f);
    want(Job::Scholar, tmin(seats(F_SCHOOL) + 1.f, A0 * .12f * st.lore));
    if (rule(RU_FAITH) == 0) want(Job::Priest, tmin(seats(F_TEMPLE), A0 * .04f * st.faith));
    want(Job::Doctor, tmin(seats(F_CLINIC), A0 * .04f + (f32)c.sick * .15f));
    want(Job::Merchant, tmin(seats(F_MARKET) + seats(F_STATION), A0 * .09f * st.econ));
    want(Job::Artist, tmin(seats(F_TAVERN), A0 * .04f));
    want(Job::Engineer, tmin(seats(F_POWER) + (lv >= 8 ? P0 * .02f : 0.f), A0 * .10f));
    if (c.fac[F_WORKSHOP]) {
        want(Job::Smith, tmin(seats(F_WORKSHOP) * .3f, 1.f + (f32)c.soldiers * .05f + P0 * .004f));
        want(Job::Crafter, tmin(seats(F_WORKSHOP) * (lv >= 6 ? 2.5f : 1.f), P0 * (useOf(lv)[R_GOODS] + .03f) * lack(R_GOODS) / (2.f * mech) + 1.f));
    }
    if (left > 0) {
        const f32 r = (f32)left;
        if (c.fac[F_WORKSHOP]) want(Job::Crafter, r * .25f);
        if (c.fac[F_MARKET]) want(Job::Merchant, r * .2f);
        if (c.fac[F_SCHOOL]) want(Job::Scholar, r * .15f);
        want(Job::Miner, r * .1f);
        want(Job::Lumber, r * .06f);
        if (lv >= 4) want(Job::Clerk, r * .15f);
    }  // 手が空いた人は、街を豊かにする仕事へ
    std::vector<i32> idle;
    for (int i : c.folk) {
        const Person& p = P[(size_t)i];
        if (!p.adult() || p.army >= 0 || (p.flags & PF_OLD && !p.job)) continue;
        if (!p.job) {
            idle.push_back(i);
            continue;
        }
        if (c.jobs[p.job] > c.want[p.job] + 1 + c.want[p.job] / 8 && rng.chance(.35f) && p.act != (u8)Act::Fight && p.act != (u8)Act::Trade) {
            c.jobs[p.job]--;
            dropWork(i);
            idle.push_back(i);
        }
    }
    std::vector<i32> open[JOBS];
    if (!idle.empty())
        for (int b : c.bld) {
            const Building& q = B[(size_t)b];
            if (q.type == BT_FAC && q.done && FAC_DEF[q.kind].jobs) open[(int)FAC_DEF[q.kind].job].push_back(b);
        }
    for (int i : idle) {
        Person& p = P[(size_t)i];
        const PersonX& x = X[(size_t)i];
        int best = 0;
        f32 bs = 0;
        for (int j = 1; j < JOBS; j++) {
            const int gap = c.want[j] - c.jobs[j];
            if (gap <= 0) continue;
            const JobDef& d = JOB_DEF[j];
            f32 s = 10.f + (f32)x.skill[d.skill] * .5f + (f32)x.stat[d.stat] * 1.2f + tmin((f32)gap, 8.f) * 2.5f
                + (f32)gap / (f32)(1 + c.want[j]) * 20.f + rng.f() * 6.f;
            if (j == (int)Job::Soldier) s += (f32)axisOf(i, X_AGGR) * .25f - (ageY(p) > raceDef(p.race).life * .6f ? 30.f : 0.f);
            if (j == (int)Job::Scholar) s += (f32)axisOf(i, X_CURI) * .2f;
            if (j == (int)Job::Merchant || j == (int)Job::Artist) s += (f32)axisOf(i, X_SOCI) * .15f;
            if (j == (int)Job::Priest) s += (mul(i, M_FAITH) - 1.f) * 60.f;
            if (s > bs) {
                bs = s;
                best = j;
            }
        }
        if (!best) continue;
        p.job = (u8)best;
        c.jobs[best]++;
        c.jobless = tmax(0, c.jobless - 1);
        auto& v = open[best];
        int wb = -1, ws = 1 << 30;
        for (int g = 0; g < 4 && !v.empty(); g++) {
            const int b = v[rng.below((u32)v.size())];
            if (B[(size_t)b].staff < ws) {
                ws = B[(size_t)b].staff;
                wb = b;
            }
        }
        if (wb >= 0) {
            p.work = wb;
            B[(size_t)wb].staff++;
        }
        refreshLook(i);
    }
}

// ------------------------------------------------------------ 住まい
void Sim::cityHome(int ci) {
    City& c = C[(size_t)ci];
    std::vector<i32> open;
    int spare = 0;
    for (int b : c.bld) {
        const Building& q = B[(size_t)b];
        if (q.type == BT_HOUSE && q.done && q.work != WK_FLOOR && q.folk < q.cap) {
            open.push_back(b);
            spare += q.cap - q.folk;
        }
    }
    if (open.empty()) return;
    auto room = [&](int b) { return b >= 0 && B[(size_t)b].city == ci && B[(size_t)b].type == BT_HOUSE && B[(size_t)b].folk < B[(size_t)b].cap; };
    std::vector<i32> f;
    if (c.homeless) f = c.folk;
    for (int i : f) {
        const Person& p = P[(size_t)i];
        if (p.home >= 0 || open.empty()) continue;
        const PersonX& x = X[(size_t)i];
        int b = -1;
        const int s = byUid(x.spouse), m = byUid(x.mother);
        if (s >= 0 && P[(size_t)s].city == ci && room(P[(size_t)s].home))
            b = P[(size_t)s].home;
        else if (!p.adult() && m >= 0 && P[(size_t)m].city == ci && room(P[(size_t)m].home))
            b = P[(size_t)m].home;
        else {
            const size_t k = rng.below((u32)open.size());
            b = open[k];
            if (!room(b)) {
                open[k] = open.back();
                open.pop_back();
                continue;
            }
        }
        moveIn(i, b);
        spare--;
        if (P[(size_t)i].at >= 0 && P[(size_t)i].at == c.hall) goIn(i, b);
    }
    // 新しい高い建物へ、近くの古い家から家族ごと移っていく。空いた古い家は片づける
    if (spare < 8 || c.level < 6) return;
    int top = -1;
    for (int b : open)
        if (room(b) && (top < 0 || B[(size_t)b].stage > B[(size_t)top].stage)) top = b;
    if (top < 0) return;
    const int ts = B[(size_t)top].stage;
    int moves = tmin((int)B[(size_t)top].cap - B[(size_t)top].folk, 6 + c.pop / 25), low = -1;
    f32 bd = 1e18f;
    for (int g = 0; g < 4 && moves > 0; g++) {
        low = -1;
        bd = 1e18f;
        for (int b : c.bld) {
            const Building& q = B[(size_t)b];
            if (q.type != BT_HOUSE || !q.done || !q.folk || q.stage + 3 > ts || q.work) continue;
            const f32 d = (f32)q.stage * 90.f + std::sqrt(dist2(q.mid(), B[(size_t)top].mid()));
            if (d < bd) {
                bd = d;
                low = b;
            }
        }
        if (low < 0) break;
        if (h01(hash32(B[(size_t)low].uid)) < .12f) break;  // 低い家が好きな人は残る
        std::vector<i32> who;
        for (int i : c.folk)
            if (P[(size_t)i].home == low) who.push_back(i);
        if ((int)who.size() > moves + 4) break;
        for (int i : who) {
            if (B[(size_t)top].folk >= B[(size_t)top].cap) break;
            moveIn(i, top);
            if (P[(size_t)i].at == low) goIn(i, top);
            moves--;
        }
    }
}

// ------------------------------------------------------------ 計画: 何を建てるか
f32 Sim::facNeed(const City& c, int k) const {  // その施設が何軒いるか
    const FacDef& d = FAC_DEF[k];
    const int st = stageOf(c.level, c.step), lv = c.level;
    const f32 P0 = (f32)c.pop, two = lv >= 6 ? 2.f : 1.f;
    if (st < d.minStage) return 0;
    switch (k) {
        case F_HALL: return 1;
        case F_STORE:
        case F_WATER: return P0 < 8 ? 0.f : tmax(P0 > 120 ? two : 1.f, std::ceil(P0 / (f32)STORE_FOLK[lv]));
        case F_BATTERY: return st < 10 || P0 < 60 ? 0.f : tmax(P0 > 400 ? two : 1.f, std::ceil(P0 / (f32)STORE_FOLK[lv]));
        case F_GAS: return P0 < 60 ? 0.f : tmax(1.f, std::ceil(tmax(P0 / (f32)STORE_FOLK[lv], P0 * 4.f / tmax(1.f, GAS_OUT[lv]))));
        case F_POWER: return P0 < 60 ? 0.f : tmax(1.f, std::ceil(tmax(c.flowOut[FL_ELEC], P0 * elecUse(st)) * 1.25f / tmax(1.f, POWER_OUT[lv])));
        case F_FARM: {
            if (P0 < 12) return 0;
            const f32 self = lv <= 2 ? .75f : (lv <= 5 ? 1.10f : 1.25f);
            f32 own = 0;
            int n = 0;
            for (int b : c.bld) {
                const Building& q = B[(size_t)b];
                if (q.type != BT_FAC || q.kind != F_FARM) continue;
                own += farmFeed(q, lv);
                n++;
            }
            return P0 * self <= own ? (f32)n : (f32)n + std::ceil((P0 * self - own) / (f32)FARM_FEED[st]);
        }  // 今ある畑で足りない分だけふやす
        case F_DOCK: return c.shore.size() < 6 ? 0.f : tmin((f32)d.maxN, std::ceil(P0 / 260.f));
        case F_TEMPLE:
            if (rule(RU_FAITH) != 0) return 0;
            break;
        case F_BARRACKS:
            if (rule(RU_ARMY, c.nation, c.race) == 2) return 0;
            break;
        default: break;
    }
    if (!d.popPer) return 0;
    return P0 < (f32)d.popPer * .22f ? 0.f : tmin((f32)d.maxN, std::ceil(P0 / (f32)d.popPer - .2f));
}

void Sim::cityPlan(int ci) {
    City& c = C[(size_t)ci];
    Nation& n = N[(size_t)c.nation];
    c.plan = PL_REST;
    c.planA = 0;
    if (c.siegeBy >= 0) {
        c.plan = PL_SIEGE;
        return;
    }
    if (rule(RU_BUILD, c.nation, c.race) != 0) {
        c.plan = PL_FIX;
        return;
    }
    int sites = 0, newBeds = 0, shut = 0, pend[FACS] = {}, have[FACS] = {};
    for (int b : c.bld) {
        const Building& q = B[(size_t)b];
        if (q.type == BT_FAC) {
            have[q.kind]++;
            if (!q.done) pend[q.kind]++;
        }
        if (!q.work) continue;
        sites++;
        if (q.type == BT_HOUSE && (q.work == WK_NEW || q.work == WK_REBUILD)) {
            newBeds += STAGE_DEF[q.next ? q.next : q.stage].cap;
            if (q.work == WK_REBUILD) shut += q.cap;
        }
    }
    c.sites = sites;
    const int lim = tmin(26, 2 + c.pop / 45);
    if (sites >= lim) {
        c.plan = PL_WORK;
        c.planA = sites;
        return;
    }
    const StratDef& st = STRAT_DEF[(int)n.strat];
    const int bs = buildStage(c), era = eraOf(bs);
    struct Pj {
        f32 s;
        u8 type, kind, stage;
        i32 up;
        u8 work;
        Cost k;
    };
    std::vector<Pj> v;
    // 家: 空き部屋が 1 割を切ったら建てる
    const int beds = tmax(1, c.beds), need = (int)((f32)c.pop * 1.12f) + 2 - c.beds - newBeds;
    const f32 vac = 1.f - (f32)c.pop / (f32)beds;
    if (need > 0) {
        int s = houseStage(c, need);
        if (vac > .3f) s = tmin(s, STAGE0[6]);
        v.push_back({64.f + tmin((f32)need / (f32)tmax(8, c.pop) * 120.f, 40.f), BT_HOUSE, 0, (u8)s, -1, WK_NEW, buildCost(s, STAGE_DEF[s].cap)});
    }
    // 施設
    constexpr f32 W0[FACS] = {90, 58, 38, 46, 32, 30, 48, 28, 32, 72, 34, 32, 40, 26, 70, 18, 22, 30, 50, 52, 60};
    for (int k = 0; k < FACS; k++) {
        if (k == F_HALL ? c.hall >= 0 : pend[k] > c.pop / 1500) continue;
        const f32 want = facNeed(c, k);
        if ((f32)have[k] >= want) continue;
        f32 s = W0[k] * (have[k] ? .85f : 1.2f);
        if (k == F_BARRACKS || k == F_TOWER) s *= st.army * (n.threat > 1 ? 1.4f : .9f);
        if (k == F_MARKET || k == F_WORKSHOP || k == F_BANK) s *= st.econ;
        if (k == F_SCHOOL) s *= st.lore;
        if (k == F_TEMPLE) s *= st.faith;
        if (k == F_FARM && c.foodMonths < 2) s += 24;
        if (k == F_POWER && c.flowOk[FL_ELEC] < .9f) s += 40;
        if (k == F_WATER && c.flowOk[FL_WATER] < .9f) s += 40;
        if (k == F_GAS && c.flowOk[FL_GAS] < .9f) s += 40;
        const u8 fs = (u8)tmax<int>(bs, FAC_DEF[k].minStage);
        v.push_back({s, BT_FAC, (u8)k, fs, -1, WK_NEW, buildCost(fs, facPeople(BT_FAC, k, fs))});
    }
    // 天空都市核: 国に 5 個まで。1 つの街の 2 個目には 8,000 人、3 個目には 12,000 人
    if (c.level == 12 && (f32)c.pop >= cityNeed(STAGE0[12])) {
        int mine = 0;
        for (int b : c.bld)
            if (B[(size_t)b].type == BT_HOUSE && B[(size_t)b].stage >= STAGE0[12]) mine++;
        if (coresOf(c.nation) < 5 && (mine == 0 || c.pop >= 4000 * (mine + 1))) {
            const int s = stageOf(12, c.step);
            v.push_back({88, BT_HOUSE, 1, (u8)s, -1, WK_NEW, buildCost(s, STAGE_DEF[s].cap)});
        }
    }
    // 建て替え・増築・改修・施設の作り直し。1 年の枠の中で 1 棟ずつ
    const f32 traditional = n.culture >= 0 && cultures[(size_t)n.culture].kind == 0 ? .8f : 1.f;
    int hit = -1;
    f32 hs = -1;
    u8 hw = 0;
    int hto = 0;
    if (c.quota12 >= 1 || c.quotaR >= 1)
        for (int b : c.bld) {
            const Building& q = B[(size_t)b];
            if (!q.done || q.work || q.burning || q.type != BT_HOUSE || h01(hash32(q.uid ^ 0x77)) < .05f) continue;
            const int to = houseStage(c, q.folk), age0 = month() - q.born, renew0 = month() - q.fixed;
            if (q.stage >= to && q.hp >= q.hpMax) continue;
            const f32 near = 14.f / (6.f + std::sqrt(dist2(q.mid(), {(f32)c.cx, (f32)c.cy})));
            f32 s;
            u8 wk;
            const int tl = STAGE_DEF[to].lv;
            if (q.lv() < tl) {
                if (c.quota12 < 1 || vac < .02f) continue;
                const int nx = tmin(to, STAGE0[q.lv() + 1] + (tl > q.lv() + 1 ? stepsOf(q.lv() + 1) - 1 : 0));
                if (q.cap >= 120 && spareBeds(ci, b) < q.folk) continue;
                if ((f32)(shut + q.cap) > (f32)c.beds * .10f + 12.f) continue;
                wk = WK_REBUILD;
                s = 18.f + (f32)(to - q.stage) * 1.6f + near * 9.f + tmin(10.f, (f32)age0 / 120.f) + (f32)(q.hpMax - q.hp) * 10.f / (f32)q.hpMax;
                hto = nx;
                if (s * traditional > hs) {
                    hs = s * traditional;
                    hit = b;
                    hw = wk;
                    hto = nx;
                }
                continue;
            }
            const int nx = tmin(to, q.stage + 1);
            if (nx == q.stage || c.quotaR < 1 || renew0 < 24) continue;
            wk = STAGE_DEF[nx].floors > q.floors ? (STAGE_DEF[nx].lv == 6 ? WK_FLOOR : WK_REBUILD) : WK_RENEW;
            if (wk == WK_REBUILD && (c.quota12 < 1 || spareBeds(ci, b) < q.folk || (f32)(shut + q.cap) > (f32)c.beds * .10f + 12.f)) continue;
            if (wk == WK_FLOOR && c.quota12 < 1) continue;
            s = 14.f + near * 9.f + tmin(8.f, (f32)renew0 / 60.f);
            if (s > hs) {
                hs = s;
                hit = b;
                hw = wk;
                hto = nx;
            }
        }
    if (hit >= 0) {
        const Cost k = buildCost(hto, STAGE_DEF[hto].cap);
        v.push_back({34.f + hs * .5f, BT_HOUSE, 0, (u8)hto, hit, hw, hw == WK_REBUILD ? k * .8f : (hw == WK_FLOOR ? k * .22f : k * .12f)});
    }
    int fu = -1;
    f32 fs = 0;
    for (int b : c.bld) {
        const Building& q = B[(size_t)b];
        if (q.type != BT_FAC || !q.done || q.work || q.burning || eraOf(q.stage) >= era) continue;
        const bool store = q.store >= 0 || q.kind == F_POWER || q.kind == F_FARM || q.kind == F_HALL;
        const f32 s = 26.f + (f32)(era - eraOf(q.stage)) * 7.f + W0[q.kind] * .15f + (store ? 14.f : 0.f)
            + ((q.kind == F_FARM || q.kind == F_STORE) && c.foodMonths < 3 ? 26.f : 0.f) + h01(hash32(q.uid)) * 6.f;
        if (s > fs) {
            fs = s;
            fu = b;
        }
    }
    if (fu >= 0) {
        const Building& q = B[(size_t)fu];
        v.push_back({fs, BT_FAC, q.kind, (u8)bs, fu, WK_REBUILD, buildCost(bs, facPeople(BT_FAC, q.kind, bs)) * .7f});
    }
    // 世界遺産: 世界に 1 つずつ
    if (c.pop >= 110 && c.level >= 3 && month() % 6 == ci % 6 && c.wealth > .4f) {
        bool has[art::WONDERS] = {}, mine = false;
        for (auto& q : C)
            if (q.alive)
                for (int b : q.bld)
                    if (B[(size_t)b].type == BT_WONDER) {
                        has[B[(size_t)b].kind] = true;
                        if (B[(size_t)b].city == ci) mine = true;
                    }
        if (!mine || c.pop > 1200)
            for (int k = 0; k < art::WONDERS; k++)
                if (!has[k] && c.level >= WONDER_DEF[k].minLv) {
                    v.push_back({30.f + tmin(10.f, c.wealth) + (n.rank >= Rank::Great ? 12.f : 0.f), BT_WONDER, (u8)k, (u8)bs, -1, WK_NEW,
                        buildCost(bs, facPeople(BT_WONDER, k, bs))});
                    break;
                }
    }
    if (v.empty()) {
        if (sites) {
            c.plan = PL_WORK;
            c.planA = sites;
        }
        return;
    }
    std::stable_sort(v.begin(), v.end(), [](const Pj& a, const Pj& b) { return a.s > b.s; });
    int starts = 0, wait = -1;
    const int maxStart = 1 + c.pop / 600;
    auto takes = [&](const Cost& k) {
        return wait == R_WOOD
            ? k.wood
            : (wait == R_STONE
                      ? k.stone
                      : (wait == R_IRON ? k.metal : (wait == R_GOODS ? k.goods : (wait == R_PARTS ? k.parts : (wait == R_MYTHRIL ? k.rare : 0.f)))));
    };
    for (size_t k = 0; k < v.size() && k < 7 && starts < maxStart; k++) {
        Pj j = v[k];
        if (wait >= 0 && takes(j.k) > c.res[wait] * .25f && !(j.type == BT_HOUSE && j.up < 0 && c.homeless > c.pop / 6))
            continue;  // 大事な工事のためにためている材料は、少ししか使わない
        if (!payFor(ci, j.k)) {
            if (k == 0 && j.s > 60) wait = c.planA & 255;
            if (!starts && c.plan != PL_LACK) {
                c.plan = PL_LACK;
                c.planA = c.planA | (j.type << 8) | (j.kind << 12) | (j.stage << 20);
            }
            if (j.type == BT_HOUSE && j.up < 0 && !j.kind && j.stage > 1) {
                int s = j.stage;
                const int res = c.planA;
                while (s > 1 && s > j.stage - 5 && !payFor(ci, buildCost(s, STAGE_DEF[s].cap))) s--;
                int x, y;
                if (s < j.stage && s >= 1 && findLot(ci, 1, x, y, -1)) {
                    addBuilding(ci, BT_HOUSE, 0, (u8)s, x, y, false);
                    starts++;
                    c.plan = PL_HOUSE;
                    c.planA = s;
                } else
                    c.planA = res;
            }  // 材料が足りなければ、少し前の形の家にする
            continue;
        }
        if (j.up >= 0) {
            Building& q = B[(size_t)j.up];
            if (q.type == BT_HOUSE) {
                if (j.work == WK_RENEW)
                    c.quotaR -= 1;
                else
                    c.quota12 -= 1;
                if (j.work == WK_REBUILD && q.cap >= 120) moveOut(j.up);
            }
            q.left[0] = (u16)tmin(65535.f, j.k.wood);
            q.left[1] = (u16)tmin(65535.f, j.k.stone);
            q.left[2] = (u16)tmin(65535.f, j.k.metal);
            if (q.type == BT_FAC && j.work == WK_REBUILD) {
                startWork(j.up, WK_RENEW, j.stage);
                q.work = WK_FLOOR;
                q.need = (u16)tmax(16.f, (f32)STAGE_DEF[j.stage].months * 8.f);
                q.next = j.stage;
                q.work = WK_RENEW;
            } else
                startWork(j.up, j.work, j.stage);
            starts++;
            if (!k) {
                c.plan = j.work == WK_RENEW ? PL_RENEW : PL_REBUILD;
                c.planA = j.type << 8 | j.kind << 12 | j.stage << 20;
            }
            continue;
        }
        int x, y;
        const bool big = j.type == BT_WONDER || (j.type == BT_FAC && j.kind == F_HALL);
        if (!findLot(ci, big ? 2 : 1, x, y, j.type == BT_HOUSE ? -1 : (j.type == BT_WONDER ? 100 : j.kind))) {
            c.res[R_WOOD] += j.k.wood;
            c.res[R_STONE] += j.k.stone;
            c.res[R_IRON] += j.k.metal;
            c.res[R_GOODS] += j.k.goods;
            c.res[R_PARTS] += j.k.parts;
            c.res[R_MYTHRIL] += j.k.rare;
            if (j.type == BT_HOUSE) c.plan = PL_NOLOT;
            continue;
        }
        addBuilding(ci, j.type, j.type == BT_HOUSE ? 0 : j.kind, j.stage, x, y, false);
        starts++;
        const bool core = j.type == BT_HOUSE && STAGE_DEF[j.stage].lv == 12;
        if (c.plan <= PL_REST || c.plan == PL_LACK) {
            c.plan = core ? PL_CORE : (j.type == BT_HOUSE ? PL_HOUSE : (j.type == BT_WONDER ? PL_WONDER : PL_FAC));
            c.planA = j.type == BT_FAC ? j.kind | j.stage << 8 : (j.type == BT_WONDER ? j.kind : j.stage);
        }
        if (j.type == BT_WONDER) note(LK_WONDER_START, 3, {(f32)x, (f32)y}, c.nation, -1, ci, -1, -1, j.kind);
        if (core) note(LK_CORE_START, 4, {(f32)x, (f32)y}, c.nation, -1, ci, -1, -1, j.stage);
    }
}

std::string Sim::planText(const City& c) const {
    auto bn = [&](int v) {
        const int type = v >> 8 & 15, kind = v >> 12 & 255, stage = clamp(v >> 20 & 255, 1, STAGES);
        return std::string(type == BT_HOUSE
                ? STAGE_DEF[stage].name
                : (type == BT_FAC ? FAC_DEF[tmin<int>(kind, FACS - 1)].name[eraOf(stage)] : WONDER_DEF[tmin<int>(kind, art::WONDERS - 1)].name));
    };
    switch (c.plan) {
        case PL_SIEGE: return "敵に囲まれている。守りに徹する";
        case PL_WORK: return fmt("%d か所で工事が進んでいる", c.planA);
        case PL_HOUSE: return std::string("住む場所が足りないので、") + STAGE_DEF[clamp(c.planA, 1, STAGES)].name + "を建てている";
        case PL_FIELD: return "畑を広げている";
        case PL_FAC: return std::string(FAC_DEF[tmin<int>(c.planA & 255, FACS - 1)].name[eraOf(clamp(c.planA >> 8, 1, STAGES))]) + "を建てている";
        case PL_LACK: return bn(c.planA) + "を作りたいが、" + RES_DEF[clamp(c.planA & 255, 0, RES - 1)].name + "が足りない";
        case PL_NOLOT: return "家を建てる土地が見つからない";
        case PL_REBUILD: return "古い建物を" + bn(c.planA) + "へ建て替えている";
        case PL_RENEW: return bn(c.planA) + "へ新しくしている";
        case PL_WONDER: return std::string("国の誇りをかけて「") + WONDER_DEF[clamp(c.planA, 0, art::WONDERS - 1)].name + "」を建てている";
        case PL_CORE: return "天空都市核を建てている。国じゅうが見守っている";
        case PL_FIX: return "今ある建物を直して暮らしている";
        default: return "満ち足りている。様子を見よう";
    }
}

// ------------------------------------------------------------ 工事と手入れ
void Sim::cityWorks(int ci) {
    City& c = C[(size_t)ci];
    f32 need = 0;
    for (int b : c.bld)
        if (B[(size_t)b].work) need += (f32)workers(B[(size_t)b]);
    const Nation& n = N[(size_t)c.nation];
    const f32 k = need > 0
        ? clamp(c.pow[(int)Job::Builder] / need, .12f, 1.f) * (1.f + .08f * n.fx[FX_BUILD]) * (1.f + tmin(3.f, n.wfx[WX_BUILD] * .12f))
        : 0.f;
    const bool care = c.pow[(int)Job::Builder] > 0;
    std::vector<i32> done;
    for (int b : c.bld) {
        Building& q = B[(size_t)b];
        if (q.burning) continue;
        if (q.work) {
            q.prog = (u16)tmin<int>(q.need, q.prog + tmax(1, (int)(16.f * k + rng.f())));
            if (q.prog >= q.need)
                done.push_back(b);
            else if (q.prog * 3 / q.need != (q.prog - 16) * 3 / q.need)
                w.mark(q.x + 2, q.y + 2, 2);
        }
        if (!q.done) continue;
        if (q.hp < q.hpMax && care && c.siegeBy < 0) {
            const int was = damageLevel(q);
            q.hp = (u16)tmin<int>(q.hpMax, q.hp + q.hpMax / 25 + 1);
            q.fixed = month();
            c.res[R_STONE] = tmax(0.f, c.res[R_STONE] - (f32)q.left[1] * .02f);
            if (damageLevel(q) != was) w.mark(q.x + 2, q.y + 2, 2);
        } else if (!care && moy() == 0)
            q.hp = (u16)tmax(1, q.hp - q.hpMax / 100);
    }
    for (int b : done) finishWork(b);
}

// ------------------------------------------------------------ 畑の見た目
void Sim::cityFields(int ci) {
    City& c = C[(size_t)ci];
    if (c.soil.empty()) return;
    const int m = moy();
    const bool fixed = ruleW[RU_SEASON] != 0;
    static const i8 LATE[YM] = {-1, 0, 0, 1, 1, 2, 3, 3, -2, -1, -1, -1},
                    EARLY[YM] = {1, 2, 3, 3, -2, -1, -1, -1, 0, 0, 0, 0};  // -1 = 土だけ, -2 = 刈り残しも片づける
    for (int t : c.soil) {
        const size_t z = (size_t)t;
        if (!(w.flags[z] & TF_FARM)) continue;
        const int x = t % w.w, y = t / w.w;
        const u32 h = hash2(x / 5, y / 5, c.uid);
        const int lag = (int)(hash2(x, y, 9) % 5 == 0);
        int s;
        if (fixed)
            s = season() == 3 ? -1 : (month() + (int)(h % 6) - lag) % 6 * 4 / 6;
        else {
            const int q = (m + YM - lag) % YM;
            s = (h & 3) == 0 ? EARLY[q] : LATE[q];
        }
        const u16 o = w.obj[z];
        if (isProp(o)) continue;
        const int crop = isCrop(o) ? (o - 1024) >> 2 : (w.over[z] == (u8)((int)art::Ground::Paddy + 1) ? 1 : (int)(hash2(x / 5, y / 5, 4) % 4));
        u16 to = o;
        if (s >= 0) {
            if (!isCrop(o) || ((o - 1024) & 3) != s) to = objCrop(crop, s);
            if (!isCrop(o) && s == 3) to = o;
        } else if (s == -2)
            to = 0;
        if (to != o) {
            w.obj[z] = to;
            w.mark(x, y, 2);
        }
    }
}

// ------------------------------------------------------------ 来月の仕事の注文
void Sim::cityOrders(int ci) {
    City& c = C[(size_t)ci];
    c.orders.clear();
    std::vector<Order> v[(int)Ok::COUNT];
    auto add = [&](Ok k, i32 at, int need = 1) { v[(int)k].push_back({(u8)k, (u8)clamp(need, 1, 250), 0, 0, at}); };
    auto some = [&](const std::vector<i32>& l, int n, auto ok, Ok k) {
        if (l.empty()) return;
        for (int g = 0; g < n * 2 && (int)v[(int)k].size() < n; g++) {
            const i32 t = l[rng.below((u32)l.size())];
            if (ok(t)) add(k, t);
        }
    };
    const int lv = c.level;
    const int shown = outCap(c);  // 外に出られる人より多くは出さない
    const int keep = rule(RU_PLANT) == 2 ? 0 : (int)c.trees.size() * 3 / 10;
    int cut = tmin((int)(c.made[R_WOOD] / (lv >= 7 ? 40.f : 5.f)) + 1, 60);
    if (c.jobs[(int)Job::Lumber] && (int)c.trees.size() > keep && c.foodMonths > .5f)
        some(
            c.trees, tmin(cut, (int)c.trees.size() / 12 + 1), [&](i32 t) { return isTree(w.obj[(size_t)t]) && treeGrow(w.obj[(size_t)t]) >= 2; },
            Ok::Chop);
    if (c.jobs[(int)Job::Miner]) some(c.ores, tmin(40, c.jobs[(int)Job::Miner] + 1), [&](i32 t) { return isProp(w.obj[(size_t)t]); }, Ok::Mine);
    if (c.jobs[(int)Job::Farmer] && !c.soil.empty()) {
        int n = tmin((int)c.soil.size(), tmax(8, shown));
        std::vector<i32> ripe;
        for (i32 t : c.soil)
            if (isCrop(w.obj[(size_t)t]) && ((w.obj[(size_t)t] - 1024) & 3) == 3) ripe.push_back(t);
        if (!ripe.empty())
            some(ripe, n, [](i32) { return true; }, Ok::Farm);
        else
            some(c.soil, n / 2 + 1, [](i32) { return true; }, Ok::Farm);
    }
    if (c.jobs[(int)Job::Gatherer]) some(c.bush, tmin(30, c.jobs[(int)Job::Gatherer]), [&](i32 t) { return isProp(w.obj[(size_t)t]); }, Ok::Gather);
    if (c.jobs[(int)Job::Hunter] && c.game) {
        int n = tmin(c.jobs[(int)Job::Hunter], c.game / 30 + (rng.chance((f32)(c.game % 30) / 30.f) ? 1 : 0));
        nearAnimals({(f32)c.cx, (f32)c.cy}, 44, [&](int i) {
            const BeastDef& d = beastDef(A[(size_t)i].kind);
            if (n > 0 && d.meat && !(d.flags & (BF_MONSTER | BF_WATER | BF_AIR)) && A[(size_t)i].owner < 0 && !(A[(size_t)i].flags & PF_FAV)
                && rng.chance(.3f)) {
                add(Ok::Hunt, i);
                n--;
            }
        });
    }
    for (int b : c.bld)
        if (B[(size_t)b].work) add(Ok::Build, b, workers(B[(size_t)b]));
    if (rule(RU_PLANT) != 2 && lv >= 3 && (int)c.trees.size() < 60 + (int)c.land.size() / 2 && !c.land.empty())
        for (int g = 0; g < 6 + lv; g++) {
            const int z = c.land[rng.below((u32)c.land.size())], x = z % (w.w / ZONE) * ZONE + (int)rng.below(ZONE),
                      y = z / (w.w / ZONE) * ZONE + (int)rng.below(ZONE), t = w.at(x, y);
            if (!w.obj[(size_t)t] && !w.occ[(size_t)t] && !w.flags[(size_t)t] && w.land(t) && !w.water(t)) add(Ok::Plant, t);
        }
    for (auto& r : remains)
        if (r.city == ci && r.kind != Rm::Bone && rule(RU_DEBRIS) != 2) add(Ok::Clean, w.clampAt(r.x + r.size / 2, r.y - 1), 4);
    for (auto& r : ruins)
        if (r.alive && !r.dug && lv >= 3 && c.jobs[(int)Job::Scholar] && sq(r.x - c.cx) + sq(r.y - c.cy) < 90 * 90)
            add(Ok::Dig, w.clampAt(r.x, r.y), 4);
    for (int k = 0; k < (int)Ok::COUNT; k++) {
        c.ord0[k] = (u32)c.orders.size();
        c.orders.insert(c.orders.end(), v[k].begin(), v[k].end());
    }
    c.ord0[(int)Ok::COUNT] = (u32)c.orders.size();
}

// ------------------------------------------------------------ 領土・道・街角
void Sim::cityLand(int ci) {
    City& c = C[(size_t)ci];
    const int zw = w.w / ZONE, zh = w.h / ZONE;
    const int goal = tmin(1700, (int)((95.f + 13.f * std::sqrt((f32)c.pop)) * (.7f + .3f * STRAT_DEF[(int)N[(size_t)c.nation].strat].expand)));
    for (int turn = 0; turn < 3 && (int)c.land.size() < goal && !c.land.empty(); turn++) {
        int best = -1;
        f32 bd = 1e9f;
        for (int k = 0; k < 24; k++) {
            const int z = c.land[rng.below((u32)c.land.size())], d = (int)rng.below(4), x = z % zw + (d == 0) - (d == 1),
                      y = z / zw + (d == 2) - (d == 3);
            if (x < 0 || y < 0 || x >= zw || y >= zh || zone[(size_t)(y * zw + x)]) continue;
            const int t = w.at(x * ZONE + 2, y * ZONE + 2);
            if (w.height[(size_t)t] < w.sea - 8) continue;
            const f32 q = dist2({(f32)x * ZONE, (f32)y * ZONE}, {(f32)c.cx, (f32)c.cy}) * (w.water(t) ? 2.f : (w.mountain(t) ? 1.6f : 1.f));
            if (q < bd) {
                bd = q;
                best = y * zw + x;
            }
        }
        if (best >= 0 && bd < 110.f * 110.f) claim(ci, best % zw, best / zw);
    }
    const u8 rk = roadKind(c);
    for (int k = 0; k < 24 && !c.land.empty(); k++) {  // 道の舗装と街角の小物を少しずつ
        const int z = c.land[rng.below((u32)c.land.size())], x0 = z % zw * ZONE, y0 = z / zw * ZONE;
        for (int y = y0; y < y0 + ZONE; y++)
            for (int x = x0; x < x0 + ZONE; x++) {
                const size_t t = (size_t)w.at(x, y);
                if (!(w.flags[t] & TF_ROAD)) continue;
                if (w.over[t] != rk && !(w.flags[t] & TF_BRIDGE)) {
                    w.over[t] = rk;
                    w.mark(x, y, 1);
                }
                const bool cross = (x - c.ox) % 5 == 0 && (y - c.oy) % 5 == 0;
                if (w.obj[t] || !rng.chance(cross ? .10f : .004f)) continue;
                Prop p;
                if (cross) {
                    if (c.level <= 2 && !rng.chance(.12f)) continue;
                    p = c.level <= 2 ? Prop::Campfire : (c.level <= 5 ? Prop::Lamp0 : (c.level <= 8 ? Prop::Lamp1 : Prop::Lamp2));
                    if (c.level >= 7 && rng.chance(.2f)) p = c.level >= 9 ? Prop::HoloSign : Prop::TrafficLight;
                } else
                    p = c.level <= 3
                        ? (rng.chance(.5f) ? Prop::Woodpile : Prop::Barrel)
                        : (c.level <= 5 ? Prop::Bench
                                        : (c.level <= 6 ? Prop::FlowerBed
                                                        : (rng.chance(.3f) ? Prop::Vending
                                                                           : (rng.chance(.4f) ? Prop::TrashBin
                                                                                              : (rng.chance(.5f) ? Prop::Bench : Prop::Bollard)))));
                w.obj[t] = objProp(p);
                w.mark(x, y, 2);
            }
    }
}

// ------------------------------------------------------------ 気持ち・村長・反乱
void Sim::cityMood(int ci) {
    City& c = C[(size_t)ci];
    Nation& n = N[(size_t)c.nation];
    if (!valid(c.mayor) || P[(size_t)c.mayor.i].city != ci) {
        int bi = -1;
        f32 bs = 0;
        for (int i : c.folk) {
            const PersonX& x = X[(size_t)i];
            if (!P[(size_t)i].adult() || (x.title && x.title != (u8)Title::Hero)) continue;
            const f32 s = (f32)x.stat[S_CHA] * 2 + (f32)x.stat[S_INT] + (f32)x.skill[K_LEAD] * .5f + (f32)axisOf(i, X_AMBI) * .3f
                + (f32)tmin<int>(x.renown, 60) * .3f + h01(hash32(P[(size_t)i].uid ^ (u32)month())) * 12;
            if (s > bs) {
                bs = s;
                bi = i;
            }
        }
        if (bi >= 0) {
            c.mayor = ref(bi);
            if (n.capital != ci || !valid(n.ruler)) {
                if (X[(size_t)bi].title != (u8)Title::Hero) X[(size_t)bi].title = (u8)Title::Mayor;
                remember(bi, Mem::Hired, 40);
                refreshLook(bi);
            }
        }
    }
    const int lr = rule(RU_LOYAL, c.nation, c.race);
    if (lr == 2) return;
    f32 t = 37.f + c.joy * .42f;
    if (n.capital == ci)
        t += 22;
    else if (n.capital >= 0) {
        const City& k = C[(size_t)n.capital];
        t -= std::sqrt(dist2({(f32)k.cx, (f32)k.cy}, {(f32)c.cx, (f32)c.cy})) * .06f / (1.f + n.fx[FX_SPEED]);
    }
    t += (c.race == n.race ? 9.f : -9.f) + (c.culture == n.culture ? 6.f : -6.f) + (c.religion == n.religion ? 4.f : -5.f) - (n.tax - .2f) * 70.f
        - n.tired * .25f + (c.fed < .9f ? -16.f : 0.f) + tmin(12.f, n.wfx[WX_LOYAL] * 2.f);
    if (c.founder != c.nation && c.founder >= 0 && N[(size_t)c.founder].alive) t -= 12;
    if (valid(n.ruler)) t += ((f32)X[(size_t)n.ruler.i].stat[S_CHA] - 11.f) * .8f;
    for (int b : c.bld)
        if (B[(size_t)b].type == BT_WONDER && B[(size_t)b].done && B[(size_t)b].kind == (u8)Wonder::SunColossus) t += 14;
    c.loyalty += (clamp(t, 0.f, 100.f) - c.loyalty) * (lr == 1 ? .02f : .06f);
    const int rb = rule(RU_REBEL, c.nation, c.race), in = rule(RU_INDEP, c.nation, c.race);
    if (rb == 2 || n.capital == ci || c.pop < 24 || c.loyalty > 18 || month() - c.lastRebel < 36 || !rng.chance(.05f)) return;
    c.lastRebel = month();
    const vec2 at{(f32)c.cx, (f32)c.cy};
    if (rb == 1 || in != 0) {
        note(LK_PROTEST, 2, at, c.nation, -1, ci);
        c.loyalty = tmin(60.f, c.loyalty + 18.f);
        n.tax = tmax(.05f, n.tax - .03f);
        if (in == 2 && rb == 0 && valid(c.mayor)) crown(c.nation, c.mayor.i);
        return;
    }  // 訴えが通り、税が下がる
    secede(ci, 0);
}
int Sim::secede(int ci, u32 cause) {  // 街が新しい国になる。不満のたまった近くの街もついて行く
    if (nationsAlive() >= MAXN - 8) return -1;
    const vec2 at{(f32)C[(size_t)ci].cx, (f32)C[(size_t)ci].cy};
    const City& c = C[(size_t)ci];
    const int old = c.nation, nn = newNation(c.race, c.culture, c.religion);
    if (nn < 0) return -1;
    Nation &m = N[(size_t)nn], &o = N[(size_t)old];
    m.level = o.level;
    m.step = o.step;
    m.techs = o.techs;
    m.curTech = o.curTech;
    m.study = o.study * .7f;
    m.road = o.road;
    m.tier = o.tier;
    m.ways = o.ways;
    std::vector<int> join{ci};
    for (int k : o.cities)
        if (k != ci && k != o.capital && C[(size_t)k].loyalty < 28 && dist2({(f32)C[(size_t)k].cx, (f32)C[(size_t)k].cy}, at) < 120 * 120)
            join.push_back(k);
    for (int k : join) {
        setCityNation(k, nn);
        C[(size_t)k].loyalty = 78;
        C[(size_t)k].founder = nn;
        C[(size_t)k].lastRebel = month();
    }
    refreshNation(nn);
    if (valid(C[(size_t)ci].mayor)) crown(nn, C[(size_t)ci].mayor.i);
    m.gov = rng.chance(.5f) ? Gov::Republic : Gov::Council;
    m.name = m.base + GOV_DEF[(int)m.gov].suffix;
    const u32 id = note(LK_INDEP, 4, at, nn, old, ci, -1, -1, 0, cause);
    if (!m.ways.empty() && m.tier) {
        m.tier -= m.tier % WAY_EVERY;
        chooseWay(nn);
        note(LK_BRANCH, 4, at, nn, old, ci, -1, -1, 0, id);
    }  // 別れた国は、ちがう枝へ進む
    opinion(old, nn, -70);
    opinion(nn, old, -60);
    if (rule(RU_WAR, old) == 0 && rule(RU_WAR, nn) == 0) declareWar(old, nn, ci, 3);
    return nn;
}

// ------------------------------------------------------------ 分け合いと交易
void Sim::cityTrade(int ci) {
    City& c = C[(size_t)ci];
    if (c.siegeBy >= 0) return;
    Nation& n = N[(size_t)c.nation];
    const vec2 me{(f32)c.cx + .5f, (f32)c.oy - .5f};
    auto reach = [&](const City& t) { return (c.fac[F_DOCK] && t.fac[F_DOCK]) || sameLand(me, {(f32)t.cx + .5f, (f32)t.oy - .5f}); };
    const f32 carry = 12.f * (1.f + (f32)c.fac[F_STATION]) * (f32)c.level * (f32)c.level + (f32)c.pop * .1f;  // 荷車・船・列車で 1 か月に運べる量
    auto lacks = [&](const City& t, int r) { return storeGoal(t, r); };
    for (int g = 0; g < 3; g++) {  // 同じ国の街どうし。余りのある街から送ってもらう
        if (n.cities.size() < 2) break;
        const int k = n.cities[rng.below((u32)n.cities.size())];
        if (k == ci) continue;
        City& t = C[(size_t)k];
        if (t.siegeBy >= 0 || !reach(t)) continue;
        f32 room = carry;
        if (c.foodMonths < 2.f && t.foodMonths > tmax(1.5f, c.foodMonths * 1.6f)) {
            const f32 want = tmin((f32)c.pop * 2.f - c.food(), tmin(room, (t.food() - (f32)t.pop * 1.2f) * .5f));
            if (want > 1) {
                const f32 f = want / t.food();
                for (int r = 0; r < FOODS; r++) {
                    const f32 v = t.res[r] * f;
                    t.res[r] -= v;
                    c.res[r] += v;
                }
                room -= want;
            }
        }
        for (int r = FOODS; r < RES && room > 0; r++) {
            const f32 a = c.res[r] / tmax(1.f, lacks(c, r)), b = t.res[r] / tmax(1.f, lacks(t, r));
            if (a > .5f || b < a + .25f) continue;
            const f32 v = tmin(room, tmin(t.res[r] * .3f, lacks(c, r) * .5f));
            t.res[r] -= v;
            c.res[r] += v;
            room -= v;
        }
    }
    if (rule(RU_TRADE) == 2 || C.size() < 2) return;
    for (int g = 0; g < 2; g++) {  // 国をこえた売り買い。足りない物は高くても買う
        const int k = (int)rng.below((u32)C.size());
        City& t = C[(size_t)k];
        if (!t.alive || k == ci || t.nation == c.nation || t.siegeBy >= 0 || t.nation < 0
            || !(R(c.nation, t.nation).pact & (rule(RU_TRADE) == 1 ? PA_ALLY : (PA_TRADE | PA_ALLY))) || atWar(c.nation, t.nation) || !reach(t))
            continue;
        f32 room = carry * .5f;
        for (int r = 0; r < RES && room > 0; r++) {
            const f32 ga = tmax(1.f, lacks(c, r)), gb = tmax(1.f, lacks(t, r)), a = r < FOODS ? c.food() / ga : c.res[r] / ga,
                      b = r < FOODS ? t.food() / gb : t.res[r] / gb;
            if (a > .6f || b < a + .3f) continue;
            f32 v = tmin(room, tmin(t.res[r] * .25f, ga * .4f));
            const f32 pr = RES_DEF[r].price * (a < .15f ? 2.f : 1.f) * .2f;
            v = tmin(v, c.gold / pr);
            if (v < 1) continue;
            t.res[r] -= v;
            c.res[r] += v;
            c.gold -= v * pr;
            t.gold += v * pr;
            room -= v;
        }
        opinion(c.nation, t.nation, .15f);
        opinion(t.nation, c.nation, .15f);
        if (t.level > c.level && rng.chance(.01f)) learn(ci, c.level + 1, 1, t.nation);
    }
}

// ------------------------------------------------------------ 新しい街へ
std::vector<ivec2> Sim::sitesFor(int race, int n) {
    std::vector<std::pair<f32, ivec2>> v;
    const u32 like = raceDef(race).biomes;
    if (regDirty) paths->rebuild();
    std::vector<ivec2> out;
    for (int k = 0; k < 3400; k++) {
        const int x = rng.irange(16, w.w - 17), y = rng.irange(16, w.h - 17), t = w.at(x, y);
        if (!w.land(t) || w.water(t) || w.hill(t) || zone[(size_t)((y / ZONE) * (w.w / ZONE) + x / ZONE)]) continue;
        int land = 0, fit = 0, wet = 0;
        f32 fe = 0;
        for (int q = 0; q < 60; q++) {
            const int X = x + (int)(hash2(q, 1) % 49) - 24, Y = y + (int)(hash2(q, 2) % 49) - 24;
            if (!w.in(X, Y)) continue;
            const int z = w.at(X, Y);
            if (w.water(z)) wet++;
            if (w.land(z) && !w.water(z) && !w.hill(z)) {
                land++;
                fe += biomeDef(w.biome[(size_t)z]).fertility;
                if (like >> w.biome[(size_t)z] & 1) fit++;
            }
        }
        if (land < 34) continue;
        bool near = false;
        for (int j = -6; j <= 6 && !near; j += 2)
            for (int i = -6; i <= 6; i += 2) near |= w.occ[(size_t)w.clampAt(x + i, y + j)] != 0;
        if (near) continue;
        v.push_back({(f32)land * .4f + (f32)fit * .6f + fe * .4f + (f32)tmin(wet, 10) * .9f + rng.f() * 8, {x, y}});
    }
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) {
        return a.first != b.first ? a.first > b.first : (a.second.y != b.second.y ? a.second.y < b.second.y : a.second.x < b.second.x);
    });
    for (int gap = 80; gap >= 40 && (int)out.size() < n; gap -= 20)
        for (auto& e : v) {
            if ((int)out.size() >= n) break;
            bool ok = true;
            for (auto& o : out)
                if (sq(o.x - e.second.x) + sq(o.y - e.second.y) < gap * gap) ok = false;
            for (auto& c : C)
                if (c.alive && sq(c.cx - e.second.x) + sq(c.cy - e.second.y) < gap * gap) ok = false;
            if (ok) out.push_back(e.second);
        }
    return out;
}

void Sim::citySettle(int ci) {
    City& c = C[(size_t)ci];
    Nation& n = N[(size_t)c.nation];
    const StratDef& st = STRAT_DEF[(int)n.strat];
    const int rs = rule(RU_NEWCITY, c.nation, c.race);
    if (rs == 2 || c.pop < 70 || c.siegeBy >= 0 || (f32)(month() - c.lastSettle) < 14.f * YM * tmin(1.f, lenK()) / st.expand || c.foodMonths < .8f
        || pop > popCap * 9 / 10)
        return;
    if ((int)n.cities.size() >= 2 + n.level + w.w / 200 || !rng.chance(.15f * st.expand)) return;
    ivec2 best{-1, -1};
    f32 bs = 14;
    const u32 like = raceDef(c.race).biomes;
    const bool sea = c.fac[F_DOCK] > 0 && n.level >= 3 && rs == 0;
    const f32 R0 = 70.f + (f32)n.level * 12.f;
    if (regDirty) paths->rebuild();
    const vec2 me{(f32)c.cx + .5f, (f32)c.oy - .5f};
    for (int k = 0; k < 90; k++) {
        const f32 a = rng.f() * TAU, d = rng.range(44, R0 * (sea ? 1.8f : 1.f));
        const int x = c.cx + (int)(std::cos(a) * d), y = c.cy + (int)(std::sin(a) * d);
        if (x < 14 || y < 14 || x >= w.w - 14 || y >= w.h - 14) continue;
        const int t = w.at(x, y);
        if (!w.land(t) || w.water(t) || w.hill(t) || zone[(size_t)((y / ZONE) * (w.w / ZONE) + x / ZONE)]) continue;
        bool near = false;
        for (auto& q : C)
            if (q.alive && sq(q.cx - x) + sq(q.cy - y) < 46 * 46) {
                near = true;
                break;
            }
        if (near) continue;
        const bool same = sameLand(me, {(f32)x + .5f, (f32)y + .5f});
        if (!same && !sea) continue;
        int land = 0, wet = 0;
        f32 s = 0;
        for (int q = 0; q < 30; q++) {
            const int X = x + (int)(hash2(q, 1) % 31) - 15, Y = y + (int)(hash2(q, 2) % 31) - 15;
            if (!w.in(X, Y)) continue;
            const int z = w.at(X, Y);
            if (w.water(z)) wet++;
            if (w.land(z) && !w.water(z) && !w.hill(z)) {
                land++;
                s += biomeDef(w.biome[(size_t)z]).fertility * .5f + ((like >> w.biome[(size_t)z] & 1) ? .4f : 0.f);
            }
        }
        if (land < 18) continue;
        s += (f32)land * .4f + (f32)tmin(wet, 6) * .5f - d * .03f - (same ? 0.f : 3.f) + rng.f() * 3;
        if (s > bs) {
            bs = s;
            best = {x, y};
        }
    }
    if (best.x < 0) {
        c.lastSettle = month() - 5 * YM;
        return;
    }
    sendSettlers(ci, best, clamp(c.pop / 9, 10, 40), 0);
}
int Sim::sendSettlers(int ci, ivec2 best, int size, u32 cause, int race) {  // 夫婦と子どもがいっしょに行く。新しい街の番号を返す (-1 = 行けない)
    City& c = C[(size_t)ci];
    const vec2 me{(f32)c.cx + .5f, (f32)c.oy - .5f};
    std::vector<int> men;
    auto fit = [&](int i) {
        const Person& p = P[(size_t)i];
        return p.army < 0 && p.city == ci && (!X[(size_t)i].title) && p.at != -2 && std::find(men.begin(), men.end(), i) == men.end();
    };
    for (int k = 0; k < (int)c.folk.size() * 2 && (int)men.size() < size; k++) {
        const int i = c.folk[rng.below((u32)c.folk.size())];
        const Person& p = P[(size_t)i];
        if (!p.adult() || !fit(i) || (race >= 0 && p.race != race) || ageY(p) > raceDef(p.race).life * .6f
            || axisOf(i, X_CURI) + axisOf(i, X_AMBI) + rng.irange(-40, 60) < 0)
            continue;
        men.push_back(i);
        const int s = byUid(X[(size_t)i].spouse);
        if (s >= 0 && fit(s)) men.push_back(s);
        if (p.home >= 0)
            for (int j : c.folk)
                if (P[(size_t)j].home == p.home && !P[(size_t)j].adult() && (X[(size_t)j].mother == p.uid || X[(size_t)j].father == p.uid) && fit(j))
                    men.push_back(j);
    }
    c.lastSettle = month();
    if ((int)men.size() < 8) return -1;
    const int nc = foundCity(c.nation, race >= 0 ? race : c.race, {(f32)best.x, (f32)best.y}, {});
    if (nc < 0) return -1;
    City &q = C[(size_t)nc], &h = C[(size_t)ci];
    q.culture = h.culture;
    q.religion = h.religion;
    const f32 fd = tmin((f32)men.size() * 2.5f, h.food() * .3f), fr = h.food() > 0 ? fd / h.food() : 0.f;
    for (int r = 0; r < FOODS; r++) {
        q.res[r] += h.res[r] * fr;
        h.res[r] *= 1.f - fr;
    }
    Army a;
    a.alive = true;
    a.uid = uidNext++;
    a.nation = h.nation;
    a.city = ci;
    a.target = nc;
    a.state = AR_SETTLE;
    a.pos = me;
    a.born = month();
    size_t ai = 0;
    while (ai < armies.size() && armies[ai].alive) ai++;
    if (ai == armies.size()) armies.emplace_back();
    for (int i : men) {
        Person& p = P[(size_t)i];
        const vec2 at = p.at >= 0 ? B[(size_t)p.at].door() : p.pos;
        dropHome(i);
        dropWork(i);
        goOut(i, at);
        p.army = (i32)ai;
        p.act = (u8)Act::March;
        p.phase = 0;
        a.men.push_back(i);
        X[(size_t)i].why = W_FRONTIER;
    }
    armies[ai] = std::move(a);
    if (!planMarch(armies[ai], {(f32)best.x + .5f, (f32)best.y - 5.5f})) {
        disband((int)ai);
        razeCity(nc);
        return -1;
    }
    note(LK_SETTLE, 2, me, h.nation, -1, ci, -1, -1, 0, cause);
    return nc;
}

// ------------------------------------------------------------ 年 1 回と、月のまとめ
void Sim::cityYear(int ci) {
    City& c = C[(size_t)ci];
    int hs = 0;
    for (int b : c.bld)
        if (B[(size_t)b].type == BT_HOUSE) hs++;
    static const f32 Q12[3] = {.12f, .04f, .012f}, QR[3] = {.24f, .08f, .024f};
    const f32 rich = clamp(.7f + c.wealth * .15f, .7f, 1.2f);
    c.quota12 = tmin(c.quota12, 2.f) + tmax(1.f, (f32)hs * Q12[(int)pace] * rich);
    c.quotaR = tmin(c.quotaR, 2.f) + tmax(1.f, (f32)hs * QR[(int)pace]);
    int s = 0;
    if (c.pop >= 30) s = 1;
    if (c.pop >= 150 && c.fac[F_MARKET]) s = 2;
    if (s == 2 && c.pop >= 500 && c.fac[F_TOWER]) s = 3;
    if (s == 3 && c.level >= 6 && (f32)c.pop >= cityNeed(STAGE0[8])) s = 4;
    if (s == 4 && c.level >= 7 && (f32)c.pop >= cityNeed(STAGE0[9])) s = 5;
    if (s > c.size && c.founded != month()) note(LK_GROW, s >= 4 ? 3 : (s >= 2 ? 2 : 1), {(f32)c.cx, (f32)c.cy}, c.nation, -1, ci, -1, -1, s);
    c.size = s;
    // 住む人のいなくなった古い家を片づける
    int gone = 0;
    const f32 vac = 1.f - (f32)c.pop / (f32)tmax(1, c.beds);
    if (vac > .2f || c.level >= 7) {
        std::vector<i32> l = c.bld;
        for (int b : l) {
            const Building& q = B[(size_t)b];
            if (gone < 1 + hs / 12 && q.type == BT_HOUSE && q.done && !q.folk && !q.work && q.stage + 2 < houseStage(c, 0)
                && c.beds - q.cap > c.pop + c.pop / 10 && h01(hash32(q.uid ^ 0x77)) >= .05f) {
                c.beds -= q.cap;
                const int x = q.x, y = q.y;
                removeBuilding(b, false);
                gone++;
                if (c.fac[F_PARK] < 1 + c.pop / 300 && rng.chance(.4f))
                    for (int j = 0; j < 4; j++)
                        for (int i = 0; i < 4; i++)
                            if (rng.chance(.3f)) {
                                const int t = w.at(x + i, y + j);
                                if (const u16 o = w.randomPlant(t, rng)) {
                                    w.obj[(size_t)t] = o;
                                    w.mark(x + i, y + j, 2);
                                }
                            }
            }
        }
    }
    const f32 tx = c.gold * N[(size_t)c.nation].tax * .8f;
    c.gold -= tx;
    N[(size_t)c.nation].gold += tx;
    c.gold = tmin(c.gold, 4000.f + (f32)c.pop * 40.f);
}

void Sim::cityPlague(int ci) {  // 病のはじまり・旅や交易でのひろがり・終わり
    City& c = C[(size_t)ci];
    if (rule(RU_SICK, c.nation, c.race) || c.pop < 12) return;
    const vec2 at{(f32)c.cx, (f32)c.cy};
    auto one = [&](City& t) {
        if (!t.folk.empty()) infect(t.folk[rng.below((u32)t.folk.size())], rng.irange(3, 6));
    };
    if (!c.sick) {
        const f32 k =
            .0004f * std::sqrt((f32)c.pop * .01f) * (1.4f - c.svc[SV_HEALTH]) * (2.f - c.flowOk[FL_WATER]) * (.6f + .4f * tmin(2.f, c.crowd));
        if (rng.chance(k))
            for (int g = 0; g < 3; g++) one(c);
    }  // こみあい、水や手当ての足りない街ほど起きやすい
    else if (rng.chance(tmin(.5f, (f32)c.sick / (f32)c.pop * 1.5f))) {
        City& t = C[rng.below((u32)C.size())];
        if (t.alive && &t != &c && t.siegeBy < 0 && (t.nation == c.nation || (t.nation >= 0 && (R(c.nation, t.nation).pact & (PA_TRADE | PA_ALLY))))
            && dist2(at, {(f32)t.cx, (f32)t.cy}) < 200 * 200)
            one(t);
    }
    if (!c.plague) {
        if (c.sick >= tmax(4, c.pop / 14)) {
            c.plague = tmax(1, month());
            note(LK_PLAGUE, c.pop >= 500 ? 3 : 2, at, c.nation, -1, ci);
        }
    } else if (!c.sick) {
        note(LK_PLAGUE_END, 1, at, c.nation, -1, ci);
        c.plague = 0;
    }
}
void Sim::cityFade(int ci) {  // 2〜3 人だけになった街。都でなければ、残った人は近くの街へ移り、あとは廃村になる
    const City& c = C[(size_t)ci];
    if (c.folk.size() > 3 || month() - c.founded < 24 || (month() + ci) % 6 || rule(RU_GHOST) == 2 || rule(RU_MOVE, c.nation, c.race) == 2) return;
    if (N[(size_t)c.nation].capital == ci) return;
    const vec2 at{(f32)c.cx + .5f, (f32)c.oy - .5f};
    int best = -1;
    f32 bs = 1e9f;
    for (const int k : N[(size_t)c.nation].cities) {
        const City& t = C[(size_t)k];
        const vec2 to{(f32)t.cx + .5f, (f32)t.oy - .5f};
        const f32 d = std::sqrt(dist2(at, to)) + (t.beds > t.pop ? 0.f : 40.f);
        if (k == ci || !t.alive || t.folk.size() < 8 || d >= bs || !sameLand(at, to)) continue;
        bs = d;
        best = k;
    }
    if (best < 0) return;
    for (const int i : c.folk) {
        Person& p = P[(size_t)i];
        PersonX& x = X[(size_t)i];
        if (p.goal >= 0 || p.army >= 0 || x.title == (u8)Title::Ruler) continue;
        if (x.title == (u8)Title::Mayor) x.title = 0;
        p.goal = best;
        x.why = W_FADE;
    }
}
void Sim::cityMonth(int ci) {
    City& c = C[(size_t)ci];
    if (!c.alive) return;
    if (c.nation < 0 || !N[(size_t)c.nation].alive) {
        razeCity(ci);
        return;
    }
    for (const Order& o : c.orders)
        if (!o.done) runOrder(o, ci, false);
    if (c.folk.empty()) {
        bool coming = false;
        for (auto& a : armies)
            if (a.alive && a.state == AR_SETTLE && a.target == ci) coming = true;
        if (!coming && rule(RU_GHOST) != 2 && month() - c.founded > 6) {
            razeCity(ci);
            return;
        }
        c.orders.clear();
        std::fill(std::begin(c.ord0), std::end(c.ord0), 0u);
        c.pop = 0;
        return;
    }
    if ((month() + ci) % 3 == 0 || c.founded == month()) cityScan(ci);
    if (c.siegeBy < 0) c.called = 0;
    cityCensus(ci);
    cityFade(ci);
    cityPlague(ci);
    cityMake(ci);
    cityStore(ci);
    cityFlow(ci);
    cityHome(ci);
    cityJobs(ci);
    cityWorks(ci);
    cityFields(ci);
    cityLearn(ci);
    cityMood(ci);
    if (!C[(size_t)ci].alive) return;
    if (month() % YM == ci % YM) cityYear(ci);
    cityPlan(ci);
    cityTrade(ci);
    cityLand(ci);
    citySettle(ci);
    cityHerd(ci);
    cityOrders(ci);
}

}  // namespace gb::sim
