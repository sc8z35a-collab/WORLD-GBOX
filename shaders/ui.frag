#version 460
#include "common.glsl"
layout(location = 0) in vec2 vL;
layout(location = 1) in vec2 vS;
layout(location = 2) flat in vec4 vRect;
layout(location = 3) flat in vec4 vUvr;
layout(location = 4) flat in uvec4 vCol;
layout(location = 5) flat in vec4 vClip;
layout(location = 0) out vec4 o;
vec4 rgba(uint c) { return vec4(c & 255u, (c >> 8) & 255u, (c >> 16) & 255u, c >> 24) / 255.; }
float box(vec2 p, vec2 h, float r) { vec2 q = abs(p) - h + r; return length(max(q, 0.)) + min(max(q.x, q.y), 0.) - r; }
float seg(vec2 p, vec2 a, vec2 b) { vec2 d = b - a; return length(p - a - d * clamp(dot(p - a, d) / dot(d, d), 0., 1.)); }
void main() {
    if (vS.x < vClip.x || vS.y < vClip.y || vS.x > vClip.z || vS.y > vClip.w) discard;
    uint k = vCol.w & 255u; vec4 c0 = rgba(vCol.x), c1 = rgba(vCol.y), c2 = rgba(vCol.z);
    vec2 sz = vRect.zw, m = vL - sz * .5;
    if (k == 1u) {  // 角丸の板 (影・すりガラス・縁)
        float r = min(vUvr.x, min(sz.x, sz.y) * .5), d = box(m, sz * .5, r), a = sat(.5 - d);
        vec4 c = mix(c0, c1, sat(vL.y / sz.y));
        if (vUvr.w > 0.) {
            vec3 g = textureLod(sampler2D(tSrc1, sLin), vS * PC.p0.zw, 0.).rgb; g = toSrgb(g / (1. + g * .8));
            c.rgb = mix(mix(g, vec3(luma(g)), .25) * .75 + .04, c.rgb, c.a); c.a = mix(c.a, 1., vUvr.w);
        }
        float hi = smoothstep(1.5, 0., abs(d + 1.2)) * sat(1. - vL.y / (sz.y * .5)) * .22 * float((vCol.w >> 8) & 1u); c.rgb += hi;
        if (vUvr.y > 0.) { float b = sat(d + vUvr.y + .5) * c2.a; c = vec4(mix(c.rgb, c2.rgb, b), max(c.a, b)); }
        c.a *= a;
        if (vUvr.z > 0.) { float sh = 1. - smoothstep(-vUvr.z * .3, vUvr.z, box(m - vec2(0., vUvr.z * .28), sz * .5, r + 2.)); sh = sh * sh * .50 * (1. - a) * max(c0.a, .4); c = vec4(c.rgb * c.a, c.a) + vec4(0, 0, 0, sh) * (1. - c.a); c.rgb /= max(c.a, 1e-4); }
        o = c;
    } else if (k == 2u) {  // 文字 (距離場)
        vec2 uv = mix(vUvr.xy, vUvr.zw, vL / sz); float d = textureLod(sampler2D(tFont, sLin), uv, 0.).r, w = max(fwidth(d) * .75, .02);
        float a = smoothstep(.5 - w, .5 + w, d), ow = float((vCol.w >> 8) & 255u) / 255. * .44;   // ふちの太さ 0..1
        o = vec4(c0.rgb, c0.a * a);
        if (ow > 0.) { float b = smoothstep(.5 - ow - w, .5 - ow + w, d) * c1.a; o = vec4(mix(c1.rgb, c0.rgb, a * c0.a), max(a * c0.a, b)); }
    } else if (k == 3u) {  // アイコン
        vec2 uv = mix(vUvr.xy, vUvr.zw, vL / sz); float lod = max(0., log2((vUvr.z - vUvr.x) * 2048. / max(sz.x, 1.)) - .35);
        vec4 t = textureLod(sampler2DArray(tIcons, sLin), vec3(uv, float((vCol.w >> 16) & 255u)), lod); t.rgb = toSrgb(t.rgb);
        if (((vCol.w >> 8) & 1u) != 0u) t.rgb = vec3(luma(t.rgb)) * .8;
        o = t * c0;
    } else if (k == 4u) {  // 円弧
        float R = min(sz.x, sz.y) * .5, d = abs(length(m) - R + vUvr.z * .5) - vUvr.z * .5, an = fract(atan(m.x, -m.y) / TAU);
        o = c0; o.a *= sat(.5 - d) * (an <= vUvr.y ? 1. : 0.); vec4 b = c1; b.a *= sat(.5 - d); o = mix(b, vec4(o.rgb, max(o.a, b.a)), o.a > 0. ? c0.a : 0.);
    } else if (k == 5u) {  // 円
        o = c0; o.a *= sat(.5 - length(m) + min(sz.x, sz.y) * .5);
    } else if (k == 6u) {
        o = c0; float d = seg(vL, vec2(0), vec2(vRect.x, .001)) - vRect.y * .5; o.a *= sat(.5 - d);
    } else if (k == 7u) {  // 記号
        float s = min(sz.x, sz.y) * .5, d = 9.; vec2 p = m / s; float w = .13; uint t = uint(vUvr.x);
        if (t == 0u) { d = max(max(-p.x - .45, abs(p.y) - (.62 - p.x) * .66), -1.); }                                      // 再生
        else if (t == 1u) d = box(vec2(abs(p.x) - .32, p.y), vec2(.17, .62), .08);                                          // 一時停止
        else if (t == 2u) d = min(seg(p, vec2(-.5, -.5), vec2(.5, .5)), seg(p, vec2(-.5, .5), vec2(.5, -.5))) - w;            // 閉じる
        else if (t == 3u) d = min(seg(p, vec2(-.6, 0), vec2(.6, 0)), seg(p, vec2(0, -.6), vec2(0, .6))) - w;                // 足す
        else if (t == 4u) d = seg(p, vec2(-.6, 0), vec2(.6, 0)) - w;                                                       // 引く
        else if (t == 5u) d = min(seg(p, vec2(-.55, .05), vec2(-.15, .45)), seg(p, vec2(-.15, .45), vec2(.6, -.45))) - w;     // 済み
        else if (t == 6u) d = min(min(seg(p, vec2(-.6, -.45), vec2(.6, -.45)), seg(p, vec2(-.6, 0), vec2(.6, 0))), seg(p, vec2(-.6, .45), vec2(.6, .45))) - w * .9;  // 一覧
        else if (t == 7u) d = min(seg(p, vec2(-.25, -.5), vec2(.25, 0)), seg(p, vec2(.25, 0), vec2(-.25, .5))) - w;          // 右
        else if (t == 8u) d = min(seg(p, vec2(.25, -.5), vec2(-.25, 0)), seg(p, vec2(-.25, 0), vec2(.25, .5))) - w;          // 左
        else if (t == 9u) d = min(seg(p, vec2(-.5, -.25), vec2(0, .25)), seg(p, vec2(0, .25), vec2(.5, -.25))) - w;          // 下
        else if (t == 10u) d = min(seg(p, vec2(-.5, .25), vec2(0, -.25)), seg(p, vec2(0, -.25), vec2(.5, .25))) - w;         // 上
        else if (t == 11u) d = min(max(max(-p.x - .72, abs(p.y) - (.02 - p.x) * .8), -1.), max(max(-p.x - .02, abs(p.y) - (.72 - p.x) * .8), -1.));  // 早送り
        else if (t == 12u) { float a = atan(p.x, -p.y), sg = TAU / 5., q = abs(mod(a + sg * .5 + TAU, sg) - sg * .5) / (sg * .5); d = length(p) - .85 * .42 / (.42 + .58 * q); }  // 星
        else if (t == 13u) d = max(abs(p.x), abs(p.y)) - .5;                                                                // 停止
        o = c0; o.a *= sat(.5 - d * s);
    } else if (k == 8u) {  // 小さな地図
        vec2 uv = mix(vUvr.xy, vUvr.zw, vL / sz); float r = float((vCol.w >> 8) & 255u), d = box(m, sz * .5, r);
        vec3 c = textureLod(sampler2D(tColor, sLin), uv, max(0., log2((vUvr.z - vUvr.x) * F.map.x / max(sz.x, 1.)))).rgb;
        uint own = texelFetch(tOwner, clamp(ivec2(uv * F.map.xy * .25), ivec2(0), ivec2(F.map.xy * .25) - 1), 0).r;
        if (own != 0u) c = mix(c, unpackRgb(T.team[own & 2047u].x), .55);
        if (uv.x < 0. || uv.y < 0. || uv.x > 1. || uv.y > 1.) c = vec3(.01, .02, .04);
        o = vec4(toSrgb(c * 1.25), c0.a * sat(.5 - d));
    } else if (k == 10u) {  // 小さな絵 (写真・世界の下見・タイムラプス)
        vec2 e = vec2(.5 / 1024.), uv = clamp(mix(vUvr.xy, vUvr.zw, vL / sz), min(vUvr.xy, vUvr.zw) + e, max(vUvr.xy, vUvr.zw) - e); float r = float((vCol.w >> 8) & 255u);
        o = vec4(textureLod(sampler2D(tPic, sLin), uv, 0.).rgb, c0.a * sat(.5 - box(m, sz * .5, r)));
    } else {  // 9: 住民などの肖像
        vec2 uv = mix(vUvr.xy, vUvr.zw, vL / sz); uint L = vCol.w >> 16; float as = float(F.cfg.y);
        vec4 a = textureLod(sampler2DArray(tAtlasA, sLin), vec3((sharpUv(uv, abs(vUvr.z - vUvr.x) / max(sz.x, 1.))) / as, float(L)), 0.);
        if (a.a < .5) discard;
        uint code = texelFetch(tAtlasC, ivec3(ivec2(uv), int(L)), 0).r; vec3 n = textureLod(sampler2DArray(tAtlasB, sLin), vec3(uv / as, float(L)), 0.).xyz * 2. - 1.; vec3 alb = a.rgb; float l = luma(alb);
        if (code >= 1u && code < 8u) alb = mix(alb, unpackRgb(T.pal[vCol.x & 255u]) * (l * 1.9), float(code) / 7.);
        else if (code >= 8u && code < 16u) alb = mix(alb, unpackRgb(T.pal[(vCol.x >> 8) & 255u]) * (l * 1.9), float(code - 7u) / 8.);
        else if (code >= 16u && code < 80u) alb = mix(alb, unpackRgb(T.team[vCol.y & 2047u].x) * (l * 1.9), float(code - 16u) / 63.);
        else if (code >= 80u && code < 96u) alb = mix(alb, unpackRgb(T.team[vCol.y & 2047u].y) * (l * 1.9), .9);
        else if (code >= 96u && code < 104u) alb = unpackRgb(T.pal[(vCol.x >> 16) & 255u]) * (l * 1.9);
        else if (code >= 104u && code < 112u) alb = unpackRgb(T.pal[vCol.x >> 24]) * (l * 1.9);
        float nz = sqrt(max(0., 1. - dot(n.xy, n.xy))), nl = max(0., dot(vec3(n.xy, nz), normalize(vec3(-.55, -.55, .85))));
        o = vec4(toSrgb(clamp(alb * (nl * 1.5 + .55), 0., 1.)), c2.a);
    }
    if (o.a <= 0.) discard;
}
