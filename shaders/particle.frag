#version 460
#include "common.glsl"
layout(location = 0) in vec2 vQ;
layout(location = 1) flat in vec4 vC;
layout(location = 2) flat in uvec2 vK;
layout(location = 3) flat in float vPx;
layout(location = 0) out vec4 o;
void main() {
    float d = length(vQ), a = 1.; vec3 c = vC.rgb; float aa = 1.5 / max(vPx, 1.); float add = 0.;
    switch (vK.x) {
        case 0u: a = 1.; break;                                                        // ボクセル
        case 1u: { vec2 q = floor(vQ * 5.) / 5. + .1; float n = texelFetch(tNoise, (ivec2(q * 9.) + ivec2(vK.y * 7u, vK.y * 3u)) & 255, 0).g; a = smoothstep(1., .25, length(q) + (n - .5) * .7); c *= .82 + .36 * n * (1. + q.y * .4); } break;  // 煙
        case 2u: a = sq2(sat(1. - d)); add = 1.; break;                                 // 光の粒
        case 3u: a = smoothstep(aa * 2., 0., abs(d - .86) - .06) * (1. - .0 * d); add = 1.; break;  // 輪
        case 4u: a = sat(1. - abs(vQ.x) * 1.2) * sat(1. - abs(vQ.y)); add = 1.; break;  // 筋
        case 5u: { vec2 q = abs(vQ); a = sat((1. - q.x - q.y * .22) * 6.) * sat(1. - q.y) + sat((1. - q.y - q.x * .22) * 6.) * sat(1. - q.x); a = sat(a); add = 1.; } break;  // 星
        case 6u: a = smoothstep(1., 1. - aa * 2., d); break;                            // 円
        case 7u: { a = smoothstep(1., .0, d); a *= a; add = 1.; } break;                // 大きな光
        case 8u: { float r = d + (texelFetch(tNoise, ivec2(floor(vQ * 14.) + float(vK.y)) & 255, 0).r - .5) * .16; a = smoothstep(1., .9, r) * smoothstep(.55, .95, r); add = .6; } break;  // 衝撃波
    }
    a *= vC.a; if (a < .004) discard;
    if (add < .5) c *= F.sunCol.rgb * F.sun.w * .62 + F.amb.rgb + lightAt(fromPixel(gl_FragCoord.xy)) * .8;
    o = vec4(c * a, a * (1. - add));
}
