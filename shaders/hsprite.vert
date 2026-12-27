#version 460
// 影・遮蔽用の俯瞰高さ: 物体
#include "common.glsl"
layout(location = 0) out vec2 vUv;
layout(location = 1) flat out vec3 vZ;  // 底の高さ, 1.0 の高さ, 残っている割合
Inst getInst(uint i) { if ((MODE & 1u) != 0u) return stat[i]; uvec4 a = ringData[PC.p2.x + i * 2u], b = ringData[PC.p2.x + i * 2u + 1u]; Inst r; r.pos = uintBitsToFloat(a.xy); r.z = uintBitsToFloat(a.z); r.spr = a.w; r.dye = b.x; r.team = b.y; r.fx = b.z; r.depth = uintBitsToFloat(b.w); return r; }
void main() {
    const uint C[6] = uint[6](0u, 1u, 2u, 2u, 1u, 3u);
    Inst I = getInst(uint(gl_VertexIndex) / 6u); uint c = C[uint(gl_VertexIndex) % 6u];
    Sprite s = sprites[I.spr & 0xffffu];
    vec2 q = vec2(c & 1u, c >> 1);
    float k = float((I.fx >> 12) & 255u) * (1. / 64.);
    vec2 sz = vec2(s.b.y & 0xffffu, s.b.y >> 16), of = vec2(int(s.b.z << 16) >> 16, int(s.b.z) >> 16), at = vec2(s.b.x & 0xffffu, s.b.x >> 16);
    vec2 l = (of + q * sz) * (1. / 8.) * k; if ((I.spr & 0x10000u) != 0u) l.x = -l.x;
    vec2 w = I.pos + l;
    vUv = (at + vec2(q.x, 1. - q.y) * sz) * (1. / 2048.);
    vZ = vec3(I.z * F.amb.w, unpackHalf2x16(s.b.w).x * k * F.lod.w, (I.spr & 0x100000u) != 0u ? float(I.team >> 24) / 255. : 1.);
    if (sz.x < 2.) { gl_Position = vec4(2., 2., 2., 1.); return; }
    vec2 uv = (w - F.shRect.xy) * F.shRect.zw;
    gl_Position = vec4(uv.x * 2. - 1., 1. - uv.y * 2., 0., 1.);
}
