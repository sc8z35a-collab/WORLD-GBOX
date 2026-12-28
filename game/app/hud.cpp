// 遊んでいる間の画面: 上の帯・力の棚・名札・知らせ・乗り移り・情報の板・見どころカメラ
#include "game/app/app.h"
#include "game/app/pages.h"

namespace gb::app {
using namespace sim;
using namespace ui::th;
using render::Align;
using render::Draw2D;
using render::Rect;
using render::Sym;
using ui::Btn;
using ui::key;
using view::Viewer;
namespace {
constexpr int FAV = (int)Tab::COUNT;  // 棚の番号: 0..9 = 力の種類, 10 = よく使う
const char* const SEASON_ICON[4] = {"biome_blossom", "sun", "biome_autumn", "snowflake"};
const char* const TAB_ICON[FAV + 1] = {
    "terrain_up", "seed", "people", "beast_1", "beast_64", "bless", "lightning", "bomb_3", "flag", "world", "star"};
struct Jump {
    const char *icon, *text;
    u8 page;
    int to;
};  // to: 0 情報ページ, それ以外は板の種類
f32 ease(f32 x) {
    x = sat(x);
    return 1 - (1 - x) * (1 - x) * (1 - x);
}
bool cross(const Rect& a, const Rect& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }
}  // namespace

void App::hud() {
    if (st_.phase != Phase::Ready || st_.world != world_ || !view_.now()) return;
    tagHits_.clear();
    const f32 on = k_.anim(key("hud"), cine_ ? 0.f : 1.f, 7);
    tags();
    if (on < .5f) {
        subtitle();
        return;
    }
    topBar();
    f32 y = k_.safe.y + k_.u(62);
    capsule(y);
    toasts(y);
    dock();
    pad();
    sheets();
}

// ------------------------------------------------------------ 世界の上に出す物
void App::tags() {
    const view::Snap& s = *view_.now();
    Draw2D& d = k_.d;
    const f32 ppt = cam_.ppt / k_.dp;
    auto px = [&](vec2 at, f32 z) { return Viewer::pixel(cam_, k_.scr, view_.lift(at, z)); };
    const Rect all{-k_.u(60), -k_.u(60), k_.scr.x + k_.u(120), k_.scr.y + k_.u(120)};
    if (cfg_.moods) {
        for (const view::Pop& q : view_.pops) {
            const f32 t = q.t / q.life;
            if (t >= 1) continue;
            const vec2 p = px(q.at, q.z);
            if (!all.has(p)) continue;
            const f32 r = k_.u(q.px) * (.6f + .4f * ease(t * 6)) * .5f, a = sat((1 - t) * 3.2f);
            k_.icon(q.icon, {p.x - r, p.y - k_.u(26) * ease(t) - r * 2, r * 2, r * 2}, Color(q.col).alpha(a));
        }
        for (const view::Mark& q : view_.marks) {
            const vec2 p = px(q.at, q.z);
            if (!all.has(p)) continue;
            if (q.frac >= 0) {
                const f32 w = tmax(k_.u(20), cam_.ppt * .8f);
                k_.bar({p.x - w * .5f, p.y - k_.u(3), w, k_.u(4)}, q.frac, q.frac > .5f ? GREEN : (q.frac > .25f ? GOLD : RED), Color(0, 0, 0, 130));
            } else if (*q.icon) {
                const f32 r = k_.u(8);
                k_.icon(q.icon, {p.x - r, p.y - r * 2, r * 2, r * 2}, Color(q.col));
            }
        }
    }
    std::vector<Rect> used;
    auto room = [&](Rect r) {
        for (const Rect& q : used)
            if (cross(q, r)) return false;
        used.push_back(r);
        return true;
    };
    // 軍の人数
    for (const view::Troop& t : s.troops) {
        if (!t.n || ppt > 26) continue;
        const vec2 p = px(lerp(t.a, t.b, .5f), (f32)t.zb / 16.f + 1.6f);
        if (!all.has(p)) continue;
        const std::string n = std::to_string(t.n);
        const f32 w = k_.fit(n, 10.5f) + k_.u(24), h = k_.u(18);
        const Rect r{p.x - w * .5f, p.y - h, w, h};
        if (!room(r)) continue;
        u32 col = 0x8894ac;
        if (s.slow)
            for (const auto& q : s.slow->nations)
                if (q.id == t.nation) col = q.c0;
        d.rect(r, mix(Color(col), Color(12, 16, 30), .45f).alpha(.9f), h * .5f);
        k_.icon(t.mode ? "found" : "army", {r.x + k_.u(3), r.y + k_.u(2), k_.u(14), k_.u(14)});
        k_.text({r.x + k_.u(18), r.y + k_.u(3)}, n, 10.5f, INK);
        tagHits_.push_back({r, {ui::PG_ARMY, (i32)t.uid, 0, 0, 0, {}}});
    }
    if (!cfg_.tags || !s.slow) return;
    const view::Slow& q = *s.slow;
    // 国の名前: 遠くから見たとき
    if (const f32 a = k_.anim(key("tagN"), ppt < 3.4f ? 1.f : 0.f, 9); a > .02f)
        for (const auto& n : q.nations) {
            if (n.at.x <= 0 || !n.cities) continue;
            const vec2 p = px(n.at, 3);
            if (!all.has(p)) continue;
            const f32 sp = clamp(12.f + std::sqrt((f32)n.cities) * 2.6f, 13.f, 24.f), w = k_.fit(n.name, sp);
            const Rect r{p.x - w * .5f, p.y - k_.u(sp * .5f + 1), w, k_.u(sp + 12)};
            if (!room(r)) continue;
            k_.icon(
                ui::flagIcon(n.c0, n.c1, n.banner), {r.x - k_.u(sp + 7), r.y - k_.u(1), k_.u(sp + 5), k_.u(sp + 5)}, Color(255, 255, 255).alpha(a));
            k_.d.text({p.x, r.y}, n.name, k_.u(sp), mix(Color(n.c0), Color(255, 255, 255), .62f).alpha(a), Align::Center, 0,
                Color(10, 14, 28).alpha(a), .55f);
            k_.d.text({p.x, r.y + k_.u(sp + 1.5f)}, num(n.pop), k_.u(10), Color(232, 238, 252).alpha(a * .9f), Align::Center, 0,
                Color(10, 14, 28).alpha(a), .5f);
            tagHits_.push_back({r, {ui::PG_NATION, n.id, 0, 0, 0, {}}});
        }
    // 街の名札: 大きな街から順に、重ならない所だけ
    const f32 a = k_.anim(key("tagC"), ppt < 30 && ppt >= 3.4f ? 1.f : 0.f, 9);
    if (a < .02f) return;
    std::vector<const view::CityV*> v;
    for (const auto& c : q.cities) v.push_back(&c);
    std::sort(v.begin(), v.end(), [](auto* x, auto* y) { return x->pop > y->pop; });
    int n = 0;
    for (const view::CityV* c : v) {
        const vec2 p = px(c->pos, c->z);
        if (!all.has(p) || (ppt < 2.2f && !c->capital && c->size < 3)) continue;
        const bool wide = ppt > 4;
        const f32 sp = c->capital ? 12.f : 11.f, h = k_.u(wide ? 22 : 18);
        const std::string sub = wide ? num(c->pop) : "";
        const char* bad[5];
        int nb = 0;
        if (c->siege) bad[nb++] = "war";
        if (c->rebel) bad[nb++] = "rebel";
        if (c->plague) bad[nb++] = "plague";
        if (c->famine) bad[nb++] = "hunger";
        if (c->dark) bad[nb++] = "energy";
        const f32 w1 = k_.fit(c->name, sp), w2 = sub.empty() ? 0 : k_.fit(sub, 10) + k_.u(6),
                  w = k_.u(c->capital ? 27 : 20) + w1 + w2 + (f32)nb * k_.u(17) + k_.u(2);
        const Rect r{p.x - w * .5f, p.y - tmax(k_.u(14), cam_.ppt * (1.6f + (f32)c->size * .9f)) - h, w, h};
        if (r.y + r.h < 0 || r.x > k_.scr.x || r.x + r.w < 0 || !room(r)) continue;
        if (++n > 34) break;
        u32 col = 0x8894ac;
        for (const auto& t : q.nations)
            if (t.id == c->nation) col = t.c0;
        Draw2D::Box b;
        b.radius = h * .5f;
        b.border = k_.u(1);
        b.bc = Color(col).alpha(.85f * a);
        d.box(r, Color(14, 19, 36, 214).alpha(a * .84f), Color(8, 11, 24, 214).alpha(a * .84f), b);
        f32 x = r.x + k_.u(8);
        if (c->capital) {
            k_.icon("crown", {x - k_.u(2), r.y + (h - k_.u(15)) * .5f, k_.u(15), k_.u(15)}, Color(255, 255, 255).alpha(a));
            x += k_.u(17);
        } else {
            d.circle({x + k_.u(2), r.y + h * .5f}, k_.u(3), mix(Color(col), Color(255, 255, 255), .2f).alpha(a));
            x += k_.u(9);
        }
        k_.text({x, r.y + (h - k_.u(sp)) * .5f - k_.u(.5f)}, c->name, sp, INK.alpha(a));
        x += w1;
        if (w2 > 0) {
            k_.text({x + k_.u(6), r.y + (h - k_.u(10)) * .5f}, sub, 10, SUB.alpha(a));
            x += w2;
        }
        for (int k = 0; k < nb; k++)
            k_.icon(bad[k], {x + k_.u(3) + (f32)k * k_.u(17), r.y + (h - k_.u(15)) * .5f, k_.u(15), k_.u(15)}, Color(255, 255, 255).alpha(a));
        tagHits_.push_back({r, {ui::PG_CITY, c->id, 0, 0, 0, {}}});
    }
}

// ------------------------------------------------------------ 上の帯
// 動きの数字。設定の「画質」の一番下で出せる
void App::perfBox(f32 y) {
    if (now_ - repAt_ > .5) {
        repAt_ = now_;
        rep_ = report();
    }
    auto u = [&](f32 v) { return k_.u(v); };
    const f32 w = tmin(k_.safe.w - u(16), u(330)), h = k_.wrap({}, rep_, 10.5f, w - u(16), INK, 14, false);
    k_.d.rect({k_.safe.x + u(8), y, w, h + u(10)}, Color(6, 10, 24, 176), u(8));
    k_.wrap({k_.safe.x + u(16), y + u(5)}, rep_, 10.5f, w - u(16), Color(214, 226, 244), 14);
}
void App::topBar() {
    const view::Snap& s = *view_.now();
    Draw2D& d = k_.d;
    auto u = [&](f32 v) { return k_.u(v); };
    const Rect sf = k_.safe;
    const f32 h = u(48), y = sf.y + u(8);
    {  // 年・季節・人口・文明の段階。押すと世界のようす
        const std::string yr = num((f64)s.year) + "年", pop = num(s.pop), lv = fmt("Lv%d", s.topLevel);
        const f32 wa = k_.fit(yr, 17), wb = u(17) + k_.fit(pop, 12), wl = k_.fit(lv, 11) + u(12),
                  w = u(47) + tmax(wa + u(8) + wl, wb + u(30)) + u(11);
        const Rect r{sf.x + u(8), y, k_.anim(key("topw"), w, 12), h};
        const u32 id = key("top");
        k_.glass(r, 16);
        if (k_.tap(id, r)) {
            stack_.clear();
            push({Sheet::Page, {ui::PG_WORLD, 0, 0, 0, 0, {}}});
            snd(Snd::Open);
        }
        if (k_.held(id)) d.rect(r, Color(255, 255, 255, 22), u(16));
        const vec2 c{r.x + u(25), r.y + h * .5f};
        d.arc(c, u(18), u(2.6f), ((f32)s.month + .5f) / 12.f, GOLD, Color(255, 255, 255, 34));
        k_.icon(SEASON_ICON[clamp(s.month / 3, 0, 3)], {c.x - u(12), c.y - u(12), u(24), u(24)});
        f32 x = r.x + u(49);
        k_.text({x, r.y + u(6)}, yr, 17, INK);
        const Rect l{x + wa + u(8), r.y + u(7), wl, u(16)};
        d.rect(l, GOLD.alpha(.24f), u(8));
        k_.mid(l, lv, 11, Color(255, 226, 158));
        k_.icon("people", {x - u(1), r.y + u(27), u(15), u(15)});
        k_.text({x + u(17), r.y + u(28)}, pop, 12, SUB);
        k_.icon(AGE_DEF[clamp((int)s.age, 0, AGES - 1)].icon, {x + u(17) + k_.fit(pop, 12) + u(8), r.y + u(26), u(17), u(17)});
    }
    const Rect mn{sf.x + sf.w - u(8) - h, y, h, h}, sp{mn.x - u(8) - u(98), y, u(98), h};
    const bool open = !stack_.empty() && stack_.front().k == Sheet::Menu;
    if (!k_.tall() && sheetH_ > u(120)) return;  // 横向きで板が開いている間は、板の下にかくれる
    {
        const u32 id = key("menu");
        k_.glass(mn, 16, open ? Color(92, 74, 30, 205) : GLASS);
        if (k_.tap(id, mn)) {
            if (open)
                shut();
            else {
                stack_.clear();
                push({Sheet::Menu, {}});
                snd(Snd::Open);
            }
        }
        const f32 q = k_.anim(id, k_.held(id) ? 1.f : 0.f, 26);
        d.sym(Sym::Menu, mn.inset(u(14) + u(1.5f) * q), INK);
        if (st_.saving)
            k_.icon("save", {mn.x + mn.w - u(17), mn.y + mn.h - u(17), u(14), u(14)},
                Color(255, 255, 255, 120 + (int)(110 * (.5 + .5 * std::sin(now_ * 5)))));
    }
    k_.glass(sp, 16, paused_ ? Color(110, 84, 28, 214) : GLASS);
    const Rect a{sp.x, sp.y, u(50), h}, b{sp.x + u(50), sp.y, sp.w - u(50), h};
    if (k_.tap(key("play"), a)) {
        setSpeed(paused_ ? speed_ : 0);
        snd(paused_ ? Snd::Close : Snd::Pick);
    }
    if (k_.tap(key("spd"), b)) {
        speedOpen_ = !speedOpen_;
        snd(Snd::Tap);
    }
    d.sym(paused_ ? Sym::Play : Sym::Pause, a.inset(u(15)), paused_ ? GOLD : INK);
    d.rect({b.x, b.y + u(12), tmax(1.f, u(.7f)), b.h - u(24)}, Color(255, 255, 255, 46));
    k_.mid(b, fmt("×%d", speed_), 16, st_.debt > 0 ? CYAN : INK);
    if (const f32 o = k_.anim(key("spdo"), speedOpen_ ? 1.f : 0.f, 18); o > .02f) {
        const f32 bw = u(48);
        const Rect p{sf.x + sf.w - u(8) - bw * 5 - u(10), y + h + u(6) - u(14) * (1 - o), bw * 5 + u(10), u(52)};
        k_.glass(p, 16, SHEET);
        k_.wall(p);
        for (int i = 1; i <= 5; i++) {
            const Rect r{p.x + u(5) + bw * (f32)(i - 1), p.y + u(5), bw, u(42)};
            if (k_.button(key("sp", i), r.inset(u(2), 0), fmt("×%d", i), {}, Btn::Ghost, i == speed_ && !paused_, true, 15)) {
                setSpeed(i);
                speedOpen_ = false;
                snd(Snd::Pick);
            }
        }
    }
}

// 追いつき中・追いかけ中などの小さな帯
void App::capsule(f32& y) {
    auto u = [&](f32 v) { return k_.u(v); };
    const Rect sf = k_.safe;
    const f32 h = u(36), x = sf.x + u(8);
    auto line = [&](const char* ic, const std::string& t, u32 id, f32 extra, Color c = GLASS) {
        const f32 w = u(40) + k_.fit(t, 12.5f) + extra;
        const Rect r{x, y, w, h};
        k_.glass(r, 13, c, 8);
        k_.wall(r);
        k_.icon(ic, {r.x + u(8), r.y + u(7), u(22), u(22)});
        k_.text({r.x + u(35), r.y + u(11)}, t, 12.5f, INK);
        y += h + u(6);
        (void)id;
        return Rect{r.x + r.w - extra, r.y, extra, h};
    };
    if (st_.debt > 0) {
        const Rect e = line("clock", fmt("追いつき中 あと %.1f年", (f64)st_.debt / YEAR), 1, u(148));
        if (k_.button(key("rush"), {e.x + u(6), e.y + u(4), u(76), u(28)}, "いっきに", {}, Btn::Cyan, false, true, 11.5f)) {
            host_.rush(true);
            snd(Snd::Pick);
        }
        if (k_.button(key("owe0"), {e.x + u(87), e.y + u(4), u(56), u(28)}, "やめる", {}, Btn::Plain, false, true, 11.5f)) {
            host_.owe(0);
            snd(Snd::Close);
        }
    }
    if (follow_) {
        const bool in = view_.now()->focus.on && view_.now()->focus.inside;
        const Rect e = line(steer_ ? "possess" : "eye", steer_ ? "乗り移っています" : (in ? "建物の中にいます" : "追いかけています"), 2, u(38),
            steer_ ? Color(66, 44, 104, 205) : GLASS);
        if (k_.tap(key("fpage"), {x, e.y, e.x - x, h}) && !steer_) {
            stack_.clear();
            push({Sheet::Page, {(u8)(followBeast_ ? ui::PG_BEAST : ui::PG_MAN), (i32)follow_, 0, 0, 0, {}}});
            snd(Snd::Pick);
        }
        if (k_.round(key("unf"), {e.x + u(4), e.y + u(4), u(28), u(28)}, Sym::Close)) {
            unfollow();
            snd(Snd::Close);
        }
    }
}

// 新しい出来事と、短い言葉
void App::toasts(f32 y) {
    auto u = [&](f32 v) { return k_.u(v); };
    const Rect sf = k_.safe;
    const f32 free = k_.tall() ? sf.w : sf.w - sheetH_, cx = sf.x + free * .5f;
    std::erase_if(toasts_, [&](const Toast& t) { return now_ - t.t0 > t.life; });
    if (k_.tall() && sheetH_ > sf.h * .7f) return;
    for (size_t i = toasts_.size(); i-- > 0;) {
        Toast& t = toasts_[i];
        const f32 age = (f32)(now_ - t.t0), in = ease(age / .28f), out = sat((t.life - age) / .3f), k = in * out;
        if (k <= .01f) continue;
        const bool big = t.kind != 0;
        const f32 mw = tmin(free - u(16), u(big ? 420 : 380)), sp = big ? 13.f : 12.5f, tw = mw - u(big ? 74 : 52), one = k_.fit(t.text, sp);
        const bool two = one > tw;
        const f32 h = u(two ? 54 : (big ? 44 : 36)), w = two ? mw : one + u(big ? 74 : 52);
        const Rect r{cx - w * .5f, y - u(26) * (1 - in), w, h};
        k_.glass(r, big ? 15 : 13, (t.col ? mix(Color(t.col), Color(10, 14, 28), .74f) : Color(15, 21, 41)).alpha((big ? .86f : .78f) * k), 9 * k);
        const f32 is = u(big ? 28 : 21);
        k_.icon(t.icon.empty() ? "bell" : t.icon, {r.x + u(9), r.y + (h - is) * .5f, is, is}, Color(255, 255, 255).alpha(k));
        const f32 x = r.x + u(big ? 45 : 36);
        if (two)
            k_.wrap({x, r.y + u(9)}, t.text, sp, tw, INK.alpha(k), 2);
        else
            k_.text({x, r.y + (h - u(sp)) * .5f - u(.5f)}, t.text, sp, INK.alpha(k));
        if (big) {
            k_.d.sym(Sym::Right, {r.x + r.w - u(22), r.y + h * .5f - u(6), u(12), u(12)}, SUB.alpha(k));
            if (k_.tap(key("toast", t.id, (i64)(t.t0 * 1000)), r) && out > .9f) {
                t.life = age + .3f;
                if (t.kind == 2) {
                    stack_.clear();
                    push({Sheet::Page, {ui::PG_NEWS, (i32)tmax<i64>(0, view_.now()->year - 1), 0, 0, 0, {}}});
                } else {
                    if (t.at.x >= 0) fly(t.at, tmax(cam_.ppt, k_.dp * 8));
                    if (t.id) {
                        stack_.clear();
                        push({Sheet::Page, {ui::PG_EVENT, (i32)t.id, 0, 0, 0, {}}});
                        tall_ = false;
                    }
                }
                snd(Snd::Open);
            }
        }
        y += (h + u(6)) * k;
    }
}

// ------------------------------------------------------------ 力の棚
void App::fav(int i) {
    auto it = std::find(cfg_.favPow.begin(), cfg_.favPow.end(), i);
    if (it != cfg_.favPow.end())
        cfg_.favPow.erase(it);
    else
        cfg_.favPow.push_back(i);
    dirtyCfg_ = true;
    cfgAt_ = now_;
    snd(Snd::Pick);
}
void App::dock() {
    auto u = [&](f32 v) { return k_.u(v); };
    Draw2D& d = k_.d;
    const Rect sf = k_.safe;
    const bool tall = k_.tall(), want = !steer_ && (!tall || stack_.empty());
    if (!want || (!tall && !stack_.empty())) tab_ = -1;
    const f32 on = k_.anim(key("dock"), want ? 1.f : 0.f, 13);
    dockH_ = 0;
    if (on < .01f) return;
    if (!fingers_.empty() && tool_.i >= 0) tab_ = -1;  // 使い始めたら棚をたたむ
    const f32 free = tall ? sf.w : tmax(u(300), sf.w - sheetH_), h = u(tall ? 58 : 50), w = tmin(free - u(12), u(660));
    const Rect bar{sf.x + (free - w) * .5f, sf.y + sf.h - h - u(6) + (1 - on) * u(110), w, h};
    f32 top = bar.y - u(6);
    // 開いた棚
    static int shown = 0;
    if (tab_ >= 0) shown = tab_;
    const int rows = tall ? 2 : 1;
    const f32 cw = u(68), ch = u(74), full = ch * (f32)rows + u(12), open = k_.anim(key("drawer"), tab_ >= 0 ? 1.f : 0.f, 16);
    if (open > .015f) {
        const Rect dr{bar.x, top - full * open, w, full * open};
        k_.glass(dr, 18, SHEET);
        k_.wall(dr);
        d.pushClip(dr);
        const auto& L = powers();
        std::vector<int> v;
        if (shown < FAV)
            v = byTab_[(size_t)shown];
        else {
            v.push_back(-1);
            if (!find_.empty()) {
                for (size_t i = 0; i < L.size(); i++)
                    if (L[i].name.find(find_) != std::string::npos || L[i].note.find(find_) != std::string::npos) v.push_back((int)i);
            } else {
                v.insert(v.end(), cfg_.favPow.begin(), cfg_.favPow.end());
                for (int i : cfg_.lastPow)
                    if (std::find(v.begin(), v.end(), i) == v.end()) v.push_back(i);
            }
        }
        const Rect in{dr.x + u(6), dr.y + u(6), dr.w - u(12), full - u(12)};
        const vec2 at = k_.open(key("shelf", shown), in, true);
        int n = 0;
        for (int i : v) {
            if (i >= (int)L.size()) continue;
            const Rect c{at.x + (f32)(n / rows) * cw, at.y + (f32)(n % rows) * ch, cw - u(3), ch - u(3)};
            n++;
            if (c.x > in.x + in.w || c.x + c.w < in.x) continue;
            const u32 id = key("pow", i, shown);
            const bool sel = i >= 0 && tool_.i == i, hit = k_.tap(id, c);
            const f32 pr = k_.anim(id ^ 5u, k_.held(id) ? 1.f : 0.f, 26);
            if (sel)
                k_.card(c, 13, GOLD.alpha(.24f), GOLD.alpha(.95f));
            else if (pr > .01f)
                k_.card(c, 13, Color(255, 255, 255, (int)(38 * pr)));
            const f32 is = u(42) * (1 - .07f * pr);
            const Rect ic{c.x + (c.w - is) * .5f, c.y + u(5) + (u(42) - is) * .5f, is, is};
            if (i < 0) {
                k_.icon("search", ic);
                k_.mid({c.x + u(2), c.y + c.h - u(21), c.w - u(4), u(16)}, find_.empty() ? "さがす" : "「" + find_ + "」", 10.5f,
                    find_.empty() ? INK : GOLD);
                if (hit) {
                    if (!find_.empty())
                        find_.clear();
                    else
                        ask("力の名前", "", 12, [this](const std::string& q) { find_ = q; });
                    snd(Snd::Tap);
                }
                continue;
            }
            const PowerDef& p = L[(size_t)i];
            k_.icon(p.icon, ic);
            if (!p.badge.empty()) k_.icon(p.badge, {ic.x + ic.w - u(15), ic.y + ic.h - u(17), u(20), u(20)});
            if (shown == FAV && std::find(cfg_.favPow.begin(), cfg_.favPow.end(), i) != cfg_.favPow.end())
                k_.icon("star", {c.x + u(3), c.y + u(3), u(12), u(12)});
            k_.mid({c.x + u(2), c.y + c.h - u(21), c.w - u(4), u(16)}, p.name, 10.5f, sel ? Color(255, 232, 178) : INK);
            if (hit) choose(i);
            if (k_.longTap(id)) {
                tip_ = p.name + "\n" + p.note;
                tipAt_ = {c.x + c.w * .5f, c.y};
                tipT_ = now_;
                tipPow_ = i;
                if (p_.buzz) p_.buzz(0);
            }
        }
        if (v.size() <= 1 && shown == FAV)
            k_.wrap({in.x + cw + u(12), in.y + u(12)},
                find_.empty() ? "使った力がここに並びます。力を長く押して「よく使う」に入れると、いつも先頭に出ます。" : "見つかりませんでした。", 12,
                in.w - cw - u(30), SUB);
        k_.close((f32)((n + rows - 1) / rows) * cw);
        d.popClip();
        top = dr.y - u(6);
    }
    if (tool_.i >= 0 && stack_.empty()) top = toolStrip(bar.x, w, top);
    dockH_ = k_.scr.y - top;
    // 種類の帯
    k_.glass(bar, 18);
    k_.wall(bar);
    const f32 tw = (w - u(8)) / (f32)(FAV + 1);
    for (int j = 0; j <= FAV; j++) {
        const int t = j == 0 ? FAV : j - 1;
        const Rect c{bar.x + u(4) + tw * (f32)j, bar.y + u(4), tw, h - u(8)};
        const u32 id = key("tab", t);
        const bool sel = tab_ == t;
        if (k_.tap(id, c)) {
            if (sel) {
                tab_ = -1;
                snd(Snd::Close);
            } else {
                tab_ = t;
                snd(Snd::Open);
            }
        }
        const f32 a = k_.anim(id, sel ? 1.f : 0.f, 18), pr = k_.anim(id ^ 5u, k_.held(id) ? 1.f : 0.f, 26);
        if (a > .01f) k_.card(c.inset(u(1.5f), 0), 13, GOLD.alpha(.24f * a), GOLD.alpha(.8f * a));
        const f32 is = u(tall ? 26 : 23) * (1 + .1f * a - .08f * pr);
        k_.icon(TAB_ICON[t], {c.x + (c.w - is) * .5f, c.y + u(tall ? 15.5f : 13) - is * .5f, is, is});
        k_.mid({c.x, c.y + c.h - u(tall ? 17 : 15), c.w, u(13)}, t == FAV ? "よく使う" : TAB_NAME[t], 9.5f, mix(SUB, Color(255, 232, 178), a));
    }
}

// 選んだ力の設定
f32 App::toolStrip(f32 x, f32 w, f32 bottom) {
    auto u = [&](f32 v) { return k_.u(v); };
    const PowerDef& p = powers()[(size_t)tool_.i];
    const bool pick = p.use == Use::Pick, range = p.hi > 0, oracle = pick && p.kind == GP_ORACLE && tool_.half;
    const int lines = (range ? 1 : 0) + (p.opt == Opt::Bomb ? (tool_.mode == 1 ? 3 : 2) : (p.opt != Opt::None ? 1 : 0));
    w = tmin(w, u(470));
    x += (tmin(k_.safe.w - (k_.tall() ? 0 : sheetH_), k_.scr.x) - u(12) - w) * .5f - (x - k_.safe.x - u(6));
    if (x < k_.safe.x + u(6)) x = k_.safe.x + u(6);
    const f32 h = k_.anim(key("strip"), u(54) + (f32)lines * u(38) + (pick ? u(oracle ? 44 : 26) : 0), 18);
    const Rect r{x, bottom - h, w, h};
    k_.glass(r, 18, SHEET);
    k_.wall(r);
    k_.d.pushClip(r);
    f32 y = r.y + u(8);
    k_.icon(p.icon, {x + u(10), y, u(38), u(38)});
    if (!p.badge.empty()) k_.icon(p.badge, {x + u(32), y + u(20), u(18), u(18)});
    const bool star = std::find(cfg_.favPow.begin(), cfg_.favPow.end(), tool_.i) != cfg_.favPow.end();
    k_.text({x + u(56), y + u(2)}, p.name, 15, INK, Align::Left, w - u(140));
    k_.text({x + u(56), y + u(22)}, p.note, 11.5f, SUB, Align::Left, w - u(140));
    if (k_.round(key("pfav"), {x + w - u(76), y + u(2), u(32), u(32)}, Sym::Star, star ? GOLD : FAINT, false)) fav(tool_.i);
    if (k_.round(key("pclose"), {x + w - u(40), y + u(2), u(32), u(32)}, Sym::Close)) {
        choose(-1);
        snd(Snd::Close);
        k_.d.popClip();
        return bottom;
    }
    y += u(44);
    auto label = [&](const char* s) {
        k_.text({x + u(14), y + u(11)}, s, 12, SUB);
        return Rect{x + u(66), y + u(2), w - u(78), u(32)};
    };
    const int i = tool_.i;
    if (pick) {
        const char* t = "国の土地を押してください";
        if (p.kind == GP_CROWN || p.kind == GP_HERO)
            t = "人を押してください";
        else if (p.kind == GP_FREE)
            t = "独立させる街を押してください";
        else if (p.kind == GP_CEDE)
            t = tool_.half ? "渡す先の国を押してください" : "渡す街を押してください";
        else if (p.kind == GP_ORACLE)
            t = tool_.half ? "" : "お告げを送る国を押してください";
        else
            t = tool_.half ? "2 つ目の国を押してください" : "1 つ目の国を押してください";
        if (*t) k_.text({x + u(14), y + u(2)}, t, 12.5f, GOLD);
        if (oracle) {
            const Rect in{x + u(8), y, w - u(16), u(38)};
            const vec2 at = k_.open(key("orc"), in, true);
            f32 cx = 0;
            auto put = [&](int s, const char* n, const char* ic) {
                const f32 cw = k_.chipW(n, true, 12);
                if (k_.chip(key("orc", s + 9), {at.x + cx, at.y + u(3), cw, u(32)}, n, ic, 0, false)) {
                    Cmd c;
                    c.op = OP_POWER;
                    c.a = GP_ORACLE;
                    c.b = tool_.a;
                    c.c = s;
                    host_.push(c);
                    tool_.half = false;
                    snd(Snd::Pick);
                    toast(s < 0 ? "お告げを取り消しました" : std::string("「") + n + "」と告げました", ic);
                }
                cx += cw + u(6);
            };
            for (int s = 0; s < STRATS; s++) put(s, STRAT_DEF[s].name, STRAT_DEF[s].icon);
            put(-1, "取り消す", "eraser");
            k_.close(cx);
        }
    }
    if (range) {
        const Rect c = label("範囲");
        if (k_.slider(key("pr"), {c.x, c.y, c.w - u(34), c.h}, tool_.r, tmax(.5f, p.lo), p.hi, GOLD)) radius_[i] = tool_.r;
        k_.text({x + w - u(14), y + u(11)}, fmt("%.0f", tmax(1.f, tool_.r)), 13, INK, Align::Right);
        y += u(38);
    }
    if (p.opt == Opt::Strength) {
        const Rect c = label("強さ");
        if (const int s = k_.segment(key("pstr"), c, {"1", "2", "3", "4", "5"}, tool_.strength - 1, 13); s >= 0) {
            tool_.strength = s + 1;
            snd(Snd::Tick);
        }
    }
    if (p.opt == Opt::Count) {
        static const int N[2][5] = {{1, 5, 10, 20, 40}, {1, 3, 5, 10, 20}};
        const int* q = N[p.tab == Tab::Folk ? 0 : 1];
        const Rect c = label("数");
        int at = -1;
        std::vector<std::string> n;
        for (int k = 0; k < 5; k++) {
            n.push_back(std::to_string(q[k]));
            if (tool_.count == q[k]) at = k;
        }
        if (at < 0) {
            at = 1;
            tool_.count = q[1];
        }
        if (const int s = k_.segment(key("pcnt"), c, n, at, 13); s >= 0) {
            tool_.count = q[s];
            snd(Snd::Tick);
        }
    }
    if (p.opt == Opt::Level) {
        const Rect c = label("文明");
        f32 v = (f32)tool_.level;
        if (k_.slider(key("plv"), {c.x, c.y, c.w - u(110), c.h}, v, 1, MAX_LEVEL, GOLD, 1)) {
            tool_.level = (int)(v + .5f);
            snd(Snd::Tick);
        }
        k_.text({x + w - u(14), y + u(11)}, fmt("Lv%d %s", tool_.level, LEVEL_NAME[tool_.level]), 12, INK, Align::Right, u(104));
    }
    if (p.opt == Opt::Bomb) {
        {
            const Rect c = label("大きさ");
            if (const int s = k_.segment(key("pbs"), c, {"1", "2", "3", "4", "5"}, tool_.size - 1, 13); s >= 0) {
                tool_.size = s + 1;
                snd(Snd::Tick);
            }
            y += u(38);
        }
        {
            const Rect c = label("いつ");
            if (const int s = k_.segment(key("pbm"), c, {"すぐ", "時間で", "ふれたら"}, tool_.mode, 12); s >= 0) {
                tool_.mode = s;
                snd(Snd::Tick);
            }
            y += u(38);
        }
        if (tool_.mode == 1) {
            const Rect c = label("時間");
            f32 v = (f32)tool_.wait;
            if (k_.slider(key("pbw"), {c.x, c.y, c.w - u(56), c.h}, v, 1, 120, GOLD, 1)) {
                tool_.wait = (int)v;
            }
            k_.text({x + w - u(14), y + u(11)}, fmt("%d秒後", tool_.wait), 12.5f, INK, Align::Right);
        }
    }
    k_.d.popClip();
    return r.y - u(6);
}

// ------------------------------------------------------------ 乗り移りの操作
void App::pad() {
    if (!steer_) return;
    auto u = [&](f32 v) { return k_.u(v); };
    Draw2D& d = k_.d;
    const Rect sf = k_.safe;
    const f32 R = u(62);
    const vec2 c{sf.x + u(26) + R, sf.y + sf.h - u(k_.tall() ? 84 : 40) - R};
    const Rect zone{c.x - R * 1.35f, c.y - R * 1.35f, R * 2.7f, R * 2.7f};
    const ui::Kit::Drag g = k_.drag(key("stick"), zone, true);
    vec2 v{};
    if (g.on) {
        v = (g.p - c) / R;
        const f32 l = length(v);
        if (l > 1) v = v / l;
    }
    d.circle(c, R, Color(12, 18, 36, 120));
    d.arc(c, R, u(2), 1, Color(255, 255, 255, 90), Color(255, 255, 255, 90));
    const vec2 n = c + v * (R * .62f);
    d.circle(n, u(25), Color(255, 255, 255, 60));
    d.circle(n, u(20), mix(CYAN, Color(255, 255, 255), .35f).alpha(.9f));
    const f32 ar = u(37);
    const vec2 ac{sf.x + sf.w - u(30) - ar, c.y};
    const u32 id = key("hit");
    const Rect ab{ac.x - ar, ac.y - ar, ar * 2, ar * 2};
    k_.tap(id, ab);
    const bool hit = k_.held(id);
    d.circle(ac, ar, hit ? Color(255, 120, 96, 220) : Color(190, 58, 52, 190));
    d.arc(ac, ar, u(2), 1, Color(255, 220, 210, 170), Color(255, 220, 210, 170));
    k_.icon("sword", ab.inset(u(16)));
    stick_ = {v.x, -v.y};
    if (now_ - stickAt_ > .1) {
        static vec2 was;
        static bool hitWas;
        if (dot(stick_, stick_) > 0 || dot(was, was) > 0 || hit || hitWas) {
            Cmd q;
            q.op = OP_STEER;
            q.a = 3;
            q.x = stick_.x;
            q.y = stick_.y;
            q.c = hit;
            host_.push(q);
        }
        was = stick_;
        hitWas = hit;
        stickAt_ = now_;
    }
}

// ------------------------------------------------------------ 板
void App::sheetHead(Rect r, const std::string& title) {
    auto u = [&](f32 v) { return k_.u(v); };
    const bool tall = k_.tall();
    const f32 h = u(44);
    f32 x = r.x + u(16), x1 = r.x + r.w - u(10);
    if (tall) k_.d.rect({r.x + r.w * .5f - u(20), r.y - u(5), u(40), u(4)}, Color(255, 255, 255, 80), u(2));
    if (tall) {
        const ui::Kit::Drag g = k_.drag(key("grip"), {r.x, r.y - u(12), r.w, h + u(12)}, true);
        if (g.on) {
            pulling_ = true;
            sheetPull_ += g.d.y;
        } else if (pulling_) {
            pulling_ = false;
            if (sheetPull_ > u(46)) {
                if (tall_)
                    tall_ = false;
                else
                    shut();
            } else if (sheetPull_ < -u(36))
                tall_ = true;
            sheetPull_ = 0;
        }
    }  // つまみ
    if (stack_.size() > 1) {
        if (k_.round(key("back"), {r.x + u(8), r.y + u(5), u(34), u(34)}, Sym::Left)) pop();
        x = r.x + u(50);
    }
    if (k_.round(key("shut"), {x1 - u(34), r.y + u(5), u(34), u(34)}, Sym::Close)) shut();
    x1 -= u(40);
    if (tall) {
        if (k_.round(key("tall"), {x1 - u(34), r.y + u(5), u(34), u(34)}, tall_ ? Sym::Down : Sym::Up)) {
            tall_ = !tall_;
            snd(Snd::Tap);
        }
        x1 -= u(40);
    }
    if (!stack_.empty() && stack_.back().k == Sheet::Page && page_ && page_->ok && page_->hasAt && scr_ == Scr::Play) {  // その場所を見る・追いかける
        auto ico = [&](const char* k, const char* i, bool on) {
            const Rect c{x1 - u(34), r.y + u(5), u(34), u(34)};
            const bool hit = k_.roundIcon(key(k), c, i, on);
            x1 -= u(40);
            return hit;
        };
        if (page_->uid) {
            const bool me = follow_ == page_->uid;
            if (ico("folw", "eye", me)) {
                if (me)
                    unfollow();
                else {
                    tall_ = false;
                    follow(page_->uid, page_->beast);
                }
                snd(Snd::Tap);
            }
        }
        if (ico("goat", "search", false)) {
            tall_ = false;
            fly(page_->at, tmax(cam_.ppt, k_.dp * 11));
            snd(Snd::Tap);
        }
    }
    k_.mid({x, r.y, x1 - x, h}, title, 17, INK, Align::Left);
}
void App::sheets() {
    auto u = [&](f32 v) { return k_.u(v); };
    const bool on = !stack_.empty(), tall = k_.tall();
    const Rect sf = k_.safe;
    if (on) shown_ = stack_.back();
    const f32 edge = k_.scr.y - sf.y - sf.h, side = k_.scr.x - sf.x - sf.w;
    f32 goal = 0;
    if (on)
        goal = tall ? clamp(sf.h * (tall_ ? .905f : .5f) + edge - sheetPull_, u(90) + edge, sf.h * .93f + edge) : tmin(u(440), sf.w * .52f) + side;
    sheetH_ = k_.anim(key("sheet"), goal, pulling_ ? 60.f : 15.f, 0);
    if (sheetH_ < 3) return;
    const Rect p =
        tall ? Rect{0, k_.scr.y - sheetH_, k_.scr.x, sheetH_ + u(24)} : Rect{k_.scr.x - sheetH_, sf.y + u(4), sheetH_ + u(24), sf.h - u(8)};
    k_.glass(p, 22, SHEET, 18);
    k_.wall(p);
    Rect r = tall ? Rect{sf.x, p.y + u(12), sf.w, sheetH_ - u(12) - edge} : Rect{p.x + u(4), p.y + u(4), sheetH_ - side - u(4), p.h - u(8)};
    if (r.h < u(60)) return;
    static const char* const TT[] = {"", "メニュー", "新しい世界", "セーブ", "設定", "タイムラプス", "画面を閉じても進む世界", "世界地図", ""};
    const bool page = shown_.k == Sheet::Page;
    std::string title = TT[shown_.k];
    if (shown_.k == Sheet::Saves) title = saveMode_ ? "世界を保存" : "世界をひらく";
    if (page) title = page_ ? page_->title : "調べています";
    sheetHead(r, title);
    r.y += u(46);
    r.h -= u(46);
    if (r.h < u(20)) return;
    if (!page) {
        switch (shown_.k) {
            case Sheet::Menu: menu(r); break;
            case Sheet::New: newWorld(r); break;
            case Sheet::Saves: saves(r); break;
            case Sheet::Settings: settings(r); break;
            case Sheet::Lapse: lapse(r); break;
            case Sheet::Guide: guide(r); break;
            case Sheet::Map: mapSheet(r); break;
            default: break;
        }
        return;
    }
    if (!page_) {
        const f32 t = (f32)std::fmod(now_, 1.0);
        k_.d.arc({r.x + r.w * .5f, r.y + u(50)}, u(16), u(3), .25f + .5f * std::fabs(t - .5f), CYAN, Color(255, 255, 255, 24));
        return;
    }
    if (page_->req.kind == ui::PG_GIFT) giftBar(r);
    ui::Hit hit;
    doc_.draw(k_, page_, r, hit);
    if (hit.kind == ui::Hit::Do && on)
        act(hit.act);
    else if (hit.kind == ui::Hit::Tip) {
        tip_ = hit.tip;
        tipAt_ = hit.at;
        tipT_ = now_;
        tipPow_ = -1;
        if (p_.buzz) p_.buzz(0);
    } else if (hit.kind == ui::Hit::Find)
        ask("名前でさがす", stack_.empty() ? "" : stack_.back().q.q, 16, [this](const std::string& s) {
            if (!stack_.empty()) stack_.back().q.q = s;
        });
}

// 神の手: 同じ物を続けて授ける・お気に入り・最近使った物
void App::giftBar(Rect& r) {
    auto u = [&](f32 v) { return k_.u(v); };
    const u32 uid = page_->uid;
    if (giftUid_ != uid) {
        giftUid_ = uid;
        giftRow_ = cfg_.favGift;
    }
    std::vector<i64>& v = giftRow_;
    for (const auto* l : {&cfg_.favGift, &cfg_.lastGift})
        for (i64 g : *l)
            if (std::find(v.begin(), v.end(), g) == v.end()) v.push_back(g);
    {  // 押している途中で並びが動かないよう、開いている間は後ろへ足すだけ
        const Rect c{r.x + u(14), r.y, r.w - u(28), u(36)};
        k_.card(c, 11);
        k_.mid({c.x + u(12), c.y, c.w - u(80), c.h}, "次に押した相手にも、同じ力を授ける", 12.5f, INK, Align::Left);
        if (k_.toggle(key("same"), {c.x + c.w - u(58), c.y + u(6), u(46), u(24)}, cfg_.sameGift)) {
            cfg_.sameGift = !cfg_.sameGift;
            dirtyCfg_ = true;
            cfgAt_ = now_;
            snd(Snd::Tick);
        }
        r.y += u(42);
        r.h -= u(42);
    }
    const Rect in{r.x + u(14), r.y, r.w - u(28), u(34)};
    if (v.empty()) {
        k_.mid({in.x + u(4), in.y, in.w - u(8), in.h}, "使った力はここに並び、すぐにまた授けられます", 11.5f, FAINT, Align::Left);
        r.y += u(40);
        r.h -= u(40);
        return;
    }
    const vec2 at = k_.open(key("gifts"), in, true);
    f32 x = 0;
    for (i64 g : v) {
        const ui::Chip c = giftChip((int)(g >> 32), (int)(u32)g);
        if (c.text.empty()) continue;
        const bool star = std::find(cfg_.favGift.begin(), cfg_.favGift.end(), g) != cfg_.favGift.end();
        const f32 w = k_.chipW(c.text, !c.icon.empty() && k_.hasIcon(c.icon), 12);
        const u32 id = key("gf", g);
        if (k_.chip(id, {at.x + x, at.y + u(2), w, u(30)}, c.text, c.icon, star ? C_GOLD : 0, false)) {
            Cmd q;
            q.op = OP_GIFT;
            q.a = (i32)(g >> 32);
            q.b = (i32)(u32)g;
            q.c = (i32)uid;
            q.r = page_->beast;
            host_.push(q);
            snd(Snd::Pick);
            if (p_.buzz) p_.buzz(0);
        }
        if (k_.longTap(id)) {
            auto it = std::find(cfg_.favGift.begin(), cfg_.favGift.end(), g);
            if (it != cfg_.favGift.end())
                cfg_.favGift.erase(it);
            else
                cfg_.favGift.push_back(g);
            dirtyCfg_ = true;
            cfgAt_ = now_;
            toast(star ? "お気に入りから外しました" : "お気に入りに入れました", "star");
            if (p_.buzz) p_.buzz(1);
        }
        x += w + u(6);
    }
    k_.close(x);
    r.y += u(40);
    r.h -= u(40);
}

// ------------------------------------------------------------ メニュー
void App::menu(Rect r) {
    static const Jump A[] = {{"world", "世界のようす", ui::PG_WORLD, 0}, {"flag", "国々", ui::PG_NATIONS, 0}, {"house_8", "街", ui::PG_CITIES, 0},
        {"people_all", "人びと", ui::PG_PEOPLE, 0}, {"idea", "くわだて", ui::PG_PLOTS, 0}, {"war", "戦争", ui::PG_WARS, 0},
        {"culture", "文化", ui::PG_CULTS, 0}, {"faith", "信仰", ui::PG_FAITHS, 0}, {"beast_1", "生き物", ui::PG_WILD, 0},
        {"wonder_0", "世界遺産", ui::PG_WONDERS, 0}, {"stone", "遺跡", ui::PG_RUINS, 0}, {"aliens", "星の街", ui::PG_COLONIES, 0},
        {"levelup", "文明の段階", ui::PG_LEVELS, 0}, {"road", "終わらない道", ui::PG_ROADS, 0}};
    static const Jump B[] = {{"history", "年表", ui::PG_LOG, 0}, {"news", "新聞", ui::PG_NEWS, 0}, {"stats", "グラフ", ui::PG_STATS, 0},
        {"map", "世界地図", 0, Sheet::Map}, {"film", "タイムラプス", 0, Sheet::Lapse}, {"camera", "見どころ", 0, 100}};
    static const Jump C[] = {{"laws", "ルール", ui::PG_RULES, 0}, {"save", "保存", 0, 101}, {"load", "ひらく", 0, 102},
        {"settings", "設定", 0, Sheet::Settings}, {"dice", "新しい世界", 0, Sheet::New}, {"moon", "題名へ", 0, 103}};
    auto u = [&](f32 v) { return k_.u(v); };
    const vec2 at = k_.open(key("menu!"), r);
    f32 y = at.y + u(2);
    const int cols = tmax(4, (int)((r.w - u(16)) / u(104)));
    const f32 cw = (r.w - u(20)) / (f32)cols, ch = u(80);
    auto group = [&](const char* t, const Jump* v, int n) {
        k_.text({r.x + u(16), y + u(5)}, t, 12.5f, Color(255, 228, 164));
        y += u(26);
        for (int i = 0; i < n; i++) {
            const Rect c{r.x + u(10) + cw * (f32)(i % cols), y + ch * (f32)(i / cols), cw, ch};
            const u32 id = key("mn", i, (i64)*t);
            const bool hit = k_.tap(id, c.inset(u(3)));
            const f32 pr = k_.anim(id, k_.held(id) ? 1.f : 0.f, 26);
            k_.card(c.inset(u(3)), 14, Color(255, 255, 255, 13 + (int)(30 * pr)));
            const f32 is = u(38) * (1 - .06f * pr);
            k_.icon(v[i].icon, {c.x + (cw - is) * .5f, c.y + u(12) + (u(38) - is) * .5f, is, is});
            k_.mid({c.x + u(6), c.y + ch - u(26), cw - u(12), u(16)}, v[i].text, 11.5f, INK);
            if (hit) {
                snd(Snd::Open);
                if (v[i].page)
                    push({Sheet::Page,
                        {v[i].page, v[i].page == ui::PG_NEWS && view_.now() ? (i32)tmax<i64>(0, view_.now()->year - 1) : 0, 0, 0, 0, {}}});
                else
                    switch (v[i].to) {
                        case 100:
                            shut();
                            cineAt_ = now_;
                            touched_ = now_ - 9999;
                            cine_ = true;
                            cineFrom_ = view_.ground(cam_.pos);
                            cinePpt_ = cam_.ppt;
                            cineAt_ = 0;
                            break;
                        case 101:
                            saveMode_ = true;
                            push({Sheet::Saves, {}});
                            break;
                        case 102:
                            saveMode_ = false;
                            push({Sheet::Saves, {}});
                            break;
                        case 103:
                            confirm("題名へ戻る", "いまの世界を保存して、題名の画面へ戻ります。", "戻る", [this] {
                                host_.save(SK_AUTO, 0, true);
                                host_.speed(0);
                                shut();
                                if (steer_) unfollow();
                                choose(-1);
                                tab_ = -1;
                                scr_ = Scr::Title;
                                paused_ = false;
                                to_ = view_.ground(cam_.pos);
                            });
                            break;
                        default: push({(Sheet::K)v[i].to, {}}); break;
                    }
            }
        }
        y += ch * (f32)((n + cols - 1) / cols) + u(8);
    };
    group("世界を知る", A, (int)std::size(A));
    group("記録", B, (int)std::size(B));
    group("ゲーム", C, (int)std::size(C));
    k_.close(y - at.y + u(10));
}

// ------------------------------------------------------------ 世界地図
void App::mapSheet(Rect r) {
    auto u = [&](f32 v) { return k_.u(v); };
    const vec2 at = k_.open(key("mapsh"), r);
    const f32 w = tmin(r.w - u(28), k_.tall() ? r.w : r.h - u(20));
    const Rect m{r.x + (r.w - w) * .5f, at.y + u(4), w, w * (f32)st_.h / (f32)tmax(1, st_.w)};
    k_.card(m.inset(-u(3)), 12, Color(0, 0, 0, 90), EDGE);
    k_.d.map(m, {0, 1, 1, 0}, u(9));  // 地図の行は南から北へ並ぶ
    const auto s = slow();
    auto on = [&](vec2 g) { return vec2{m.x + g.x / (f32)st_.w * m.w, m.y + (1 - g.y / (f32)st_.h) * m.h}; };
    k_.d.pushClip(m);
    std::vector<Rect> used;
    if (s) {
        for (const auto& c : s->cities) {
            const vec2 p = on(c.pos);
            k_.d.circle(p, u(c.capital ? 3.4f : 2.f), Color(8, 12, 24));
            k_.d.circle(p, u(c.capital ? 2.6f : 1.4f), c.capital ? GOLD : INK);
        }
        for (const auto& n : s->nations) {
            if (!n.cities) continue;
            const vec2 p = on(n.at);
            const f32 tw = k_.fit(n.name, 11);
            const Rect q{p.x - tw * .5f, p.y - u(7), tw, u(14)};
            bool ok = true;
            for (const Rect& e : used) ok &= !cross(e, q);
            if (!ok) continue;
            used.push_back(q);
            k_.d.text({p.x, p.y - u(6)}, n.name, u(11), mix(Color(n.c0), Color(255, 255, 255), .7f), Align::Center, 0, Color(8, 12, 24), .6f);
        }
    }
    {
        const vec2 a = on({cam_.pos.x - k_.scr.x * .5f / cam_.ppt, cam_.pos.y + k_.scr.y * .5f / cam_.ppt}),
                   b = on({cam_.pos.x + k_.scr.x * .5f / cam_.ppt, cam_.pos.y - k_.scr.y * .5f / cam_.ppt});
        Draw2D::Box q;
        q.radius = u(3);
        q.border = u(1.6f);
        q.bc = Color(255, 255, 255, 230);
        k_.d.box({a.x, a.y, b.x - a.x, b.y - a.y}, Color(255, 255, 255, 18), q);
    }
    k_.d.popClip();
    const ui::Kit::Drag g = k_.drag(key("mapdrag"), m, true);
    const u32 id = key("maptap");
    const bool tap = k_.tap(id, m);
    static vec2 tp;
    if (g.on) {
        const vec2 q{(g.p.x - m.x) / m.w * (f32)st_.w, (1 - (g.p.y - m.y) / m.h) * (f32)st_.h};
        tp = q;
        to_ = q;
        toPpt_ = cam_.ppt;
        flying_ = true;
        if (follow_) unfollow();
    }
    (void)tap;
    f32 y = m.y + m.h + u(12);
    if (s) {
        std::vector<const view::NatV*> v;
        for (const auto& n : s->nations)
            if (n.cities) v.push_back(&n);
        std::sort(v.begin(), v.end(), [](auto* a, auto* b) { return a->pop > b->pop; });
        for (const view::NatV* n : v) {
            const Rect c{r.x + u(14), y, r.w - u(28), u(38)};
            const u32 q = key("mapn", n->id);
            if (k_.tap(q, c)) {
                push({Sheet::Page, {ui::PG_NATION, n->id, 0, 0, 0, {}}});
                snd(Snd::Tap);
            }
            if (k_.held(q)) k_.card(c, 9);
            k_.d.rect({c.x + u(4), c.y + u(8), u(22), u(22)}, Color(n->c0), u(7));
            k_.d.rect({c.x + u(4), c.y + u(22), u(22), u(8)}, Color(n->c1), u(4));
            k_.icon(fmt("race_%d", n->race), {c.x + u(34), c.y + u(8), u(22), u(22)});
            k_.mid({c.x + u(64), c.y, c.w * .5f, c.h}, n->name, 13.5f, INK, Align::Left);
            k_.mid({c.x, c.y, c.w - u(6), c.h}, fmt("%s人 ・ 街%d ・ Lv%d", num(n->pop).c_str(), n->cities, n->level), 12, SUB, Align::Right);
            y += u(40);
        }
    }
    k_.close(y - at.y + u(14));
}

// 長押しの説明
void App::tip() {
    if (tip_.empty() || now_ - tipT_ > 6) return;
    if (now_ - tipT_ > .4 && touched_ > tipT_ + .4 && !k_.touching()) {
        const f64 e = tipT_;
        if (touched_ - e > .45 && now_ - touched_ > .05) {
            tipT_ = -9;
            return;
        }
    }
    auto u = [&](f32 v) { return k_.u(v); };
    const f32 a = ease((f32)(now_ - tipT_) / .16f), w = tmin(k_.scr.x - u(24), u(300));
    const size_t nl = tip_.find('\n');
    const std::string t = tip_.substr(0, nl), s = nl == std::string::npos ? "" : tip_.substr(nl + 1);
    const f32 th = s.empty() ? 0 : k_.wrap({}, s, 12.5f, w - u(28), INK, 9, false);
    const f32 h = u(38) + th + (tipPow_ >= 0 ? u(42) : 0);
    Rect r{clamp(tipAt_.x - w * .5f, u(12), k_.scr.x - w - u(12)), tipAt_.y - h - u(10) + u(8) * (1 - a), w, h};
    if (r.y < k_.safe.y + u(8)) r.y = tmin(tipAt_.y + u(24), k_.scr.y - h - u(12));
    k_.glass(r, 15, Color(26, 34, 62, 246), 16);
    k_.text({r.x + u(14), r.y + u(11)}, t, 14, GOLD, Align::Left, w - u(28));
    if (!s.empty()) k_.wrap({r.x + u(14), r.y + u(32)}, s, 12.5f, w - u(28), INK, 9);
    if (tipPow_ >= 0) {
        const bool star = std::find(cfg_.favPow.begin(), cfg_.favPow.end(), tipPow_) != cfg_.favPow.end();
        if (k_.button(
                key("tipf"), {r.x + u(12), r.y + h - u(42), w - u(24), u(32)}, star ? "よく使うから外す" : "よく使うに入れる", "star", Btn::Plain)) {
            fav(tipPow_);
            tipT_ = -9;
        }
    }
}

// ------------------------------------------------------------ 見どころカメラ
void App::cine(f32) {
    if (scr_ != Scr::Play || st_.phase != Phase::Ready || !view_.now()) {
        cine_ = false;
        return;
    }
    if (!cine_) {
        if (!cfg_.cine || !stack_.empty() || steer_ || tool_.i >= 0 || tab_ >= 0 || !conf_.title.empty() || paused_
            || now_ - touched_ < cfg_.cineWait)
            return;
        cine_ = true;
        cineFrom_ = view_.ground(cam_.pos);
        cinePpt_ = cam_.ppt;
        cineAt_ = 0;
        cineSeen_ = 0;
    }
    if (now_ < cineAt_) return;
    const auto s = slow();
    if (!s) return;
    cineAt_ = now_ + 14;
    cineNo_++;  // 次に見る所を選ぶ: 新しい大きな出来事 → 追いかけている人 → 戦い → 街 → 自然
    auto kindOf = [](const std::string& ic) {
        static const char* const W[] = {"war", "sword", "army", "rebel", "skull", "flag"};
        static const char* const N[] = {
            "beast_", "heat", "quake", "tsunami", "meteor", "wind", "storm", "virus", "plague", "tree_", "fire", "rainbow"};
        static const char* const T[] = {"house_", "civic_", "wonder_", "found", "levelup", "limitbreak", "tech", "road", "build_hand", "trade"};
        for (auto* q : W)
            if (ic.rfind(q, 0) == 0) return 3;
        for (auto* q : N)
            if (ic.rfind(q, 0) == 0) return 4;
        for (auto* q : T)
            if (ic.rfind(q, 0) == 0) return 2;
        return 1;
    };
    const int want = cfg_.cineKind;
    for (Notice& n : big_)
        if (n.at.x >= 0 && n.kind == Notice::Big && (want == 0 || kindOf(n.icon) == want)) {
            fly(n.at, k_.dp * 10);
            cineText_ = n.text;
            cineIcon_ = n.icon;
            n.at.x = -1;
            return;
        }
    const u32 h = hash32((u32)cineNo_ * 7919u + (u32)world_);
    const view::Snap& now = *view_.now();
    if ((want == 0 || want == 3) && !now.troops.empty() && (want == 3 || h % 4 == 0)) {
        const view::Troop& t = now.troops[h / 7 % now.troops.size()];
        std::string nm;
        for (const auto& q : s->nations)
            if (q.id == t.nation) nm = q.name;
        fly(t.b, k_.dp * 9);
        cineText_ = nm + (t.mode ? "の開拓団" : "の軍勢");
        cineIcon_ = t.mode ? "found" : "army";
        return;
    }
    if (want != 4 && !s->cities.empty() && !(want == 0 && h % 5 == 4)) {
        std::vector<const view::CityV*> v;
        for (const auto& c : s->cities) v.push_back(&c);
        std::sort(v.begin(), v.end(), [](auto* a, auto* b) { return a->pop > b->pop; });
        const view::CityV& c = *v[(size_t)(h % (u32)tmin<int>((int)v.size(), want == 2 ? 24 : 12))];
        fly(c.pos, k_.dp * (9.f + (f32)(h >> 9 & 3) * 1.5f));
        std::string nm;
        for (const auto& q : s->nations)
            if (q.id == c.nation) nm = q.name;
        cineText_ = c.name + (nm.empty() ? "" : " ・ " + nm) + fmt(" ・ %s人", num(c.pop).c_str());
        cineIcon_ = c.capital ? "crown" : fmt("house_%d", clamp((int)c.level, 1, 12));
        return;
    }
    for (int k = 0; k < 40; k++) {
        const u32 q = hash32(h + (u32)k * 31u);
        const vec2 g{8 + (f32)(q % 10007) / 10007.f * (f32)(st_.w - 16), 8 + (f32)(q / 10007 % 10007) / 10007.f * (f32)(st_.h - 16)};
        if (view_.height(g) < 6.6f && k < 39) continue;
        fly(g, k_.dp * 11);
        cineText_ = "人里はなれた土地";
        cineIcon_ = "tree_0";
        return;
    }
}
void App::subtitle() {
    auto u = [&](f32 v) { return k_.u(v); };
    const Rect sf = k_.safe;
    const f32 on = 1 - k_.anim(key("hud"), 0.f, 7), bh = u(26) * on;
    k_.d.rect({0, 0, k_.scr.x, bh + sf.y}, Color(4, 6, 14, 150));
    k_.d.rect({0, k_.scr.y - bh - (k_.scr.y - sf.y - sf.h), k_.scr.x, bh + k_.scr.y}, Color(4, 6, 14, 150));
    if (cineText_.empty()) return;
    const f32 t = (f32)(14 - (cineAt_ - now_)), a = sat(t * 1.6f - .6f) * sat((14 - t) * 1.6f);
    if (a <= .01f) return;
    const f32 tw = tmin(k_.fit(cineText_, 14.5f), sf.w - u(90)), w = tw + u(60), h = u(42);
    const Rect r{sf.x + (sf.w - w) * .5f, sf.y + sf.h - u(26) - h - u(18), w, h};
    k_.glass(r, 14, Color(10, 14, 28, 190).alpha(a * .75f), 10 * a);
    k_.icon(cineIcon_, {r.x + u(10), r.y + u(8), u(26), u(26)}, Color(255, 255, 255).alpha(a));
    k_.text({r.x + u(44), r.y + u(13)}, cineText_, 14.5f, INK.alpha(a), Align::Left, tw + 1);
    const view::Snap& s = *view_.now();
    k_.text({sf.x + sf.w - u(16), sf.y + u(8)}, num((f64)s.year) + "年", 13, INK.alpha(.8f), Align::Right);
    if (cineNo_ % 5 == 1)
        k_.text({k_.scr.x * .5f, k_.scr.y - tmax(u(20), (k_.scr.y - sf.y - sf.h) * .5f + u(16))}, "画面に触れると戻ります", 10.5f, SUB.alpha(a),
            Align::Center);
}

}  // namespace gb::app
