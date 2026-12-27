#version 460
// 物体: ボクセルをレイトレースした画像の板。奥行きは「足元の y」だけで決まる
#include "common.glsl"
layout(location = 0) out vec3 vT;              // アトラス画素座標 xy と層
layout(location = 1) out vec3 vP;              // 投影面 xy, 足元からの高さ
layout(location = 2) flat out uvec4 vI;        // 染め色, 国色, 効果, 旗
layout(location = 3) flat out vec4 vZ;         // 足元の高さ, 高さ1.0のタイル数, 画素密度, 乱数
Inst getInst(uint i) { if ((MODE & 1u) != 0u) return stat[i]; uvec4 a = ringData[PC.p2.x + i * 2u], b = ringData[PC.p2.x + i * 2u + 1u]; Inst r; r.pos = uintBitsToFloat(a.xy); r.z = uintBitsToFloat(a.z); r.spr = a.w; r.dye = b.x; r.team = b.y; r.fx = b.z; r.depth = uintBitsToFloat(b.w); return r; }
void main() {
    const uint C[6] = uint[6](0u, 1u, 2u, 2u, 1u, 3u);
    Inst I = getInst(uint(gl_VertexIndex) / 6u); uint c = C[uint(gl_VertexIndex) % 6u];
    Sprite s = sprites[I.spr & 0xffffu];
    vec2 q = vec2(c & 1u, c >> 1), sz = vec2(s.a.z & 0xffffu, s.a.z >> 16), at = vec2(s.a.y & 0xffffu, s.a.y >> 16), of = vec2(int(s.a.w << 16) >> 16, int(s.a.w) >> 16);
    float ppt = float(s.a.x >> 16), k = float((I.fx >> 12) & 255u) * (1. / 64.);
    vec2 e = q * (sz + 2.) - 1.;                // 1 画素の余白
    vec2 l = (of + e) / ppt * k;
    vec2 md = unpackHalf2x16(s.b.w);
    float seed = float(I.fx >> 20) / 4096.;
    bool flip = (I.spr & 0x10000u) != 0u;
    if (feat(F_SWAY) && (I.spr & 0x20000u) != 0u) l.x += sin(F.time.x * (1.1 + seed) + seed * 40. + I.pos.x * .3) * max(0., l.y - .5) * max(0., l.y - .5) * .016 * F.wind.z;
    if ((I.spr & 0x40000u) != 0u) { float a = float((I.fx >> 8) & 15u) * (TAU / 16.); vec2 pv = vec2(0., (of.y + sz.y * .5) / ppt * k); vec2 r = l - pv; l = pv + vec2(r.x * cos(a) - r.y * sin(a), r.x * sin(a) + r.y * cos(a)); }
    if (flip) l.x = -l.x;
    float z = I.z * F.amb.w;
    vec2 P = vec2(I.pos.x + l.x, I.pos.y + z + l.y * F.lod.w);
    if ((MODE & 2u) != 0u) P.y = I.pos.y - l.y * .85 - z * .5;
    vT = vec3(at + vec2(e.x, sz.y - e.y), float(s.a.x & 0xffffu));
    vP = vec3(P, l.y);
    vI = uvec4(I.dye, I.team, I.fx, I.spr);
    vZ = vec4(z, md.x * k * F.lod.w, ppt / k, seed);
    float yd = I.pos.y + md.y * k + I.depth;
    gl_Position = vec4(toClip(P), clamp((yd - (F.view.y - F.res.y * F.view.w * .5 - 24.)) / (F.res.y * F.view.w + 48.), 0., 1.), 1.);
}
