// 学びと広まり: 発見 → 街の中 → 国の中 → よその国
// Lv12 の後は AI とオートマが研究の主役になり、国ごとに選んだ「道」を終わりなく進む
#include "game/sim/sim.h"

namespace gb::sim {
using art::Prop;

namespace {
//                                        1   2   3   4   5   6   7   8   9  10  11  12
constexpr f32 STUDY[MAX_LEVEL + 1] = {0, 74, 86, 66, 58, 42, 33, 27, 24, 18, 17, 15, 0};  // この Lv から次の発見までの年数 (標準)
constexpr f32 STUDY12[4] = {6, 5, 4, 3};                                                  // 12-2 .. 12-5
constexpr f32 IN_TOWN[MAX_LEVEL + 1] = {0, 0, 20, 8, 8, 8, 4, 4, 4, 2, 2, 2, 2};          // その Lv が街の全員に広まる年数
constexpr f32 IN_NATION[MAX_LEVEL + 1] = {0, 0, 50, 25, 25, 25, 12, 12, 12, 7, 7, 7, 7};  // 国の全部の街に広まる年数
constexpr f32 LORE_FX[MAX_LEVEL + 1] = {
    0, 0, .1f, .1f, .35f, .35f, .65f, .65f, .65f, 1.1f, 1.7f, 1.7f, 2.5f};  // その Lv の国がふつう持っている研究の効果
vec2 heart(const City& c) { return {(f32)c.cx + .5f, (f32)c.cy + .5f}; }
}  // namespace

int Sim::nationsAlive() const {
    int k = 0;
    for (const Nation& n : N) k += n.alive;
    return k;
}

// ------------------------------------------------------------ 国の Lv は、一番進んだ街の Lv
void Sim::syncLevel(int ni) {
    Nation& n = N[(size_t)ni];
    int top = 1, step = 0;
    for (int c : n.cities) {
        const City& t = C[(size_t)c];
        if (t.level > top) {
            top = t.level;
            step = t.step;
        } else if (t.level == top)
            step = tmax<int>(step, t.step);
    }
    if (top == n.level) return;
    const bool up = top > n.level;
    n.level = (u8)top;
    n.study = up ? 0.f : .3f;
    n.step = (u8)(top == MAX_LEVEL ? step : 0);
    n.curTech = 255;
    if (up)
        for (int t = 0; t < TECHS; t++)
            if (TECH_DEF[t].era < top) n.techs |= 1ull << t;
    if (top < MAX_LEVEL) n.tier = n.tier ? tmax(1u, n.tier * 9 / 10) : 0;  // 前の段階へ戻ると、段も少し失う
    refreshNation(ni);
}

void Sim::setLevel(int ci, int lv, u32 cause) {
    City& c = C[(size_t)ci];
    lv = clamp(lv, 1, MAX_LEVEL);
    const int old = c.level;
    if (lv == old || c.nation < 0) return;
    const bool up = lv > old;
    Nation& n = N[(size_t)c.nation];
    const vec2 at = heart(c);
    c.level = (u8)lv;
    c.step = up ? 0 : (u8)(stepsOf(lv) - 1);
    c.know = up ? tmax<u8>(c.learn, 128) : 200;
    c.learn = 0;
    c.hear = 0;
    if (up && lv > n.level) {
        const bool first = lv > topLevel;
        topLevel = tmax(topLevel, lv);
        note(LK_NLEVEL, first ? 5 : 3, at, c.nation, -1, ci, -1, -1, lv, cause);
        emit(Ev::Level, at, 2, 4, 0xffe28a);
        for (int i : c.folk)
            if (P[(size_t)i].job == (u8)Job::Scholar && rng.chance(.3f)) {
                remember(i, Mem::Invented, 60);
                X[(size_t)i].renown = (u16)tmin(60000, X[(size_t)i].renown + 20);
            }
    } else if (up)
        note(LK_LEVEL, 1, at, c.nation, -1, ci, -1, -1, lv, cause);
    else
        note(LK_LOST, old >= 7 ? 4 : 2, at, c.nation, -1, ci, -1, -1, old, cause);
    syncLevel(c.nation);
    for (int i : c.folk) refreshLook(i);
}

void Sim::learn(int ci, int lv, int how, int from) {
    City& c = C[(size_t)ci];
    if (!c.alive || c.nation < 0 || lv != c.level + 1 || c.learn || lv > rule(RU_LVMAX) + 1 || rule(RU_TECH) == 3) return;
    c.learn = 1;
    c.hear = 0;
    if (lv > N[(size_t)c.nation].level || how >= 3) note(LK_LEARN, 2, heart(c), c.nation, from, ci, -1, -1, how * 100 + lv);
}

// ------------------------------------------------------------ 街の中と、国の中の広まり
void Sim::cityLearn(int ci) {
    City& c = C[(size_t)ci];
    Nation& n = N[(size_t)c.nation];
    const int lv = c.level, top = rule(RU_LVMAX) + 1;
    const f32 len = lenK() * YM;
    const bool stop = rule(RU_TECH) == 3;
    auto add = [&](u8& v, f32 d) { v = (u8)clamp((int)v + (int)(d + rng.f()), 0, 255); };
    const f32 talk = (.85f + .45f * c.svc[SV_LEARN]) * (c.joy < 35 ? .85f : 1.f);  // 学び舎と、人づきあい
    if (c.know < 255) add(c.know, 255.f / (tmax(1.f, IN_TOWN[lv]) * len) * talk);
    if (c.learn && !stop) {
        add(c.learn, 255.f / (IN_TOWN[tmin(lv + 1, MAX_LEVEL)] * len) * talk);
        if (c.learn >= 128) {
            if (lv < top)
                setLevel(ci, lv + 1);
            else
                c.learn = 0;
            return;
        }
    } else if (lv < n.level && lv < top && !stop) {  // よその街から、旅人と商人と手紙で伝わる
        f32 best = 0;
        for (int k : n.cities) {
            const City& s = C[(size_t)k];
            if (k == ci || s.level <= lv) continue;
            const f32 d = std::sqrt(dist2(heart(s), heart(c)));
            f32 f = clamp(2.4f - d / 90.f, .7f, 2.4f);
            if (c.fac[F_STATION] && s.fac[F_STATION])
                f *= 1.5f;
            else if (c.fac[F_DOCK] && s.fac[F_DOCK])
                f *= 1.2f;
            if (n.capital == k) f *= 1.15f;
            best = tmax(best, f * (.5f + .5f * (f32)s.know / 255.f));
        }
        if (best > 0) {
            add(c.hear, 255.f / ((IN_NATION[lv + 1] - IN_TOWN[lv + 1]) * len) * best);
            if (c.hear >= 255) {
                c.hear = 0;
                c.learn = 1;
            }
        }
    }
    // 同じ Lv の中の段階
    const int all = stepsOf(lv) - 1;
    const int goal =
        lv < n.level ? (int)((f32)c.know / 255.f * (f32)all + .3f) : (lv == MAX_LEVEL ? (int)n.step : tmin(all, (int)(n.study * (f32)stepsOf(lv))));
    if (c.step < goal && (ci == n.capital || rng.chance(1.f / (len * (lv >= 9 ? .5f : 1.5f))))) c.step++;
    // 知る人が少なくなりすぎると、技術を失う
    if (lv >= 4 && rule(RU_FORGET) == 0 && c.founded + 5 * YM < month()) {
        const f32 keep = (f32)(lv - 2) * 2.f;
        if ((f32)c.pop * (f32)c.know / 255.f < keep && rng.chance(.3f)) {
            c.know = (u8)tmax(0, c.know - 12);
            if (c.know < 24) setLevel(ci, lv - 1);
        }
    }
}

// ------------------------------------------------------------ 研究と発見
f32 Sim::studyYears(const Nation& n) const {
    if (n.level < MAX_LEVEL) return STUDY[n.level];
    return n.step < 4 ? STUDY12[n.step] : 2.2f + 4.5f * (1.f - std::exp(-(f32)n.tier / 40.f));
}
int Sim::pickTech(int ni) const {  // 国の置かれた状況で、先に研究する物が変わる
    const Nation& n = N[(size_t)ni];
    const StratDef& st = STRAT_DEF[(int)n.strat];
    int best = 255;
    f32 bs = -1e9f;
    for (int t = 0; t < TECHS; t++) {
        const TechDef& d = TECH_DEF[t];
        if ((n.techs >> t & 1) || d.era > n.level) continue;
        f32 s = (f32)(MAX_LEVEL - d.era) * 30.f + (d.key ? 7.f : 0.f) + h01(hash3(t, (i32)n.uid, n.level)) * 9.f;
        switch (d.fx) {
            case FX_ATK: s += (st.army - 1.f) * 22.f + tmin(2.f, n.threat) * 2.f; break;
            case FX_DEF: s += n.strat == Strat::Fortress ? 12.f : tmin(2.f, n.threat) * 3.f; break;
            case FX_FARM: s += n.joy < 50 ? 9.f : 3.f; break;
            case FX_LORE: s += (st.lore - .7f) * 14.f; break;
            case FX_TRADE: s += (st.econ - 1.f) * 20.f; break;
            case FX_FAITH: s += (st.faith - 1.f) * 16.f; break;
            case FX_JOY: s += (60.f - n.joy) * .2f; break;
            case FX_SAIL: s += n.freeLand < .1f ? 7.f : 0.f; break;
            default: s += 2.5f; break;
        }
        if (s > bs) {
            bs = s;
            best = t;
        }
    }
    return best;
}
void Sim::gainTech(int ni, int t) {
    Nation& n = N[(size_t)ni];
    if (t < 0 || t >= TECHS || (n.techs >> t & 1)) return;
    bool first = true;
    for (int k = 0; k < (int)N.size(); k++)
        if (k != ni && N[(size_t)k].alive && (N[(size_t)k].techs >> t & 1)) first = false;
    n.techs |= 1ull << t;
    if (first) note(LK_TECH, TECH_DEF[t].key ? 3 : 2, n.capital >= 0 ? heart(C[(size_t)n.capital]) : vec2{}, ni, -1, n.capital, -1, -1, t);
    refreshNation(ni);
}

void Sim::research(int ni) {
    Nation& n = N[(size_t)ni];
    if (rule(RU_TECH) == 3 || n.cities.empty() || n.pop < 1) return;
    const int lv = n.level;
    f32 lore = 0;
    int thinkers = 0;
    for (int c : n.cities) {
        const City& t = C[(size_t)c];
        lore += t.pow[(int)Job::Scholar] + (f32)t.pop * .008f;
        if (t.dark <= month()) thinkers += t.automa[5];
    }
    // 学者の割合、国の大きさ、知り合いの国、安定、支配者。ふつうの国で 1 になる
    f32 k = std::pow(clamp(lore / ((f32)n.pop * (lv <= 2 ? .008f : .030f) + .5f), .1f, 4.f), .35f);
    k *= clamp(std::pow((f32)n.pop / tmax(1.f, (f32)pop / (f32)tmax(1, nationsAlive())), .16f), .7f, 1.3f);
    int met = 0, ahead = 0;
    for (int q = 0; q < (int)N.size(); q++)
        if (q != ni && N[(size_t)q].alive && (R(ni, q).pact & PA_TRADE)) {
            met++;
            ahead = tmax(ahead, (int)N[(size_t)q].level - lv);
        }
    k *= 1.f + tmin(.25f, (f32)met * .04f);
    const int cu = rule(RU_CATCH);
    if (ahead > 0 && cu != 2) k *= 1.f + tmin(1.f, (f32)ahead * (cu == 1 ? .12f : .30f));  // 進んだ国と付き合うと、追いつきやすい
    k *= std::sqrt(STRAT_DEF[(int)n.strat].lore * GOV_DEF[(int)n.gov].lore) * std::pow(AGE_DEF[(int)age].lore, .6f)
        * clamp((1.f + n.fx[FX_LORE]) / (1.f + LORE_FX[lv]), .85f, 1.3f);
    k *= clamp(.75f + n.joy * .004f, .8f, 1.12f) * (1.f - n.tired * .004f);
    if (valid(n.ruler)) k *= 1.f + ((f32)X[(size_t)n.ruler.i].stat[S_INT] - 11.f) * .012f;
    k = clamp(k, .5f, ahead > 0 ? 3.f : 2.f);
    if (lv == MAX_LEVEL)
        k = clamp(k, .8f, 1.3f) * clamp((f32)thinkers / tmax(1.f, (f32)n.pop * .012f), .25f, 1.2f)
            * (1.f + tmin(.5f, n.wfx[WX_LORE] * .02f));  // Lv12 からは AI が主役。オートマが足りないと進まない
    n.pace = lerp(n.pace, k, .2f);
    n.study = tmin(1.f, n.study + k / (tmax(.5f, studyYears(n)) * YM * lenK()));
    if (n.curTech >= TECHS || (n.techs >> n.curTech & 1)) n.curTech = (u8)pickTech(ni);
    int have = 0;
    for (int t = 0; t < TECHS; t++)
        if (TECH_DEF[t].era == lv && (n.techs >> t & 1)) have++;
    const int due = lv == MAX_LEVEL ? tmin(5, n.step + (n.study >= .5f)) : tmin(5, (int)(n.study * 5.f + .001f));
    if (have < due && n.curTech < TECHS) {
        gainTech(ni, n.curTech);
        n.curTech = (u8)pickTech(ni);
    }
    if (n.study < 1.f) return;
    if (lv < MAX_LEVEL) {  // 学者と職人の多い街で、次の Lv の技術が見つかる
        if (lv >= rule(RU_LVMAX) + 1) return;
        int best = -1;
        f32 bs = -1;
        for (int c : n.cities) {
            const City& t = C[(size_t)c];
            if (t.level != lv) continue;
            if (t.learn) return;
            const f32 s = (t.pow[(int)Job::Scholar] * 2.f + t.pow[(int)Job::Crafter] + (f32)t.pop * .03f + 1.f) * rng.range(.6f, 1.4f);
            if (s > bs) {
                bs = s;
                best = c;
            }
        }
        if (best >= 0) C[(size_t)best].learn = 1;
        return;
    }
    n.study = 0;
    if (n.step >= 4) {
        addTier(ni);
        return;
    }
    n.step++;
    int first = 1;
    for (const Nation& q : N)
        if (&q != &n && q.alive && q.level == MAX_LEVEL && q.step >= n.step) first = 0;
    const vec2 at = heart(C[(size_t)tmax(0, n.capital)]);
    const u32 id = note(LK_STEP, first ? 5 : 4, at, ni, -1, n.capital, -1, -1, STAGE0[MAX_LEVEL] + n.step);
    emit(Ev::Ring, at, 1, 6, 0x8af0ff);
    emit(Ev::Level, at, 2, 4, 0xffe28a);
    if (n.step == 2)
        roadEvent(ni, RoadEv::Rocket, id);
    else if (n.step == 3)
        roadEvent(ni, RoadEv::Warp, id);
    else if (n.step == 4)
        chooseRoad(ni);
}

// ------------------------------------------------------------ 終わらない文明: 道・枝・段
void Sim::chooseRoad(int ni) {  // 支配者の気質と国の方針で、6 本の道から選ぶ
    Nation& n = N[(size_t)ni];
    const int r = valid(n.ruler) ? n.ruler.i : -1;
    int taken[ROADS + 1] = {};
    for (const Nation& q : N)
        if (q.alive && &q != &n && q.road) taken[q.road]++;
    int best = 1;
    f32 bs = -1e9f;
    for (int k = 1; k <= ROADS; k++) {
        const std::string& like = roadDef(k).like;
        auto has = [&](const char* t) { return like.find(t) != std::string::npos; };
        f32 s = rng.f() * 14.f - (f32)taken[k] * 9.f;
        if (r >= 0)
            for (int a = 0; a < AXES; a++)
                if (has(AXIS_NAME[a])) s += (f32)axisOf(r, a) * .25f;
        static const std::pair<const char*, Strat> SW[] = {{"交易", Strat::Trade}, {"学問", Strat::Science}, {"福祉", Strat::Welfare},
            {"拡大", Strat::Expand}, {"征服", Strat::Conquest}, {"信仰", Strat::Mission}};
        for (auto& e : SW)
            if (has(e.first) && n.strat == e.second) s += 16.f;
        if (has("信仰") && n.gov == Gov::Theocracy) s += 14;
        if (has("征服") && n.rank >= Rank::Great) s += 6;
        if (s > bs) {
            bs = s;
            best = k;
        }
    }
    n.road = (u8)best;
    const vec2 at = n.capital >= 0 ? heart(C[(size_t)n.capital]) : vec2{};
    note(LK_ROAD, 5, at, ni, -1, n.capital, -1, -1, best);
    emit(Ev::Beam, at, 0, 6, 0xbfe8ff);
    chooseWay(ni);
}
void Sim::chooseWay(int ni) {  // 分かれ道: 自分の道の枝 2 つと、よその道の枝 1 つから選ぶ
    Nation& n = N[(size_t)ni];
    if (!n.road) return;
    const u32 fork = (u32)n.ways.size();
    const int now = n.way();
    std::vector<int> own, other;
    for (int k = 1; k <= WAYS; k++)
        if (k != now) (wayDef(k).road == n.road ? own : other).push_back(k);
    int cand[3], nc = 0;
    for (int g = 0; g < 2 && !own.empty(); g++) {
        const size_t k = hash3((i32)n.uid, (i32)fork, g) % own.size();
        cand[nc++] = own[k];
        own.erase(own.begin() + (long)k);
    }
    if (!other.empty()) cand[nc++] = other[hash3((i32)n.uid, (i32)fork, 7) % other.size()];
    int best = cand[0];
    f32 bs = -1e9f;
    const StratDef& st = STRAT_DEF[(int)n.strat];
    for (int g = 0; g < nc; g++) {
        f32 s = rng.f() * 12.f - (g == 2 ? 4.f : 0.f);
        int used = 0;
        for (u8 q : n.ways) used += q == cand[g];
        s -= (f32)tmin(used, 5) * 3.f;
        for (u8 f : wayDef(cand[g]).fx) {
            if (f == WX_TRADE || f == WX_MAKE) s += (st.econ - 1.f) * 16.f;
            if (f == WX_ATK || f == WX_GUARD) s += (st.army - 1.f) * 16.f + n.threat * 3.f;
            if (f == WX_LORE) s += (st.lore - 1.f) * 16.f;
            if (f == WX_FAITH) s += (st.faith - 1.f) * 16.f;
            if (f == WX_JOY || f == WX_LOYAL) s += (60.f - n.joy) * .3f;
            if (f == WX_FOLK || f == WX_RES) s += (st.expand - .7f) * 10.f;
            s -= n.wfx[f] * .15f;
        }
        if (s > bs) {
            bs = s;
            best = cand[g];
        }
    }
    n.ways.push_back((u8)best);
    if (n.ways.size() > 4000) n.ways.erase(n.ways.begin(), n.ways.begin() + 1000);
    note(LK_WAY, 3, n.capital >= 0 ? heart(C[(size_t)n.capital]) : vec2{}, ni, -1, n.capital, -1, -1, best);
}
void Sim::addTier(int ni) {
    Nation& n = N[(size_t)ni];
    if (!n.road) {
        chooseRoad(ni);
        return;
    }
    n.tier++;
    const int way = n.way();
    const WayDef& d = wayDef(way);
    const vec2 at = n.capital >= 0 ? heart(C[(size_t)n.capital]) : vec2{};
    for (u8 f : d.fx) n.wfx[f] += 1.f / (1.f + (f32)n.tier / 10.f);  // 後の段ほど、1 段の効果は小さい
    const u32 id =
        noteW(LK_TIER, n.tier % 50 == 0 ? 4 : (n.tier % 10 == 0 ? 3 : 2), at, ni, n.capital, tierName(way, n.uid, n.tier), "", (i32)n.tier);
    refreshNation(ni);
    emit(Ev::Level, at, 2, 2, 0x9ae8ff);
    if (!d.ev.empty() && rng.chance(.45f)) roadEvent(ni, d.ev[rng.below((u32)d.ev.size())], id);
    if (n.tier % WAY_EVERY == 0) chooseWay(ni);
}

// ------------------------------------------------------------ 道の出来事 19 種
static const char* const TOWN_TAIL[4] = {"星都", "地底街", "海中街", "空中街"};
void Sim::roadEvent(int ni, RoadEv e, u32 cause) {
    Nation& n = N[(size_t)ni];
    if (n.capital < 0) return;
    const int cap = n.capital;
    City& c = C[(size_t)cap];
    const vec2 at = heart(c);
    const f32 grow = 1.f + std::log2(1.f + (f32)n.tier);
    auto cheer = [&](int emo, f32 k) {
        for (int q : n.cities)
            for (int i : C[(size_t)q].folk)
                if (rng.chance(k)) remember(i, Mem::Feast, emo);
    };
    auto town = [&](int kind) {  // 星・地底・海・空の街。6 つまで。いっぱいなら、今ある街が育つ
        int have = 0, low = -1;
        for (size_t k = 0; k < colonies.size(); k++)
            if (colonies[k].alive && colonies[k].nation == ni) {
                have++;
                if (low < 0 || colonies[k].level < colonies[(size_t)low].level) low = (int)k;
            }
        if (have >= 6) {
            colonies[(size_t)low].level = (u8)tmin(250, colonies[(size_t)low].level + 1);
            colonies[(size_t)low].pop *= 1.2f;
            return;
        }
        size_t k = 0;
        while (k < colonies.size() && colonies[k].alive) k++;
        if (k == colonies.size()) colonies.emplace_back();
        Colony q;
        q.alive = true;
        q.uid = uidNext++;
        q.nation = ni;
        q.born = month();
        q.kind = (u8)kind;
        q.far = 1 + n.tier;
        q.pop = 60;
        q.name = cityName(n.race, q.uid * 77u) + TOWN_TAIL[kind];
        colonies[k] = q;
        noteW(LK_COLONY, 4, at, ni, -1, q.name, "", kind, cause);
    };
    switch (e) {
        case RoadEv::Rocket:
            emit(Ev::Rocket, at, 2, 2);
            note(LK_ROCKET, 3, at, ni, -1, cap, -1, -1, 0, cause);
            cheer(18, .3f);
            break;
        case RoadEv::Satellite:
            emit(Ev::Rocket, at, 2, 1.4f);
            note(LK_ROCKET, 2, at, ni, -1, cap, -1, -1, 1, cause);
            n.wfx[WX_GUARD] += .3f / (1.f + (f32)n.tier / 10.f);
            break;
        case RoadEv::Colony:
            emit(Ev::Rocket, at, 2, 2.4f);
            town(0);
            break;
        case RoadEv::Under: town(1); break;
        case RoadEv::Sea: town(2); break;
        case RoadEv::Sky: town(3); break;
        case RoadEv::Comet: {
            emit(Ev::Rocket, at, 2, 1.6f);
            static const u8 RR[6] = {R_IRON, R_GOLD, R_GEM, R_MYTHRIL, R_URANIUM, R_COPPER};
            for (u8 r : RR) c.res[r] += (f32)c.pop * .1f * rng.range(.5f, 1.5f);
            note(LK_ROCKET, 2, at, ni, -1, cap, -1, -1, 2, cause);
            break;
        }
        case RoadEv::Warp:
            if (c.pop > 150) sendAhead(cap, tmin(40, 8 + c.pop / 60), rng.irange(20, 60), cause);
            break;
        case RoadEv::OldHero: oldHero(ni, cause); break;
        case RoadEv::OldTown: oldTown(ni, cause); break;
        case RoadEv::Omen:
            n.wfx[WX_GUARD] += .6f / (1.f + (f32)n.tier / 10.f);
            n.tired *= .5f;
            emit(Ev::Magic, at, 2, 3, 0xb8a0ff);
            break;
        case RoadEv::Revive: {  // いちばん数の少ない、おだやかな生き物をよみがえらせる
            int cnt[art::BEASTS] = {};
            for (const Animal& a : A)
                if (a.alive()) cnt[a.kind]++;
            int best = -1, bv = 1 << 30;
            for (int k = 0; k < art::BEASTS; k++) {
                const BeastDef& d = beastDef(k);
                if ((d.flags & (BF_MONSTER | BF_BOSS | BF_WATER | BF_UNDEAD)) || !(d.flags & (BF_HERB | BF_GENTLE))) continue;
                const int v = cnt[k] * 100 + (int)rng.below(60);
                if (v < bv) {
                    bv = v;
                    best = k;
                }
            }
            if (best < 0) break;
            for (int g = 0, made = 0; g < 60 && made < 8; g++) {
                const int x = c.cx + rng.irange(-40, 40), y = c.cy + rng.irange(-40, 40);
                if (!w.in(x, y) || !w.land(w.at(x, y)) || w.occ[(size_t)w.at(x, y)]) continue;
                if (spawnAnimal(best, {(f32)x + .5f, (f32)y + .5f}) >= 0) made++;
            }
            note(LK_REVIVE, 3, at, ni, -1, cap, -1, -1, best, cause);
            emit(Ev::Magic, at, 1, 3, 0x9af0a0);
            break;
        }
        case RoadEv::BigTree:
            for (int g = 0, made = 0; g < 400 && made < 60; g++) {
                const int x = c.cx + rng.irange(-45, 45), y = c.cy + rng.irange(-45, 45);
                if (!w.in(x, y)) continue;
                const int t = w.at(x, y);
                if (w.obj[(size_t)t] || w.occ[(size_t)t] || w.flags[(size_t)t] || !w.land(t) || w.water(t)) continue;
                if (const u16 o = w.randomPlant(t, rng)) {
                    w.obj[(size_t)t] = isTree(o) ? objTree(treeType(o), treeVar(o), 3) : o;
                    w.mark(x, y, 2);
                    made++;
                }
            }
            cheer(14, .4f);
            emit(Ev::Heal, at, 1, 4, 0x9af0a0);
            break;
        case RoadEv::Feast:
            cheer(26, .8f);
            emit(Ev::Firework, at, 8, 3);
            for (int q : n.cities) C[(size_t)q].loyalty = tmin(100.f, C[(size_t)q].loyalty + 10.f);
            break;
        case RoadEv::Dream:
            cheer(20, .7f);
            emit(Ev::Magic, at, 3, 3, 0xe8b8ff);
            break;
        case RoadEv::Factory: {
            int add = tmin(20 + c.pop / 40, tmax(0, 10000 - automaN));
            for (int g = 0; g < add; g++) c.automa[rng.below(7)]++;
            automaN += add;
            c.res[R_PARTS] += 60 * grow;
            emit(Ev::Spark, at, 2, 3);
            break;
        }
        case RoadEv::Giant:
            if (rule(RU_ARMY, ni, n.race) != 2 && c.automa[7] < 12) {
                c.automa[7]++;
                automaN++;
            }
            emit(Ev::Dust, at, 1, 3);
            break;
        case RoadEv::Gate:
            for (int q = 0; q < (int)N.size(); q++)
                if (q != ni && N[(size_t)q].alive && !atWar(ni, q)) {
                    R(ni, q).pact |= PA_MET;
                    R(q, ni).pact |= PA_MET;
                    opinion(q, ni, 6);
                }
            c.gold += 40 * grow;
            emit(Ev::Warp, at, 1, 4);
            break;
        case RoadEv::Visitor:
            note(LK_VISIT, 3, at, ni, -1, cap, -1, -1, 0, cause);
            n.study = tmin(.95f, n.study + .3f);
            cheer(16, .5f);
            emit(Ev::Beam, at, 0, 4, 0xa0ffe0);
            break;
        default: break;
    }
}

// ------------------------------------------------------------ 星の街 (年 4 回)
void Sim::updateColonies() {
    static const u8 SENDS[4][4] = {{R_GOLD, R_GEM, R_MYTHRIL, R_URANIUM}, {R_STONE, R_IRON, R_COPPER, R_COAL}, {R_FISH, R_FISH, R_GEM, R_COPPER},
        {R_FRUIT, R_GOODS, R_GOODS, R_MEDICINE}};
    for (size_t k = 0; k < colonies.size(); k++) {
        Colony& q = colonies[k];
        if (!q.alive) continue;
        const f32 room = 400.f * std::pow((f32)q.level, 1.3f);
        q.pop += q.pop * .02f * (1.f - q.pop / room);
        if (q.pop > room * .9f && q.level < 250 && rng.chance(.08f)) q.level++;
        const bool home = q.nation >= 0 && N[(size_t)q.nation].alive && N[(size_t)q.nation].capital >= 0;
        if (home) {
            City& c = C[(size_t)N[(size_t)q.nation].capital];
            for (u8 r : SENDS[q.kind & 3]) c.res[r] += (4.f + (f32)q.level * 2.f) * q.tie;
            q.tie = tmin(1.f, q.tie + .02f);
            continue;
        }
        q.nation = -1;
        q.tie -= .02f;
        if (q.tie > 0) continue;  // ふるさとの国がなくなると、12 年ほどで人々が帰ってくる
        q.alive = false;
        if (nationsAlive() >= nationRoom() || pop > popCap * 9 / 10) continue;
        const int race = (int)(q.uid % RACE_N);
        auto s = sitesFor(race, 1);
        if (s.empty()) continue;
        const int nn = foundNation(race, {(f32)s[0].x, (f32)s[0].y}, tmin(80, 30 + (int)(q.pop * .05f)), 2 + (int)rng.below(4));
        if (nn < 0) continue;
        noteW(LK_RETURN, 4, {(f32)s[0].x, (f32)s[0].y}, nn, N[(size_t)nn].capital, q.name, "", q.kind);
    }
}

// ------------------------------------------------------------ 時の跳躍
void Sim::sendAhead(int ci, int people, int years, u32 cause) {
    City& c = C[(size_t)ci];
    std::vector<i32> who;
    auto fit = [&](int i) {
        const Person& p = P[(size_t)i];
        return p.army < 0 && !X[(size_t)i].title && p.at != -2 && !(p.flags & PF_FAV) && std::find(who.begin(), who.end(), i) == who.end();
    };
    for (int g = 0; g < people * 6 && (int)who.size() < people && !c.folk.empty(); g++) {
        const int i = c.folk[rng.below((u32)c.folk.size())];
        if (!P[(size_t)i].adult() || !fit(i) || axisOf(i, X_CURI) < rng.irange(-30, 60)) continue;
        who.push_back(i);
        const int s = byUid(X[(size_t)i].spouse);
        if (s >= 0 && P[(size_t)s].city == ci && fit(s)) who.push_back(s);
    }
    if (who.empty()) return;
    Jump j;
    j.back = month() + years * YM;
    j.city = ci;
    j.nation = c.nation;
    j.pos = {(f32)c.cx + .5f, (f32)c.oy - .5f};
    for (int i : who) {  // 跳んでいる間は年を取らない
        Person p = P[(size_t)i];
        PersonX x = X[(size_t)i];
        const i32 gap = years * YM;
        p.born += gap;
        x.wed += gap;
        x.lastKid += gap;
        p.city = p.nation = p.home = p.work = p.at = p.target = p.army = p.goal = -1;
        p.job = p.act = p.phase = p.veh = p.carry = 0;
        p.last = 0;
        p.pathN = p.pathI = 0;
        p.flags &= PF_ALIVE | PF_ADULT | PF_GIFT | PF_OLD;
        j.p.push_back(p);
        j.x.push_back(x);
        leaveCity(i);
        uidx_.erase(P[(size_t)i].uid);
        P[(size_t)i].flags = 0;
        P[(size_t)i].at = -1;
        pop--;
        dead_.push_back(i);
    }
    note(LK_WARP, 4, j.pos, c.nation, -1, ci, -1, -1, (i32)who.size(), cause);
    emit(Ev::Warp, j.pos, 1, 4);
    jumps.push_back(std::move(j));
}
int Sim::backToWorld(Person p, PersonX x, vec2 at, int city) {
    int i;
    if (!freeP.empty()) {
        i = freeP.back();
        freeP.pop_back();
    } else {
        if (P.size() >= P.capacity()) return -1;
        i = (int)P.size();
        P.emplace_back();
        X.emplace_back();
    }
    p.pos = p.prev = at;
    p.gx = (u16)at.x;
    p.gy = (u16)at.y;
    P[(size_t)i] = p;
    X[(size_t)i] = x;
    uidx_[p.uid] = i;
    pop++;
    if (city >= 0) joinCity(i, city);
    refreshMods(i);
    refreshHp(i, true);
    refreshLook(i);
    goOut(i, at);
    goHome(i);
    return i;
}
void Sim::updateJumps() {
    for (size_t k = 0; k < jumps.size();) {
        if (jumps[k].back > month()) {
            k++;
            continue;
        }
        Jump j = std::move(jumps[k]);
        jumps.erase(jumps.begin() + (long)k);
        int ci = j.city >= 0 && C[(size_t)j.city].alive ? j.city : -1;
        f32 bd = 1e18f;
        if (ci < 0)
            for (size_t q = 0; q < C.size(); q++)
                if (C[q].alive) {
                    const f32 d = dist2(heart(C[q]), j.pos);
                    if (d < bd) {
                        bd = d;
                        ci = (int)q;
                    }
                }
        if (ci < 0) continue;
        const vec2 at{(f32)C[(size_t)ci].cx + .5f, (f32)C[(size_t)ci].oy - .5f};
        int n = 0;
        for (size_t q = 0; q < j.p.size(); q++) {
            const int i = backToWorld(j.p[q], j.x[q], at, ci);
            if (i >= 0) {
                remember(i, Mem::Warp, 60);
                n++;
            }
        }
        if (n) {
            note(LK_SLIP, 4, at, C[(size_t)ci].nation, -1, ci, -1, -1, 2);
            emit(Ev::Warp, at, 1, 4);
        }
    }
}
void Sim::oldHero(int ni, u32 cause) {  // 歴史に残る人が、時をこえて現れる
    Nation& n = N[(size_t)ni];
    const City& c = C[(size_t)n.capital];
    const Grave* g = nullptr;
    for (int k = 0; k < 300 && !log.graves.empty(); k++) {
        const Grave& q = log.graves[rng.below((u32)log.graves.size())];
        if ((q.bits >> 13) >= 5 && month() - q.born > 100 * YM && byUid(q.uid) < 0) {
            g = &q;
            break;
        }
    }
    const int race = g ? tmin(g->bits & 7, RACE_N - 1) : n.race, sex = g ? g->bits >> 3 & 1 : (int)rng.below(2);
    const u32 name = g ? g->name : rng.next(), fam = g ? g->fam : rng.next();
    const vec2 at{(f32)c.cx + .5f, (f32)c.oy - .5f};
    const int i = spawnPerson(at, race, sex, (i32)(raceDef(race).adult + 12) * YM, n.capital);
    if (i < 0) return;
    PersonX& x = X[(size_t)i];
    x.name = name;
    x.fam = fam;
    x.title = (u8)Title::Hero;
    x.epi = 1;
    x.renown = 200;
    for (u8& s : x.stat) s = (u8)tmin(40, s + 5);
    x.skill[K_FIGHT] = 80;
    x.skill[K_LEAD] = 80;
    refreshHp(i, true);
    refreshLook(i);
    goOut(i, at);
    goHome(i);
    remember(i, Mem::Warp, 40);
    note(LK_SLIP, 4, at, ni, -1, n.capital, i, -1, 0, cause);
    emit(Ev::Warp, at, 1, 3);
}
void Sim::oldTown(int, u32 cause) {  // 時のゆらぎで、昔の姿の村が大地に現れる
    if (nationsAlive() >= nationRoom() || pop > popCap * 9 / 10) return;
    const int race = (int)rng.below(RACE_N);
    auto s = sitesFor(race, 1);
    if (s.empty()) return;
    const vec2 at{(f32)s[0].x, (f32)s[0].y};
    const int nn = foundNation(race, at, rng.irange(40, 70), 1 + (int)rng.below(5));
    if (nn < 0) return;
    note(LK_SLIP, 4, at, nn, -1, N[(size_t)nn].capital, -1, -1, 1, cause);
    emit(Ev::Warp, at, 1, 5);
}

// ------------------------------------------------------------ 年 1 回: 未来の世界が同じ姿で固まらないように
void Sim::futures() {
    int late = 0;
    for (const Nation& n : N)
        if (n.alive && n.level == MAX_LEVEL) late++;
    if (!late) return;
    const f32 len = lenK();
    const bool room = nationsAlive() < nationRoom() && pop < popCap * 9 / 10;
    if (room && rng.chance(.012f / len)) oldTown(-1, 0);  // 時のあらし
    if (room && rng.chance(.02f / len))
        for (int g = 0; g < 20; g++) {  // 未来の街を出て、一から始める人々
            const int ci = (int)rng.below((u32)C.size());
            City& c = C[(size_t)ci];
            if (!c.alive || c.level < 10 || c.pop < 400) continue;
            auto s = sitesFor(c.race, 1);
            if (s.empty()) break;
            const int nn = foundNation(c.race, {(f32)s[0].x, (f32)s[0].y}, 0, 1 + (int)rng.below(3));
            if (nn < 0) break;
            const int home = N[(size_t)nn].capital;
            int moved = 0;
            for (int k = 0; k < 400 && moved < 45 && !c.folk.empty(); k++) {
                const int i = c.folk[rng.below((u32)c.folk.size())];
                const Person& p = P[(size_t)i];
                if (p.army >= 0 || X[(size_t)i].title || p.at == -2 || ageY(p) > raceDef(p.race).life * .6f) continue;
                joinCity(i, home);
                goOut(i, {(f32)s[0].x + rng.range(-5, 5), (f32)s[0].y - rng.range(5, 8)});
                goHome(i);
                moved++;
            }
            succession(nn);
            noteW(
                LK_CUSTOM, 4, {(f32)s[0].x, (f32)s[0].y}, nn, home, c.name + "を出た人々が、" + N[(size_t)nn].name + "を作り、一から暮らしはじめた");
            break;
        }
    if (rule(RU_CRISIS) != 0) return;
    for (int ni = 0; ni < (int)N.size(); ni++) {  // 段が上がるほど、危機も大きい
        Nation& n = N[(size_t)ni];
        if (!n.alive || n.level != MAX_LEVEL || n.capital < 0) continue;
        const f32 risk = (.008f + tmin(.012f, (f32)n.tier * .0002f)) / len / (1.f + n.wfx[WX_GUARD] * .05f);
        if (!rng.chance(risk)) continue;
        const vec2 at = heart(C[(size_t)n.capital]);
        auto tell = [&](const std::string& t) { return noteW(LK_CUSTOM, 5, at, ni, n.capital, t); };
        switch (rng.below(4)) {
            case 0: {
                const u32 id = tell(n.name + "の考える機械がいっせいに黙り、街の明かりが消えた");
                for (int k : n.cities) {
                    City& c = C[(size_t)k];
                    c.flow[FL_ELEC] = 0;
                    for (int t = 0; t < 7; t++) {
                        const int lost = c.automa[t] * 6 / 10;
                        c.automa[t] = (u16)(c.automa[t] - lost);
                        automaN -= lost;
                    }
                    c.loyalty -= 10;
                }
                if (rng.chance(.5f)) {
                    std::vector<i32> cs = n.cities;
                    for (int k : cs)
                        if (C[(size_t)k].alive && rng.chance(.4f)) setLevel(k, tmax(7, C[(size_t)k].level - 1 - (int)rng.below(3)), id);
                }
                break;
            }
            case 1: {
                const u32 id = tell("時のあらしが" + n.name + "をおそい、いくつもの街が昔の姿にもどった");
                std::vector<i32> cs = n.cities;
                for (int k : cs)
                    if (C[(size_t)k].alive && rng.chance(.35f)) setLevel(k, rng.irange(4, 9), id);
                emit(Ev::Warp, at, 1, 6);
                break;
            }
            case 2: {
                tell(n.name + "の空がさけ、別の世界の魔物があふれ出た");
                for (int g = 0; g < 2 + (int)n.tier / 40 && g < 6; g++)
                    hazard(Hz::Portal, {at.x + rng.range(-60, 60), at.y + rng.range(-60, 60)}, 400, 4);
                break;
            }
            default: {
                tell(n.name + "で人々の考えが分かれ、街ごとに別の道をさがしはじめた");
                for (int k : n.cities)
                    if (k != n.capital) C[(size_t)k].loyalty = tmin(C[(size_t)k].loyalty, rng.range(5, 45));
                break;
            }
        }
    }
}

}  // namespace gb::sim
