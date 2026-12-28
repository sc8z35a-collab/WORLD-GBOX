// 世界のタイルを描画用の配列へ変換する
#pragma once
#include "game/render/scene.h"
#include "game/world/world.h"

namespace gb::view {

void buildTiles(const World& w, int cx, int cy, render::ChunkTiles& out);
// 木・小物・作物。建物は sim 側が後から足す
void buildNature(const World& w, int cx, int cy, std::vector<render::Inst>& out);
int hideAt(const World& w, f32 x, f32 y, int z16);               // 手前の丘に隠れる高さ (1/16 タイル)
int coldAt(const World& w, int x, int y);                        // 0..255
inline int cold15(int cold) { return (cold * 15 + 127) / 255; }  // 絵 1 つが持つ 16 段階の寒さ。地面の雪とずれないように四捨五入する
extern u32 (*tileTint)(const World&, int i);                     // 建物などの遠景色 (0 = なし)

}  // namespace gb::view
