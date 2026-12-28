// 経路探索: 近くは窓つき A*、遠くは 16x16 の区域グラフ
// 作業用の配列はレーン (並列の持ち場) ごとに分かれているので、同時に何本でも探せる
#pragma once
#include "game/sim/sim.h"

namespace gb::sim {

class Paths {
public:
    explicit Paths(Sim& s) : s_(s) {}
    void rebuild();  // 区域と陸続きの番号を作り直す
    int island(int x, int y) const { return s_.w.in(x, y) && !reg_.empty() ? comp_[(size_t)reg_[(size_t)(y * s_.w.w + x)]] : -1; }
    bool clear(vec2 a, vec2 b) const;                                                // まっすぐ歩けるか
    int local(vec2 a, vec2 b, bool water, u16* px, u16* py, int cap, int lane = 0);  // 経由点の数。0 = 見つからない
    bool regions(vec2 a, vec2 b, bool water, std::vector<ivec2>& out, int lane = 0);
    bool ready() const { return !reg_.empty() && !s_.regDirty; }
private:
    static constexpr int CL = 16, WIN = 128;
    Sim& s_;
    std::vector<u32> reg_;
    std::vector<i32> comp_;
    std::vector<u8> kind_;
    std::vector<ivec2> cen_;
    std::vector<std::vector<u32>> adj_;
    struct Lane {
        std::vector<u32> stamp;
        std::vector<f32> g;
        std::vector<u8> from;
        u32 gen = 0;
        std::vector<u32> rs;
        std::vector<f32> rg;
        std::vector<i32> rf;
        u32 rgen = 0;
        std::vector<std::pair<f32, i32>> heap;
    };
    std::vector<Lane> lane_{16};
};

}  // namespace gb::sim
