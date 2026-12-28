#version 460
#include "common.glsl"
layout(location = 0) in vec3 vT;
layout(location = 1) in vec3 vP;
layout(location = 2) flat in uvec4 vI;
layout(location = 3) flat in vec4 vZ;
layout(location = 0) out vec4 o;
void main() {
    float tpp = vZ.z * F.view.w, lod = max(0., log2(tpp) - .25);
    vec2 t = tpp < 1. ? sharpUv(vT.xy, tpp) : vT.xy;
    float asz = float(F.cfg.y);
    vec4 a = textureLod(sampler2DArray(tAtlasA, sLin), vec3(t / asz, vT.z), lod);
    float hide = float((vI.y >> 16) & 255u) * (1. / 16.) * F.amb.w;
    if (hide > 0. && vP.z < hide) discard;   // 隠れる高さが 0 のときは、原点より下にある画素 (前に出した足・髪) も描く
    bool cut = (vI.w & 0x100000u) != 0u;        // 建てかけ・くずれ: 不透明度の欄を「残っている高さ」として使う
    float cover = a.a, fade = cut ? 1. : float(vI.y >> 24) / 255.;
    if (fade < .99) { ivec2 px = ivec2(gl_FragCoord.xy); float d = float(((px.x ^ px.y) & 1) * 8 + (px.y & 1) * 4 + (((px.x ^ px.y) >> 1) & 1) * 2 + ((px.y >> 1) & 1)) / 16.; if (fade <= d + .03) discard; }
    if (feat(F_A2C)) { cover = sat((cover - .5) / max(fwidth(cover), .001) + .5); if (cover < .02) discard; } else if (cover < .5) discard;
    vec4 b = textureLod(sampler2DArray(tAtlasB, sLin), vec3(t / asz, vT.z), max(0., lod - (feat(F_HD) ? 1. : 0.)));
    if (cut && b.b * 255. + (texelFetch(tNoise, ivec2(vT.xy) & 255, 0).r - .5) * 18. > float(vI.y >> 24)) discard;
    int ml = int(lod + .5); uint code = texelFetch(tAtlasC, ivec3(ivec2(vT.xy) >> ml, int(vT.z + .5)), ml).r;
    vec3 n; n.xy = b.xy * 2. - 1.; n.z = sqrt(max(0., 1. - dot(n.xy, n.xy))); if ((vI.w & 0x10000u) != 0u) n.x = -n.x;
    vec3 alb = a.rgb; float l = luma(alb), emis = 0.; vec3 ecol = vec3(0);
    if (code != 0u) {
        if (code < 8u) alb = mix(alb, unpackRgb(T.pal[vI.x & 255u]) * (l * 1.9), float(code) / 7.);
        else if (code < 16u) alb = mix(alb, unpackRgb(T.pal[(vI.x >> 8) & 255u]) * (l * 1.9), float(code - 7u) / 8.);
        else if (code < 80u) alb = mix(alb, unpackRgb(T.team[vI.y & 2047u].x) * (l * 1.9), float(code - 16u) / 63.);
        else if (code < 96u) alb = mix(alb, unpackRgb(T.team[vI.y & 2047u].y) * (l * 1.9), .9);
        else if (code < 104u) alb = unpackRgb(T.pal[(vI.x >> 16) & 255u]) * (l * 1.9);
        else if (code < 112u) alb = unpackRgb(T.pal[vI.x >> 24]) * (l * 1.9);
        else if (code < 128u) { alb *= vec3(.82, .85, .80) + (vec3(vZ.w, fract(vZ.w * 7.), fract(vZ.w * 13.)) - .5) * vec3(.30, .20, .20); alb = mix(alb, F.leaf.rgb * (l * 2.6) * (.8 + .4 * vZ.w), F.leaf.a * step(0., vZ.w)); }
        else {
            uint k = code & 127u;
            if (k < 8u) { emis = 2.4; ecol = alb; }
            else {  // 窓: 個体と窓番号の乱数で点灯時刻が違う
                float r = fract(float(k) * .6180 + vZ.w * 17.); float on = step(r, F.misc.x) * F.sunCol.a;
                float w2 = fract(float(k) * .377 + vZ.w * 5.); vec3 wc = w2 < .72 ? vec3(1., .66, .30) : (w2 < .90 ? vec3(1., .86, .62) : vec3(.62, .84, 1.));
                ecol = wc * (.35 + l * 1.3); emis = on * 2.1;
            }
        }
    }
    uint fx = vI.z;
    float sn = snowAt(float(fx & 15u) / 15.), bu = float((fx >> 4) & 15u) / 15.;
    float z = b.b * vZ.y, wz = vZ.x + z; vec2 w = vec2(vP.x, vP.y - wz);
    if (sn > 0.) { float g = texelFetch(tNoise, ivec2(floor(vec2(vT.x, vT.y) * (feat(F_HD) ? .5 : 1.))) & 255, 0).r; float k = smoothstep(1.02 - sn * .72, 1.12 - sn * .72, n.z + g * .22) ; alb = mix(alb, vec3(.86, .92, .98), k * .95); emis *= 1. - k; }
    if (bu > 0.) { alb = mix(alb, vec3(.018, .016, .015), bu * .85); emis *= 1. - bu; }
    float spec = b.a, sh = sunShadow(w, wz, .20) * cloudShade(w), ao = mix(1., skyAo(w, wz + .25), .55);
    if (F.misc.z > .01) spec = max(spec, F.misc.z * .22 * max(0., n.z));
    vec3 c = shade(alb, n, sh, ao, lightAt(vP.xy), spec, .45) + ecol * emis;
    float fl = float((fx >> 8) & 15u) / 15.; if ((vI.w & 0x40000u) == 0u && fl > 0.) c = mix(c, vec3(2.2, 1.9, 1.6), fl * .7);
    if ((vI.w & 0x80000u) != 0u) c += alb * 1.2 + vec3(.05, .10, .16);  // 光をまとう個体
    if (F.weather.z > .01) c = mix(c, F.amb.rgb * 1.3 + F.sunCol.rgb * F.sun.w * .28, F.weather.z * .42);
    o = vec4(c, feat(F_A2C) ? cover : 1.);
}
