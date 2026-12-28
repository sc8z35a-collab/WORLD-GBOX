// 世界の地面。タイルごとの配列だけを持ち、住民や国は game/sim が持つ
#pragma once
#include "engine/core/base.h"
#include "engine/core/jobs.h"
#include "game/art/art_ids.h"

namespace gb {

constexpr int ZONE = 4;    // 領土の単位 (タイル)
constexpr int SEA0 = 100;  // 標準の海面
constexpr int H_HILL = 150, H_MOUNT = 188, H_PEAK = 224;

enum class Biome : u8 {
    Barren,
    Plain,
    Forest,
    Birch,
    Savanna,
    Jungle,
    Desert,
    RedDesert,
    Swamp,
    Tundra,
    Meadow,
    Autumn,
    Blossom,
    Shroom,
    Crystal,
    Candy,
    Ember,
    Blight,
    Star,
    Bamboo,
    Gear,
    Redwood,
    Mangrove,
    Wisteria,
    Salt,
    Clover,
    COUNT
};
constexpr int BIOMES = (int)Biome::COUNT;

struct TreeW {
    art::Tree t;
    f32 w;
};
struct PropW {
    art::Prop p;
    f32 w;
};
struct BiomeDef {
    const char* key;
    const char* name;
    const char* note;
    art::Ground low, hill;
    f32 temp, moist;   // 好む気候
    f32 fertility;     // 農業の向き不向き
    f32 treeD, propD;  // 木と小物の密度
    std::vector<TreeW> trees;
    std::vector<PropW> props;
    bool magic = false;
};
const BiomeDef& biomeDef(Biome b);
inline const BiomeDef& biomeDef(u8 b) { return biomeDef((Biome)b); }

// 自然物の符号: 0 なし / 1..448 木 (種類・変種・成長) / 512.. 小物 / 1024.. 作物
constexpr u16 objTree(int t, int var, int grow) { return (u16)(1 + t * 16 + var * 4 + grow); }
constexpr u16 objProp(art::Prop p) { return (u16)(512 + (int)p); }
constexpr u16 objCrop(int crop, int stage) { return (u16)(1024 + crop * 4 + stage); }
constexpr bool isTree(u16 o) { return o >= 1 && o <= 448; }
constexpr bool isProp(u16 o) { return o >= 512 && o < 1024; }
constexpr bool isCrop(u16 o) { return o >= 1024 && o < 1056; }
constexpr int treeType(u16 o) { return (o - 1) / 16; }
constexpr int treeVar(u16 o) { return ((o - 1) / 4) & 3; }
constexpr int treeGrow(u16 o) { return (o - 1) & 3; }
constexpr art::Prop propOf(u16 o) { return (art::Prop)(o - 512); }

enum TileFlag : u8 { TF_ROAD = 1, TF_FARM = 2, TF_LAVA = 4, TF_ICE = 8, TF_BRIDGE = 16, TF_ASH = 32, TF_WALLED = 64 };

struct GenParams {
    int size = 384;  // 正方形の一辺 (32 の倍数)
    int tmpl = 0;
    u64 seed = 1;
    f32 sea = .5f, mountain = .5f, river = .5f, temp = .5f, moist = .5f, magic = .3f;
    int civs = 4;  // 初期の国の数 (0 = 無人)
    bool animals = true;
    int like = 0;  // 下見: この広さの世界の形を、小さな地図 (size) で作る
};
struct TemplateDef {
    const char* name;
    const char* note;
    f32 sea;
};
extern const TemplateDef TEMPLATES[];
extern const int TEMPLATE_COUNT;
struct SizeDef {
    const char* name;
    int size;
};
extern const SizeDef SIZES[];
extern const int SIZE_COUNT;

class World {
public:
    int w = 0, h = 0, cw = 0, ch = 0;
    int sea = SEA0;
    u64 seed = 1;
    std::vector<u8> height, biome, over, flags, fire, burn;
    std::vector<u16> obj;
    std::vector<u32> occ;    // 建物番号+1
    std::vector<u8> tdirty;  // チャンクの再構築フラグ (1 地面, 2 物体)

    void alloc(int W, int H);
    void generate(const GenParams& p, JobSystem& js, const std::function<void(f32, const char*)>& prog);

    bool in(int x, int y) const { return (unsigned)x < (unsigned)w && (unsigned)y < (unsigned)h; }
    int at(int x, int y) const { return y * w + x; }
    int clampAt(int x, int y) const { return clamp(y, 0, h - 1) * w + clamp(x, 0, w - 1); }
    bool water(int i) const { return height[(size_t)i] < sea && !(flags[(size_t)i] & (TF_BRIDGE | TF_LAVA)); }
    bool deep(int i) const { return height[(size_t)i] < sea - 6 && !(flags[(size_t)i] & (TF_BRIDGE | TF_LAVA | TF_ICE)); }
    bool mountain(int i) const { return height[(size_t)i] >= H_MOUNT; }
    bool hill(int i) const { return height[(size_t)i] >= H_HILL; }
    // 陸を歩けるか (浅い水は渡れる)
    bool land(int i) const { return !deep(i) && height[(size_t)i] < H_MOUNT && !(flags[(size_t)i] & TF_LAVA); }
    int z16(int i) const { return water(i) ? 0 : ZT[height[(size_t)i]]; }  // 見た目の高さ (1/16 タイル)
    f32 z(int x, int y) const { return in(x, y) ? (f32)z16(at(x, y)) / 16.f : 0.f; }
    art::Ground groundOf(int i) const;
    f32 tempAt(int x, int y) const;         // 0 (極寒) .. 1 (灼熱)。季節と時代は含まない
    void mark(int x, int y, u8 what = 3) {  // 見た目が変わったことを知らせる (境目は隣も)
        int cx = x >> 5, cy = y >> 5;
        tdirty[(size_t)(cy * cw + cx)] |= what;
        int fx = x & 31, fy = y & 31;
        if (fx < 3 && cx > 0) tdirty[(size_t)(cy * cw + cx - 1)] |= what;
        if (fx > 28 && cx + 1 < cw) tdirty[(size_t)(cy * cw + cx + 1)] |= what;
        if (fy < 3 && cy > 0) tdirty[(size_t)((cy - 1) * cw + cx)] |= what;
        if (fy > 28 && cy + 1 < ch) tdirty[(size_t)((cy + 1) * cw + cx)] |= what;
    }
    void markI(int i, u8 what = 3) { mark(i % w, i / w, what); }
    void setHeight(int i, int v) {
        height[(size_t)i] = (u8)clamp(v, 0, 255);
        markI(i);
    }
    u16 randomPlant(int i, Rng& r, bool treeOnly = false) const;  // その土地に合う木か小物
    static u8 ZT[256];
    static void initTables();
    f32 climate = .5f;
};

}  // namespace gb
