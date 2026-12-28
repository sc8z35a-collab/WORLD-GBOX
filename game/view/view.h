// 描画側: 届いた写しの間を実時間でなめらかに補い、1 画面ぶんの場面を作る。Sim には触れない
#pragma once
#include <deque>

#include "game/view/snap.h"

namespace gb::view {

struct Look {                       // 見え方の設定。世界の計算には使わない
    int sky = 0;                    // 0 ふつう 1 いつも昼 2 いつも夜景
    int amount = 2;                 // 粒子の量 0..2
    bool calm = false;              // 点滅とゆれを弱くする
    f32 border = .8f, fill = .10f;  // 国境の線と、国の色の濃さ
    int nation = -1;                // 目立たせる国
};
struct Pick {
    enum K : u8 { None, Man, Beast } kind = None;
    u32 uid = 0;
    vec2 pos;
    f32 z = 0;
};
struct Pop {
    vec2 at;
    f32 z = 0, t = 0, life = 1.6f, px = 22;
    const char* icon = "";
    u32 col = 0xffffff;
};  // 頭の上に浮かんで消える印。画面の部品として描く
struct Land {
    f32 water = 0, shore = 0, tree = 0, lava = 0, snow = 0, sand = 0, fire = 0, lamp = 0;
};  // 画面の真ん中あたりの様子 0..1 (環境音に使う)
struct Mark {
    vec2 at;
    f32 z = 0;
    const char* icon = "";
    f32 frac = -1;
    u32 col = 0xffffff;
};  // その場にずっと出す印 (お気に入り・体力)

class Viewer {
public:
    void reset(int w, int h);
    void push(std::shared_ptr<const Snap> s) { queue_.push_back(std::move(s)); }
    void take(const render::ChunkTiles& c);                                          // 地面の高さを覚える
    void take(const Statics& s);                                                     // 区切りの光と煙のもと
    void frame(f64 now, f32 dt, vec2 screen, const Look& look, render::Scene& out);  // out.cam を見て、残りを埋める

    // 見える範囲
    static ViewReq request(const render::Camera& cam, vec2 screen, int cw, int ch, int topLevel);
    // 画面 → 投影面 → 地面と相手
    static vec2 plane(const render::Camera& cam, vec2 screen, vec2 px) {
        return {cam.pos.x + (px.x - screen.x * .5f) / cam.ppt, cam.pos.y - (px.y - screen.y * .5f) / cam.ppt};
    }
    static vec2 pixel(const render::Camera& cam, vec2 screen, vec2 p) {
        return {(p.x - cam.pos.x) * cam.ppt + screen.x * .5f, screen.y * .5f - (p.y - cam.pos.y) * cam.ppt};
    }
    vec2 lift(vec2 at, f32 z) const { return {at.x, at.y + z * zs_}; }  // 地面の点 → 投影面
    vec2 ground(vec2 p) const;                                          // 投影面 → 一番手前の地面
    f32 height(vec2 at) const {
        const int x = (int)at.x, y = (int)at.y;
        return x < 0 || y < 0 || x >= w_ || y >= h_ || z_.empty() ? 0.f : (f32)z_[(size_t)(y * w_ + x)] / 16.f;
    }
    Pick pick(vec2 p, f32 slack) const;  // 一番手前の人か動物。slack: 指の太さ (タイル)
    bool follow(vec2& p) const;          // 追いかけている相手の、いまの投影面の位置

    const Snap* now() const { return cur_.get(); }
    Land around() const;
    f32 nightK() const { return night_; }
    vec2 lo() const { return lo_; }
    vec2 hi() const { return hi_; }  // lo, hi: 見えている投影面の範囲
    bool ready() const { return cur_ != nullptr; }
    vec2 shake() const { return shakeAt_; }
    std::vector<Pop> pops;
    std::vector<Mark> marks;
    std::vector<sim::FxEv> heard;  // heard: この画面で始まった出来事 (音と手ごたえに使う)
    f32 jolt = 0;                  // この画面で起きた強い衝撃 0..1

private:
    struct Pt {
        vec2 p, v;
        f32 z = 0, vz = 0, age = 0, life = 1, s0 = .1f, s1 = .1f, asp = 1, rot = 0, vr = 0, grav = 0, drag = 0, glow = 1, depth = 0, floor = -1e9f;
        u32 col = 0xffffffff;
        u8 kind = 0, fade = 0;
        u16 seed = 0;
    };
    struct Flash {
        vec2 p;
        f32 r, k, t, life;
        u32 col;
    };  // しばらく光る灯り
    struct Wave {
        vec2 p;
        f32 t, life, r, k;
    };  // 画面のゆがみ
    struct Riser {
        vec2 p;
        f32 z, vz, t, p0;
    };  // 上がっていくロケット
    struct Zap {
        vec2 p;
        f32 z, t, k;
        u32 seed;
    };  // 落ちた雷

    Pt& pt(render::PK k, vec2 p, f32 z, f32 life, f32 s0, f32 s1, u32 col, f32 glow = 1);
    void fx(const sim::FxEv& e);
    void burst(render::PK k, int n, vec2 p, f32 z, f32 v, f32 up, f32 life, f32 size, u32 col, u32 col2, f32 glow, f32 grav);
    void smoke(int n, vec2 p, f32 z, f32 size, f32 life, u32 col, f32 rise);
    void light(vec2 p, f32 r, f32 k, u32 col) {
        if (lit_ < 640 && k > .01f) {
            lit_++;
            out_->lights.push_back({p, render::half2(r, k), colf(col)});
        }
    }
    static u32 colf(u32 hex, f32 a = 1) { return (Color(hex).packed() & 0xffffffu) | (u32)(sat(a) * 255.f + .5f) << 24; }
    bool turn(f64 rate, u32 seed) const {
        const f64 q = (f64)h01(seed) * 31.0;
        return std::floor(clock_ * rate + q) != std::floor((clock_ - dt_) * rate + q);
    }  // 平均 rate 回/秒 で true
    void men(f32 t);
    void beasts(f32 t);
    void flies(f32 t);
    void perils(f32 t);
    void peril(const Peril& q, vec2 at, f32 z, f32 t);
    void flames();
    void emits();
    void stepParts();
    void weather(const Look& look, f32 t);
    void clouds(vec2 at, f32 r, f32 z, u32 col, u32 seed, f32 a, int n);
    void body(const Man& m, vec2 at, f32 z, int hide, f32 t);
    void orbit(int k, vec2 at, f32 z, f32 sc, u32 seed);
    bool seen(vec2 p, f32 pad) const { return p.x > lo_.x - pad && p.y > lo_.y - pad && p.x < hi_.x + pad && p.y < hi_.y + pad; }

    int w_ = 0, h_ = 0;
    std::vector<u8> z_;
    std::vector<std::vector<Emit>> em_;
    std::vector<Land> land_;  // land_: 区切りごとの様子
    std::deque<std::shared_ptr<const Snap>> queue_;
    std::shared_ptr<const Snap> cur_;
    std::vector<u8> hit_, hitB_;
    render::Scene* out_ = nullptr;
    Rng r_{0x51ab7e11u};
    std::vector<Pt> pts_;
    std::vector<Flash> flash_;
    std::vector<Wave> wave_;
    std::vector<Riser> rise_;
    std::vector<Zap> zap_;
    f64 clock_ = 0;
    f32 dt_ = 0, t_ = 1, zs_ = 1, ppt_ = 24, rate_ = 1, night_ = 0, windowOn_ = 0, shakeK_ = 0, white_ = 0, wet_ = 0, dayK_ = 1, rain_ = 0,
        storm_ = 0, smog_ = 0, cold_ = 0, tintK_ = 0, keep_ = 1;
    vec3 tint_{1, 1, 1};
    vec2 lo_, hi_, shakeAt_;
    int lit_ = 0, room_ = 6000;
    bool calm_ = false, coarse_ = false;
};

}  // namespace gb::view
