// ボクセルモデラー + 斜投影レイトレーサー
#pragma once
#include "engine/core/base.h"
#include "game/art/art_ids.h"

namespace gb::vox {

// 模様 67 種。どれも 3 次元座標から直接計算するので、継ぎ目も解像度の上限もない
enum class Pat : u8 {
    Plain, Noise, PlankH, PlankV, Brick, Block, Cobble, Shingle, Tile, Thatch, Plaster, Concrete, Panel, Metal,
    Leaves, Bark, Cloth, Hide, Rock, Glass, Window, Stripe, Checker, Scale, Fur, Snow, Sand, Lava, Crystal, Circuit, Weave,
    // 建材
    LogWall, Wattle, Ashlar, Marble, Mosaic, Herring, Corrug, Rust, Rivet, Carbon, HexPanel, LedGrid, Lattice, Adobe, Turf, Slate, Gild,
    // 布・革・防具
    Knit, Denim, Leather, Chain, Plate, Quilt, Camo, Plaid, Brocade, Holo,
    // 生き物
    Spots, Tiger, Feather, Shellrib, CoralP, Fungus, Ice, Moss, Skin
};

struct Mat {
    vec3 col{.7f, .7f, .7f};    // sRGB 0..1
    vec3 col2{.4f, .4f, .4f};   // 目地など
    Pat pat = Pat::Noise;
    f32 scale = 1;              // 模様の大きさ
    f32 var = .05f;             // ボクセルごとの明暗ゆらぎ
    f32 bump = 1;               // 凹凸の強さ
    u8 code = 0;                // art::CODE_*
    f32 gloss = 0;
    // ---- 経年変化の層 (模様の上に重ねる) ----
    f32 tone = .05f;            // 大きなむら
    f32 grime = .25f;           // 足元・くぼみの汚れ
    f32 streak = 0;             // 雨だれ
    f32 wear = 0;               // 角の擦れ・欠け
    f32 moss = 0;               // 苔
    f32 rust = 0;               // 錆
    bool hole = false;          // 描かずに隠すだけの体 (髪や帽子を顔・肩で正しく切り抜く)
    bool operator==(const Mat&) const = default;
};
GB_INLINE vec3 rgb(u32 hex) { return {(f32)((hex >> 16) & 255) / 255.f, (f32)((hex >> 8) & 255) / 255.f, (f32)(hex & 255) / 255.f}; }

using M = u8;  // モデル内の素材番号 (0 = 空気)

class Grid {
public:
    f32 R = 16;                      // 1 タイルあたりボクセル
    vec3 lo, hi;                     // タイル座標の範囲
    int nx = 0, ny = 0, nz = 0;
    std::vector<u8> v;
    std::vector<Mat> mats;
    f32 depthY = 0;
    u32 seed = 1;
    Rng rng;
    int limitZ = 0;

    void reset(f32 r, vec3 lo_, vec3 hi_, u32 seed_);
    M mat(const Mat& m);
    M mat(u32 hex, Pat p = Pat::Noise, f32 scale = 1, f32 var = .05f, u8 code = 0);

    GB_INLINE size_t at(int x, int y, int z) const { return ((size_t)z * (size_t)ny + (size_t)y) * (size_t)nx + (size_t)x; }
    GB_INLINE u8 get(int x, int y, int z) const {
        if ((unsigned)x >= (unsigned)nx || (unsigned)y >= (unsigned)ny || (unsigned)z >= (unsigned)nz) return 0;
        return v[at(x, y, z)];
    }

    // ---- 造形 (座標はタイル単位) ----
    enum Mode : u8 { Set, OnlyAir, OnlySolid };
    Mode mode = Set;

    template <class F> void fill(vec3 a, vec3 b, F&& f) {
        int x0 = tmax(0, (int)std::floor((a.x - lo.x) * R)), x1 = tmin(nx - 1, (int)std::ceil((b.x - lo.x) * R));
        int y0 = tmax(0, (int)std::floor((a.y - lo.y) * R)), y1 = tmin(ny - 1, (int)std::ceil((b.y - lo.y) * R));
        int z0 = tmax(0, (int)std::floor((a.z - lo.z) * R)), z1 = tmin(nz - 1, (int)std::ceil((b.z - lo.z) * R));
        f32 inv = 1.f / R;
        for (int z = z0; z <= z1; z++)
            for (int y = y0; y <= y1; y++) {
                u8* row = &v[at(0, y, z)];
                vec3 p{0, lo.y + ((f32)y + .5f) * inv, lo.z + ((f32)z + .5f) * inv};
                for (int x = x0; x <= x1; x++) {
                    p.x = lo.x + ((f32)x + .5f) * inv;
                    if (mode == OnlyAir && row[x]) continue;
                    if (mode == OnlySolid && !row[x]) continue;
                    int m = f(p);
                    if (m >= 0) row[x] = (u8)m;
                }
            }
    }

    void box(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1, M m);
    void rbox(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1, f32 r, M m);          // 角丸
    void cyl(f32 cx, f32 cy, f32 z0, f32 z1, f32 r, M m, f32 r2 = -1);               // z 軸円柱 (r2 = 上端半径)
    void ring(f32 cx, f32 cy, f32 z0, f32 z1, f32 r, f32 thick, M m);
    void ell(f32 cx, f32 cy, f32 cz, f32 rx, f32 ry, f32 rz, M m);                   // 楕円体
    void dome(f32 cx, f32 cy, f32 z0, f32 rx, f32 ry, f32 rz, M m);                  // 上半分だけ
    void beam(vec3 a, vec3 b, f32 r, M m, f32 r2 = -1);                              // 太さのある線分
    void prism(f32 cx, f32 cy, f32 z0, f32 z1, f32 r, int sides, M m, f32 r2 = -1, f32 rot = 0);
    void gableX(f32 x0, f32 y0, f32 x1, f32 y1, f32 z0, f32 h, M m, f32 thick = 0);  // 棟が x 方向 (手前斜面が見える)
    void gableY(f32 x0, f32 y0, f32 x1, f32 y1, f32 z0, f32 h, M m, f32 thick = 0);  // 棟が y 方向 (正面に三角の妻)
    void hip(f32 x0, f32 y0, f32 x1, f32 y1, f32 z0, f32 h, f32 inset, M m);         // 寄棟
    void pagoda(f32 x0, f32 y0, f32 x1, f32 y1, f32 z0, f32 h, f32 curl, M m);       // 反り屋根
    void torus(f32 cx, f32 cy, f32 cz, f32 r, f32 t, M m, int axis = 2);
    void carve(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1) { box(x0, y0, z0, x1, y1, z1, 0); }
    void blob(f32 cx, f32 cy, f32 cz, f32 rx, f32 ry, f32 rz, f32 rough, M m);       // ごつごつした塊
    void leaves(f32 cx, f32 cy, f32 cz, f32 r, f32 rz, M a, M b, f32 dens = 1);      // 葉の茂み

    f32 topAt(f32 x, f32 y) const;  // その地点の最上面の高さ
};

// ---- 出力画像 ----
struct SpriteImg {
    int w = 0, h = 0;
    int ox = 0, oy = 0;            // 原点から見た左下 (px, 上向き正)
    std::vector<u32> A;            // RGBA8 sRGB (上が先頭行)
    std::vector<u32> B;            // nx, ny, z, spec
    std::vector<u8> C;             // code
    int hw = 0, hh = 0, hox = 0, hoy = 0;
    std::vector<u8> H;
    f32 maxZ = 1;
    f32 depthY = 0;
    u32 a(int x, int y) const { return A[(size_t)y * (size_t)w + (size_t)x]; }
};

struct RenderOpts {
    int ppt = 0;           // 1 タイルあたり画素数 (0 = ボクセルと同じ)
    int ss = 1;            // 1 画素あたり ss*ss 標本
    int aoRays = 32;
    f32 aoDist = 2.2f;     // タイル
    f32 aoMin = .30f;
    f32 smoothN = .65f;
    bool hd = false;       // 高解像度の素材模様を使う
    bool bevel = false;    // ボクセルの面取りを描く (1 ボクセル 2 画素以上のとき)
    bool ground = true;    // 地面からの照り返し・接地の陰
    f32 rim = 0;           // 輪郭 1 画素を暗くする強さ (小さい人や動物を背景から浮き立たせる)
};

struct Shade { vec3 col; f32 height; f32 spec; };
struct MatCtx {
    f32 R = 16;            // 1 タイルあたり画素数 (目地の最小幅を決める)
    bool hd = false;
    u32 seed = 1;
    f32 edge = 0;          // 凸の角への近さ 0..1
    f32 cav = 0;           // くぼみ 0..1
};
Shade evalMat(const Mat& m, vec3 p, vec3 n, const MatCtx& c);
f32 noise3(vec3 p, u32 seed);

void render(const Grid& g, const RenderOpts& o, SpriteImg& out);
// アイコン用: 太陽光まで焼き込んだ RGBA (size x size)
void renderIcon(const Grid& g, int size, std::vector<u32>& out, bool outline = true);

}  // namespace gb::vox
