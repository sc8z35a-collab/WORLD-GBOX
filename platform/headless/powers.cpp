// 神の力・神の手・爆弾・ルールを、全部 1 回ずつ使って、世界がこわれないかを確かめる
//   gbox_sim --powers 1 --size 256 --level 6 --people 1500 --seed 7 --gap 12 --reload 0
// 同じ引数なら、担当の数 (--threads) や、途中の保存と読みこみ (--reload 1) に関係なく、最後の指紋が同じになるはず
#include <cstdio>
#include <memory>

#include "game/sim/powers.h"

using namespace gb;
using namespace gb::sim;

namespace {
struct Test {
    std::unique_ptr<Sim> s;
    JobSystem& js;
    Rng r;
    int bad = 0, sent = 0;
    std::map<std::string, int> says;
    f64 worst = 0;
    std::string worstName;
    i64 ticks = 0;
    vec2 town() {
        std::vector<int> v;
        for (size_t c = 0; c < s->C.size(); c++)
            if (s->C[c].alive && s->C[c].bld.size() >= 3) v.push_back((int)c);
        if (v.empty()) return wild();
        std::sort(v.begin(), v.end(),
            [&](int a, int b) { return s->C[(size_t)a].pop != s->C[(size_t)b].pop ? s->C[(size_t)a].pop > s->C[(size_t)b].pop : a < b; });
        const City& c = s->C[(size_t)v[r.below((u32)tmin<size_t>(4, v.size()))]];
        return {(f32)c.cx + r.range(-8, 8), (f32)c.cy + r.range(-8, 8)};
    }
    vec2 wild() {
        for (int k = 0; k < 400; k++) {
            const int x = r.irange(6, s->w.w - 7), y = r.irange(6, s->w.h - 7), t = s->w.at(x, y);
            if (s->w.land(t) && !s->w.water(t) && s->cityAt(x, y) < 0) return {(f32)x + .5f, (f32)y + .5f};
        }
        return {(f32)s->w.w * .5f, (f32)s->w.h * .5f};
    }
    vec2 sea() {
        for (int k = 0; k < 400; k++) {
            const int x = r.irange(1, s->w.w - 2), y = r.irange(1, s->w.h - 2);
            if (s->w.water(s->w.at(x, y))) return {(f32)x + .5f, (f32)y + .5f};
        }
        return wild();
    }
    int man() {
        std::vector<int> v;
        for (size_t i = 0; i < s->P.size(); i++)
            if (s->P[i].alive()) v.push_back((int)i);
        return v.empty() ? -1 : v[r.below((u32)v.size())];
    }
    int beast() {
        std::vector<int> v;
        for (size_t i = 0; i < s->A.size(); i++)
            if (s->A[i].alive()) v.push_back((int)i);
        return v.empty() ? -1 : v[r.below((u32)v.size())];
    }
    int nation() {
        std::vector<int> v;
        for (size_t i = 0; i < s->N.size(); i++)
            if (s->N[i].alive) v.push_back((int)i);
        return v.empty() ? -1 : v[r.below((u32)v.size())];
    }
    int city() {
        std::vector<int> v;
        for (size_t i = 0; i < s->C.size(); i++)
            if (s->C[i].alive) v.push_back((int)i);
        return v.empty() ? -1 : v[r.below((u32)v.size())];
    }
    void run(int n, const std::string& name) {
        for (int k = 0; k < n; k++) {
            const f64 a = nowSec();
            s->step();
            const f64 d = nowSec() - a;
            ticks++;
            if (d > worst) {
                worst = d;
                worstName = name;
            }
            s->fx.clear();
        }
        for (auto& q : s->tell) says[q]++;
        s->tell.clear();
        if (const std::string e = s->audit(); !e.empty()) {
            std::printf("★ %s の後 (tick %lld):\n%s", name.c_str(), (long long)s->tick, e.c_str());
            if (++bad >= 8) {
                std::printf("おかしな所が多いので、ここで止めます\n");
                std::exit(1);
            }
        }
    }
    void use(Cmd c, const std::string& name, int gap) {
        c.tick = s->tick;
        s->push(c);
        sent++;
        run(gap, name);
    }
    void stock(int low) {  // 人や動物がいなくなったら足す
        for (int k = 0; k < 6 && s->pop < low; k++) {
            Cmd c;
            c.op = OP_POWER;
            c.a = GP_VILLAGE;
            c.b = (i32)r.below(RACE_N);
            c.c = r.irange(1, MAX_LEVEL);
            const vec2 q = wild();
            c.x = q.x;
            c.y = q.y;
            s->push(c);
            s->step();
            s->tell.clear();
        }
        for (int k = 0; k < 6 && s->beasts < 80; k++) {
            Cmd c;
            c.op = OP_POWER;
            c.a = GP_BEAST;
            c.b = (i32)r.below(art::BEASTS);
            c.c = 12;
            const vec2 q = (beastDef(c.b).flags & BF_WATER) ? sea() : wild();
            c.x = q.x;
            c.y = q.y;
            s->push(c);
            s->step();
            s->tell.clear();
        }
    }
    void reload(bool swap) {
        while (!s->safePoint()) {
            s->step();
            s->fx.clear();
        }
        if (!swap) return;
        ByteWriter w;
        s->save(w);
        auto q = std::make_unique<Sim>();
        ByteReader b(w.buf);
        if (!q->load(b, js)) {
            std::printf("★ 読みこめません\n");
            bad++;
            return;
        }
        if (q->hash() != s->hash()) {
            std::printf("★ 保存と読みこみで、中身が変わりました (tick %lld)\n", (long long)s->tick);
            bad++;
        }
        s = std::move(q);
    }
};
}  // namespace

int powersTest(const std::map<std::string, std::string>& o, JobSystem& js, const GenParams& g) {
    auto num = [&](const char* k, f64 d) {
        auto it = o.find(k);
        return it != o.end() ? atof(it->second.c_str()) : d;
    };
    const int gap = (int)num("gap", 12), low = (int)num("low", 500), part = (int)num("part", 0);
    const bool swap = num("reload", 0) != 0;
    const f64 t0 = nowSec();
    Test t{std::make_unique<Sim>(), js, Rng{}};
    t.r.reseed((u64)num("rseed", 99));
    t.s->create(g, js, {}, (Pace)(int)num("pace", 1), (int)num("level", 6), (int)num("people", 1500));
    t.run((int)num("warm", 4000), "はじまり");
    std::printf("はじまり: 人%d 動物%d 街%zu 建物%zu 力%zu\n", t.s->pop, t.s->beasts, t.s->C.size(), t.s->B.size(), powers().size());
    Rng& r = t.r;
    Sim* s = t.s.get();
    (void)s;
    auto label = [](const char* a, const std::string& b, int c = -1) { return std::string(a) + " " + b + (c >= 0 ? " " + std::to_string(c) : ""); };
    auto mark = [&](const char* name) {
        t.reload(swap);
        std::printf(
            "  %-14s 送った数%5d  tick%7lld  人%5d 動物%5d 街%3d 災い%3zu  %.1f秒  おかしな所 %d\n", name, t.sent, (long long)t.s->tick, t.s->pop,
            t.s->beasts,
            [&] {
                int n = 0;
                for (auto& c : t.s->C) n += c.alive;
                return n;
            }(),
            t.s->hazards.size(), nowSec() - t0, t.bad);
        std::fflush(stdout);
    };
    if (!part || part == 1) {
        for (int place = 0; place < 3; place++) {
            int k = 0;
            for (const PowerDef& p : powers()) {
                if (++k % 40 == 0) {
                    t.stock(low);
                    if (k % 80 == 0) t.reload(swap);
                }
                if (p.kind == GP_BOMB) continue;
                Cmd c;
                c.op = OP_POWER;
                c.a = p.kind;
                c.b = p.arg;
                const vec2 at = place == 0 ? t.town() : (place == 1 ? t.wild() : t.sea()), q = t.wild();
                c.x = at.x;
                c.y = at.y;
                c.x2 = q.x;
                c.y2 = q.y;
                c.r = p.r > 0 ? r.range(p.lo, p.hi) : 0;
                c.c = p.opt == Opt::Strength ? r.irange(1, 5)
                                             : (p.opt == Opt::Count ? r.irange(1, 12) : (p.opt == Opt::Level ? r.irange(1, MAX_LEVEL) : 3));
                if (p.tab == Tab::Nation) {
                    const int me = t.man();
                    c.b = p.kind == GP_FREE || p.kind == GP_CEDE
                        ? t.city()
                        : (p.kind == GP_CROWN || p.kind == GP_HERO ? (me >= 0 ? (i32)t.s->P[(size_t)me].uid : 0) : t.nation());
                    c.c = p.kind == GP_ORACLE ? r.irange(-1, STRATS - 1) : t.nation();
                }
                t.use(c, label("力", p.name, place), p.kind == GP_WOE ? gap * 4 : gap);
            }
            mark(place == 0 ? "力 (街)" : (place == 1 ? "力 (野)" : "力 (海)"));
        }
    }
    if (!part || part == 2) {
        for (int mode = 0; mode < 3; mode++)
            for (int size = 1; size <= 5; size += 2) {
                t.stock(low);
                for (int k = 1; k <= BOMBS; k++) {
                    Cmd c;
                    c.op = OP_POWER;
                    c.a = GP_BOMB;
                    c.b = k;
                    c.c = size | mode << 4 | (mode == 1 ? r.irange(1, 6) : 0) << 8;
                    const vec2 at = r.chance(.75f) ? t.town() : (r.chance(.6f) ? t.wild() : t.sea()),
                               q = r.chance(.5f) ? at + vec2{r.range(-20, 20), r.range(-20, 20)} : t.wild();
                    c.x = at.x;
                    c.y = at.y;
                    if (k == 27 || r.chance(.3f)) {
                        c.x2 = q.x;
                        c.y2 = q.y;
                    }
                    t.use(c, label("爆弾", bombDef(k).name, size * 10 + mode), gap * 2);
                }
                mark("爆弾");
            }
    }
    if (!part || part == 3) {
        auto gift = [&](int cls, int id, bool forever, const std::string& name) {
            for (int b = 0; b < 2; b++) {
                const int i = b ? t.beast() : t.man();
                if (i < 0) continue;
                Cmd c;
                c.op = OP_GIFT;
                c.a = cls;
                c.b = id;
                c.c = (i32)(b ? t.s->A[(size_t)i].uid : t.s->P[(size_t)i].uid);
                c.x = forever ? -1.f : 0.f;
                c.r = b ? 1.f : 0.f;
                t.use(c, label(b ? "動物へ" : "人へ", name, id), tmax(1, gap / 3));
                if (r.chance(.05f)) {
                    Cmd u;
                    u.op = OP_UNDO;
                    t.use(u, "元に戻す", 2);
                }
            }
        };
        t.stock(low);
        for (int k = 1; k <= TRAITS; k++) gift(GC_TRAIT, k, false, trait(k).name);
        mark("特性");
        t.stock(low);
        for (int turn = 0; turn < 3; turn++) {
            for (int k = 0; k < CREATURE_POWERS; k++) gift(GC_POWER, k, false, CREATURE_POWER[k].name);
            for (int k = 0; k < WEAPONS; k++) gift(GC_ARM, armId(k, r.irange(1, 12), r.irange(0, 9), r.irange(0, 11)), false, "武器");
            for (int k = 1; k <= 12; k++) gift(GC_SHIELD, k, false, "盾");
            for (int k = 0; k < STATUSES; k++) gift(GC_STATUS, k, turn == 1, STATUS_DEF[k].name);
        }
        mark("能力と武器");
        t.stock(low);
        for (int k = 0; k < (int)art::Outfit::COUNT; k++) gift(GC_WEAR, wearId(0, k), false, "服");
        for (int k = 0; k < (int)art::Hat::COUNT; k++) gift(GC_WEAR, wearId(1, k), false, "帽子");
        for (int k = 0; k < (int)art::Back::COUNT; k++) gift(GC_WEAR, wearId(2, k), false, "背中");
        for (int k = 1; k <= BOMBS; k++) gift(GC_BOMB, k | 5 << 8, false, "爆弾");
        mark("服と爆弾");
        // 1 人と 1 匹に、全部を授ける
        for (int b = 0; b < 2; b++) {
            const int i = b ? t.beast() : t.man();
            if (i < 0) continue;
            const u32 uid = b ? t.s->A[(size_t)i].uid : t.s->P[(size_t)i].uid;
            auto one = [&](int cls, int id) {
                Cmd c;
                c.op = OP_GIFT;
                c.a = cls;
                c.b = id;
                c.c = (i32)uid;
                c.r = b ? 1.f : 0.f;
                c.x = -1;
                t.s->push(c);
            };
            for (int k = 1; k <= TRAITS; k++) one(GC_TRAIT, k);
            for (int k = 0; k < CREATURE_POWERS; k++) one(GC_POWER, k);
            for (int k = 0; k < WEAPONS; k++) one(GC_ARM, armId(k, 12, 9, 3));
            one(GC_ALL, 0);
            one(GC_SHIELD, 12);
            one(GC_STATUS, ST_BRAVE);
            one(GC_BOMB, 30 | 9999 << 8);
            t.run(600, b ? "全部を授けた動物" : "全部を授けた人");
        }
        mark("全部授ける");
    }
    if (!part || part == 4) {
        for (int k = 1; k < RULES; k++) {
            if (k % 12 == 0) t.stock(low);
            const int n = (int)ruleDef(k).opt.size();
            for (int v = 0; v <= n; v++) {
                Cmd c;
                c.op = OP_RULE;
                c.a = k;
                c.b = v < n ? v : ruleDef(k).def;
                c.c = -1;
                c.x = -1;
                t.use(c, label("ルール", ruleDef(k).name, v), gap * 2);
                if (k <= RULE_LOCAL && v < n && r.chance(.5f)) {
                    c.c = r.chance(.5f) ? t.nation() : -1;
                    c.x = c.c < 0 ? (f32)r.below(RACE_N) : -1.f;
                    t.use(c, label("国のルール", ruleDef(k).name, v), gap);
                    c.b = 255;
                    t.use(c, "元のルール", 1);
                }
            }
        }
        mark("ルール");
        for (int k = 0; k < 8; k++) {
            t.stock(low);
            Cmd c;
            c.op = OP_PACK;
            c.a = k;
            t.use(c, label("セット", RULE_PACK[k].name, k), 600);
        }
        for (int k = 1; k < RULES; k++) {
            Cmd c;
            c.op = OP_RULE;
            c.a = k;
            c.b = ruleDef(k).def;
            c.c = -1;
            c.x = -1;
            t.s->push(c);
        }
        mark("ルールのセット");
        t.stock(low);
        for (int turn = 0; turn < 3; turn++)
            for (int k = 0; k <= PLOTS; k++) {
                const int i = t.man();
                if (i < 0) break;
                Cmd c;
                c.op = OP_IDEA;
                c.a = (i32)t.s->P[(size_t)i].uid;
                c.b = k;
                t.use(c, label("ひらめき", k ? plotDef(k).name : "おまかせ", k), 6);
                if (r.chance(.4f))
                    for (auto& q : t.s->plots)
                        if (q.alive) {
                            Cmd p;
                            p.op = OP_PLOT;
                            p.a = (i32)q.uid;
                            p.b = r.irange(1, 3);
                            t.use(p, "くわだてへの手", 4);
                            break;
                        }
            }
        mark("くわだて");
        for (int k = 0; k < 40; k++) {
            const int b = k & 1, i = b ? t.beast() : t.man();
            if (i < 0) continue;
            const u32 uid = b ? t.s->A[(size_t)i].uid : t.s->P[(size_t)i].uid;
            Cmd c;
            c.op = OP_STEER;
            c.a = 1 + b;
            c.b = (i32)uid;
            t.use(c, "乗り移る", 1);
            for (int q = 0; q < 6; q++) {
                Cmd m;
                m.op = OP_STEER;
                m.a = 3;
                m.x = r.range(-1, 1);
                m.y = r.range(-1, 1);
                m.c = r.chance(.5f);
                t.use(m, "動かす", 15);
            }
            if (r.chance(.8f)) {
                Cmd e;
                e.op = OP_STEER;
                t.use(e, "乗り移りをやめる", 2);
            }
            Cmd f;
            f.op = OP_FAV;
            f.a = (i32)uid;
            f.b = b;
            t.use(f, "お気に入り", 1);
            Cmd n;
            n.op = OP_NAME;
            n.a = b ? 3 : 0;
            n.b = (i32)uid;
            n.s = "なまえ" + std::to_string(k);
            t.use(n, "名前", 1);
        }
        mark("乗り移り");
    }
    if (!part || part == 5)
        for (int turn = 0; turn < (int)num("mix", 300); turn++) {  // まぜて使う
            if (turn % 25 == 0) {
                t.stock(low);
                t.reload(swap);
            }
            const auto& all = powers();
            const PowerDef& p = all[r.below((u32)all.size())];
            Cmd c;
            c.op = OP_POWER;
            c.a = p.kind;
            c.b = p.arg;
            const vec2 at = r.chance(.6f) ? t.town() : t.wild(), q = t.town();
            c.x = at.x;
            c.y = at.y;
            c.x2 = q.x;
            c.y2 = q.y;
            c.r = p.r > 0 ? r.range(p.lo, p.hi) : 0;
            c.c = p.kind == GP_BOMB ? (int)(r.irange(1, 5) | r.below(3) << 4 | r.below(8) << 8) : r.irange(1, 5);
            if (p.tab == Tab::Nation) {
                const int me = t.man();
                c.b = p.kind == GP_FREE || p.kind == GP_CEDE
                    ? t.city()
                    : (p.kind == GP_CROWN || p.kind == GP_HERO ? (me >= 0 ? (i32)t.s->P[(size_t)me].uid : 0) : t.nation());
                c.c = p.kind == GP_ORACLE ? r.irange(-1, STRATS - 1) : t.nation();
            }
            t.use(c, label("まぜて", p.name), r.irange(1, 40));
        }
    t.run((int)num("after", 6000), "しばらく後");
    mark("しばらく後");
    std::vector<std::pair<int, std::string>> v;
    for (auto& [k, n] : t.says) v.push_back({n, k});
    std::sort(v.rbegin(), v.rend());
    if (num("says", 0) != 0)
        for (auto& [n, k] : v) std::printf("   %4d回 %s\n", n, k.c_str());
    std::printf("終わり: 命令%d tick%lld 人%d 動物%d 記録%zu  一番長い回 %.1fms (%s)  指紋 %016llx  おかしな所 %d  %.1f秒\n", t.sent,
        (long long)t.s->tick, t.s->pop, t.s->beasts, t.s->log.rec.size(), t.worst * 1000, t.worstName.c_str(), (unsigned long long)t.s->hash(), t.bad,
        nowSec() - t0);
    return t.bad ? 1 : 0;
}
