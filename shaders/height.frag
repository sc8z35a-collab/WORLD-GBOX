#version 460
// 影・遮蔽用の俯瞰高さ: 地形
#include "common.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
void main() {
    vec2 w = F.shRect.xy + vec2(vUv.x, 1. - vUv.y) / F.shRect.zw;
    ivec2 t = ivec2(floor(w));
    if (any(lessThan(t, ivec2(0))) || any(greaterThanEqual(t, ivec2(F.map.xy)))) { o = vec4(0); return; }
    o = vec4(float(texelFetch(tTile, t, 0).g) * (1. / 16.) * F.amb.w);
}
