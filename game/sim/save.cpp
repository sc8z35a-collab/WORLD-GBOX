// 世界を書き出す・読みこむ。書くのも読むのも同じ 1 つの並びを使うので、順番がずれない
// 区画 (名前 4 文字 + 大きさ) に分け、知らない区画は飛ばす。形を変えるときは SAVE_VER を上げ、a.ver で分ける
#include <type_traits>

#include "game/sim/path.h"
#include "game/sim/sim.h"

namespace gb::sim {

constexpr u32 SAVE_VER = 1;
constexpr u64 SAVE_MAGIC = 0x3130584f42475257ull;  // "WRGBOX01"

struct Out {
    ByteWriter& b;
    u32 ver = SAVE_VER;
    static constexpr bool in = false;
    void bytes(const void* p, size_t n) { b.raw(p, n); }
    template<class... T> void operator()(T&... v);
};
struct In {
    ByteReader& b;
    u32 ver = SAVE_VER;
    static constexpr bool in = true;
    void bytes(void* p, size_t n) { b.raw(p, n); }
    template<class... T> void operator()(T&... v);
};

template<class T> struct IsVec : std::false_type {};
template<class T> struct IsVec<std::vector<T>> : std::true_type {};
template<class T>
constexpr bool FLAT = std::is_arithmetic_v<T> || std::is_enum_v<T> || std::is_same_v<T, vec2> || std::is_same_v<T, vec3>
    || std::is_same_v<T, ivec2>;  // すきまのない型は、まとめて写す

template<class A, class T> void one(A& a, T& v) {
    if constexpr (FLAT<T>)
        a.bytes(&v, sizeof(T));
    else if constexpr (std::is_array_v<T>) {
        using E = std::remove_extent_t<T>;
        if constexpr (FLAT<E>)
            a.bytes(v, sizeof(T));
        else
            for (auto& e : v) one(a, e);
    } else if constexpr (std::is_same_v<T, std::string>) {
        if constexpr (A::in)
            v = a.b.str();
        else
            a.b.str(v);
    } else if constexpr (IsVec<T>::value) {
        using E = typename T::value_type;
        u32 n = (u32)v.size();
        a.bytes(&n, 4);
        if constexpr (A::in) {
            if (!a.b.ok || n > a.b.left()) {
                a.b.ok = false;
                v.clear();
                return;
            }
            v.resize(n);
        }
        if constexpr (FLAT<E>)
            a.bytes(v.data(), n * sizeof(E));
        else
            for (auto& e : v) one(a, e);
    } else
        io(a, v);
}
template<class... T> void Out::operator()(T&... v) { (one(*this, v), ...); }
template<class... T> void In::operator()(T&... v) { (one(*this, v), ...); }

// ------------------------------------------------------------ それぞれの中身
template<class A> void io(A& a, Ref& r) { a(r.i, r.uid); }
template<class A> void io(A& a, Item& t) { a(t.kind, t.mat, t.qual, t.mod); }
template<class A> void io(A& a, MemItem& m) { a(m.kind, m.emo, m.month, m.who); }
template<class A> void io(A& a, Person& p) {
    a(p.pos, p.prev, p.uid, p.city, p.nation, p.home, p.work, p.at, p.target, p.army, p.born, p.goal, p.hp, p.hpMax, p.timer, p.flags, p.last, p.act,
        p.phase, p.race, p.sex, p.job, p.veh, p.dir, p.anim);
    a(p.hunger, p.social, p.faith, p.fun, p.mood, p.cool, p.carry, p.pathN, p.pathI, p.tries, p.tk, p.outfit, p.hair, p.hat, p.held, p.back, p.beard,
        p.dye, p.stun, p.px, p.py, p.gx, p.gy);
}
template<class A> void io(A& a, PersonX& x) {
    a(x.tr, x.mod, x.stat, x.skill, x.axis, x.father, x.mother, x.spouse, x.buddy, x.foe, x.name, x.fam, x.money, x.culture, x.religion, x.plot,
        x.wed, x.lastKid, x.kills, x.kids, x.renown);
    a(x.title, x.epi, x.sick, x.why, x.fights, x.gear, x.mem, x.opt, x.optS);
}
template<class A> void io(A& a, Gift& g) {
    a(g.traits, g.arms, g.powers, g.until, g.i, g.beast, g.all, g.shield, g.bomb, g.wear, g.bombs, g.split, g.mimic, g.view, g.grow, g.cool, g.weapon,
        g.far, g.sum, g.reach, g.spd, g.atk, g.def, g.vit);
}
template<class A> void io(A& a, Undo& u) { a(u.uid, u.beast, u.had, u.before); }
template<class A> void io(A& a, Charm& c) { a(c.uid, c.until, c.owner); }
template<class A> void io(A& a, Steer& s) { a(s.uid, s.beast, s.act, s.dir); }
template<class A> void io(A& a, GodMark& m) { a(m.month, m.at); }
template<class A> void io(A& a, Building& b) {
    a(b.type, b.kind, b.stage, b.race, b.var, b.size, b.done, b.dye1, b.dye2, b.burning, b.floors, b.work, b.next, b.look, b.cap, b.folk, b.hp,
        b.hpMax, b.staff, b.prog, b.need);
    a(b.x, b.y, b.city, b.born, b.fixed, b.store, b.uid, b.left, b.fam);
}
template<class A> void io(A& a, Store& s) { a(s.b, s.amt, s.cap); }
template<class A> void io(A& a, Order& o) { a(o.kind, o.need, o.taken, o.done, o.at); }
template<class A> void io(A& a, City& c) {
    a(c.alive, c.uid, c.name, c.race, c.nation, c.founder, c.culture, c.religion, c.cx, c.cy, c.ox, c.oy, c.founded, c.hall, c.mayor, c.level, c.step,
        c.know, c.hear, c.learn, c.res, c.made, c.used, c.gold);
    a(c.flow, c.flowIn, c.flowOut, c.flowOk, c.eat, c.fed, c.svc, c.bld, c.folk, c.land, c.pop, c.adults, c.kids, c.soldiers, c.beds, c.jobless,
        c.homeless, c.sick, c.outN, c.jobs, c.want, c.fac, c.pow);
    a(c.joy, c.loyalty, c.wealth, c.foodMonths, c.lore, c.crowd, c.trees, c.ores, c.bush, c.shore, c.soil, c.orders, c.ord0, c.oreN, c.game, c.sites,
        c.fields, c.size, c.peak);
    a(c.siegeBy, c.keyBy, c.lastSettle, c.lastRebel, c.plan, c.planA, c.famine, c.plague, c.siege, c.quota12, c.quotaR, c.called, c.automa, c.dark,
        c.seen);
}
template<class A> void io(A& a, Rel& r) { a(r.op, r.grudge, r.pact, r.truce, r.since); }
template<class A> void io(A& a, Why& y) { a(y.kind, y.v, y.a); }
template<class A> void io(A& a, Nation& n) {
    a(n.alive, n.uid, n.name, n.base, n.race, n.banner, n.col0, n.col1, n.capital, n.culture, n.religion, n.founded, n.rulerSince, n.ruler, n.heir,
        n.dynasty, n.rulers, n.cities, n.gov, n.strat, n.rank);
    a(n.level, n.step, n.curTech, n.techs, n.study, n.pace, n.road, n.tier, n.ways, n.wfx, n.gold, n.tax, n.draft, n.order, n.patron, n.orderEnd,
        n.pop, n.soldiers, n.peak, n.power, n.army, n.econ, n.share, n.threat, n.tired, n.joy);
    a(n.threatBy, n.lord, n.prey, n.lost, n.fx, n.why, n.hist, n.alt, n.altS, n.stratSince, n.lastWar, n.lastArmy, n.plotAt, n.nextThink, n.lastVote,
        n.freeLand, n.rule);
}
template<class A> void io(A& a, War& v) { a(v.alive, v.a, v.b, v.start, v.goal, v.cause, v.log, v.score, v.deadA, v.deadB, v.name); }
template<class A> void io(A& a, Army& r) {
    a(r.alive, r.state, r.mode, r.heavy, r.uid, r.nation, r.city, r.target, r.war, r.general, r.men, r.pos, r.step, r.trail, r.route, r.at, r.sea0,
        r.sea1, r.pn, r.pi, r.tries, r.rest, r.jam, r.px, r.py, r.wait, r.hold, r.born, r.size0, r.pace);
}
template<class A> void io(A& a, Culture& c) { a(c.alive, c.name, c.race, c.kind, c.col, c.born, c.count); }
template<class A> void io(A& a, Religion& r) { a(r.alive, r.name, r.kind, r.col, r.born, r.holy, r.from, r.count); }
template<class A> void io(A& a, Plot& p) {
    a(p.alive, p.kind, p.why, p.god, p.ready, p.prog, p.leak, p.uid, p.nation, p.city, p.aim, p.start, p.lead, p.who);
}
template<class A> void io(A& a, Colony& c) { a(c.alive, c.uid, c.name, c.nation, c.born, c.kind, c.level, c.far, c.pop, c.tie); }
template<class A> void io(A& a, Jump& j) { a(j.back, j.city, j.nation, j.pos, j.p, j.x); }
template<class A> void io(A& a, Animal& b) {
    a(b.pos, b.prev, b.goal, b.uid, b.born, b.target, b.owner, b.hp, b.hpMax, b.timer, b.flags, b.run, b.kind, b.state, b.dir, b.anim, b.hunger,
        b.cool, b.scale, b.tk, b.stun);
}
template<class A> void io(A& a, Shot& s) { a(s.pos, s.vel, s.kind, s.dmg, s.nation, s.owner, s.life, s.rad); }
template<class A> void io(A& a, Hazard& h) { a(h.kind, h.pos, h.vel, h.life, h.r, h.p, h.z, h.seed, h.cause, h.nation, h.k, h.what, h.size, h.to); }
template<class A> void io(A& a, Remain& r) { a(r.kind, r.n, r.size, r.stage, r.burnt, r.digging, r.x, r.y, r.born, r.city, r.left); }
template<class A> void io(A& a, Ruin& r) { a(r.alive, r.dug, r.x, r.y, r.born, r.city, r.nation, r.level, r.race, r.prog, r.log); }
template<class A> void io(A& a, Stat1& s) { a(s.year, s.pop, s.beasts, s.cities, s.nations, s.houses, s.wars, s.deaths, s.births, s.level); }
template<class A> void io(A& a, Cmd& c) { a(c.tick, c.op, c.a, c.b, c.c, c.x, c.y, c.r, c.x2, c.y2, c.s); }
template<class A> void io(A& a, LogRec& r) { a(r.id, r.cause, r.month, r.v, r.na, r.nb, r.city, r.pa, r.pb, r.x, r.y, r.kind, r.big); }
template<class A> void io(A& a, NameRec& n) { a(n.s, n.kind, n.uid, n.col); }
template<class A> void io(A& a, Grave& g) { a(g.uid, g.father, g.mother, g.spouse, g.name, g.fam, g.born, g.life, g.bits); }
template<class A> void io(A& a, LapseFrame& f) { a(f.year, f.cols, f.z); }
template<class A> void io(A& a, YearSum& y) { a(y.year, y.n); }
template<class A> void io(A& a, GenParams& g) { a(g.size, g.tmpl, g.seed, g.sea, g.mountain, g.river, g.temp, g.moist, g.magic, g.civs, g.animals); }

struct SaveIO {
    static constexpr int PARTS = 8;
    static constexpr char TAG[PARTS][5] = {"HEAD", "LAND", "FOLK", "TOWN", "REAL", "WILD", "PAST", "WORK"};
    template<class A> static void part(A& a, Sim& s, int k) {
        switch (k) {
            case 0:
                a(s.gen, s.tick, s.skyEnd, s.rng.s, s.seed, s.pace, s.age, s.ageEnd, s.ruleW, s.rainK, s.rainTo, s.stormK, s.warmth, s.smog, s.divine,
                    s.pop, s.beasts, s.houses, s.births, s.deaths, s.topLevel, s.automaN, s.uidNext, s.worldName);
                for (auto& r : s.ruleR) a(r);
                break;
            case 1: land(a, s); break;
            case 2:
                many(a, s.P);
                many(a, s.X);
                gifts(a, s);
                break;
            case 3:
                many(a, s.B);
                many(a, s.S);
                many(a, s.C);
                a(s.zone, s.zoneDirty);
                break;
            case 4:
                many(a, s.N);
                many(a, s.wars);
                many(a, s.armies);
                many(a, s.cultures);
                many(a, s.religions);
                many(a, s.plots);
                many(a, s.colonies);
                many(a, s.jumps);
                rels(a, s);
                break;
            case 5:
                a(s.kindN_, s.kindGoal_, s.foes_);
                many(a, s.A);
                many(a, s.shots);
                many(a, s.hazards);
                many(a, s.remains);
                many(a, s.ruins);
                break;
            case 6: a(s.log.rec, s.log.names, s.log.graves, s.log.lapse, s.log.sums, s.log.next, s.log.lapseEvery, s.log.dead, s.hist, s.done); break;
            case 7:
                a(s.freeP, s.freeA, s.freeB, s.freeS, s.out_, s.dead_, s.burning_, s.lava_, s.req_, s.danger_, s.road_, s.envAt_, s.regDirty);
                for (auto& v : s.wake_) a(v);
                evac(a, s);
                a(s.undo, s.charms, s.steer, s.mark_);
                nicks(a, s);
                break;
        }
    }
    // 場所が動くと困る入れ物は、決めた大きさをこえたら読むのをやめる
    template<class A, class T> static void many(A& a, std::vector<T>& v) {
        u32 n = (u32)v.size();
        a(n);
        if constexpr (A::in) {
            if (!a.b.ok || n > a.b.left() || (v.capacity() && n > v.capacity())) {
                a.b.ok = false;
                return;
            }
            v.resize(n);
        }
        for (T& e : v) one(a, e);
    }
    template<class A> static void land(A& a, Sim& s) {
        World& w = s.w;
        int W = w.w, H = w.h;
        a(W, H);
        if constexpr (A::in) {
            if (!a.b.ok || W < 64 || H < 64 || W > 4096 || H > 4096 || (W | H) % CHUNK || a.b.left() < (size_t)W * (size_t)H * 8) {
                a.b.ok = false;
                return;
            }
            w.alloc(W, H);
            s.reserveAll();
        }
        a(w.sea, w.seed, w.climate);
        const size_t n = (size_t)W * (size_t)H;
        std::vector<u8> d(n);  // 高さは左隣との差にすると、よく縮む
        if constexpr (!A::in)
            for (size_t i = 0; i < n; i++) d[i] = (u8)(w.height[i] - (i ? w.height[i - 1] : 0));
        a.bytes(d.data(), n);
        if constexpr (A::in)
            for (size_t i = 0; i < n; i++) w.height[i] = (u8)(d[i] + (i ? w.height[i - 1] : 0));
        for (auto* v : {&w.biome, &w.over, &w.flags, &w.fire, &w.burn}) a.bytes(v->data(), n);
        for (int k = 0; k < 2; k++) {
            if constexpr (!A::in)
                for (size_t i = 0; i < n; i++) d[i] = (u8)(w.obj[i] >> (k * 8));
            a.bytes(d.data(), n);
            if constexpr (A::in)
                for (size_t i = 0; i < n; i++) w.obj[i] = (u16)((k ? w.obj[i] : 0) | d[i] << (k * 8));
        }
    }
    template<class A> static void gifts(A& a, Sim& s) {
        u32 n = (u32)s.gifts.size();
        a(n);
        if constexpr (A::in) {
            s.gifts.clear();
            for (u32 k = 0; k < n && a.b.ok; k++) {
                u32 id = 0;
                Gift g;
                a(id, g);
                s.gifts.emplace(id, std::move(g));
            }
        } else
            for (auto& [id, g] : s.gifts) {
                u32 q = id;
                a(q, g);
            }
    }
    template<class A> static void nicks(A& a, Sim& s) {
        u32 n = (u32)s.nick.size();
        a(n);
        if constexpr (A::in) {
            s.nick.clear();
            for (u32 k = 0; k < n && a.b.ok; k++) {
                u32 id = 0;
                std::string q;
                a(id, q);
                s.nick.emplace(id, std::move(q));
            }
        } else
            for (auto& [id, q] : s.nick) {
                u32 k = id;
                a(k, q);
            }
    }
    template<class A> static void rels(A& a, Sim& s) {  // 国どうしの間柄は、何かある組だけを書く
        auto used = [](const Rel& r) { return r.op != 0 || r.grudge != 0 || r.pact || r.truce || r.since; };
        u32 n = 0;
        if constexpr (!A::in)
            for (const Rel& r : s.rel) n += used(r);
        a(n);
        if constexpr (A::in) {
            s.rel.assign((size_t)(Sim::MAXN * Sim::MAXN), {});
            for (u32 k = 0; k < n && a.b.ok; k++) {
                u32 i = 0;
                Rel r;
                a(i, r);
                if (i < s.rel.size()) s.rel[i] = r;
            }
        } else
            for (u32 i = 0; i < (u32)s.rel.size(); i++)
                if (used(s.rel[i])) a(i, s.rel[i]);
    }
    template<class A> static void evac(A& a, Sim& s) {
        u32 n = (u32)s.evac_.size();
        a(n);
        if constexpr (A::in) {
            if (n > a.b.left()) {
                a.b.ok = false;
                return;
            }
            s.evac_.resize(n);
        }
        for (auto& e : s.evac_) a(e.city, e.pos, e.harm, e.byNation, e.who);
    }
};

void Sim::save(ByteWriter& o) const {
    Sim& s = const_cast<Sim&>(*this);
    o.pod(SAVE_MAGIC);
    o.pod(SAVE_VER);
    Out a{o};  // 書くときは中身を変えない
    for (int k = 0; k < SaveIO::PARTS; k++) {
        o.raw(SaveIO::TAG[k], 4);
        const size_t at = o.buf.size();
        o.pod((u64)0);
        SaveIO::part(a, s, k);
        const u64 n = o.buf.size() - at - 8;
        std::memcpy(o.buf.data() + at, &n, 8);
    }
}

bool Sim::load(ByteReader& r, JobSystem& j) {
    js = &j;
    if (r.pod<u64>() != SAVE_MAGIC) return false;
    const u32 ver = r.pod<u32>();
    if (!r.ok || ver < 1 || ver > SAVE_VER) return false;
    int got = 0;
    std::vector<u8> was(std::begin(ruleW), std::end(ruleW));
    while (r.ok && r.left() >= 12) {
        char tag[4];
        r.raw(tag, 4);
        const u64 n = r.pod<u64>();
        if (!r.ok || n > r.left()) return false;
        ByteReader q(r.p, (size_t)n);
        r.p += n;
        In a{q, ver};
        int k = 0;
        while (k < SaveIO::PARTS && std::memcmp(tag, SaveIO::TAG[k], 4)) k++;
        if (k == SaveIO::PARTS) continue;
        if (k > 1 && !(got & 2)) return false;  // 土地が先 (入れ物の大きさが決まる)
        SaveIO::part(a, *this, k);
        if (!q.ok) return false;
        got |= 1 << k;
    }
    if (got != (1 << SaveIO::PARTS) - 1 || X.size() != P.size() || zone.size() != (size_t)((w.w / ZONE) * (w.h / ZONE))) return false;
    // 書かなかった物を、読んだ物から作り直す
    for (int q = 1; q < RULES; q++)
        if (ruleW[q] >= tmax<size_t>(1, ruleDef(q).opt.size())) ruleW[q] = was[(size_t)q];
    for (size_t b = 0; b < B.size(); b++)
        if (B[b].type)
            for (int y = 0; y < B[b].size; y++)
                for (int x = 0; x < B[b].size; x++)
                    if (w.in(B[b].x + x, B[b].y + y)) w.occ[(size_t)w.at(B[b].x + x, B[b].y + y)] = (u32)b + 1;
    uidx_.clear();
    for (size_t i = 0; i < P.size(); i++)
        if (P[i].alive()) uidx_[P[i].uid] = (i32)i;
    log.rebuildIndex();
    const bool rd = regDirty;
    paths->rebuild();
    regDirty = rd;
    rebuildGrid();
    std::fill(w.tdirty.begin(), w.tdirty.end(), (u8)3);
    fx.clear();
    queue.clear();
    return true;
}

}  // namespace gb::sim
