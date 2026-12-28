// 情報の画面の中身。計算の側が作り (pages.cpp)、画面の側は 1 つの仕組みで並べて描く
// 画面の側は Sim に触れない。押されたら Act を見て、ページを移るか、命令を 1 つ送る
#pragma once
#include "engine/core/base.h"

namespace gb::ui {

enum class Go : u8 {
    None,
    Page,    // op = ページの種類, a b c
    Tab,     // いまのページの切りかえ: a
    Cmd,     // 世界への命令 (sim::Cmd と同じ並び)
    Look,    // カメラを x, y へ
    Follow,  // カメラで追いかける: a = uid, b = 1 で動物
    Name,    // 名前を変える: op 0 住民 1 街 2 国 3 動物 4 世界, a = 番号, s = いまの名前
    Steer,   // 乗り移る: a = uid, b = 1 で動物
    Scope,   // ルールの広さ: a 0 世界 1 種族 2 国, b 番号
    Lapse,   // タイムラプスを見る
};
struct Act {
    Go go = Go::None;
    u16 op = 0;
    i32 a = 0, b = 0, c = 0;
    f32 x = 0, y = 0, r = 0;
    std::string s;
};

enum Page : u8 {
    PG_NONE,
    PG_MAN,
    PG_BEAST,
    PG_CITY,
    PG_NATION,
    PG_HOUSE,
    PG_TILE,
    PG_ARMY,  // 相手 1 つ
    PG_WORLD,
    PG_NATIONS,
    PG_CITIES,
    PG_PEOPLE,
    PG_LOG,
    PG_EVENT,
    PG_STATS,
    PG_PLOTS,
    PG_PLOT,
    PG_WARS,
    PG_CULTS,
    PG_FAITHS,
    PG_RUINS,
    PG_COLONIES,  // 世界
    PG_FAMILY,
    PG_NEWS,
    PG_RULES,
    PG_ROADS,
    PG_GIFT,
    PG_LEVELS,
    PG_WILD,
    PG_WONDERS,
    PG_IDEA,
    PAGES
};
struct PageReq {
    u8 kind = PG_NONE;
    i32 a = 0, b = 0, c = 0;
    int tab = 0;
    std::string q;
    bool operator==(const PageReq&) const = default;
};

// 人・動物・建物の絵
struct Look {
    enum K : u8 { None, Man, Spr } kind = None;
    bool child = false;
    u8 race = 0, sex = 0, outfit = 0, hair = 0, beard = 255, hat = 255, held = 255, back = 255;
    u32 dye = 0;
    u16 team = 0;
    i32 spr = -1;
    bool gray = false;  // gray: 亡くなった人
};

inline std::string flagIcon(u32 c0, u32 c1, int design) { return fmt("f:%06x:%06x:%d", c0, c1, design); }  // 国の旗。絵の名前としてどこでも使える

enum class Bk : u8 {
    Head,     // 上の大きな見出し: 絵, text, sub, chips (印)
    Title,    // 区切りの見出し: icon, text, val, act
    Text,     // 文章。v = 1 なら弱い色。icon があれば左に置く
    Row,      // 値の行: icon, text, val, act
    Bar,      // 棒: icon, text, val, v = 0..1, col
    Chips,    // 小さな札の並び
    Item,     // 一覧の 1 行: 絵か icon, text, sub, val, act。v >= 0 なら下に細い棒
    Buttons,  // ボタンの並び: chips
    Tabs,     // ページの中の切りかえ: chips (on = 選択中)
    Choice,   // 選ぶ設定: text, sub, chips (on = いまの答え)
    Grid,     // 絵のます目: chips (icon + 小さな文字、on = 持っている)
    Graph,    // 折れ線: lines。v, w = 左端と右端の年
    Tree,     // 家系図: nodes
    Quote,    // 今の考え: 吹き出し
    Search,   // 名前でさがす: text = いまの言葉
    Space,
};
struct Chip {
    std::string icon, text;
    u32 col = 0;
    bool on = false;
    Act act;
    std::string sub;
};
struct Line {
    std::string name;
    u32 col = 0xffffff;
    std::vector<f32> v;
};
struct Node {
    Look look;
    std::string name, sub;
    Act act;
    f32 x = 0, y = 0;
    i32 up = -1, up2 = -1, mate = -1;
    bool me = false;
};  // up, up2: 親の番号 / mate: 結婚相手の番号
struct Block {
    Bk k = Bk::Text;
    std::string icon, text, sub, val;
    f32 v = -1, w = 0;
    u32 col = 0;
    Act act;
    Look look;
    std::vector<Chip> chips;
    std::vector<Line> lines;
    std::vector<Node> nodes;
};
struct Doc {
    PageReq req;
    bool ok = true;
    std::string title;
    u32 col = 0;
    std::vector<Block> blocks;
    i64 tick = 0;
    bool hasAt = false;
    vec2 at;
    u32 uid = 0;
    bool beast = false;  // 場所のあるページは、上に「見に行く」「追いかける」を出す
};

}  // namespace gb::ui
