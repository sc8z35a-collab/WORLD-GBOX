#version 460
// 地形: 全画面 1 パス。画素ごとに手前の行から順に「上面か崖の正面か」を決める。
// 計算量は画面の画素数だけで決まり、マップの広さには依存しない。
#include "common.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;

const uint G_SNOW = 25u, G_SEABED = 54u, G_REEF = 55u, G_LAVA = 42u, G_DIRT = 47u;
float VOX() { return feat(F_HD) ? 32. : 16.; }

vec4 noiseAt(ivec2 p) { return texelFetch(tNoise, p & 255, 0); }

struct Surf { vec3 alb; vec3 n; float rough, emis, h; };
// 地面素材の標本化。w はタイル座標 (崖では x, 高さ)
Surf ground(uint layer, vec2 w, bool cliff) {
    float gt = float(F.cfg.x), sz = feat(F_HD) ? 512. : 256., tp = sz / gt;  // 1 タイルの画素数
    float tpp = tp * F.view.w, lod = max(0., log2(tpp));
    vec2 t = vec2(w.x, -w.y) * tp;
    vec2 uv = (tpp < 1. ? sharpUv(t, tpp) : t) / sz;
    vec4 a = textureLod(sampler2DArray(tGroundA, sRep), vec3(uv, float(layer)), lod), b = textureLod(sampler2DArray(tGroundN, sRep), vec3(uv, float(layer)), lod);
    Surf s; s.alb = a.rgb; s.h = a.a; s.rough = b.b; s.emis = b.a;
    vec2 q = b.xy * 2. - 1.; float r = sqrt(max(0., 1. - dot(q, q)));
    s.n = cliff ? vec3(q.x, -r, q.y) : vec3(q, r);
    return s;
}

vec3 water(vec2 w, vec2 P, vec4 aux, uint gid, float sh, vec3 lm) {
    float d = aux.r, shore = max(0., (aux.g - .50196) * 31.875);  // 深さ 0..1, 岸からの距離 (タイル)
    float t = F.time.y;
    vec2 wv = floor(w * 16.) / 16.; if (F.view.z > 20.) wv = w;
    vec4 n0 = textureLod(sampler2D(tNoise, sRep), wv * .055 + vec2(t * .010, t * .006), 0.), n1 = textureLod(sampler2D(tNoise, sRep), wv * .145 + vec2(-t * .013, t * .017), 0.);
    vec2 sl = (vec2(n0.g, n0.b) + vec2(n1.b, n1.g) - 1.) * .55;
    // 海底 (浅いほど見える)
    vec3 deepC = mix(vec3(.008, .060, .170), vec3(.004, .030, .105), sat(d * 1.4 - .4)), midC = vec3(.010, .170, .300), shalC = vec3(.045, .360, .400);
    deepC = mix(deepC, F.tint.rgb * .08, F.tint.a * .5);
    vec3 col = d < .30 ? mix(shalC, midC, smoothstep(0., .30, d)) : mix(midC, deepC, smoothstep(.30, .95, d));
    if (d < .55) {
        Surf f = ground(gid == G_REEF ? G_REEF : G_SEABED, w + sl * .10, false);
        float ca = feat(F_WATER) ? pow(sat(1. - abs(n0.a + n1.a - 1.) * 5.), 3.) * .55 : 0.;
        vec3 fl = f.alb * vec3(.20, .62, .66) * (1. + ca);
        col = mix(fl, col, smoothstep(-.06, .34, d));
    }
    vec3 n = normalize(vec3(sl * (feat(F_WATER) ? .62 : .35), 1.));
    float nl = max(0., dot(n, F.sun.xyz));
    vec3 c = col * (F.sunCol.rgb * nl * mix(1., sh, .75) * F.sun.w + F.amb.rgb * 1.05 + lm * 1.2);
    // 空の映り込みと太陽のきらめき
    float fr = .06 + .30 * pow(1. - max(0., dot(n, vec3(0., -.7071, .7071))), 2.);
    c += F.amb.rgb * fr * (.65 + .35 * n0.b);
    if (feat(F_WATER)) {
        vec3 h = normalize(F.sun.xyz + vec3(0., -.7071, .7071));
        float g = pow(max(0., dot(normalize(vec3(sl * 1.7, 1.)), h)), 220.);
        c += F.sunCol.rgb * F.sun.w * sh * g * 5.;
        c += lm * pow(max(0., n.y * .5 + .6), 6.) * .35;
    }
    if (feat(F_REFLECT)) { vec4 r = textureLod(sampler2D(tRefl, sLin), vec2(P.x - F.view.x, F.view.y - P.y) * F.view.z * F.res.zw + .5 + sl * .012, 0.); c = mix(c, r.rgb * vec3(.62, .78, .86), r.a * .55); }
    // 岸の波。岸からの距離を時間でずらして線にする
    float fw = noiseAt(ivec2(floor(w * 16.))).r, wob = n0.g * 1.6;
    float ph = shore * 1.15 - t * .22 + wob, band = fract(ph);
    float line = smoothstep(.84, .97, band) * (1. - smoothstep(.97, 1., band)) * sat(1.10 - shore * .40);
    float edge = smoothstep(.42, .08, shore + (fw - .5) * .26 + sin(t * .35 + wob * 4.) * .10);
    float foam = max(step(.42, line * (.55 + fw * .8)), step(.5, edge + (fw - .5) * .3));
    if (shore < 3.6) c = mix(c, (F.sunCol.rgb * F.sun.w * sh * .75 + F.amb.rgb * 1.1 + lm) * vec3(.86, .95, .97), foam * .58);
    if (F.weather.x > .01) { float rp = noiseAt(ivec2(floor(w * 16.)) + ivec2(floor(F.time.x * 9.) * 37.)).r; c += step(.985 - F.weather.x * .03, rp) * (F.amb.rgb * .9 + F.sunCol.rgb * F.sun.w * .2); }
    return c;
}

vec3 teamCol(uint i) { return unpackRgb(T.team[i & 2047u].x); }

void main() {
    vec2 P = fromPixel(gl_FragCoord.xy);
    vec2 mp = F.map.xy;
    vec3 col; vec2 w = P; float z = 0.; bool top = true; uint gid = 0u; vec4 aux = vec4(0);
    bool inside = P.x >= 0. && P.x < mp.x && P.y >= 0. && P.y < mp.y + 6.;
    float far = F.lod.x;
    vec3 lm = lightAt(P);
    if (!inside) {  // 世界の外: 雲海
        // 引いて見るほど、大きな雲へなめらかに入れかわる
        float lv = clamp(log2(14. * max(abs(dFdx(P.x)), 1e-4)), 0., 6.), li = floor(lv); vec2 dr = F.time.x * vec2(.002, .001); float nn[2];
        for (int i = 0; i < 2; i++) { vec2 q = P * .02 * exp2(-li - float(i)) + dr; nn[i] = textureLod(sampler2D(tNoise, sRep), q, 0.).b * .6 + textureLod(sampler2D(tNoise, sRep), q * 2.3 + .3, 0.).b * .4; }
        float n = mix(nn[0], nn[1], lv - li), pt = exp2(lv);
        vec2 e = max(max(-P, P - vec2(mp.x, mp.y)), vec2(0.)); float dd = length(e);
        o = vec4(mix(vec3(.012, .022, .048), vec3(.10, .15, .24), smoothstep(.35, .75, n)) * (.35 + F.amb.rgb * 1.4 + F.sunCol.rgb * F.sun.w * .25) * (1. - .5 * sat(dd * .02 / pt)) * mix(.42, 1., smoothstep(0., 2.2 * pt, dd)), 1.);
        return;
    }
    if (far < 1.) {
        const float V = VOX();
        ivec2 vp = ivec2(floor(P * V)), v16 = ivec2(floor(P * 16.));
        vec4 nz = noiseAt(v16), ns = textureLod(sampler2D(tNoise, sRep), (vec2(vp) + .5) / V * 16. / 256. * .55, 0.);
        float jx = (ns.g - .5) * 1.15 + (nz.r - .5) * .12;
        int tx = clamp(int(floor((float(vp.x) + .5) / V + jx * .62)), 0, int(mp.x) - 1);
        float zs = F.amb.w * (1. / 16.);
        float zm = textureLod(sampler2D(tZmax, sLin), vec2(P.x, P.y - 2.) * F.map.zw, 0.).r * 255. * zs;
        int base = int(floor(P.y)), r = max(base - int(ceil(zm)) - 1, 0), rEnd = min(base + 1, int(mp.y) - 1);
        // 行の境目も有機的に崩す
        float ex = (textureLod(sampler2D(tNoise, sRep), vec2((float(vp.x) + .5) / V * 16. / 256. * .7, 0.5), 0.).g - .5);
        uvec4 t = uvec4(0); float e0 = 0., e1 = 0.;
        for (; r <= rEnd; r++) {
            t = texelFetch(tTile, ivec2(tx, r), 0); z = float(t.g) * zs;
            e1 = float(r + 1) + (texelFetch(tNoise, ivec2(vp.x * 16 / int(V) + r * 53, r * 97 + 7) & 255, 0).g - .5) * .85 + ex * .2;
            if (e1 + z > P.y) break;
        }
        r = min(r, rEnd);
        e0 = float(r) + (texelFetch(tNoise, ivec2(vp.x * 16 / int(V) + (r - 1) * 53, (r - 1) * 97 + 7) & 255, 0).g - .5) * .85 + ex * .2;
        gid = t.r & 63u;
        top = e0 + z <= P.y + .001;
        w = top ? vec2(P.x, P.y - z) : vec2(P.x, e0);
        aux = textureLod(sampler2D(tAux, sLin), w * F.map.zw, 0.);
        float cs = cloudShade(w);
        if ((t.r & 64u) != 0u && top) {
            float sh = sunShadow(w, 0., .06) * cs;
            col = water(w, P, aux, gid, sh, lm);
        } else {
            Surf s; float hf = P.y - e0, wash = 0.;
            uint gi = T.ground[gid];
            if (top) {
                s = ground(gid, w, false);
                // 大きな濃淡で繰り返しを隠す
                vec4 m = textureLod(sampler2D(tNoise, sRep), w * .0135, 0.);
                s.alb *= .84 + m.b * .32; s.alb = mix(s.alb, s.alb * vec3(1.10, 1.02, .82), (m.g - .5) * .7 * float((gi >> 8) & 1u));
                if (((gi >> 8) & 1u) != 0u) s.alb = mix(s.alb, F.leaf.rgb * (luma(s.alb) * 3.2), F.leaf.a * .55);
            } else {
                s = ground(gi & 63u, vec2(P.x, hf), true);
                float cap = (1.4 + ns.g * 2.6) / 16.;
                if (z - hf < cap) { Surf g2 = ground(gid, vec2(P.x, w.y + hf), false); s.alb = g2.alb * .86; s.n = normalize(vec3(g2.n.x, -1., .35)); s.emis = g2.emis; }
                else s.alb *= mix(.58, 1.05, sat((z - (z - hf)) / max(z, .3)));
            }
            // 積雪・焦げ・濡れ
            float sn = snowAt(aux.b) * 1.25 - (top ? (1. - s.h) * .28 : .45) - nz.r * .16;
            if (sn > 0.) { float k = smoothstep(0., .16, sn); vec3 sc = vec3(.84, .90, .97) * (.92 + nz.g * .12); s.alb = mix(s.alb, sc, k * .94); s.rough = mix(s.rough, .55, k); s.n = normalize(mix(s.n, top ? vec3(0, 0, 1) : s.n, k * .5)); }
            float bu = sat(aux.a * 1.3 - nz.g * .35); s.alb = mix(s.alb, vec3(.020, .017, .016), bu * .82);
            float spec = (1. - s.rough) * .55;
            if (F.misc.z > .01) { s.alb *= 1. - F.misc.z * .28 * s.rough; spec = max(spec, F.misc.z * .35 * smoothstep(.45, .25, s.h)); }
            // 水辺: 湿った帯と、寄せては返す波
            float inland = max(0., (.50196 - aux.g) * 31.875);
            if (top && inland < 2. && z < .30) {
                float reach = .34 + .30 * sin(F.time.y * .32 + (ns.g + nz.g * .3) * 6.), fr = inland - reach + (nz.r - .5) * .22;
                s.alb *= mix(1., .66, smoothstep(1.35, .35, inland)); spec = max(spec, .35 * smoothstep(1.1, .3, inland));
                wash = step(fr, 0.) * (.35 + .65 * step(-.16 - nz.r * .12, fr)) * step(.3, nz.r + (1. - inland));
            }
            float zz = top ? z : hf, sh = sunShadow(top ? w : vec2(w.x, w.y - .06), zz, top ? .07 : .12) * cs, ao = skyAo(top ? w : vec2(w.x, w.y - .15), zz);
            if (feat(F_RELIEF) && top) sh *= mix(1., smoothstep(.05, .55, s.h + .18), .35);
            if (wash > 0.) s.alb = mix(s.alb, vec3(.78, .90, .93), wash * .8);
            col = shade(s.alb, s.n, sh, ao, lm, spec, s.rough) + s.alb * s.emis * (gid == G_LAVA ? 5.5 * (.8 + .35 * sin(F.time.x * 1.3 + ns.b * 20.)) : 3.2);
        }
    }
    if (far > 0.) {
        vec2 q = P; vec4 a = textureLod(sampler2D(tAux, sLin), q * F.map.zw, 0.);
        float l = max(0., log2(F.view.w));
        vec4 c = textureLod(sampler2D(tColor, sLin), q * F.map.zw, l);
        float cs = cloudShade(q);
        vec3 fc = c.rgb * (F.sunCol.rgb * F.sun.w * .74 * cs + F.amb.rgb * .98);
        fc += c.rgb * c.a * mix(.35, 3.2, F.sunCol.a);
        col = far >= 1. ? fc : mix(col, fc, far);
        if (far >= .5) { w = q; top = true; }
    }
    // 国境と領土の塗り
    if (F.lod.y > 0. || F.lod.z > 0.) {
        ivec2 zc = ivec2(floor(w * .25)); uint own = texelFetch(tOwner, clamp(zc, ivec2(0), ivec2(mp * .25) - 1), 0).r;
        if (own != 0u && w.y < mp.y) {
            vec3 tc = teamCol(own); float bw = clamp(2.2 * F.view.w, .10, 3.2) , gw = bw * 3.4;
            vec2 f = (w * .25 - vec2(zc)) * 4.; float e = 9.;
            if (f.x < gw && texelFetch(tOwner, max(zc - ivec2(1, 0), ivec2(0)), 0).r != own) e = min(e, f.x);
            if (4. - f.x < gw && texelFetch(tOwner, min(zc + ivec2(1, 0), ivec2(mp * .25) - 1), 0).r != own) e = min(e, 4. - f.x);
            if (f.y < gw && texelFetch(tOwner, max(zc - ivec2(0, 1), ivec2(0)), 0).r != own) e = min(e, f.y);
            if (4. - f.y < gw && texelFetch(tOwner, min(zc + ivec2(0, 1), ivec2(mp * .25) - 1), 0).r != own) e = min(e, 4. - f.y);
            float day = .45 + .55 * luma(F.sunCol.rgb * F.sun.w + F.amb.rgb);
            vec3 lit = tc * day * 1.15;
            col = mix(col, lit, F.lod.z * (top ? 1. : .6));
            float ln = smoothstep(bw, bw * .72, e), gl = sat(1. - e / gw);
            col = mix(col, lit * 1.2, (ln * .92 + gl * gl * .34) * F.lod.y * (top ? 1. : .5));
            if (own == F.cfg.z) col += tc * (.05 + .05 * sin(F.time.x * 3.)) + tc * ln * .5;
        }
    }
    // 神の手の範囲
    if (F.brush.w > .5) {
        vec2 bd = w - F.brush.xy; vec2 td = floor(w) + .5 - F.brush.xy;
        float r = F.brush.z, d = F.brush.w > 1.5 ? max(abs(td.x), abs(td.y)) : length(td);
        bool in0 = d <= r; vec2 g = abs(fract(w) - .5);
        if (in0) col = mix(col, F.brushCol.rgb, .20 + .06 * sin(F.time.x * 5.) + (max(g.x, g.y) > .5 - .75 * F.view.w ? .22 : 0.));
        float rd = F.brush.w > 1.5 ? max(abs(bd.x), abs(bd.y)) - r - .5 : length(bd) - r - .35;
        col = mix(col, F.brushCol.rgb * 1.6, smoothstep(1.8 * F.view.w, .6 * F.view.w, abs(rd)) * .9);
    }
    // 霧
    if (F.weather.z > .01) { float n = textureLod(sampler2D(tNoise, sRep), P * .011 + F.time.x * vec2(.004, .001), 0.).b; col = mix(col, F.amb.rgb * 1.3 + F.sunCol.rgb * F.sun.w * .28, F.weather.z * (.35 + .65 * n)); }
    o = vec4(col, 1.);
}
