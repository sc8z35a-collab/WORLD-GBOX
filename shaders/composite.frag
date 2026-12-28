#version 460
// 仕上げ: 衝撃波のゆがみ、ブルーム、天気、階調、色調整
#include "common.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
vec3 tone(vec3 c) { c *= F.ambG.a; vec3 x = max(vec3(0.), c); return clamp((x * (2.51 * x * .62 + .03 + .10)) / (x * (2.43 * x * .62 + .59) + .14 + .02), 0., 1.); }
void main() {
    vec2 uv = PC.p0.xy + vUv * PC.p0.zw; uv = vec2(dot(F.swap.xy, vUv - .5), dot(F.swap.zw, vUv - .5)) + .5;
    vec2 px = uv * F.res.xy, P = fromPixel(px);
    for (int i = 0; i < 4; i++) if (F.shock[i].w > 0.) {
        vec2 d = P - F.shock[i].xy; float l = length(d * vec2(1., 1.2)), k = 1. - abs(l - F.shock[i].z) / (F.shock[i].z * .16 + 1.2);
        if (k > 0.) uv -= vec2(d.x, -d.y) / max(l, .01) * k * k * F.shock[i].w * .035;
    }
    vec3 c = textureLod(sampler2D(tSrc0, sLin), uv, 0.).rgb;
    if (PC.p1.y > .01) {  // 描画倍率を下げたときの輪郭補正
        vec2 e = F.res.zw; vec3 a = textureLod(sampler2D(tSrc0, sLin), uv + vec2(e.x, 0), 0.).rgb + textureLod(sampler2D(tSrc0, sLin), uv - vec2(e.x, 0), 0.).rgb + textureLod(sampler2D(tSrc0, sLin), uv + vec2(0, e.y), 0.).rgb + textureLod(sampler2D(tSrc0, sLin), uv - vec2(0, e.y), 0.).rgb;
        c = max(vec3(0.), c + (c - a * .25) * PC.p1.y);
    }
    if (feat(F_BLOOM)) c = mix(c, textureLod(sampler2D(tSrc1, sLin), uv, 0.).rgb, F.grade.w);
    if (feat(F_WEATHER) && F.weather.x + F.weather.y > .01) {
        vec2 q = P * F.view.z / 1280. * 9.;
        for (int i = 0; i < 3; i++) {
            float s = 1. + float(i) * .7; vec2 g = q * s + float(i) * 3.7;
            if (F.weather.x > .01) { vec2 r = vec2(g.x * 9. + g.y * 1.1, g.y * .75 + F.time.x * (5.2 + s)); vec2 id = floor(r); float h = hash1(uint(int(id.x) * 7919 + int(id.y) * 104729 + i)); vec2 f = fract(r); if (h < F.weather.x * .34) c += (F.amb.rgb * .55 + .05) * smoothstep(.5, .1, abs(f.x - .5) * 3.) * smoothstep(0., .35, f.y) * smoothstep(1., .72, f.y) * .5; }
            if (F.weather.y > .01) { vec2 r = g * 2.6 + vec2(sin(F.time.x * .6 + g.y) * .3 + F.time.x * .25, F.time.x * (.75 + .25 * s)); vec2 id = floor(r); float h = hash1(uint(int(id.x) * 6151 + int(id.y) * 13007 + i)); vec2 f = fract(r) - .5 - (vec2(h, fract(h * 7.)) - .5) * .6; if (h < F.weather.y * .55) c = mix(c, F.amb.rgb * 1.1 + F.sunCol.rgb * F.sun.w * .6 + .06, step(max(abs(f.x), abs(f.y)), .055 + .03 * h) * .85); }
        }
    }
    c += vec3(.75, .82, 1.) * F.weather.w;
    c = mix(c, luma(c) * F.tint.rgb * 2.2, F.tint.a);
    c = tone(c);
    if (feat(F_GRADE)) {
        float l = luma(c); c = max(vec3(0.), mix(vec3(l), c, F.grade.x)); c = clamp((c - .18) * F.grade.y + .18, 0., 1.);
        vec2 v = uv - .5; c *= 1. - dot(v, v) * F.grade.z;
    }
    c = toSrgb(c);
    c += (texelFetch(tNoise, ivec2(gl_FragCoord.xy) & 255, 0).r - .5) / 255.;
    o = vec4(c, 1.);
}
