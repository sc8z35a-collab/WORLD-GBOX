// 描画への入力。シミュレーション側はこの形の配列を作るだけで、Vulkan には触れない
#pragma once
#include "engine/core/base.h"

namespace gb::render {

constexpr int STATIC_CAP = 1536;  // 1 チャンクの静的な物体の上限

// 物体 1 個 (shaders/common.glsl の Inst と同じ並び)
struct Inst {
    vec2 pos;
    f32 z = 0;
    u32 spr = 0;    // 下位16bit = 絵の番号, bit16 左右反転, bit17 風に揺れる, bit18 回転, bit19 光をまとう
    u32 dye = 0;    // 染め色1 | 染め色2<<8 | 髪<<16 | 肌<<24 (共通パレットの番号)
    u32 team = 0;   // 国色 0..2047 | 隠れる高さ(1/16タイル)<<16 | 不透明度<<24
    u32 fx = 0;     // 寒さ4 | 焦げ4 | 閃光/角度4 | 倍率8 (1/64) | 乱数12
    f32 depth = 0;  // 奥行きの微調整
};
static_assert(sizeof(Inst) == 32);
constexpr u32 IF_FLIP = 1u << 16, IF_SWAY = 1u << 17, IF_ROT = 1u << 18, IF_GLOW = 1u << 19,
              IF_CUT = 1u << 20;  // CUT: 不透明度の欄を「残っている高さ 0..255」として使う (建てかけ・くずれ)
constexpr u32 packFx(int snow, int burn, int flash, f32 scale, u32 seed) {
    return (u32)clamp(snow, 0, 15) | (u32)clamp(burn, 0, 15) << 4 | (u32)clamp(flash, 0, 15) << 8
        | (u32)clamp((int)(scale * 64.f + .5f), 1, 255) << 12 | (seed & 4095u) << 20;
}
constexpr u32 packTeam(int team, int hide16, int fade = 255) {
    return (u32)(team & 2047) | (u32)clamp(hide16, 0, 255) << 16 | (u32)clamp(fade, 0, 255) << 24;
}

inline u32 half(f32 v) {  // 半精度へ (正規化数だけ扱う)
    u32 b = std::bit_cast<u32>(v), s = (b >> 16) & 0x8000u;
    int e = (int)((b >> 23) & 255) - 112;
    u32 m = (b >> 13) & 1023u;
    return e <= 0 ? s : (e >= 31 ? (s | 0x7bffu) : (s | (u32)e << 10 | m));
}
inline u32 half2(f32 a, f32 b) { return half(a) | half(b) << 16; }

enum class PK : u8 { Voxel, Smoke, Spark, Ring, Streak, Star, Disc, Glow, Shock };
struct Particle {
    vec2 pos;
    f32 z = 0;
    u32 size = 0;  // half2(半幅, 半高)
    u32 col = 0xffffffffu;
    u32 kind = 0;  // 種類 | 乱数<<8
    u32 rotGlow = 0;
    f32 depth = 0;  // half2(角度, 明るさ)
};
static_assert(sizeof(Particle) == 32);
struct Light {
    vec2 pos;
    u32 rk = 0;
    u32 col = 0;
};  // half2(半径, 強さ)
static_assert(sizeof(Light) == 16);

// 地面 1 チャンク分の画素
struct ChunkTiles {
    int cx = 0, cy = 0;
    u16 tile[CHUNK * CHUNK];   // 地面番号6bit | 水1bit<<6 | 高さ(1/16タイル)<<8
    u32 aux[CHUNK * CHUNK];    // 水深 | 岸からの距離 (128 + 8 x タイル, 水側が正) | 寒さ | 焦げ
    u32 color[CHUNK * CHUNK];  // 遠景の色 (sRGB) | 発光
};
struct ChunkStatics {
    int cx = 0, cy = 0;
    std::vector<Inst> inst;
};

struct Camera {
    vec2 pos;
    f32 ppt = 32;
};  // 投影面の中心と 1 タイルの画素数 (表示画素)

struct Env {
    vec3 sunDir{.4f, -.5f, .75f};
    f32 sunI = 1;
    vec3 sunCol{1, .95f, .85f};
    f32 night = 0;
    vec3 amb{.4f, .5f, .65f}, ground{.25f, .22f, .18f};
    f32 exposure = 1;
    vec3 leaf{.5f, .3f, .1f};
    f32 leafK = 0;
    vec3 tint{1, 1, 1};
    f32 tintK = 0;
    f32 rain = 0, snow = 0, fog = 0, flash = 0, wet = 0, cloud = .4f, windX = 1, windY = .3f, wind = 1;
    f32 windowOn = 0;     // 夜の窓の点灯率
    f32 snowLine = .86f;  // この寒さ (0..1) より寒い土地に雪が積もる
};
// day 0..1 (0.5 = 正午), season 0..4 (春夏秋冬)
Env makeEnv(f32 day, f32 season);

struct Shock {
    vec2 pos;
    f32 radius = 0, strength = 0;
};
struct Brush {
    vec2 pos;
    f32 radius = 0;
    int shape = 0;
    Color col{255, 255, 255};
};

struct Overlay {
    f32 border = 0, fill = 0;
    int selected = 0;
};

struct Scene {
    Camera cam;
    Env env;
    f64 time = 0;
    std::vector<Inst> units;
    std::vector<Particle> parts;
    std::vector<Light> lights;
    std::vector<ivec2> chunks;  // 物体を描くチャンク (手前から)
    std::array<Shock, 4> shocks{};
    Brush brush;
    Overlay overlay;
};

struct Settings {
    int quality = 1;  // 0 通常 / 1 高画質 / 2 超高画質 (専用テクスチャ)
    int fps = 120;
    f32 scale = 1.f;  // 描画倍率
    bool autoScale = true;
    bool shadow = true, soft = true, ao = true, water = true, clouds = true, spec = true, sway = true, bloom = true, weather = true, msaa = false,
         reflect = true, relief = true, grade = true;
    f32 bloomAmt = .07f, saturation = 1.06f, contrast = 1.05f, vignette = .55f, brightness = 1.f, shadowK = .82f;
    bool operator==(const Settings&) const = default;
    static Settings preset(int q);
};

}  // namespace gb::render
