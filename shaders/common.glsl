// 全シェーダー共通の資源と関数
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_samplerless_texture_functions : require

// 特殊化定数: 画質設定を変えるとパイプラインを作り直し、不要な処理は分岐ごと消える
layout(constant_id = 0) const uint FEAT = 0xffffffffu;
layout(constant_id = 1) const uint MODE = 0u;
const uint F_HD = 1u, F_SHADOW = 2u, F_SOFT = 4u, F_AO = 8u, F_WATER = 16u, F_CLOUD = 32u, F_SPEC = 64u, F_SWAY = 128u, F_BLOOM = 256u, F_WEATHER = 512u, F_A2C = 1024u, F_REFLECT = 2048u, F_GRADE = 4096u, F_RELIEF = 8192u;
bool feat(uint f) { return (FEAT & f) != 0u; }

layout(std140, set = 0, binding = 0) uniform Frame {
    vec4 view;        // 投影面の中心 x,y / 1タイルの画素数 / その逆数
    vec4 res;         // 描画解像度 w,h,1/w,1/h
    vec4 map;         // マップ w,h,1/w,1/h
    vec4 sun;         // 太陽(月)へ向かう向き, 強さ
    vec4 sunCol;      // rgb, 夜の度合い 0..1
    vec4 amb;         // 空の環境光 rgb, 高さの倍率 zScale
    vec4 ambG;        // 地面の照り返し rgb, 露出
    vec4 shRect;      // 影マップの原点 x,y と 1/幅, 1/高さ (タイル)
    vec4 shInfo;      // 1タイルの画素数, 1/w, 1/h, 影の濃さ
    vec4 time;        // 秒, 波の位相, 季節 0..4, 乱数
    vec4 wind;        // 向き x,y / 強さ / 雲量
    vec4 lod;         // 遠景への混ざり 0..1, 境界線の濃さ, 塗りの濃さ, 物体の不透明度
    vec4 weather;     // 雨, 雪, 霧, 閃光
    vec4 leaf;        // 季節の葉の色 rgb, 混ぜる量
    vec4 grade;       // 彩度, コントラスト, 周辺減光, ブルーム
    vec4 tint;        // 時代の色味 rgb, 濃さ
    vec4 brush;       // 神の手の位置 x,y / 半径 / 形 (0 なし 1 円 2 四角 3 一点)
    vec4 brushCol;
    vec4 shock[4];    // 衝撃波 x,y,半径,強さ (投影面)
    vec4 swap;        // 画面回転の行列 (x' = m0 x + m1 y)
    vec4 misc;        // 夜の点灯率, 海の色味, 濡れ, 雪が積もる寒さのしきい値
    uvec4 cfg;        // 地面の辺タイル数, アトラス辺, 選択中の国, 予備
} F;

struct Sprite { uvec4 a, b; };
struct Inst {
    vec2 pos; float z; uint spr;
    uint dye, team, fx; float depth;
};
layout(std430, set = 0, binding = 1) readonly buffer RingB { uvec4 ringData[]; };
layout(std430, set = 0, binding = 2) readonly buffer StatB { Inst stat[]; };
layout(std430, set = 0, binding = 3) readonly buffer SprB { Sprite sprites[]; };
layout(std430, set = 0, binding = 4) readonly buffer TabB { uint pal[256]; uvec4 team[2048]; uint ground[64]; } T;

layout(set = 0, binding = 5) uniform texture2DArray tAtlasA;
layout(set = 0, binding = 6) uniform texture2DArray tAtlasB;
layout(set = 0, binding = 7) uniform utexture2DArray tAtlasC;
layout(set = 0, binding = 8) uniform texture2D tAtlasH;
layout(set = 0, binding = 9) uniform texture2DArray tGroundA;
layout(set = 0, binding = 10) uniform texture2DArray tGroundN;
layout(set = 0, binding = 11) uniform texture2DArray tIcons;
layout(set = 0, binding = 12) uniform texture2D tFont;
layout(set = 0, binding = 13) uniform utexture2D tTile;
layout(set = 0, binding = 14) uniform texture2D tAux;
layout(set = 0, binding = 15) uniform texture2D tColor;
layout(set = 0, binding = 16) uniform utexture2D tOwner;
layout(set = 0, binding = 17) uniform texture2D tZmax;
layout(set = 0, binding = 18) uniform texture2D tNoise;
layout(set = 0, binding = 19) uniform texture2D tShadow;
layout(set = 0, binding = 20) uniform texture2D tAo;
layout(set = 0, binding = 21) uniform texture2D tLight;
layout(set = 0, binding = 22) uniform sampler sNear;
layout(set = 0, binding = 23) uniform sampler sLin;
layout(set = 0, binding = 24) uniform sampler sRep;
layout(set = 0, binding = 25) uniform texture2D tRefl;
layout(set = 0, binding = 26) uniform texture2D tPic;

layout(set = 1, binding = 0) uniform texture2D tSrc0;
layout(set = 1, binding = 1) uniform texture2D tSrc1;

layout(push_constant) uniform Push { vec4 p0; vec4 p1; uvec4 p2; } PC;

const float PI = 3.14159265, TAU = 6.2831853;

float sq2(float v) { return v * v; }
float sat(float v) { return clamp(v, 0., 1.); }
float hash1(uint x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return float(x >> 8) * (1. / 16777216.); }
vec3 toLin(vec3 c) { return mix(c / 12.92, pow((c + .055) / 1.055, vec3(2.4)), step(.04045, c)); }
vec3 toSrgb(vec3 c) { return mix(c * 12.92, 1.055 * pow(max(c, vec3(1e-5)), vec3(1. / 2.4)) - .055, step(.0031308, c)); }
vec3 unpackRgb(uint c) { return toLin(vec3(c & 255u, (c >> 8) & 255u, (c >> 16) & 255u) / 255.); }
float luma(vec3 c) { return dot(c, vec3(.3, .59, .11)); }

// 投影面 <-> クリップ座標
vec2 toClip(vec2 P) { vec2 q = (P - F.view.xy) * F.view.z * F.res.zw * 2.; return vec2(q.x, -q.y); }
vec2 fromPixel(vec2 px) { vec2 q = (px - F.res.xy * .5) * F.view.w; return vec2(F.view.x + q.x, F.view.y - q.y); }

// 拡大しても角がにじまない標本化 (画素の境目 1 画面画素だけ補間する)
vec2 sharpUv(vec2 t, float texelsPerPixel) { vec2 f = floor(t + .5); return f + clamp((t - f) / max(texelsPerPixel, 1e-4), -.5, .5); }

// 太陽の当たり具合: 影マップには「この地点で何タイルの高さまで影の中か」が入っている
float sunShadow(vec2 w, float z, float bias) {
    if (!feat(F_SHADOW)) return 1.;
    vec2 uv = (w - F.shRect.xy) * F.shRect.zw;
    vec2 h = textureLod(sampler2D(tShadow, sLin), vec2(uv.x, 1. - uv.y), 0.).rg;
    float zz = z + bias;
    float s = feat(F_SOFT) ? smoothstep(h.x - .05, h.y + .05, zz) : smoothstep(h.x - .05, h.x + .05, zz);
    return mix(1., s, F.shInfo.w);
}
float skyAo(vec2 w, float z) {
    if (!feat(F_AO)) return 1.;
    vec2 uv = (w - F.shRect.xy) * F.shRect.zw;
    vec2 h = textureLod(sampler2D(tAo, sLin), vec2(uv.x, 1. - uv.y), 0.).rg;
    return 1. / (1. + max(0., h.x - z - .02) * .85 + max(0., h.y - z - .1) * .28);
}
// 積雪の量 0..1 (その土地の寒さと、季節・時代で動くしきい値から)
float snowAt(float cold) { return sat((cold - F.misc.w) * 4.); }
float cloudShade(vec2 w) {
    if (!feat(F_CLOUD)) return 1.;
    vec2 p = w * .0032 + F.wind.xy * F.time.x * .0011;
    float n = textureLod(sampler2D(tNoise, sRep), p, 0.).b * .62 + textureLod(sampler2D(tNoise, sRep), p * 2.7 + .37, 0.).b * .38;
    return 1. - smoothstep(.62 - F.wind.w * .34, .80 - F.wind.w * .18, n) * .42;
}
vec3 lightAt(vec2 P) { return textureLod(sampler2D(tLight, sLin), (vec2(P.x - F.view.x, F.view.y - P.y) * F.view.z * F.res.zw) + .5, 0.).rgb; }

// 共通の照明 (n: 法線, sh: 影, ao, lm: 灯り)
vec3 shade(vec3 alb, vec3 n, float sh, float ao, vec3 lm, float spec, float rough) {
    float nl = max(0., dot(n, F.sun.xyz));
    vec3 sky = mix(F.ambG.rgb, F.amb.rgb, n.z * .5 + .5);
    vec3 c = alb * (F.sunCol.rgb * (nl * sh * F.sun.w) + sky * ao + lm * (.55 + .45 * max(0., .6 - n.y * .55)));
    if (feat(F_SPEC) && spec > .01) {
        vec3 h = normalize(F.sun.xyz + vec3(0., -.7071, .7071));
        float g = mix(90., 9., rough);
        c += F.sunCol.rgb * F.sun.w * sh * (pow(max(0., dot(n, h)), g) * spec * (1.6 - rough)) + (sky * .35 + lm * .5) * spec * .30 * (1. - rough);
    }
    return c;
}
