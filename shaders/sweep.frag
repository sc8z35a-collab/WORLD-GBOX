#version 460
// Sweep Shadow: 歩幅を倍にしながら「太陽側の高さ - 傾き」の最大を取る。R=本影, G=半影の上端
#include "common.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
void main() {
    vec2 a = textureLod(sampler2D(tSrc0, sLin), vUv, 0.).rg; if (PC.p1.x > .5) a = a.rr;
    vec2 b = textureLod(sampler2D(tSrc0, sLin), vUv + PC.p0.xy, 0.).rg; if (PC.p1.x > .5) b = b.rr;
    o = vec4(max(a, b - PC.p0.zw), 0., 0.);
}
