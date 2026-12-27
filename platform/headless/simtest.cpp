// 画面なしで世界だけを進めて、数字を確かめる道具
//   gbox_sim --size 384 --seed 7 --years 300 --level 1 --people 300 --pace 1 --every 20 --log 1
//   gbox_sim --check 30000   同じ種を 2 回進めて指紋を比べる / 途中で保存して続きを比べる
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

#include "game/sim/sim.h"

using namespace gb;
using namespace gb::sim;

static std::string readData(const char* n) { const char* d = getenv("GBOX_DATA"); std::ifstream f(std::string(d ? d : "assets/data") + "/" + n, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }

int main(int argc, char** argv) {
    std::map<std::string, std::string> o; for (int i = 1; i + 1 < argc; i += 2) o[argv[i] + 2] = argv[i + 1];
    auto num = [&](const char* k, f64 d) { return o.count(k) ? atof(o[k].c_str()) : d; };
    if (!loadData(readData)) { std::printf("assets/data を読めません\n"); return 1; }
    JobSystem js((int)num("threads", 3)); GenParams g; g.size = (int)num("size", 384); g.tmpl = (int)num("tmpl", 0); g.seed = (u64)num("seed", 7); g.civs = (int)num("civs", 7); g.animals = num("animals", 1) != 0;
    auto make = [&](Sim& s) { for (auto& [k, v] : o) if (k[0] == 'r' && isdigit(k[1])) s.ruleW[atoi(k.c_str() + 1)] = (u8)atoi(v.c_str()); s.create(g, js, {}, (Pace)(int)num("pace", 1), (int)num("level", 1), (int)num("people", 300)); };
    if (const i64 n = (i64)num("check", 0)) {   // 同じ結果になるか
        const i64 cut = n / 2 / 32 * 32; Sim a; make(a); for (i64 k = 0; k < cut; k++) a.step(); ByteWriter w; a.save(w); const u64 h0 = a.hash(); std::printf("save %zu bytes  hash %016llx\n", w.buf.size(), (unsigned long long)h0);
        Sim b; make(b); for (i64 k = 0; k < cut; k++) b.step(); std::printf("again      hash %016llx  %s\n", (unsigned long long)b.hash(), b.hash() == h0 ? "OK" : "DIFFERENT");
        Sim c; ByteReader r(w.buf); const bool ok = c.load(r, js); std::printf("load %s   hash %016llx  %s\n", ok ? "ok" : "NG", (unsigned long long)c.hash(), c.hash() == h0 ? "OK" : "DIFFERENT"); if (!ok) return 1;
        for (i64 k = cut; k < n; k++) { a.step(); c.step(); if (k % 500 == 0 && a.hash() != c.hash()) { std::printf("differs at tick %lld (+%lld)\n", (long long)a.tick, (long long)(k - cut)); return 1; } }
        std::printf("continue   hash %016llx  %016llx  %s\n", (unsigned long long)a.hash(), (unsigned long long)c.hash(), a.hash() == c.hash() ? "OK" : "DIFFERENT"); return a.hash() == c.hash() ? 0 : 1;
    }
    Sim s; const f64 t0 = nowSec(); make(s); std::printf("create %.2fs  pop %d beasts %d nations %zu cities %zu buildings %zu\n", nowSec() - t0, s.pop, s.beasts, s.N.size(), s.C.size(), s.B.size());
    const i64 years = (i64)num("years", 20), every = (i64)num("every", 10); f64 t1 = nowSec(), worst = 0; size_t seen = 0; const int verb = (int)num("log", 0);
    std::printf(" year   pop  out beast city nat house  birth death lv12  food  joy fed  war army plot  ms/tick (env ppl mon ani cit nat pth)  max ms\n");
    for (i64 y = 0; y < years; y++) {
        for (int k = 0; k < YEAR; k++) { const f64 a = nowSec(); s.step(); worst = tmax(worst, nowSec() - a); s.fx.clear(); }
        if (verb) for (; seen < s.log.rec.size(); seen++) if (s.log.rec[seen].big >= verb) std::printf("    %d年%d月 [%d] %s\n", s.log.rec[seen].month / 12, s.log.rec[seen].month % 12 + 1, s.log.rec[seen].big, s.log.text(s.log.rec[seen]).c_str());
        if ((y + 1) % every) continue;
        int cities = 0, nat = 0, wars = 0, arm = 0, plot = 0, lv[MAX_LEVEL + 1] = {}; f32 food = 0, joy = 0, fed = 0; for (auto& c : s.C) if (c.alive) { cities++; lv[c.level] += c.pop; food += c.foodMonths * (f32)c.pop; joy += c.joy * (f32)c.pop; fed += c.fed * (f32)c.pop; } for (auto& n : s.N) nat += n.alive; for (auto& v : s.wars) wars += v.alive; for (auto& a : s.armies) arm += a.alive; for (auto& q : s.plots) plot += q.alive;
        const Stat1 q = s.hist.empty() ? Stat1{} : s.hist.back(); const f32 p = (f32)tmax(1, s.pop); const f64 el = (nowSec() - t1) * 1000. / (f64)(every * YEAR); t1 = nowSec(); const auto& f = s.perf;
        std::printf("%5lld %5d %4d %5d %4d %3d %5d  %5d %5d  %3d  %5.1f %4.0f %.2f %3d %4d %4d  %6.3f (%.2f %.2f %.2f %.2f %.2f %.2f %.2f) %6.1f\n", (long long)(y + 1), s.pop, f.out, s.beasts, cities, nat, s.houses, q.births, q.deaths, s.topLevel, food / p, joy / p, fed / p, wars, arm, plot, el, f.env, f.people, f.monthly, f.animals, f.city, f.nation, f.path, worst * 1000.); worst = 0;
        if (num("lv", 0) != 0) { std::printf("        Lv人口:"); for (int k = 1; k <= MAX_LEVEL; k++) if (lv[k]) std::printf(" %d:%d", k, lv[k]); std::printf("\n"); } std::fflush(stdout);
    }
    return 0;
}
