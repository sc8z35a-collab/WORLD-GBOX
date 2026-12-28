// 住民のくわだて: 思いつく → 仲間を集める → 準備する → 見つかる → 4 通りの結末
// 中身の一覧は assets/data/plots.txt。ここには、だれが何をめざして始めるかと、成功すると起きることを書く
#include "game/sim/sim.h"

namespace gb::sim {
using art::Race;

const char* const PLOT_WHY[PWS] = {"もっと高い所へ行きたいという野心", "支配者への不満", "暮らしの苦しさ", "なくした国への思い", "強い国へのおそれ",
    "続く戦争", "進んだ国へのあこがれ", "海の向こうへの好奇心", "両家の縁", "長い恨み", "神のひらめき"};

namespace {
// 作った順に足していく。番号は計画書の表と同じ
enum Pk : u8 {
    PK_CROWN = 1,
    PK_HEIR = 2,
    PK_COUP = 4,
    PK_WED = 6,
    PK_FLAG = 9,
    PK_REVIVE = 10,
    PK_RING = 12,
    PK_FLEET = 14,
    PK_COPY = 17,
    PK_ARSON = 18,
    PK_LETTER = 19,
    PK_KEY = 20
};
constexpr int T_FLAME = 8, T_HONEST = 10, T_TWOFACE = 11, T_EARS = 24, T_HOMELAND = 135;  // 野望の炎, 正直の舌, 二枚の顔, 地獄耳, 故国をなくした
constexpr int MOST = 3;                                                                   // 1 つの国で同時に進む数
vec2 heart(const City& c) { return {(f32)c.cx + .5f, (f32)c.cy + .5f}; }
}  // namespace

// ------------------------------------------------------------ 思いつく
// lead がこのくわだてを始められるなら、めざす相手 (いらない物は 0) と気持ちの強さを返す。無理なら -1
int Sim::plotAim(int i, int kind, f32& wish, u8& why) {
    const Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    wish = 0;
    why = PW_AMBI;
    if (!p.adult() || p.city < 0 || p.nation < 0 || p.army >= 0 || p.race == (u8)Race::Automa) return -1;
    const Nation& n = N[(size_t)p.nation];
    const City& c = C[(size_t)p.city];
    const int ni = p.nation, rl = valid(n.ruler) ? n.ruler.i : -1;
    const bool king = rl == i;
    const f32 am = (f32)axisOf(i, X_AMBI), ag = (f32)axisOf(i, X_AGGR), so = (f32)axisOf(i, X_SOCI), cu = (f32)axisOf(i, X_CURI),
              lo = (f32)axisOf(i, X_LOYA), sad = 60.f - n.joy;
    const f32 fire = x.has(T_FLAME) ? 16.f : 0.f;
    const bool grudge = rl >= 0 && x.foe == P[(size_t)rl].uid;
    const int succ = rule(RU_SUCC, ni, n.race);
    switch (kind) {
        case PK_CROWN:
            if (rl < 0 || king || (n.dynasty && x.fam == n.dynasty) || n.gov == Gov::Republic || n.gov == Gov::Council || succ == 2) return -1;
            wish = am * .45f + sad * .7f - lo * .3f + fire + (grudge ? 34.f : 0.f);
            why = grudge ? PW_GRUDGE : (sad > 12 ? PW_RULER : PW_AMBI);
            return 0;
        case PK_HEIR: {
            if (rl < 0 || king || !n.dynasty || x.fam != n.dynasty || x.title == (u8)Title::Heir || succ >= 2 || n.gov > Gov::Empire) return -1;
            const bool child = valid(n.heir) && !P[(size_t)n.heir.i].adult();
            wish = am * .5f - lo * .2f + 14.f + fire + (child ? 12.f : 0.f) + (valid(n.heir) ? 0.f : 14.f);
            why = PW_KIN;
            return 0;
        }
        case PK_COUP: {
            if (rl < 0 || king || n.soldiers < 12 || (x.title != (u8)Title::General && x.skill[K_LEAD] < 35)
                || (p.job != (u8)Job::Soldier && x.title != (u8)Title::General))
                return -1;
            const bool war = std::any_of(wars.begin(), wars.end(),
                [&](const War& v) { return v.alive && (std::count(v.a.begin(), v.a.end(), ni) || std::count(v.b.begin(), v.b.end(), ni)); });
            wish = am * .35f + ag * .25f - lo * .3f + sad * .4f + n.tired * .3f + fire;
            why = war ? PW_WAR : (sad > 12 ? PW_RULER : PW_AMBI);
            return 0;
        }
        case PK_WED: {
            if (rl < 0 || (!king && x.fam != n.dynasty && p.job != (u8)Job::Clerk && p.job != (u8)Job::Priest)) return -1;
            int best = -1;
            f32 bs = 0;
            auto royal = [&](int k) {
                const Nation& q = N[(size_t)k];
                const int r = valid(q.ruler) ? q.ruler.i : -1;
                return r >= 0 && byUid(X[(size_t)r].spouse) < 0 && P[(size_t)r].adult()
                    ? r
                    : (valid(q.heir) && P[(size_t)q.heir.i].adult() && byUid(X[(size_t)q.heir.i].spouse) < 0 ? q.heir.i : -1);
            };
            const int a = royal(ni);
            if (a < 0) return -1;
            for (int k = 0; k < (int)N.size(); k++) {
                if (k == ni || !N[(size_t)k].alive || !(R(ni, k).pact & PA_MET) || atWar(ni, k)) continue;
                const int b = royal(k);
                if (b < 0 || P[(size_t)b].sex == P[(size_t)a].sex || related(a, b)) continue;
                const f32 s = 14.f + R(ni, k).op * .3f + (n.threatBy >= 0 && n.threatBy != k ? 12.f : 0.f) + N[(size_t)k].share * 30.f;
                if (s > bs) {
                    bs = s;
                    best = k;
                }
            }
            if (best < 0) return -1;
            wish = bs + so * .3f;
            why = n.threatBy >= 0 ? PW_FEAR : PW_KIN;
            return best;
        }
        case PK_FLAG:
            if (n.capital == p.city || c.pop < 24 || c.loyalty > 45 || rule(RU_REBEL, ni, c.race) != 0 || rule(RU_INDEP, ni, c.race) != 0
                || nationsAlive() >= MAXN - 8)
                return -1;
            wish = (45.f - c.loyalty) * .8f + am * .3f - lo * .2f + (c.culture != n.culture ? 8.f : 0.f) + fire;
            why = PW_LIFE;
            return p.city;
        case PK_REVIVE: {
            const int f = c.founder;
            if (f < 0 || f == ni || N[(size_t)f].alive || n.capital == p.city || c.pop < 20 || rule(RU_REVIVE, ni, c.race) != 0
                || nationsAlive() >= MAXN - 8)
                return -1;
            wish = 8.f + (x.has(T_HOMELAND) ? 34.f : 0.f) + (50.f - c.loyalty) * .4f + am * .2f + (c.race != n.race ? 8.f : 0.f);
            why = PW_HOMELAND;
            return f;
        }
        case PK_RING:
            if (n.threatBy < 0 || !N[(size_t)n.threatBy].alive || n.rank > Rank::Middle || n.lord >= 0 || rule(RU_ALLY) != 0 || atWar(ni, n.threatBy)
                || (!king && p.job != (u8)Job::Clerk && p.job != (u8)Job::Merchant))
                return -1;
            wish = tmin(40.f, n.threat * 18.f) + so * .25f + (king ? 10.f : 0.f);
            why = PW_FEAR;
            return n.threatBy;
        case PK_FLEET:
            if (n.level < 3 || !c.fac[F_DOCK] || c.pop < 90 || c.siegeBy >= 0 || rule(RU_NEWCITY, ni, c.race) != 0
                || (f32)(month() - c.lastSettle) < 6 * YM || pop > popCap * 9 / 10)
                return -1;
            wish = cu * .5f + am * .15f + 8.f + c.crowd * 10.f;
            why = PW_CURIO;
            return 0;
        case PK_COPY: {
            if (rule(RU_TECH) == 3 || n.level >= rule(RU_LVMAX, ni, n.race) + 1 || n.level >= MAX_LEVEL) return -1;
            int best = -1;
            f32 bs = 0;
            for (int k = 0; k < (int)N.size(); k++) {
                if (k == ni || !N[(size_t)k].alive || N[(size_t)k].level <= n.level || !(R(ni, k).pact & PA_MET) || ally(ni, k)) continue;
                const f32 s = 10.f + (f32)(N[(size_t)k].level - n.level) * 12.f - R(ni, k).op * .1f;
                if (s > bs) {
                    bs = s;
                    best = k;
                }
            }
            if (best < 0) return -1;
            wish = bs + cu * .2f + (p.job == (u8)Job::Scholar || p.job == (u8)Job::Crafter ? 8.f : 0.f) - lo * .05f;
            why = PW_ENVY;
            return best;
        }
        case PK_ARSON:
        case PK_KEY: {
            int best = -1;
            f32 bs = 0;
            const vec2 me = heart(c);
            for (int k = 0; k < (int)N.size(); k++) {
                if (k == ni || !N[(size_t)k].alive || ally(ni, k)) continue;
                const bool war = atWar(ni, k);
                if (kind == PK_KEY ? !war : (!war && R(ni, k).op > -45)) continue;
                for (int q : N[(size_t)k].cities) {
                    const City& t = C[(size_t)q];
                    const f32 d = std::sqrt(dist2(heart(t), me));
                    if (d > 220 || (kind == PK_ARSON && !t.fac[F_STORE]) || (kind == PK_KEY && t.keyBy >= 0)) continue;
                    const f32 s = 26.f - d * .06f + (war ? 14.f : 0.f) - R(ni, k).op * .1f;
                    if (s > bs) {
                        bs = s;
                        best = q;
                    }
                }
            }
            if (best < 0) return -1;
            wish = bs + ag * .2f + lo * .1f;
            why = atWar(ni, C[(size_t)best].nation) ? PW_WAR : PW_GRUDGE;
            return best;
        }
        case PK_LETTER: {  // 仲のよい 2 国の間を裂く。めざす相手 = 強い方 + もう一方 × 256
            int best = -1;
            f32 bs = 0;
            for (int a = 0; a < (int)N.size(); a++) {
                if (a == ni || !N[(size_t)a].alive || R(ni, a).op > -15) continue;
                for (int b = 0; b < (int)N.size(); b++) {
                    if (b == ni || b == a || !N[(size_t)b].alive || !ally(a, b)) continue;
                    const f32 s = 12.f - R(ni, a).op * .25f + N[(size_t)a].share * 30.f;
                    if (s > bs) {
                        bs = s;
                        best = a | b << 8;
                    }
                }
            }
            if (best < 0) return -1;
            wish = bs + am * .1f - so * .1f;
            why = n.threatBy == (best & 255) ? PW_FEAR : PW_GRUDGE;
            return best;
        }
        default: return -1;
    }
}
int Sim::pickPlot(int i, u8& why, int& aim, f32 low) {  // この人が一番やりたいくわだて (0 = なし)
    int best = 0;
    f32 bs = low;
    for (int k = 1; k <= PLOTS; k++) {
        const PlotDef& d = plotDef(k);
        if (!d.on || (d.cls == 9 && topLevel < 9)) continue;
        if (low > -1e8f && P[(size_t)i].nation >= 0
            && (f32)(month() - N[(size_t)P[(size_t)i].nation].plotAt[k]) < (d.cls <= 2 ? 16.f : 9.f) * YM * lenK())
            continue;
        f32 s = 0;
        u8 y = 0;
        const int a = plotAim(i, k, s, y);
        if (a < 0) continue;
        s += rng.f() * 16.f;
        if (s > bs) {
            bs = s;
            best = k;
            why = y;
            aim = a;
        }
    }
    return best;
}
bool Sim::beginPlot(int lead, int kind, int aim, u8 why, bool god) {
    if (X[(size_t)lead].plot >= 0) return false;
    size_t k = 0;
    while (k < plots.size() && plots[k].alive) k++;
    if (k == plots.size()) {
        if (k >= 1024) return false;
        plots.emplace_back();
    }
    Person& p = P[(size_t)lead];
    Plot q;
    q.alive = true;
    q.uid = uidNext++;
    q.kind = (u8)kind;
    q.why = why;
    q.god = god;
    q.nation = p.nation;
    q.city = p.city;
    q.aim = aim;
    q.start = month();
    q.lead = ref(lead);
    q.who = {p.uid};
    plots[k] = std::move(q);
    X[(size_t)lead].plot = (i32)k;
    p.flags |= PF_PLOT;
    return true;
}
void Sim::startPlot(int ni) {
    const Nation& n = N[(size_t)ni];
    if (n.capital < 0 || n.pop < 30) return;
    int have = 0;
    for (const Plot& q : plots) have += q.alive && !q.god && q.nation == ni;
    if (have >= MOST) return;
    const f32 mood = clamp(1.4f - n.joy * .010f + n.tired * .006f, .5f, 1.8f);
    if (!rng.chance(.030f * mood * clamp((f32)n.pop / 300.f, .35f, 1.6f) / (1.f + (f32)have))) return;
    int bi = -1, bk = 0, ba = 0;
    u8 bw = 0;
    f32 bs = -1e9f;
    for (int g = 0; g < 26; g++) {  // 国の人を何人か見て、一番思いの強い人が始める
        const City& c = C[(size_t)n.cities[rng.below((u32)n.cities.size())]];
        if (c.folk.empty()) continue;
        int i = c.folk[rng.below((u32)c.folk.size())];
        if (g == 0 && valid(n.ruler)) i = n.ruler.i;
        if (g == 1 && valid(c.mayor)) i = c.mayor.i;
        if (X[(size_t)i].plot >= 0 || (P[(size_t)i].flags & (PF_SICK | PF_TRAVEL))) continue;
        u8 y = 0;
        int aim = -1;
        const int k = pickPlot(i, y, aim, 27);
        if (!k) continue;
        const f32 s = (f32)axisOf(i, X_AMBI) + (f32)X[(size_t)i].stat[S_CHA] * 2.f + rng.f() * 30.f;
        if (s > bs) {
            bs = s;
            bi = i;
            bk = k;
            ba = aim;
            bw = y;
        }
    }
    if (bi >= 0) beginPlot(bi, bk, ba, bw, false);
}

// ------------------------------------------------------------ 仲間と準備
bool Sim::plotMonth(int k) {  // 続くなら true
    Plot& q = plots[(size_t)k];
    const PlotDef& d = plotDef(q.kind);
    if (q.nation < 0 || !N[(size_t)q.nation].alive) {
        endPlot(k, 4);
        return false;
    }
    std::erase_if(q.who, [&](u32 u) {
        const int i = byUid(u);
        const bool gone = i < 0 || P[(size_t)i].nation != q.nation;
        if (gone && i >= 0) {
            X[(size_t)i].plot = -1;
            P[(size_t)i].flags &= (u16)~PF_PLOT;
        }
        return gone;
    });
    if (!valid(q.lead) || P[(size_t)q.lead.i].nation != q.nation) {
        int b = -1, bs = -1;
        for (u32 u : q.who) {
            const int i = byUid(u), s = X[(size_t)i].stat[S_CHA];
            if (s > bs) {
                bs = s;
                b = i;
            }
        }
        if (b < 0) {
            endPlot(k, 1);
            return false;
        }
        q.lead = ref(b);
    }  // 中心の人がいなくなれば、仲間の 1 人が引きつぐ
    const int li = q.lead.i;
    const Person& p = P[(size_t)li];
    const PersonX& x = X[(size_t)li];
    if (p.city >= 0) q.city = p.city;
    if (q.city < 0) {
        endPlot(k, 1);
        return false;
    }
    f32 wish = 0;
    u8 y = 0;
    const int aim = plotAim(li, q.kind, wish, y);
    if (q.kind == PK_FLAG || q.kind == PK_REVIVE || q.kind == PK_KEY || q.kind == PK_RING) {
        if (aim < 0) {
            endPlot(k, 4);
            return false;
        }
        if (aim >= 0) q.aim = aim;
    }  // めざす物がなくなった
    // 声をかける: 家族と友人、同じ街の人の順に
    const City& c = C[(size_t)q.city];
    const int most = tmin((int)d.hi, tmax((int)d.lo, (int)c.folk.size() / 5));
    const f32 favor = q.god && rule(RU_CHOSEN) == 0 ? 1.6f : 1.f;
    for (int g = 0; g < 2 + x.stat[S_CHA] / 7 && (int)q.who.size() < most; g++) {
        int j = g == 0 ? byUid(x.spouse) : (g == 1 ? byUid(x.buddy) : -1);
        if (j < 0 && !c.folk.empty()) j = c.folk[rng.below((u32)c.folk.size())];
        if (j < 0 || j == li || !P[(size_t)j].adult() || P[(size_t)j].nation != q.nation || X[(size_t)j].plot >= 0
            || X[(size_t)j].title == (u8)Title::Ruler || P[(size_t)j].race == (u8)Race::Automa)
            continue;
        const f32 lo = (f32)axisOf(j, X_LOYA), close = X[(size_t)li].buddy == P[(size_t)j].uid || x.spouse == P[(size_t)j].uid ? .3f : 0.f,
                  yes = (.16f + close + (f32)x.stat[S_CHA] * .012f + (f32)axisOf(j, X_AMBI) * .003f
                            + (d.secret ? -lo * .004f - (c.loyalty - 50.f) * .003f : lo * .002f))
            * favor;
        if (rng.chance(yes)) {
            q.who.push_back(P[(size_t)j].uid);
            X[(size_t)j].plot = k;
            P[(size_t)j].flags |= PF_PLOT;
            if (d.secret && X[(size_t)j].has(T_HONEST)) q.leak += 5;
        } else if (d.secret && lo > 30 && rng.chance(.3f))
            q.leak += X[(size_t)j].has(T_EARS) ? 12.f : 5.f;  // 断った人から話がもれる
    }
    const int m = (int)q.who.size();
    if (m < d.lo) {
        if (month() - q.start > 24) {
            endPlot(k, 1);
            return false;
        }
        return true;
    }
    q.ready = true;
    const f32 mid = (f32)(d.lo + most) * .5f;
    q.prog += 100.f / (f32)d.months * (.65f + (f32)x.stat[S_INT] * .012f + (f32)x.skill[K_LEAD] * .004f) * clamp((f32)m / tmax(1.f, mid), .6f, 1.4f)
        * favor;
    if (d.secret) {
        f32 more = .5f + (f32)m * .12f;
        int ears = 0;
        for (u32 u : q.who) {
            const int i = byUid(u);
            if (X[(size_t)i].has(T_HONEST)) more += 1.2f;
            if (X[(size_t)i].has(T_TWOFACE)) more -= .3f;
        }
        for (int g = 0; g < 10 && !c.folk.empty(); g++) {
            const int i = c.folk[rng.below((u32)c.folk.size())];
            ears += X[(size_t)i].plot != k && (X[(size_t)i].has(T_EARS) || P[(size_t)i].job == (u8)Job::Guard);
        }
        q.leak = clamp(q.leak + tmax(.1f, more), 0.f, 100.f);
        if (rng.chance(sq(q.leak * .01f) * (.10f + (f32)ears * .05f))) {
            endPlot(k, 5);
            return false;
        }
    }
    if (q.prog < 100) return true;
    const f32 hope = clamp((d.cls <= 1 ? .34f : (d.secret ? .46f : .62f)) + (f32)x.stat[S_CHA] * .006f + (f32)x.skill[K_LEAD] * .002f
                      + (mul(li, M_LUCK) - 1.f) * .2f + (favor - 1.f) * .2f,
                  .2f, .92f),
              r = rng.f();
    endPlot(k, r < hope * .25f ? 3 : (r < hope ? 2 : (r < hope + (1.f - hope) * .7f ? 1 : 0)));
    return false;
}
void Sim::updatePlots() {
    const int on = rule(RU_PLOT);
    if (on == 2) {
        for (size_t k = 0; k < plots.size(); k++)
            if (plots[k].alive) endPlot((int)k, 4);
        return;
    }
    if (on == 0 && rule(RU_FREE) == 0)
        for (int n = 0; n < (int)N.size(); n++)
            if (N[(size_t)n].alive && rule(RU_PLOT, n) == 0) startPlot(n);
    for (size_t k = 0; k < plots.size(); k++)
        if (plots[k].alive) plotMonth((int)k);
}
std::string Sim::plotText(const Plot& q) const {
    const PlotDef& d = plotDef(q.kind);
    if (!q.ready) return "仲間を集めている (" + std::to_string(q.who.size()) + " / " + std::to_string(d.lo) + "人)";
    return "準備を進めている (" + std::to_string((int)q.prog) + "%)";
}

// ------------------------------------------------------------ 結末。how: 0 大失敗 1 失敗 2 成功 3 大成功 4 やめた 5 見つかった
void Sim::endPlot(int k, int how) {
    const Plot q = plots[(size_t)k];
    plots[(size_t)k].alive = false;
    const PlotDef& d = plotDef(q.kind);
    std::vector<int> men;
    for (u32 u : q.who)
        if (const int i = byUid(u); i >= 0) {
            X[(size_t)i].plot = -1;
            P[(size_t)i].flags &= (u16)~PF_PLOT;
            men.push_back(i);
        }
    if (how != 4 && !q.god && q.nation >= 0) N[(size_t)q.nation].plotAt[q.kind] = month();
    if (how == 4 || men.empty() || q.city < 0 || !C[(size_t)q.city].alive) return;
    const int li = valid(q.lead) ? q.lead.i : men[0], ni = q.nation;
    const vec2 at = heart(C[(size_t)q.city]);
    const bool city = q.kind == PK_FLAG || q.kind == PK_ARSON || q.kind == PK_KEY;
    const int foe = city ? (q.kind == PK_FLAG ? -1 : C[(size_t)q.aim].nation)
                         : (q.kind == PK_LETTER ? q.aim & 255 : (q.kind == PK_WED || q.kind == PK_RING || q.kind == PK_COPY ? q.aim : -1));
    if (how >= 2) {
        const u32 id = note(LK_PLOT, d.cls <= 2 ? 4 : 3, at, ni, foe, q.city, li, -1, q.kind);
        emit(Ev::Ring, at, 1, how == 3 ? 2.4f : 1.4f, 0xffd870);
        for (int i : men) {
            remember(i, Mem::PlotWon, i == li ? 45 : 24, q.kind);
            X[(size_t)i].renown = (u16)tmin(60000, X[(size_t)i].renown + (i == li ? (how == 3 ? 40 : 20) : 4));
        }
        plotWin(q, how == 3, id);
        return;
    }
    // うまくいかなかった。見つかったときと大失敗では、とがめを受ける
    note(how == 5 ? LK_PLOT_FOUND : LK_PLOT_FAIL, how == 0 ? 3 : 2, at, ni, foe, q.city, li, -1, q.kind);
    if (foe >= 0 && d.secret && how != 1) {
        opinion(foe, ni, how == 0 ? -34.f : -20.f);
        Rel& r = R(foe, ni);
        r.grudge = tmin(100.f, r.grudge + 12);
    }
    for (int i : men) {
        const bool bad = d.secret && (how != 1 || i == li);
        remember(i, bad ? Mem::Caught : Mem::PlotLost, bad ? -45 : -14, q.kind);
        if (!bad) continue;
        Person& p = P[(size_t)i];
        PersonX& x = X[(size_t)i];
        x.money = x.money / 2;
        x.renown /= 2;
        if (x.title == (u8)Title::General || x.title == (u8)Title::Mayor) x.title = 0;
        if (p.army < 0) dropWork(i);
        refreshLook(i);
        if ((i == li || how == 0) && rule(RU_MOVE, ni, p.race) == 0 && p.army < 0) {  // 中心の人は、よその国へ追われる
            int best = -1;
            f32 bd = 1e18f;
            for (int c = 0; c < (int)C.size(); c++) {
                const City& t = C[(size_t)c];
                if (!t.alive || t.nation < 0 || t.nation == ni || t.siegeBy >= 0) continue;
                const f32 e = dist2(heart(t), at);
                if (e < bd) {
                    bd = e;
                    best = c;
                }
            }
            if (best >= 0 && x.title != (u8)Title::Ruler) {
                p.goal = best;
                x.why = W_NOHOME;
            }
        }
    }
    if (d.secret && how == 0)
        for (int c : N[(size_t)ni].cities) C[(size_t)c].loyalty = tmin(100.f, C[(size_t)c].loyalty + 3);  // かえって国の守りが固まる
}

int Sim::reviveNation(int ci, int f, int lead, u32 cause) {  // 滅んだ国が、昔の名前と色でよみがえる
    const City& c = C[(size_t)ci];
    const int old = c.nation;
    const std::string base = N[(size_t)f].base;
    const u32 c0 = N[(size_t)f].col0, c1 = N[(size_t)f].col1;
    const u8 ban = N[(size_t)f].banner;
    const u64 techs = N[(size_t)f].techs;
    const int nn = newNation(c.race, c.culture, c.religion);
    if (nn < 0) return -1;
    Nation& m = N[(size_t)nn];
    const Nation& o = N[(size_t)old];
    bool used = false;
    for (const Nation& z : N) used |= z.alive && &z != &m && z.col0 == c0;
    m.base = base;
    if (!used) {
        m.col0 = c0;
        m.col1 = c1;
    }
    m.banner = ban;
    m.level = o.level;
    m.step = o.step;
    m.techs = techs | o.techs;
    m.road = o.road;
    m.tier = o.tier;
    m.ways = o.ways;
    m.gov = Gov::Monarchy;
    m.name = base + GOV_DEF[(int)m.gov].suffix;
    std::vector<int> join{ci};
    for (int k : o.cities)
        if (k != ci && k != o.capital && C[(size_t)k].founder == f && C[(size_t)k].loyalty < 60) join.push_back(k);
    for (City& z : C)
        if (z.founder == f) z.founder = nn;
    for (int k : join) {
        setCityNation(k, nn);
        C[(size_t)k].loyalty = 82;
        C[(size_t)k].lastRebel = month();
    }
    refreshNation(nn);
    if (lead >= 0 && P[(size_t)lead].alive()) crown(nn, lead, 2);
    note(LK_INDEP, 4, heart(C[(size_t)ci]), nn, old, ci, lead, -1, 1, cause);
    opinion(old, nn, -60);
    opinion(nn, old, -60);
    if (rule(RU_WAR, old) == 0 && rule(RU_WAR, nn) == 0) declareWar(old, nn, ci, 3);
    return nn;
}

void Sim::plotWin(Plot q, bool great, u32 id) {  // 成功すると起きること
    const int ni = q.nation, li = valid(q.lead) ? q.lead.i : -1;
    Nation& n = N[(size_t)ni];
    switch (q.kind) {
        case PK_CROWN:
        case PK_COUP: {
            if (li < 0) break;
            const int was = valid(n.ruler) ? n.ruler.i : -1;
            if (was >= 0) remember(was, Mem::Betrayed, -70, (u32)nameP(li));
            crown(ni, li, 2);
            for (int c : n.cities) C[(size_t)c].loyalty = clamp(C[(size_t)c].loyalty + (great ? 12.f : -4.f), 0.f, 100.f);
            if (q.kind == PK_COUP) {
                n.strat = N[(size_t)ni].tired > 40 ? Strat::Fortress : Strat::Conquest;
                n.stratSince = month();
                if (n.gov != Gov::Empire && n.level >= 3) n.gov = Gov::Monarchy;
                refreshNation(ni);
            }
            break;
        }  // 軍部が国を治める
        case PK_HEIR:
            if (li < 0) break;
            if (great || !valid(n.ruler))
                crown(ni, li, 0);
            else {
                if (valid(n.heir) && X[(size_t)n.heir.i].title == (u8)Title::Heir) X[(size_t)n.heir.i].title = 0;
                n.heir = ref(li);
                X[(size_t)li].title = (u8)Title::Heir;
                refreshLook(li);
            }
            break;
        case PK_WED: {
            const int k = q.aim;
            if (k < 0 || !N[(size_t)k].alive) break;
            auto royal = [&](int z) {
                const Nation& y = N[(size_t)z];
                return valid(y.ruler) && byUid(X[(size_t)y.ruler.i].spouse) < 0
                    ? y.ruler.i
                    : (valid(y.heir) && P[(size_t)y.heir.i].adult() && byUid(X[(size_t)y.heir.i].spouse) < 0 ? y.heir.i : -1);
            };
            const int a = royal(ni), b = royal(k);
            if (a >= 0 && b >= 0 && P[(size_t)a].sex != P[(size_t)b].sex) {
                marry(a, b);
                const int mv = X[(size_t)a].title == (u8)Title::Ruler ? b : a, to = P[(size_t)(mv == a ? b : a)].city;
                if (X[(size_t)mv].title != (u8)Title::Ruler && to >= 0 && P[(size_t)mv].army < 0) {
                    joinCity(mv, to);
                    if (P[(size_t)mv].at >= 0 && C[(size_t)to].hall >= 0) goIn(mv, C[(size_t)to].hall);
                    refreshLook(mv);
                }
            }
            opinion(ni, k, great ? 60 : 40);
            opinion(k, ni, great ? 60 : 40);
            if (atWar(ni, k)) makePeace(ni, k);
            if (great && rule(RU_ALLY) == 0) ally2(ni, k, true);
            break;
        }
        case PK_FLAG: {
            const int nn = secede(q.aim, id);
            if (nn >= 0 && li >= 0 && P[(size_t)li].nation == nn) {
                crown(nn, li, 2);
                if (great)
                    for (int c : N[(size_t)nn].cities) C[(size_t)c].loyalty = 95;
            }
            break;
        }
        case PK_REVIVE: reviveNation(q.city, q.aim, li, id); break;
        case PK_RING: {  // 小さな国どうしが手を結ぶ
            const int s = q.aim;
            if (s < 0 || !N[(size_t)s].alive) break;
            int k = 0;
            std::vector<std::pair<f32, int>> v;
            for (int j = 0; j < (int)N.size(); j++)
                if (j != ni && j != s && N[(size_t)j].alive && N[(size_t)j].rank <= Rank::Middle && !atWar(j, ni) && !ally(j, s)
                    && (R(ni, j).pact & PA_MET))
                    v.push_back({-(R(j, ni).op - R(j, s).op), j});
            std::sort(v.begin(), v.end());
            for (auto& e : v) {
                if (k >= (great ? 5 : 3)) break;
                ally2(ni, e.second, true);
                opinion(ni, e.second, 25);
                opinion(e.second, ni, 25);
                opinion(e.second, s, -20);
                k++;
            }
            opinion(s, ni, -15);
            break;
        }
        case PK_FLEET: {  // 海の向こうの、一番住みやすい所へ
            const City& c = C[(size_t)q.city];
            const vec2 me{(f32)c.cx + .5f, (f32)c.oy - .5f};
            for (const ivec2& s : sitesFor(c.race, 14))
                if (!sameLand(me, {(f32)s.x + .5f, (f32)s.y + .5f}) && reach(me, {(f32)s.x + .5f, (f32)s.y + .5f}, true, nullptr)) {
                    if (sendSettlers(q.city, s, clamp(c.pop / (great ? 5 : 8), 14, 60), id) >= 0) return;
                    break;
                }
            C[(size_t)q.city].gold += great ? 400.f : 160.f;
            break;
        }  // 新しい土地は見つからず、めずらしい品を持ち帰った
        case PK_COPY: {
            const int k = q.aim;
            if (n.capital < 0) break;
            const City& c = C[(size_t)n.capital];
            if (N[(size_t)k].level > c.level) learn(n.capital, c.level + 1, 3, k);  // 相手も知らない時代の技は、写せない
            n.study = tmin(.98f, n.study + (great ? .4f : .15f));
            if (!great) opinion(k, ni, -12);
            break;
        }
        case PK_ARSON: {
            const City& t = C[(size_t)q.aim];
            int best = -1;
            f32 bs = -1;
            for (int b : t.bld) {
                const Building& u = B[(size_t)b];
                if (u.type != BT_FAC || u.kind != F_STORE || !u.done || u.store < 0) continue;
                f32 s = 0;
                for (int r = 0; r < FOODS; r++) s += (f32)S[(size_t)u.store].amt[r];
                if (s > bs) {
                    bs = s;
                    best = b;
                }
            }
            if (best >= 0) damageBuilding(best, (f32)B[(size_t)best].hpMax * (great ? 1.1f : .7f), true, false, ni);
            if (!great) opinion(t.nation, ni, -18);
            break;
        }
        case PK_LETTER: {
            const int a = q.aim & 255, b = q.aim >> 8;
            if (!N[(size_t)a].alive || !N[(size_t)b].alive) break;
            const f32 v = great ? -70.f : -45.f;
            opinion(a, b, v);
            opinion(b, a, v);
            R(a, b).grudge = tmin(100.f, R(a, b).grudge + 25);
            R(b, a).grudge = tmin(100.f, R(b, a).grudge + 25);
            if ((great || rng.chance(.5f)) && (R(a, b).pact & PA_ALLY)) ally2(a, b, false);
            break;
        }
        case PK_KEY:
            C[(size_t)q.aim].keyBy = ni;
            if (great) C[(size_t)q.aim].loyalty = tmax(0.f, C[(size_t)q.aim].loyalty - 20.f);
            break;
        default: break;
    }
}

}  // namespace gb::sim
