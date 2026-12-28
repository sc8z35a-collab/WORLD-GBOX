// 画面なしの検証用プログラム: 世界を作るか読みこみ、時間を進めながら描いて、写真にする。ふだんは tools/gbox shot から使う
//   gbox_headless --map=384 --shot=a.png                          作りたての土地だけ
//   gbox_headless --load=x.sav --city=0 --day=.9 --shot=a.png     保存した世界の、人の多い街 (0 = 一番) を写す
//   gbox_headless --years=60 --lv=4 --people=3000 --power=竜巻 --shot=a.png
// 引数
//   世界    --load=セーブ か --map 広さ --tmpl 地形 --seed 種 --civs 国 --lv 文明 --people 人 --pace 発展の長さ --animals=0 --years 進める年
//   場所    --city 何番目の街 か --x --y、--dx --dy ずらす、--crowd 人の多い所、--ppt 1 マスの画素
//   時      --day 0..1 (0 真夜中 .5 正午)、--moy 月 0..11、--sky 0 時刻どおり 1 いつも昼 2 いつも夜景
//   力      --power=名前 --b --c --r --px --py、--list 力の名前を全部出す
//   写し方  --size=幅x高さ --quality 0..2 --scale --ticks 進める回数 --every 何回ごとに写すか --speed --border --fill --validate
#include "engine/core/bytes.h"
#include "game/render/renderer.h"
#include "game/sim/data.h"
#include "game/sim/powers.h"
#include "game/view/chunks.h"
#include "game/view/view.h"
#include "platform/headless/common.h"

namespace gb::check {
namespace {

GenParams wanted(const Args& a, int size, int seed) {
    GenParams g;
    g.size = (int)a.num("map", size);
    g.tmpl = (int)a.num("tmpl", 0);
    g.seed = (u64)a.num("seed", seed);
    return g;
}

// 計算と描画をつないで動かす。アプリと同じ部品 (Feeder と Viewer) を、1 本の流れで順番に呼ぶ
class Live {
public:
    Live(const Args& a, render::Renderer& r, u32 w, u32 h) : a_(a), r_(r), w_(w), h_(h), scr_{(f32)w, (f32)h} {}

    int run() {
        if (a_.has("list")) {
            for (const auto& d : sim::powers()) std::printf("%d:%s ", (int)d.tab, d.name.c_str());
            std::printf("\n");
            return 0;
        }
        if (!makeWorld()) return 1;
        place();
        setTime();
        connect();
        if (a_.has("power") && !usePower()) return 1;
        return film();
    }

private:
    bool makeWorld() {
        const f64 t0 = nowSec();
        if (a_.has("load")) {
            const std::vector<u8> raw = readAll(a_.text("load"));
            ByteReader r(raw);
            if (raw.empty() || !s_.load(r, js_)) {
                logf("× 読めません: %s", a_.text("load").c_str());
                return false;
            }
        } else {
            GenParams g = wanted(a_, 256, 7);
            g.civs = (int)a_.num("civs", 7);
            g.animals = a_.num("animals", 1) != 0;
            s_.create(g, js_, {}, (sim::Pace)(int)a_.num("pace", 1), (int)a_.num("lv", 1), (int)a_.num("people", 300));
        }
        for (i64 k = (i64)(a_.num("years", 0) * sim::YEAR); k > 0; k--) step();
        for (size_t c = 0; c < s_.C.size(); c++)
            if (s_.C[c].alive) big_.push_back((int)c);
        std::sort(big_.begin(), big_.end(), [&](int x, int y) { return s_.C[(size_t)x].pop > s_.C[(size_t)y].pop; });
        logf("世界: %lld年 人%d 動物%d 街%zu (%.1fs)", (long long)s_.year(), s_.pop, s_.beasts, big_.size(), nowSec() - t0);
        return true;
    }
    void step() {
        s_.step();
        s_.fx.clear();
        s_.tell.clear();
    }

    void place() {
        at_ = {(f32)s_.w.w / 2, (f32)s_.w.h / 2};
        if (!a_.has("x") && !big_.empty()) {
            const sim::City& c = s_.C[(size_t)big_[tmin<size_t>((size_t)a_.num("city", 0), big_.size() - 1)]];
            at_ = {(f32)c.cx, (f32)c.cy};
            logf("街: %s Lv%d 人%d", c.name.c_str(), c.level, c.pop);
        }
        if (a_.has("crowd")) {  // 外にいる人が一番多い所
            int best = 0;
            for (i32 i : s_.outside()) {
                const sim::Person& p = s_.P[(size_t)i];
                int n = 0;
                for (i32 k : s_.outside()) n += dist2(s_.P[(size_t)k].pos, p.pos) < 16;
                if (n > best) best = n, at_ = p.pos;
            }
            logf("人が集まる所: %d人", best);
        }
        at_ = {(f32)a_.num("x", at_.x) + (f32)a_.num("dx", 0), (f32)a_.num("y", at_.y) + (f32)a_.num("dy", 0)};
        sc_.cam.ppt = (f32)a_.num("ppt", 24);
        sc_.cam.pos = {at_.x, at_.y + s_.w.z((int)at_.x, (int)at_.y)};
    }

    void setTime() {  // 望みの月と時刻になるまで進める
        while (a_.has("moy") && s_.moy() != (int)a_.num("moy", 0)) step();
        while (a_.has("day") && std::fabs(s_.dayF() - (f32)a_.num("day", .5)) > .005f) step();
    }

    void connect() {
        feed_.attach(&s_);
        r_.newMap(s_.w.w, s_.w.h);
        view_.reset(s_.w.w, s_.w.h);
        u32 colors[256];
        for (int i = 0; i < 256; i++) colors[i] = Color(sim::PALETTE[i]).packed();
        r_.setPalette(colors);
        for (int k = 0; k < 4; k++) give();
        r_.loadIcons(ui_);
        ui_.begin(scr_.x, scr_.y);
    }

    // 変わった区切りを作り直して、描画へ渡す
    view::ViewReq give() {
        view::ViewReq q = view::Viewer::request(sc_.cam, scr_, s_.w.cw, s_.w.ch, s_.topLevel);
        for (i32 c : q.shown)
            if (!r_.resident(c % s_.w.cw, c / s_.w.cw)) q.need.push_back(c);
        view::Fresh f;
        const f64 t = nowSec();
        feed_.fresh(q, f, 100000, 64);
        cost_[0] += nowSec() - t;
        for (auto& c : f.tiles) {
            r_.upload(c);
            view_.take(c);
        }
        for (auto& c : f.statics) {
            r_.upload(c.s);
            view_.take(c);
        }
        if (f.owner) r_.uploadOwner(*f.owner);
        sc_.chunks.clear();
        for (i32 c : q.shown) sc_.chunks.push_back({c % s_.w.cw, c / s_.w.cw});
        return q;
    }

    bool usePower() {
        const auto& all = sim::powers();
        const std::string name = a_.text("power");
        const auto d = std::find_if(all.begin(), all.end(), [&](const sim::PowerDef& p) { return p.name == name; });
        if (d == all.end()) {
            logf("× そんな力はありません: %s (--list で全部出ます)", name.c_str());
            return false;
        }
        sim::Cmd c;
        c.op = sim::OP_POWER;
        c.a = d->kind;
        c.b = (i32)a_.num("b", d->arg);
        c.c = (i32)a_.num("c", 2);
        c.x = at_.x + (f32)a_.num("px", 0);
        c.y = at_.y + (f32)a_.num("py", 0);
        c.r = (f32)a_.num("r", d->r > 0 ? d->r : 4);
        c.x2 = at_.x + 20;
        c.y2 = at_.y;
        s_.push(c);
        return true;
    }

    int film() {
        view::Look look;
        look.sky = (int)a_.num("sky", 0);
        look.border = (f32)a_.num("border", .8);
        look.fill = (f32)a_.num("fill", .10);
        const int speed = (int)a_.num("speed", 1), per = tmax(1, 6 / speed);  // per: 計算 1 回の間に作る場面の数
        const int ticks = (int)a_.num("ticks", 12), every = (int)a_.num("every", 0);
        f64 clock = 100;
        int frames = 0, shots = 0;
        bool good = true;
        for (int k = 0; k < ticks; k++) {
            s_.step();
            const view::ViewReq q = give();
            auto o = std::make_shared<view::Snap>();
            feed_.snap(q, *o);
            o->due = clock;
            o->dt = .1f / (f32)speed;
            o->speed = speed;
            view_.push(o);
            if (o->slow)
                for (auto& n : o->slow->nations) r_.setTeam(n.id + 1, Color(n.c0).packed(), Color(n.c1).packed());
            for (int g = 0; g < per; g++, frames++) {
                clock += o->dt / (f32)per;
                const f64 t = nowSec();
                view_.frame(clock, o->dt / (f32)per, scr_, look, sc_);
                cost_[1] += nowSec() - t;
            }
            if (every && (k + 1) % every == 0) good &= show(fmt("%s_%02d.png", a_.text("shot").c_str(), shots++));
        }
        signs();
        if (!every) good &= show(a_.text("shot", "shot.png"));
        const view::Snap& o = *view_.now();
        logf("写し: 人%zu 動物%zu 災い%zu 火%zu | 絵%zu 粒%zu 灯り%zu | 区切り%.1fms 場面%.2fms 描画%.0fms", o.men.size(), o.beastV.size(),
            o.perils.size(), o.flames.size(), sc_.units.size(), sc_.parts.size(), sc_.lights.size(), cost_[0] * 1000 / tmax(1, ticks),
            cost_[1] * 1000 / tmax(1, frames), cost_[2] * 1000);
        return good ? 0 : 1;
    }
    bool show(const std::string& path) {
        std::vector<u8> px(4), none;
        const f64 t = nowSec();
        r_.drawOffscreen(sc_, ui_, w_, h_, none);  // 1 枚目は、前の 1 枚を使う効果のため
        r_.drawOffscreen(sc_, ui_, w_, h_, px);
        cost_[2] += nowSec() - t;
        return writePng(path, px, w_, h_);
    }
    void signs() {  // 頭の上の印と、仕事の進みぐあい
        for (const auto& p : view_.pops) {
            const vec2 q = view::Viewer::pixel(sc_.cam, scr_, view_.lift(p.at, p.z + p.t * .5f));
            ui_.icon(p.icon, {q.x - p.px, q.y - p.px, p.px * 2, p.px * 2});
        }
        for (const auto& p : view_.marks) {
            const vec2 q = view::Viewer::pixel(sc_.cam, scr_, view_.lift(p.at, p.z));
            if (p.frac < 0) {
                ui_.icon(p.icon, {q.x - 12, q.y - 12, 24, 24});
            } else {
                ui_.rect({q.x - 14, q.y - 3, 28, 5}, Color(0, 0, 0, 160), 2);
                ui_.rect({q.x - 13, q.y - 2, 26 * p.frac, 3}, Color(p.col), 1);
            }
        }
    }

    const Args& a_;
    render::Renderer& r_;
    u32 w_, h_;
    vec2 scr_, at_;
    JobSystem js_{3, "job"};
    sim::Sim s_;
    std::vector<int> big_;  // 街の番号。人の多い順
    view::Feeder feed_;
    view::Viewer view_;
    render::Scene sc_;
    render::Draw2D ui_;
    f64 cost_[3] = {};
};

// 人も街もいない、作りたての土地だけを描く
int landOnly(const Args& a, render::Renderer& r, u32 W, u32 H) {
    JobSystem js(3, "job");
    World w;
    f64 t = nowSec();
    w.generate(wanted(a, 384, 1), js, [](f32, const char*) {});
    logf("土地 %dx%d: %.2f 秒", w.w, w.h, nowSec() - t);
    r.newMap(w.w, w.h);
    std::vector<render::ChunkTiles> tiles((size_t)(w.cw * w.ch));
    js.parallelFor(w.cw * w.ch, 4, [&](int b, int e, int) {
        for (int i = b; i < e; i++) view::buildTiles(w, i % w.cw, i / w.cw, tiles[(size_t)i]);
    });
    for (auto& c : tiles) r.upload(c);

    render::Scene sc;
    render::Draw2D ui;
    r.loadIcons(ui);
    ui.begin((f32)W, (f32)H);
    sc.cam.pos = {(f32)a.num("x", w.w / 2), (f32)a.num("y", w.h / 2)};
    sc.cam.ppt = (f32)a.num("ppt", 24);
    sc.env = render::makeEnv((f32)a.num("day", .42), (f32)a.num("season", 1));
    sc.time = a.num("time", 10);
    for (i32 c : view::Viewer::request(sc.cam, {(f32)W, (f32)H}, w.cw, w.ch, 1).shown) {
        render::ChunkStatics s;
        s.cx = c % w.cw;
        s.cy = c / w.cw;
        view::buildNature(w, s.cx, s.cy, s.inst);
        r.upload(s);
        sc.chunks.push_back({s.cx, s.cy});
    }
    std::vector<u8> px(4), none;
    const int frames = (int)a.num("frames", 1);
    for (int i = 0; i < frames; i++, sc.time += 1. / 60) {
        t = nowSec();
        r.drawOffscreen(sc, ui, W, H, i + 1 == frames ? px : none);
        logf("%d 枚目: %.1f ミリ秒", i, (nowSec() - t) * 1000);
    }
    return writePng(a.text("shot", "shot.png"), px, W, H) ? 0 : 1;
}

int run(const Args& a) {
    if (!sim::loadData(dataFile)) {
        logf("× assets/data を読めません (環境変数 GBOX_DATA)");
        return 1;
    }
    u32 w = 720, h = 1560;
    a.size(w, h);
    render::Renderer r;
    std::string err;
    if (!r.init(true, a.has("validate"), nullptr, assetFile, {}, err)) {
        logf("× 描画を始められません: %s", err.c_str());
        return 1;
    }
    render::Settings st = render::Settings::preset((int)a.num("quality", 1));
    st.scale = (f32)a.num("scale", 1);
    r.apply(st);
    logf("GPU: %s", r.device().caps.name.c_str());
    while (r.loading()) r.pumpLoading();
    const bool folk = a.has("load") || a.has("years") || a.has("lv") || a.has("power") || a.has("list");
    const int code = folk ? Live(a, r, w, h).run() : landOnly(a, r, w, h);
    r.shutdown();
    return code;
}

}  // namespace
}  // namespace gb::check

int main(int argc, char** argv) { return gb::check::run(gb::check::Args(argc, argv)); }
