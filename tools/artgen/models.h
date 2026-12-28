#pragma once
#include "tools/artgen/vox.h"

namespace gb::vox {

// 種族ごとの建築様式
struct Style {
    u32 wood, woodD, stone, plaster, brick, thatch, roof, metal, accent, cloth, glass, modern, modern2, neon;
    int roofShape;  // 0 切妻 1 葉反り 2 寄棟石 3 とんがり 4 陸屋根 5 反り屋根 6 貝ドーム 7 機械
    int tent;
    f32 teamRoof;  // 屋根の国色の強さ
};
const Style& styleOf(int race);

struct Kit {  // 素材一式
    Grid& g;
    const Style& s;
    int race;
    M wood, woodD, stone, stoneD, plaster, brick, thatch, roof, roofPlain, ridge, metal, metalD, accent, cloth, cloth2, glass, winLit, modern,
        modern2, concrete, dark, white, neon, neonW, green, greenB, soil, gold, asphalt, water, bone, trim, doorM, curtain;
    // 後から必要になったときだけ作る素材 (1 モデル 255 素材の上限を守る)
    M pv = 0, rail = 0, fire1 = 0, fire2 = 0, flowerA = 0, flowerB = 0, lamp = 0, gl = 0, shell = 0, teamP = 0, crystalM_ = 0, fall = 0;
    Kit(Grid& gr, int race);
    M solarM();
    M railM();
    M fireM(int i);
    M flower(int i);
    M glassWall();  // カーテンウォール (種族ごとの割付)
    M shellM();     // 未来建築の外板
    M teamPanel();  // 国色の外板
    M crystalM();   // 発光結晶
    M waterfall();
};

// 番号 → 種類と引数
enum class Cat : u8 { House, Civic, Wonder, Tree, Prop, Crop, Vehicle, Beast, Body, Hair, Hat, Held, Back };
struct Key {
    Cat cat;
    int a = 0, b = 0, c = 0, d = 0, e = 0;
};
Key decode(int sprite);

struct ModelInfo {
    vec3 lo, hi;
};
ModelInfo spriteBounds(int sprite);            // 事前に必要な範囲
void buildSprite(Grid& g, int sprite, f32 R);  // art_ids の番号からモデルを作る
int spritePpt(int sprite, bool hd);            // 画素密度
RenderOpts spriteOpts(int sprite, bool hd);
f32 spriteR(int sprite, bool hd);  // ボクセルの細かさ

void house(Kit& k, int lv, int var);
void richHouse(Kit& k, int lv);  // D 型 (裕福な家)
void civic(Kit& k, art::Civic c, int tier);
void wonder(Kit& k, art::Wonder w);
void tree(Grid& g, art::Tree t, int var);
void prop(Grid& g, art::Prop p);
void crop(Grid& g, art::Crop c, int stage);
void vehicle(Grid& g, art::Vehicle v, int dir);
void body(Grid& g, int race, int sex, art::Outfit o, art::Dir dir, int frame);
void hair(Grid& g, int race, int style, art::Dir dir);
void hat(Grid& g, int race, art::Hat h, art::Dir dir);
void held(Grid& g, art::Held h, art::Dir dir, int pose);
void back(Grid& g, art::Back b, art::Dir dir);
void beast(Grid& g, art::Beast b, art::Dir dir, int frame);
ModelInfo beastBounds(art::Beast b);
bool isBoss(art::Beast b);
ModelInfo vehicleBounds(art::Vehicle v);

// 地面素材: size x size の albedo(RGBA, a=高さ) と normal(RGBA: nx, ny, rough, emis)
void groundTexture(art::Ground gr, int size, int tiles, bool hd, std::vector<u32>& alb, std::vector<u32>& nrm);
const char* groundName(int gr);

// アイコン
int iconCount();
const char* iconName(int i);
void renderIconById(int i, int size, std::vector<u32>& out);
// 昼の照明で 1 画素を合成 (一覧の確認とアイコン用)
u32 litPixel(const SpriteImg& s, int x, int y, u32 bg, vec3 team, vec3 dye1, vec3 dye2, vec3 hairC, vec3 skinC);

}  // namespace gb::vox
