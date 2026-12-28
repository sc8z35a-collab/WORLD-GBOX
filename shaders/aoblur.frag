#version 460
// 高さのぼかし: R=近く (約1タイル), G=広め (約4タイル)
#include "common.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
void main() {
    const vec2 K[12] = vec2[12](vec2(-.33, -.94), vec2(.76, -.65), vec2(-.98, .17), vec2(.41, .91), vec2(-.55, .30), vec2(.58, .10), vec2(-.10, -.42), vec2(.10, .52), vec2(.95, .30), vec2(-.70, -.55), vec2(-.36, .85), vec2(.22, -.80));
    float a = 0., b = 0.;
    for (int i = 0; i < 12; i++) { a += textureLod(sampler2D(tSrc0, sLin), vUv + K[i] * PC.p0.xy, 0.).r; b += textureLod(sampler2D(tSrc0, sLin), vUv + K[i] * PC.p0.zw, 0.).r; }
    o = vec4(a / 12., b / 12., 0., 0.);
}
