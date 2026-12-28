#include "game/render/scene.h"

namespace gb::render {

Settings Settings::preset(int q) {
    Settings s;
    s.quality = q;
    if (q == 0) {
        s.soft = false;
        s.ao = false;
        s.water = false;
        s.clouds = false;
        s.spec = false;
        s.reflect = false;
        s.relief = false;
        s.msaa = false;
        s.bloomAmt = .05f;
    } else if (q == 1) {
        s.msaa = false;
        s.relief = false;
    } else {
        s.msaa = true;
        s.bloomAmt = .08f;
    }
    return s;
}

Env makeEnv(f32 day, f32 season) {
    Env e;
    f32 a = (day - .25f) * TAU, h = std::sin(a), c = std::cos(a);  // h: 高度, c: 東西
    f32 dayK = smoothstep(-.10f, .16f, h), low = 1 - smoothstep(.05f, .55f, std::fabs(h));
    f32 hh = std::fabs(h);
    e.sunDir = normalize(vec3{c * .95f + .22f, -.58f, .42f + .62f * hh});
    vec3 noon{1.f, .955f, .86f}, dusk{1.f, .55f, .26f}, moon{.42f, .56f, .95f};
    e.sunCol = lerp(moon, lerp(noon, dusk, low), dayK);
    e.sunI = lerp(.30f, lerp(1.20f, 1.05f, low), dayK);
    e.amb = lerp(vec3{.075f, .110f, .235f}, lerp(vec3{.27f, .345f, .47f}, vec3{.33f, .28f, .35f}, low), dayK);
    e.ground = lerp(vec3{.045f, .06f, .11f}, lerp(vec3{.21f, .20f, .165f}, vec3{.23f, .17f, .13f}, low), dayK);
    e.night = 1 - dayK;
    e.exposure = lerp(1.75f, 1.02f, dayK);
    // 点灯率: 日没直後が最大、深夜に減る
    f32 n = std::fabs(day - .5f) * 2;  // 0 = 正午, 1 = 真夜中
    e.windowOn = smoothstep(.40f, .55f, n) * lerp(.86f, .30f, smoothstep(.72f, .98f, n));
    f32 s = std::fmod(season + 4, 4.f);
    auto bump = [&](f32 c0, f32 w) {
        f32 d = std::fabs(s - c0);
        d = tmin(d, 4 - d);
        return smoothstep(w, w * .35f, d);
    };
    vec3 spring{.36f, .62f, .16f}, autumn{.86f, .36f, .06f}, winter{.46f, .42f, .34f};
    f32 ks = bump(.5f, .8f) * .22f, ka = bump(2.5f, .85f) * .78f, kw = bump(3.5f, .8f) * .40f, k = ks + ka + kw;
    if (k > 0) e.leaf = (spring * ks + autumn * ka + winter * kw) / k;
    e.leafK = tmin(k, .82f);
    e.snowLine = lerp(.90f, .60f, bump(3.5f, 1.05f));
    return e;
}

}  // namespace gb::render
