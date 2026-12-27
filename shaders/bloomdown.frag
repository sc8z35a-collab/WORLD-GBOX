#version 460
#include "common.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
vec3 S(vec2 d) { return min(textureLod(sampler2D(tSrc0, sLin), vUv + d * PC.p0.xy, 0.).rgb, vec3(24.)); }
void main() {
    if (PC.p1.x > .5) { o = vec4((S(vec2(-1, -1)) + S(vec2(1, -1)) + S(vec2(-1, 1)) + S(vec2(1, 1))) * .25, 1.); return; }
    vec3 c = S(vec2(0)) * .125 + (S(vec2(-2, -2)) + S(vec2(2, -2)) + S(vec2(-2, 2)) + S(vec2(2, 2))) * .03125 + (S(vec2(0, -2)) + S(vec2(-2, 0)) + S(vec2(2, 0)) + S(vec2(0, 2))) * .0625 + (S(vec2(-1, -1)) + S(vec2(1, -1)) + S(vec2(-1, 1)) + S(vec2(1, 1))) * .125;
    o = vec4(c, 1.);
}
