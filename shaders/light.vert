#version 460
// 灯り: 低解像度の光の地図へ加算する板
#include "common.glsl"
layout(location = 0) out vec2 vQ;
layout(location = 1) flat out vec4 vC;
void main() {
    const uint C[6] = uint[6](0u, 1u, 2u, 2u, 1u, 3u);
    uint i = uint(gl_VertexIndex) / 6u, c = C[uint(gl_VertexIndex) % 6u];
    uvec4 a = ringData[PC.p2.x + i];
    vec2 pos = uintBitsToFloat(a.xy); vec2 rk = unpackHalf2x16(a.z);  // 半径, 強さ
    vQ = vec2(c & 1u, c >> 1) * 2. - 1.;
    vC = vec4(unpackRgb(a.w) * rk.y, float(a.w >> 24) / 255.);
    gl_Position = vec4(toClip(pos + vQ * vec2(rk.x, rk.x * .82)), 0., 1.);
}
