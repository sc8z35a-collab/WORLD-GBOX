// 神の力の一覧と、命令の決まり。画面はこの表を見てボタンを並べ、Cmd を 1 つ送るだけでよい
// 世界を変える本体: 大地・自然・人・恵み・災い・国 = powers.cpp / 神の手 = gift.cpp / 爆弾 = bombs.cpp
#pragma once
#include "game/sim/sim.h"

namespace gb::sim {

// ------------------------------------------------------------ 命令 (Cmd::op)。操作の記録とセーブに残るので、番号は変えない
enum Op : u16 {
    OP_NONE = 0,
    OP_POWER = 1,      // a 力 (GodPower), b 中身, c 強さ・数・大きさなど, x y 場所, r 範囲, x2 y2 もう 1 つの場所
    OP_RULE = 2,       // a ルール番号, b 選んだ物 (255 = 世界と同じに戻す), c 国 (-1 = 世界), x 種族 (-1 = なし)
    OP_PACK = 3,       // a ルールのひとまとめ 0..7
    OP_PLOT = 4,       // a くわだての uid, b 1 後押し 2 うわさを流す 3 やめさせる
    OP_IDEA = 5,       // a 住民の uid, b くわだての種類 (0 = その人が一番やりたい物)
    OP_GIFT = 6,       // a GiftClass, b 中身, c 相手の uid, x -1 = ずっと, r 1 = 動物
    OP_UNDO = 7,       // 神の手を 1 つ元に戻す
    OP_NAME = 8,       // a 0 住民 1 街 2 国 3 動物 4 世界, b 番号 (住民と動物は uid), s 新しい名前
    OP_FAV = 9,        // a uid, b 1 = 動物。お気に入りを付ける・外す
    OP_STEER = 10,     // a 0 やめる 1 住民に乗り移る 2 動物に乗り移る 3 動かす, b uid, x y 向き, c 1 = 攻撃
};

// ------------------------------------------------------------ 力の種類。セーブに残るので、番号は変えない
enum GodPower : u8 {
    GP_RAISE = 1, GP_LOWER, GP_LEVEL, GP_SHAPE, GP_ICE, GP_LAVA, GP_SEA = 8, GP_ROAD, GP_BIOME = 11, GP_ERASE, GP_SPONGE, GP_CHOP, GP_RAZE,   // 大地
    GP_SEED = 30, GP_TREE, GP_PLANT, GP_ORE, GP_FERTILE,                                                                                       // 自然
    GP_PEOPLE = 40, GP_VILLAGE, GP_BEAST = 50,                                                                                                 // 命
    GP_HEAL = 60, GP_RAIN, GP_HARVEST, GP_GOLD, GP_CALM, GP_RAINBOW, GP_WISDOM, GP_PEACE, GP_LOVE, GP_CHILD, GP_YOUTH, GP_WARD, GP_MEND, GP_HASTE,   // 恵み
    GP_WOE = 80, GP_BOLT, GP_FIRE, GP_CURSE,                                                                                                   // 災い
    GP_SKY = 90, GP_AGE,                                                                                                                       // 世界
    GP_BOMB = 100,                                                                                                                             // 爆弾 (中身 1..31)
    GP_WAR = 110, GP_TRUCE, GP_ALLY, GP_BREAK, GP_KNEEL, GP_FREE, GP_TRADE, GP_CROWN, GP_HERO, GP_CEDE, GP_ORACLE,                             // 国 (b, c に国・街・住民の番号)
};
enum class Tab : u8 { Land, Nature, Folk, Beast, Monster, Bless, Woe, Bomb, Nation, World, COUNT };
enum class Use : u8 { Brush, Tap, World, Pick };      // なぞって使う, 1 回押す, 押したらすぐ世界全体に, 相手を選ぶ
enum class Opt : u8 { None, Strength, Count, Level, Bomb };   // 使うときに選べる物: 強さ 1..5, 数, 文明レベル, 爆弾の大きさと爆発のしかた
struct PowerDef {
    u8 kind = 0; i32 arg = 0; std::string name, icon, note; Tab tab = Tab::Land; Use use = Use::Tap;
    f32 r = 0, lo = 0, hi = 0;                        // 範囲の初めの値・最小・最大 (0 = 範囲なし)
    Opt opt = Opt::None; std::string badge;           // badge: 右下に重ねる小さな絵
};
const std::vector<PowerDef>& powers();                // 画面に並べる順
extern const char* const TAB_NAME[(int)Tab::COUNT];

// 爆弾 31 種
constexpr int BOMBS = 31;
struct BombDef { const char* name; const char* note; u8 cls; f32 r, dmg; };   // cls: 1 火と衝撃 2 自然の力 3 地形 4 未来とふしぎ / r, dmg: 大きさ 3 のとき
const BombDef& bombDef(int kind);                     // 1..31
extern const f32 BOMB_DMG[6], BOMB_R[6];              // 大きさ 1..5 の倍率

// 神の手
enum GiftClass : u8 { GC_TRAIT, GC_POWER, GC_ARM, GC_SHIELD, GC_WEAR, GC_BOMB, GC_STATUS, GC_ALL, GC_CLEAR };   // 特性, 生き物の力, 武器, 盾, 装備, 爆弾, 状態, 全部同時に使う, 全部取り上げる
struct SmallDef { const char* name; const char* icon; const char* note; };
extern const SmallDef CREATURE_POWER[CREATURE_POWERS], STATUS_DEF[STATUSES];
constexpr int armId(int kind, int mat, int qual = 0, int mod = 0) { return kind | mat << 8 | qual << 16 | mod << 24; }   // GC_ARM の中身
constexpr int wearId(int slot, int item) { return slot << 8 | item; }                                                     // GC_WEAR の中身。slot: 0 服 1 帽子 2 背中
extern const char* const TREE_NAME[art::TREES];

// 円の中のタイルを順に渡す。f(t, x, y, d)  d: 0 = 中心, 1 = 端
template <class Fn> void disc(const World& w, vec2 at, f32 r, Fn f) {
    const int R = (int)std::ceil(r), cx = (int)std::floor(at.x), cy = (int)std::floor(at.y);
    for (int y = cy - R; y <= cy + R; y++) for (int x = cx - R; x <= cx + R; x++) {
        if (!w.in(x, y)) continue; const f32 d = std::sqrt(dist2({(f32)x + .5f, (f32)y + .5f}, at)) / tmax(.5f, r);
        if (d <= 1.f || (x == cx && y == cy)) f(w.at(x, y), x, y, tmin(d, 1.f));
    }
}

}  // namespace gb::sim
