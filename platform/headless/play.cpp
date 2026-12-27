// アプリ全体を、画面なしで動かす検証用プログラム
//   gbox_play --host                      計算の流れ: 作る → 進める → 急に止まる → 続きを開く → 同じ世界か確かめる
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>

#include <fstream>
#include <map>
#include <sstream>

#include "engine/core/bytes.h"
#include "game/app/host.h"
#include "game/sim/powers.h"

using namespace gb;
using Args = std::map<std::string, std::string>;
static std::string readData(const char* n) { const char* d = getenv("GBOX_DATA"); std::ifstream f(std::string(d ? d : "assets/data") + "/" + n, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }

static u64 hashOf(const std::string& path, JobSystem& js, i64* tick = nullptr) { app::SaveInfo i; std::vector<u8> raw; std::string err; if (!app::readSave(path, i, raw, err)) { logf("読めません: %s %s", path.c_str(), err.c_str()); return 0; } sim::Sim s; ByteReader r(raw); if (!s.load(r, js)) return 1; if (tick) *tick = s.tick; return s.hash(); }

static int hostTest(Args& a) {
    const std::string dir = a.count("dir") ? a["dir"] : "/tmp/gbox_host"; ::mkdir(dir.c_str(), 0755); for (const char* n : {"session.bin", "ops.bin", "auto_1.gbs", "auto_2.gbs", "auto_3.gbs", "slot_01.gbs", "slot_02.gbs", "slot_03.gbs"}) ::unlink((dir + "/" + n).c_str()); int bad = 0; auto ok = [&](bool k, const char* t) { logf("%s %s", k ? "ok  " : "だめ", t); bad += !k; };
    auto wait = [](app::Host& h, app::Phase p, f64 sec) { const f64 end = nowSec() + sec; while (nowSec() < end) { if (h.status().phase == p) return true; if (h.status().phase == app::Phase::Failed) return false; usleep(5000); } return false; };
    const int pid = fork(); if (pid == 0) {   // 子: 世界を作って遊び、いきなり落ちる
        app::Host h; h.start(dir, 2); app::NewWorld n; n.gen.size = 192; n.gen.seed = 5; n.gen.civs = 4; n.people = 200; n.name = "ためしの世界"; h.make(n); if (!wait(h, app::Phase::Ready, 60)) _exit(3);
        h.speed(5); app::Out o; view::ViewReq q; q.lo = {60, 60}; q.hi = {120, 120}; q.mid = {90, 90}; q.shown = {0, 1, 2, 7, 8, 9}; q.need = q.shown; h.look(q); size_t snaps = 0, fresh = 0; int k = 0;
        auto play = [&](f64 sec) { const f64 end = nowSec() + sec; while (nowSec() < end) { h.take(o); snaps += o.snaps.size(); for (auto& f : o.fresh) fresh += f.tiles.size() + f.statics.size(); if (++k % 20 == 0) { sim::Cmd c; c.op = sim::OP_POWER; c.a = k % 40 ? sim::GP_RAISE : sim::GP_BOLT; c.x = 40.f + (f32)(k % 97); c.y = 50.f + (f32)(k % 71); c.r = 5; c.c = 3; h.push(c); } h.look(q); usleep(16000); } };
        play(6); h.speed(0); usleep(60000); h.flushSaves(10); { std::vector<u8> f; app::readFile(dir + "/ops.bin", f); app::writeFile(dir + "/ops_copy.bin", f.data(), f.size()); } h.save(app::SK_MANUAL, 3); usleep(30000); h.flushSaves(20); h.speed(5); play(6);
        const app::Status st = h.status(); logf("写し %zu 枚, 区切り %zu 個, 1 秒 %.0f 回, 1 回 %.2f ms (最大 %.1f)", snaps, fresh, st.rate, st.tickMs, st.tickMax); logf("通知の行: %s", h.lines().c_str()); ::kill(getpid(), 9);
    }
    int st = 0; ::waitpid(pid, &st, 0); ok(WIFSIGNALED(st), "遊んでいる途中で急に落ちた"); app::Host h; h.start(dir, 2); const auto s = h.session(); i64 last = s.tick; for (const auto& c : app::Host::readOps(dir + "/ops.bin")) last = tmax(last, c.tick); ok(s.ok, "続きの記録がある"); logf("     元: %s, %lld 回目まで, 速さ %d", s.base.c_str(), (long long)s.tick, s.speed); h.speed(0); h.resume(s); ok(wait(h, app::Phase::Ready, 60), "続きを開けた"); h.save(app::SK_MANUAL, 1); usleep(20000); ok(h.flushSaves(20), "保存が終わった");
    JobSystem js(2, "job"); i64 tick = 0; const u64 got = hashOf(dir + "/slot_01.gbs", js, &tick); logf("     %lld 回目で保存した。指紋 %016llx", (long long)tick, (unsigned long long)got); ok(tick >= last && tick <= last + 33, "最後に動いていた所まで戻った");
    app::SaveInfo in; std::vector<u8> raw; std::string err; const bool rd = app::readSave(dir + "/auto_1.gbs", in, raw, err); sim::Sim w; ByteReader br(raw); ok(rd && w.load(br, js), "元のセーブを読めた"); const auto ops = app::Host::readOps(dir + "/ops_copy.bin"); i64 T = 0; const u64 live = hashOf(dir + "/slot_03.gbs", js, &T);
    size_t k = 0; while (w.tick < T) { while (k < ops.size() && ops[k].tick <= w.tick) w.push(ops[k++]); w.step(); w.fx.clear(); } logf("     操作 %zu 件で %lld 回目まで計算し直した", k, (long long)T); ok(k == ops.size() && ops.size() > 5 && w.hash() == live, "遊んでいたときと、計算し直した世界の指紋が同じ");
    h.load(dir + "/slot_01.gbs"); usleep(30000); ok(wait(h, app::Phase::Ready, 60), "手動のセーブを開けた"); h.save(app::SK_MANUAL, 2); usleep(20000); h.flushSaves(20); ok(hashOf(dir + "/slot_02.gbs", js) == got, "読みこんで保存しても同じ指紋"); ui::PageReq pq; app::Out o; h.speed(1);
    int pages = 0; for (int p = 1; p < ui::PAGES; p++) { pq.kind = (u8)p; pq.a = p == ui::PG_TILE ? 90 : 0; pq.b = p == ui::PG_TILE ? 90 : 0; h.page(pq); const f64 end = nowSec() + 3; while (nowSec() < end) { h.take(o); if (o.doc && o.doc->req == pq) { pages++; o.doc = nullptr; break; } usleep(4000); } } ok(pages == ui::PAGES - 1, "全部の情報ページを作れた"); const auto L = app::listSaves(dir); logf("     セーブ %zu 個, 一番上 %s (%d人, 一番大きな国 %s)", L.size(), L.empty() ? "" : L[0].name.c_str(), L.empty() ? 0 : L[0].pop, L.empty() ? "" : L[0].big.c_str()); h.stop(); return bad;
}

int main(int argc, char** argv) {
    Args a; for (int i = 1; i < argc; i++) { std::string s = argv[i]; if (s.rfind("--", 0) == 0) { auto e = s.find('='); a[s.substr(2, e == std::string::npos ? e : e - 2)] = e == std::string::npos ? "1" : s.substr(e + 1); } }
    if (!sim::loadData(readData)) { logf("assets/data を読めません"); return 1; }
    if (a.count("host")) return hostTest(a); return 0;
}
