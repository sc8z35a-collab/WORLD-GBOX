#version 460
#include "common.glsl"
layout(location = 0) out vec2 vQ;
layout(location = 1) flat out vec4 vC;
layout(location = 2) flat out uvec2 vK;   // 種類, 乱数
layout(location = 3) flat out float vPx;
void main() {
    const uint C[6] = uint[6](0u, 1u, 2u, 2u, 1u, 3u);
    uint i = uint(gl_VertexIndex) / 6u, c = C[uint(gl_VertexIndex) % 6u];
    uvec4 a = ringData[PC.p2.x + i * 2u], b = ringData[PC.p2.x + i * 2u + 1u];
    vec2 pos = uintBitsToFloat(a.xy); float z = uintBitsToFloat(a.z); vec2 sz = unpackHalf2x16(a.w);
    vec2 re = unpackHalf2x16(b.z);  // 回転, 発光
    vQ = vec2(c & 1u, c >> 1) * 2. - 1.;
    vec2 l = vQ * sz; float s = sin(re.x), k = cos(re.x); l = vec2(l.x * k - l.y * s, l.x * s + l.y * k);
    vC = vec4(unpackRgb(b.x) * re.y, float(b.x >> 24) / 255.);
    vK = uvec2(b.y & 255u, b.y >> 8); vPx = max(sz.x, sz.y) * F.view.z;
    vec2 P = vec2(pos.x, pos.y + z * F.amb.w) + l;
    float yd = pos.y + uintBitsToFloat(b.w);
    gl_Position = vec4(toClip(P), clamp((yd - (F.view.y - F.res.y * F.view.w * .5 - 24.)) / (F.res.y * F.view.w + 48.), 0., 1.), 1.);
}
