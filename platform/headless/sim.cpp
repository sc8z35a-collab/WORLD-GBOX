// 画面なしで世界だけを進めて、数字を確かめる道具
//   gbox_sim --size 384 --seed 7 --years 300 --level 1 --people 300 --pace 1 --every 20 --log 1
//   gbox_sim --powers 1 --size 256   全部の力を 1 回ずつ使って、世界がこわれないかを見る (powtest.cpp)
//   gbox_sim --check 30000   同じ種を 2 回進めて指紋を比べる / 途中で保存して続きを比べる
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

#include "game/sim/sim.h"

using namespace gb;
using namespace gb::sim;

int powersTest(const std::map<std::string, std::string>& o, JobSystem& js, const GenParams& g);  // powers.cpp
static std::string readData(const char* n) {
    const char* d = getenv("GBOX_DATA");
    std::ifstream f(std::string(d ? d : "assets/data") + "/" + n, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

int main(int argc, char** argv) {
    std::map<std::string, std::string> o;
    for (int i = 1; i + 1 < argc; i += 2) o[argv[i] + 2] = argv[i + 1];
    auto num = [&](const char* k, f64 d) { return o.count(k) ? atof(o[k].c_str()) : d; };
    if (!loadData(readData)) {
        std::printf("assets/data を読めません\n");
        return 1;
    }
    JobSystem js((int)num("threads", 3));
    GenParams g;
    g.size = (int)num("size", 384);
    g.tmpl = (int)num("tmpl", 0);
    g.seed = (u64)num("seed", 7);
    g.civs = (int)num("civs", 7);
    g.animals = num("animals", 1) != 0;
    if (num("powers", 0) != 0) return powersTest(o, js, g);
    auto make = [&](Sim& s) {
        for (auto& [k, v] : o)
            if (k[0] == 'r' && isdigit(k[1])) s.ruleW[atoi(k.c_str() + 1)] = (u8)atoi(v.c_str());
        s.create(g, js, {}, (Pace)(int)num("pace", 1), (int)num("level", 1), (int)num("people", 300));
    };
    if (const i64 n = (i64)num("check", 0)) {  // 同じ結果になるか
        const i64 cut = n / 2 / 32 * 32;
        Sim a;
        make(a);
        for (i64 k = 0; k < cut; k++) a.step();
        ByteWriter w;
        a.save(w);
        const u64 h0 = a.hash();
        std::printf("save %zu bytes  hash %016llx\n", w.buf.size(), (unsigned long long)h0);
        Sim b;
        make(b);
        for (i64 k = 0; k < cut; k++) b.step();
        std::printf("again      hash %016llx  %s\n", (unsigned long long)b.hash(), b.hash() == h0 ? "OK" : "DIFFERENT");
        Sim c;
        ByteReader r(w.buf);
        const bool ok = c.load(r, js);
        std::printf("load %s   hash %016llx  %s\n", ok ? "ok" : "NG", (unsigned long long)c.hash(), c.hash() == h0 ? "OK" : "DIFFERENT");
        if (!ok) return 1;
        for (i64 k = cut; k < n; k++) {
            a.step();
            c.step();
            if (k % 500 == 0 && a.hash() != c.hash()) {
                std::printf("differs at tick %lld (+%lld)\n", (long long)a.tick, (long long)(k - cut));
                return 1;
            }
        }
        std::printf("continue   hash %016llx  %016llx  %s\n", (unsigned long long)a.hash(), (unsigned long long)c.hash(),
            a.hash() == c.hash() ? "OK" : "DIFFERENT");
        return a.hash() == c.hash() ? 0 : 1;
    }
    Sim s;
    const f64 t0 = nowSec();
    if (o.count("load")) {
        std::ifstream f(o["load"], std::ios::binary);
        std::stringstream q;
        q << f.rdbuf();
        const std::string z = q.str();
        std::vector<u8> v(z.begin(), z.end());
        ByteReader r(v);
        if (!s.load(r, js)) {
            std::printf("読めません\n");
            return 1;
        }
    } else
        make(s);
    std::printf(
        "create %.2fs  pop %d beasts %d nations %zu cities %zu buildings %zu\n", nowSec() - t0, s.pop, s.beasts, s.N.size(), s.C.size(), s.B.size());
    const i64 years = (i64)num("years", 20), every = (i64)num("every", 10);
    f64 t1 = nowSec(), worst = 0;
    size_t seen = 0, gseen = 0;
    const int verb = (int)num("log", 0);
    std::printf(
        " year   pop  out beast city nat house  birth death lv12  food  joy fed  war army plot  ms/tick (env ppl mon ani cit nat pth)  max ms\n");
    for (i64 y = 0; y < years; y++) {
        for (int k = 0; k < YEAR; k++) {
            const f64 a = nowSec();
            s.step();
            worst = tmax(worst, nowSec() - a);
            s.fx.clear();
            if (num("town", 0) != 0 && y + 2 >= years && s.tick % MONTH == 0) {  // 一番大きい街の、月ごとの食べ物と仕事
                int b = -1;
                for (size_t c = 0; c < s.C.size(); c++)
                    if (s.C[c].alive && (b < 0 || s.C[c].pop > s.C[(size_t)b].pop)) b = (int)c;
                if (b < 0) continue;
                const City& c = s.C[(size_t)b];
                f32 cap = 0;
                for (int q : c.bld)
                    if (s.B[(size_t)q].kind == F_STORE && s.B[(size_t)q].store >= 0) cap += (f32)s.S[(size_t)s.B[(size_t)q].store].cap;
                std::printf(
                    "  %2d月 %s Lv%d 人%d(大人%d 手すき%d) 倉庫%.0f | 穀%.0f 実%.0f 肉%.0f 魚%.0f = %.1fか月 | 作った 穀%.0f 実%.0f 肉%.0f 魚%.0f 食べた割合%.2f 量%.1f | 畑%d軒 農%d/%d 採%d/%d 猟%d/%d 漁%d/%d 建%d 木%d 石%d 兵%d 作り%d 学%d 土%zu 獲物%d 茂み%zu 岸%zu\n",
                    s.moy() + 1, c.name.c_str(), c.level, c.pop, c.adults, c.jobless, cap, c.res[0], c.res[1], c.res[2], c.res[3], c.foodMonths,
                    c.made[0], c.made[1], c.made[2], c.made[3], c.fed, c.eat, c.fac[F_FARM], c.jobs[(int)Job::Farmer], c.want[(int)Job::Farmer],
                    c.jobs[(int)Job::Gatherer], c.want[(int)Job::Gatherer], c.jobs[(int)Job::Hunter], c.want[(int)Job::Hunter],
                    c.jobs[(int)Job::Fisher], c.want[(int)Job::Fisher], c.jobs[(int)Job::Builder], c.jobs[(int)Job::Lumber], c.jobs[(int)Job::Miner],
                    c.jobs[(int)Job::Soldier], c.jobs[(int)Job::Crafter], c.jobs[(int)Job::Scholar], c.soil.size(), c.game, c.bush.size(),
                    c.shore.size());
            }
        }
        if (verb)
            for (; seen < s.log.rec.size(); seen++)
                if (s.log.rec[seen].big >= verb)
                    std::printf("    %d年%d月 [%d] %s\n", s.log.rec[seen].month / 12, s.log.rec[seen].month % 12 + 1, s.log.rec[seen].big,
                        s.log.text(s.log.rec[seen]).c_str());
        if ((y + 1) % every) continue;
        int cities = 0, nat = 0, wars = 0, arm = 0, plot = 0, lv[MAX_LEVEL + 1] = {};
        f32 food = 0, joy = 0, fed = 0;
        for (auto& c : s.C)
            if (c.alive) {
                cities++;
                lv[c.level] += c.pop;
                food += c.foodMonths * (f32)c.pop;
                joy += c.joy * (f32)c.pop;
                fed += c.fed * (f32)c.pop;
            }
        for (auto& n : s.N) nat += n.alive;
        for (auto& v : s.wars) wars += v.alive;
        for (auto& a : s.armies) arm += a.alive;
        for (auto& q : s.plots) plot += q.alive;
        const Stat1 q = s.hist.empty() ? Stat1{} : s.hist.back();
        const f32 p = (f32)tmax(1, s.pop);
        const f64 el = (nowSec() - t1) * 1000. / (f64)(every * YEAR);
        t1 = nowSec();
        const auto& f = s.perf;
        std::printf("%5lld %5d %4d %5d %4d %3d %5d  %5d %5d  %3d  %5.1f %4.0f %.2f %3d %4d %4d  %6.3f (%.2f %.2f %.2f %.2f %.2f %.2f %.2f) %6.1f\n",
            (long long)(y + 1), s.pop, f.out, s.beasts, cities, nat, s.houses, q.births, q.deaths, s.topLevel, food / p, joy / p, fed / p, wars, arm,
            plot, el, f.env, f.people, f.monthly, f.animals, f.city, f.nation, f.path, worst * 1000.);
        worst = 0;
        if (num("why", 0) != 0) {  // 亡くなった理由と、この間の出来事の数
            int by[CAUSES] = {}, ev[LKS] = {};
            for (size_t k = gseen; k < s.log.graves.size(); k++) by[s.log.graves[k].bits >> 4 & 15]++;
            gseen = s.log.graves.size();
            for (auto& r : s.log.rec)
                if (r.month >= (y + 1 - every) * YM && r.month < (y + 1) * YM) ev[r.kind]++;
            std::printf("        ");
            for (int k = 0; k < CAUSES; k++)
                if (by[k]) std::printf("%s%d ", CAUSE_NAME[k], by[k]);
            std::printf("| 戦争%d 占領%d 独立%d 災い%d 疫病%d 火事%d 襲来%d くわだて成功%d 失敗%d 見つかる%d 村%d 廃村%d 国が滅ぶ%d 生まれる%d\n",
                ev[LK_WAR], ev[LK_CAPTURE], ev[LK_INDEP], ev[LK_DISASTER], ev[LK_PLAGUE], ev[LK_FIRE], ev[LK_RAID], ev[LK_PLOT], ev[LK_PLOT_FAIL],
                ev[LK_PLOT_FOUND], ev[LK_CITY], ev[LK_CITY_END], ev[LK_NATION_END], ev[LK_NATION]);
        }
        if (num("why", 0) >= 2) {
            std::printf("        おそった動物:");
            for (int k = 0; k < art::BEASTS; k++)
                if (s.perf.slain[k]) {
                    int n = 0;
                    for (auto& a : s.A) n += a.alive() && a.kind == k;
                    std::printf(" %s%u(%d)", beastDef(k).name, s.perf.slain[k], n);
                    s.perf.slain[k] = 0;
                }
            std::printf("\n");
        }
        if (num("wild", 0) != 0) {
            int n[art::BEASTS] = {}, hun[art::BEASTS] = {};
            for (auto& a : s.A)
                if (a.alive()) {
                    n[a.kind]++;
                    hun[a.kind] += a.hunger;
                }
            std::printf("        ");
            for (int k = 0; k < art::BEASTS; k++)
                if (n[k] || beastDef(k).breed > 0)
                    std::printf("%s%d%s ", beastDef(k).name, n[k],
                        (beastDef(k).flags & BF_CARN) && n[k] ? fmt("(%.1f)", (f32)hun[k] / (f32)n[k]).c_str() : "");
            std::printf("\n");
        }
        if (num("folk", 0) != 0) {  // 子どもの生まれ方
            int fw = 0, mw = 0, noHome = 0, tight = 0, kid = 0, old = 0, soon = 0;
            f32 kidsDone = 0;
            int nDone = 0;
            for (size_t i = 0; i < s.P.size(); i++) {
                const Person& q = s.P[i];
                if (!q.alive() || q.city < 0) continue;
                const RaceDef& rd = raceDef(q.race);
                const f32 a = s.ageY(q), ad = s.adultAge(q), end = ad + (rd.life - ad) * .5f;
                kid += !q.adult();
                old += (q.flags & PF_OLD) != 0;
                if (q.sex != 1 || !q.adult()) continue;
                if (a > end) {
                    kidsDone += s.X[i].kids;
                    nDone++;
                    continue;
                }
                fw++;
                if (s.byUid(s.X[i].spouse) < 0) continue;
                mw++;
                noHome += q.home < 0;
                const City& c = s.C[(size_t)q.city];
                tight += c.pop > c.beds;
                soon += s.month() - s.X[i].lastKid < 15;
            }
            std::printf(
                "        子ども%d 高齢%d | 子をうめる年の女性%d うち既婚%d (家なし%d 街の寝床不足%d 産後%d) | 年を過ぎた女性%d 平均の子%.1f\n", kid,
                old, fw, mw, noHome, tight, soon, nDone, kidsDone / (f32)tmax(1, nDone));
            for (int r = 0; r < RACE_N; r++) {
                int n = 0;
                for (auto& q : s.P) n += q.alive() && q.race == r;
                std::printf(" %s%d", raceDef(r).name, n);
            }
            std::printf("\n");
        }
        if (num("cities", 0) != 0)
            for (size_t ci = 0; ci < s.C.size(); ci++) {  // 街ごとの台所
                const City& c = s.C[ci];
                if (!c.alive) continue;
                f32 cap = 0, feed = 0;
                int farms = 0, st[STAGES + 1] = {};
                for (int q : c.bld) {
                    const Building& b = s.B[(size_t)q];
                    if (b.type == BT_FAC && b.kind == F_STORE && b.store >= 0) cap += (f32)s.S[(size_t)b.store].cap;
                    if (b.type == BT_FAC && b.kind == F_FARM && b.done) {
                        feed += (f32)FARM_FEED[b.stage];
                        farms++;
                    }
                    if (b.type == BT_HOUSE) st[b.stage]++;
                }
                std::printf(
                    "  %s(%s) Lv%d 人%d 大人%d 手すき%d 寝床%d | 食%.0f=%.1fか月 倉庫%.0f 食べた%.2f 量%.1f | 畑%d軒で%.0f人分 土%zu/%d 農%d/%d 採%d/%d 猟%d/%d 漁%d/%d | 電%.2f 水%.2f 道具%.0f 木%.0f 石%.0f 鉄%.0f 金%.0f | 兵%d 楽%.0f 忠%.0f 病%d 領%zu 飢%d",
                    c.name.c_str(), c.nation >= 0 ? s.N[(size_t)c.nation].name.c_str() : "-", c.level, c.pop, c.adults, c.jobless, c.beds, c.food(),
                    c.foodMonths, cap, c.fed, c.eat, farms, feed, c.soil.size(), farms * 32, c.jobs[(int)Job::Farmer], c.want[(int)Job::Farmer],
                    c.jobs[(int)Job::Gatherer], c.want[(int)Job::Gatherer], c.jobs[(int)Job::Hunter], c.want[(int)Job::Hunter],
                    c.jobs[(int)Job::Fisher], c.want[(int)Job::Fisher], c.flowOk[FL_ELEC], c.flowOk[FL_WATER], c.res[R_TOOLS], c.res[R_WOOD],
                    c.res[R_STONE], c.res[R_IRON], c.gold, c.soldiers, c.joy, c.loyalty, c.sick, c.land.size(), c.famine);
                std::printf(" 家:");
                for (int k = 0; k <= STAGES; k++)
                    if (st[k]) std::printf(" %d段x%d", k, st[k]);
                std::printf("\n");
            }
        if (num("lv", 0) != 0) {
            std::printf("        Lv人口:");
            for (int k = 1; k <= MAX_LEVEL; k++)
                if (lv[k]) std::printf(" %d:%d", k, lv[k]);
            std::printf("\n");
        }
        std::fflush(stdout);
    }
    std::printf("一番重い回: %.1f ms (%d年 %d回目。環境 %.1f 外の人 %.1f 動物 %.1f 月ごと %.1f 街 %.1f 国 %.1f 道 %.1f)\n", s.perf.worst,
        (int)(s.perf.worstAt / YEAR), (int)(s.perf.worstAt % YEAR), s.perf.part[0], s.perf.part[1], s.perf.part[2], s.perf.part[3], s.perf.part[4],
        s.perf.part[5], s.perf.part[6]);
    if (o.count("save")) {
        while (!s.safePoint()) s.step();
        ByteWriter w;
        s.save(w);
        std::ofstream(o["save"], std::ios::binary).write((const char*)w.buf.data(), (std::streamsize)w.buf.size());
        std::printf("保存 %zu バイト\n", w.buf.size());
    }
    // Lv と段階に、世界で初めて届いた年
    std::printf("初めて届いた年:");
    int top = 1;
    for (auto& r : s.log.rec) {
        if (r.kind == LK_NLEVEL && r.v > top) {
            top = r.v;
            std::printf(" Lv%d:%d", r.v, r.month / YM);
        }
    }
    std::printf("\n");
    {
        int step[STAGES + 1] = {}, tier = 0;
        for (auto& r : s.log.rec) {
            if (r.kind == LK_STEP && r.v <= STAGES && !step[r.v]) {
                step[r.v] = 1;
                std::printf(" %s:%d", STAGE_DEF[r.v].name, r.month / YM);
            }
            if (r.kind == LK_TIER) tier++;
        }
        std::printf("  段 %d\n", tier);
    }
    return 0;
}
