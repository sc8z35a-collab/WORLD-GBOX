// 画面なしの検証用プログラム: 世界を作り、時間を進め、画像を書き出す
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <map>

#include "game/render/renderer.h"
#include "game/view/chunks.h"
#include "game/world/world.h"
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

int main(int argc, char** argv) {
    std::map<std::string, std::string> a; for (int i = 1; i < argc; i++) { std::string s = argv[i]; if (s.rfind("--", 0) == 0) { auto e = s.find('='); a[s.substr(2, e == std::string::npos ? e : e - 2)] = e == std::string::npos ? "1" : s.substr(e + 1); } }
    auto num = [&](const char* k, f64 d) { return a.count(k) ? atof(a[k].c_str()) : d; };
    JobSystem js(3, "job"); World w; GenParams gp; gp.size = (int)num("map", 384); gp.tmpl = (int)num("tmpl", 0); gp.seed = (u64)num("seed", 1);
    f64 t0 = nowSec(); w.generate(gp, js, [](f32, const char*) {}); logf("generate %dx%d: %.2fs", w.w, w.h, nowSec() - t0);
    u32 W = 720, H = 1560; if (a.count("size")) sscanf(a["size"].c_str(), "%ux%u", &W, &H);
    render::Renderer r; std::string err;
    if (!r.init(true, a.count("validate") > 0, nullptr, mapFile, {}, err)) fatal("%s", err.c_str());
    render::Settings st = render::Settings::preset((int)num("quality", 1)); st.scale = (f32)num("scale", 1); r.apply(st);
    logf("gpu: %s", r.device().caps.name.c_str());
    t0 = nowSec(); while (r.loading()) r.pumpLoading(); logf("load: %.2fs", nowSec() - t0);
    r.newMap(w.w, w.h);
    std::vector<render::ChunkTiles> ct((size_t)(w.cw * w.ch)); t0 = nowSec();
    js.parallelFor(w.cw * w.ch, 4, [&](int b, int e, int) { for (int i = b; i < e; i++) view::buildTiles(w, i % w.cw, i / w.cw, ct[(size_t)i]); });
    logf("tiles: %.3fs", nowSec() - t0); for (auto& c : ct) r.upload(c);
    render::Scene sc; render::Draw2D ui; r.loadIcons(ui); ui.begin((f32)W, (f32)H);
    sc.cam.pos = {(f32)num("x", w.w / 2), (f32)num("y", w.h / 2)}; sc.cam.ppt = (f32)num("ppt", 24); sc.env = render::makeEnv((f32)num("day", .42), (f32)num("season", 1)); sc.time = num("time", 10);
    f32 vw = (f32)W / sc.cam.ppt, vh = (f32)H / sc.cam.ppt; int n = 0;
    for (int cy = (int)std::floor((sc.cam.pos.y - vh / 2 - 6) / 32); cy <= (int)std::floor((sc.cam.pos.y + vh / 2 + 10) / 32); cy++) for (int cx = (int)std::floor((sc.cam.pos.x - vw / 2 - 5) / 32); cx <= (int)std::floor((sc.cam.pos.x + vw / 2 + 5) / 32); cx++) {
        if (cx < 0 || cy < 0 || cx >= w.cw || cy >= w.ch || sc.cam.ppt < 3) continue;
        render::ChunkStatics s; s.cx = cx; s.cy = cy; view::buildNature(w, cx, cy, s.inst); n += (int)s.inst.size(); r.upload(s); sc.chunks.push_back({cx, cy});
    }
    logf("statics: %d in %zu chunks", n, sc.chunks.size());
    std::vector<u8> px(4); int frames = (int)num("frames", 1);
    for (int i = 0; i < frames; i++) { t0 = nowSec(); std::vector<u8> none; r.drawOffscreen(sc, ui, W, H, i + 1 == frames ? px : none); logf("frame %d: %.1f ms", i, (nowSec() - t0) * 1000); sc.time += 1. / 60; }
    if (a.count("shot")) { for (size_t i = 3; i < px.size(); i += 4) px[i] = 255; stbi_write_png(a["shot"].c_str(), (int)W, (int)H, 4, px.data(), (int)W * 4); logf("wrote %s", a["shot"].c_str()); }
    r.shutdown();
    return 0;
}
