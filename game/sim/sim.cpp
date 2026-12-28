// 世界を進める中心: 作る・1 tick 進める・ルールを変える・歴史に書く
#include "game/sim/sim.h"

#include "game/sim/path.h"

namespace gb::sim {
using art::Race;

Sim::Sim() : paths(new Paths(*this)) {
    for (int r = 1; r < RULES; r++) ruleW[r] = ruleDef(r).def;
    for (auto& q : ruleR) std::fill(std::begin(q), std::end(q), RULE_UNSET);
}
Sim::~Sim() { delete paths; }

// 途中で場所が動くと困るので、入れ物の大きさは先に決めておく
void Sim::reserveAll() {
    popCap = w.w <= 256 ? 10000 : (w.w <= 576 ? 30000 : 50000);
    beastCap = clamp((int)((i64)w.w * w.h / 80), 600, 20000);
    const size_t p = (size_t)((f32)popCap * 1.15f) + 1000;
    P.reserve(p);
    X.reserve(p);
    A.reserve((size_t)beastCap + 512);
    B.reserve(30000);
    C.reserve(4096);
    N.reserve(MAXN);
    S.reserve(12000);
    armies.reserve(400);
    plots.reserve(1024);
    cultures.reserve(256);
    religions.reserve(200);
    colonies.reserve(512);
    wars.reserve(512);
    hazards.reserve(256);
    shots.reserve(3000);
    ruins.reserve(200);
    gw = w.w / GC + 1;
    gh = w.h / GC + 1;
    gridP.assign((size_t)(gw * gh), -1);
    gridA.assign((size_t)(gw * gh), -1);
}

void Sim::create(const GenParams& g, JobSystem& j, const std::function<void(f32, const char*)>& prog, Pace pc, int startLv, int people) {
    js = &j;
    gen = g;
    seed = g.seed;
    rng.reseed(g.seed ^ 0x9e3779b97f4a7c15ull);
    pace = pc;
    ruleW[RU_TECH] = (u8)pc;
    w.generate(g, j, [&](f32 k, const char* s) {
        if (prog) prog(k * .8f, s);
    });
    reserveAll();
    zone.assign((size_t)((w.w / ZONE) * (w.h / ZONE)), 0);
    rel.assign((size_t)(MAXN * MAXN), {});
    regDirty = true;
    paths->rebuild();
    rebuildGrid();
    if (worldName.empty()) worldName = nationBase((int)rng.below(7), rng.next()) + "の世界";
    if (g.civs > 0) {  // 7 つの種族から順に、住みやすい所へ国を置く
        if (prog) prog(.82f, "人々が目をさます");
        startLv = clamp(startLv, 1, MAX_LEVEL);
        people = clamp(people, 40, popCap * 6 / 10);
        std::vector<int> made;
        const int from = (int)rng.below((u32)RACE_N), each = tmax(12, people / g.civs);
        for (int k = 0; k < g.civs; k++) {
            const int race = g.civs >= RACE_N ? k % RACE_N : (from + k * 3) % RACE_N;
            std::vector<ivec2> at = sitesFor(race, 1);
            if (at.empty()) continue;
            const int towns = clamp(each / 380 + (each % 380 > 190), 1, 6),
                      n = foundNation(race, {(f32)at[0].x, (f32)at[0].y}, each / towns, startLv);
            if (n < 0) continue;
            made.push_back(n);
            for (int t = 1; t < towns; t++) {  // 途中の時代から始めるときは、街をいくつか持つ国にする
                const vec2 me{(f32)at[0].x, (f32)at[0].y};
                std::vector<ivec2> more = sitesFor(race, 24);
                int best = -1;
                f32 bd = 1e18f;
                for (size_t q = 0; q < more.size(); q++) {
                    const vec2 z{(f32)more[q].x, (f32)more[q].y};
                    const f32 d = dist2(z, me);
                    if (d < bd && sameLand(me, z)) {
                        bd = d;
                        best = (int)q;
                    }
                }
                if (best < 0) break;
                readyTown(n, race, {(f32)more[(size_t)best].x, (f32)more[(size_t)best].y}, each / towns, tmax(1, startLv - (int)rng.below(2)));
            }
            refreshNation(n);
        }
    }
    if (g.animals) {
        if (prog) prog(.93f, "動物たちが集まる");
        stockWorld();
    }
    ageEnd = month() + (i32)(rng.range(20, 60) * YM);
    warmth = std::cos((seasonF() - 1.5f) * (TAU / 4.f)) * .15f;
    births = deaths = 0;
    census();
    rebuildGrid();
    zoneDirty = true;
    fx.clear();
    if (prog) prog(1.f, "世界がはじまる");
}

// ------------------------------------------------------------ 1 tick
void Sim::rebuildGrid() {  // 外にいる人と動物を、近くの物を探すための升目に入れる
    std::fill(gridP.begin(), gridP.end(), -1);
    std::fill(gridA.begin(), gridA.end(), -1);
    nextP.resize(P.size());
    nextA.resize(A.size());
    auto cell = [&](vec2 q) { return (size_t)(clamp((int)q.y / GC, 0, gh - 1) * gw + clamp((int)q.x / GC, 0, gw - 1)); };
    for (int i : out_) {
        const Person& p = P[(size_t)i];
        if (!p.alive() || p.at >= 0 || (p.flags & PF_ABOARD)) continue;
        i32& h = gridP[cell(p.pos)];
        nextP[(size_t)i] = h;
        h = i;
    }
    for (size_t i = 0; i < A.size(); i++)
        if (A[i].alive()) {
            i32& h = gridA[cell(A[i].pos)];
            nextA[i] = h;
            h = (i32)i;
        }
}

void Sim::worldTick(int m) {  // 世界全体の月ごとの仕事。同じ tick に重ならないように分ける
    switch (m) {
        case 1: census(); break;
        case 2: updateWars(); break;
        case 3: updatePlots(); break;
        case 4: updateJumps(); break;
        case 5: updateRemains(); break;
        case 6: naturalEvents(); break;
        case 7:
            if (month() % 3 == 0) updateColonies();
            break;
        case 8:
            if (moy() == 0) yearly();
            break;
        case 9:
            if (moy() == 0 && year() % log.lapseEvery == 0) takeLapse();
            break;
        case 10:
            if (moy() == 0 && year() % 5 == 0) sweep();
            break;
        case 11: giftMonth(); break;
        default: break;
    }
}

void Sim::flush() {
    if (queue.empty()) return;
    std::vector<Cmd> q;
    q.swap(queue);
    for (Cmd& c : q) {
        c.tick = tick;
        apply(c);
        done.push_back(std::move(c));
    }
    if (done.size() > 24000) done.erase(done.begin(), done.begin() + 4000);  // 操作の記録は、新しい 2 万件だけ残す
}
void Sim::step() {
    const f64 t0 = nowSec();
    f64 a = t0, rest = 0;
    f32 part[7] = {};
    int at = 0;
    auto lap = [&](f32& to) {
        const f64 b = nowSec();
        part[at++] = (f32)((b - a) * 1000.);
        to = to * .95f + (f32)((b - a) * 1000.) * .05f;
        a = b;
        if (yield) {
            yield();
            a = nowSec();
            rest += a - b;
        }
    };
    flush();
    if (regDirty && tick % 32 == 0) paths->rebuild();
    if (tick % 4 == 0) rebuildGrid();
    const int m = (int)(tick % MONTH);
    booms_ = 0;
    updateWeather();
    if (!hazards.empty()) updateHazards();
    if (tick % 4 == 0) updateFire();
    updateLand();
    if (!shots.empty()) updateShots();
    towers();
    lap(perf.env);
    updateOut();
    lap(perf.people);
    updateAnimals();
    if (steer.uid) steerTick();
    if (!gifts.empty() && tick % 16 == 0) giftTick();
    lap(perf.animals);
    for (size_t i = (size_t)m; i < P.size(); i += (size_t)MONTH)
        if (P[i].alive()) personMonth((int)i);
    lap(perf.monthly);
    for (size_t c = 0; c < C.size(); c++)
        if (C[c].alive && (int)(c * 37 % MONTH) == m) cityMonth((int)c);
    lap(perf.city);
    for (size_t n = 0; n < N.size(); n++)
        if (N[n].alive && (int)((n * 53 + 11) % MONTH) == m) nationMonth((int)n);
    worldTick(m);
    for (size_t k = 0; k < armies.size(); k++)
        if (armies[k].alive) armyTick((int)k);
    lap(perf.nation);
    doPaths();
    tick++;
    lap(perf.path);
    const f32 ms = (f32)((nowSec() - t0 - rest) * 1000.);
    perf.total = perf.total * .95f + ms * .05f;
    if (ms > perf.worst) {
        perf.worst = ms;
        perf.worstAt = tick - 1;
        std::copy(std::begin(part), std::end(part), perf.part);
    }
}

// ------------------------------------------------------------ ルール
void Sim::setRule(int r, int v, int nation, int race) {
    if (r < 1 || r >= RULES || v < 0) return;
    const int most = tmax(1, (int)ruleDef(r).opt.size()) - 1;
    if (v != RULE_UNSET) v = tmin(v, most);
    const bool local = r <= RULE_LOCAL && (nation >= 0 || race >= 0);
    if (v == RULE_UNSET && !local) return;
    u8& at = local ? (nation >= 0 ? N[(size_t)nation].rule[r] : ruleR[race][r]) : ruleW[r];
    if (at == v) return;
    const u8 was = at;
    at = (u8)v;
    const vec2 mid{(f32)w.w * .5f, (f32)w.h * .5f};
    const int cap = nation >= 0 ? N[(size_t)nation].capital : -1;
    const vec2 where = cap >= 0 ? vec2{(f32)C[(size_t)cap].cx, (f32)C[(size_t)cap].cy} : mid;
    const int now = v == RULE_UNSET ? ruleW[r] : v;
    noteW(LK_RULE, 3, where, nation, -1, race >= 0 && nation < 0 ? raceDef(race).name : "", "", r << 8 | now);
    // 途中で変えたときの決まり
    auto mine = [&](const Person& p) { return p.alive() && (nation < 0 || p.nation == nation) && (race < 0 || p.race == race); };
    if (r == RU_HUNGER && now == 0)
        for (Person& p : P)
            if (mine(p)) p.hunger = 0;  // 全員が満腹から始まる
    if (r == RU_ARMY && now == 2) {     // 兵士は街へ帰る。装備は倉庫に残る
        for (size_t k = 0; k < armies.size(); k++)
            if (armies[k].alive && armies[k].state != AR_SETTLE && (nation < 0 || armies[k].nation == nation)
                && (race < 0 || N[(size_t)armies[k].nation].race == race))
                disband((int)k);
        for (size_t i = 0; i < P.size(); i++)
            if (mine(P[i]) && P[i].job == (u8)Job::Soldier) {
                if (P[i].city >= 0)
                    for (Item& it : X[i].gear) {
                        if (it.has()) C[(size_t)P[i].city].res[it.mat >= 3 ? R_IRON : R_WOOD] += 1;
                        it = {};
                    }
                dropWork((int)i);
                refreshLook((int)i);
            }
    }
    if (r == RU_REBEL && now == 2)
        for (size_t k = 0; k < wars.size(); k++)
            if (wars[k].alive && wars[k].cause == 3) endWar((int)k, -1, 0);  // 反乱は話し合いに変わる
    if (r == RU_TECH && now <= 2) pace = (Pace)now;
    if (r == RU_AUTOMA && now == 1 && was == 0) zoneDirty = true;
    if (r == RU_SEASON || r == RU_WEATHER) rainTo = 0;
}

// ------------------------------------------------------------ 歴史に書く
i32 Sim::nameN(int n) { return n < 0 || n >= (int)N.size() ? 0 : log.name(Nk::Nation, N[(size_t)n].uid, N[(size_t)n].name, N[(size_t)n].col0); }
i32 Sim::nameC(int c) {
    return c < 0 || c >= (int)C.size()
        ? 0
        : log.name(Nk::City, C[(size_t)c].uid, C[(size_t)c].name, C[(size_t)c].nation >= 0 ? N[(size_t)C[(size_t)c].nation].col0 : 0);
}
i32 Sim::nameP(int i) {
    if (i < 0 || i >= (int)P.size() || !P[(size_t)i].uid) return 0;
    P[(size_t)i].flags |= PF_NOTED;
    return log.name(Nk::Person, P[(size_t)i].uid, nameOf(i));
}
u32 Sim::note(Lk k, int big, vec2 at, int na, int nb, int city, int pa, int pb, i32 v, u32 cause) {
    LogRec r;
    r.kind = k;
    r.big = (u8)clamp(big, 1, 5);
    r.month = month();
    r.x = (i16)at.x;
    r.y = (i16)at.y;
    r.na = nameN(na);
    r.nb = nameN(nb);
    r.city = nameC(city);
    r.pa = nameP(pa);
    r.pb = nameP(pb);
    r.v = v;
    r.cause = cause;
    return log.add(r);
}
u32 Sim::noteW(Lk k, int big, vec2 at, int na, int city, const std::string& a, const std::string& b, i32 v, u32 cause) {
    LogRec r;
    r.kind = k;
    r.big = (u8)clamp(big, 1, 5);
    r.month = month();
    r.x = (i16)at.x;
    r.y = (i16)at.y;
    r.na = nameN(na);
    r.city = nameC(city);
    r.pa = a.empty() ? 0 : log.name(Nk::Other, 0, a);
    r.pb = b.empty() ? 0 : log.name(Nk::Other, 0, b);
    r.v = v;
    r.cause = cause;
    return log.add(r);
}
void Sim::sweep() {  // 5 年に 1 度、だれも使わなくなった名前を台帳から外す
    if (log.names.size() < 20000) return;
    std::vector<i32*> use;
    auto mem = [&](PersonX& x) {
        for (MemItem& m : x.mem)
            if (m.who && m.kind != (u8)Mem::PlotWon && m.kind != (u8)Mem::PlotLost && m.kind != (u8)Mem::Caught) use.push_back((i32*)&m.who);
    };
    for (size_t i = 0; i < P.size(); i++)
        if (P[i].alive()) mem(X[i]);
    for (Jump& j : jumps)
        for (PersonX& x : j.x) mem(x);
    for (Ruin& r : ruins) {
        use.push_back(&r.city);
        use.push_back(&r.nation);
    }
    log.sweepNames(use);
}

int Sim::pickPerson(vec2 at, f32 r) const {  // 画面で押した所に一番近い、外の人
    int best = -1;
    f32 bd = r * r;
    for (int i : out_) {
        const Person& p = P[(size_t)i];
        if (!p.alive() || p.at >= 0) continue;
        const f32 d = dist2(p.pos + vec2{0, .6f}, at);
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    return best;
}

// ------------------------------------------------------------ 世界の指紋。同じ世界かどうかを比べる
u64 Sim::hash() const {
    u64 h = 0xcbf29ce484222325ull;
    auto mix = [&](const void* d, size_t n) {
        const u8* p = (const u8*)d;
        while (n >= 8) {
            u64 v;
            std::memcpy(&v, p, 8);
            h = (h ^ v) * 0x9fb21c651e98df25ull;
            h ^= h >> 32;
            p += 8;
            n -= 8;
        }
        u64 v = 0;
        if (n) {
            std::memcpy(&v, p, n);
            h = (h ^ v) * 0x9fb21c651e98df25ull;
            h ^= h >> 32;
        }
    };
    auto one = [&](const auto& v) { mix(&v, sizeof(v)); };
    one(tick);
    one(rng.s);
    one(pop);
    one(beasts);
    one(uidNext);
    one(rainK);
    one(warmth);
    for (auto* v : {&w.height, &w.biome, &w.over, &w.flags, &w.fire, &w.burn}) mix(v->data(), v->size());
    mix(w.obj.data(), w.obj.size() * 2);
    mix(w.occ.data(), w.occ.size() * 4);
    mix(zone.data(), zone.size() * 2);
    for (size_t i = 0; i < P.size(); i++) {
        const Person& p = P[i];
        one(p.flags);
        if (!p.alive()) continue;
        one(p.pos);
        one(p.uid);
        one(p.city);
        one(p.home);
        one(p.work);
        one(p.at);
        one(p.hp);
        one(p.act);
        one(p.job);
        const PersonX& x = X[i];
        one(x.money);
        one(x.spouse);
        mix(x.skill, sizeof(x.skill));
        mix(x.tr, sizeof(x.tr));
    }
    for (const Animal& a : A) {
        one(a.flags);
        if (a.alive()) {
            one(a.pos);
            one(a.hp);
            one(a.uid);
            one(a.state);
        }
    }
    for (const City& c : C) {
        one(c.alive);
        if (c.alive) {
            mix(c.res, sizeof(c.res));
            one(c.gold);
            one(c.pop);
            one(c.level);
            one(c.loyalty);
        }
    }
    for (const Nation& n : N) {
        one(n.alive);
        if (n.alive) {
            one(n.study);
            one(n.gold);
            one(n.level);
            one(n.techs);
        }
    }
    for (const Building& b : B) {
        one(b.type);
        if (b.type) {
            one(b.hp);
            one(b.stage);
            one(b.folk);
            one(b.prog);
        }
    }
    for (const auto& [id, g] : gifts) {
        one(id);
        one(g.powers);
        mix(g.traits.data(), g.traits.size());
        one(g.arms.size());
        one(g.cool);
        one(g.grow);
    }
    for (const Hazard& z : hazards) {
        one(z.kind);
        one(z.pos);
        one(z.life);
    }
    one(shots.size());
    for (const LogRec& r : log.rec) {
        one(r.id);
        one(r.kind);
    }
    return h;
}

}  // namespace gb::sim
