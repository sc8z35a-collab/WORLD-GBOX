#version 460
#include "common.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
vec3 S(vec2 d) { return textureLod(sampler2D(tSrc0, sLin), vUv + d * PC.p0.xy, 0.).rgb; }
void main() {
    vec3 c = S(vec2(0)) * .25 + (S(vec2(0, -1)) + S(vec2(-1, 0)) + S(vec2(1, 0)) + S(vec2(0, 1))) * .125 + (S(vec2(-1, -1)) + S(vec2(1, -1)) + S(vec2(-1, 1)) + S(vec2(1, 1))) * .0625;
    o = vec4(mix(textureLod(sampler2D(tSrc1, sLin), vUv, 0.).rgb, c, PC.p1.x), 1.);
}
