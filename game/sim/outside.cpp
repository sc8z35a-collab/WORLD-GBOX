// 外にいる人: 用事を選んで出かけ、歩き、仕事や遊びをして、家か職場に帰る
// 出かけるのは月に 1 度まで。道を探す計算は tick の終わりにまとめて並列で行う
#include "game/sim/path.h"
#include "game/sim/sim.h"

namespace gb::sim {
using art::Prop;

constexpr int OUT_MAX = 10000;  // 世界で同時に外にいる人の上限

f32 Sim::night() const { return smoothstep(.27f, .42f, std::fabs(dayF() - .5f)); }
bool Sim::passable(int i, int x, int y) const {
    if (!w.in(x, y)) return false;
    const int t = w.at(x, y);
    if (w.land(t)) return true;
    if (i < 0 || !(P[(size_t)i].flags & PF_GIFT)) return false;
    const Person& p = P[(size_t)i];
    return power(p, 0) || (power(p, 1) && w.water(t))
        || (power(p, 6) && !w.water(t) && !(w.flags[(size_t)t] & TF_LAVA));  // 空を飛ぶ, 水中で息をする, 地中を進む
}

void Sim::goOut(int i, vec2 at) {
    Person& p = P[(size_t)i];
    if (p.at >= 0) p.last = (u16)(p.at + 1);
    p.at = -1;
    p.pos = p.prev = at;
    p.stun = 0;
    stop(p);
    if (!(p.flags & PF_OUT)) {
        p.flags |= PF_OUT;
        out_.push_back(i);
    }
}
void Sim::goIn(int i, int b) {
    Person& p = P[(size_t)i];
    const bool look = p.act >= (u8)Act::Farm && p.act <= (u8)Act::Study;
    stop(p);
    p.at = b;
    p.act = (u8)Act::Inside;
    p.phase = 0;
    p.veh = 0;
    p.carry = 0;
    p.tries = 0;
    p.target = -1;
    p.stun = 0;
    p.flags &= (u16) ~(PF_SWIM | PF_TRAVEL | PF_BURN | PF_ABOARD | PF_MILITIA);
    p.pos = p.prev = B[(size_t)b].door();
    if (look) refreshLook(i);
}

// ------------------------------------------------------------ 歩く
f32 Sim::speedOf(int i) const {
    const Person& p = P[(size_t)i];
    const PersonX& x = X[(size_t)i];
    const Gift* g = p.flags & PF_GIFT ? gift(p.uid) : nullptr;
    if (g && on(*g, ST_SLEEP)) return 0;
    const u32 pw = g ? g->powers : 0u;
    f32 s = (.150f + (f32)x.stat[S_DEX] * .0032f) * raceDef(p.race).speed * (f32)x.mod[M_SPEED] / 256.f;
    if (!p.adult()) s *= .92f;
    if (p.flags & (PF_SICK | PF_OLD)) s *= .75f;
    if (p.hunger >= 3) s *= .8f;
    if (p.nation >= 0) s *= 1.f + N[(size_t)p.nation].fx[FX_SPEED] * .12f;
    if (p.veh) s = .19f * vehDef(p.veh - 1).speed;
    if (p.act == (u8)Act::Flee) s *= 1.35f;
    const int t = w.clampAt((int)p.pos.x, (int)p.pos.y);
    const size_t z = (size_t)t;
    const bool fly = p.veh && p.veh - 1 >= (int)Vehicle::Airship, boat = p.veh && p.veh - 1 <= (int)Vehicle::Submarine;
    if (fly || boat) return s;
    if (g && on(*g, ST_CHEER)) s *= 1.12f;
    if (pw & 1) return s * 1.25f;
    if (w.flags[z] & TF_ROAD)
        s *= 1.35f;
    else if (w.water(t))
        s *= p.race == (u8)Race::Nerea || (pw & 2) ? .95f : .5f;
    else if (w.height[z] >= H_HILL && !(pw & 64))
        s *= .72f;
    return s;
}
void Sim::movePerson(int i) {
    Person& p = P[(size_t)i];
    p.prev = p.pos;
    if (!(p.flags & PF_ALIVE) || p.at >= 0) return;
    if (p.stun) {
        p.stun--;
        return;
    }
    if (p.pathI >= p.pathN || (p.flags & PF_ABOARD)) return;
    f32 s = speedOf(i);
    if (s <= 0) return;
    const u32 h = p.uid * 2654435761u;
    const vec2 lane{(f32)(h >> 28) * .032f + .26f, (f32)((h >> 24) & 15) * .032f + .26f};
    p.anim++;  // 人ごとに少しずれた列を歩く
    for (int g = 0; g < 4 && p.pathI < p.pathN; g++) {
        vec2 d = vec2{(f32)p.px[p.pathI], (f32)p.py[p.pathI]} + lane - p.pos;
        f32 l = length(d);
        if (l <= s) {
            p.pos += d;
            s -= l;
            p.pathI++;
            continue;
        }
        vec2 v = d / l;
        p.pos += v * s;
        p.dir = std::fabs(v.x) > std::fabs(v.y) * .8f ? (v.x > 0 ? 2 : 3) : (v.y > 0 ? 1 : 0);
        break;
    }
}

// 目的地へ向かう。近ければその場で、遠ければ依頼を出して tick の終わりに道をもらう
bool Sim::go(int i, vec2 to, bool) {
    Person& p = P[(size_t)i];
    road_ = false;
    stop(p);
    to = {clamp(to.x, .5f, (f32)w.w - .5f), clamp(to.y, .5f, (f32)w.h - .5f)};
    p.gx = (u16)to.x;
    p.gy = (u16)to.y;
    p.phase = 0;
    if (dist2(p.pos, to) < .8f) return true;
    auto put = [&](vec2 v) {
        p.px[p.pathN] = (u16)v.x;
        p.py[p.pathN] = (u16)v.y;
        p.pathN++;
    };
    const bool boat = p.veh && p.veh - 1 <= (int)Vehicle::Submarine;
    if ((p.veh && p.veh - 1 >= (int)Vehicle::Airship) || power(p, 0)) {
        put(to);
        return true;
    }
    const f32 d2 = dist2(p.pos, to);
    if (!boat) {
        if (p.city >= 0 && d2 > 45 && C[(size_t)p.city].level >= 2) {  // 街の中では道に沿って歩く
            const City& c = C[(size_t)p.city];
            auto snap = [](f32 v, int o) { return (f32)(o + 5 * (int)std::floor((v - (f32)o) / 5.f + .5f)) + .5f; };
            auto near = [&](vec2 v) { return std::fabs(v.x - (f32)c.cx) < 80 && std::fabs(v.y - (f32)c.cy) < 80; };
            if (near(p.pos) && near(to)) {
                const f32 ya = snap(p.pos.y - .3f, c.oy), yb = snap(to.y, c.oy);
                for (int k = 0; k < 2; k++) {
                    f32 xc = snap(k ? to.x : p.pos.x + (to.x > p.pos.x ? 1.5f : -1.5f), c.ox);
                    vec2 a{p.pos.x, ya}, b{xc, ya}, e{xc, yb}, f{to.x, yb};
                    if (paths->clear(p.pos, a) && paths->clear(a, b) && paths->clear(b, e) && paths->clear(e, f) && paths->clear(f, to)) {
                        put(a);
                        put(b);
                        put(e);
                        put(f);
                        put(to);
                        road_ = true;
                        return true;
                    }
                }
            }
        }
        if (d2 < 3600 && paths->clear(p.pos, to)) {
            put(to);
            return true;
        }
        if (!sameLand(p.pos, to)) {
            if ((p.flags & PF_GIFT) && (power(p, 1) || power(p, 6)) && passable(i, (int)to.x, (int)to.y)) {
                put(to);
                return true;
            }
            return false;
        }  // 海の中や地中は、まっすぐ進む
    }
    req_.push_back(i);
    return true;
}
void Sim::doPaths() {
    if (req_.empty()) return;
    std::sort(req_.begin(), req_.end());
    req_.erase(std::unique(req_.begin(), req_.end()), req_.end());  // 同じ人の道は 1 本だけ (2 つの担当が同時に書かないように)
    js->parallelFor((int)req_.size(), 4, [&](int a, int b, int lane) {
        std::vector<ivec2> rt;
        for (int k = a; k < b; k++) {
            Person& p = P[(size_t)req_[(size_t)k]];
            if (!p.alive()) continue;
            const bool boat = p.veh && p.veh - 1 <= (int)Vehicle::Submarine;
            const vec2 to{(f32)p.gx + .5f, (f32)p.gy + .5f};
            vec2 sub = to;
            bool ok = true;
            if (dist2(p.pos, to) > 50 * 50) {
                ok = paths->regions(p.pos, to, boat, rt, lane);
                if (ok)
                    for (auto& q : rt) {
                        vec2 v{(f32)q.x + .5f, (f32)q.y + .5f};
                        if (dist2(v, p.pos) > 34 * 34) {
                            sub = v;
                            break;
                        }
                    }
            }
            p.pathI = 0;
            p.pathN = ok ? (u8)paths->local(p.pos, sub, boat, p.px, p.py, 12, lane) : 0;
            if (!p.pathN) p.tries = 200;  // 道がない
        }
    });
    perf.paths += (int)req_.size();
    req_.clear();
}
void Sim::repath(int i) {  // 途中の目印に着いたら次の区間へ。だめなら帰る
    Person& p = P[(size_t)i];
    const bool far = p.act == (u8)Act::Migrate || p.act == (u8)Act::Trade || p.act == (u8)Act::Settle;
    p.tries++;
    if (p.tries < (far ? 90 : 16) && go(i, {(f32)p.gx + .5f, (f32)p.gy + .5f})) return;
    if (p.act == (u8)Act::Home || p.tries >= 200 || far) {  // 帰り道もないときは、家の中にいることにする
        const City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
        int b = p.home >= 0 ? p.home : (c ? c->hall : -1);
        p.goal = -1;
        if (b >= 0) {
            goIn(i, b);
            return;
        }
    }
    p.tries = 0;
    goHome(i);
}

// ------------------------------------------------------------ 出かける
void Sim::planOuting(int i) {
    Person& p = P[(size_t)i];
    if ((p.flags & PF_OUT) || p.at < 0 || p.city < 0) return;
    const City& c = C[(size_t)p.city];
    f32 k = (f32)outCap(c) * 1.05f / (f32)tmax(1, c.pop);
    const Job j = (Job)p.job;
    if (p.goal >= 0)
        k = 1;
    else if (j >= Job::Gatherer && j <= Job::Builder)
        k *= 1.7f;
    else if (j == Job::Guard || j == Job::Merchant)
        k *= 1.5f;
    else if (!p.adult() && ageY(p) < 5)
        k *= .25f;
    else if (p.flags & (PF_SICK | PF_OLD))
        k *= .5f;
    if (!rng.chance(k)) return;
    f32 t = rng.chance(.06f) ? rng.range(.72f, .98f) : rng.range(.23f, .66f);
    wake_[(size_t)(t * MONTH)].push_back(i);  // 朝から夕方までに出る。夜に出る人は少し
}

void Sim::startOuting(int i) {
    Person& p = P[(size_t)i];
    PersonX& x = X[(size_t)i];
    if (!p.alive() || p.at < 0 || p.city < 0 || p.army >= 0 || (p.flags & PF_OUT)) return;
    City& c = C[(size_t)p.city];
    if (c.outN >= outCap(c) || (int)out_.size() >= OUT_MAX) return;
    const Job job = (Job)p.job;
    const bool arm = job == Job::Soldier || job == Job::Guard;
    if (c.siegeBy >= 0 && !arm) return;
    if ((p.flags & PF_GIFT) && status(p, ST_SLEEP)) return;
    struct Opt {
        Act a;
        f32 s;
        u8 why;
    } o[20];
    int n = 0;
    auto add = [&](Act a, f32 s, WhyId why) {
        if (s > 1 && n < 20) o[n++] = {a, s + rng.f() * 9.f, (u8)why};
    };
    const f32 soc = 1.f + (f32)axisOf(i, X_SOCI) * .008f, dil = (f32)axisOf(i, X_DILI) * .15f, cur = (f32)axisOf(i, X_CURI);
    auto want = [&](Ok k) { return c.ord0[(int)k] < c.ord0[(int)k + 1]; };
    if (p.goal >= 0 && C[(size_t)p.goal].alive) add(Act::Migrate, 200, (WhyId)x.why);
    if (p.adult() && job != Job::None) {
        const bool low = c.foodMonths < 2;
        const f32 s = 46.f + dil + (low ? 12.f : 0.f);
        const WhyId why = low ? W_NEEDFOOD : (dil > 4 ? W_DILIGENT : W_DUTY);
        switch (job) {
            case Job::Farmer:
                if (want(Ok::Farm)) add(Act::Farm, s + 8, moy() >= 5 && moy() <= 8 ? W_HARVEST : why);
                break;
            case Job::Gatherer:
                if (want(Ok::Gather)) add(Act::Gather, s, why);
                break;
            case Job::Fisher: add(Act::Fish, s, why); break;
            case Job::Hunter: add(Act::Hunt, s, why); break;
            case Job::Lumber:
                if (want(Ok::Chop)) add(Act::Chop, s, why);
                if (want(Ok::Plant)) add(Act::Plant, s - 4, W_DUTY);
                break;
            case Job::Miner:
                if (want(Ok::Mine)) add(Act::Mine, s, why);
                break;
            case Job::Builder:
                if (want(Ok::Build)) add(Act::Build, s + 10, W_NEEDBUILD);
                if (want(Ok::Clean)) add(Act::Dig, s + 4, W_CLEAN);
                break;
            case Job::Merchant:
                add(Act::Trade, 30.f + rng.f() * 30.f, W_TRADE);
                add(Act::Market, s, W_DUTY);
                break;
            case Job::Scholar:
                if (want(Ok::Dig)) add(Act::Dig, s + 6, W_DIG);
                add(Act::Study, s, W_LEARN);
                break;
            case Job::Priest: add(Act::Pray, s, W_FAITH); break;
            case Job::Guard:
            case Job::Soldier: add(Act::Patrol, s, W_DUTY); break;
            default: add(Act::Haul, s - 6, W_DUTY); break;
        }
    }
    if (!p.adult()) {
        add(Act::Play, 52, W_KID);
        if (ageY(p) > 6 && c.fac[F_SCHOOL]) add(Act::Study, 46, W_LEARN);
    }
    if (p.flags & PF_SICK)
        add(Act::Heal, 60, W_SICK);
    else if (p.hp < p.hpMax * 6 / 10)
        add(Act::Heal, 52, W_HURT);
    if (p.adult() && x.money > 30 && c.fac[F_MARKET]) add(Act::Market, 22.f + tmin(20.f, (f32)x.money * .02f), W_RICH);
    if (rule(RU_REBEL, p.nation, p.race) != 2 && p.adult() && p.mood < 70 && c.loyalty < 35)
        add(Act::Protest, 58.f - (f32)p.mood * .3f + (f32)axisOf(i, X_AGGR) * .1f, W_ANGRY);
    if (x.mem[0].emo < -60 && month() - x.mem[0].month < 5) add(Act::Mourn, 62, W_GRIEF);
    if (p.adult() && byUid(x.spouse) < 0 && !(p.flags & PF_OLD)) add(Act::Court, 20.f + rng.f() * 16.f, W_LOVE);
    add(Act::Chat, (255.f - (f32)p.social) * .16f * soc + 8, W_LONELY);
    add(Act::Play, (255.f - (f32)p.fun) * .20f, W_BORED);
    if (x.religion >= 0) add(Act::Pray, (255.f - (f32)p.faith) * .15f, W_FAITH);
    add(Act::Stroll, 20.f + cur * .16f, W_CURIOUS);
    // 点数の高い順に 3 つを覚え、できる物を始める
    for (int a = 0; a < n; a++)
        for (int b = a + 1; b < n; b++)
            if (o[b].s > o[a].s) std::swap(o[a], o[b]);
    for (int k = 0; k < WHYS; k++) {
        x.opt[k] = k < n ? (u8)o[k].a : 0;
        x.optS[k] = k < n ? (u8)clamp(o[k].s, 0.f, 255.f) : 0;
    }
    const int from = p.at;
    goOut(i, B[(size_t)from].door());
    c.outN++;
    for (int k = 0; k < tmin(n, 4); k++) {
        x.why = o[k].why;
        p.tries = 0;
        if (startAct(i, o[k].a)) return;
    }
    goIn(i, from);
}

int Sim::nearestFac(int city, int fac, vec2 at) const {
    int best = -1;
    f32 bd = 1e18f;
    if (city < 0 || !C[(size_t)city].fac[fac]) return -1;
    for (int b : C[(size_t)city].bld) {
        const Building& q = B[(size_t)b];
        if (q.type != BT_FAC || q.kind != fac || !q.done) continue;
        f32 d = dist2(at, q.door());
        if (d < bd) {
            bd = d;
            best = b;
        }
    }
    return best;
}
bool Sim::pickOrder(int i, Ok kind) {
    Person& p = P[(size_t)i];
    City& c = C[(size_t)p.city];
    const u32 a = c.ord0[(int)kind], b = c.ord0[(int)kind + 1];
    if (a >= b) return false;
    auto where = [&](const Order& o) -> vec2 {
        if (kind == Ok::Build) return B[(size_t)o.at].door();
        if (kind == Ok::Hunt) return A[(size_t)o.at].pos;
        return {(f32)(o.at % w.w) + .5f, (f32)(o.at / w.w) + .5f};
    };
    int best = -1;
    f32 bd = 1e18f;
    const int tryN = tmin(14, (int)(b - a) * 2);
    for (int g = 0; g < tryN; g++) {
        int k = (int)(a + rng.below(b - a));
        const Order& o = c.orders[(size_t)k];
        if (o.done || o.taken >= o.need) continue;
        f32 d = dist2(p.pos, where(o));
        if (d < bd) {
            bd = d;
            best = k;
        }
    }
    if (best < 0) return false;
    Order& o = c.orders[(size_t)best];
    o.taken++;
    p.target = best;
    return go(i, where(o));
}

bool Sim::startAct(int i, Act a) {
    Person& p = P[(size_t)i];
    PersonX& x = X[(size_t)i];
    const City& c = C[(size_t)p.city];
    p.act = (u8)a;
    p.phase = 0;
    p.target = -1;
    p.veh = 0;
    auto toFac = [&](int f) {
        int b = nearestFac(p.city, f, p.pos);
        if (b < 0) return false;
        p.target = b;
        return go(i, B[(size_t)b].door());
    };
    auto spot = [&](vec2 mid, f32 r) {
        for (int k = 0; k < 5; k++) {
            vec2 t = mid + vec2{rng.range(-r, r), rng.range(-r, r)};
            int q = w.clampAt((int)t.x, (int)t.y);
            if (w.land(q) && !w.water(q) && !w.occ[(size_t)q] && go(i, t)) return true;
        }
        return false;
    };
    const vec2 mid{(f32)c.cx, (f32)c.oy - .5f};
    bool ok = false;
    switch (a) {
        case Act::Migrate:
            ok = go(i, {(f32)C[(size_t)p.goal].cx + rng.range(-3, 3), (f32)C[(size_t)p.goal].oy - .5f});
            if (ok)
                p.flags |= PF_TRAVEL;
            else
                p.goal = -1;
            break;
        case Act::Farm: ok = pickOrder(i, Ok::Farm); break;
        case Act::Gather: ok = pickOrder(i, Ok::Gather); break;
        case Act::Chop: ok = pickOrder(i, Ok::Chop); break;
        case Act::Mine: ok = pickOrder(i, Ok::Mine); break;
        case Act::Plant: ok = pickOrder(i, Ok::Plant); break;
        case Act::Build: ok = pickOrder(i, Ok::Build); break;
        case Act::Dig: ok = pickOrder(i, p.job == (u8)Job::Builder ? Ok::Clean : Ok::Dig); break;
        case Act::Hunt:
            ok = pickOrder(i, Ok::Hunt);
            if (!ok) ok = spot(p.pos, 16);
            break;
        case Act::Fish: {
            int d = nearestFac(p.city, F_DOCK, p.pos);
            if (d >= 0) {
                p.target = d;
                ok = go(i, B[(size_t)d].door());
            }
            if (!ok && !c.shore.empty()) {
                p.target = -1;
                int t = c.shore[rng.below((u32)c.shore.size())];
                ok = go(i, {(f32)(t % w.w) + .5f, (f32)(t / w.w) + .5f});
            }
            break;
        }
        case Act::Haul:
            ok = toFac(F_STORE);
            if (ok && !p.carry) p.carry = (u8)(1 + (int)(c.level >= 6 ? R_GOODS : R_WOOD));
            break;
        case Act::Market: ok = toFac(F_MARKET); break;
        case Act::Pray: ok = toFac(F_TEMPLE); break;
        case Act::Study: ok = toFac(F_SCHOOL); break;
        case Act::Heal: ok = toFac(F_CLINIC); break;
        case Act::Patrol: ok = spot({(f32)c.cx, (f32)c.cy}, 9.f + (f32)c.size * 5.f); break;
        case Act::Trade: {
            if (rule(RU_TRADE) == 2) break;
            int best = -1;
            f32 bs = 0;
            for (int g = 0; g < 10; g++) {
                int k = (int)rng.below((u32)C.size());
                const City& t = C[(size_t)k];
                if (!t.alive || k == p.city || t.siegeBy >= 0 || atWar(t.nation, p.nation)) continue;
                const bool own = t.nation == p.nation;
                if (!own && !(R(p.nation, t.nation).pact & (rule(RU_TRADE) == 1 ? PA_ALLY : (PA_TRADE | PA_ALLY)))) continue;
                f32 d = std::sqrt(dist2({(f32)t.cx, (f32)t.cy}, p.pos));
                if (d > 260) continue;
                f32 s = (own ? 24.f : 46.f) + (f32)t.size * 9.f - d * .22f + rng.f() * 30.f;
                if (s > bs && sameLand(p.pos, {(f32)t.cx + .5f, (f32)t.oy - .5f})) {
                    bs = s;
                    best = k;
                }
            }
            if (best < 0) break;
            p.goal = best;
            ok = go(i, {(f32)C[(size_t)best].cx + rng.range(-3, 3), (f32)C[(size_t)best].oy - .5f});
            if (!ok) {
                p.goal = -1;
                break;
            }
            if (c.level >= 3) p.veh = (u8)(1 + (int)(c.level <= 6 ? Vehicle::Cart : (c.level <= 8 ? Vehicle::Truck : Vehicle::HoverCar)));
            p.back = (u8)art::Back::Backpack;
            p.flags |= PF_TRAVEL;
            return true;
        }
        case Act::Chat:
        case Act::Court: {  // 近くにいる人の所へ。だれもいなければ広場へ
            int best = -1;
            f32 bd = 1e9f;
            nearPeople(p.pos, 16, [&](int j) {
                const Person& q = P[(size_t)j];
                if (j == i || q.army >= 0 || q.act == (u8)Act::Fight || q.act == (u8)Act::Flee) return;
                if (a == Act::Court && (q.sex == p.sex || !q.adult() || byUid(X[(size_t)j].spouse) >= 0 || related(i, j))) return;
                f32 d = dist2(p.pos, q.pos) * (X[(size_t)j].buddy == p.uid ? .3f : 1.f);
                if (d < bd) {
                    bd = d;
                    best = j;
                }
            });
            if (best >= 0) {
                p.target = best;
                ok = go(i, P[(size_t)best].pos + vec2{.7f, 0});
            } else
                ok = spot(mid, 6);
            break;
        }
        case Act::Play: {
            int b = p.adult() ? nearestFac(p.city, rng.chance(.55f) ? F_TAVERN : F_PARK, p.pos) : nearestFac(p.city, F_PARK, p.pos);
            ok = b >= 0 ? go(i, B[(size_t)b].door() + vec2{rng.range(-2, 2), -.6f}) : spot(p.adult() ? mid : p.pos, 7);
            break;
        }
        case Act::Mourn: {
            for (int k = 0; k < 40 && !ok; k++) {
                int gx = c.cx + rng.irange(-26, 26), gy = c.cy + rng.irange(-26, 26);
                if (w.in(gx, gy) && w.obj[(size_t)w.at(gx, gy)] == objProp(Prop::Grave)) ok = go(i, {(f32)gx + .5f, (f32)gy - .4f});
            }
            if (!ok) ok = spot(p.pos, 10);
            break;
        }
        case Act::Protest:
        case Act::Feast: ok = spot(mid, 6); break;
        default: {
            f32 r = 9.f + tmax(0.f, (f32)axisOf(i, X_CURI)) * .14f;
            ok = spot(p.pos, r);
            break;
        }
    }
    if (!ok) return false;
    if (road_ && c.level >= 7 && p.adult() && (a == Act::Market || a == Act::Play || a == Act::Haul || a == Act::Study) && (x.name & 7) < 4)
        p.veh = (u8)(1
            + (int)(c.level >= 9 ? Vehicle::HoverCar : (a == Act::Haul ? Vehicle::Truck : ((x.name >> 5 & 15) == 0 ? Vehicle::Bus : Vehicle::Car))));
    if (a >= Act::Farm && a <= Act::Study) refreshLook(i);
    return true;
}

void Sim::goHome(int i) {
    Person& p = P[(size_t)i];
    const City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
    p.act = (u8)Act::Home;
    p.phase = 0;
    p.goal = -1;
    p.flags &= (u16)~PF_TRAVEL;
    const bool toWork = p.home >= 0 && p.last == p.home + 1 && p.work >= 0 && B[(size_t)p.work].done;  // 家から出た人は職場へ、職場から出た人は家へ
    int b = toWork ? p.work : (p.home >= 0 ? p.home : (c ? c->hall : -1));
    if (b >= 0 && B[(size_t)b].burning) b = c && c->hall >= 0 && !B[(size_t)c->hall].burning ? c->hall : -1;  // 燃えている家には入らない
    if (b < 0) {
        p.act = (u8)Act::Rest;
        p.phase = 1;
        p.timer = (i16)rng.irange(60, 160);
        X[(size_t)i].why = W_NOHOME;
        return;
    }  // 帰る所がない: その場で野宿
    p.target = b;
    if (!go(i, B[(size_t)b].door())) goIn(i, b);
}

// ------------------------------------------------------------ 着いたとき・終わったとき
void Sim::arrive(int i) {
    Person& p = P[(size_t)i];
    PersonX& x = X[(size_t)i];
    const Act a = (Act)p.act;
    const u8 ph = p.phase;
    p.phase = 1;
    p.tries = 0;
    auto quick = [&](f32 base, int sk) { p.timer = (i16)tmax(8.f, base / (.8f + (f32)x.skill[sk] * .008f)); };
    if (p.veh && a != Act::Trade && a != Act::Fish) p.veh = 0;
    switch (a) {
        case Act::Home:
            if (p.target >= 0 && p.target < (int)B.size() && B[(size_t)p.target].type && B[(size_t)p.target].city == p.city)
                goIn(i, p.target);
            else
                goHome(i);
            break;
        case Act::Chat:
        case Act::Court:
            p.timer = 30;
            if (p.target >= 0 && P[(size_t)p.target].alive()) p.dir = P[(size_t)p.target].pos.x > p.pos.x ? 2 : 3;
            emit(a == Act::Court ? Ev::Heart : Ev::Note, p.pos, 1.1f, .6f);
            break;
        case Act::Farm: quick(34, K_FARM); break;
        case Act::Gather: quick(38, K_GATHER); break;
        case Act::Hunt: {  // 動物は動いている。近くにいれば追いかけて射る
            City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
            quick(24, K_GATHER);
            if (!c || p.target < 0 || p.target >= (int)c->orders.size()) break;
            Order& o = c->orders[(size_t)p.target];
            if (o.kind != (u8)Ok::Hunt || o.done || o.at >= (i32)A.size() || !A[(size_t)o.at].alive()) {
                p.target = -1;
                break;
            }
            const f32 d = dist2(A[(size_t)o.at].pos, p.pos);
            if (d < 13 * 13) {
                o.done = 1;
                p.tk = 1;
                p.target = o.at;
                p.act = (u8)Act::Fight;
                p.timer = 220;
                x.why = W_NEEDFOOD;
                break;
            }
            if (d < 60 * 60 && rng.chance(.7f) && go(i, A[(size_t)o.at].pos)) break;
            p.target = -1;
            break;
        }
        case Act::Chop: quick(58, K_GATHER); break;
        case Act::Mine: quick(66, K_MINE); break;
        case Act::Plant: p.timer = 26; break;
        case Act::Build: quick(70, K_BUILD); break;
        case Act::Dig: p.timer = 80; break;
        case Act::Fish:
            if (ph == 3) {
                p.veh = 0;
                int d = nearestFac(p.city, F_DOCK, p.pos);
                p.pos = p.prev = d >= 0 ? B[(size_t)d].door() : p.pos;
                goHome(i);
                break;
            }  // 港に戻った
            quick(70, K_SAIL);
            if (ph == 0 && p.target >= 0 && B[(size_t)p.target].type == BT_FAC) goShip(B[(size_t)p.target].mid(), {}, p);
            break;
        case Act::Study:
        case Act::Heal:
            if (p.target >= 0)
                goIn(i, p.target);
            else
                goHome(i);
            break;
        case Act::Market: p.timer = 24; break;
        case Act::Pray: p.timer = 34; break;
        case Act::Haul: p.timer = 10; break;
        case Act::Patrol: p.timer = 26; break;
        case Act::Trade: p.timer = 40; break;
        case Act::Migrate:
        case Act::Settle: p.timer = 2; break;
        case Act::Protest: p.timer = 90; break;
        case Act::Feast: p.timer = 110; break;
        case Act::Mourn: p.timer = 70; break;
        case Act::Flee: p.timer = 20; break;
        default: p.timer = (i16)rng.irange(30, 70); break;
    }
}
bool Sim::goShip(vec2 from, vec2, Person& p) {  // 港から船を出し、沖の漁場へ向かう
    ivec2 s = shoreNear(from, 9, false);
    if (s.x < 0 || p.city < 0) return false;
    const int i = (int)(&p - P.data());
    const vec2 back = p.pos;
    for (int k = 0; k < 10; k++) {
        int gx = s.x + rng.irange(-18, 18), gy = s.y + rng.irange(-18, 18);
        if (!w.in(gx, gy) || sq(gx - s.x) + sq(gy - s.y) < 36) continue;
        int t = w.at(gx, gy);
        if (!w.water(t) || w.height[(size_t)t] > w.sea - 8) continue;
        p.pos = {(f32)s.x + .5f, (f32)s.y + .5f};
        p.veh = (u8)(1 + (int)(C[(size_t)p.city].level <= 2 ? Vehicle::Raft : Vehicle::FishBoat));
        if (go(i, {(f32)gx + .5f, (f32)gy + .5f})) {
            p.prev = p.pos;
            p.phase = 2;
            return true;
        }
        p.veh = 0;
        p.pos = back;
        p.phase = 1;
    }
    return false;
}

void Sim::runOrder(const Order& o, int city, bool shown) {  // 注文の結果を土地に写す。人が行かなかった分は月の初めにまとめて行う
    const size_t t = (size_t)o.at;
    const vec2 at{(f32)(o.at % w.w) + .5f, (f32)(o.at / w.w) + .5f};
    City& c = C[(size_t)city];
    auto obj = [&](u16 v) {
        if (w.obj[t] != v) {
            w.obj[t] = v;
            w.markI((int)t, 2);
        }
    };
    switch ((Ok)o.kind) {
        case Ok::Chop:
            if (isTree(w.obj[t])) {
                const u16 q = w.obj[t];
                const bool replant = c.level >= 7 || c.race == (u8)Race::Sylva;
                obj(replant ? objTree(treeType(q), treeVar(q), 0) : (hash32((u32)t ^ (u32)month()) % 3 == 0 ? objProp(Prop::Stump) : (u16)0));
                if (shown) emit(Ev::Chop, at, .8f);
            }
            break;
        case Ok::Mine:
            if (isProp(w.obj[t]) && rule(RU_RES) != 2 && hash32((u32)t * 7u + (u32)month()) % (rule(RU_RES) == 0 ? 12u : 24u) == 0) obj(0);
            if (shown) emit(Ev::Mine, at, .4f);
            break;
        case Ok::Farm:
            if (isCrop(w.obj[t]) && ((w.obj[t] - 1024) & 3) == 3) {
                obj(0);
                if (shown) emit(Ev::Harvest, at, .3f, 1, 0xe8c850);
            } else if (shown)
                emit(Ev::Dust, at, 0, .3f);
            break;
        case Ok::Gather:
            if (w.obj[t] == objProp(Prop::BerryBushRipe)) obj(objProp(Prop::BerryBush));
            if (shown) emit(Ev::Harvest, at, .4f);
            break;
        case Ok::Hunt:
            if (o.at < (i32)A.size() && A[t].alive() && dist2(A[t].pos, {(f32)c.cx, (f32)c.cy}) < 60 * 60) killAnimal((int)t);
            break;
        case Ok::Plant:
            if (!w.obj[t] && !w.occ[t] && !w.flags[t] && w.land((int)t) && !w.water((int)t)) {
                u16 q = w.randomPlant((int)t, rng, true);
                if (q) obj(q);
            }
            break;
        case Ok::Clean:
        case Ok::Dig:
            if (shown) emit(Ev::Dust, at, .2f, .6f);
            break;
        case Ok::Build:
            if (shown && B[t].type) emit(Ev::Build, B[t].door(), 1.f);
            break;
        default: break;
    }
}

void Sim::doneWork(int i) {
    Person& p = P[(size_t)i];
    PersonX& x = X[(size_t)i];
    const Act a = (Act)p.act;
    City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
    auto up = [](u8& v, int d) { v = (u8)clamp(v + d, 0, 255); };
    const bool work = a >= Act::Farm && a <= Act::Dig;
    if (work && a != Act::Fish && a != Act::Haul && a != Act::Patrol && c && p.target >= 0
        && p.target < (int)c->orders.size()) {  // 月をまたいで注文が入れ替わっていたら、何もしない
        Order& o = c->orders[(size_t)p.target];
        const bool there =
            o.kind == (u8)Ok::Build || o.kind == (u8)Ok::Hunt || dist2(p.pos, {(f32)(o.at % w.w) + .5f, (f32)(o.at / w.w) + .5f}) < 9.f;
        static const Ok K[] = {Ok::Farm, Ok::Gather, Ok::Fish, Ok::Hunt, Ok::Chop, Ok::Mine, Ok::Build, Ok::Haul, Ok::Haul, Ok::Plant, Ok::Dig};
        const Ok k = K[(int)a - (int)Act::Farm];
        if (!o.done && there && ((Ok)o.kind == k || (a == Act::Dig && (Ok)o.kind == Ok::Clean))) {
            runOrder(o, p.city, true);
            if ((Ok)o.kind != Ok::Build && (Ok)o.kind != Ok::Clean && (Ok)o.kind != Ok::Dig) o.done = 1;
            static const u8 CARRY[] = {R_GRAIN, R_FRUIT, R_FISH, R_MEAT, R_WOOD, R_STONE};
            if (a <= Act::Mine) p.carry = (u8)(1 + CARRY[(int)a - (int)Act::Farm]);
        }
    }
    switch (a) {
        case Act::Fish:
            emit(Ev::Splash, p.pos, 0, .6f);
            if (p.veh) {
                int d = c ? nearestFac(p.city, F_DOCK, p.pos) : -1;
                ivec2 s = d >= 0 ? shoreNear(B[(size_t)d].mid(), 9, false) : ivec2{-1, -1};
                if (s.x >= 0 && go(i, {(f32)s.x + .5f, (f32)s.y + .5f})) {
                    p.phase = 3;
                    return;
                }
                p.veh = 0;
                if (c && c->hall >= 0) {
                    goIn(i, p.home >= 0 ? p.home : c->hall);
                    return;
                }
            }
            p.carry = 1 + R_FISH;
            break;
        case Act::Chat:
            if (p.target >= 0 && P[(size_t)p.target].alive() && dist2(P[(size_t)p.target].pos, p.pos) < 25) {
                const int j = p.target;
                Person& q = P[(size_t)j];
                PersonX& y = X[(size_t)j];
                up(p.social, 60);
                up(q.social, 40);
                f32 fit = 60.f - std::fabs((f32)(axisOf(i, X_AGGR) - axisOf(j, X_AGGR))) * .4f
                    - std::fabs((f32)(axisOf(i, X_CURI) - axisOf(j, X_CURI))) * .25f + (f32)y.stat[S_CHA] * 1.5f + rng.gauss() * 26.f;
                if (fit > 62 && byUid(x.buddy) < 0) {
                    x.buddy = q.uid;
                    if (byUid(y.buddy) < 0) y.buddy = p.uid;
                    remember(i, Mem::Friend, 24, (u32)nameP(j));
                } else if (fit < -4 && byUid(x.foe) < 0) {
                    x.foe = q.uid;
                    remember(i, Mem::Foe, -20, (u32)nameP(j));
                }
                if (y.religion != x.religion && y.religion >= 0 && rng.chance(.03f + (f32)y.stat[S_CHA] * .002f)) x.religion = y.religion;
                if (y.culture != x.culture && rng.chance(.05f)) x.culture = y.culture;
            } else
                up(p.social, 25);
            break;
        case Act::Court:
            if (p.target >= 0 && P[(size_t)p.target].alive() && byUid(x.spouse) < 0 && byUid(X[(size_t)p.target].spouse) < 0
                && P[(size_t)p.target].city == p.city && P[(size_t)p.target].sex != p.sex && dist2(P[(size_t)p.target].pos, p.pos) < 25
                && rng.chance(.3f + (f32)x.stat[S_CHA] * .012f))
                marry(i, p.target);
            up(p.social, 25);
            break;
        case Act::Pray:
            up(p.faith, 90);
            up(p.mood, 6);
            emit(Ev::Pray, p.pos, 1.2f, .5f);
            if (x.religion >= 0) religions[(size_t)x.religion].count++;
            break;
        case Act::Play:
            up(p.fun, 80);
            up(p.social, 20);
            break;
        case Act::Stroll: up(p.fun, 30); break;
        case Act::Feast:
            up(p.fun, 120);
            up(p.mood, 40);
            break;
        case Act::Mourn: up(p.mood, 14); break;
        case Act::Market:
            if (c && x.money >= 20 && p.job != (u8)Job::Merchant) {
                int sp = tmin(x.money - 10, 60 + 10 * (int)c->level);
                x.money -= sp;
                c->gold += (f32)sp * .3f;
                if (c->res[R_GOODS] >= 1) {
                    c->res[R_GOODS] -= 1;
                    up(p.mood, 14);
                }
                up(p.fun, 40);
            }
            emit(Ev::Coin, p.pos, 1, .6f);
            break;
        case Act::Haul:
            p.carry = 0;
            refreshLook(i);
            break;
        case Act::Patrol:
            if (rng.chance(.55f) && c) {
                const int r = 9 + c->size * 5;
                vec2 t{(f32)(c->cx + rng.irange(-r, r)), (f32)(c->cy + rng.irange(-r, r))};
                int q = w.clampAt((int)t.x, (int)t.y);
                if (w.land(q) && !w.water(q) && !w.occ[(size_t)q] && go(i, t)) return;
            }
            break;
        case Act::Protest:
            if (c) c->loyalty = tmax(0.f, c->loyalty - 20.f / (f32)tmax(40, c->pop));
            up(p.mood, 12);
            break;
        case Act::Migrate:
        case Act::Settle:
            if (p.goal >= 0 && C[(size_t)p.goal].alive) {
                const int t = p.goal, old = p.city, home = p.home;
                std::vector<i32> fam;
                const int s = byUid(x.spouse);  // 家にいる家族も、いっしょに移ったことにする
                if (old >= 0)
                    for (int j : C[(size_t)old].folk)
                        if (j != i && P[(size_t)j].at >= 0 && P[(size_t)j].army < 0 && home >= 0 && P[(size_t)j].home == home
                            && (j == s || (!P[(size_t)j].adult() && (X[(size_t)j].mother == p.uid || X[(size_t)j].father == p.uid))))
                            fam.push_back(j);
                fam.push_back(i);
                const u32 cn = (u32)nameC(t);
                const int hall = C[(size_t)t].hall;
                for (int j : fam) {
                    joinCity(j, t);
                    remember(j, Mem::Moved, 10, cn);
                    if (hall >= 0) goIn(j, hall);
                    refreshLook(j);
                }
                if (hall >= 0) return;
            }
            break;
        case Act::Trade:
            if (p.goal >= 0 && C[(size_t)p.goal].alive && c && C[(size_t)p.goal].nation >= 0 && c->nation >= 0) {
                City& t = C[(size_t)p.goal];
                Nation& na = N[(size_t)c->nation];
                f32 val = 0;
                const f32 room = 10.f + 6.f * (f32)c->level;
                for (int r = 0; r < RES; r++) {
                    f32 d = c->res[r] / (f32)tmax(1, c->pop) - t.res[r] / (f32)tmax(1, t.pop), mv = clamp(d * 8.f, -room, room);
                    mv = mv > 0 ? tmin(mv, c->res[r] * .2f) : tmax(mv, -t.res[r] * .2f);
                    if (std::fabs(mv) < .5f) continue;
                    c->res[r] -= mv;
                    t.res[r] += mv;
                    val += std::fabs(mv) * RES_DEF[r].price;
                }
                f32 g = (4.f + val * .5f) * na.fxOf(FX_TRADE) * GOV_DEF[(int)na.gov].trade * mul(i, M_TRADE);
                c->gold += g;
                t.gold += g * .6f;
                x.money += 4 + (int)(g * .2f);
                x.renown = (u16)tmin(60000, x.renown + 1);
                if (t.nation != c->nation) {
                    opinion(c->nation, t.nation, .8f);
                    opinion(t.nation, c->nation, .8f);
                    if (rng.chance(.1f)) x.culture = t.culture;
                    if (t.level > c->level && rng.chance(.05f))
                        learn(p.city, c->level + 1, 1, t.nation);
                    else if (c->level > t.level && rng.chance(.05f))
                        learn(p.goal, t.level + 1, 1, c->nation);
                }
                emit(Ev::Coin, p.pos, 1.2f, 1.6f);
            }
            p.goal = -1;
            break;
        default: break;
    }
    goHome(i);
}

// ------------------------------------------------------------ 危険に気づく・こわれる建物から逃げる
void Sim::dangerPass() {  // 16 tick ごと。敵や魔物のいるチャンクだけをくわしく調べる
    danger_.assign((size_t)(w.cw * w.ch), 0);
    auto mark = [&](vec2 q) {
        int cx = clamp((int)q.x >> 5, 0, w.cw - 1), cy = clamp((int)q.y >> 5, 0, w.ch - 1);
        for (int y = tmax(0, cy - 1); y <= tmin(w.ch - 1, cy + 1); y++)
            for (int x = tmax(0, cx - 1); x <= tmin(w.cw - 1, cx + 1); x++) danger_[(size_t)(y * w.cw + x)] = 1;
    };
    for (auto& a : armies)
        if (a.alive && a.state != AR_SETTLE && a.war >= 0) mark(a.pos);
    for (auto& a : A)
        if (a.alive()) {
            const BeastDef& d = beastDef(a.kind);
            if ((d.flags & BF_MONSTER) && !(d.flags & BF_GENTLE)) mark(a.pos);
        }
    for (size_t k = 0; k < out_.size(); k++) {
        const int i = out_[k];
        Person& p = P[(size_t)i];
        if (!p.alive() || p.at >= 0 || (p.flags & PF_ABOARD)) continue;
        const int t = w.clampAt((int)p.pos.x, (int)p.pos.y);
        const bool boat = p.veh && p.veh - 1 <= (int)Vehicle::Submarine, fly = (p.veh && p.veh - 1 >= (int)Vehicle::Airship) || power(p, 0);
        if (!fly && !boat) {  // 溶岩・火・深い水・寒さ
            if (w.flags[(size_t)t] & TF_LAVA) {
                damage(i, 60, CA_FIRE);
                if (!p.alive()) continue;
            } else if (w.fire[(size_t)t]) {  // 火の中にいたら、まず火のない所へ
                damage(i, 9.f, CA_FIRE);
                if (!p.alive()) continue;
                if (p.act != (u8)Act::Possessed)
                    for (int g = 0; g < 10; g++) {
                        const vec2 to = p.pos + vec2{rng.range(-6, 6), rng.range(-6, 6)};
                        const int q = w.clampAt((int)to.x, (int)to.y);
                        if (w.fire[(size_t)q] || !passable(i, q % w.w, q / w.w)) continue;
                        stop(p);
                        p.act = (u8)Act::Flee;
                        p.phase = 1;
                        p.timer = 10;
                        X[(size_t)i].why = W_DANGER;
                        p.goal = -1;
                        go(i, to);
                        break;
                    }
            }
            if (w.deep(t)) {
                p.flags |= PF_SWIM;
                if (p.race != (u8)Race::Nerea && !power(p, 1)) {
                    damage(i, (f32)p.hpMax * .03f, CA_WATER);
                    if (!p.alive()) continue;
                }
                if (p.pathI >= p.pathN && p.act != (u8)Act::March) {
                    ivec2 s = shoreNear(p.pos, 26, true);
                    if (s.x >= 0) {
                        p.px[0] = (u16)s.x;
                        p.py[0] = (u16)s.y;
                        p.pathN = 1;
                        p.pathI = 0;
                        p.gx = p.px[0];
                        p.gy = p.py[0];
                        p.phase = 0;
                        p.act = (u8)Act::Flee;
                    }
                }
            } else
                p.flags &= (u16)~PF_SWIM;
            if (p.act == (u8)Act::Rest && p.home < 0 && add(i, M_COLD) <= 0 && coldNow((int)p.pos.x, (int)p.pos.y) > .93f && rng.chance(.1f)) {
                damage(i, (f32)p.hpMax * .08f, CA_COLD);
                if (!p.alive()) continue;
            }
        }
        if (!danger_[(size_t)(((int)p.pos.y >> 5) * w.cw + ((int)p.pos.x >> 5))] || p.act == (u8)Act::Fight || p.act == (u8)Act::Flee
            || p.act == (u8)Act::Possessed)
            continue;
        if (p.stun || ((p.flags & PF_GIFT) && (unseen(p) || status(p, ST_SLEEP)))) continue;
        const bool arm = p.job == (u8)Job::Soldier || p.job == (u8)Job::Guard || (p.flags & PF_MILITIA);
        const int q = threatNear(i, arm ? 11.f : 6.5f);
        if (q == -1) continue;
        PersonX& x = X[(size_t)i];
        bool brave = p.adult() && (arm || x.title == (u8)Title::Hero || axisOf(i, X_AGGR) > 45);
        if (brave && q < 0 && !canWin(i, -2 - q)) brave = false;
        if ((p.flags & PF_GIFT) && status(p, ST_FEAR)) brave = false;
        if ((p.flags & PF_GIFT) && status(p, ST_BRAVE)) brave = true;
        stop(p);
        p.tk = q >= 0 ? 0 : 1;
        p.target = q >= 0 ? q : -2 - q;
        p.act = (u8)(brave ? Act::Fight : Act::Flee);
        p.timer = 200;
        p.phase = 1;
        x.why = brave ? W_BRAVE : W_DANGER;
        p.goal = -1;
        if (brave) continue;
        const vec2 from = q >= 0 ? P[(size_t)q].pos : A[(size_t)(-2 - q)].pos;
        vec2 to = p.pos + normalize(p.pos - from) * 12.f + vec2{rng.range(-3, 3), rng.range(-3, 3)};
        const City* c = p.city >= 0 ? &C[(size_t)p.city] : nullptr;
        if (c && c->hall >= 0 && dist2(from, {(f32)c->cx, (f32)c->cy}) > 400) to = B[(size_t)c->hall].door();
        if (!passable(i, (int)to.x, (int)to.y) || !go(i, to)) {
            p.phase = 1;
            p.timer = 10;
        }
    }
}
void Sim::updateEvac() {  // こわれた建物の人は、1 tick に数十人ずつ外へ出る
    for (auto& e : evac_) {
        int n = tmin((int)e.who.size(), 20 + (int)e.who.size() / 40);
        while (n-- > 0) {
            const int i = e.who.back();
            e.who.pop_back();
            Person& p = P[(size_t)i];
            if (!p.alive() || p.at != -2) continue;
            const int civ = rule(RU_CIVIL, p.nation, p.race);
            f32 h = e.harm * (p.job == (u8)Job::Soldier ? 1.f : (civ == 0 ? 1.f : (civ == 1 ? .3f : 0.f)));
            goOut(i, e.pos + vec2{rng.range(-2.5f, 2.5f), rng.range(-1.2f, .4f)});
            if (p.home < 0) remember(i, Mem::Homeless, -40);
            if (rng.chance(h)) {
                damage(i, (f32)p.hpMax * rng.range(.4f, 1.5f), CA_FALL, e.byNation);
                if (!p.alive()) continue;
            }
            p.last = 0;
            goHome(i);
        }
    }
    std::erase_if(evac_, [](const Evac& e) { return e.who.empty(); });
}

// ------------------------------------------------------------ 毎 tick
void Sim::updateOut() {
    auto& wk = wake_[(size_t)(tick % MONTH)];
    for (int i : wk) startOuting(i);
    wk.clear();
    if (!evac_.empty()) updateEvac();
    js->parallelFor((int)out_.size(), 512, [&](int a, int b, int) {
        for (int k = a; k < b; k++) movePerson(out_[(size_t)k]);
    });
    if (tick % 16 == 0) dangerPass();
    for (size_t k = 0; k < out_.size(); k++) {
        const int i = out_[k];
        Person& p = P[(size_t)i];
        if (!p.alive() || p.at >= 0 || (p.flags & PF_ABOARD)) continue;
        if (p.stun || ((p.flags & PF_GIFT) && status(p, ST_SLEEP))) continue;  // しびれている, 眠っている
        if (p.act == (u8)Act::Fight) {
            fight(i);
            continue;
        }
        if (p.act == (u8)Act::March || p.act == (u8)Act::Possessed) continue;
        if (p.phase != 1) {
            if (p.pathI < p.pathN) {
                if ((p.act == (u8)Act::Chat || p.act == (u8)Act::Court) && p.target >= 0 && dist2(P[(size_t)p.target].pos, p.pos) < 2.2f) {
                    stop(p);
                    arrive(i);
                }
                continue;
            }
            if (dist2(p.pos, {(f32)p.gx + .5f, (f32)p.gy + .5f}) > 3.2f) {
                if (((i + (int)tick) & 3) == 0) repath(i);
                continue;
            }
            arrive(i);
            continue;
        }
        if (--p.timer <= 0) doneWork(i);
    }
    // 建物に入った人と亡くなった人を並びから外し、街ごとに数え直す
    for (auto& c : C) c.outN = 0;
    size_t q = 0;
    for (size_t k = 0; k < out_.size(); k++) {
        const int i = out_[k];
        Person& p = P[(size_t)i];
        if (!p.alive()) continue;
        if (p.at >= 0) {
            p.flags &= (u16)~PF_OUT;
            continue;
        }
        if (p.city >= 0) C[(size_t)p.city].outN++;
        out_[q++] = i;
    }
    out_.resize(q);
    freeP.insert(freeP.end(), dead_.begin(), dead_.end());
    dead_.clear();
    perf.out = (int)q;
}

}  // namespace gb::sim
