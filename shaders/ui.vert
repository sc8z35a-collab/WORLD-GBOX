#version 460
// UI: すべての部品を 1 回の描画で出す。切り抜きは部品ごとの矩形で行う
#include "common.glsl"
layout(location = 0) out vec2 vL;                 // 部品内の座標 (px)
layout(location = 1) out vec2 vS;                 // 画面座標 (px)
layout(location = 2) flat out vec4 vRect;
layout(location = 3) flat out vec4 vUvr;
layout(location = 4) flat out uvec4 vCol;
layout(location = 5) flat out vec4 vClip;
void main() {
    const uint C[6] = uint[6](0u, 1u, 2u, 2u, 1u, 3u);
    uint i = PC.p2.x + (uint(gl_VertexIndex) / 6u) * 4u, c = C[uint(gl_VertexIndex) % 6u];
    vec4 r = uintBitsToFloat(ringData[i]); vUvr = uintBitsToFloat(ringData[i + 1u]); vCol = ringData[i + 2u]; vClip = uintBitsToFloat(ringData[i + 3u]);
    vec2 q = vec2(c & 1u, c >> 1); uint k = vCol.w & 255u; vec2 s;
    if (k == 6u) {  // 線分
        vec2 d = r.zw - r.xy; float l = max(length(d), 1e-3); d /= l; vec2 n = vec2(-d.y, d.x); float w = vUvr.x * .5 + 1.;
        vL = vec2(q.x * (l + 2. * w) - w, (q.y * 2. - 1.) * w); s = r.xy + d * vL.x + n * vL.y; vRect = vec4(l, vUvr.x, 0, 0);
    } else {
        float pad = k == 1u ? vUvr.z + 1. : 1.;
        s = r.xy - pad + q * (r.zw + pad * 2.); vL = s - r.xy; vRect = r;
    }
    vS = s;
    vec2 p = s * PC.p0.zw * 2. - 1.;
    gl_Position = vec4(PC.p1.x * p.x + PC.p1.y * p.y, PC.p1.z * p.x + PC.p1.w * p.y, 0., 1.);
}
