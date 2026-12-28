// 画面の部品。毎フレーム描き直し、押せる四角を覚えておく。指を下ろしたら、前のフレームの四角を手前から調べて相手を決める
// 大きさは dp (1/160 インチ) で書き、u() で画素に直す
#pragma once
#include <functional>
#include <unordered_map>

#include "game/art/art_ids.h"
#include "game/render/ui_draw.h"
#include "game/ui/doc.h"

namespace gb::ui {

using render::Align;
using render::Draw2D;
using render::Rect;
using render::Sym;

namespace th {  // 色の決まり
constexpr Color INK{238, 243, 255}, SUB{172, 187, 218}, FAINT{122, 138, 174}, DARK{18, 24, 42}, GOLD{255, 208, 104}, CYAN{110, 214, 246},
    RED{255, 122, 116}, GREEN{136, 226, 150}, PINK{255, 160, 200}, VIO{198, 168, 255};
constexpr Color CARD{255, 255, 255, 15}, CARD2{255, 255, 255, 26}, EDGE{255, 255, 255, 34}, GLASS{15, 21, 41, 176}, SHEET{14, 20, 38, 226},
    VEIL{6, 9, 20, 150};
}

constexpr u32 key(std::string_view s, i64 a = 0, i64 b = 0) {
    u32 h = 2166136261u;
    for (char c : s) h = (h ^ (u8)c) * 16777619u;
    h = hash32(h ^ (u32)a * 0x9e3779b9u ^ (u32)((u64)a >> 32));
    h = hash32(h + (u32)b * 0x85ebca6bu);
    return h ? h : 1u;
}

enum class Btn : u8 { Plain, Gold, Cyan, Red, Ghost };

class Kit {
public:
    Draw2D d;
    vec2 scr;
    Rect safe;
    f32 dp = 2.75f;
    f64 now = 0;
    f32 dt = 0;
    bool calm = false;                                 // safe: 切り欠きや操作の帯をよけた四角 / calm: 動きをひかえめに
    std::function<const art::SpriteDef*(int)> sprite;  // 絵の番号 → アトラスの中の場所
    bool tall() const { return scr.y >= scr.x; }
    f32 u(f32 v) const { return v * dp; }

    void begin(vec2 screen, Rect safe, f32 dp, f64 now, f32 dt);
    void end();

    // ---- 指。true = 画面の部品が受けとった (世界の操作には回さない)
    bool down(int id, vec2 p);
    bool move(int id, vec2 p);
    bool up(int id, vec2 p);
    void cancel();
    bool touching() const { return !fingers_.empty(); }
    int taps = 0;  // このフレームで押された数 (音と手ごたえに使う)

    // ---- 押せる四角
    bool tap(u32 id, Rect r);                             // 押して離したら true
    bool held(u32 id) const;                              // いま押している
    bool longTap(u32 id);                                 // 長く押した瞬間
    void wall(Rect r) { hits_.push_back({r, 0, Wall}); }  // 下へ通さない板
    struct Drag {
        bool on = false, first = false;
        vec2 p, d;
    };
    Drag drag(u32 id, Rect r, bool any = false);  // なぞれる四角。any: 縦横どちらへも動かせる (地図・家系図)
    // ---- すべらせる四角。open から close までの中は、はみ出した所が切れる
    vec2 open(u32 id, Rect r, bool side = false);  // 戻り値 = 中身を置き始める左上
    void close(f32 content);                       // content: 中身の長さ
    void scrollTo(u32 id, f32 at) { scrolls_[id].goal = at; }
    f32 scrollAt(u32 id) { return scrolls_[id].at; }
    bool shown(f32 y0, f32 y1) const {
        const Rect c = d.clip();
        return y1 >= c.y && y0 <= c.y + c.h;
    }

    // ---- 動き
    f32 anim(u32 id, f32 to, f32 speed = 14, f32 from = -1e9f);  // なめらかに近づく値

    // ---- 描く
    f32 text(vec2 p, std::string_view s, f32 sp, Color c, Align a = Align::Left, f32 maxW = 0) { return d.text(p, s, u(sp), c, a, maxW); }
    f32 mid(Rect r, std::string_view s, f32 sp, Color c, Align a = Align::Center) { return d.textMid(r, s, u(sp), c, a); }
    f32 wrap(vec2 p, std::string_view s, f32 sp, f32 w, Color c, int maxLines = 99, bool draw = true) {
        return (f32)d.textWrap(p, s, u(sp), w, c, 1.42f, maxLines, draw) * u(sp) * 1.42f;
    }  // 戻り値 = 高さ
    f32 fit(std::string_view s, f32 sp) { return d.width(s, u(sp)); }
    void glass(Rect r, f32 radius, Color c = th::GLASS, f32 shadow = 12);  // すりガラスの板
    void card(Rect r, f32 radius = 12, Color c = th::CARD, Color edge = {0, 0, 0, 0});
    void icon(std::string_view name, Rect r, Color c = {255, 255, 255}, bool gray = false);  // "s:番号" は絵をそのまま描く。"f:色:色:柄" は国の旗
    void flag(Rect r, u32 c0, u32 c1, int design, f32 alpha = 1);
    bool hasIcon(std::string_view name) const { return name.rfind("s:", 0) == 0 || name.rfind("f:", 0) == 0 || d.icon(name) >= 0; }
    void art(int spr, Rect r, u32 dye, int team, f32 alpha = 1, bool flip = false);  // 絵を四角に収める
    void look(Rect r, const Look& l, f32 alpha = 1);                                 // 人・動物・建物の姿
    void bar(Rect r, f32 v, Color c, Color back = {255, 255, 255, 26});
    void ring(Rect r, f32 v, Color c) { d.arc(r.center(), r.w * .5f, u(3), v, c, {255, 255, 255, 30}); }

    // ---- 組み立てた部品
    bool button(
        u32 id, Rect r, std::string_view text, std::string_view icon = {}, Btn kind = Btn::Plain, bool on = false, bool can = true, f32 sp = 13);
    bool round(u32 id, Rect r, Sym s, Color c = th::INK, bool back = true);
    bool roundIcon(u32 id, Rect r, std::string_view icon, bool on = false);
    bool toggle(u32 id, Rect r, bool v);                                                       // 押されたら true
    bool slider(u32 id, Rect r, f32& v, f32 lo, f32 hi, Color c = th::CYAN, f32 step = 0);     // 変わったら true
    int segment(u32 id, Rect r, const std::vector<std::string>& names, int sel, f32 sp = 12);  // 押された番号 (-1 = なし)
    f32 chipW(std::string_view text, bool icon, f32 sp = 12) { return u(icon ? 34.f : 20.f) + d.width(text, u(sp)); }
    bool chip(u32 id, Rect r, std::string_view text, std::string_view icon, u32 col, bool on, f32 sp = 12, bool can = true);

private:
    enum Kind : u8 { Wall, Tap, Slide, Pan, ScrollY, ScrollX };
    struct Hit {
        Rect r;
        u32 id;
        Kind k;
    };
    struct Finger {
        int id;
        vec2 p0, p, q;
        f64 t0;
        u32 press = 0, drag = 0, sy = 0, sx = 0;
        bool pan = false, gone = false, wide = false;
        u8 mode = 0;
        vec2 v;
        f64 tv = 0;
    };  // mode 0 まだ決まらない 1 すべらせる(縦) 2 すべらせる(横) 3 なぞる / gone: もう押したことにしない
    struct Scroll {
        f32 at = 0, v = 0, size = 0, view = 0, goal = -1;
        bool held = false;
        f64 seen = 0, moved = -9;
    };
    Rect cut(Rect r) const;
    std::vector<Hit> hits_, last_;
    std::vector<Finger> fingers_;
    std::unordered_map<u32, Scroll> scrolls_;
    struct Anim {
        f32 v;
        f64 seen;
    };
    std::unordered_map<u32, Anim> anims_;
    struct Open {
        u32 id;
        Rect r;
        bool side;
    };
    std::vector<Open> open_;
    std::vector<u32> clicks_, longs_;
    u32 long_ = 0;
    struct DragV {
        u32 id = 0;
        vec2 p, d;
        bool on = false, first = false;
    };
    std::vector<DragV> drags_;
};

}  // namespace gb::ui
