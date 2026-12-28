#include "game/audio/clips.h"

namespace gb::audio {
const char* const CLIP_NAME[(int)S::COUNT] = {"Tap", "Open", "Close", "Pick", "Deny", "Dab", "Notice", "Big", "Save", "Tick", "Hit1", "Hit2", "Hit3",
    "Clang1", "Clang2", "Gun1", "Gun2", "Cannon", "Boom1", "Boom2", "BigBoom", "Thunder1", "Thunder2", "Whoosh", "Spark", "Splash1", "Splash2",
    "Heal", "Magic", "Curse", "Level", "Knock1", "Knock2", "Crumble1", "Crumble2", "Chop1", "Chop2", "Mine1", "Mine2", "Coin", "Heart", "Snow",
    "Beam", "Ring", "Birth", "Death", "Cheer", "Harvest", "Rocket", "Warp", "Firework1", "Firework2", "Dust", "Bird1", "Bird2", "Bird3", "Bird4",
    "Bird5", "Crow", "Owl", "Gull", "Frog", "Dog", "Wolf", "Sheep", "Cow", "Hen", "Horse", "Elephant", "Roar", "Whale", "Pig", "Monkey", "Bee", "Cat",
    "Ghost", "Slime", "Squeak", "Stomp", "Anvil", "Whistle", "Bell", "Horn", "Chime", "FrameLow", "FrameHigh", "Taiko", "Shaker", "Wood", "Clap",
    "Kick", "Rim", "Hat", "Swell", "LWind", "LLeaves", "LSea", "LRiver", "LRain", "LStorm", "LNight", "LFire", "LLava", "LTown", "LMachine",
    "LTraffic", "LFuture", "LSpace"};

namespace {
constexpr f32 DT = 1.f / RATE;
struct P {
    f32 k, a, t;
};  // 倍率・大きさ・消えるまでの秒
using Ps = std::initializer_list<P>;
struct Vowel {
    f32 f1, f2, f3;
};  // 声の形 (響く所)
constexpr Vowel A_{800, 1250, 2700}, O_{480, 850, 2500}, U_{340, 760, 2300}, E_{560, 1850, 2600}, I_{320, 2300, 3000};

struct Svf {  // 音の高さを動かせるふるい
    f32 a = 0, b = 0, g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    void set(f32 f, f32 q) {
        g = std::tan(PI * clamp(f, 20.f, 21000.f) * DT);
        k = 1 / tmax(q, .3f);
        a1 = 1 / (1 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    f32 low = 0, band = 0, high = 0;
    GB_INLINE void run(f32 x) {
        const f32 v3 = x - b, v1 = a1 * a + a2 * v3, v2 = b + a2 * a + a3 * v3;
        a = 2 * v1 - a;
        b = 2 * v2 - b;
        low = v2;
        band = v1 * k;
        high = x - band - v2;
    }
};
enum F : u8 { LOW, BAND, HIGH };
enum W : u8 { SIN, TRI, SAW, PULSE };

struct Syn {
    std::vector<f32> x;
    Rng r;
    Syn(f32 sec, u64 seed) : x((size_t)(sec * RATE), 0.f), r(seed) {}
    int at(f32 t) const { return clamp((int)(t * RATE), 0, (int)x.size()); }
    static f32 env(f32 t, f32 dur, f32 atk, f32 curve) {
        return t < atk ? t / atk : std::exp(-curve * (t - atk) / tmax(dur - atk, .001f)) * sat((dur - t) / tmin(dur * .3f, .02f));
    }

    void ding(f32 t0, f32 f, Ps m, f32 g, f32 atk = .0008f) {  // たたいて鳴る物
        const int b = at(t0);
        for (const P& p : m) {
            const f32 w = TAU * p.k * f * DT;
            if (w > 2.7f) continue;
            const f32 R = std::exp(-6.9f / (p.t * RATE)), c = 2 * R * std::cos(w), d = -R * R;
            f32 y1 = 0, y2 = -std::sin(w) * p.a * g;
            const int n = tmin((int)x.size(), b + (int)(p.t * 1.25f * RATE));
            for (int i = b; i < n; i++) {
                const f32 y = c * y1 + d * y2;
                y2 = y1;
                y1 = y;
                x[(size_t)i] += y * sat((f32)(i - b) * DT / atk);
            }
        }
    }
    void hiss(f32 t0, f32 dur, f32 g, F type, f32 f0, f32 f1, f32 q = .7f, f32 atk = .001f, f32 curve = 5,
        f32 shape = 1) {  // ざあっという音。高さが f0 から f1 へ動く
        const int b = at(t0), n = tmin((int)x.size() - b, (int)(dur * RATE));
        Svf s;
        for (int i = 0; i < n; i++) {
            const f32 t = (f32)i * DT;
            if (!(i & 15)) s.set(f0 * std::pow(f1 / f0, std::pow(t / dur, shape)), q);
            s.run(r.range(-1, 1));
            x[(size_t)(b + i)] += (type == LOW ? s.low : (type == BAND ? s.band * 1.6f : s.high)) * g * env(t, dur, atk, curve);
        }
    }
    void tone(
        f32 t0, f32 dur, f32 g, W w, f32 f0, f32 f1, f32 atk = .003f, f32 curve = 4, f32 vibHz = 0, f32 vib = 0, f32 shape = 1) {  // 高さが動く音
        const int b = at(t0), n = tmin((int)x.size() - b, (int)(dur * RATE));
        f32 ph = 0;
        for (int i = 0; i < n; i++) {
            const f32 t = (f32)i * DT, f = f0 * std::pow(f1 / f0, std::pow(t / dur, shape)) * (1 + vib * std::sin(TAU * vibHz * t));
            ph += f * DT;
            ph -= std::floor(ph);
            x[(size_t)(b + i)] += wave(w, ph, f) * g * env(t, dur, atk, curve);
        }
    }
    static f32 wave(W w, f32 p, f32 f) {  // 角のある波は、角を少し丸める
        const f32 d = tmin(.45f, f * DT);
        auto blep = [d](f32 t) {
            if (t < d) {
                t /= d;
                return t + t - t * t - 1;
            }
            if (t > 1 - d) {
                t = (t - 1) / d;
                return t * t + t + t + 1;
            }
            return 0.f;
        };
        switch (w) {
            case SIN: return std::sin(TAU * p);
            case TRI: return 1 - 4 * std::fabs(p - .5f);
            case SAW: return 2 * p - 1 - blep(p);
            default: return (p < .3f ? 1.f : -1.f) + blep(p) - blep(p < .7f ? p + .3f : p - .7f) + .4f;
        }
    }
    // 声: のどの波と息を、口の形のふるいに通す。path: {時間 0..1, 高さ Hz, 大きさ, 口の形}
    struct Key {
        f32 t, f, a;
        Vowel v;
    };
    void voice(f32 t0, f32 dur, f32 g, std::initializer_list<Key> path, f32 breath = .1f, f32 rough = 0, f32 vibHz = 5.5f, f32 vib = .012f,
        f32 trem = 0, f32 tremHz = 0, f32 wide = 5) {
        const int b = at(t0), n = tmin((int)x.size() - b, (int)(dur * RATE));
        const Key* K = path.begin();
        const int kn = (int)path.size();
        Svf s[3];
        f32 ph = r.f(), jit = 0, amp = 0;
        int k = 0;
        for (int i = 0; i < n; i++) {
            const f32 t = (f32)i * DT, u = t / dur;
            while (k < kn - 2 && u > K[k + 1].t) k++;
            const f32 q = kn < 2 ? 0.f : sat((u - K[k].t) / tmax(.001f, K[k + 1].t - K[k].t)), e = q * q * (3 - 2 * q);
            const Key &c = K[k], &d = K[tmin(k + 1, kn - 1)];
            if (!(i & 31)) {
                jit = r.range(-1, 1);
                const f32 f[3] = {lerp(c.v.f1, d.v.f1, e), lerp(c.v.f2, d.v.f2, e), lerp(c.v.f3, d.v.f3, e)};
                for (int j = 0; j < 3; j++) s[j].set(f[j], wide * (j ? 1.6f : 1.f));
            }
            const f32 f = lerp(c.f, d.f, e) * (1 + vib * std::sin(TAU * vibHz * t) + rough * .25f * jit);
            amp += (lerp(c.a, d.a, e) - amp) * .01f;
            ph += f * DT;
            ph -= std::floor(ph);
            const f32 nz = r.range(-1, 1), src = wave(SAW, ph, f) * (1 - rough * .6f + rough * nz) + nz * breath;
            f32 y = src * .08f;
            static constexpr f32 G[3] = {1, .62f, .28f};
            for (int j = 0; j < 3; j++) {
                s[j].run(src);
                y += s[j].band * G[j];
            }
            x[(size_t)(b + i)] += y * amp * g * (1 - trem * (.5f + .5f * std::sin(TAU * tremHz * t))) * sat((f32)(n - i) / 300.f);
        }
    }
    void crackle(f32 t0, f32 dur, f32 g, f32 rate, f32 f0, f32 f1, f32 t60 = .006f, f32 fade = 3) {  // ぱちぱち
        const int b = at(t0), n = tmin((int)x.size() - b, (int)(dur * RATE));
        for (int i = 0; i < n; i++)
            if (r.f() < rate * DT * std::exp(-fade * (f32)i / (f32)n)) {
                const f32 f = f0 * std::pow(f1 / f0, r.f()), a = g * (.2f + .8f * sq(r.f())) * std::exp(-fade * .5f * (f32)i / (f32)n);
                const int m = tmin((int)x.size() - b - i, (int)(t60 * RATE * (1 + r.f())));
                const f32 w = TAU * f * DT, d = std::exp(-6.f / (f32)tmax(1, m));
                f32 e = a;
                for (int j = 0; j < m; j++) {
                    x[(size_t)(b + i + j)] += std::sin(w * (f32)j) * e;
                    e *= d;
                }
            }
    }
    void drive(f32 k) {
        for (f32& v : x) v = std::tanh(v * k) / std::tanh(k);
    }
    void low(f32 f) {
        Svf s;
        s.set(f, .6f);
        for (f32& v : x) {
            s.run(v);
            v = s.low;
        }
    }
    void high(f32 f) {
        Svf s;
        s.set(f, .6f);
        for (f32& v : x) {
            s.run(v);
            v = s.high;
        }
    }
    void room(f32 mix, f32 sec) {  // 小さな響き
        static constexpr int L[6] = {1117, 1361, 1613, 1867, 2131, 2389};
        std::vector<f32> d[6];
        int p[6]{};
        f32 lp[6]{}, g[6];
        for (int k = 0; k < 6; k++) {
            d[k].assign((size_t)L[k], 0.f);
            g[k] = std::pow(10.f, -3.f * (f32)L[k] / (sec * RATE));
        }
        for (f32& v : x) {
            f32 s = 0, o = 0;
            f32 q[6];
            for (int k = 0; k < 6; k++) {
                lp[k] += (d[k][(size_t)p[k]] - lp[k]) * .5f;
                q[k] = lp[k] * g[k];
                s += q[k];
                o += k & 1 ? -q[k] : q[k];
            }
            s /= 3;
            for (int k = 0; k < 6; k++) {
                d[k][(size_t)p[k]] = v + q[k] - s;
                if (++p[k] >= L[k]) p[k] = 0;
            }
            v += o * mix;
        }
    }
    void loop(f32 sec) {  // 終わりを初めへ重ねて、つなぎ目を消す。x は sec より長く作っておく
        const int n = (int)(sec * RATE), m = (int)x.size() - n;
        if (m <= 0) return;
        for (int i = 0; i < m; i++) {
            const f32 u = (f32)i / (f32)m, a = std::sin(u * PI * .5f), b = std::cos(u * PI * .5f);
            x[(size_t)i] = x[(size_t)i] * a + x[(size_t)(n + i)] * b;
        }
        x.resize((size_t)n);
    }
    Clip done(f32 peak, bool loop = false) {
        f32 m = 0;
        f64 dc = 0;
        for (f32 v : x) dc += v;
        dc /= (f64)tmax<size_t>(1, x.size());
        for (f32& v : x) {
            v -= (f32)dc;
            m = tmax(m, std::fabs(v));
        }
        const f32 k = peak / tmax(m, 1e-6f) * 32767.f;
        size_t n = x.size();
        if (!loop)
            while (n > 64 && std::fabs(x[n - 1]) < m * .0012f) n--;
        Clip c;
        c.loop = loop;
        c.s.resize(n + 1);
        const size_t f = tmin<size_t>(240, n / 4);
        for (size_t i = 0; i < n; i++)
            c.s[i] = (i16)std::lrint(clamp(x[i] * k * (!loop && i + f > n ? (f32)(n - i) / (f32)f : 1.f), -32767.f, 32767.f));
        if (loop)
            c.s.pop_back();
        else
            c.s[n] = 0;
        return c;
    }
};
struct Slow {  // ゆっくりゆらぐ数 (風の強さなど)。長さ n で元へ戻る
    std::vector<f32> v;
    Slow(Rng& r, int n) : v((size_t)n) {
        for (f32& q : v) q = r.f();
    }
    f32 operator()(f32 u) const {
        const int n = (int)v.size();
        f32 p = (u - std::floor(u)) * (f32)n;
        const int i = tmin((int)p, n - 1);
        p -= (f32)i;
        p = p * p * (3 - 2 * p);
        return lerp(v[(size_t)i], v[(size_t)((i + 1) % n)], p);
    }
};

const Ps WOODY = {{1, 1, .09f}, {2.71f, .42f, .05f}, {5.15f, .16f, .025f}}, KALIM = {{1, 1, .55f}, {2, .12f, .25f}, {5.4f, .13f, .06f}},
         BELLY = {{1, 1, 1.3f}, {2.756f, .28f, .6f}, {5.4f, .10f, .22f}},
         METAL = {{1, 1, .26f}, {1.47f, .8f, .22f}, {2.09f, .7f, .16f}, {2.56f, .5f, .12f}, {3.39f, .35f, .08f}, {4.1f, .22f, .05f}},
         SKIN = {{1, 1, .34f}, {1.59f, .45f, .16f}, {2.14f, .26f, .10f}, {2.65f, .14f, .07f}},
         STONE = {{1, 1, .05f}, {1.73f, .6f, .035f}, {2.9f, .4f, .02f}};

void boom(Syn& s, f32 dur, f32 sub, f32 top, f32 crack) {  // 爆発の芯: 腹にひびく低い音・火の玉・破片
    s.hiss(0, .03f, .8f * crack, HIGH, 1800, 900, .6f, .0005f, 5);
    s.tone(0, dur * .8f, 1.05f, SIN, sub * 2.6f, sub, .002f, 4.2f, 0, 0, .45f);
    s.hiss(0, dur, 1.1f, LOW, top, 130, .7f, .003f, 5.2f, .5f);
    s.hiss(.02f, dur * .6f, .35f, BAND, 900, 260, .8f, .01f, 5);
    s.crackle(.05f, dur * .7f, .22f * crack, 90, 500, 3200, .008f, 3);
    s.drive(1.9f);
}
void chirp(Syn& s, f32& t, f32 dur, f32 a, f32 f0, f32 f1, f32 shape = 1, f32 gap = .03f) {
    s.tone(t, dur, a, SIN, f0, f1, dur * .25f, 1.3f, 0, 0, shape);
    s.tone(t, dur, a * .13f, SIN, f0 * 2, f1 * 2, dur * .3f, 2, 0, 0, shape);
    t += dur + gap;
}

Clip make(S k) {
    const u64 sd = 7919 + (u64)k * 104729;
    switch (k) {
        // ---------------------------------------------------------------- 画面の部品。木と小さな鐘の、やわらかい音
        case S::Tap: {
            Syn s(.12f, sd);
            s.ding(0, 1180, WOODY, .8f);
            s.hiss(0, .006f, .25f, BAND, 3200, 2400);
            return s.done(.55f);
        }
        case S::Open: {
            Syn s(.5f, sd);
            s.ding(0, 659.3f, KALIM, .6f);
            s.ding(.055f, 987.8f, KALIM, .7f);
            s.hiss(0, .16f, .06f, BAND, 700, 3000, .8f, .08f, 3);
            return s.done(.55f);
        }
        case S::Close: {
            Syn s(.45f, sd);
            s.ding(0, 880, KALIM, .55f);
            s.ding(.05f, 587.3f, KALIM, .6f);
            s.hiss(0, .14f, .05f, BAND, 2600, 600, .8f, .03f, 3);
            return s.done(.50f);
        }
        case S::Pick: {
            Syn s(.6f, sd);
            s.ding(0, 1174.7f, KALIM, .8f);
            s.ding(0, 1180, WOODY, .3f);
            s.ding(.03f, 1760, KALIM, .22f);
            return s.done(.55f);
        }
        case S::Deny: {
            Syn s(.3f, sd);
            s.ding(0, 220, {{1, 1, .12f}, {2.1f, .4f, .06f}, {3.3f, .2f, .04f}}, .9f);
            s.ding(.085f, 196, {{1, 1, .16f}, {2.1f, .4f, .06f}, {3.3f, .2f, .04f}}, .9f);
            return s.done(.55f);
        }
        case S::Dab: {
            Syn s(.16f, sd);
            s.tone(0, .09f, .9f, SIN, 620, 300, .002f, 4);
            s.hiss(0, .03f, .14f, BAND, 1500, 900);
            return s.done(.5f);
        }
        case S::Notice: {
            Syn s(1.3f, sd);
            s.ding(0, 1174.7f, BELLY, .5f, .003f);
            s.ding(.11f, 1760, BELLY, .5f, .003f);
            s.room(.10f, .8f);
            return s.done(.5f);
        }
        case S::Big: {
            Syn s(3.4f, sd);
            const f32 f[5] = {293.7f, 440, 587.3f, 740, 1174.7f};
            for (int i = 0; i < 5; i++) {
                s.ding((f32)i * .075f, f[i], {{1, 1, 2.6f}, {2, .35f, 1.6f}, {2.76f, .16f, .9f}, {5.4f, .06f, .3f}}, .42f - .04f * (f32)i, .004f);
            }
            s.tone(0, 2.2f, .22f, TRI, 146.8f, 146.8f, .12f, 3);
            s.hiss(0, .9f, .07f, BAND, 900, 5200, .7f, .5f, 4);
            s.room(.16f, 1.6f);
            return s.done(.62f);
        }
        case S::Save: {
            Syn s(.8f, sd);
            s.ding(0, 523.3f, KALIM, .5f);
            s.ding(.07f, 659.3f, KALIM, .5f);
            s.ding(.14f, 784, KALIM, .6f);
            return s.done(.5f);
        }
        case S::Tick: {
            Syn s(.03f, sd);
            s.ding(0, 2100, {{1, 1, .018f}, {1.9f, .4f, .01f}}, .8f, .0003f);
            return s.done(.4f);
        }
        // ---------------------------------------------------------------- 出来事
        case S::Hit1:
        case S::Hit2:
        case S::Hit3: {
            const f32 v = k == S::Hit1 ? 1.f : (k == S::Hit2 ? .86f : 1.18f);
            Syn s(.2f, sd);
            s.tone(0, .11f, 1, SIN, 190 * v, 62 * v, .001f, 4, 0, 0, .6f);
            s.hiss(0, .05f, .75f, BAND, 1500 * v, 700, .8f, .0006f, 5);
            s.hiss(0, .012f, .4f, HIGH, 3000, 2600);
            s.drive(1.5f);
            return s.done(.8f);
        }
        case S::Clang1:
        case S::Clang2: {
            const f32 v = k == S::Clang1 ? 1750.f : 2240.f;
            Syn s(.42f, sd);
            s.ding(0, v, METAL, .5f, .0002f);
            s.hiss(0, .02f, .35f, HIGH, 4000, 3000);
            s.room(.08f, .4f);
            return s.done(.62f);
        }
        case S::Gun1:
        case S::Gun2: {
            const f32 v = k == S::Gun1 ? 1.f : .84f;
            Syn s(.6f, sd);
            s.hiss(0, .22f, 1.2f, LOW, 9000 * v, 420, .7f, .0004f, 6, .5f);
            s.tone(0, .12f, .9f, SIN, 260 * v, 58, .0008f, 4, 0, 0, .5f);
            s.drive(2.6f);
            s.room(.18f, .5f);
            return s.done(.8f);
        }
        case S::Cannon: {
            Syn s(1.6f, sd);
            boom(s, .8f, 48, 3600, .7f);
            s.room(.24f, 1.1f);
            return s.done(.9f);
        }
        case S::Boom1: {
            Syn s(1.9f, sd);
            boom(s, 1.1f, 44, 4600, 1);
            s.room(.2f, 1.2f);
            return s.done(.92f);
        }
        case S::Boom2: {
            Syn s(2.1f, sd);
            boom(s, 1.35f, 37, 3400, .85f);
            s.room(.22f, 1.4f);
            return s.done(.92f);
        }
        case S::BigBoom: {
            Syn s(6.f, sd);
            boom(s, 3.4f, 27, 5200, 1);
            Slow q(s.r, 26);
            Svf v;
            f32 e = 1;
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 t = (f32)i * DT;
                if (!(i & 15)) v.set(70 + 210 * std::exp(-t * .8f), .7f);
                v.run(s.r.range(-1, 1));
                e = sat(t * 4) * std::exp(-t * .75f);
                s.x[i] += v.low * e * (1.2f + 2.2f * q(t / 6.f));
            }
            s.room(.26f, 2.6f);
            return s.done(.97f);
        }
        case S::Thunder1:
        case S::Thunder2: {
            const bool near = k == S::Thunder1;
            Syn s(near ? 4.2f : 5.f, sd);
            if (near) {
                for (int i = 0; i < 7; i++) s.hiss(s.r.f() * .09f, .05f + s.r.f() * .05f, .7f, HIGH, 1300, 500, .6f, .0004f, 5);
                s.hiss(0, .5f, 1.3f, LOW, 7000, 300, .7f, .0005f, 5, .5f);
            }
            Slow q(s.r, near ? 30 : 34);
            Svf v;
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 t = (f32)i * DT, L = (f32)s.x.size() * DT;
                if (!(i & 15)) v.set(near ? 95 + 520 * std::exp(-t * 1.9f) : 80 + 210 * std::exp(-t), .7f);
                v.run(s.r.range(-1, 1));
                s.x[i] +=
                    v.low * sat(t * (near ? 14.f : 2.2f)) * std::exp(-t * (near ? 1.05f : .85f)) * sat((L - t) * 2) * (.6f + 3.4f * sq(q(t / L)));
            }
            s.drive(1.4f);
            return s.done(near ? .95f : .7f);
        }
        case S::Whoosh: {
            Syn s(.8f, sd);
            s.hiss(0, .6f, .8f, BAND, 320, 950, .8f, .16f, 3.2f);
            s.hiss(0, .5f, .5f, LOW, 260, 500, .7f, .12f, 3);
            s.crackle(.08f, .6f, .35f, 40, 700, 3800, .005f, 2);
            return s.done(.7f);
        }
        case S::Spark: {
            Syn s(.3f, sd);
            for (int i = 0; i < 4; i++)
                s.ding((f32)i * .02f + s.r.f() * .02f, 2600 + 1700 * s.r.f(), {{1, 1, .09f}, {1.51f, .6f, .06f}, {2.23f, .4f, .04f}}, .4f, .0002f);
            s.crackle(0, .2f, .25f, 120, 3000, 7000, .003f);
            return s.done(.5f);
        }
        case S::Splash1:
        case S::Splash2: {
            const f32 v = k == S::Splash1 ? 1.f : .7f;
            Syn s(.7f, sd);
            s.hiss(0, .32f, .7f, BAND, 1100 * v, 2900 * v, .6f, .008f, 5);
            s.hiss(0, .2f, .5f, LOW, 700 * v, 300, .7f, .004f, 5);
            for (int i = 0; i < 8; i++) {
                const f32 f = (650 + 1100 * s.r.f()) * v;
                s.tone(.05f + s.r.f() * .32f, .03f + s.r.f() * .03f, .22f * s.r.f() + .05f, SIN, f, f * 1.6f, .004f, 3);
            }
            return s.done(.66f);
        }
        case S::Heal: {
            Syn s(1.5f, sd);
            const f32 f[4] = {784, 987.8f, 1174.7f, 1568};
            for (int i = 0; i < 4; i++) s.ding((f32)i * .06f, f[i], BELLY, .4f, .006f);
            s.hiss(0, .7f, .05f, HIGH, 5000, 8000, .7f, .25f, 3);
            s.room(.16f, 1);
            return s.done(.5f);
        }
        case S::Magic: {
            Syn s(1.5f, sd);
            static constexpr f32 N[7] = {1, 1.122f, 1.26f, 1.498f, 1.682f, 2, 2.245f};
            for (int i = 0; i < 9; i++) s.ding((f32)i * .045f, 880 * N[(size_t)s.r.below(7)], BELLY, .22f + .1f * s.r.f(), .004f);
            s.tone(0, .7f, .10f, SIN, 440, 1320, .1f, 2, 7, .02f);
            s.hiss(0, .8f, .07f, BAND, 1800, 7000, .8f, .2f, 3);
            s.room(.2f, 1.1f);
            return s.done(.52f);
        }
        case S::Curse: {
            Syn s(1.6f, sd);
            s.tone(0, 1.1f, .5f, SAW, 116.5f, 82.4f, .18f, 2.5f, 6, .02f);
            s.tone(0, 1.1f, .4f, SAW, 164.8f, 110, .2f, 2.5f, 5, .02f);
            s.low(620);
            s.hiss(0, 1, .22f, BAND, 900, 240, 1.4f, .3f, 2.5f);
            s.room(.22f, 1.3f);
            return s.done(.66f);
        }
        case S::Level: {
            Syn s(2.4f, sd);
            const f32 f[4] = {587.3f, 740, 880, 1174.7f};
            for (int i = 0; i < 4; i++) {
                s.ding((f32)i * .085f, f[i], {{1, 1, 1.5f}, {2, .3f, .9f}, {2.76f, .18f, .5f}}, .42f, .003f);
                s.tone((f32)i * .085f, .7f, .06f, TRI, f[i] * .5f, f[i] * .5f, .02f, 2.5f);
            }
            s.hiss(.2f, .8f, .06f, HIGH, 4500, 9000, .7f, .3f, 3);
            s.room(.16f, 1.2f);
            return s.done(.6f);
        }
        case S::Knock1:
        case S::Knock2: {
            const f32 v = k == S::Knock1 ? 1.f : .84f;
            Syn s(.36f, sd);
            for (int i = 0; i < 2; i++) {
                const f32 t = (f32)i * .13f;
                s.ding(t, 410 * v, {{1, 1, .08f}, {1.9f, .6f, .05f}, {3.2f, .3f, .03f}}, .8f);
                s.ding(t, 2300 * v, {{1, .4f, .05f}, {1.6f, .25f, .03f}}, .4f);
                s.hiss(t, .012f, .3f, BAND, 2600, 1800);
            }
            return s.done(.6f);
        }
        case S::Crumble1:
        case S::Crumble2: {
            const f32 v = k == S::Crumble1 ? 1.f : .72f;
            Syn s(1.7f, sd);
            for (int i = 0; i < 46; i++) {
                const f32 u = s.r.f(), t = 1.25f * u * u;
                s.ding(t, (260 + 900 * s.r.f()) * v, STONE, (.25f + .6f * s.r.f()) * (1 - u * .7f), .0005f);
            }
            s.hiss(0, 1.2f, .5f, LOW, 520 * v, 150, .7f, .02f, 4);
            s.hiss(0, .9f, .10f, BAND, 2200, 1200, .7f, .03f, 4);
            s.room(.14f, .6f);
            return s.done(.8f);
        }
        case S::Chop1:
        case S::Chop2: {
            const f32 v = k == S::Chop1 ? 1.f : .88f;
            Syn s(.24f, sd);
            s.ding(0, 330 * v, {{1, 1, .07f}, {1.95f, .7f, .05f}, {3.4f, .4f, .03f}, {5.2f, .2f, .02f}}, .8f, .0005f);
            s.hiss(0, .03f, .45f, BAND, 2100 * v, 1100, .8f, .0005f);
            return s.done(.62f);
        }
        case S::Mine1:
        case S::Mine2: {
            const f32 v = k == S::Mine1 ? 1.f : 1.14f;
            Syn s(.3f, sd);
            s.ding(0, 1900 * v, {{1, 1, .10f}, {1.63f, .7f, .07f}, {2.47f, .45f, .05f}}, .5f, .0003f);
            s.ding(0, 520, STONE, .7f);
            s.hiss(0, .04f, .3f, HIGH, 2600, 2000);
            return s.done(.56f);
        }
        case S::Coin: {
            Syn s(.6f, sd);
            for (int i = 0; i < 5; i++)
                s.ding((f32)i * .035f + s.r.f() * .015f, 3300 + 2100 * s.r.f(), {{1, 1, .24f}, {1.42f, .5f, .15f}, {2.1f, .3f, .1f}}, .3f, .0003f);
            return s.done(.42f);
        }
        case S::Heart: {
            Syn s(.9f, sd);
            s.ding(0, 440, KALIM, .6f, .003f);
            s.ding(.12f, 554.4f, KALIM, .6f, .003f);
            s.room(.1f, .6f);
            return s.done(.45f);
        }
        case S::Snow: {
            Syn s(.9f, sd);
            for (int i = 0; i < 7; i++) s.ding(s.r.f() * .4f, 2400 + 2600 * s.r.f(), {{1, 1, .4f}, {2.76f, .2f, .12f}}, .2f, .001f);
            s.hiss(0, .4f, .10f, HIGH, 5000, 6500, .7f, .1f, 3);
            return s.done(.4f);
        }
        case S::Beam: {
            Syn s(1.1f, sd);
            s.tone(0, .8f, .4f, SAW, 1500, 210, .004f, 3.2f, 0, 0, .6f);
            s.tone(0, .8f, .4f, SAW, 1512, 209, .004f, 3.2f, 0, 0, .6f);
            s.low(3800);
            s.tone(0, .7f, .6f, SIN, 120, 55, .003f, 3);
            s.hiss(0, .4f, .3f, BAND, 5000, 900, .8f, .002f, 4);
            s.room(.18f, .8f);
            return s.done(.72f);
        }
        case S::Ring: {
            Syn s(1.3f, sd);
            s.ding(0, 698.5f, {{1, 1, 1.1f}, {2.01f, .3f, .7f}, {3.02f, .1f, .4f}}, .6f, .006f);
            s.hiss(0, .5f, .12f, BAND, 500, 2600, .8f, .1f, 3.5f);
            s.room(.16f, .9f);
            return s.done(.5f);
        }
        case S::Birth: {
            Syn s(1.4f, sd);
            s.ding(0, 1046.5f, BELLY, .4f, .002f);
            s.ding(.1f, 1318.5f, BELLY, .4f, .002f);
            s.ding(.2f, 1568, BELLY, .4f, .002f);
            s.room(.12f, .8f);
            return s.done(.4f);
        }
        case S::Death: {
            Syn s(1.5f, sd);
            s.ding(0, 392, {{1, 1, .9f}, {2, .2f, .4f}}, .5f, .01f);
            s.ding(.16f, 311.1f, {{1, 1, 1.2f}, {2, .2f, .5f}}, .5f, .01f);
            s.hiss(0, .8f, .05f, BAND, 700, 1400, .8f, .3f, 3);
            s.room(.2f, 1.1f);
            return s.done(.4f);
        }
        case S::Cheer: {
            Syn s(1.9f, sd);
            for (int i = 0; i < 16; i++) {
                const f32 f = 150 + 260 * s.r.f(), t = s.r.f() * .25f, d = .8f + .7f * s.r.f();
                const Vowel v = i % 3 ? A_ : O_;
                s.voice(t, d, .10f, {{0, f * .8f, 0, v}, {.18f, f * 1.25f, 1, v}, {.6f, f * 1.12f, .8f, v}, {1, f * .85f, 0, v}}, .5f, .12f, 5, .02f);
            }
            s.hiss(0, 1.3f, .10f, BAND, 1100, 1500, .5f, .3f, 2.5f);
            s.room(.24f, .9f);
            return s.done(.56f);
        }
        case S::Harvest: {
            Syn s(.5f, sd);
            for (int i = 0; i < 3; i++) s.hiss((f32)i * .09f, .11f, .5f, HIGH, 3200, 4200 + 900 * s.r.f(), .8f, .02f, 4);
            return s.done(.36f);
        }
        case S::Rocket: {
            Syn s(6.f, sd);
            Slow q(s.r, 60);
            Svf v, w;
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 t = (f32)i * DT;
                if (!(i & 15)) {
                    v.set(260 + 900 * std::exp(-t * .5f), .7f);
                    w.set(1400 + 1500 * std::exp(-t * .7f), .7f);
                }
                const f32 n = s.r.range(-1, 1), e = sat(t * 3) * std::exp(-t * .55f) * sat((6 - t) * .8f);
                v.run(n);
                w.run(n);
                s.x[i] = (v.low * 1.7f + w.band * .3f) * e * (.6f + .8f * q(t / 6));
            }
            s.tone(0, 3.5f, .4f, SIN, 60, 38, .3f, 2.5f);
            s.drive(1.7f);
            s.room(.2f, 2);
            return s.done(.9f);
        }
        case S::Warp: {
            Syn s(1.9f, sd);
            s.tone(0, .75f, .35f, SIN, 180, 2400, .2f, .6f, 9, .03f, 1.6f);
            s.tone(0, .75f, .22f, TRI, 90, 1210, .2f, .6f, 9, .03f, 1.6f);
            s.hiss(0, .8f, .20f, BAND, 400, 6500, 1.2f, .5f, 2, 1.5f);
            s.ding(.72f, 1568, BELLY, .5f, .001f);
            s.ding(.74f, 2349, BELLY, .35f, .001f);
            s.tone(.72f, .5f, .5f, SIN, 160, 50, .002f, 4);
            s.room(.24f, 1.4f);
            return s.done(.62f);
        }
        case S::Firework1:
        case S::Firework2: {
            const f32 v = k == S::Firework1 ? 1.f : .78f;
            Syn s(1.9f, sd);
            s.tone(0, .16f, 1, SIN, 210 * v, 58 * v, .001f, 4);
            s.hiss(0, .35f, .7f, LOW, 4200 * v, 400, .7f, .001f, 5, .5f);
            s.crackle(.18f, 1.1f, .30f, 150, 1500, 6000, .005f, 2.2f);
            s.room(.24f, 1.2f);
            return s.done(.72f);
        }
        case S::Dust: {
            Syn s(.2f, sd);
            s.hiss(0, .12f, .6f, LOW, 900, 320, .7f, .01f, 4);
            s.tone(0, .06f, .4f, SIN, 130, 70);
            return s.done(.36f);
        }
        // ---------------------------------------------------------------- 生き物の声。ほんものの録音ではなく、声の作りをまねた音
        case S::Bird1: {
            Syn s(1.2f, sd);
            f32 t = 0;
            for (int i = 0; i < 3; i++) {
                chirp(s, t, .075f, .6f, 3300, 4700, .7f, .02f);
                chirp(s, t, .06f, .5f, 4500, 3500, 1, .07f);
            }
            s.room(.14f, .5f);
            return s.done(.36f);
        }
        case S::Bird2: {
            Syn s(1.5f, sd);
            f32 t = 0;
            for (int i = 0; i < 11; i++) chirp(s, t, .036f, .35f + .025f * (f32)i, 5200, 4100, 1, .022f);
            chirp(s, t, .16f, .6f, 3600, 4800, 1.6f);
            s.room(.14f, .5f);
            return s.done(.32f);
        }
        case S::Bird3: {
            Syn s(1.4f, sd);
            f32 t = 0;
            chirp(s, t, .22f, .6f, 2350, 2500, 1, .05f);
            chirp(s, t, .13f, .6f, 2950, 2860, 1, .04f);
            chirp(s, t, .30f, .6f, 2200, 2130, 1, .02f);
            s.room(.2f, .7f);
            return s.done(.34f);
        }
        case S::Bird4: {
            Syn s(1.6f, sd);
            f32 t = 0;
            for (int i = 0; i < 4; i++) {
                const f32 f = 2700 + 420 * (f32)((i * 3) % 4);
                chirp(s, t, .11f, .6f, f, f * 1.22f, .6f, .015f);
                chirp(s, t, .05f, .4f, f * 1.5f, f * 1.1f, 1, .05f);
            }
            s.room(.16f, .6f);
            return s.done(.34f);
        }
        case S::Bird5: {
            Syn s(1.3f, sd);
            for (int n = 0; n < 2; n++)
                s.tone((f32)n * .42f, n ? .42f : .2f, .6f, SIN, n ? 1480.f : 1860.f, n ? 1440.f : 1850.f, .04f, 1.2f, 5, .004f);
            s.room(.24f, .9f);
            return s.done(.34f);
        }  // 2 つの音で鳴く鳥
        case S::Crow: {
            Syn s(1.1f, sd);
            for (int n = 0; n < 2; n++)
                s.voice((f32)n * .42f, .3f, .5f, {{0, 430, 0, A_}, {.12f, 560, 1, A_}, {.7f, 500, .8f, A_}, {1, 400, 0, O_}}, .35f, .55f, 30, .03f, 0,
                    0, 4);
            s.room(.18f, .7f);
            return s.done(.45f);
        }
        case S::Owl: {
            Syn s(1.9f, sd);
            s.tone(0, .22f, .5f, SIN, 410, 395, .04f, 1.4f);
            s.tone(.34f, .2f, .45f, SIN, 400, 385, .04f, 1.4f);
            s.tone(.62f, .62f, .6f, SIN, 420, 365, .08f, 1.5f, 5, .008f);
            s.hiss(.62f, .6f, .02f, BAND, 800, 700, 1, .1f, 2);
            s.room(.26f, 1.2f);
            return s.done(.42f);
        }
        case S::Gull: {
            Syn s(1.9f, sd);
            for (int n = 0; n < 3; n++)
                s.voice((f32)n * .42f, .36f, .4f, {{0, 900, 0, E_}, {.2f, 1650, 1, E_}, {.6f, 1350, .8f, A_}, {1, 880, 0, A_}}, .1f, .16f, 8, .02f, 0,
                    0, 3);
            s.room(.22f, .8f);
            return s.done(.36f);
        }
        case S::Frog: {
            Syn s(.9f, sd);
            for (int n = 0; n < 2; n++)
                s.voice((f32)n * .3f, .2f, .5f, {{0, 92, .2f, {620, 1500, 2400}}, {.4f, 108, 1, {760, 1700, 2500}}, {1, 98, 0, {620, 1500, 2400}}},
                    .1f, .1f, 0, 0, .75f, 34, 6);
            return s.done(.4f);
        }
        case S::Dog: {
            Syn s(.8f, sd);
            for (int n = 0; n < 2; n++)
                s.voice((f32)n * .3f, .15f, .7f, {{0, 330, 0, O_}, {.15f, 560, 1, A_}, {.6f, 430, .8f, A_}, {1, 270, 0, U_}}, .3f, .28f, 0, 0, 0, 0,
                    3.5f);
            s.room(.12f, .4f);
            return s.done(.5f);
        }
        case S::Wolf: {
            Syn s(3.6f, sd);
            s.voice(0, 2.6f, .5f, {{0, 260, 0, U_}, {.18f, 430, .8f, U_}, {.35f, 560, 1, O_}, {.7f, 540, .9f, O_}, {1, 330, 0, U_}}, .12f, .02f, 4.6f,
                .012f, 0, 0, 5);
            s.room(.36f, 2);
            return s.done(.5f);
        }
        case S::Sheep: {
            Syn s(1.1f, sd);
            s.voice(0, .75f, .5f, {{0, 330, 0, E_}, {.12f, 390, 1, E_}, {.8f, 360, .8f, E_}, {1, 330, 0, E_}}, .16f, .12f, 9, .03f, .5f, 9, 4);
            return s.done(.46f);
        }
        case S::Cow: {
            Syn s(2.1f, sd);
            s.voice(0, 1.5f, .5f, {{0, 120, 0, U_}, {.12f, 140, .7f, U_}, {.35f, 172, 1, O_}, {.75f, 160, .9f, {430, 900, 2300}}, {1, 118, 0, U_}},
                .08f, .06f, 5, .008f, 0, 0, 4);
            s.room(.16f, .7f);
            return s.done(.52f);
        }
        case S::Hen: {
            Syn s(1.2f, sd);
            for (int n = 0; n < 4; n++)
                s.voice((f32)n * .15f, n == 3 ? .32f : .07f, .5f, {{0, 520, 0, O_}, {.2f, n == 3 ? 980.f : 640.f, 1, A_}, {1, 540, 0, E_}}, .2f, .25f,
                    0, 0, 0, 0, 4);
            return s.done(.40f);
        }
        case S::Horse: {
            Syn s(1.6f, sd);
            s.voice(0, 1.15f, .5f, {{0, 700, 0, E_}, {.1f, 1150, 1, E_}, {.5f, 900, .9f, E_}, {1, 420, 0, O_}}, .22f, .22f, 13, .09f, .25f, 13, 3);
            s.room(.14f, .6f);
            return s.done(.42f);
        }
        case S::Elephant: {
            Syn s(1.9f, sd);
            s.voice(0, 1.3f, .6f, {{0, 330, 0, O_}, {.12f, 620, 1, {700, 1500, 2800}}, {.6f, 780, 1, {900, 1700, 2900}}, {1, 430, 0, O_}}, .3f, .35f,
                7, .02f, 0, 0, 2.5f);
            s.drive(2);
            s.room(.2f, 1);
            return s.done(.5f);
        }
        case S::Roar: {
            Syn s(2.4f, sd);
            s.voice(0, 1.6f, .7f, {{0, 70, 0, U_}, {.12f, 118, 1, {520, 1050, 2300}}, {.5f, 98, .9f, {640, 1200, 2400}}, {1, 58, 0, U_}}, .9f, .75f,
                0, 0, .3f, 27, 2.2f);
            s.tone(0, 1.4f, .5f, SAW, 62, 44, .12f, 2.4f, 24, .06f);
            s.low(2600);
            s.drive(2.2f);
            s.room(.24f, 1.2f);
            return s.done(.72f);
        }
        case S::Whale: {
            Syn s(5.f, sd);
            s.tone(0, 1.9f, .5f, SIN, 190, 330, .5f, .8f, 3, .01f);
            s.tone(1.6f, 2.2f, .5f, SIN, 420, 150, .4f, 1, 4, .012f);
            s.tone(1.6f, 2.2f, .12f, SIN, 840, 300, .4f, 1, 4, .012f);
            s.room(.5f, 3);
            return s.done(.45f);
        }
        case S::Pig: {
            Syn s(.7f, sd);
            for (int n = 0; n < 3; n++)
                s.voice((f32)n * .17f, .11f, .6f, {{0, 95, 0, O_}, {.3f, 130, 1, {450, 1300, 2300}}, {1, 88, 0, U_}}, .7f, .5f, 0, 0, .4f, 40, 3);
            return s.done(.44f);
        }
        case S::Monkey: {
            Syn s(1.1f, sd);
            for (int n = 0; n < 4; n++)
                s.voice((f32)n * .17f, .12f, .5f, {{0, 620, 0, U_}, {.4f, n & 1 ? 1350.f : 980.f, 1, n & 1 ? I_ : O_}, {1, 700, 0, U_}}, .2f, .2f, 0,
                    0, 0, 0, 4);
            return s.done(.38f);
        }
        case S::Bee: {
            Syn s(1.4f, sd);
            s.tone(0, 1.2f, .5f, SAW, 196, 224, .3f, 1.2f, 7, .03f);
            s.tone(0, 1.2f, .4f, SAW, 203, 215, .3f, 1.2f, 9, .03f);
            s.high(260);
            s.low(2600);
            return s.done(.26f);
        }
        case S::Cat: {
            Syn s(1.f, sd);
            s.voice(0, .62f, .5f, {{0, 470, 0, I_}, {.2f, 760, 1, E_}, {.55f, 720, 1, A_}, {1, 430, 0, U_}}, .08f, .03f, 6, .012f, 0, 0, 5);
            return s.done(.38f);
        }
        case S::Ghost: {
            Syn s(2.6f, sd);
            s.hiss(0, 1.9f, .5f, BAND, 500, 900, 5, .7f, 1.4f);
            s.tone(0, 1.9f, .28f, SIN, 330, 620, .7f, 1.2f, 4.4f, .03f);
            s.room(.4f, 1.8f);
            return s.done(.42f);
        }
        case S::Slime: {
            Syn s(.4f, sd);
            s.tone(0, .16f, .9f, SIN, 170, 420, .02f, 2.4f);
            s.tone(.12f, .1f, .5f, SIN, 520, 260, .01f, 3);
            s.hiss(0, .1f, .2f, LOW, 900, 400, .8f, .01f, 4);
            return s.done(.5f);
        }
        case S::Squeak: {
            Syn s(.4f, sd);
            for (int n = 0; n < 2; n++) s.tone((f32)n * .11f, .07f, .5f, TRI, 2100, 2900, .015f, 2);
            return s.done(.28f);
        }
        case S::Stomp: {
            Syn s(.9f, sd);
            s.tone(0, .3f, 1, SIN, 105, 34, .003f, 3.6f, 0, 0, .6f);
            s.hiss(0, .22f, .6f, LOW, 600, 140, .7f, .004f, 5);
            s.crackle(.03f, .3f, .15f, 60, 300, 1200, .01f);
            s.room(.16f, .6f);
            return s.done(.86f);
        }
        // ---------------------------------------------------------------- 街の音
        case S::Anvil: {
            Syn s(1.f, sd);
            s.ding(0, 1320, {{1, 1, .5f}, {1.52f, .7f, .4f}, {2.31f, .55f, .3f}, {3.07f, .3f, .18f}, {4.4f, .2f, .1f}}, .4f, .0003f);
            s.ding(0, 330, WOODY, .3f);
            s.room(.2f, .6f);
            return s.done(.42f);
        }
        case S::Whistle: {
            Syn s(2.4f, sd);
            for (f32 f : {415.3f, 523.3f, 622.3f}) {
                s.tone(0, 1.5f, .3f, TRI, f * .96f, f, .10f, .5f, 5, .004f, .12f);
                s.tone(0, 1.5f, .06f, SAW, f * .96f, f, .10f, .5f, 5, .004f, .12f);
            }
            s.hiss(0, 1.5f, .16f, BAND, 1500, 1700, .7f, .08f, .5f);
            s.room(.34f, 1.6f);
            return s.done(.42f);
        }
        case S::Bell: {
            Syn s(6.f, sd);
            s.ding(0, 392, {{.5f, .4f, 5}, {1, 1, 4}, {1.19f, .5f, 3}, {1.5f, .25f, 2.4f}, {2, .5f, 2}, {2.74f, .25f, 1.2f}, {3.76f, .15f, .7f}}, .4f,
                .002f);
            s.hiss(0, .02f, .2f, BAND, 2400, 1800);
            s.room(.16f, 1.6f);
            return s.done(.5f);
        }
        case S::Horn: {
            Syn s(.7f, sd);
            s.tone(0, .24f, .4f, PULSE, 415, 415, .012f, .4f);
            s.tone(0, .24f, .4f, PULSE, 523, 523, .012f, .4f);
            s.low(1900);
            s.room(.2f, .6f);
            return s.done(.3f);
        }
        case S::Chime: {
            Syn s(2.6f, sd);
            const f32 f[4] = {1318.5f, 1046.5f, 1174.7f, 784};
            for (int i = 0; i < 4; i++) s.ding((f32)i * .24f, f[i], {{1, 1, 1.4f}, {2, .2f, .8f}, {3, .08f, .4f}}, .4f, .006f);
            s.room(.2f, 1.2f);
            return s.done(.36f);
        }
        // ---------------------------------------------------------------- 太鼓
        case S::FrameLow: {
            Syn s(.7f, sd);
            s.ding(0, 98, SKIN, .9f, .0015f);
            s.tone(0, .09f, .4f, SIN, 160, 92, .001f, 3);
            s.hiss(0, .02f, .12f, LOW, 1800, 900);
            return s.done(.8f);
        }
        case S::FrameHigh: {
            Syn s(.4f, sd);
            s.ding(0, 236, {{1, 1, .16f}, {1.59f, .6f, .10f}, {2.3f, .4f, .06f}, {3.1f, .25f, .04f}}, .8f, .0008f);
            s.hiss(0, .03f, .3f, BAND, 2400, 1500);
            return s.done(.6f);
        }
        case S::Taiko: {
            Syn s(1.7f, sd);
            s.ding(0, 64, {{1, 1, 1}, {1.59f, .4f, .4f}, {2.14f, .25f, .25f}, {2.9f, .12f, .14f}}, 1, .002f);
            s.tone(0, .14f, .7f, SIN, 150, 62, .001f, 3.4f);
            s.hiss(0, .05f, .3f, LOW, 1300, 500);
            s.room(.16f, 1);
            return s.done(.9f);
        }
        case S::Shaker: {
            Syn s(.12f, sd);
            s.hiss(0, .035f, .3f, BAND, 6200, 6800, .9f, .015f, 3);
            s.hiss(.03f, .06f, .6f, BAND, 7200, 6400, .9f, .008f, 4);
            return s.done(.36f);
        }
        case S::Wood: {
            Syn s(.18f, sd);
            s.ding(0, 880, {{1, 1, .07f}, {2.55f, .5f, .04f}, {4.2f, .2f, .02f}}, .8f, .0005f);
            return s.done(.55f);
        }
        case S::Clap: {
            Syn s(.3f, sd);
            for (int i = 0; i < 3; i++) s.hiss((f32)i * .011f, .02f, .6f, BAND, 1500, 1300, 1, .0006f, 4);
            s.hiss(.03f, .14f, .6f, BAND, 1500, 1100, .9f, .001f, 5);
            return s.done(.5f);
        }
        case S::Kick: {
            Syn s(.4f, sd);
            s.tone(0, .28f, 1, SIN, 132, 44, .002f, 4, 0, 0, .4f);
            s.hiss(0, .008f, .18f, LOW, 3000, 1500);
            return s.done(.85f);
        }
        case S::Rim: {
            Syn s(.1f, sd);
            s.ding(0, 1650, {{1, 1, .04f}, {1.51f, .7f, .03f}, {2.4f, .4f, .02f}}, .7f, .0004f);
            s.hiss(0, .008f, .2f, BAND, 3500, 3000);
            return s.done(.42f);
        }
        case S::Hat: {
            Syn s(.09f, sd);
            s.hiss(0, .055f, .8f, HIGH, 7600, 8200, .8f, .0006f, 5);
            return s.done(.28f);
        }
        case S::Swell: {
            Syn s(3.2f, sd);
            s.hiss(0, 2.4f, .6f, HIGH, 3800, 6800, .7f, 1.9f, 4);
            s.hiss(0, 2.2f, .3f, BAND, 700, 2600, .8f, 1.8f, 4);
            s.room(.2f, 1.4f);
            return s.done(.4f);
        }
        // ---------------------------------------------------------------- 長い音
        case S::LWind: {
            const f32 L = 11;
            Syn s(L + 2, sd);
            Slow g(s.r, 5), h(s.r, 7), k2(s.r, 9);
            Svf a, b, c;
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 u = (f32)i * DT / L;
                if (!(i & 31)) {
                    a.set(170 + 330 * g(u), .8f);
                    b.set(420 + 520 * h(u), 3.2f);
                    c.set(1500 + 900 * k2(u), .7f);
                }
                const f32 n = s.r.range(-1, 1);
                a.run(n);
                b.run(n);
                c.run(s.r.range(-1, 1));
                s.x[i] = a.low * (.7f + .9f * g(u)) + b.band * .16f * sq(h(u)) + c.band * .035f * k2(u);
            }
            s.loop(L);
            return s.done(.7f, true);
        }
        case S::LLeaves: {
            const f32 L = 8;
            Syn s(L + 1.5f, sd);
            Slow g(s.r, 6), h(s.r, 19);
            Svf a, b;
            a.set(3400, .7f);
            b.set(5600, .8f);
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 u = (f32)i * DT / L, n = s.r.range(-1, 1);
                a.run(n);
                b.run(n * (.4f + s.r.f()));
                const f32 e = .22f + .9f * sq(g(u));
                s.x[i] = a.band * e * (.5f + .6f * h(u)) + b.band * .35f * e * h(u);
            }
            s.loop(L);
            return s.done(.5f, true);
        }
        case S::LSea: {
            const f32 L = 14;
            Syn s(L + 2, sd);
            Svf a, b, c;
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 t = (f32)i * DT;
                f32 e = 0, f = 0;
                for (int w = 0; w < 3; w++) {
                    const f32 p = std::fmod(t / L * 2 + (f32)w * .347f, 1.f),
                              q = p < .42f ? smoothstep(0, .42f, p) : std::exp(-(p - .42f) * 6.5f) * (1 - smoothstep(.85f, 1, p));
                    e += q * (w == 1 ? .7f : 1.f) * .6f;
                    f = tmax(f, q);
                }
                if (!(i & 31)) {
                    a.set(260 + 900 * f, .7f);
                    b.set(1500 + 2600 * f, .7f);
                    c.set(150, .7f);
                }
                const f32 n = s.r.range(-1, 1);
                a.run(n);
                b.run(s.r.range(-1, 1));
                c.run(n);
                s.x[i] = a.low * (.10f + e) + b.band * .20f * sq(e) + c.low * .35f;
            }
            s.loop(L);
            return s.done(.7f, true);
        }
        case S::LRiver: {
            const f32 L = 7;
            Syn s(L + 1, sd);
            Slow g(s.r, 23);
            Svf a, b;
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 u = (f32)i * DT / L;
                if (!(i & 31)) a.set(700 + 500 * g(u), .8f);
                if (!i) b.set(2600, .7f);
                const f32 n = s.r.range(-1, 1);
                a.run(n);
                b.run(n);
                s.x[i] = a.band * .24f + b.band * .10f * (.6f + .8f * g(u));
            }
            for (int i = 0; i < 420; i++) {
                const f32 t = s.r.f() * (L + .95f), f = 420 * std::pow(3.6f, s.r.f());
                s.tone(t, .025f + .05f * s.r.f(), .05f + .12f * sq(s.r.f()), SIN, f, f * (1.15f + .5f * s.r.f()), .006f, 2.6f);
            }
            s.loop(L);
            return s.done(.5f, true);
        }
        case S::LRain: {
            const f32 L = 7;
            Syn s(L + 1, sd);
            Svf a, b;
            a.set(2600, .5f);
            b.set(700, .6f);
            for (f32& v : s.x) {
                const f32 n = s.r.range(-1, 1);
                a.run(n);
                b.run(n);
                v = a.high * .20f + b.band * .07f;
            }
            s.crackle(0, L + 1, .34f, 520, 1800, 7000, .003f, 0);
            s.crackle(0, L + 1, .22f, 60, 600, 1400, .008f, 0);
            s.loop(L);
            return s.done(.5f, true);
        }
        case S::LStorm: {
            const f32 L = 9;
            Syn s(L + 1.5f, sd);
            Slow g(s.r, 7), h(s.r, 11);
            Svf a, b, c;
            b.set(1900, .5f);
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 u = (f32)i * DT / L;
                if (!(i & 31)) {
                    a.set(210 + 420 * g(u), .9f);
                    c.set(520 + 700 * h(u), 4);
                }
                const f32 n = s.r.range(-1, 1);
                a.run(n);
                b.run(n);
                c.run(n);
                s.x[i] = a.low * (.6f + g(u)) + b.high * .16f * (.6f + .7f * h(u)) + c.band * .16f * sq(g(u));
            }
            s.crackle(0, L + 1.5f, .2f, 700, 1500, 6000, .003f, 0);
            s.loop(L);
            return s.done(.7f, true);
        }
        case S::LNight: {
            const f32 L = 9;
            Syn s(L + .4f, sd);
            struct C {
                f32 f, rate, ph, a;
                int n;
                f32 gap;
            };
            const C c[6] = {{4150, 2.f / 3, .1f, .5f, 3, .028f}, {4480, 7.f / 9, .5f, .34f, 3, .026f}, {3890, 5.f / 9, .3f, .3f, 4, .030f},
                {5200, 4.f / 9, .7f, .16f, 26, .018f}, {2980, 1.f / 3, .2f, .2f, 9, .045f}, {4700, 8.f / 9, .85f, .16f, 2, .03f}};
            for (const C& q : c)
                for (int m = 0; (f32)m / q.rate < L; m++) {
                    const f32 t = ((f32)m + q.ph) / q.rate;
                    for (int j = 0; j < q.n; j++)
                        s.tone(std::fmod(t + (f32)j * q.gap, L), q.gap * .72f, q.a, SIN, q.f, q.f * .985f, q.gap * .2f, 1.4f);
                }
            s.loop(L);
            return s.done(.3f, true);
        }
        case S::LFire: {
            const f32 L = 7;
            Syn s(L + 1, sd);
            Slow g(s.r, 29);
            Svf a, b;
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 u = (f32)i * DT / L;
                if (!(i & 31)) {
                    a.set(150 + 160 * g(u), .8f);
                    b.set(800 + 500 * g(u), .7f);
                }
                const f32 n = s.r.range(-1, 1);
                a.run(n);
                b.run(n);
                s.x[i] = a.low * (.7f + .8f * g(u)) + b.band * .10f * g(u);
            }
            s.crackle(0, L + 1, .55f, 17, 500, 3600, .010f, 0);
            s.crackle(0, L + 1, .22f, 70, 1500, 6000, .003f, 0);
            s.loop(L);
            return s.done(.6f, true);
        }
        case S::LLava: {
            const f32 L = 9;
            Syn s(L + 1.5f, sd);
            Slow g(s.r, 11);
            Svf a;
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 u = (f32)i * DT / L;
                if (!(i & 31)) a.set(70 + 80 * g(u), .9f);
                a.run(s.r.range(-1, 1));
                s.x[i] = a.low * (.9f + g(u));
            }
            for (int i = 0; i < 26; i++) {
                const f32 f = 60 + 110 * s.r.f();
                s.tone(s.r.f() * (L + 1), .14f + .2f * s.r.f(), .12f + .16f * s.r.f(), SIN, f, f * 1.9f, .04f, 2);
            }
            s.loop(L);
            return s.done(.7f, true);
        }
        case S::LTown: {
            const f32 L = 12;
            Syn s(L + .8f, sd);
            const Vowel vw[5] = {A_, I_, U_, E_, O_};
            for (int i = 0; i < 15; i++) {
                f32 t = s.r.f() * 1.2f;
                const f32 f0 = i % 3 == 0 ? 240 + 90 * s.r.f() : (i % 3 == 1 ? 115 + 45 * s.r.f() : 185 + 50 * s.r.f()),
                          a = .05f + .10f * sq(s.r.f());
                while (t < L + .3f) {
                    const int n = 3 + (int)s.r.below(7);
                    for (int j = 0; j < n && t < L + .5f; j++) {
                        const f32 d = .09f + .10f * s.r.f(), f = f0 * (1.12f - .05f * (f32)j + .12f * s.r.f());
                        const Vowel v = vw[s.r.below(5)];
                        s.voice(t, d, a, {{0, f, 0, v}, {.3f, f * 1.03f, 1, v}, {.7f, f, .8f, v}, {1, f * .94f, 0, v}}, .16f, .04f, 0, 0, 0, 0, 4);
                        t += d + .012f;
                    }
                    t += .4f + 1.9f * s.r.f();
                }
            }
            s.low(2300);
            s.room(.5f, .9f);
            s.loop(L);
            return s.done(.45f, true);
        }
        case S::LMachine: {
            const f32 L = 8;
            Syn s(L + 1, sd);
            Svf a;
            a.set(420, .7f);
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 t = (f32)i * DT;
                a.run(s.r.range(-1, 1));
                s.x[i] = .30f * std::sin(TAU * 50 * t) + .16f * std::sin(TAU * 100 * t + 1) + .07f * std::sin(TAU * 150 * t + 2)
                    + a.low * .22f * (.75f + .25f * std::sin(TAU * t * 2));
            }
            for (int i = 0; i < 9; i++) {
                const f32 t = (f32)i;
                s.ding(t + .02f, 170, {{1, 1, .16f}, {2.3f, .5f, .09f}, {4.1f, .25f, .05f}}, .32f, .002f);
                s.hiss(t + .5f, .22f, .16f, BAND, 1900, 1300, .7f, .03f, 3);
            }
            s.loop(L);
            return s.done(.45f, true);
        }
        case S::LTraffic: {
            const f32 L = 12;
            Syn s(L + 2, sd);
            Svf a, b, c;
            struct Car {
                f32 t, d, a;
            } car[9];
            for (Car& q : car) q = {s.r.f() * L, 1.4f + 1.6f * s.r.f(), .3f + .7f * s.r.f()};
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 t = (f32)i * DT;
                f32 e = 0;
                for (const Car& q : car) {
                    f32 u = std::fabs(t - q.t);
                    u = tmin(u, std::fabs(u - L));
                    e += q.a * std::exp(-sq(u / q.d * 2.2f));
                }
                if (!(i & 31)) {
                    a.set(180 + 120 * tmin(e, 2.f), .7f);
                    b.set(700 + 500 * tmin(e, 2.f), .6f);
                }
                if (!i) c.set(90, 1.5f);
                const f32 n = s.r.range(-1, 1);
                a.run(n);
                b.run(n);
                c.run(n);
                s.x[i] = a.low * (.35f + .6f * e) + b.band * .13f * e + c.band * .12f;
            }
            s.loop(L);
            return s.done(.55f, true);
        }
        case S::LFuture: {
            const f32 L = 10;
            Syn s(L + 2, sd);
            Slow g(s.r, 4), h(s.r, 5);
            Svf a;
            const f32 f[5] = {110, 165, 220, 330.3f, 440.4f};
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 t = (f32)i * DT, u = t / L;
                f32 y = 0;
                for (int k2 = 0; k2 < 5; k2++)
                    y += std::sin(TAU * std::fmod(f[k2] * t, 1.f) + .8f * std::sin(TAU * t * (.2f + .1f * (f32)k2))) * (.20f - .03f * (f32)k2)
                        * (.6f + .4f * std::sin(TAU * t * (.1f + .1f * (f32)k2) + (f32)k2));
                if (!(i & 31)) a.set(900 + 1500 * g(u), 1.4f);
                a.run(s.r.range(-1, 1));
                s.x[i] = y + a.band * .10f * (.3f + h(u));
            }
            s.loop(L);
            return s.done(.4f, true);
        }
        case S::LSpace: {
            const f32 L = 13;
            Syn s(L + 3, sd);
            Slow g(s.r, 5), h(s.r, 6);
            Svf a, b;
            for (size_t i = 0; i < s.x.size(); i++) {
                const f32 t = (f32)i * DT, u = t / L;
                if (!(i & 31)) {
                    a.set(90 + 130 * g(u), 1.2f);
                    b.set(500 + 700 * h(u), 6);
                }
                const f32 n = s.r.range(-1, 1);
                a.run(n);
                b.run(n);
                s.x[i] = a.low * .8f + b.band * .05f + .10f * std::sin(TAU * 55 * t) * (.5f + .5f * std::sin(TAU * t / 6.5f))
                    + .06f * std::sin(TAU * 82.5f * t);
            }
            s.room(.3f, 3);
            s.loop(L);
            return s.done(.55f, true);
        }
        default: break;
    }
    return {};
}
}  // namespace

std::vector<Clip> bakeClips(int from, int step) {
    std::vector<Clip> o((size_t)S::COUNT);
    for (int i = from; i < (int)S::COUNT; i += step) o[(size_t)i] = make((S)i);
    return o;
}

}  // namespace gb::audio
