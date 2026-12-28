// 国: 誕生と終わり・治める人・国力・方針・外交・戦争・文化と信仰
#include "game/sim/path.h"
#include "game/sim/sim.h"

namespace gb::sim {

const CultDef CULT_DEF[CULTS] = {
    {"農耕", "収穫祭があり、人が増えやすい", FX_FARM, FX_JOY, .10f, .04f},
    {"海洋", "船が速く、港町が栄える", FX_SAIL, FX_FISH, .20f, .15f},
    {"遊牧", "歩くのが速く、遠くへ旅をする", FX_SPEED, FX_TRADE, .12f, .05f},
    {"武勇", "強い者が敬われ、英雄をたたえる", FX_ATK, FX_DEF, .10f, .05f},
    {"職人", "道具と建物に手をかける", FX_CRAFT, FX_BUILD, .10f, .08f},
    {"学問", "知る者が敬われる", FX_LORE, FX_HEALTH, .10f, .05f},
    {"芸術", "歌と絵があふれ、暮らしが楽しい", FX_JOY, FX_FAITH, .12f, .05f},
    {"商業", "旅人を歓迎し、交易で栄える", FX_TRADE, FX_CRAFT, .15f, .04f},
};
const CultDef FAITH_DEF[FAITHS] = {
    {"太陽", "朝の仕事がはかどり、病人を助ける", FX_HEALTH, FX_CRAFT, .08f, .05f},
    {"大地", "畑と森を大切にする", FX_FARM, FX_WOOD, .08f, .08f},
    {"海", "航海の前に祈る", FX_SAIL, FX_FISH, .15f, .08f},
    {"雷", "勇ましくなり、雷の落ちた場所へ巡礼する", FX_ATK, FX_DEF, .08f, .05f},
    {"死者", "先祖をまつり、家系を大切にする", FX_JOY, FX_LORE, .04f, .06f},
    {"機械", "オートマを仲間と考える", FX_CRAFT, FX_LORE, .10f, .08f},
};

u32 nationColor(int k) {
    static const u32 C[36] = {0x3f7fe0, 0xe04a3f, 0x3fae55, 0xe8b52e, 0x9a55d8, 0x2fb8b8, 0xf0803a, 0xe066a8, 0x7a5a3a, 0x8ac83a, 0x4a4fc8, 0xc03a6a,
        0x2f8a78, 0xf0d860, 0x6a90b8, 0xb87a48, 0xd84ad0, 0x58d0a0, 0x9c2f2f, 0x305a9a, 0xb8b84a, 0x7fd0f0, 0xff9f9f, 0x5a7a2a, 0xc8a0f0, 0x406868,
        0xf0a860, 0x8a3a8a, 0xa0e080, 0x586080, 0xe8e8f0, 0x40404c, 0xd06050, 0x60c0e8, 0xa89060, 0x70f0c0};
    if (k < 36) return C[k];
    const f32 h = std::fmod((f32)k * .618034f, 1.f), s = .55f + .3f * h01(hash32((u32)k)), v = .65f + .3f * h01(hash32((u32)k * 7));
    auto f = [&](f32 n) {
        const f32 q = std::fmod(n + h * 6.f, 6.f);
        return (u32)(255.f * v * (1.f - s * tmax(0.f, tmin(tmin(q, 4.f - q), 1.f))));
    };
    return f(5) << 16 | f(3) << 8 | f(1);
}
static vec2 heart(const City& c) { return {(f32)c.cx + .5f, (f32)c.cy + .5f}; }

// ------------------------------------------------------------ 判断の理由と、国の目標の文
enum WhyK : u8 {
    Y_NONE,
    Y_SMALLWALL,
    Y_SMALLTIE,
    Y_SMALLTRADE,
    Y_SMALLCALM,
    Y_SHELTER,
    Y_MORETOWN,
    Y_MIDTIE,
    Y_MIDGROW,
    Y_MIDLORE,
    Y_BIGARMY,
    Y_BIGTOP,
    Y_BIGLORE,
    Y_HEGEMON,
    Y_BIGUNITE,
    Y_FEAR,
    Y_ALONE,
    Y_HELPME,
    Y_UNDER,
    Y_WARLIKE,
    Y_SHAME,
    Y_AMBITION,
    Y_DREAM,
    Y_TALKER,
    Y_TRADER,
    Y_SCHOLAR,
    Y_KIND,
    Y_PEACE,
    Y_DEVOUT,
    Y_WARY,
    Y_HUNGRY,
    Y_RICHLAND,
    Y_UNHAPPY,
    Y_TIRED,
    Y_LOOSE,
    Y_PARTNERS,
    Y_ROOTS,
    Y_EMPTY,
    Y_BEHIND,
    Y_LEAD,
    Y_CANWIN,
    Y_TAKEBACK,
    Y_WARSNEAR,
    Y_CREED,
    Y_NATURE,
    Y_ORACLE,
    Y_DOUBT,
    Y_FUTURE,
    YS
};
static const char* const WHY_T[YS] = {
    "",
    "小国だから守りが命",
    "小国どうし手を組めば強い",
    "小さくても商いなら勝てる",
    "大国の争いに巻き込まれたくない",
    "後ろ盾がほしい",
    "まずは街を増やしたい",
    "上を目指すには仲間がいる",
    "大国へのぼる途中だ",
    "知識で大国に追いつく",
    "大国の軍を使わない手はない",
    "世界の頂点が見えている",
    "大国の余裕を研究に回す",
    "覇権国の座を守りぬく",
    "広い国をまとめたい",
    "%sの軍が恐ろしい",
    "%sに一国では勝てない",
    "%sから守ってくれる大国がほしい",
    "%sの庇護がある",
    "%sが戦を望んでいる",
    "%sは屈辱を忘れない",
    "%sの野心は尽きない",
    "%sは新しい土地を夢見ている",
    "%sは話し合いがうまい",
    "%sは商いを好む",
    "%sは学問を重んじる",
    "%sは民を思いやる",
    "%sは争いを嫌う",
    "%sは信仰があつい",
    "%sは用心深い",
    "食べ物が足りていない",
    "豊かな土地がほしい",
    "民の不満がたまっている",
    "戦に疲れている",
    "街の心が離れかけている",
    "交易の相手が多い",
    "豊かさは足元から",
    "まだ誰のものでもない土地がある",
    "他国の技術に遅れている",
    "知識で先頭を走り続けたい",
    "%sになら勝てる",
    "%sを取り戻す",
    "まわりで戦が続いている",
    "神の教えが国の芯にある",
    "種族の気風に合う",
    "神託に従う",
    "神託を半信半疑で受け止めた",
    "未来の技術が次々に生まれている",
};
std::string Sim::whyText(const Why& y) const {
    std::string s = WHY_T[y.kind < YS ? y.kind : 0];
    if (const size_t p = s.find("%s"); p != std::string::npos) s.replace(p, 2, y.a ? log.nameOf(y.a) : "だれか");
    return s;
}
std::string Sim::goalText(const Nation& n) const {
    auto nm = [&](i32 k) { return k >= 0 && k < (i32)N.size() ? N[(size_t)k].name : std::string("よその国"); };
    switch (n.strat) {
        case Strat::Fortress: return n.threatBy >= 0 ? nm(n.threatBy) + "に備えて守りを固めている" : "国境の守りを固めている";
        case Strat::Alliance: return "ともに戦える仲間を探している";
        case Strat::Protection: return n.lord >= 0 ? nm(n.lord) + "のもとで力をたくわえている" : "頼れる大国を探している";
        case Strat::Trade: return "よその国と取引し、富を集めている";
        case Strat::Science:
            return n.level == MAX_LEVEL && n.road
                ? std::string("「") + roadDef(n.road).name + "」のさらに先を研究している"
                : (n.curTech < TECHS ? std::string("「") + TECH_DEF[n.curTech].name + "」の研究に力を注いでいる" : "次の時代への扉を探している");
        case Strat::Welfare: return "暮らしを良くすることに専念している";
        case Strat::Expand: return "開拓団を送り出す土地を選んでいる";
        case Strat::Conquest: return n.prey >= 0 ? nm(n.prey) + "を攻める機会をうかがっている" : "攻める相手を探している";
        case Strat::Hegemony: return n.threatBy >= 0 ? nm(n.threatBy) + "が力をつけないか見張っている" : "世界の秩序を握っている";
        case Strat::Mission: return n.religion >= 0 ? religions[(size_t)n.religion].name + "の教えを広めている" : "祈りをささげている";
        case Strat::Revanche:
            return n.lost >= 0 && C[(size_t)n.lost].alive ? C[(size_t)n.lost].name + "を取り戻す日を待っている" : "失った誇りを取り戻そうとしている";
        default: return "どの陣営にも加わらず、静かに見守っている";
    }
}

// ------------------------------------------------------------ 国の誕生と終わり
int Sim::newNation(int race, int culture, int religion) {
    int n = -1;
    if ((int)N.size() < MAXN) {
        n = (int)N.size();
        N.emplace_back();
    } else {
        i32 old = month() - YM * 10;
        for (size_t k = 0; k < N.size(); k++)
            if (!N[k].alive && N[k].cities.empty() && N[k].founded < old) {
                old = N[k].founded;
                n = (int)k;
            }
        if (n < 0) return -1;
        for (City& c : C)
            if (c.founder == n) c.founder = -1;
    }  // 番号がいっぱいになったら、一番昔に滅んだ国の番号を使う
    Nation q;
    q.alive = true;
    q.uid = uidNext++;
    q.race = (u8)race;
    q.culture = culture;
    q.religion = religion;
    q.founded = q.stratSince = q.lastVote = month();
    q.base = nationBase(race, q.uid * 977u ^ rng.next());
    q.name = q.base + GOV_DEF[0].suffix;
    q.banner = (u8)rng.below(12);
    q.nextThink = month() + rng.irange(1, 6);
    q.curTech = 255;
    const int st = (int)rng.below(8);
    for (int k = 0; k < 80 && !q.col0; k++) {
        const u32 c = nationColor(k < 28 ? (st + k * 3) % 28 : k);
        bool used = false;
        for (const Nation& o : N)
            if (o.alive && o.col0 == c) {
                used = true;
                break;
            }
        if (!used) q.col0 = c;
    }
    if (!q.col0) q.col0 = nationColor((int)rng.below(200));
    const Color c(q.col0);
    const f32 lum = c.r * .3f + c.g * .6f + c.b * .1f;
    constexpr u32 SUB[6] = {0xf4f0e4, 0x2a2e3a, 0xf0c848, 0xd8e4f0, 0x7a1f28, 0x1f3a6a};
    q.col1 = lum > .55f ? SUB[rng.below(3) == 0 ? 4 : 1] : SUB[rng.below(4) == 1 ? 3 : (rng.chance(.5f) ? 0 : 2)];
    N[(size_t)n] = std::move(q);
    for (int k = 0; k < MAXN; k++) {
        R(n, k) = {};
        R(k, n) = {};
    }
    zoneDirty = true;
    return n;
}
int Sim::landCulture(vec2 at, int race) const {  // 住む土地で文化が決まる
    f32 s[CULTS] = {};
    int wet = 0, hill = 0, open = 0, dry = 0;
    for (int q = 0; q < 80; q++) {
        const int x = (int)at.x + (int)(hash2(q, 1) % 61) - 30, y = (int)at.y + (int)(hash2(q, 2) % 61) - 30;
        if (!w.in(x, y)) continue;
        const int t = w.at(x, y);
        if (w.water(t)) {
            wet++;
            continue;
        }
        if (w.hill(t))
            hill++;
        else
            open++;
        const Biome b = (Biome)w.biome[(size_t)t];
        if (b == Biome::Savanna || b == Biome::Desert || b == Biome::RedDesert || b == Biome::Tundra) dry++;
    }
    s[0] = (f32)open * .5f;
    s[1] = (f32)wet * 1.2f;
    s[2] = (f32)dry * .9f + 4;
    s[3] = 10;
    s[4] = (f32)hill * 1.6f;
    s[5] = 8;
    s[6] = 7;
    s[7] = 9;
    static const u8 OWN[art::RACES] = {0, 5, 4, 3, 2, 7, 1, 5};
    s[OWN[race]] += 16;
    int best = 0;
    for (int k = 1; k < CULTS; k++)
        if (s[k] > s[best]) best = k;
    return best;
}

int Sim::readyTown(int ni, int race, vec2 at, int people, int level) {  // 人と建物がそろった街を、その場に置く
    const int ci = foundCity(ni, race, at, {});
    if (ci < 0) return -1;
    const RaceDef& rd = raceDef(race);
    level = clamp(level, 1, MAX_LEVEL);
    {
        City& c = C[(size_t)ci];
        c.level = (u8)level;
        c.know = 255;
        if (c.hall >= 0) shape(B[(size_t)c.hall], tmax<int>(stageOf(level, 0), 1)), B[(size_t)c.hall].hp = B[(size_t)c.hall].hpMax;
    }
    syncLevel(ni);
    const vec2 door{(f32)C[(size_t)ci].cx + .5f, (f32)C[(size_t)ci].oy - .5f};
    const f32 ad = (f32)rd.adult, end = rd.life * .66f;
    int made = 0;
    while (made < people) {  // 家族ごとに: 夫婦と子ども、または 1 人暮らし
        const f32 a = ad + 1.f + (end - ad) * std::pow(rng.f(), 1.25f);
        const bool pair = made + 1 < people && rng.chance(.78f);
        const int m = spawnPerson(door, race, 1, (i32)(a * YM), ci);
        if (m < 0) break;
        made++;
        int d = -1;
        if (pair) {
            d = spawnPerson(door, race, 0, (i32)(clamp(a + rng.range(-3, 5), ad + .5f, end + 4) * YM), ci);
            if (d >= 0) {
                made++;
                X[(size_t)m].spouse = P[(size_t)d].uid;
                X[(size_t)d].spouse = P[(size_t)m].uid;
                X[(size_t)m].wed = X[(size_t)d].wed = month() - (i32)((a - ad) * .6f * YM);
                X[(size_t)d].fam = X[(size_t)m].fam;
            }
        } else if (rng.chance(.5f)) {
            P[(size_t)m].sex = 0;
            refreshLook(m);
        }
        if (d < 0) continue;
        const int kids = tmin((int)((a - ad) / 3.2f * rng.range(.5f, 1.3f)), 4);
        for (int k = 0; k < kids && made < people; k++) {
            const f32 ka = rng.f() * tmin(a - ad, ad);
            const int i = spawnPerson(door, race, (int)rng.below(2), (i32)(ka * YM), ci, m, d);
            if (i < 0) break;
            made++;
            births--;
            X[(size_t)m].kids++;
            X[(size_t)d].kids++;
            X[(size_t)m].lastKid = tmax(X[(size_t)m].lastKid, month() - (i32)(ka * YM));
        }
    }
    // 暮らしに要る物を、先にそろえておく
    City* c = &C[(size_t)ci];
    c->pop = (int)c->folk.size();
    if (!c->pop) return ci;
    const int bs = buildStage(*c);
    int x, y;
    static const u8 ORD[FACS] = {F_STORE, F_WATER, F_FARM, F_WORKSHOP, F_LUMBER, F_MINE, F_SCHOOL, F_TEMPLE, F_CLINIC, F_MARKET, F_POWER, F_BATTERY,
        F_GAS, F_DOCK, F_BARRACKS, F_TOWER, F_TAVERN, F_PARK, F_BANK, F_STATION, F_HALL};
    for (u8 k : ORD) {
        if (k == F_HALL) continue;
        if (k == F_POWER) c->flowOut[FL_ELEC] = 0;
        const int want = (int)std::ceil(facNeed(*c, k));
        for (int g = 0; g < want; g++) {
            if (!findLot(ci, 1, x, y, k)) break;
            addBuilding(ci, BT_FAC, k, (u8)tmax<int>(bs, FAC_DEF[k].minStage), x, y, true);
            c = &C[(size_t)ci];
        }
    }
    int beds = 0;
    for (int g = 0; g < 400 && beds < c->pop + c->pop / 8 + 2; g++) {
        int s = houseStage(*c, c->pop);
        if (level >= 3 && rng.chance(.45f)) s = tmax(1, s - rng.irange(1, stepsOf(level) + 1));
        if (!findLot(ci, 1, x, y, -1)) break;
        addBuilding(ci, BT_HOUSE, 0, (u8)s, x, y, true);
        c = &C[(size_t)ci];
        beds += STAGE_DEF[s].cap;
    }
    cityScan(ci);
    cityCensus(ci);
    cityHome(ci);
    c = &C[(size_t)ci];
    const f32 full = level <= 5 ? 1.f : .83f;
    for (int r = 0; r < RES; r++)
        if (r != R_FRUIT && r != R_MEAT && r != R_FISH)
            c->res[r] =
                tmax(c->res[r], storeGoal(*c, r) * full * (r == R_GRAIN ? .92f : (r == R_WOOD || r == R_STONE ? 1.f : (level >= 3 ? .6f : 0.f))));
    for (int b : c->bld) {
        const Building& q = B[(size_t)b];
        if (q.store < 0) continue;
        const int f = q.kind == F_WATER ? 0 : (q.kind == F_BATTERY ? 1 : (q.kind == F_GAS ? 2 : -1));
        if (f >= 0) c->flow[f] += (f32)S[(size_t)q.store].cap * (level <= 5 ? 1.f : .5f);
    }
    for (int i : c->folk) {
        Person& p = P[(size_t)i];
        goIn(i, p.home >= 0 ? p.home : c->hall);
    }
    cityStore(ci);
    cityCensus(ci);
    cityJobs(ci);
    return ci;
}
int Sim::foundNation(int race, vec2 at, int people, int level) {
    if (nationsAlive() >= MAXN - 8) return -1;
    const int n = newNation(race, newCulture(race, landCulture(at, race)), -1);
    if (n < 0) return -1;
    const int c = readyTown(n, race, at, people, level);
    if (c < 0) {
        N[(size_t)n].alive = false;
        return -1;
    }
    census();
    if (people > 0) succession(n);
    refreshNation(n);
    note(LK_NATION, tick ? 3 : 2, at, n, -1, c);
    return n;
}
void Sim::endNation(int n, int why) {  // why: 0 自然に消えた, それ以外は倒した国+1
    Nation& q = N[(size_t)n];
    if (!q.alive) return;
    const vec2 at = q.capital >= 0 ? heart(C[(size_t)q.capital]) : vec2{(f32)w.w * .5f, (f32)w.h * .5f};
    note(LK_NATION_END, q.peak >= 200 ? 4 : 3, at, n, why > 0 ? why - 1 : -1);
    q.alive = false;
    q.capital = -1;
    q.cities.clear();
    q.founded = month();
    for (size_t a = 0; a < armies.size(); a++)
        if (armies[a].alive && armies[a].nation == n) disband((int)a);
    for (Person& p : P)
        if (p.alive() && p.nation == n && p.city < 0) p.nation = -1;
    if (valid(q.ruler)) X[(size_t)q.ruler.i].title = 0;
    if (valid(q.heir)) X[(size_t)q.heir.i].title = 0;
    for (size_t k = 0; k < wars.size(); k++)
        if (wars[k].alive) {
            std::erase(wars[k].a, n);
            std::erase(wars[k].b, n);
            if (wars[k].a.empty() || wars[k].b.empty()) endWar((int)k, wars[k].a.empty() ? 1 : 0, 2);
        }
    for (int k = 0; k < (int)N.size(); k++) {
        R(n, k) = {};
        R(k, n) = {};
        if (N[(size_t)k].lord == n) N[(size_t)k].lord = -1;
    }
    for (size_t k = 0; k < plots.size(); k++)
        if (plots[k].alive && plots[k].nation == n) endPlot((int)k, 4);
    zoneDirty = true;
    for (const City& c : C)
        if (c.alive && c.founder == n)
            for (int i : c.folk)
                if (P[(size_t)i].adult() && rng.chance(q.dynasty && X[(size_t)i].fam == q.dynasty ? .8f : .2f)) addTrait(i, 135);  // 故国をなくした
}

void Sim::refreshNation(int ni) {  // 技術・文化・信仰・世界遺産・道の効果をまとめる
    Nation& n = N[(size_t)ni];
    std::fill(std::begin(n.fx), std::end(n.fx), 0.f);
    for (int t = 0; t < TECHS; t++)
        if (n.techs >> t & 1) n.fx[TECH_DEF[t].fx] += TECH_DEF[t].val;
    if (n.culture >= 0) {
        const CultDef& d = CULT_DEF[cultures[(size_t)n.culture].kind];
        n.fx[d.fx] += d.v;
        n.fx[d.fx2] += d.v2;
    }
    if (n.religion >= 0) {
        const CultDef& d = FAITH_DEF[religions[(size_t)n.religion].kind];
        n.fx[d.fx] += d.v;
        n.fx[d.fx2] += d.v2;
    }
    for (int c : n.cities)
        for (int b : C[(size_t)c].bld) {
            const Building& u = B[(size_t)b];
            if (u.type != BT_WONDER || !u.done) continue;
            switch ((Wonder)u.kind) {
                case Wonder::GreatLibrary: n.fx[FX_LORE] += .30f; break;
                case Wonder::Observatory: n.fx[FX_LORE] += .25f; break;
                case Wonder::WorldTree: n.fx[FX_FARM] += .30f; break;
                case Wonder::SunColossus: n.fx[FX_JOY] += .12f; break;
                case Wonder::HangingGarden: n.fx[FX_JOY] += .20f; break;
                case Wonder::OrbitalLift:
                    n.fx[FX_TRADE] += .60f;
                    n.fx[FX_BUILD] += .3f;
                    break;
                case Wonder::RiftGate:
                    n.fx[FX_SPEED] += .4f;
                    n.fx[FX_TRADE] += .4f;
                    break;
                case Wonder::ArkRocket: n.fx[FX_LORE] += .5f; break;
                default: break;
            }
        }
    static const std::pair<u8, u8> LINK[] = {{WX_TRADE, FX_TRADE}, {WX_MEDIC, FX_HEALTH}, {WX_GUARD, FX_DEF}, {WX_ATK, FX_ATK}, {WX_SPEED, FX_SPEED},
        {WX_FAITH, FX_FAITH}, {WX_CULT, FX_JOY}};
    for (auto& e : LINK) n.fx[e.second] += tmin(2.f, n.wfx[e.first] * .05f);
    n.name = n.base + GOV_DEF[(int)n.gov].suffix;
    topLevel = 1;
    for (const Nation& o : N)
        if (o.alive) topLevel = tmax<int>(topLevel, o.level);
    zoneDirty = true;
}

// ------------------------------------------------------------ 治める人
void Sim::crown(int ni, int i, int how) {
    Nation& n = N[(size_t)ni];
    if (valid(n.ruler) && n.ruler.i != i) {
        X[(size_t)n.ruler.i].title = 0;
        refreshLook(n.ruler.i);
    }
    if (valid(n.heir)) {
        if (n.heir.i != i && X[(size_t)n.heir.i].title == (u8)Title::Heir) X[(size_t)n.heir.i].title = 0;
        n.heir = {};
    }
    PersonX& x = X[(size_t)i];
    Person& p = P[(size_t)i];
    if (p.army >= 0) {
        std::erase(armies[(size_t)p.army].men, i);
        p.army = -1;
        p.veh = 0;
        p.flags &= (u16)~PF_ABOARD;
    }
    if (n.capital >= 0 && p.city != n.capital) {
        joinCity(i, n.capital);
        if (p.at >= 0 && C[(size_t)n.capital].hall >= 0) goIn(i, C[(size_t)n.capital].hall);
    }
    n.ruler = ref(i);
    n.rulerSince = n.lastVote = month();
    n.rulers++;
    n.dynasty = x.fam;
    x.title = (u8)Title::Ruler;
    x.renown = (u16)tmin(60000, x.renown + 40);
    remember(i, Mem::Crowned, 60, (u32)nameN(ni));
    if (p.adult()) {
        dropWork(i);
        p.job = (u8)Job::Clerk;
    }
    refreshLook(i);
    if (n.rulers > 1) note(LK_CROWN, 2 + (n.rank >= Rank::Great), p.inside() ? B[(size_t)p.at].door() : p.pos, ni, -1, n.capital, i, -1, how);
}
void Sim::succession(int ni) {
    Nation& n = N[(size_t)ni];
    if (n.capital < 0) return;
    const Gov g = n.gov;
    const int sr = rule(RU_SUCC, ni, n.race);
    const u32 last = n.ruler.uid;
    const bool blood = sr == 1 || (sr == 0 && g <= Gov::Empire && n.rulers > 0),
               vote = sr == 2 || (sr == 0 && g >= Gov::Republic && g != Gov::Theocracy), fist = sr == 3;
    if (blood) {
        if (valid(n.heir) && P[(size_t)n.heir.i].nation == ni) {
            crown(ni, n.heir.i);
            return;
        }
        int best = -1;
        f32 bs = 0;
        for (int c : n.cities)
            for (int i : C[(size_t)c].folk) {
                const PersonX& x = X[(size_t)i];
                const Person& p = P[(size_t)i];
                f32 s = 0;
                if (last && (x.father == last || x.mother == last))
                    s = 1000;
                else if (n.dynasty && x.fam == n.dynasty && p.uid != last)
                    s = 300 + (f32)x.stat[S_CHA];
                if (s <= 0) continue;
                s += tmin(60.f, ageY(p)) + (p.adult() ? 100.f : 0.f);
                if (s > bs) {
                    bs = s;
                    best = i;
                }
            }  // 子ども → 同じ家の人
        if (best >= 0) {
            crown(ni, best);
            return;
        }
    }
    int best = -1;
    f32 bs = -1e9f;
    for (int c : n.cities)
        for (int i : C[(size_t)c].folk) {
            const Person& p = P[(size_t)i];
            const PersonX& x = X[(size_t)i];
            if (!p.adult() || p.uid == last || ageY(p) > lifespan(i) * .85f) continue;
            f32 s = (f32)x.stat[S_CHA] * 1.6f + (f32)x.stat[S_INT] + (f32)x.skill[K_LEAD] * .4f + (f32)tmin<int>(x.renown, 400) * .08f
                + (f32)axisOf(i, X_AMBI) * .15f + rng.f() * 8.f;
            if (fist || g == Gov::Tribe) s += (f32)x.stat[S_STR] * 1.4f + (f32)tmin<int>(x.kills, 20);
            if (g == Gov::Theocracy) s += p.job == (u8)Job::Priest ? 40.f : 0.f;
            if (g == Gov::Merchant) s += (f32)tmin(x.money, 600) * .12f;
            if (g == Gov::Technocracy) s += (f32)x.stat[S_INT] * 3;
            if (x.title == (u8)Title::Mayor || x.title == (u8)Title::General) s += 12;
            if (s > bs) {
                bs = s;
                best = i;
            }
        }
    if (best < 0) return;
    const bool crisis = blood && n.rulers > 0 && X[(size_t)best].fam != n.dynasty;
    crown(ni, best, vote ? 1 : (fist ? 2 : 0));
    if (crisis)
        for (int c : n.cities)
            if (c != n.capital) C[(size_t)c].loyalty = tmax(0.f, C[(size_t)c].loyalty - 16.f);  // 血筋が途絶え、国が揺れる
}

// ------------------------------------------------------------ 国力の調査 (月 1 回)
void Sim::census() {
    automaN = 0;
    for (const City& c : C)
        if (c.alive)
            for (u16 q : c.automa) automaN += q;
    f32 tot = 0;
    int al = 0;
    for (Nation& n : N) {
        if (!n.alive) continue;
        al++;
        n.pop = n.soldiers = 0;
        f32 joy = 0, eq = 0, econ = 0;
        int adults = 0, giants = 0, men = 0;
        for (int c : n.cities) {
            const City& k = C[(size_t)c];
            n.pop += k.pop;
            n.soldiers += k.soldiers;
            adults += k.adults;
            giants += k.automa[7];
            joy += k.joy * (f32)k.pop;
            econ += k.gold * .3f + k.wealth * (f32)k.pop * .5f;
            int m = 0;
            for (size_t z = 0; z < k.folk.size() && m < 6; z += 1 + k.folk.size() / 24) {
                const int i = k.folk[z];
                if (P[(size_t)i].job == (u8)Job::Soldier) {
                    eq += itemPower(E_WEAPON, X[(size_t)i].gear[0]) * .5f;
                    m++;
                    men++;
                }
            }
        }
        n.joy = n.pop ? joy / (f32)n.pop : 50.f;
        n.peak = tmax(n.peak, n.pop);
        n.econ = econ + n.gold;
        const f32 lv = std::pow(1.34f, (f32)n.level - 1.f);
        n.army = (((f32)n.soldiers * (1.f + tmin(2.f, eq / tmax(1.f, (f32)men) * .06f)) + (f32)adults * .10f) * lv + (f32)giants * 400.f)
            * n.fxOf(FX_ATK) * GOV_DEF[(int)n.gov].army;
        n.power = n.army * .55f + (f32)n.pop * .35f * (1.f + (f32)n.level * .22f) + n.econ * .02f;
        tot += n.power;
    }
    const f32 avg = al ? tot / (f32)al : 1.f;
    for (Nation& n : N)
        if (n.alive) {
            n.share = n.power / tmax(1.f, tot);
            const f32 r = n.power / tmax(1.f, avg), wp = (f32)n.pop / tmax(1.f, (f32)pop);
            const bool many = n.cities.size() > 1;
            n.rank = wp >= .22f && n.share >= .30f && r >= 1.5f && al >= 3
                ? Rank::Hegemon
                : (many && r >= 1.35f && n.share >= .10f
                          ? Rank::Great
                          : (r >= .7f && (many || n.pop > 150) ? Rank::Middle : (many || n.pop > 90 ? Rank::Small : Rank::CityState)));
        }
}
f32 Sim::winChance(int a, int b) const {
    auto str = [&](int n, int foe) {
        f32 s = N[(size_t)n].army;
        for (int k = 0; k < (int)N.size(); k++)
            if (k != n && k != foe && N[(size_t)k].alive && ally(n, k) && !ally(foe, k)) s += N[(size_t)k].army * .5f;
        return tmax(.5f, s);
    };
    const f32 x = std::pow(str(a, b), 1.7f),
              y = std::pow(str(b, a) * 1.2f * N[(size_t)b].fxOf(FX_DEF) / tmax(1.f, N[(size_t)a].fxOf(FX_DEF) * .9f), 1.7f);
    return x / (x + y);
}
void Sim::gapsOf(int ni, std::vector<Gap>& out) const {  // ほかの国それぞれと、一番近い街どうしの距離
    out.assign(N.size(), {});
    for (int c : N[(size_t)ni].cities) {
        const City& p = C[(size_t)c];
        for (int j = 0; j < (int)C.size(); j++) {
            const City& q = C[(size_t)j];
            if (!q.alive || q.nation < 0 || q.nation == ni) continue;
            const f32 d = (f32)(sq(p.cx - q.cx) + sq(p.cy - q.cy));
            Gap& g = out[(size_t)q.nation];
            if (d < g.d) g = {d, c, j};
        }
    }
    for (Gap& g : out)
        if (g.a >= 0) g.d = std::sqrt(g.d);
}

// ------------------------------------------------------------ 方針: 国の大きさと、置かれた状況から選ぶ
void Sim::chooseStrategy(int ni) {
    Nation& n = N[(size_t)ni];
    struct Sc {
        f32 v = 0;
        std::vector<Why> w;
    } s[STRATS];
    auto add = [&](Strat k, f32 v, WhyK y, i32 who = 0) {
        s[(int)k].v += v;
        if (v > 2.5f && y != Y_NONE) s[(int)k].w.push_back({(u8)y, v, who});
    };
    const int ri = valid(n.ruler) ? n.ruler.i : -1;
    auto ax = [&](Axis a) { return ri >= 0 ? (f32)axisOf(ri, a) : 0.f; };
    const i32 rn = ri >= 0 ? nameP(ri) : 0;
    const bool small = n.rank <= Rank::Small, mid = n.rank == Rank::Middle, great = n.rank >= Rank::Great;
    std::vector<Gap> gap;
    gapsOf(ni, gap);
    f32 th = 0, win = 0, food = 0, loy = 0, lp = 0;
    int by = -1, prey = -1, near = 0, partners = 0, lord = -1, lost = -1;
    for (int k = 0; k < (int)N.size(); k++) {
        if (k == ni || !N[(size_t)k].alive || !(R(ni, k).pact & PA_MET)) continue;
        const Nation& o = N[(size_t)k];
        const f32 nr = sat(1.35f - gap[(size_t)k].d / (150.f + (f32)n.level * 10.f)), ho = clamp(1.f - (R(k, ni).op + 20.f) / 90.f, .1f, 1.6f);
        const f32 t = o.army / tmax(1.f, n.army) * nr * ho * (atWar(ni, k) ? 1.6f : (ally(ni, k) ? .1f : 1.f));
        if (t > th) {
            th = t;
            by = k;
        }
        if (R(ni, k).pact & PA_TRADE) partners++;
        if (nr > .2f && !ally(ni, k)) {
            const f32 wc = winChance(ni, k);
            if (wc > win) {
                win = wc;
                prey = k;
            }
        }
        if (o.army > n.army * 2.f && !atWar(ni, k) && R(k, ni).op > -30 && R(ni, k).op > -25 && o.power > lp) {
            lp = o.power;
            lord = k;
        }
    }
    for (const War& v : wars)
        if (v.alive) near++;
    for (int c : n.cities) {
        food += C[(size_t)c].foodMonths * (f32)C[(size_t)c].pop;
        loy += C[(size_t)c].loyalty;
    }
    loy /= tmax(1.f, (f32)n.cities.size());
    food /= tmax(1.f, (f32)n.pop);
    for (size_t c = 0; c < C.size(); c++)
        if (C[c].alive && C[c].founder == ni && C[c].nation != ni) lost = (int)c;
    int fr = 0, ln = 0;
    if (n.capital >= 0)
        for (int k = 0; k < 40; k++) {
            const City& c = C[(size_t)n.cities[rng.below((u32)n.cities.size())]];
            const int x = c.cx + rng.irange(-85, 85), y = c.cy + rng.irange(-85, 85);
            if (!w.in(x, y)) continue;
            const int t = w.at(x, y);
            if (w.land(t) && !w.water(t) && !w.hill(t)) {
                ln++;
                if (!zone[(size_t)((y / ZONE) * (w.w / ZONE) + x / ZONE)]) fr++;
            }
        }
    n.freeLand = ln > 6 ? (f32)fr / 40.f : 0.f;
    n.threat = th;
    n.threatBy = by;
    n.prey = prey;
    n.lost = lost;
    const i32 tn = by >= 0 ? nameN(by) : 0;
    // 国の大きさ
    if (small) {
        add(Strat::Fortress, 9, Y_SMALLWALL);
        add(Strat::Alliance, 11, Y_SMALLTIE);
        add(Strat::Trade, 10, Y_SMALLTRADE);
        add(Strat::Neutral, 7, Y_SMALLCALM);
        add(Strat::Protection, 4, Y_SHELTER);
        add(Strat::Expand, n.cities.size() < 3 ? 9.f : 2.f, Y_MORETOWN);
        add(Strat::Conquest, -10, Y_NONE);
    }
    if (mid) {
        add(Strat::Alliance, 7, Y_MIDTIE);
        add(Strat::Expand, 6, Y_MIDGROW);
        add(Strat::Science, 6, Y_MIDLORE);
    }
    if (n.rank == Rank::Great) {
        add(Strat::Conquest, 7, Y_BIGARMY);
        add(Strat::Hegemony, 15, Y_BIGTOP);
        add(Strat::Science, 7, Y_BIGLORE);
    }
    if (n.rank == Rank::Hegemon) {
        add(Strat::Hegemony, 40, Y_HEGEMON);
        add(Strat::Welfare, 8, Y_BIGUNITE);
    }
    if (!great) add(Strat::Hegemony, -60, Y_NONE);
    if (n.level == MAX_LEVEL) add(Strat::Science, 9, Y_FUTURE);
    // おびやかす国
    const f32 t1 = sat((th - .7f) / 1.4f);
    if (by >= 0) {
        add(Strat::Fortress, t1 * 24, Y_FEAR, tn);
        add(Strat::Alliance, t1 * 19, Y_ALONE, tn);
        if (small || mid) add(Strat::Protection, lord >= 0 ? sat((th - 1.5f) / 2.f) * 34.f : -60.f, Y_HELPME, tn);
        add(Strat::Expand, -t1 * 12, Y_NONE);
        add(Strat::Welfare, -t1 * 8, Y_NONE);
    }
    if (n.lord >= 0) add(Strat::Protection, 16, Y_UNDER, nameN(n.lord));
    if (great || lord < 0) add(Strat::Protection, -60, Y_NONE);
    // 治める人の性格
    if (ri >= 0) {
        const f32 a = ax(X_AGGR), m = ax(X_AMBI), so = ax(X_SOCI), cu = ax(X_CURI), fa = (mul(ri, M_FAITH) - 1.f) * 40.f,
                  tr = (mul(ri, M_TRADE) - 1.f) * 40.f;
        add(Strat::Conquest, a * .26f + m * .14f, Y_WARLIKE, rn);
        add(Strat::Revanche, a * .12f, Y_SHAME, rn);
        add(Strat::Hegemony, m * .16f, Y_AMBITION, rn);
        add(Strat::Expand, m * .16f + cu * .06f, Y_DREAM, rn);
        add(Strat::Alliance, so * .16f, Y_TALKER, rn);
        add(Strat::Trade, so * .10f + tr, Y_TRADER, rn);
        add(Strat::Science, cu * .18f + ((f32)X[(size_t)ri].stat[S_INT] - 11.f) * 1.1f, Y_SCHOLAR, rn);
        add(Strat::Welfare, -a * .10f + so * .05f, Y_KIND, rn);
        add(Strat::Neutral, -a * .12f, Y_PEACE, rn);
        add(Strat::Mission, fa, Y_DEVOUT, rn);
        add(Strat::Fortress, -a * .05f - cu * .06f, Y_WARY, rn);
    }
    // 暮らしと民の心
    if (food < 2.f) {
        add(Strat::Welfare, (2.f - food) * 9.f, Y_HUNGRY);
        add(Strat::Conquest, (1.5f - food) * 4.f, Y_RICHLAND);
    }
    add(Strat::Welfare, (58.f - n.joy) * .5f, Y_UNHAPPY);
    add(Strat::Welfare, n.tired * .35f, Y_TIRED);
    add(Strat::Welfare, (48.f - loy) * .5f, Y_LOOSE);
    add(Strat::Conquest, -n.tired * .6f, Y_NONE);
    add(Strat::Trade, tmin(14.f, (f32)partners * 2.2f), Y_PARTNERS);
    add(Strat::Welfare, 6, Y_ROOTS);
    add(Strat::Expand, rule(RU_NEWCITY, ni, n.race) != 2 ? n.freeLand * 34.f - 4.f : -60.f, Y_EMPTY);
    const int back = topLevel - n.level;
    add(Strat::Science, back > 0 ? 6.f + (f32)back * 3.f : 4.f, back > 0 ? Y_BEHIND : Y_LEAD);
    // 力関係・恨み・信仰
    if (prey >= 0)
        add(Strat::Conquest, (win - .58f) * 58.f, Y_CANWIN, nameN(prey));
    else
        add(Strat::Conquest, -20, Y_NONE);
    if (lost >= 0) {
        const int h = C[(size_t)lost].nation;
        add(Strat::Revanche, 15.f + R(ni, h).grudge * .2f + (winChance(ni, h) - .45f) * 44.f, Y_TAKEBACK, nameC(lost));
    } else
        add(Strat::Revanche, -99, Y_NONE);
    add(Strat::Neutral, tmin(12.f, (f32)near * 4.f), Y_WARSNEAR);
    add(Strat::Mission, n.religion >= 0 ? (n.gov == Gov::Theocracy ? 22.f : 1.f) : -99.f, Y_CREED);
    constexpr Strat OWN[art::RACES] = {
        Strat::Expand, Strat::Science, Strat::Fortress, Strat::Conquest, Strat::Mission, Strat::Trade, Strat::Trade, Strat::Science};
    add(OWN[n.race], 6, Y_NATURE);
    s[(int)Strat::Conquest].v += (AGE_DEF[(int)age].aggr - 1.f) * 22.f;
    s[(int)n.strat].v += 7.f;
    // ルールで選べない方針は候補から外す
    if (rule(RU_WAR, ni, n.race) != 0 || rule(RU_INVADE, ni, n.race) == 2)
        for (Strat k : {Strat::Conquest, Strat::Revanche}) s[(int)k].v -= 90;
    if (rule(RU_INVADE, ni, n.race) == 1) s[(int)Strat::Conquest].v -= 90;
    if (rule(RU_WAR) == 2) s[(int)Strat::Fortress].v -= 60;
    if (rule(RU_ALLY) == 1) s[(int)Strat::Alliance].v -= 80;
    if (rule(RU_VASSAL) == 1) s[(int)Strat::Protection].v -= 80;
    if (rule(RU_TRADE) == 2) s[(int)Strat::Trade].v -= 80;
    if (n.order >= 0) {
        const bool doubt = rule(RU_ORACLE) == 0 && ri >= 0 && mul(ri, M_FAITH) < .95f;
        add((Strat)n.order, doubt ? 30.f : 90.f, doubt ? Y_DOUBT : Y_ORACLE);
    }
    int o[STRATS];
    for (int k = 0; k < STRATS; k++) {
        o[k] = k;
        s[k].v += rng.f() * 3.f;
    }
    std::sort(o, o + STRATS, [&](int a, int b) { return s[a].v != s[b].v ? s[a].v > s[b].v : a < b; });
    for (int k = 0; k < 3; k++) {
        n.alt[k] = (u8)o[k];
        n.altS[k] = (u8)clamp(s[o[k]].v + 20.f, 0.f, 255.f);
    }
    n.why = std::move(s[o[0]].w);
    std::stable_sort(n.why.begin(), n.why.end(), [](const Why& a, const Why& b) { return a.v > b.v; });
    if (n.why.size() > 4) n.why.resize(4);
    if ((Strat)o[0] != n.strat) {
        n.strat = (Strat)o[0];
        n.stratSince = month();
    }
    n.draft = clamp(.05f + t1 * .06f + (great ? .015f : 0.f), .04f, .16f);
    n.tax = clamp(.16f + (n.gold < 10 ? .04f : 0.f) + (n.strat == Strat::Conquest || n.strat == Strat::Hegemony ? .05f : 0.f)
                    - (n.strat == Strat::Welfare ? .05f : 0.f) - (loy < 40 ? .05f : 0.f),
                .06f, .35f)
        * GOV_DEF[(int)n.gov].tax;
}

// ------------------------------------------------------------ 外交
void Sim::ally2(int a, int b, bool on) {
    if (a < 0 || b < 0 || a == b) return;
    for (int k = 0; k < 2; k++) {
        Rel& r = k ? R(a, b) : R(b, a);
        if (on)
            r.pact |= PA_ALLY | PA_MET;
        else
            r.pact &= (u8)~PA_ALLY;
        r.since = month();
    }
}
void Sim::vassal(int a, int lord, bool on) {
    if (a < 0 || lord < 0 || a == lord) return;
    Nation& n = N[(size_t)a];
    if (!on) {
        R(a, lord).pact &= (u8)~PA_VASSAL;
        if (n.lord == lord) n.lord = -1;
        return;
    }
    if (n.lord >= 0) R(a, n.lord).pact &= (u8)~PA_VASSAL;
    for (Nation& k : N)
        if (k.lord == a) k.lord = -1;
    R(a, lord).pact |= PA_VASSAL | PA_MET;
    R(lord, a).pact |= PA_MET;
    n.lord = lord;
}
static bool in(const std::vector<i32>& v, int k) { return std::find(v.begin(), v.end(), k) != v.end(); }
int Sim::warOf(int a, int b) const {
    for (size_t k = 0; k < wars.size(); k++)
        if (wars[k].alive && ((in(wars[k].a, a) && in(wars[k].b, b)) || (in(wars[k].a, b) && in(wars[k].b, a)))) return (int)k;
    return -1;
}
void Sim::joinWar(int wi, int n, bool sideA) {
    War& v = wars[(size_t)wi];
    auto& me = sideA ? v.a : v.b;
    auto& foe = sideA ? v.b : v.a;
    if (in(me, n) || in(foe, n)) return;
    me.push_back(n);
    N[(size_t)n].lastWar = month();
    for (int f : foe) {
        for (int k = 0; k < 2; k++) {
            Rel& r = k ? R(n, f) : R(f, n);
            r.pact = (u8)((r.pact & ~(PA_TRADE | PA_PEACE | PA_ALLY)) | PA_WAR | PA_MET);
            r.truce = 0;
        }
        vassal(n, f, false);
        vassal(f, n, false);
        opinion(n, f, -30);
        opinion(f, n, -30);
    }
}
bool Sim::declareWar(int a, int b, int goal, int cause) {
    if (a < 0 || b < 0 || a == b || !N[(size_t)a].alive || !N[(size_t)b].alive || atWar(a, b) || rule(RU_WAR) == 2) return false;
    size_t wi = 0;
    while (wi < wars.size() && wars[wi].alive) wi++;
    if (wi == wars.size()) wars.emplace_back();
    War v;
    v.alive = true;
    v.start = month();
    v.goal = goal;
    v.cause = cause;
    v.name = N[(size_t)a].base + "・" + N[(size_t)b].base + "戦争";
    v.a.push_back(a);
    const vec2 at = N[(size_t)b].capital >= 0 ? heart(C[(size_t)N[(size_t)b].capital]) : vec2{};
    v.log = note(LK_WAR, 4, at, a, b, goal, -1, -1, cause);
    wars[wi] = std::move(v);
    N[(size_t)a].lastWar = month();
    joinWar((int)wi, b, false);
    for (int k = 0; k < (int)N.size(); k++) {  // 同盟国が、どちらかの側に立つ
        if (k == a || k == b || !N[(size_t)k].alive || N[(size_t)k].strat == Strat::Neutral || rule(RU_WAR, k) == 2) continue;
        const bool fa = ally(k, a), fb = ally(k, b);
        if (fa == fb) continue;
        const bool must = N[(size_t)k].lord == (fa ? a : b) || (fb && N[(size_t)b].lord == k);
        if (must || rng.chance(fb ? .78f : .42f))
            joinWar((int)wi, k, fa);
        else if (fb) {
            ally2(k, b, false);
            opinion(b, k, -30);
            note(LK_ALLY_END, 2, at, k, b);
        }
    }
    zoneDirty = true;
    return true;
}
void Sim::endWar(int wi, int winner, int how) {  // how: 0 話し合い 1 降伏 2 相手の滅亡 3 目的を果たした
    War& v = wars[(size_t)wi];
    if (!v.alive) return;
    v.alive = false;
    const int la = v.a.empty() ? -1 : v.a[0], lb = v.b.empty() ? -1 : v.b[0];
    for (int a : v.a)
        for (int b : v.b) {
            const bool other = warOf(a, b) >= 0;
            for (int k = 0; k < 2; k++) {
                Rel& r = k ? R(a, b) : R(b, a);
                if (!other) r.pact &= (u8)~PA_WAR;
                r.truce = month() + YM * 10;
                r.grudge = tmin(100.f, r.grudge + ((k ? 0 : 1) == winner ? 4.f : 20.f));
                r.op = tmax(r.op, -45.f);
            }
        }
    if (winner >= 0 && la >= 0 && lb >= 0) {
        const int W = winner == 0 ? la : lb, O = winner == 0 ? lb : la;
        Nation &p = N[(size_t)W], &q = N[(size_t)O];
        if (p.alive && q.alive) {
            const f32 g = rule(RU_LOOT) == 0 ? q.gold * .35f : 0.f;
            q.gold -= g;
            p.gold += g;
            if (rule(RU_VASSAL) == 0 && q.power < p.power * .45f && (p.strat == Strat::Hegemony || p.strat == Strat::Conquest) && rng.chance(.7f)) {
                vassal(O, W, true);
                note(LK_VASSAL, 3, {}, O, W, -1, -1, -1, 0, v.log);
            }
            for (int c : p.cities) C[(size_t)c].loyalty = tmin(100.f, C[(size_t)c].loyalty + 8.f);
        }
    }
    for (Army& a : armies)
        if (a.alive && a.war == wi) {
            a.war = -1;
            if (a.state != AR_SETTLE) {
                a.state = AR_BACK;
                a.route.clear();
                a.target = -1;
            }
        }
    for (City& c : C)
        if (c.alive && c.siegeBy >= 0 && !atWar(c.siegeBy, c.nation)) {
            c.siegeBy = -1;
            c.siege = 0;
        }
    if (how != 2 && la >= 0 && lb >= 0) {
        const int cp = N[(size_t)la].capital;
        note(LK_PEACE, 3, cp >= 0 ? heart(C[(size_t)cp]) : vec2{}, la, lb, -1, -1, -1, winner < 0 ? 0 : winner + 1, v.log);
    }
    zoneDirty = true;
}
void Sim::makePeace(int a, int b) {
    const int k = warOf(a, b);
    if (k >= 0) endWar(k, -1, 0);
    for (int g = 0; g < 2; g++) {
        Rel& r = g ? R(a, b) : R(b, a);
        r.pact = (u8)((r.pact & ~PA_WAR) | PA_PEACE | PA_MET);
        r.truce = month() + YM * 14;
        r.op = tmax(r.op, 10.f);
    }
}

void Sim::diplomacy(int ni) {
    Nation& n = N[(size_t)ni];
    if (n.capital < 0) return;
    const int M = (int)N.size();
    int allies = 0, myWars = 0, heg = -1;
    for (int k = 0; k < M; k++)
        if (N[(size_t)k].alive) {
            if (R(ni, k).pact & PA_ALLY) allies++;
            if (atWar(ni, k)) myWars++;
            if (N[(size_t)k].rank == Rank::Hegemon) heg = k;
        }
    const int ri = valid(n.ruler) ? n.ruler.i : -1;
    const f32 aggr = ri >= 0 ? (f32)axisOf(ri, X_AGGR) : 0.f, amb = ri >= 0 ? (f32)axisOf(ri, X_AMBI) : 0.f;
    const vec2 home = heart(C[(size_t)n.capital]);
    std::vector<Gap> gaps;
    gapsOf(ni, gaps);
    const int rr = rule(RU_RACE);
    struct Tg {
        int n, city, cause;
        f32 s;
    } best{-1, -1, 0, 0};
    for (int k = 0; k < M; k++) {
        if (k == ni || !N[(size_t)k].alive || N[(size_t)k].capital < 0) continue;
        Nation& o = N[(size_t)k];
        Rel &a = R(ni, k), &b = R(k, ni);
        const Gap& gp = gaps[(size_t)k];
        const f32 gap = gp.d;
        if (!(a.pact & PA_MET)) {
            if (gap < 100.f + (f32)tmax(n.level, o.level) * 34.f) {
                a.pact |= PA_MET;
                b.pact |= PA_MET;
                a.since = b.since = month();
                a.op = (n.race == o.race ? 14.f : -4.f) + rng.range(-10, 10);
                b.op = a.op + rng.range(-6, 6);
            }
            continue;
        }
        bool common = false;
        for (int z = 0; z < M && !common; z++) common = N[(size_t)z].alive && atWar(ni, z) && atWar(k, z);
        f32 to = (n.race == o.race ? 12.f : -5.f) + (n.culture == o.culture ? 9.f : -2.f)
            + (n.religion >= 0 && o.religion >= 0 ? (n.religion == o.religion ? 12.f : (n.strat == Strat::Mission ? -14.f : -7.f)) : 0.f)
            - (gap < 60 ? 9.f : 0.f) - 13.f * sat(o.power / tmax(1.f, n.power) - 1.2f) + ((a.pact & PA_TRADE) ? 14.f : 0.f)
            + ((a.pact & PA_ALLY) ? 26.f : 0.f) + (common ? 24.f : 0.f) - a.grudge * .6f + (n.lord == k ? 12.f : 0.f)
            + (o.strat == Strat::Conquest ? -10.f : (o.strat == Strat::Trade || o.strat == Strat::Welfare || o.strat == Strat::Neutral ? 5.f : 0.f))
            + (heg >= 0 && heg != ni && heg != k ? 13.f : 0.f) - (k == heg ? 12.f : 0.f) - aggr * .08f + AGE_DEF[(int)age].joy;
        if (rr == 1)
            to += 45;
        else if (rr == 2 && n.race != o.race)
            to -= 70;
        a.op += (clamp(to, -100.f, 100.f) - a.op) * .12f;
        a.grudge *= .985f;
        if (atWar(ni, k)) continue;
        if (rule(RU_TRADE) != 2) {
            if (!(a.pact & PA_TRADE) && a.op > 4 && b.op > 0 && gap < 160.f + (f32)n.level * 25.f && (rule(RU_TRADE) == 0 || (a.pact & PA_ALLY))) {
                a.pact |= PA_TRADE;
                b.pact |= PA_TRADE;
                note(LK_TRADE, 1, home, ni, k);
            } else if ((a.pact & PA_TRADE) && a.op < -28) {
                a.pact &= (u8)~PA_TRADE;
                b.pact &= (u8)~PA_TRADE;
            }
        }
        if (!(a.pact & PA_PEACE) && a.op > 20 && b.op > 14 && n.strat != Strat::Conquest) {
            a.pact |= PA_PEACE;
            b.pact |= PA_PEACE;
        } else if ((a.pact & PA_PEACE) && a.op < -12) {
            a.pact &= (u8)~PA_PEACE;
            b.pact &= (u8)~PA_PEACE;
        }
        if (rule(RU_ALLY) == 0) {
            const bool fear = n.threatBy >= 0 && n.threatBy != k && (o.threatBy == n.threatBy || heg == n.threatBy);
            const f32 lim = 46.f - (fear ? 24.f : 0.f) - (n.strat == Strat::Alliance ? 10.f : 0.f) - (common ? 14.f : 0.f);
            const int mx = n.strat == Strat::Alliance ? 4 : (n.strat == Strat::Neutral ? 0 : 2);
            if (!(a.pact & PA_ALLY) && allies < mx && a.op > lim && b.op > lim - 6 && o.strat != Strat::Neutral && k != heg) {
                ally2(ni, k, true);
                allies++;
                note(LK_ALLY, 2, home, ni, k);
            } else if ((a.pact & PA_ALLY) && a.op < 6) {
                ally2(ni, k, false);
                note(LK_ALLY_END, 2, home, ni, k);
            }
        }
        if (rule(RU_VASSAL) == 0) {  // 守ってもらう / 従うようにせまる
            if (n.strat == Strat::Protection && n.lord < 0 && o.lord < 0 && o.army > n.army * 2.1f && a.op > -22 && b.op > -28
                && o.rank >= Rank::Middle && rng.chance(.4f)) {
                vassal(ni, k, true);
                opinion(ni, k, 25);
                opinion(k, ni, 20);
                note(LK_VASSAL, 3, home, ni, k);
            } else if (n.strat == Strat::Hegemony && o.lord < 0 && n.army > o.army * 3.6f && gap < 150 && !(a.pact & PA_ALLY) && rng.chance(.12f)) {
                const int z = valid(o.ruler) ? o.ruler.i : -1;
                const f32 pr =
                    .55f - (z >= 0 ? (f32)(axisOf(z, X_AMBI) + axisOf(z, X_AGGR)) * .004f : 0.f) + (o.strat == Strat::Protection ? .3f : 0.f);
                if (rng.chance(pr)) {
                    vassal(k, ni, true);
                    note(LK_VASSAL, 3, home, k, ni);
                } else {
                    opinion(k, ni, -30);
                    opinion(ni, k, -26);
                }
            }
            if (n.lord == k && (n.power > o.power * .8f || a.op < -36)) {
                vassal(ni, k, false);
                opinion(k, ni, -40);
                note(LK_FREE, 3, home, ni, k);
            }
        }
        // 戦いの値ぶみ
        if (rule(RU_WAR, ni, n.race) != 0 || rule(RU_INVADE, ni, n.race) == 2 || (a.pact & (PA_PEACE | PA_ALLY)) || n.lord == k || o.lord == ni
            || a.truce > month())
            continue;
        int lost = -1;
        for (int c : o.cities)
            if (C[(size_t)c].founder == ni) lost = c;
        if (rule(RU_INVADE, ni, n.race) == 1 && lost < 0) continue;
        const f32 win = winChance(ni, k),
                  s = (win - .5f) * 92.f - a.op * .28f + a.grudge * .35f - gap * .11f + aggr * .14f + amb * .07f + (lost >= 0 ? 16.f : 0.f)
            + (n.religion >= 0 && o.religion >= 0 && n.religion != o.religion && n.strat == Strat::Mission ? 12.f : 0.f)
            - (o.lord >= 0 ? N[(size_t)o.lord].army / tmax(1.f, n.army) * 20.f : 0.f);
        const int cause =
            lost >= 0 ? 3 : (n.strat == Strat::Mission ? 5 : (n.freeLand < .08f || n.strat == Strat::Conquest ? 1 : (a.grudge > 40 ? 6 : 0)));
        if (s > best.s) best = {k, lost >= 0 ? lost : gp.b, cause, s};
    }
    if (best.n < 0) return;
    f32 need = n.strat == Strat::Conquest
        ? 20.f
        : (n.strat == Strat::Revanche
                  ? 14.f
                  : (n.strat == Strat::Hegemony ? 27.f : (n.strat == Strat::Mission ? 36.f : (n.strat == Strat::Expand ? 40.f : 58.f))));
    need /= AGE_DEF[(int)age].aggr;
    const int fr = rule(RU_FIGHTER, ni, n.race);
    if (rule(RU_ARMY, ni, n.race) != 0 && fr != 2) return;
    if (myWars >= (n.rank == Rank::Hegemon ? 2 : 1) || n.tired > 30 || n.pop < 70 || (n.soldiers < 6 && fr != 2) || month() - n.lastWar < YM * 8
        || month() - n.founded < YM * 20)
        return;
    if (best.s > need && rng.chance(.45f)) declareWar(ni, best.n, best.city, best.cause);
}
void Sim::think(int n) {
    if (rule(RU_FREE) == 1 && N[(size_t)n].order < 0 && N[(size_t)n].stratSince > N[(size_t)n].founded) {
        diplomacy(n);
        return;
    }
    chooseStrategy(n);
    diplomacy(n);
}

// ------------------------------------------------------------ 戦争の行方 (月 1 回)
void Sim::updateWars() {
    for (size_t k = 0; k < wars.size(); k++) {
        if (!wars[k].alive) continue;
        {
            War& v = wars[k];
            std::erase_if(v.a, [&](int n) { return !N[(size_t)n].alive; });
            std::erase_if(v.b, [&](int n) { return !N[(size_t)n].alive; });
        }
        if (wars[k].a.empty() || wars[k].b.empty()) {
            endWar((int)k, wars[k].a.empty() ? (wars[k].b.empty() ? -1 : 1) : 0, 2);
            continue;
        }
        War& v = wars[k];
        auto none = [&](const std::vector<i32>& s) {
            for (int n : s)
                if (rule(RU_ARMY, n, N[(size_t)n].race) != 2 || rule(RU_FIGHTER, n, N[(size_t)n].race) != 0) return false;
            return true;
        };
        if (rule(RU_WAR) == 2 || none(v.a) || none(v.b)) {
            endWar((int)k, -1, 0);
            continue;
        }  // 軍隊も民兵もない国は、今の国境で講和する
        const f32 yr = (f32)(month() - v.start) / YM;
        f32 ta = 0, tb = 0;
        for (int n : v.a) {
            N[(size_t)n].tired = tmin(100.f, N[(size_t)n].tired + 1.55f);
            ta = tmax(ta, N[(size_t)n].tired);
        }
        for (int n : v.b) {
            N[(size_t)n].tired = tmin(100.f, N[(size_t)n].tired + 1.4f);
            tb = tmax(tb, N[(size_t)n].tired);
        }
        if (v.goal >= 0 && C[(size_t)v.goal].alive && in(v.a, C[(size_t)v.goal].nation) && yr > .5f && rng.chance(.10f)) {
            endWar((int)k, 0, 3);
            continue;
        }
        if (rule(RU_PEACE) == 1) continue;
        f32 end = v.score >= 60 || v.score <= -60 ? .10f : 0.f;
        if (ta > 45 && tb > 35) end += .06f;
        if (yr > 4) end += .06f;
        if (yr > 7) end += .15f;
        if (ta > 75 || tb > 75) end += .08f;
        if (end > 0 && rng.chance(end)) {
            const int win = v.score > 25 ? 0 : (v.score < -25 ? 1 : -1);
            endWar((int)k, win, win < 0 ? 0 : 1);
        }
    }
}

// ------------------------------------------------------------ 文化と信仰
int Sim::newCulture(int race, int kind, int from) {
    size_t k = 0;
    while (k < cultures.size() && cultures[k].alive) k++;
    if (k == cultures.size()) {
        if (k >= 250) return (int)rng.below(250);
        cultures.emplace_back();
    }
    Culture c;
    c.alive = true;
    c.race = (u8)race;
    c.name = cultureName(race, rng.next());
    c.col = nationColor((int)rng.below(200));
    c.born = month();
    c.kind = (u8)(kind >= 0 ? kind % CULTS : (from >= 0 ? cultures[(size_t)from].kind : (int)rng.below(CULTS)));
    cultures[k] = std::move(c);
    return (int)k;
}
int Sim::newReligion(int kind, int city, int from) {  // 神の行いの積み重ねと、世界の出来事が系統を決める
    size_t k = 0;
    while (k < religions.size() && religions[k].alive) k++;
    if (k == religions.size()) {
        if (k >= 200) return -1;
        religions.emplace_back();
    }
    if (kind < 0) {
        f32 t = 0, d[FAITHS];
        for (int i = 0; i < FAITHS; i++) {
            d[i] = .5f + (rule(RU_NOTICE) == 0 ? divine[i] : 0.f);
            if (i == 5) d[i] = automaN > 0 ? d[i] : 0.f;
            t += d[i];
        }
        t *= rng.f();
        kind = 0;
        for (int i = 0; i < FAITHS; i++)
            if ((t -= d[i]) <= 0) {
                kind = i;
                break;
            }
    }
    Religion r;
    r.alive = true;
    r.kind = (u8)kind;
    static const u8 NAT[FAITHS] = {0, 2, 2, 1, 1, 3};
    r.name = religionName(rng.next(), NAT[kind]);
    r.col = nationColor((int)rng.below(200));
    r.born = month();
    r.holy = city;
    r.from = from;
    religions[k] = r;
    if (city >= 0) {  // 街の信心深い人が説きはじめる
        City& c = C[(size_t)city];
        int best = -1;
        f32 bs = -1e9f;
        for (int g = 0; g < 60 && !c.folk.empty(); g++) {
            const int i = c.folk[rng.below((u32)c.folk.size())];
            if (!P[(size_t)i].adult() || (X[(size_t)i].title && X[(size_t)i].title != (u8)Title::Hero)) continue;
            const f32 s = mul(i, M_FAITH) * 30.f + (f32)X[(size_t)i].stat[S_CHA] + (P[(size_t)i].job == (u8)Job::Priest ? 20.f : 0.f);
            if (s > bs) {
                bs = s;
                best = i;
            }
        }
        if (best >= 0) {
            X[(size_t)best].title = (u8)Title::Prophet;
            X[(size_t)best].religion = (i32)k;
            X[(size_t)best].renown = (u16)tmin(60000, X[(size_t)best].renown + 60);
            if (!X[(size_t)best].epi) X[(size_t)best].epi = 3;
            refreshLook(best);
        }
        for (int i : c.folk)
            if (X[(size_t)i].religion < 0 ? rng.chance(.35f) : rng.chance(from >= 0 ? .5f : .2f)) X[(size_t)i].religion = (i32)k;
        emit(Ev::Ring, heart(c), 1, 2.5f, r.col);
        if (from >= 0)
            noteW(LK_SECT, 3, heart(c), c.nation, city, r.name, religions[(size_t)from].name);
        else
            noteW(LK_FAITH, 3, heart(c), c.nation, city, r.name);
    }
    return (int)k;
}
void Sim::faithMonth(int ni) {
    Nation& n = N[(size_t)ni];
    const bool fo = rule(RU_FAITH) == 0, cu = rule(RU_CULT) == 0;
    const int ms = rule(RU_MISSION);
    for (int ci : n.cities) {
        City& c = C[(size_t)ci];
        if (c.folk.empty()) continue;
        int cr[200] = {}, cc[250] = {}, nr = 0, seen = 0;
        const size_t st = 1 + c.folk.size() / 40;
        for (size_t k = rng.below((u32)st); k < c.folk.size(); k += st) {
            const int i = c.folk[k];
            PersonX& x = X[(size_t)i];
            seen++;
            if (x.religion >= 0) {
                cr[x.religion]++;
                nr++;
            }
            if (x.culture >= 0) cc[x.culture]++;
            const f32 fk = mul(i, M_FAITH);
            if (fo && c.religion >= 0 && x.religion != c.religion && rng.chance((x.religion < 0 ? .10f : .02f) * fk * (.5f + c.svc[SV_FAITH])))
                x.religion = c.religion;
            if (cu && x.culture != c.culture && rng.chance(.012f / lenK())) x.culture = c.culture;
        }
        int br = -1, bv = seen / 4;
        for (int k = 0; k < (int)religions.size() && k < 200; k++)
            if (cr[k] > bv && religions[(size_t)k].alive) {
                bv = cr[k];
                br = k;
            }
        if (br >= 0) c.religion = br;
        br = -1;
        bv = 0;
        for (int k = 0; k < (int)cultures.size() && k < 250; k++)
            if (cc[k] > bv) {
                bv = cc[k];
                br = k;
            }
        if (br >= 0) c.culture = br;
        (void)nr;
        const f32 slow = 1.f / lenK();
        if (cu && n.capital != ci && c.culture == n.culture && c.pop > 70 && month() - c.founded > (i32)(50 * YM * lenK())
            && rng.chance(.0006f * slow)) {
            const int nc = newCulture(c.race, landCulture(heart(c), c.race), c.culture);
            for (int i : c.folk)
                if (rng.chance(.7f)) X[(size_t)i].culture = nc;
            c.culture = nc;
            noteW(LK_CULTURE, 2, heart(c), ni, ci, cultures[(size_t)nc].name + "文化");
        }
        if (fo && c.religion >= 0 && c.pop > 90 && month() - religions[(size_t)c.religion].born > (i32)(50 * YM * lenK())
            && religions[(size_t)c.religion].holy != ci && rng.chance(.0004f * slow)) {
            int al = 0;
            for (auto& r : religions) al += r.alive;
            if (al < 60) c.religion = newReligion(religions[(size_t)c.religion].kind, ci, c.religion);
        }
        if (fo && ms != 2 && c.religion >= 0 && rng.chance(n.strat == Strat::Mission ? .25f : .08f))
            for (int g = 0; g < 6; g++) {
                City& o = C[rng.below((u32)C.size())];
                if (!o.alive || o.religion == c.religion || o.folk.empty() || (ms == 1 && o.nation != ni)
                    || sq(o.cx - c.cx) + sq(o.cy - c.cy) > 150 * 150)
                    continue;
                const int cnt = 1 + (int)o.folk.size() / (n.strat == Strat::Mission ? 20 : 60);
                for (int k = 0; k < cnt; k++) {
                    const int i = o.folk[rng.below((u32)o.folk.size())];
                    if (rng.chance(mul(i, M_FAITH) * .8f)) X[(size_t)i].religion = c.religion;
                }
                break;
            }
    }
    if (n.capital >= 0) {
        const City& c = C[(size_t)n.capital];
        bool ch = false;
        if (c.religion != n.religion && c.religion >= 0) {
            n.religion = c.religion;
            ch = true;
        }
        if (c.culture != n.culture && c.culture >= 0) {
            n.culture = c.culture;
            ch = true;
        }
        if (ch) refreshNation(ni);
    }
}

// ------------------------------------------------------------ 国の 1 か月と 1 年
void Sim::nationMonth(int ni) {
    Nation& n = N[(size_t)ni];
    if (!n.alive) return;
    if (n.cities.empty()) {
        bool host = false;
        for (auto& a : armies) host |= a.alive && a.nation == ni && !a.men.empty();
        if (!host) endNation(ni, 0);
        return;
    }
    if (n.capital < 0 || !C[(size_t)n.capital].alive || C[(size_t)n.capital].nation != ni) {
        int bp = -1;
        for (int c : n.cities)
            if (C[(size_t)c].pop > bp) {
                bp = C[(size_t)c].pop;
                n.capital = c;
            }
    }
    if (!valid(n.ruler) || P[(size_t)n.ruler.i].nation != ni) succession(ni);
    if (n.order >= 0 && month() > n.orderEnd) {
        n.order = -1;
        n.nextThink = month();
    }  // 神託の期限が切れて、また自分で考える
    n.tired = tmax(0.f, n.tired - .75f);
    n.gold *= .997f;
    if (n.lord >= 0) {
        if (!N[(size_t)n.lord].alive)
            n.lord = -1;
        else {
            const f32 t = n.gold * .02f;
            n.gold -= t;
            N[(size_t)n.lord].gold += t;
        }
    }
    for (int c : n.cities)
        if (n.gold > 40 && C[(size_t)c].gold < 20) {
            const f32 g = tmin(n.gold * .1f, 10.f + (f32)C[(size_t)c].pop * .2f);
            n.gold -= g;
            C[(size_t)c].gold += g;
        }  // 国庫から貧しい街へ
    research(ni);
    faithMonth(ni);
    if (month() % YM == ni % YM) nationYear(ni);
    if (!n.alive) return;
    if (rule(RU_WAR) != 2)
        for (size_t k = 0; k < wars.size(); k++) {
            const War& v = wars[k];
            if (!v.alive || (!in(v.a, ni) && !in(v.b, ni))) continue;
            int cnt = 0, def = -1;
            for (auto& a : armies)
                if (a.alive && a.nation == ni && a.war == (int)k) cnt++;
            for (int c : n.cities)
                if (C[(size_t)c].siegeBy >= 0) def = c;
            if (cnt < 1 + (int)n.cities.size() / 3 && month() - n.lastArmy >= (def >= 0 ? 2 : 6)) raiseArmy(ni, (int)k, def);
        }
    if (month() >= n.nextThink) {
        n.nextThink = month() + rng.irange(4, 7);
        think(ni);
    }
}
void Sim::nationYear(int ni) {
    Nation& n = N[(size_t)ni];
    const Gov old = n.gov;
    const int sr = rule(RU_SUCC, ni, n.race), ri = valid(n.ruler) ? n.ruler.i : -1;
    const bool vote = sr == 2 || (sr == 0 && old >= Gov::Republic && old != Gov::Theocracy);
    n.hist.push_back((f32)n.pop);
    if (n.hist.size() > 400) n.hist.erase(n.hist.begin(), n.hist.begin() + 50);
    if (ri >= 0 && vote && month() - n.lastVote >= YM * 8) {
        n.lastVote = month();
        if (!rng.chance(clamp(.35f + (n.joy - 50.f) * .012f, .1f, .8f))) succession(ni);
    } else if (ri >= 0 && !vote && n.race == (u8)Race::Sylva && month() - n.rulerSince >= YM * 40) {
        note(LK_RETIRE, 2, heart(C[(size_t)tmax(0, n.capital)]), ni, -1, n.capital, ri);
        X[(size_t)ri].title = 0;
        refreshLook(ri);
        succession(ni);
    }  // シルヴァの習わし: 40 年で次の人に譲る
    if (!vote && valid(n.ruler) && !valid(n.heir)) {
        const u32 me = n.ruler.uid;
        int best = -1;
        f32 ba = -1;
        for (int c : n.cities)
            for (int i : C[(size_t)c].folk) {
                const PersonX& x = X[(size_t)i];
                if (x.father != me && x.mother != me) continue;
                const f32 a = ageY(P[(size_t)i]);
                if (a > ba) {
                    ba = a;
                    best = i;
                }
            }
        if (best >= 0) {
            n.heir = ref(best);
            if (!X[(size_t)best].title) X[(size_t)best].title = (u8)Title::Heir;
        }
    }
    // 治め方は、文明と出来事で変わる
    if (!rng.chance(.045f)) return;
    Gov to = old;
    const f32 z = rng.f();
    if (n.level >= 3 && old == Gov::Tribe)
        to = n.religion >= 0 && ri >= 0 && mul(ri, M_FAITH) > 1.1f
            ? Gov::Theocracy
            : (n.race == (u8)Race::Feria || n.race == (u8)Race::Nerea ? (z < .6f ? Gov::Merchant : Gov::Monarchy)
                                                                      : (z < .78f ? Gov::Monarchy : Gov::Council));
    else if (old == Gov::Monarchy && n.rank >= Rank::Great && n.cities.size() >= 5)
        to = Gov::Empire;
    else if (n.level >= 6 && (old == Gov::Monarchy || old == Gov::Empire || old == Gov::Theocracy) && z < .4f)
        to = z < .25f ? Gov::Republic : Gov::Council;
    else if (n.level >= 9 && (old == Gov::Republic || old == Gov::Council) && z < .4f)
        to = Gov::Technocracy;
    else if (n.level >= 5 && old == Gov::Council && z < .3f)
        to = Gov::Merchant;
    if (to == old) return;
    const std::string was = n.name;
    n.gov = to;
    refreshNation(ni);
    if (valid(n.ruler)) refreshLook(n.ruler.i);
    noteW(LK_CUSTOM, 3, heart(C[(size_t)tmax(0, n.capital)]), ni, n.capital,
        was + "は「" + n.name + "」と名をあらためた (" + GOV_DEF[(int)to].name + ")");
}

// ------------------------------------------------------------ 世界の 1 年
void Sim::yearly() {
    Stat1 s;
    s.year = (i32)year();
    s.pop = pop;
    s.beasts = beasts;
    s.births = births;
    s.deaths = deaths;
    births = deaths = 0;
    for (const City& c : C)
        if (c.alive) s.cities++;
    for (const Nation& n : N)
        if (n.alive) {
            s.nations++;
            s.level = tmax<int>(s.level, n.level);
        }
    for (const War& v : wars)
        if (v.alive) s.wars++;
    houses = 0;
    for (const Building& b : B)
        if (b.type == BT_HOUSE && b.done) houses++;
    s.houses = houses;
    hist.push_back(s);
    if (hist.size() > 4000) {
        size_t k = 0;
        std::erase_if(hist, [&](const Stat1& q) { return (k++ & 1) && q.year < s.year - 1000; });
    }  // 古い年は 1 つおきに残す
    for (auto& c : cultures) c.count = 0;
    for (auto& r : religions) r.count = 0;
    for (size_t i = 0; i < P.size(); i++)
        if (P[i].alive()) {
            if (X[i].culture >= 0) cultures[(size_t)X[i].culture].count++;
            if (X[i].religion >= 0) religions[(size_t)X[i].religion].count++;
        }
    for (auto& c : cultures)
        if (!c.count && month() - c.born > YM * 4) c.alive = false;
    for (auto& r : religions)
        if (!r.count && month() - r.born > YM * 4) r.alive = false;
    for (Nation& n : N) {
        if (n.culture >= 0 && !cultures[(size_t)n.culture].alive) n.culture = -1;
        if (n.religion >= 0 && !religions[(size_t)n.religion].alive) n.religion = -1;
    }
    for (City& c : C) {
        if (c.culture >= 0 && !cultures[(size_t)c.culture].alive) c.culture = -1;
        if (c.religion >= 0 && !religions[(size_t)c.religion].alive) c.religion = -1;
    }
    for (auto& r : religions)
        if (r.from >= 0 && !religions[(size_t)r.from].alive) r.from = -1;
    for (f32& d : divine) d *= .96f;
    if (P.empty()) return;
    log.tidy(month());
    if (rule(RU_FAITH) == 0 && year() >= 6) {
        int al = 0;
        for (auto& r : religions) al += r.alive;
        if (al < 2 + s.nations / 2 && rng.chance(al ? .05f : .20f))
            for (int g = 0; g < 60; g++) {
                const int c = (int)rng.below((u32)C.size());
                if (!C[(size_t)c].alive || C[(size_t)c].pop < 25 || (C[(size_t)c].religion >= 0 && g < 40)) continue;
                newReligion(-1, c);
                break;
            }
    }
    if (const int hr = rule(RU_HERO); hr != 2 && rng.chance(hr == 1 ? .12f : .03f))
        for (int g = 0; g < 60; g++) {
            const int i = (int)rng.below((u32)P.size());
            if (P[(size_t)i].alive() && P[(size_t)i].adult() && P[(size_t)i].city >= 0
                && X[(size_t)i].stat[S_STR] + X[(size_t)i].stat[S_CHA] + X[(size_t)i].stat[S_INT] > 40 && X[(size_t)i].title != (u8)Title::Hero) {
                crownHero(i);
                break;
            }
        }
    pioneers();
    futures();
}
void Sim::pioneers() {  // 人のいない土地へ旅立ち、自分たちの国を開く
    const int have = nationsAlive(), room = nationRoom();
    if (rule(RU_FOUND) != 0 || have >= room || pop > popCap * 8 / 10 || !rng.chance(.17f * (1.f - (f32)have / (f32)room) / lenK())) return;
    int ci = -1;
    f32 bs = 0;
    for (size_t k = 0; k < C.size(); k++) {
        const City& c = C[k];
        if (!c.alive || c.pop < 64 || c.siegeBy >= 0 || rule(RU_NEWCITY, c.nation, c.race) != 0 || month() - c.lastSettle < 4 * YM) continue;
        const f32 s = 10.f + c.crowd * 14.f + (70.f - c.loyalty) * .4f + rng.f() * 30.f;
        if (s > bs) {
            bs = s;
            ci = (int)k;
        }
    }
    if (ci < 0) return;
    int cnt[art::RACES] = {}, race = C[(size_t)ci].race;
    for (int i : C[(size_t)ci].folk)
        if (P[(size_t)i].adult()) cnt[P[(size_t)i].race]++;
    for (int r = 0; r < RACE_N; r++)
        if (r != C[(size_t)ci].race && cnt[r] >= 18 && rng.chance(.6f)) race = r;  // 街で数の少ない種族が、自分たちの国を求めることもある
    const vec2 me{(f32)C[(size_t)ci].cx + .5f, (f32)C[(size_t)ci].oy - .5f};
    const bool ships = C[(size_t)ci].fac[F_DOCK] && C[(size_t)ci].level >= 2;
    for (const ivec2& s : sitesFor(race, 8)) {
        const vec2 to{(f32)s.x + .5f, (f32)s.y + .5f};
        if (!sameLand(me, to) && !(ships && reach(me, to, true, nullptr))) continue;
        const int nc = sendSettlers(ci, s, clamp(C[(size_t)ci].pop / 7, 12, 40), 0, race);
        if (nc < 0) return;
        const City& c = C[(size_t)ci];
        const int old = c.nation, nn = newNation(race, c.culture, c.religion);
        if (nn < 0) return;
        {
            Nation& m = N[(size_t)nn];
            const Nation& o = N[(size_t)old];
            m.level = o.level;
            m.step = o.step;
            m.techs = o.techs;
            m.curTech = o.curTech;
            m.study = o.study * .6f;
            m.road = o.road;
            m.tier = o.tier;
            m.ways = o.ways;
        }
        setCityNation(nc, nn);
        C[(size_t)nc].founder = nn;
        int lead = -1;
        for (Army& a : armies)
            if (a.alive && a.state == AR_SETTLE && a.target == nc) {
                a.nation = nn;
                if (!a.men.empty()) lead = a.men[0];
            }
        refreshNation(nn);
        for (int g = 0; g < 2; g++) {
            Rel& r = g ? R(old, nn) : R(nn, old);
            r.pact |= PA_MET;
            r.since = month();
            r.op = 6;
        }
        note(LK_NATION, 3, to, nn, -1, nc, lead);
        return;
    }
}

}  // namespace gb::sim
