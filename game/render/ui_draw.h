// UI の描画部品 (板・文字・アイコン・線)。1 フレームぶんの配列を作り、まとめて 1 回で描く
#pragma once
#include <unordered_map>

#include "engine/core/base.h"
#include "engine/core/jobs.h"

namespace gb::render {

constexpr int PICS = 1024;  // 小さな絵の置き場の一辺
struct UiPrim {
    vec4 rect, uv;
    u32 c0 = 0, c1 = 0, c2 = 0, kind = 0;
    vec4 clip;
};
static_assert(sizeof(UiPrim) == 64);

struct Rect {
    f32 x = 0, y = 0, w = 0, h = 0;
    bool has(vec2 p) const { return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h; }
    Rect inset(f32 k) const { return {x + k, y + k, w - 2 * k, h - 2 * k}; }
    Rect inset(f32 kx, f32 ky) const { return {x + kx, y + ky, w - 2 * kx, h - 2 * ky}; }
    vec2 center() const { return {x + w * .5f, y + h * .5f}; }
};

// 距離場の文字アトラス。
// 1 字の形を作るのに数ミリ秒かかるので、画面で使う字は組み立てのときに全部作っておく (tools/gbox font)。
// 作り置きにない字 (人が打った名前など) だけを、その場で作って下の空きに足す。
class Font {
public:
    bool load(const u8* data, size_t n, std::span<const u8> baked = {});
    std::vector<u8> bake(std::span<const u32> cps, JobSystem& js);  // 作り置きのファイルの中身を作る
    const std::string& made() const { return made_; }               // その場で作った字
    struct Glyph {
        f32 u0 = 0, v0 = 0, u1 = 0, v1 = 0, ox = 0, oy = 0, w = 0, h = 0, adv = 0;
        bool ok = false;
    };  // 寸法は em 単位
    const Glyph& glyph(u32 cp);
    f32 ascent = .88f, descent = -.12f;
    static constexpr int W = 2048, H = 3072, EM = 44, PAD = 7;
    std::vector<u8> pix;         // R8 W x H
    int dirty0 = H, dirty1 = 0;  // 転送が必要な行
private:
    std::unique_ptr<struct FontImpl, void (*)(struct FontImpl*)> f_{nullptr, nullptr};
    std::vector<u8> data_;
    std::unordered_map<u32, Glyph> map_;
    int x_ = 1, y_ = 1, row_ = 0;
    int fixed_ = 1;  // 作り置きの行はここまで
    std::string made_;
    struct Shape {
        Glyph g;
        int w = 0, h = 0;
        std::vector<u8> px;
    };
    Shape shape(u32 cp) const;
    bool put(Shape& s);  // 空きに置く。入らなければ false
};

u32 nextCp(const char*& p);  // UTF-8 を 1 文字進める

enum class Align : u8 { Left, Center, Right };
enum class Sym : u8 { Play, Pause, Close, Plus, Minus, Check, Menu, Right, Left, Down, Up, Fast, Star, Stop };

class Draw2D {
public:
    std::vector<UiPrim> prims;
    Font* font = nullptr;
    struct IconInfo {
        int layer;
        f32 u0, v0, u1, v1;
    };
    std::unordered_map<std::string, int> iconIndex;
    std::vector<IconInfo> icons;

    void begin(f32 w, f32 h) {
        prims.clear();
        clips_.assign(1, vec4{0, 0, w, h});
    }
    void pushClip(Rect r);
    void popClip() {
        if (clips_.size() > 1) clips_.pop_back();
    }
    Rect clip() const {
        auto& c = clips_.back();
        return {c.x, c.y, c.z - c.x, c.w - c.y};
    }

    struct Box {
        f32 radius = 0, border = 0, shadow = 0, glass = 0;
        Color bc{255, 255, 255, 40};
        bool gloss = false;
    };
    void box(Rect r, Color top, Color bottom, const Box& b);
    void box(Rect r, Color c, const Box& b) { box(r, c, c, b); }
    void rect(Rect r, Color c, f32 radius = 0) {
        Box b;
        b.radius = radius;
        box(r, c, c, b);
    }
    f32 text(vec2 p, std::string_view s, f32 px, Color c, Align a = Align::Left, f32 maxW = 0, Color outline = {0, 0, 0, 0},
        f32 ow = 0);  // p.y = 上端。戻り値は幅。ow = ふちの太さ 0..1
    f32 textMid(Rect r, std::string_view s, f32 px, Color c, Align a = Align::Center, Color outline = {0, 0, 0, 0}, f32 ow = 0);  // 上下中央
    int textWrap(vec2 p, std::string_view s, f32 px, f32 w, Color c, f32 lineH = 1.35f, int maxLines = 99, bool draw = true);     // 行数を返す
    f32 width(std::string_view s, f32 px);
    int icon(std::string_view name) const {
        auto it = iconIndex.find(std::string(name));
        return it == iconIndex.end() ? -1 : it->second;
    }
    void icon(int id, Rect r, Color c = {255, 255, 255}, bool gray = false);
    void icon(std::string_view name, Rect r, Color c = {255, 255, 255}, bool gray = false) { icon(icon(name), r, c, gray); }
    void line(vec2 a, vec2 b, f32 w, Color c);
    void circle(vec2 c, f32 r, Color col);
    void arc(vec2 c, f32 r, f32 thick, f32 frac, Color on, Color off);
    void sym(Sym s, Rect r, Color c);
    void map(Rect r, vec4 uv, f32 radius);
    void sprite(Rect r, int layer, vec4 px, u32 dye, u32 team, f32 alpha = 1);
    void pic(Rect r, vec4 px, f32 radius = 0, f32 alpha = 1);  // Renderer::picture で入れた絵。px: 置き場の中の画素 (x0, y0, x1, y1)
private:
    std::vector<vec4> clips_{vec4{0, 0, 1e9f, 1e9f}};
};

}  // namespace gb::render
