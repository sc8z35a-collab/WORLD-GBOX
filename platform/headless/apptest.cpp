// アプリ全体を、台本の指の動きで動かして写す。画面もスマホも要らない。
//
//   gbox_play --app --do="台本" [--dir=置き場] [--out=写真の置き場] [--size=698x1512] [--dp=1.5]
//             [--import=計算だけのセーブ.sav] [--wav=音.wav] [--window] [--validate] [--trace]
//
// 台本の言葉は tools/kit/play.py の APP_HELP に書いてある。ここに足したら、あちらにも足すこと。
// 台本の通りにできなかった (知らない力・写真が撮れない・待っても終わらない) ときは、終わりの番号が 1 になる。
#include <ctime>
#include <functional>
#include <memory>

#include "engine/core/bytes.h"
#include "game/app/app.h"
#include "platform/headless/play.h"

namespace gb::check {
namespace {

constexpr f64 PATIENCE = 200;  // 世界作りや絵の読みこみを待つ、一番長い時間 (秒)

// 画面の内側の、切り欠きや操作の帯をよけた四角。縦と横で場所が変わる
render::Rect safeArea(u32 w, u32 h, f32 dp) {
    if (h > w) return {0, 34 * dp, (f32)w, (f32)h - 58 * dp};
    return {34 * dp, 8 * dp, (f32)w - 58 * dp, (f32)h - 24 * dp};
}

// 計算だけのプログラム (gbox_sim) が書いた世界を、手動セーブの 1 番に置く
bool import(const std::string& from, const std::string& dir) {
    JobSystem js(3, "job");
    sim::Sim s;
    const std::vector<u8> raw = readAll(from);
    ByteReader r(raw);
    if (raw.empty() || !s.load(r, js)) {
        logf("× 取りこめません: %s", from.c_str());
        return false;
    }
    app::SaveInfo i;
    i.path = app::slotPath(dir, app::SK_MANUAL, 1);
    i.name = s.worldName.empty() ? "見本" : s.worldName;
    i.tick = s.tick;
    i.when = (i64)std::time(nullptr);
    i.pop = s.pop;
    i.level = s.topLevel;
    i.size = s.w.w;
    for (const auto& c : s.C) i.cities += c.alive;
    for (const auto& n : s.N) i.nations += n.alive;
    app::Host::miniMap(s, app::THUMB, i.thumb);
    std::string err;
    if (app::writeSave(i, raw, err)) return true;
    logf("× %s", err.c_str());
    return false;
}

// 鳴った音を、時計に合わせて取り出し、最後に WAV にする
class Recorder {
public:
    explicit Recorder(audio::Mixer& m) : mix_(m), t0_(nowSec()) {}
    void pull() {
        i64 need = (i64)((nowSec() - t0_) * audio::RATE) - (i64)pcm_.size() / 2;
        for (; need > 0; need -= CHUNK) {
            const int n = (int)tmin<i64>(need, CHUNK);
            mix_.render(block_, n);
            for (int i = 0; i < n * 2; i++) pcm_.push_back((i16)std::lrint(clamp(block_[i], -1.f, 1.f) * 32767));
        }
    }
    void write(const std::string& path) const {
        FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) return;
        const u32 bytes = (u32)pcm_.size() * 2;
        const u32 head[11] = {
            0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x00020001, (u32)audio::RATE, (u32)audio::RATE * 4, 0x00100004, 0x61746164, bytes};
        std::fwrite(head, 4, 11, f);
        std::fwrite(pcm_.data(), 2, pcm_.size(), f);
        std::fclose(f);
        logf("音 %.1f 秒を書いた (声 %d)", (f64)pcm_.size() / 2 / audio::RATE, mix_.voices());
    }

private:
    static constexpr int CHUNK = 960;
    audio::Mixer& mix_;
    f64 t0_;
    f32 block_[CHUNK * 2];
    std::vector<i16> pcm_;
};

class Tour {
public:
    explicit Tour(const Args& a)
        : args_(a), dir_(a.text("dir", "/tmp/gbox_app")), out_(a.text("out", dir_)), dp_((f32)a.num("dp", 1.5)), window_(a.has("window")) {
        a.size(w_, h_);
        ::mkdir(dir_.c_str(), 0755);
    }

    int run() {
        if (!openRenderer()) return 1;
        if (args_.has("import") && !import(args_.text("import"), dir_)) return 1;
        app::Platform p;
        p.dir = dir_;
        p.ask = [](const std::string& title, const std::string& text, int) { logf("文字の窓: %s [%s]", title.c_str(), text.c_str()); };
        p.share = [](const std::string& path, const std::string& name) { logf("書き出す: %s %s", path.c_str(), name.c_str()); };
        p.phone = [](app::Phone) {};
        p.bring = [] {};
        game_.init(std::move(p), 2);
        game_.attach(*gpu_);
        game_.resize((f32)w_, (f32)h_, dp_, safeArea(w_, h_, dp_));
        if (args_.has("wav")) sound_ = std::make_unique<Recorder>(game_.sound().mix);

        last_ = nowSec();
        std::stringstream script(args_.text("do"));
        for (std::string line; std::getline(script, line, ';');)
            if (!step(line)) return finish(), 1;
        finish();
        return bad_ ? 1 : 0;
    }

private:
    // ------------------------------------------------------------ 台本の言葉
    bool step(const std::string& line) {
        std::stringstream in(line);
        std::string op;
        if (!(in >> op)) return true;
        auto num = [&](f32 otherwise = 0) {
            f32 v;
            return in >> v ? v : otherwise;
        };
        auto rest = [&] {
            std::string s;
            std::getline(in >> std::ws, s);
            return s;
        };
        // 待つ
        if (op == "wait") return wait(num()), true;
        if (op == "sleep") return usleep((useconds_t)(num() * 1e6f)), last_ = nowSec(), true;
        if (op == "ready") return must(waitUntil([&] { return gpu_->ready() && game_.settled(); }), "題名の用意ができない");
        if (op == "until") return must(waitUntil([&] { return gpu_->ready() && game_.playing() && game_.settled(); }), "遊べる状態にならない");
        // 指
        if (op == "tap") return tap(num(), num(), 0, .35f), true;
        if (op == "long") return tap(num(), num(), .7f, .3f), true;
        if (op == "drag") {
            const vec2 a = at(num(), num()), b = at(num(), num());
            return drag(a, b, num(.3f)), true;
        }
        if (op == "pinch") {
            const f32 x = num(), y = num(), from = num(), to = num();
            return pinch(x, y, from, to), true;
        }
        if (op == "back") return logf("戻る: %d", game_.back()), wait(.4f), true;
        if (op == "answer") return typed_ = true, game_.answer(true, rest()), wait(.4f), true;
        // 画面と世界
        if (op == "page") return page(in), true;
        if (op == "power") {
            const std::string name = rest();
            if (!game_.pick(name)) return must(false, "知らない力: " + name);
            return wait(.4f), true;
        }
        if (op == "cam") {
            const f32 x = num(), y = num();
            game_.camera().pos = {x, y};
            game_.camera().ppt = num(24) * dp_;
            return wait(.3f), true;
        }
        if (op == "speed") return game_.host().speed((int)num(1)), true;
        if (op == "load") {
            game_.openSave(app::slotPath(dir_, app::SK_MANUAL, 1));
            wait(.2f);
            return must(waitUntil([&] { return gpu_->ready() && game_.playing() && game_.settled(); }), "セーブを開けない");
        }
        // アプリの出入りと、画面の変わり目
        if (op == "pause") return game_.pause(), true;
        if (op == "resume") return game_.resume(), last_ = nowSec(), true;
        if (op == "close") return closeRenderer(), true;
        if (op == "open") {
            const f64 t0 = nowSec();
            if (!openRenderer()) return false;
            game_.attach(*gpu_);
            last_ = nowSec();
            const bool ok = waitUntil([&] { return gpu_->ready() && game_.settled(); });
            logf("描画を作り直した: %.2f 秒", nowSec() - t0);
            return must(ok, "描画を作り直せない");
        }
        if (op == "gone") return window_ ? dropWindow() : void(), true;
        if (op == "again") return window_ ? takeWindow() : void(), true;
        if (op == "turn") {
            std::swap(w_, h_);
            game_.resize((f32)w_, (f32)h_, dp_, safeArea(w_, h_, dp_));
            if (window_) gpu_->setWindow(w_, h_);
            return true;
        }
        // 残す
        if (op == "shot") return shot(rest());
        if (op == "stat") return stat(), true;
        return must(false, "知らない言葉: " + op);
    }

    bool must(bool ok, const std::string& what) {
        if (!ok) logf("× 台本の通りにできません: %s", what.c_str()), bad_++;
        return ok;
    }

    // ------------------------------------------------------------ 指
    vec2 at(f32 x, f32 y) { return vec2{x, y} * (dp_ * game_.config().ui); }
    void tap(f32 x, f32 y, f32 hold, f32 after) {
        const vec2 p = at(x, y);
        game_.down(1, p);
        wait(hold);
        game_.up(1, p);
        frame();
        wait(after);
    }
    void drag(vec2 a, vec2 b, f32 seconds) {
        game_.down(1, a);
        const f64 t0 = nowSec();
        for (f32 k = 0; k < 1;) {
            k = sat((f32)(nowSec() - t0) / tmax(seconds, .01f));
            game_.move(1, a + (b - a) * k);
            frame();
        }
        game_.up(1, b);
        wait(.5f);
    }
    void pinch(f32 x, f32 y, f32 from, f32 to) {
        auto left = [&](f32 wide) { return at(x - wide / 2, y); };
        auto right = [&](f32 wide) { return at(x + wide / 2, y); };
        game_.down(1, left(from));
        game_.down(2, right(from));
        frame();
        for (int i = 1; i <= 20; i++) {
            const f32 wide = from + (to - from) * (f32)i / 20;
            game_.move(1, left(wide));
            game_.move(2, right(wide));
            frame();
        }
        game_.up(1, left(to));
        game_.up(2, right(to));
        wait(.3f);
    }
    void page(std::stringstream& in) {
        ui::PageReq q;
        int kind = 0;
        in >> kind >> q.a >> q.b >> q.c >> q.tab;
        q.kind = (u8)kind;
        if (q.a < 0) q.a = (i32)game_.firstUid();  // -1 = 画面の真ん中の人
        game_.open(q);
        wait(.8f);
    }

    // ------------------------------------------------------------ 1 コマ
    // 指と部品は 1 秒 60 回で動かし、絵は CPU で描くと重いので、たまにだけ作る
    void frame() {
        gpu_ ? gpu_->pumpLoading() : void();
        if (const f64 rest = last_ + 1. / 60 - nowSec(); rest > 0) usleep((useconds_t)(rest * 1e6));
        const f64 t = nowSec();
        game_.frame(t, (f32)(t - last_));
        const f64 cost = nowSec() - t;
        cpu_ += cost;
        worst_ = tmax(worst_, cost);
        last_ = t;
        frames_++;
        for (auto s : game_.sounds) heard_[(int)s]++;
        if (sound_) sound_->pull();
        if (nowSec() - drawn_ > (window_ ? .05 : .3)) draw();
    }
    void wait(f64 seconds) {
        const f64 end = nowSec() + seconds;
        do frame();
        while (nowSec() < end);
    }
    bool waitUntil(const std::function<bool()>& done) {
        for (const f64 end = nowSec() + PATIENCE; nowSec() < end; frame())
            if (done()) return true;
        return false;
    }
    void draw() {
        std::vector<u8> none;
        if (!window_) {
            gpu_->drawOffscreen(game_.scene(), game_.ui(), w_, h_, none);
        } else if (gpu_->hasWindow()) {
            const bool ok = gpu_->draw(game_.scene(), game_.ui());
            shown_ += ok;
            missed_ += !ok;
            if (gpu_->lost()) must(false, "GPU が止まった");
            if (!ok || gpu_->windowChanged()) gpu_->setWindow(w_, h_);
        }
        drawn_ = nowSec();
    }
    bool shot(const std::string& name) {
        frame();
        std::vector<u8> px(4);
        for (const f64 end = nowSec() + PATIENCE; !gpu_->drawOffscreen(game_.scene(), game_.ui(), w_, h_, px) && nowSec() < end;)
            frame();  // 絵の読みこみ中なら待つ
        drawn_ = nowSec();
        return must(writePng(out_ + "/" + name + ".png", px, w_, h_), "写真が撮れない: " + name);
    }

    // ------------------------------------------------------------ 描画と窓
    bool openRenderer() {
        gpu_ = std::make_unique<render::Renderer>();
        std::string err;
        if (!gpu_->init(!window_, args_.has("validate"), [this](VkInstance i) { return makeSurface(i); }, assetFile, {}, err)) {
            logf("× 描画を始められません: %s", err.c_str());
            return false;
        }
        gpu_->trace = args_.has("trace");
        if (window_) gpu_->setWindow(w_, h_);
        return true;
    }
    void closeRenderer() {
        late_ += gpu_->font.made();
        game_.detach();
        gpu_->shutdown();
        gpu_.reset();
    }
    VkSurfaceKHR makeSurface(VkInstance inst) {  // 画面のない窓。本物の窓と同じ道 (スワップチェーン) を通せる
        const VkHeadlessSurfaceCreateInfoEXT ci{VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT};
        surface_ = VK_NULL_HANDLE;
        if (auto make = (PFN_vkCreateHeadlessSurfaceEXT)vkGetInstanceProcAddr(inst, "vkCreateHeadlessSurfaceEXT"))
            make(inst, &ci, nullptr, &surface_);
        return surface_;
    }
    void dropWindow() {
        gpu_->dropWindow();
        vkDestroySurfaceKHR(gpu_->device().inst, surface_, nullptr);
        surface_ = VK_NULL_HANDLE;
        gpu_->setSurface(VK_NULL_HANDLE);
    }
    void takeWindow() {
        gpu_->setSurface(makeSurface(gpu_->device().inst));
        gpu_->setWindow(w_, h_);
    }

    // ------------------------------------------------------------ 数字
    void stat() {
        const app::Status s = game_.host().status();
        logf("世界 %u %dx%d %s | 1回 %.2fms 最大%.1f | %.0f回/秒 | 画面作り 平均%.2fms 最大%.1fms | 部品 %zu", s.world, s.w, s.h, s.name.c_str(),
            s.tickMs, s.tickMax, s.rate, cpu_ * 1000 / tmax(1, frames_), worst_ * 1000, game_.ui().prims.size());
    }
    void finish() {
        const f32 gpuMs = gpu_ ? gpu_->stats.gpuMs : 0;
        game_.quit(20);
        if (gpu_) closeRenderer();
        if (!late_.empty() && !typed_) must(false, "作り置きになく、その場で作った字: " + late_);
        std::string sounds;
        for (auto& [kind, n] : heard_) sounds += fmt(" %d:%d", kind, n);
        logf("%d 枚 ・ 音%s", frames_, sounds.c_str());
        if (window_) logf("窓へ %d 枚 ・ 出せなかった %d 枚 ・ GPU %.1f ミリ秒", shown_, missed_, gpuMs);
        if (sound_) sound_->write(args_.text("wav"));
    }

    const Args& args_;
    std::string dir_, out_;
    f32 dp_;
    bool window_;
    u32 w_ = 698, h_ = 1512;
    std::unique_ptr<render::Renderer> gpu_;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    app::App game_;
    std::unique_ptr<Recorder> sound_;
    f64 last_ = 0, drawn_ = 0, cpu_ = 0, worst_ = 0;
    std::string late_;    // 遊んでいる最中に作った字
    bool typed_ = false;  // 台本で字を打った
    int frames_ = 0, shown_ = 0, missed_ = 0, bad_ = 0;
    std::map<int, int> heard_;
};

}  // namespace

int appTest(const Args& a) { return Tour(a).run(); }

}  // namespace gb::check
