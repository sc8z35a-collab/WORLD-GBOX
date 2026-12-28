// アプリ全体を、画面なしで動かす検証用プログラム
//   gbox_play --host                      計算の流れ: 作る → 進める → 急に止まる → 続きを開く → 同じ世界か確かめる
//   gbox_play --app --do="..." [--dir= --size=698x1512 --dp=1.5 --out= --wav=]   アプリ全体を、台本の指の動きで動かして写す (--wav: 鳴った音も書き出す)
//     台本 (; で区切る。場所は dp): wait 秒 | until 遊べるまで | tap x y | long x y | drag x y x y [秒] | pinch x y 幅 幅 | back | page 種類 a b c 切りかえ | power 名前 | cam x y 倍率 | speed 0..5 | answer 文字 | shot 名前 | stat
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>

#include <fstream>
#include <map>
#include <sstream>

#include "engine/core/bytes.h"
#include "game/app/app.h"
#include "game/sim/data.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "third_party/stb/stb_image_write.h"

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

static std::span<const u8> mapFile(const char* n) {
    static std::map<std::string, std::vector<u8>> all; const char* d = getenv("GBOX_ASSETS"); auto it = all.find(n); if (it != all.end()) return it->second; std::ifstream f(std::string(d ? d : "assets") + "/" + n, std::ios::binary); if (!f) return {}; std::stringstream s; s << f.rdbuf(); const std::string q = s.str(); return all[n] = std::vector<u8>(q.begin(), q.end());
}
static int appTest(Args& a) {
    u32 W = 698, H = 1512; if (a.count("size")) sscanf(a["size"].c_str(), "%ux%u", &W, &H); const f32 dp = a.count("dp") ? (f32)atof(a["dp"].c_str()) : 1.5f; const std::string dir = a.count("dir") ? a["dir"] : "/tmp/gbox_app", out = a.count("out") ? a["out"] : dir; ::mkdir(dir.c_str(), 0755);
    std::string err; std::unique_ptr<render::Renderer> rp; const bool win = a.count("window") > 0; VkSurfaceKHR surf = VK_NULL_HANDLE;   // --window: 画面のない窓を作り、本物と同じ道 (スワップチェーン) で出す
    auto surfaceOf = [&](VkInstance i) { VkHeadlessSurfaceCreateInfoEXT ci{VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT}; auto fn = (PFN_vkCreateHeadlessSurfaceEXT)vkGetInstanceProcAddr(i, "vkCreateHeadlessSurfaceEXT"); surf = VK_NULL_HANDLE; if (fn) fn(i, &ci, nullptr, &surf); return surf; };
    auto open = [&] { rp = std::make_unique<render::Renderer>(); if (rp->init(!win, a.count("validate") > 0, surfaceOf, mapFile, {}, err)) { rp->trace = a.count("trace") > 0; if (win) rp->setWindow(W, H); return true; } logf("%s", err.c_str()); return false; }; if (!open()) return 1;
    app::App g; app::Platform p; p.dir = dir; std::string asked; p.ask = [&](const std::string& t, const std::string& s, int) { asked = t; logf("文字の窓: %s [%s]", t.c_str(), s.c_str()); }; p.share = [](const std::string& q, const std::string& n) { logf("書き出す: %s %s", q.c_str(), n.c_str()); }; p.phone = [](app::Phone) {}; p.bring = [] {};
    if (a.count("import")) {                                                // 計算だけのプログラムが書いた世界を、セーブの 1 番に置く
        JobSystem js(3, "job"); sim::Sim s; if (!sim::loadData([](const char* n) { std::vector<u8> v; const char* d = getenv("GBOX_DATA"); app::readFile(std::string(d ? d : "assets/data") + "/" + n, v); return std::string(v.begin(), v.end()); })) { logf("データを読めません"); return 1; }
        std::vector<u8> raw; app::readFile(a["import"], raw); ByteReader rd(raw); if (!s.load(rd, js)) { logf("取りこめません"); return 1; } app::SaveInfo i; i.path = app::slotPath(dir, app::SK_MANUAL, 1); i.name = s.worldName.empty() ? "見本" : s.worldName; i.tick = s.tick; i.when = (i64)std::time(nullptr); i.pop = s.pop; i.level = s.topLevel; i.size = s.w.w; for (const auto& c : s.C) i.cities += c.alive; for (const auto& n : s.N) i.nations += n.alive; app::Host::miniMap(s, app::THUMB, i.thumb); if (!app::writeSave(i, raw, err)) { logf("%s", err.c_str()); return 1; }
    }
    g.init(std::move(p), 2); g.attach(*rp); const bool tall = H > W; g.resize((f32)W, (f32)H, dp, tall ? render::Rect{0, 34 * dp, (f32)W, (f32)H - 58 * dp} : render::Rect{34 * dp, 8 * dp, (f32)W - 58 * dp, (f32)H - 24 * dp});
    std::vector<u8> none, px(4); f64 last = nowSec(), cpu = 0, worst = 0; int frames = 0; std::map<int, int> snd;
    std::vector<i16> pcm; std::vector<f32> au(960 * 2); const f64 a0 = nowSec(); auto listen = [&] { if (!a.count("wav")) return; for (i64 need = (i64)((nowSec() - a0) * audio::RATE) - (i64)pcm.size() / 2; need > 0;) { const int n = (int)tmin<i64>(need, 960); g.sound().mix.render(au.data(), n); for (int i = 0; i < n * 2; i++) pcm.push_back((i16)std::lrint(clamp(au[(size_t)i], -1.f, 1.f) * 32767)); need -= n; } };   // 時計に合わせて音を取り出し、最後に WAV にする
    f64 drawn = 0; int shown = 0, missed = 0; auto draw = [&](std::vector<u8>& to) {
        if (!win || &to != &none) rp->drawOffscreen(g.scene(), g.ui(), W, H, to);
        else if (rp->hasWindow()) { if (rp->draw(g.scene(), g.ui())) { shown++; if (rp->windowChanged()) rp->setWindow(W, H); } else { missed++; if (rp->lost()) { logf("GPU が止まった"); } rp->setWindow(W, H); } }
        drawn = nowSec(); };   // 絵は .3 秒に 1 回だけ作り、指と部品は 1 秒 60 回で動かす
    auto frame = [&](std::vector<u8>& to) { rp->pumpLoading(); if (const f64 rest = last + 1. / 60 - nowSec(); rest > 0) usleep((useconds_t)(rest * 1e6)); const f64 t = nowSec(); g.frame(t, (f32)(t - last)); const f64 c = nowSec() - t; cpu += c; worst = tmax(worst, c); last = t; frames++; for (auto s : g.sounds) snd[(int)s]++; listen(); if (&to != &none || nowSec() - drawn > (win ? .05 : .3)) draw(to); };
    auto wait = [&](f64 s) { const f64 e = nowSec() + s; do frame(none); while (nowSec() < e); }; auto at = [&](f32 x, f32 y) { return vec2{x * dp * g.config().ui, y * dp * g.config().ui}; };
    std::stringstream all(a["do"]); std::string line; while (std::getline(all, line, ';')) {
        std::stringstream q(line); std::string op; q >> op; if (op.empty()) continue; f32 x = 0, y = 0, z = 0, w = 0, s = 0;
        if (op == "wait") { q >> s; wait(s); } else if (op == "until") { const f64 e = nowSec() + 200; while (nowSec() < e && !(g.playing() && g.settled())) frame(none); logf("遊べる状態: %d", g.playing() && g.settled()); } else if (op == "ready") { const f64 e = nowSec() + 200; while (nowSec() < e && !g.settled()) frame(none); }
        else if (op == "tap") { q >> x >> y; g.down(1, at(x, y)); frame(none); g.up(1, at(x, y)); frame(none); wait(.35); } else if (op == "long") { q >> x >> y; g.down(1, at(x, y)); wait(.7); g.up(1, at(x, y)); wait(.3); }
        else if (op == "drag") { q >> x >> y >> z >> w; if (!(q >> s)) s = .3f; g.down(1, at(x, y)); const f64 t0 = nowSec(); f32 k = 0; while (k < 1) { k = sat((f32)(nowSec() - t0) / s); g.move(1, at(x + (z - x) * k, y + (w - y) * k)); frame(none); } g.up(1, at(z, w)); wait(.5); }
        else if (op == "pinch") { q >> x >> y >> z >> w; g.down(1, at(x - z / 2, y)); g.down(2, at(x + z / 2, y)); frame(none); for (int i = 1; i <= 20; i++) { const f32 d = z + (w - z) * (f32)i / 20; g.move(1, at(x - d / 2, y)); g.move(2, at(x + d / 2, y)); frame(none); } g.up(1, at(x - w / 2, y)); g.up(2, at(x + w / 2, y)); wait(.3); }
        else if (op == "back") { logf("戻る: %d", g.back()); wait(.4); } else if (op == "page") { ui::PageReq k; int kind = 0; q >> kind >> k.a >> k.b >> k.c >> k.tab; k.kind = (u8)kind; if (k.a < 0) k.a = (i32)g.firstUid(); g.open(k); wait(.8); } else if (op == "power") { std::string n; std::getline(q >> std::ws, n); logf("力 %s: %d", n.c_str(), g.pick(n)); wait(.4); } else if (op == "cam") { q >> x >> y >> z; g.camera().pos = {x, y}; g.camera().ppt = z * dp; wait(.3); }
        else if (op == "load") { g.openSave(app::slotPath(dir, app::SK_MANUAL, 1)); wait(.2); const f64 e = nowSec() + 200; while (nowSec() < e && !(g.playing() && g.settled())) frame(none); logf("読みこみ: %d", g.playing()); }
        else if (op == "speed") { int k = 1; q >> k; g.host().speed(k); } else if (op == "answer") { std::string t; std::getline(q >> std::ws, t); g.answer(true, t); wait(.4); } else if (op == "pause") g.pause(); else if (op == "close") { g.detach(); rp->shutdown(); rp.reset(); } else if (op == "open") { if (!open()) return 1; g.attach(*rp); last = nowSec(); const f64 t0 = nowSec(); while (nowSec() < t0 + 20 && !(rp->ready() && g.settled())) frame(none); logf("描画を作り直した: %.2f 秒", nowSec() - t0); } else if (op == "resume") { g.resume(); last = nowSec(); } else if (op == "sleep") { q >> s; usleep((useconds_t)(s * 1e6)); last = nowSec(); }
        else if (op == "gone" && win) { rp->dropWindow(); vkDestroySurfaceKHR(rp->device().inst, surf, nullptr); rp->setSurface(VK_NULL_HANDLE); surf = VK_NULL_HANDLE; }   // 窓を手放す・もらい直す
        else if (op == "again" && win) { rp->setSurface(surfaceOf(rp->device().inst)); rp->setWindow(W, H); }
        else if (op == "turn") { std::swap(W, H); const bool up = H > W; g.resize((f32)W, (f32)H, dp, up ? render::Rect{0, 34 * dp, (f32)W, (f32)H - 58 * dp} : render::Rect{34 * dp, 8 * dp, (f32)W - 58 * dp, (f32)H - 24 * dp}); if (win) rp->setWindow(W, H); }   // スマホを横にする
        else if (op == "shot") { std::string n; q >> n; frame(px); for (size_t i = 3; i < px.size(); i += 4) px[i] = 255; stbi_write_png((out + "/" + n + ".png").c_str(), (int)W, (int)H, 4, px.data(), (int)W * 4); } else if (op == "stat") { const auto st = g.host().status(); logf("世界 %u %dx%d %s | 1回 %.2fms 最大%.1f | %.0f回/秒 | 画面作り 平均%.2fms 最大%.1fms | 部品 %zu", st.world, st.w, st.h, st.name.c_str(), st.tickMs, st.tickMax, st.rate, cpu * 1000 / tmax(1, frames), worst * 1000, g.ui().prims.size()); } else logf("分からない命令: %s", op.c_str());
    }
    const f32 gpuMs = rp ? rp->stats.gpuMs : 0; g.quit(20); if (rp) { g.detach(); rp->shutdown(); } std::string t; for (auto& [k, n] : snd) t += fmt(" %d:%d", k, n); logf("%d 枚 ・ 音%s", frames, t.c_str()); if (win) logf("窓へ %d 枚 ・ 出せなかった %d 枚 ・ GPU %.1f ミリ秒", shown, missed, gpuMs);
    if (a.count("wav")) if (FILE* f = std::fopen(a["wav"].c_str(), "wb")) { const u32 n = (u32)pcm.size() * 2, h[11] = {0x46464952, 36 + n, 0x45564157, 0x20746d66, 16, 0x00020001, (u32)audio::RATE, (u32)audio::RATE * 4, 0x00100004, 0x61746164, n}; std::fwrite(h, 4, 11, f); std::fwrite(pcm.data(), 2, pcm.size(), f); std::fclose(f); logf("音 %.1f 秒を書いた (声 %d)", (f64)pcm.size() / 2 / audio::RATE, g.sound().mix.voices()); }
    return 0;
}

int main(int argc, char** argv) {
    Args a; for (int i = 1; i < argc; i++) { std::string s = argv[i]; if (s.rfind("--", 0) == 0) { auto e = s.find('='); a[s.substr(2, e == std::string::npos ? e : e - 2)] = e == std::string::npos ? "1" : s.substr(e + 1); } }
    if (!sim::loadData(readData)) { logf("assets/data を読めません"); return 1; }
    if (a.count("host")) return hostTest(a); if (a.count("app")) return appTest(a); return 0;
}
