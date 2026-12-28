// 題名・世界作り・セーブ・設定・タイムラプス・案内・確かめの小窓
#include <ctime>
#include <unistd.h>

#include "engine/core/bytes.h"
#include "game/app/app.h"
#include "game/app/pages.h"
#include "game/art/avg_colors.h"

namespace gb::app {
using namespace sim;
using namespace ui::th;
using render::Align;
using render::Draw2D;
using render::Rect;
using render::Sym;
using ui::Btn;
using ui::key;
namespace {
// 小さな絵の置き場 (1024 x 1024) の割りふり
constexpr int PRE = 192, PRE_X = 0, PRE_Y = 300, LAP_X = 200, LAP_Y = 300;
vec4 thumbAt(int i) {
    const f32 x = (f32)(i % 10 * THUMB), y = (f32)(i / 10 * THUMB);
    return {x + .5f, y + .5f, x + THUMB - .5f, y + THUMB - .5f};
}

struct Form {  // 選ぶ物を上から順に積む
    ui::Kit& k;
    f32 x, w, y;
    f32 u(f32 v) const { return k.u(v); }
    void head(const char* ic, const std::string& t, const std::string& val = "") {
        y += u(10);
        f32 tx = x;
        if (*ic) {
            k.icon(ic, {x, y, u(20), u(20)});
            tx += u(27);
        }
        const f32 tw = k.text({tx, y + u(3)}, t, 14, Color(255, 228, 164));
        if (!val.empty()) k.text({x + w, y + u(4)}, val, 12, SUB, Align::Right, w - tw - u(40));
        y += u(30);
    }
    void note(const std::string& t, Color c = FAINT) { y += k.wrap({x, y}, t, 12, w, c) + u(8); }
    bool toggle(u32 id, const char* t, const char* n, bool& v) {
        const f32 nh = *n ? k.wrap({}, n, 11.5f, w - u(66), FAINT, 3, false) : 0, h = u(38) + nh;
        k.text({x, y + u(nh > 0 ? 9 : 11.5f)}, t, 13.5f, INK, Align::Left, w - u(62));
        if (nh > 0) k.wrap({x, y + u(29)}, n, 11.5f, w - u(66), FAINT, 3);
        const bool c = k.toggle(id, {x + w - u(48), y + (h - u(26)) * .5f, u(48), u(26)}, v);
        if (c) v = !v;
        y += h;
        return c;
    }
    bool slider(u32 id, const char* t, f32& v, f32 lo, f32 hi, const std::string& val, f32 step = 0, Color c = CYAN) {
        k.text({x, y + u(12)}, t, 13, SUB, Align::Left, u(92));
        const bool r = k.slider(id, {x + u(94), y, w - u(94) - u(76), u(38)}, v, lo, hi, c, step);
        k.text({x + w, y + u(12)}, val, 12.5f, INK, Align::Right, u(72));
        y += u(38);
        return r;
    }
    bool pick(u32 id, const char* t, const char* n, const std::vector<std::string>& names, int& sel) {
        if (*t) {
            k.text({x, y + u(6)}, t, 13.5f, INK);
            y += u(26);
        }
        if (*n) {
            y += k.wrap({x, y}, n, 11.5f, w, FAINT, 3) + u(4);
        }
        const int s = k.segment(id, {x, y, w, u(36)}, names, sel, names.size() > 5 ? 11.f : 12.f);
        y += u(46);
        if (s < 0 || s == sel) return false;
        sel = s;
        return true;
    }
    bool chips(u32 id, const std::vector<std::string>& names, int& sel, const std::vector<std::string>& icons = {}) {
        f32 cx = 0;
        bool ch = false;
        const f32 h = u(33);
        for (size_t i = 0; i < names.size(); i++) {
            const std::string ic = i < icons.size() ? icons[i] : "";
            const f32 cw = tmin(w, k.chipW(names[i], !ic.empty(), 12.5f));
            if (cx > 0 && cx + cw > w) {
                cx = 0;
                y += h + u(6);
            }
            if (k.chip(id + (u32)i * 97u, {x + cx, y, cw, h}, names[i], ic, 0, sel == (int)i, 12.5f)) {
                ch = sel != (int)i;
                sel = (int)i;
            }
            cx += cw + u(6);
        }
        y += h + u(10);
        return ch;
    }
};
std::string when(i64 t) {
    if (t <= 0) return "";
    const std::time_t q = (std::time_t)t;
    std::tm m{};
    localtime_r(&q, &m);
    return fmt("%d/%d %02d:%02d", m.tm_mon + 1, m.tm_mday, m.tm_hour, m.tm_min);
}
std::string span(f64 s) {
    const int m = (int)(s / 60);
    return m >= 60 ? fmt("%d時間%d分", m / 60, m % 60) : fmt("%d分", m);
}
const char* const HINT[] = {"街を押すと、文明が次の段階へ進むまでに、あと何人いるかが分かります。",
    "人を押すと、その人がいま何を考えているかを読めます。", "2 本の指で、いつでも地図を動かしたり大きくしたりできます。",
    "力を長く押すと、説明が出ます。「よく使う」に入れておくと便利です。", "年に 1 回、新聞が出ます。メニューの「新聞」から、昔の号も読めます。",
    "ルールは、遊んでいる途中でいつでも変えられます。", "しばらく触らないでいると、見どころカメラが世界の出来事を映します。",
    "「神の手」では、特性・武器・力・状態を、何個でも授けられます。", "文明が限界を突破すると、その先は道が枝分かれして、終わりなく続きます。",
    "画面を閉じても、世界は進みます。止めたいときは、通知の「停止」を押します。"};
}  // namespace

// ------------------------------------------------------------ 題名
void App::logo(vec2 c, f32 s) {
    auto u = [&](f32 v) { return k_.u(v) * s; };
    Draw2D& d = k_.d;
    {
        const char* W = "WORLD";
        for (int i = 0; i < 5; i++) {
            const char q[2] = {W[i], 0};
            d.text({c.x + u(50) * (f32)(i - 2), c.y - u(156)}, q, u(34), Color(255, 250, 238), Align::Center, 0, Color(14, 22, 50), .95f);
        }
    }
    static const u32 COL[4] = {0x4fae62, 0x3a95d6, 0xeaa534, 0xdc5b62};
    static const char* const L[4] = {"G", "B", "O", "X"};
    const f32 cw = u(76), gap = u(9), x0 = c.x - (cw * 4 + gap * 3) * .5f;
    const int top[4] = {art::sprTree((int)art::Tree::Oak, 1), art::sprHouse(0, 4, 1), art::sprHouse(5, 7, 1), art::sprHouse(1, 12, 1)};
    const f32 th[4] = {56, 46, 64, 104};
    for (int i = 0; i < 4; i++) {  // 4 つのボクセルの上に、文明が育っていく
        const f32 bob = k_.calm ? 0 : std::sin((f32)std::fmod(now_, 1000.) * 1.5f + (f32)i * .9f) * u(2.6f), x = x0 + (f32)i * (cw + gap),
                  y = c.y - cw * .30f + bob;
        const Color base(COL[i]);
        Draw2D::Box b;
        b.radius = u(9);
        b.shadow = u(20);
        d.box({x, y, cw, cw * 1.02f}, Color(6, 9, 22, 150), Color(6, 9, 22, 150), b);
        Draw2D::Box t;
        t.radius = u(8);
        t.border = u(1);
        t.bc = mix(base, Color(255, 255, 255), .75f);
        d.box({x, y - cw * .24f, cw, cw * .42f}, mix(base, Color(255, 255, 255), .52f), mix(base, Color(255, 255, 255), .26f), t);  // 上の面
        k_.art(top[i], {x + cw * .06f, y - cw * .10f - u(th[i]), cw * .88f, u(th[i])}, 0x22222222u, 0, 1);
        Draw2D::Box f;
        f.radius = u(8);
        f.border = u(1.2f);
        f.bc = mix(base, Color(255, 255, 255), .55f);
        d.box({x, y, cw, cw}, mix(base, Color(255, 255, 255), .10f), mix(base, Color(8, 12, 30), .42f), f);
        d.rect({x + u(5), y + cw - u(12), cw - u(10), u(6)}, Color(0, 0, 0, 34), u(3));
        d.text({x + cw * .5f, y + cw * .5f - u(28)}, L[i], u(54), Color(255, 255, 255), Align::Center, 0, mix(base, Color(8, 12, 30), .72f), .9f);
    }
}
void App::title() {
    auto u = [&](f32 v) { return k_.u(v); };
    Draw2D& d = k_.d;
    const Rect sf = k_.safe;
    const f32 W = k_.scr.x, H = k_.scr.y;
    const bool tall = k_.tall(), live = st_.phase == Phase::Ready && st_.world == world_ && world_ && placed_;
    const f32 dim = k_.anim(key("tdim"), live && r_->ready() ? 0.f : 1.f, 2.6f, 1.f);
    d.box({0, 0, W, H}, Color(9, 15, 34).alpha(dim), Color(24, 36, 74).alpha(dim), {});
    d.box({0, 0, W, H * .55f}, Color(6, 9, 24, 205), Color(6, 9, 24, 0), {});
    d.box({0, H * .45f, W, H * .55f}, Color(6, 9, 24, 0), Color(6, 9, 24, 226), {});
    const f32 side = tall ? 0 : sheetH_;
    const f32 s = tall ? clamp(sf.w / u(440), .6f, 1.25f) : clamp((sf.w - side) / u(980), .55f, 1.f);
    const vec2 c = tall ? vec2{sf.x + sf.w * .5f, sf.y + sf.h * .27f} : vec2{sf.x + (sf.w - side) * (side > 1 ? .5f : .30f), sf.y + sf.h * .50f};
    logo(c, s);
    // ボタン
    const f32 bw = tmin(u(330), (sf.w - side) - u(48));
    f32 x = tall ? sf.x + (sf.w - bw) * .5f : sf.x + sf.w * .72f - bw * .5f, y = tall ? sf.y + sf.h * .60f : sf.y + sf.h * .5f - u(122);
    const bool cont = mine_ || resuming_;
    if (tall || side < 1) {
        if (cont) {
            const Rect r{x, y, bw, u(62)};
            if (k_.button(key("t0"), r, "", {}, Btn::Gold)) play();
            const std::string nm = !st_.name.empty() && mine_ ? st_.name : was_.name;
            const i64 yr = view_.now() && mine_ && live ? view_.now()->year : was_.tick / YEAR;
            k_.text({x + bw * .5f, y + u(11)}, "続きから", 18, DARK, Align::Center);
            k_.text({x + bw * .5f, y + u(36)}, nm + fmt(" ・ %lld年", (long long)yr), 12.5f, Color(70, 48, 12), Align::Center, bw - u(24));
            y += u(72);
        }
        auto back = [&](Rect r) {
            k_.glass(r, 13, Color(13, 19, 40, 150), 8);
            return r;
        };
        if (k_.button(key("t1"), cont ? back({x, y, bw, u(50)}) : Rect{x, y, bw, u(50)}, "新しい世界", "world", cont ? Btn::Plain : Btn::Gold, false,
                true, 16)) {
            stack_.clear();
            push({Sheet::New, {}});
            snd(Snd::Open);
        }
        y += u(59);
        const f32 hw = (bw - u(9)) * .5f;
        if (k_.button(key("t2"), back({x, y, hw, u(48)}), "ひらく", "load", Btn::Plain, false, true, 14)) {
            stack_.clear();
            saveMode_ = false;
            push({Sheet::Saves, {}});
            snd(Snd::Open);
        }
        if (k_.button(key("t3"), back({x + hw + u(9), y, hw, u(48)}), "設定", "settings", Btn::Plain, false, true, 14)) {
            stack_.clear();
            push({Sheet::Settings, {}});
            snd(Snd::Open);
        }
    }
    if (!r_->ready() || (r_->loading() && dim > .5f)) {
        const f32 p = r_->loadProgress();
        const Rect b{W * .5f - u(90), H - u(64), u(180), u(5)};
        k_.bar(b, p, GOLD);
        k_.text({W * .5f, b.y - u(20)}, "絵を読みこんでいます", 12, SUB, Align::Center);
    } else
        k_.text({tall ? W * .5f : sf.x + u(20), sf.y + sf.h - u(22)}, "文字: Zen Maru Gothic (SIL OFL 1.1)", 10, FAINT,
            tall ? Align::Center : Align::Left);
    toasts(sf.y + u(10));
    sheets();
}
// 遊び始める。世界がまだなら、できるのを待つ
void App::play() {
    if (mine_ && st_.phase == Phase::Ready && st_.world == world_ && placed_ && tilesGot_ >= st_.w * st_.h / 1024) {
        enter();
        return;
    }
    wantPlay_ = true;
    wantFrom_ = mine_ ? 0 : st_.world;
    if (resuming_) wantFrom_ = 0;
    snd(Snd::Open);
}
// いまの世界を離れる前に、保存しておく
void App::depart() {
    if (mine_ && st_.phase == Phase::Ready) host_.save(SK_AUTO, 0, true);
    if (steer_ || follow_) unfollow();
    wantFrom_ = st_.world;
    wantPlay_ = true;
    mine_ = false;
    resuming_ = false;
    stack_.clear();
}

// ------------------------------------------------------------ できるのを待つ画面
void App::making() {
    const bool busy = wantPlay_ || (scr_ == Scr::Play && (st_.phase == Phase::Making || st_.world != world_));
    const f32 a = k_.anim(key("mk"), busy ? 1.f : 0.f, busy ? 14.f : 5.f);
    if (a < .01f) return;
    auto u = [&](f32 v) { return k_.u(v); };
    const f32 W = k_.scr.x, H = k_.scr.y;
    k_.d.box({0, 0, W, H}, Color(12, 20, 44).alpha(a * .97f), Color(6, 10, 24).alpha(a * .98f), {});
    if (busy) k_.wall({0, 0, W, H});
    if (a < .5f) return;
    const int all = tmax(1, st_.w * st_.h / 1024);
    const f32 p = st_.phase == Phase::Making
        ? st_.progress * .92f
        : (st_.phase == Phase::Ready && st_.world == world_ && world_ != wantFrom_ ? .92f + .08f * sat((f32)tilesGot_ / (f32)all) : .01f),
              v = k_.anim(key("mkp"), p, 8, 0);
    const vec2 c{W * .5f, H * .40f};
    k_.d.arc(c, u(54), u(7), v, GOLD.alpha(a), Color(255, 255, 255, 26));
    k_.text({c.x, c.y - u(17)}, fmt("%d", (int)(v * 100)), 30, INK.alpha(a), Align::Center);
    k_.text({c.x, c.y + u(17)}, "%", 11, SUB.alpha(a), Align::Center);
    k_.text({c.x, c.y + u(74)}, st_.note.empty() ? "世界を広げています" : st_.note, 15, INK.alpha(a), Align::Center, W - u(40));
    const int n = (int)(now_ / 7) % (int)std::size(HINT);
    const f32 w = tmin(W - u(48), u(360)), h = k_.wrap({}, HINT[n], 13, w - u(56), SUB, 4, false);
    const Rect r{c.x - w * .5f, H * .72f, w, h + u(24)};
    k_.card(r, 14, Color(255, 255, 255, 14), EDGE);
    k_.icon("idea", {r.x + u(12), r.y + (r.h - u(28)) * .5f, u(28), u(28)});
    k_.wrap({r.x + u(48), r.y + u(12)}, HINT[n], 13, w - u(56), SUB.alpha(a), 4);
}

// ------------------------------------------------------------ 世界作り
void App::preview() {
    const auto same = [](const GenParams& a, const GenParams& b) {
        return a.size == b.size && a.tmpl == b.tmpl && a.seed == b.seed && a.sea == b.sea && a.mountain == b.mountain && a.river == b.river
            && a.temp == b.temp && a.moist == b.moist && a.magic == b.magic;
    };
    if (preState_ == 2) {
        pre_.join();
        preState_ = 0;
        if ((int)prePix_.size() == PRE * PRE) {
            r_->picture(PRE_X, PRE_Y, PRE, PRE, prePix_.data());
            preShown_ = true;
        }
    }
    static GenParams last;
    if (!same(last, new_.gen)) {
        last = new_.gen;
        preAt_ = now_;
    }
    if (preState_ != 0 || k_.touching() || now_ - preAt_ < .18 || (preAsked_ && same(preFor_, new_.gen))) return;  // 指を離してから作る
    preAsked_ = true;
    preFor_ = new_.gen;
    preState_ = 1;
    GenParams g = new_.gen;
    g.like = g.size;
    g.size = PRE;
    if (pre_.joinable()) pre_.join();
    pre_ = std::thread([this, g] {
        JobSystem js(2, "gbox-pre");
        World w;
        w.generate(g, js, [](f32, const char*) {});
        Host::picture(w, PRE, prePix_);
        preState_ = 2;
    });
}
void App::newWorld(Rect r) {
    auto u = [&](f32 v) { return k_.u(v); };
    preview();
    GenParams& g = new_.gen;
    const f32 foot = u(64);
    const Rect body{r.x, r.y, r.w, r.h - foot};
    const vec2 at = k_.open(key("new"), body);
    Form f{k_, r.x + u(16), r.w - u(32), at.y + u(2)};
    {  // 下見の絵と、名前・種
        const f32 s = u(148);
        const Rect p{f.x, f.y, s, s};
        k_.card(p.inset(-u(2)), 13, Color(0, 0, 0, 90), EDGE);
        if (preShown_) k_.d.pic(p, {PRE_X + .5f, PRE_Y + .5f, PRE_X + PRE - .5f, PRE_Y + PRE - .5f}, u(11), preState_ == 1 ? .6f : 1.f);
        if (preState_ == 1 || !preShown_) {
            const f32 t = (f32)std::fmod(now_, 1.);
            k_.d.arc(p.center(), u(15), u(3), .3f + .4f * std::fabs(t - .5f), CYAN, Color(255, 255, 255, 30));
        }
        const f32 x = f.x + s + u(14), w = f.w - s - u(14);
        k_.text({x, f.y + u(2)}, "世界の名前", 11.5f, SUB);
        if (k_.button(key("nm"), {x, f.y + u(19), w, u(38)}, new_.name.empty() ? "おまかせ" : new_.name, "pencil", Btn::Plain, false, true, 13))
            ask("世界の名前", new_.name, 16, [this](const std::string& q) { new_.name = q; });
        k_.text({x, f.y + u(68)}, "世界の種", 11.5f, SUB);
        if (k_.button(key("sd"), {x, f.y + u(85), w - u(46), u(38)}, fmt("%llu", (unsigned long long)g.seed), {}, Btn::Plain, false, true, 13))
            ask("世界の種 (数字か言葉)", fmt("%llu", (unsigned long long)g.seed), 18, [this](const std::string& q) {
                u64 v = 0;
                bool num = !q.empty();
                for (char c : q) {
                    if (c < '0' || c > '9')
                        num = false;
                    else
                        v = v * 10 + (u64)(c - '0');
                }
                if (!num) {
                    v = 1469598103934665603ull;
                    for (char c : q) v = (v ^ (u8)c) * 1099511628211ull;
                    v %= 1000000000ull;
                }
                new_.gen.seed = v;
            });
        if (k_.button(key("dice"), {x + w - u(40), f.y + u(85), u(40), u(38)}, "", "dice", Btn::Cyan)) {
            g.seed = hash32((u32)g.seed * 7u + (u32)(now_ * 1000)) % 1000000u;
            snd(Snd::Tick);
        }
        k_.text({x, f.y + u(131)}, "同じ種からは、同じ世界ができます", 10.5f, FAINT, Align::Left, w);
        f.y += s + u(6);
    }
    {
        int s = 0;
        std::vector<std::string> n;
        for (int i = 0; i < SIZE_COUNT; i++) {
            n.push_back(SIZES[i].name);
            if (SIZES[i].size == g.size) s = i;
        }
        const int cap = g.size <= 256 ? 1 : (g.size <= 576 ? 3 : 5);
        f.head("map", "広さ", fmt("%d × %d ・ 人口は %d万人まで", g.size, g.size, cap));
        if (f.chips(key("nsz"), n, s)) {
            g.size = SIZES[s].size;
            snd(Snd::Tick);
        }
    }
    {
        std::vector<std::string> n;
        for (int i = 0; i < TEMPLATE_COUNT; i++) n.push_back(TEMPLATES[i].name);
        f.head("terrain_mountain", "地形", TEMPLATES[g.tmpl].note);
        if (f.chips(key("ntm"), n, g.tmpl)) snd(Snd::Tick);
    }
    f.head("terrain_up", "大地のようす");
    auto five = [](f32 v, const char* a, const char* b) {
        return std::string(v < .2f ? a : (v < .4f ? "少し" + std::string(a) : (v < .6f ? "ふつう" : (v < .8f ? "少し" + std::string(b) : b))));
    };
    f.slider(key("g1"), "海", g.sea, 0, 1, five(g.sea, "せまい", "広い"), .05f);
    f.slider(key("g2"), "山", g.mountain, 0, 1, five(g.mountain, "低い", "高い"), .05f);
    f.slider(key("g3"), "川", g.river, 0, 1, five(g.river, "少ない", "多い"), .05f);
    f.slider(key("g4"), "気温", g.temp, 0, 1, five(g.temp, "寒い", "暑い"), .05f);
    f.slider(key("g5"), "しめり気", g.moist, 0, 1, five(g.moist, "乾く", "しめる"), .05f);
    f.slider(key("g6"), "ふしぎ", g.magic, 0, 1, five(g.magic, "少ない", "多い"), .05f);
    {  // 人びと
        static const int LV_FOLK[13] = {0, 300, 840, 2000, 3700, 6400, 9500, 13500, 18000, 22000, 25000, 28000, 31000};
        const int cap = (g.size <= 256 ? 10000 : (g.size <= 576 ? 30000 : 50000)) * 6 / 10;
        f.head("people_all", "人びと");
        f32 v = (f32)g.civs;
        if (f.slider(key("p1"), "国の数", v, 0, 24, g.civs ? fmt("%d か国", g.civs) : "人はいない", 1, GOLD)) g.civs = (int)(v + .5f);
        v = (f32)new_.startLv;
        if (f.slider(key("p2"), "始める文明", v, 1, MAX_LEVEL, fmt("Lv%d", new_.startLv), 1, GOLD)) {
            new_.startLv = (int)(v + .5f);
            if (!peopleSet_) new_.people = tmin(cap, new_.startLv > 1 ? LV_FOLK[new_.startLv] : (new_.pace == Pace::Short ? 3000 : 300));
        }
        k_.text({f.x + u(94), f.y - u(3)}, LEVEL_NAME[new_.startLv], 11.5f, GOLD);
        f.y += u(14);
        v = std::log2(tmax(40.f, (f32)new_.people) / 40.f);
        const f32 hi = std::log2((f32)cap / 40.f);
        if (f.slider(key("p3"), "はじめの人口", v, 0, hi, num(new_.people) + "人", 0, GOLD)) {
            const f32 p = 40.f * std::pow(2.f, v);
            new_.people = (int)(p < 1000 ? std::round(p / 20) * 20 : std::round(p / 200) * 200);
            peopleSet_ = true;
        }
        new_.people = clamp(new_.people, 40, cap);
        f.toggle(key("p4"), "動物と魚", "", g.animals);
    }
    {
        int s = (int)new_.pace;
        static const char* const N[3] = {
            "約 100 年で文明の一番上に届きます。短い時間で見たいとき", "約 300 年で文明の一番上に届きます", "約 1,000 年かけて、ゆっくり育ちます"};
        f.head("clock", "発展の長さ", N[s]);
        if (f.pick(key("npc"), "", "", {PACE_NAME[0], PACE_NAME[1], PACE_NAME[2]}, s)) {
            new_.pace = (Pace)s;
            if (!peopleSet_ && new_.startLv == 1) new_.people = s == 0 ? 3000 : 300;
            snd(Snd::Tick);
        }
    }
    {
        std::vector<std::string> n;
        for (int i = 0; i < 8; i++) n.push_back(RULE_PACK[i].name);
        f.head("laws", "ルール", RULE_PACK[clamp(new_.pack, 0, 7)].note);
        if (f.chips(key("nrl"), n, new_.pack)) snd(Snd::Tick);
        f.note("ルールは、始めた後でも 1 つずつ変えられます。");
    }
    k_.close(f.y - at.y + u(6));
    if (k_.button(key("make"), {r.x + u(16), r.y + r.h - foot + u(6), r.w - u(32), u(50)}, "この世界を作る", "world", Btn::Gold, false, true, 16)) {
        auto go = [this] {
            depart();
            host_.make(new_);
            snd(Snd::Big);
            new_.gen.seed = hash32((u32)new_.gen.seed * 31u + 7u) % 1000000u;
        };
        if (scr_ == Scr::Play)
            confirm("新しい世界を作る", "いまの世界は自動で保存してから、新しい世界へ移ります。", "作る", go);
        else
            go();
    }
}

// ------------------------------------------------------------ セーブ
void App::thumbs() {
    list_ = listSaves(p_.dir);
    listFresh_ = true;
    for (size_t i = 0; i < list_.size() && i < 40; i++)
        if (list_[i].ok && list_[i].thumb.size() == (size_t)(THUMB * THUMB))
            r_->picture((int)(i % 10) * THUMB, (int)(i / 10) * THUMB, THUMB, THUMB, list_[i].thumb.data());
}
void App::saves(Rect r) {
    auto u = [&](f32 v) { return k_.u(v); };
    if (!listFresh_) thumbs();
    static const char* const KN[] = {"手動", "自動", "出かける前", "お守り"};
    std::vector<int> v;
    for (int i = 0; i < (int)list_.size(); i++)
        if (saveMode_ ? list_[(size_t)i].kind == SK_MANUAL : list_[(size_t)i].ok) v.push_back(i);
    if (!saveMode_) std::stable_sort(v.begin(), v.end(), [&](int a, int b) { return list_[(size_t)a].when > list_[(size_t)b].when; });
    const vec2 at = k_.open(key("saves", saveMode_), r);
    f32 y = at.y + u(2);
    const f32 x = r.x + u(14), w = r.w - u(28);
    if (!saveMode_ && p_.bring) {
        if (k_.button(key("bring"), {x, y, w, u(38)}, "ほかの所にあるセーブを取りこむ", "load", Btn::Plain, false, true, 13)) p_.bring();
        y += u(46);
    }
    if (v.empty()) {
        k_.wrap({x, y + u(12)}, "まだセーブがありません。遊んでいる間は 5 分ごとに自動で保存されます。", 13, w, SUB);
        y += u(60);
    }
    for (int i : v) {
        const SaveInfo& s = list_[(size_t)i];
        const std::string tag = s.kind == SK_MANUAL || s.kind == SK_AUTO ? fmt("%s %d", KN[s.kind], s.slot) : KN[s.kind];
        if (!s.ok) {
            const Rect c{x, y, w, u(50)};
            const u32 id = key("sv", i);
            if (k_.tap(id, c)) {
                host_.save(SK_MANUAL, s.slot);
                snd(Snd::Tap);
            }
            k_.card(c, 13, Color(255, 255, 255, k_.held(id) ? 30 : 8), EDGE);
            k_.d.sym(Sym::Plus, {c.x + u(18), c.y + u(16), u(18), u(18)}, SUB);
            k_.mid({c.x + u(48), c.y, w - u(60), c.h}, fmt("空いている所 %d に保存", s.slot), 13.5f, SUB, Align::Left);
            y += u(57);
            continue;
        }
        const f32 h = saveMode_ ? u(88) : u(126);
        const Rect c{x, y, w, h};
        k_.card(c, 14, Color(255, 255, 255, 13), EDGE);
        const f32 t = u(72);
        k_.d.pic({c.x + u(8), c.y + u(8), t, t}, thumbAt(i), u(9));
        const f32 tx = c.x + t + u(20), tw = w - t - u(30);
        const f32 kw = k_.fit(tag, 10.5f) + u(14);
        k_.d.rect({c.x + w - kw - u(8), c.y + u(9), kw, u(18)}, (s.kind == SK_CHARM ? VIO : (s.kind == SK_AWAY ? CYAN : GOLD)).alpha(.22f), u(9));
        k_.mid({c.x + w - kw - u(8), c.y + u(9), kw, u(18)}, tag, 10.5f, INK);
        k_.text({tx, c.y + u(10)}, s.name, 15, INK, Align::Left, tw - kw - u(4));
        k_.text({tx, c.y + u(32)}, fmt("%lld年 ・ %s人 ・ Lv%d", (long long)(s.tick / YEAR), num(s.pop).c_str(), s.level), 12, SUB, Align::Left, tw);
        if (!s.big.empty()) {
            k_.d.rect({tx, c.y + u(53), u(11), u(11)}, Color(s.col), u(3));
            k_.text({tx + u(17), c.y + u(52)}, s.big + fmt(" ほか %dか国", tmax(0, s.nations - 1)), 11.5f, SUB, Align::Left, tw - u(20));
        }
        k_.text({tx, c.y + u(69)}, when(s.when) + fmt(" ・ 遊んだ時間 %s ・ %d四方", span(s.played).c_str(), s.size), 10.5f, FAINT, Align::Left, tw);
        if (saveMode_) {
            const u32 id = key("sv", i);
            if (k_.tap(id, c)) {
                const int sl = s.slot;
                confirm(
                    "上書きして保存", fmt("「%s」(%lld年) を、いまの世界に置きかえます。", s.name.c_str(), (long long)(s.tick / YEAR)), "上書き",
                    [this, sl] { host_.save(SK_MANUAL, sl); }, true);
            }
            if (k_.held(id)) k_.card(c, 14, Color(255, 255, 255, 20));
            y += h + u(8);
            continue;
        }
        const std::string path = s.path, nm = s.name;
        const f32 by = c.y + u(86), bh = u(32), g = u(6);
        const int nb = p_.share ? 4 : 3;
        const f32 bw = (w - u(16) - g * (f32)(nb - 1)) / (f32)nb;
        f32 bx = c.x + u(8);
        auto next = [&] {
            const Rect q{bx, by, bw, bh};
            bx += bw + g;
            return q;
        };
        if (k_.button(key("op", i), next(), "ひらく", {}, Btn::Gold, false, true, 13)) {
            auto go = [this, path] {
                depart();
                host_.load(path);
                snd(Snd::Open);
            };
            if (scr_ == Scr::Play)
                confirm("世界をひらく", fmt("いまの世界は自動で保存してから、「%s」を開きます。", nm.c_str()), "ひらく", go);
            else
                go();
        }
        if (k_.button(key("dup", i), next(), "複製", {}, Btn::Plain, false, true, 12)) {
            int to = 0;
            for (const SaveInfo& q : list_)
                if (q.kind == SK_MANUAL && !q.ok) {
                    to = q.slot;
                    break;
                }
            std::vector<u8> b;
            if (!to)
                toast("空いている所がありません", "trash", C_WARN);
            else if (readFile(path, b) && writeFile(slotPath(p_.dir, SK_MANUAL, to), b.data(), b.size())) {
                toast(fmt("手動 %d に複製しました", to), "save", C_GOOD);
                listFresh_ = false;
                snd(Snd::Save);
            } else
                toast("複製できませんでした", "trash", C_BAD);
        }
        if (p_.share && k_.button(key("shr", i), next(), "書き出す", {}, Btn::Plain, false, true, 12))
            p_.share(path, nm + fmt("_%lld年.gbs", (long long)(s.tick / YEAR)));
        if (k_.button(key("del", i), next(), "消す", {}, Btn::Plain, false, true, 12))
            confirm(
                "セーブを消す", fmt("「%s」(%s) を消します。元には戻せません。", nm.c_str(), tag.c_str()), "消す",
                [this, path] {
                    ::unlink(path.c_str());
                    listFresh_ = false;
                    if (mine_ && st_.phase == Phase::Ready) host_.save(SK_AUTO, 0, true);
                    toast("消しました", "trash");
                },
                true);
        y += h + u(8);
    }
    k_.close(y - at.y + u(12));
}

// ------------------------------------------------------------ 設定
void App::settings(Rect r) {
    auto u = [&](f32 v) { return k_.u(v); };
    if (const int t = k_.segment(key("set"), {r.x + u(14), r.y, r.w - u(28), u(36)}, {"画質", "画面", "音", "遊び"}, setTab_, 13); t >= 0) {
        setTab_ = t;
        snd(Snd::Tick);
    }
    const Rect body{r.x, r.y + u(42), r.w, r.h - u(42)};
    const vec2 at = k_.open(key("setb", setTab_), body);
    Form f{k_, r.x + u(16), r.w - u(32), at.y + u(4)};
    bool ch = false;
    auto& g = cfg_.gfx;
    if (setTab_ == 0) {
        int q = g.quality;
        if (f.pick(key("s0"), "グラフィック",
                "通常と高画質は、同じ絵のまま光や影の細かさを変えます。超高画質は、専用に描いた高解像度の絵に入れかえます。",
                {"通常", "高画質", "超高画質"}, q)) {
            const int fps = g.fps;
            const f32 sc = g.scale;
            g = render::Settings::preset(q);
            g.fps = fps;
            g.scale = sc;
            ch = true;
            snd(Snd::Tick);
        }
        if (r_->loading()) {
            k_.bar({f.x, f.y, f.w, u(5)}, r_->loadProgress(), GOLD);
            f.y += u(12);
        }
        {
            static const int F[4] = {30, 60, 90, 120};
            int s = 3;
            for (int i = 0; i < 4; i++)
                if (F[i] == g.fps) s = i;
            if (f.pick(key("s1"), "1 秒の枚数", "", {"30", "60", "90", "120"}, s)) {
                g.fps = F[s];
                ch = true;
            }
        }
        ch |= f.toggle(key("s2"), "重いときは自動で軽くする", "細かさを少しだけ下げて、なめらかさを保ちます", g.autoScale);
        ch |= f.slider(key("s3"), "細かさ", g.scale, .5f, 1.f, fmt("%d%%", (int)(g.scale * 100 + .5f)), .05f);
        f.head("sun", "光と影");
        ch |= f.toggle(key("s4"), "影", "", g.shadow);
        ch |= f.toggle(key("s5"), "やわらかい影", "", g.soft);
        ch |= f.toggle(key("s6"), "すみの暗がり", "建物や木の足元に、自然な暗さを足します", g.ao);
        ch |= f.toggle(key("s7"), "光のにじみ", "", g.bloom);
        if (g.bloom) ch |= f.slider(key("s8"), "にじみの強さ", g.bloomAmt, 0, .2f, fmt("%d", (int)(g.bloomAmt * 500 + .5f)));
        ch |= f.slider(key("s9"), "影の濃さ", g.shadowK, .3f, 1, fmt("%d%%", (int)(g.shadowK * 100 + .5f)));
        f.head("drop", "水・空・地面");
        ch |= f.toggle(key("sa"), "波ときらめき", "", g.water);
        ch |= f.toggle(key("sb"), "水面にうつる景色", "", g.reflect);
        ch |= f.toggle(key("sc"), "雲の影", "", g.clouds);
        ch |= f.toggle(key("sd"), "つやと反射", "", g.spec);
        ch |= f.toggle(key("se"), "地面のおうとつ", "", g.relief);
        ch |= f.toggle(key("sf"), "草木のゆれ", "", g.sway);
        ch |= f.toggle(key("sg"), "雨や雪", "", g.weather);
        ch |= f.toggle(key("sh"), "ふちのなめらかさ (MSAA)", "", g.msaa);
        f.head("palette", "色");
        ch |= f.toggle(key("si"), "色あいの仕上げ", "", g.grade);
        ch |= f.slider(key("sj"), "明るさ", g.brightness, .7f, 1.4f, fmt("%d%%", (int)(g.brightness * 100 + .5f)));
        ch |= f.slider(key("sk"), "あざやかさ", g.saturation, .5f, 1.5f, fmt("%d%%", (int)(g.saturation * 100 + .5f)));
        ch |= f.slider(key("sl"), "くっきり", g.contrast, .8f, 1.3f, fmt("%d%%", (int)(g.contrast * 100 + .5f)));
        ch |= f.slider(key("sm"), "すみの暗さ", g.vignette, 0, 1, fmt("%d%%", (int)(g.vignette * 100 + .5f)));
        f.head("speed", "動きのようす");
        ch |= f.toggle(key("sn"), "数字を画面に出す", "1 秒の枚数、GPU と計算にかかった時間、熱さなど", cfg_.perf);
        if (p_.copy) {
            if (k_.button(key("so"), {f.x, f.y, f.w, u(38)}, "いまの数字を文にしてコピー", {}, Btn::Plain, false, true, 13)) {
                p_.copy(report());
                toast("コピーしました", "save", C_GOOD);
            }
            f.y += u(48);
        }
    } else if (setTab_ == 1) {
        static f32 ui = 0;
        if (ui == 0 || !k_.touching()) {
            if (ui != 0 && ui != cfg_.ui) {
                const f32 dp = k_.dp / cfg_.ui;
                cfg_.ui = ui;
                k_.dp = dp * ui;
                ch = true;
            }
            ui = cfg_.ui;
        }
        f.slider(key("u0"), "文字の大きさ", ui, .85f, 1.3f, fmt("%d%%", (int)(ui * 100 + .5f)), .05f);  // 指を離したときに変える
        ch |= f.toggle(key("u1"), "点滅とゆれを弱くする", "爆発や雷の光、画面のゆれ、動きをひかえめにします", cfg_.calm);
        ch |= f.pick(key("u2"), "昼と夜", "3 倍速からは、明るさの変化を自動で弱めます", {"ふつう", "いつも昼", "いつも夜景"}, cfg_.sky);
        ch |= f.pick(key("u3"), "火花や煙の量", "", {"少なめ", "ふつう", "多め"}, cfg_.amount);
        f.head("flag", "地図の上の印");
        ch |= f.slider(key("u4"), "国境の線", cfg_.border, 0, 1, fmt("%d%%", (int)(cfg_.border * 100 + .5f)));
        ch |= f.slider(key("u5"), "国の色", cfg_.fill, 0, .6f, fmt("%d%%", (int)(cfg_.fill * 100 + .5f)));
        ch |= f.toggle(key("u6"), "街と国の名札", "", cfg_.tags);
        ch |= f.toggle(key("u7"), "頭の上の印", "気持ち・病気・お気に入りの星・体力", cfg_.moods);
        ch |= f.toggle(key("u8"), "新しい出来事を知らせる", "", cfg_.flash);
    } else if (setTab_ == 2) {
        ch |= f.slider(key("v0"), "全体", cfg_.master, 0, 1, fmt("%d", (int)(cfg_.master * 100 + .5f)));
        ch |= f.slider(key("v1"), "音楽", cfg_.music, 0, 1, fmt("%d", (int)(cfg_.music * 100 + .5f)));
        ch |= f.slider(key("v2"), "効果音", cfg_.sfx, 0, 1, fmt("%d", (int)(cfg_.sfx * 100 + .5f)));
        ch |= f.toggle(key("v3"), "手ごたえ (ふるえ)", "", cfg_.buzz);
        f.note("音は、録音を使わず、すべてその場で作っています。時代や季節、出来事で音楽が変わります。");
    } else {
        f.head("clock", "画面を閉じている間");
        ch |= f.toggle(key("w0"), "世界を進める", "ほかのアプリを使っている間も、世界が進みます。通知の「停止」でいつでも止まります", cfg_.away);
        if (cfg_.away) {
            int s = cfg_.awaySpeed - 1;
            if (f.pick(key("w1"), "", "閉じている間の速さ。1 倍が一番電池にやさしいです", {"×1", "×2", "×3", "×4", "×5"}, s)) {
                cfg_.awaySpeed = s + 1;
                ch = true;
            }
            ch |= f.toggle(key("w2"), "大きな事件を通知に出す", "", cfg_.notify);
            if (k_.button(key("w3"), {f.x, f.y, f.w, u(38)}, "止められないようにする設定", "battery", Btn::Plain, false, true, 13)) {
                push({Sheet::Guide, {}});
                snd(Snd::Open);
            }
            f.y += u(48);
        }
        f.head("save", "自動セーブ");
        {
            static const int M[4] = {1, 3, 5, 10};
            int s = 2;
            for (int i = 0; i < 4; i++)
                if (M[i] == cfg_.autoMin) s = i;
            if (f.pick(key("w4"), "", "3 つの枠を順番に使います", {"1分", "3分", "5分", "10分"}, s)) {
                cfg_.autoMin = M[s];
                ch = true;
            }
        }
        f.head("camera", "見どころカメラ");
        ch |= f.toggle(key("w5"), "自動で映す", "しばらく触らないと、大きな出来事や街を映します", cfg_.cine);
        if (cfg_.cine) {
            static const int W[4] = {15, 30, 60, 120};
            int s = 1;
            for (int i = 0; i < 4; i++)
                if (W[i] == cfg_.cineWait) s = i;
            if (f.pick(key("w6"), "", "", {"15秒", "30秒", "1分", "2分"}, s)) {
                cfg_.cineWait = W[s];
                ch = true;
            }
        }
        ch |= f.pick(key("w7"), "映す物", "", {"おまかせ", "物語", "街", "戦い", "自然"}, cfg_.cineKind);
    }
    k_.close(f.y - at.y + u(16));
    if (ch) {
        applyConfig();
        snd(Snd::Tick);
    }
}

// ------------------------------------------------------------ 画面を閉じても進めるための案内
void App::guide(Rect r) {
    auto u = [&](f32 v) { return k_.u(v); };
    const vec2 at = k_.open(key("guide"), r);
    Form f{k_, r.x + u(16), r.w - u(32), at.y + u(4)};
    f.note(
        "画面を閉じても、世界はそのまま進みます。スマホが電池を守るためにゲームを止めてしまうことがあるので、次の設定をしておくと安心です。止められても、次に開いたときに最後の所から計算し直して、同じ世界に戻ります。",
        SUB);
    struct Step {
        const char *icon, *t, *n;
        Phone go;
    };
    static const Step S[] = {
        {"battery", "電池を「制限なし」にする", "World GBOX を選び、「バッテリーセーバー」を「制限なし」にします", Phone::Battery},
        {"speed", "自動起動を許可する", "一覧の World GBOX をオンにします", Phone::AutoStart},
        {"laws", "最近のアプリでカギをかける", "最近のアプリの画面で World GBOX を長く押し、カギの印を押します", Phone::Recents},
        {"bell", "通知を許可する", "進んでいる年や人口、「停止」のボタンが出ます", Phone::Notify}};
    for (int i = 0; i < 4; i++) {
        const f32 h = k_.wrap({}, S[i].n, 12, f.w - u(66), SUB, 4, false) + u(44);
        const Rect c{f.x, f.y, f.w, h};
        const u32 id = key("gd", i);
        if (k_.tap(id, c) && p_.phone && S[i].go != Phone::Recents) p_.phone(S[i].go);
        k_.card(c, 13, Color(255, 255, 255, k_.held(id) ? 34 : 13), EDGE);
        k_.icon(S[i].icon, {c.x + u(12), c.y + (h - u(32)) * .5f, u(32), u(32)});
        k_.text({c.x + u(56), c.y + u(11)}, fmt("%d. ", i + 1) + S[i].t, 14, INK, Align::Left, f.w - u(66));
        k_.wrap({c.x + u(56), c.y + u(33)}, S[i].n, 12, f.w - u(66), SUB, 4);
        f.y += h + u(8);
    }
    f.y += u(6);
    if (k_.button(key("gdok"), {f.x, f.y, f.w, u(46)}, "わかった", {}, Btn::Gold, false, true, 15)) {
        cfg_.knowAway = true;
        applyConfig();
        pop();
    }
    f.y += u(56);
    k_.close(f.y - at.y + u(8));
}

// ------------------------------------------------------------ タイムラプス
void App::lapseTo(int i) {
    if (!film_ || film_->frames.empty()) return;
    i = clamp(i, 0, (int)film_->frames.size() - 1);
    if (i == filmAt_) return;
    const size_t N = (size_t)(LAPSE * LAPSE);
    auto flip = [&](int k) {
        std::vector<u8> raw;
        const LapseFrame& f = film_->frames[(size_t)k];
        if (!zunpack(f.z.data(), f.z.size(), raw) || raw.size() < N * 2) return;
        const u16* q = (const u16*)raw.data();
        for (size_t c = 0; c < N; c++) cells_[c] ^= q[c];
    };
    if (filmAt_ < 0) {
        cells_.assign(N, 0);
        flip(0);
        filmAt_ = 0;
    }
    while (filmAt_ < i) flip(++filmAt_);
    while (filmAt_ > i) flip(filmAt_--);
    static u32 land[128];
    if (!land[8]) {
        static const u32 C[8] = {0x1d4a86, 0x4aa3bf, 0x8d8579, 0xe8edf4, 0xe8682e, 0xf4e3bd, 0xcfe7f4, 0};
        for (int k = 0; k < 128; k++) land[k] = k < 8 ? C[k] : (k - 8 < BIOMES ? art::AVG_GROUND[(int)biomeDef((Biome)(k - 8)).low] : 0x888888);
    }
    std::vector<u32> px(N);
    const auto& cols = film_->frames[(size_t)i].cols;
    auto at = [&](int x, int y) { return cells_[(size_t)(clamp(y, 0, LAPSE - 1) * LAPSE + clamp(x, 0, LAPSE - 1))]; };
    for (int y = 0; y < LAPSE; y++)
        for (int x = 0; x < LAPSE; x++) {
            const u16 c = at(x, y);
            const int n = c & 511, k = c >> 9;
            Color q(land[k]);
            if (n && n < (int)cols.size()) {
                const Color nc(cols[(size_t)n]);
                const bool rim = (at(x + 1, y) & 511) != n || (at(x - 1, y) & 511) != n || (at(x, y + 1) & 511) != n || (at(x, y - 1) & 511) != n;
                q = k == 5 ? mix(nc, Color(255, 250, 236), .62f) : mix(q, nc, rim ? .85f : (k < 2 ? .16f : .42f));
            }
            px[(size_t)((LAPSE - 1 - y) * LAPSE + x)] = q.packed() | 0xff000000u;
        }
    r_->picture(LAP_X, LAP_Y, LAPSE, LAPSE, px.data());
}
void App::lapse(Rect r) {
    auto u = [&](f32 v) { return k_.u(v); };
    const f32 x = r.x + u(14), w = r.w - u(28);
    if (!film_) {
        k_.text({r.x + r.w * .5f, r.y + u(40)}, "記録を集めています", 13, SUB, Align::Center);
        return;
    }
    if (film_->frames.empty()) {
        k_.wrap({x, r.y + u(10)}, "まだ記録がありません。1 年に 1 枚ずつ、世界の姿が残ります。", 13, w, SUB);
        return;
    }
    const int n = (int)film_->frames.size();
    if (filmAt_ < 0) lapseTo(0);
    if (filmPlay_ && !k_.touching()) {
        filmT_ += dt_ * filmV_ * 6;
        if (filmT_ > (f32)(n - 1)) {
            filmT_ = (f32)(n - 1);
            filmPlay_ = false;
        }
    }
    lapseTo((int)filmT_);
    const f32 s = tmin(w, r.h - u(150));
    const Rect p{r.x + (r.w - s) * .5f, r.y, s, s};
    k_.card(p.inset(-u(2)), 12, Color(0, 0, 0, 90), EDGE);
    k_.d.pic(p, {LAP_X + .5f, LAP_Y + .5f, LAP_X + LAPSE - .5f, LAP_Y + LAPSE - .5f}, u(10));
    const i64 year = film_->frames[(size_t)filmAt_].year;
    k_.d.text({p.x + u(12), p.y + u(10)}, fmt("%lld年", (long long)year), k_.u(24), INK, Align::Left, 0, Color(8, 12, 26), .7f);
    {
        const Film::Cap* c = nullptr;
        for (const auto& q : film_->caps)
            if (q.year <= year && q.year > year - 4) c = &q;
        if (c) {
            const f32 cw = tmin(s - u(20), k_.fit(c->text, 12.5f) + u(44));
            const Rect b{p.x + (s - cw) * .5f, p.y + s - u(42), cw, u(32)};
            k_.d.rect(b, Color(8, 12, 26, 190), u(12));
            k_.icon(c->icon, {b.x + u(7), b.y + u(6), u(20), u(20)});
            k_.mid({b.x + u(32), b.y, cw - u(40), b.h}, c->text, 12.5f, INK, Align::Left);
        }
    }
    f32 y = p.y + s + u(8);
    if (k_.slider(key("lp"), {x, y, w, u(32)}, filmT_, 0, (f32)tmax(1, n - 1), GOLD, 1)) filmPlay_ = false;
    y += u(38);
    if (k_.button(key("lpp"), {x, y, u(110), u(42)}, filmPlay_ ? "止める" : "再生", {}, Btn::Gold, false, true, 14)) {
        filmPlay_ = !filmPlay_;
        if (filmPlay_ && filmT_ >= (f32)(n - 1)) filmT_ = 0;
        snd(Snd::Tap);
    }
    int v = filmV_ < 1 ? 0 : (filmV_ < 2 ? 1 : (filmV_ < 4 ? 2 : 3));
    if (const int q = k_.segment(key("lpv"), {x + u(120), y, w - u(120), u(42)}, {"ゆっくり", "ふつう", "速い", "とても速い"}, v, 11.5f); q >= 0) {
        static const f32 V[4] = {.5f, 1, 2.5f, 6};
        filmV_ = V[q];
        snd(Snd::Tick);
    }
    y += u(50);
    k_.text({r.x + r.w * .5f, y},
        fmt("%s ・ %lld年から%lld年まで %d枚", film_->name.c_str(), (long long)film_->frames.front().year, (long long)film_->frames.back().year, n),
        11.5f, FAINT, Align::Center, w);
}

// ------------------------------------------------------------ 確かめの小窓
void App::confirmBox() {
    const bool on = !conf_.title.empty();
    static Confirm last;
    if (on) last = conf_;
    const f32 a = k_.anim(key("cf"), on ? 1.f : 0.f, 18);
    if (a < .01f) return;
    auto u = [&](f32 v) { return k_.u(v); };
    const f32 W = k_.scr.x, H = k_.scr.y;
    k_.d.rect({0, 0, W, H}, Color(4, 7, 18, (int)(150 * a)));
    if (on) k_.wall({0, 0, W, H});
    const f32 w = tmin(W - u(40), u(360)), th = k_.wrap({}, last.text, 13.5f, w - u(40), SUB, 8, false), h = u(50) + th + u(70);
    const Rect r{(W - w) * .5f, (H - h) * .5f + u(14) * (1 - a), w, h};
    k_.glass(r, 20, Color(24, 32, 60).alpha(.96f * a), 22 * a);
    k_.text({r.x + u(20), r.y + u(18)}, last.title, 17, INK.alpha(a), Align::Left, w - u(40));
    k_.wrap({r.x + u(20), r.y + u(46)}, last.text, 13.5f, w - u(40), SUB.alpha(a), 8);
    if (a < .6f) return;
    const f32 bw = (w - u(48)) * .5f, by = r.y + h - u(58);
    const bool no = k_.button(key("cf0"), {r.x + u(20), by, bw, u(42)}, last.no.empty() ? "やめる" : last.no, {}, Btn::Plain, false, on, 14),
               yes = k_.button(key("cf1"), {r.x + u(28) + bw, by, bw, u(42)}, last.yes, {}, last.danger ? Btn::Red : Btn::Gold, false, on, 14);
    if (no) {
        conf_ = {};
        snd(Snd::Close);
    } else if (yes) {
        auto f = std::move(conf_.f);
        conf_ = {};
        if (f) f();
    }
}

}  // namespace gb::app
