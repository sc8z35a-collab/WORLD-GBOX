// 経路探索: 近くは窓つき A*、遠くは 16x16 の区域グラフ
#pragma once
#include "game/sim/sim.h"

namespace gb::sim {

class Paths {
public:
    explicit Paths(Sim& s) : s_(s) {}
    void rebuild();                                             // 区域と陸続きの番号を作り直す
    int island(int x, int y) const { return s_.w.in(x, y) && !reg_.empty() ? comp_[(size_t)reg_[(size_t)(y * s_.w.w + x)]] : -1; }
    bool clear(vec2 a, vec2 b) const;                           // まっすぐ歩けるか
    int local(vec2 a, vec2 b, bool water, u16* px, u16* py, int cap);  // 経由点の数。0 = 見つからない
    bool regions(vec2 a, vec2 b, bool water, std::vector<ivec2>& out);
    bool walk(int i) const { const World& w = s_.w; return w.land(i); }
    int count = 0;
private:
    static constexpr int CL = 16, WIN = 128;
    Sim& s_;
    std::vector<u32> reg_; std::vector<i32> comp_; std::vector<u8> kind_; std::vector<ivec2> cen_; std::vector<std::vector<u32>> adj_;
    std::vector<u32> stamp_; std::vector<f32> g_; std::vector<u8> from_; u32 gen_ = 0;
    std::vector<u32> rs_; std::vector<f32> rg_; std::vector<i32> rf_; u32 rgen_ = 0;
    std::vector<std::pair<f32, i32>> heap_;
};

}  // namespace gb::sim
