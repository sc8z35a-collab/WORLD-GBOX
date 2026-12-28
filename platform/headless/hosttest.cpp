// 計算の流れ (app::Host) の検証。
// 子のプログラムで世界を作って遊び、いきなり落とす。親がその続きを開き、
//   「最後のセーブ + 操作の記録」から計算し直した世界が、遊んでいたときの世界と 1 つもちがわないこと
// を、世界の指紋で確かめる。留守番モードと、急に止められた後の復帰は、これに頼っている。
#include <sys/wait.h>

#include <csignal>

#include "engine/core/bytes.h"
#include "game/app/host.h"
#include "game/app/save.h"
#include "game/sim/powers.h"
#include "platform/headless/play.h"

namespace gb::check {
namespace {

struct Report {
    int bad = 0;
    void operator()(bool good, const char* what) {
        logf("%s %s", good ? "ok  " : "だめ", what);
        bad += !good;
    }
};

void nap(int ms) { usleep((useconds_t)ms * 1000); }

bool waitFor(app::Host& h, app::Phase want, f64 seconds) {
    for (const f64 end = nowSec() + seconds; nowSec() < end; nap(5)) {
        const app::Phase p = h.status().phase;
        if (p == want) return true;
        if (p == app::Phase::Failed) return false;
    }
    return false;
}

// セーブを読み、世界の指紋と「何回目の計算か」を返す
u64 fingerprint(const std::string& path, JobSystem& js, i64* tick = nullptr) {
    app::SaveInfo info;
    std::vector<u8> raw;
    std::string err;
    if (!app::readSave(path, info, raw, err)) {
        logf("読めません: %s %s", path.c_str(), err.c_str());
        return 0;
    }
    sim::Sim s;
    ByteReader r(raw);
    if (!s.load(r, js)) return 1;
    if (tick) *tick = s.tick;
    return s.hash();
}

// 子: 遊びながら山を盛り、雷を落とし、保存して、遊んでいる途中でいきなり落ちる
[[noreturn]] void playAndDie(const std::string& dir) {
    app::Host h;
    h.start(dir, 2);
    app::NewWorld n;
    n.gen.size = 192;
    n.gen.seed = 5;
    n.gen.civs = 4;
    n.people = 200;
    n.name = "ためしの世界";
    h.make(n);
    if (!waitFor(h, app::Phase::Ready, 60)) _exit(3);

    view::ViewReq look;
    look.lo = {60, 60};
    look.hi = {120, 120};
    look.mid = {90, 90};
    look.shown = look.need = {0, 1, 2, 7, 8, 9};
    app::Out out;
    size_t snaps = 0, pieces = 0;
    int turn = 0;
    auto play = [&](f64 seconds) {
        for (const f64 end = nowSec() + seconds; nowSec() < end; nap(16)) {
            h.take(out);
            snaps += out.snaps.size();
            for (auto& f : out.fresh) pieces += f.tiles.size() + f.statics.size();
            if (++turn % 20 == 0) {
                sim::Cmd c;
                c.op = sim::OP_POWER;
                c.a = turn % 40 ? sim::GP_RAISE : sim::GP_BOLT;
                c.x = 40.f + (f32)(turn % 97);
                c.y = 50.f + (f32)(turn % 71);
                c.r = 5;
                c.c = 3;
                h.push(c);
            }
            h.look(look);
        }
    };
    h.look(look);
    h.speed(5);
    play(6);

    h.speed(0);  // ここまでの操作と世界を、くらべる相手として残す
    nap(60);
    h.flushSaves(10);
    std::vector<u8> ops;
    app::readFile(dir + "/ops.bin", ops);
    app::writeFile(dir + "/ops_copy.bin", ops.data(), ops.size());
    h.save(app::SK_MANUAL, 3);
    nap(30);
    h.flushSaves(20);

    h.speed(5);
    play(6);
    const app::Status st = h.status();
    logf("写し %zu 枚, 区切り %zu 個, 1 秒 %.0f 回, 1 回 %.2f ms (最大 %.1f)", snaps, pieces, st.rate, st.tickMs, st.tickMax);
    logf("通知の行: %s", h.lines().c_str());
    ::kill(::getpid(), SIGKILL);
    _exit(4);
}

int countPages(app::Host& h) {
    int made = 0;
    app::Out out;
    for (int kind = 1; kind < ui::PAGES; kind++) {
        ui::PageReq q;
        q.kind = (u8)kind;
        if (kind == ui::PG_TILE) q.a = q.b = 90;
        h.page(q);
        for (const f64 end = nowSec() + 3; nowSec() < end; nap(4)) {
            h.take(out);
            if (!out.doc || !(out.doc->req == q)) continue;
            out.doc = nullptr;
            made++;
            break;
        }
    }
    return made;
}

}  // namespace

int hostTest(const Args& a) {
    const std::string dir = a.text("dir", "/tmp/gbox_host");
    ::mkdir(dir.c_str(), 0755);
    for (const char* n :
        {"session.bin", "ops.bin", "ops_copy.bin", "auto_1.gbs", "auto_2.gbs", "auto_3.gbs", "slot_01.gbs", "slot_02.gbs", "slot_03.gbs"})
        ::unlink((dir + "/" + n).c_str());
    Report ok;

    const int pid = ::fork();
    if (pid == 0) playAndDie(dir);
    int how = 0;
    ::waitpid(pid, &how, 0);
    ok(WIFSIGNALED(how), "遊んでいる途中で急に落ちた");

    // 続きを開くと、最後に操作していた所まで戻る
    app::Host h;
    h.start(dir, 2);
    const app::Host::Session left = h.session();
    i64 last = left.tick;
    for (const auto& c : app::Host::readOps(dir + "/ops.bin")) last = tmax(last, c.tick);
    ok(left.ok, "続きの記録がある");
    logf("     元: %s, %lld 回目まで, 速さ %d", left.base.c_str(), (long long)left.tick, left.speed);
    h.speed(0);
    h.resume(left);
    ok(waitFor(h, app::Phase::Ready, 60), "続きを開けた");
    h.save(app::SK_MANUAL, 1);
    nap(20);
    ok(h.flushSaves(20), "保存が終わった");
    JobSystem js(2, "job");
    i64 tick = 0;
    const u64 back = fingerprint(dir + "/slot_01.gbs", js, &tick);
    logf("     %lld 回目で保存した。指紋 %016llx", (long long)tick, (unsigned long long)back);
    ok(tick >= last && tick <= last + 33, "最後に動いていた所まで戻った");

    // 元のセーブに操作の記録を当て直すと、遊んでいたときと同じ世界になる
    app::SaveInfo info;
    std::vector<u8> raw;
    std::string err;
    const bool got = app::readSave(dir + "/auto_1.gbs", info, raw, err);
    sim::Sim again;
    ByteReader r(raw);
    ok(got && again.load(r, js), "元のセーブを読めた");
    const auto ops = app::Host::readOps(dir + "/ops_copy.bin");
    i64 until = 0;
    const u64 lived = fingerprint(dir + "/slot_03.gbs", js, &until);
    size_t k = 0;
    while (again.tick < until) {
        while (k < ops.size() && ops[k].tick <= again.tick) again.push(ops[k++]);
        again.step();
        again.fx.clear();
    }
    logf("     操作 %zu 件で %lld 回目まで計算し直した", k, (long long)until);
    ok(k == ops.size() && ops.size() > 5 && again.hash() == lived, "遊んでいたときと、計算し直した世界の指紋が同じ");

    // 手動のセーブを読んで、そのまま保存しても変わらない
    h.load(dir + "/slot_01.gbs");
    nap(30);
    ok(waitFor(h, app::Phase::Ready, 60), "手動のセーブを開けた");
    h.save(app::SK_MANUAL, 2);
    nap(20);
    h.flushSaves(20);
    ok(fingerprint(dir + "/slot_02.gbs", js) == back, "読みこんで保存しても同じ指紋");

    h.speed(1);
    ok(countPages(h) == ui::PAGES - 1, "全部の情報ページを作れた");
    const auto saves = app::listSaves(dir);
    if (!saves.empty())
        logf("     セーブ %zu 個, 一番上 %s (%d人, 一番大きな国 %s)", saves.size(), saves[0].name.c_str(), saves[0].pop, saves[0].big.c_str());
    h.stop();
    return ok.bad;
}

}  // namespace gb::check
