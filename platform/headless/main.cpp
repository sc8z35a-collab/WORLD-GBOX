// 画面なしの検証用プログラム: 世界を作るか読みこみ、時間を進めながら描いて、画像を書き出す
//   gbox_headless --map=384 --shot=a.png                          作りたての土地だけ
//   gbox_headless --load=x.sav --city=0 --day=.9 --shot=a.png     保存した世界の、人の多い街 (0 = 一番) を写す
//   gbox_headless --years=60 --lv=4 --people=3000 --power=竜巻 --shot=a.png
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <fstream>
#include <map>
#include <sstream>

#include "game/render/renderer.h"
#include "game/sim/powers.h"
#include "game/view/chunks.h"
#include "game/view/view.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "third_party/stb/stb_image_write.h"

using namespace gb;

static std::span<const u8> mapFile(const char* name) {
    static std::map<std::string, std::span<const u8>> cache; std::string p = std::string(getenv("GBOX_ASSETS") ? getenv("GBOX_ASSETS") : "out/assets") + "/" + name;
    if (auto it = cache.find(p); it != cache.end()) return it->second;
    int fd = open(p.c_str(), O_RDONLY); if (fd < 0) return {}; struct stat st; fstat(fd, &st);
    void* m = mmap(nullptr, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0); close(fd); if (m == MAP_FAILED) return {};
    return cache[p] = {(const u8*)m, (size_t)st.st_size};
}
static std::string readData(const char* n) { const char* d = getenv("GBOX_DATA"); std::ifstream f(std::string(d ? d : "assets/data") + "/" + n, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }

using Args = std::map<std::string, std::string>;
static void writePng(const std::string& path, std::vector<u8>& px, u32 W, u32 H) { for (size_t i = 3; i < px.size(); i += 4) px[i] = 255; stbi_write_png(path.c_str(), (int)W, (int)H, 4, px.data(), (int)W * 4); logf("wrote %s", path.c_str()); }

// 計算と描画をつないで動かす。アプリと同じ部品 (Feeder と Viewer) を、1 本の流れで順番に呼ぶ
static int live(Args& a, render::Renderer& r, u32 W, u32 H) {
    auto num = [&](const char* k, f64 d) { return a.count(k) ? atof(a[k].c_str()) : d; }; using namespace sim;
    if (!loadData(readData)) { logf("assets/data を読めません"); return 1; } JobSystem js(3, "job"); Sim s; f64 t0 = nowSec();
    if (a.count("load")) { std::ifstream f(a["load"], std::ios::binary); std::stringstream q; q << f.rdbuf(); const std::string z = q.str(); std::vector<u8> v(z.begin(), z.end()); ByteReader rd(v); if (!s.load(rd, js)) { logf("読めません"); return 1; } }
    else { GenParams g; g.size = (int)num("map", 256); g.tmpl = (int)num("tmpl", 0); g.seed = (u64)num("seed", 7); g.civs = (int)num("civs", 7); g.animals = num("animals", 1) != 0; s.create(g, js, {}, (Pace)(int)num("pace", 1), (int)num("lv", 1), (int)num("people", 300)); }
    for (i64 k = (i64)(num("years", 0) * YEAR); k > 0; k--) { s.step(); s.fx.clear(); s.tell.clear(); }
    std::vector<int> big; for (size_t c = 0; c < s.C.size(); c++) if (s.C[c].alive) big.push_back((int)c); std::sort(big.begin(), big.end(), [&](int x, int y) { return s.C[(size_t)x].pop > s.C[(size_t)y].pop; });
    logf("世界: %lld年 人%d 動物%d 街%zu (%.1fs)", (long long)s.year(), s.pop, s.beasts, big.size(), nowSec() - t0);
    render::Scene sc; sc.cam.ppt = (f32)num("ppt", 24); vec2 at{(f32)s.w.w / 2, (f32)s.w.h / 2}; if (!a.count("x") && !big.empty()) { const City& c = s.C[(size_t)big[tmin<size_t>((size_t)num("city", 0), big.size() - 1)]]; at = {(f32)c.cx, (f32)c.cy}; logf("街: %s Lv%d 人%d", c.name.c_str(), c.level, c.pop); }
    if (a.count("list")) { for (const auto& d : powers()) std::printf("%d:%s ", (int)d.tab, d.name.c_str()); std::printf("\n"); return 0; }
    if (a.count("crowd")) { int best = 0; for (i32 i : s.outside()) { const Person& p = s.P[(size_t)i]; int n = 0; for (i32 k : s.outside()) n += dist2(s.P[(size_t)k].pos, p.pos) < 16; if (n > best) { best = n; at = p.pos; } } logf("人が集まる所: %d人", best); }   // 外にいる人が一番多い所
    at = {(f32)num("x", at.x) + (f32)num("dx", 0), (f32)num("y", at.y) + (f32)num("dy", 0)}; sc.cam.pos = {at.x, at.y + s.w.z((int)at.x, (int)at.y)};
    if (a.count("day")) { const f32 want = (f32)num("day", .5); while (std::fabs(s.dayF() - want) > .005f) { s.step(); s.fx.clear(); } }
    if (a.count("moy")) { while (s.moy() != (int)num("moy", 0)) { s.step(); s.fx.clear(); } if (a.count("day")) while (std::fabs(s.dayF() - (f32)num("day", .5)) > .005f) { s.step(); s.fx.clear(); } }

    view::Feeder feed; view::Viewer view; feed.attach(&s); r.newMap(s.w.w, s.w.h); view.reset(s.w.w, s.w.h); r.setPalette([] { static u32 q[256]; for (int i = 0; i < 256; i++) q[i] = Color(PALETTE[i]).packed(); return q; }());
    view::Look look; look.sky = (int)num("sky", 0); look.border = (f32)num("border", .8); look.fill = (f32)num("fill", .10); const vec2 scr{(f32)W, (f32)H}; const int speed = (int)num("speed", 1); f64 clock = 100, cost[3] = {}; int frames = 0;
    auto give = [&] {                          // 変わった区切りを作り直して、描画へ渡す
        view::ViewReq q = view::Viewer::request(sc.cam, scr, s.w.cw, s.w.ch, s.topLevel); for (i32 c : q.shown) if (!r.resident(c % s.w.cw, c / s.w.cw)) q.need.push_back(c); view::Fresh f; const f64 t = nowSec(); feed.fresh(q, f, 100000, 64); cost[0] += nowSec() - t;
        for (auto& c : f.tiles) { r.upload(c); view.take(c); } for (auto& c : f.statics) { r.upload(c.s); view.take(c); } if (f.owner) r.uploadOwner(*f.owner); sc.chunks.clear(); for (i32 c : q.shown) sc.chunks.push_back({c % s.w.cw, c / s.w.cw}); return q;
    };
    for (int g = 0; g < 4; g++) give();
    if (a.count("power")) {                    // 神の力を 1 つ使う: --power=名前 --b --c --r
        const auto& L = powers(); int k = -1; for (size_t i = 0; i < L.size(); i++) if (L[i].name == a["power"]) k = (int)i; if (k < 0) { logf("そんな力はありません: %s", a["power"].c_str()); return 1; }
        const PowerDef& d = L[(size_t)k]; Cmd c; c.op = OP_POWER; c.a = d.kind; c.b = (i32)num("b", d.arg); c.c = (i32)num("c", 2); c.x = at.x + (f32)num("px", 0); c.y = at.y + (f32)num("py", 0); c.r = (f32)num("r", d.r > 0 ? d.r : 4); c.x2 = at.x + 20; c.y2 = at.y; s.push(c);
    }
    render::Draw2D ui; r.loadIcons(ui); ui.begin((f32)W, (f32)H); const int ticks = (int)num("ticks", 12), per = tmax(1, 6 / speed), every = (int)num("every", 0); std::vector<u8> px(4), none; int shot = 0;
    auto show = [&](std::vector<u8>& to) { const f64 t = nowSec(); r.drawOffscreen(sc, ui, W, H, to); cost[2] += nowSec() - t; };
    for (int k = 0; k < ticks; k++) {
        s.step(); auto q = give(); auto o = std::make_shared<view::Snap>(); feed.snap(q, *o); o->due = clock; o->dt = .1f / (f32)speed; o->speed = speed; view.push(o);
        if (o->slow) for (auto& n : o->slow->nations) r.setTeam(n.id + 1, Color(n.c0).packed(), Color(n.c1).packed());
        for (int g = 0; g < per; g++) { clock += o->dt / (f32)per; const f64 t = nowSec(); view.frame(clock, o->dt / (f32)per, scr, look, sc); cost[1] += nowSec() - t; frames++; }
        if (every && (k + 1) % every == 0) { show(px); writePng(fmt("%s_%02d.png", a["shot"].c_str(), shot++), px, W, H); }
    }
    for (const auto& p : view.pops) { const vec2 q = view::Viewer::pixel(sc.cam, scr, view.lift(p.at, p.z + p.t * .5f)); ui.icon(p.icon, {q.x - p.px, q.y - p.px, p.px * 2, p.px * 2}); }
    for (const auto& p : view.marks) { const vec2 q = view::Viewer::pixel(sc.cam, scr, view.lift(p.at, p.z)); if (p.frac < 0) ui.icon(p.icon, {q.x - 12, q.y - 12, 24, 24}); else { ui.rect({q.x - 14, q.y - 3, 28, 5}, Color(0, 0, 0, 160), 2); ui.rect({q.x - 13, q.y - 2, 26 * p.frac, 3}, Color(p.col), 1); } }
    if (!every) { show(none); show(px); writePng(a["shot"], px, W, H); }
    const view::Snap& o = *view.now(); logf("写し: 人%zu 動物%zu 災い%zu 火%zu | 絵%zu 粒%zu 灯り%zu | 区切り%.1fms 場面%.2fms 描画%.0fms", o.men.size(), o.beastV.size(), o.perils.size(), o.flames.size(), sc.units.size(), sc.parts.size(), sc.lights.size(), cost[0] * 1000 / tmax(1, ticks), cost[1] * 1000 / tmax(1, frames), cost[2] * 1000);
    return 0;
}

int main(int argc, char** argv) {
    Args a; for (int i = 1; i < argc; i++) { std::string s = argv[i]; if (s.rfind("--", 0) == 0) { auto e = s.find('='); a[s.substr(2, e == std::string::npos ? e : e - 2)] = e == std::string::npos ? "1" : s.substr(e + 1); } }
    auto num = [&](const char* k, f64 d) { return a.count(k) ? atof(a[k].c_str()) : d; };
    u32 W = 720, H = 1560; if (a.count("size")) sscanf(a["size"].c_str(), "%ux%u", &W, &H);
    render::Renderer r; std::string err; if (!r.init(true, a.count("validate") > 0, nullptr, mapFile, {}, err)) fatal("%s", err.c_str());
    render::Settings st = render::Settings::preset((int)num("quality", 1)); st.scale = (f32)num("scale", 1); r.apply(st); logf("gpu: %s", r.device().caps.name.c_str());
    f64 t0 = nowSec(); while (r.loading()) r.pumpLoading(); logf("load: %.2fs", nowSec() - t0);
    if (a.count("load") || a.count("years") || a.count("lv") || a.count("power")) { const int code = live(a, r, W, H); r.shutdown(); return code; }

    JobSystem js(3, "job"); World w; GenParams gp; gp.size = (int)num("map", 384); gp.tmpl = (int)num("tmpl", 0); gp.seed = (u64)num("seed", 1);
    t0 = nowSec(); w.generate(gp, js, [](f32, const char*) {}); logf("generate %dx%d: %.2fs", w.w, w.h, nowSec() - t0); r.newMap(w.w, w.h);
    std::vector<render::ChunkTiles> ct((size_t)(w.cw * w.ch)); t0 = nowSec();
    js.parallelFor(w.cw * w.ch, 4, [&](int b, int e, int) { for (int i = b; i < e; i++) view::buildTiles(w, i % w.cw, i / w.cw, ct[(size_t)i]); });
    logf("tiles: %.3fs", nowSec() - t0); for (auto& c : ct) r.upload(c);
    render::Scene sc; render::Draw2D ui; r.loadIcons(ui); ui.begin((f32)W, (f32)H);
    sc.cam.pos = {(f32)num("x", w.w / 2), (f32)num("y", w.h / 2)}; sc.cam.ppt = (f32)num("ppt", 24); sc.env = render::makeEnv((f32)num("day", .42), (f32)num("season", 1)); sc.time = num("time", 10);
    const view::ViewReq q = view::Viewer::request(sc.cam, {(f32)W, (f32)H}, w.cw, w.ch, 1); int n = 0;
    for (i32 c : q.shown) { render::ChunkStatics s; s.cx = c % w.cw; s.cy = c / w.cw; view::buildNature(w, s.cx, s.cy, s.inst); n += (int)s.inst.size(); r.upload(s); sc.chunks.push_back({s.cx, s.cy}); }
    logf("statics: %d in %zu chunks", n, sc.chunks.size());
    std::vector<u8> px(4); int frames = (int)num("frames", 1);
    for (int i = 0; i < frames; i++) { t0 = nowSec(); std::vector<u8> none; r.drawOffscreen(sc, ui, W, H, i + 1 == frames ? px : none); logf("frame %d: %.1f ms", i, (nowSec() - t0) * 1000); sc.time += 1. / 60; }
    if (a.count("shot")) writePng(a["shot"], px, W, H);
    r.shutdown();
    return 0;
}
