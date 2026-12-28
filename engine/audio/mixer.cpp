#include "engine/audio/mixer.h"

#include <cstring>

namespace gb::audio {
namespace {
constexpr int TAB = 2048, MIPS = 10;
constexpr f32 DT = 1.f / RATE;
enum How : u8 { STRING, STRUCK, TABLE, FM };
enum Wave : u8 { W_SINE, W_FLUTE, W_REED, W_BOW, W_VOICE, W_BRASS, W_SAW, W_WARM, WAVES };

struct Struck {
    f32 k, a, t;
};  // 倍率・大きさ・消えるまでの秒 (60 dB)
struct ToolDef {
    How how;
    Wave wave = W_SINE;
    f32 gain = 1, send = .25f;                       // send: 残響への送り方のくせ
    f32 atk = .005f, dec = .2f, sus = 1, rel = .2f;  // 出だし・落ちつくまで・続く大きさ・離した後
    f32 cut = 8, env = 0, wide = 0, vib = 0,
        air =
            0;  // cut: こもり方 (音の高さの何倍まで) / env: 出だしの明るさ / wide: 左右の広がり (ずらし方、セント) / vib: ゆれ (セント) / air: 息の音
    f32 t60 = 3, soft = .4f;
    std::array<Struck, 7> m{};  // 弦の長さと柔らかさ / たたく物の響き
};
const ToolDef TOOL[(int)Tool::COUNT] = {
    {.how = STRING, .gain = .80f, .send = .34f, .rel = .9f, .t60 = 4.2f, .soft = .62f},   // ハープ
    {.how = STRING, .gain = .72f, .send = .22f, .rel = .35f, .t60 = 2.4f, .soft = .36f},  // リュート
    {.how = STRING, .gain = .70f, .send = .30f, .rel = .8f, .t60 = 3.6f, .soft = .22f},   // 琴
    {.how = STRUCK,
        .gain = .62f,
        .send = .24f,
        .rel = .5f,
        .m = {{{1, 1, 1.5f}, {2.0f, .10f, .6f}, {5.42f, .16f, .16f}, {9.1f, .05f, .07f}}}},  // 親指ピアノ
    {.how = STRUCK,
        .gain = .42f,
        .send = .38f,
        .rel = 1.2f,
        .m = {{{1, 1, 2.6f}, {2.756f, .22f, .9f}, {5.404f, .10f, .4f}, {8.93f, .04f, .18f}}}},                                 // オルゴール
    {.how = STRUCK, .gain = .70f, .send = .20f, .rel = .4f, .m = {{{1, 1, .95f}, {3.93f, .26f, .22f}, {9.24f, .08f, .07f}}}},  // 木琴
    {.how = STRUCK,
        .gain = .36f,
        .send = .55f,
        .rel = 1.8f,
        .m = {{{1, 1, 3.4f}, {2.32f, .34f, 2.1f}, {4.25f, .16f, 1.1f}, {6.63f, .07f, .6f}}}},  // ガラス
    {.how = STRUCK,
        .gain = .46f,
        .send = .60f,
        .rel = 3,
        .m = {{{.5f, .34f, 7}, {1, 1, 5.5f}, {1.19f, .42f, 4.2f}, {1.5f, .22f, 3.2f}, {2, .40f, 2.8f}, {2.51f, .16f, 1.9f},
            {3.01f, .12f, 1.3f}}}},  // 鐘
    {.how = TABLE,
        .wave = W_FLUTE,
        .gain = .40f,
        .send = .36f,
        .atk = .055f,
        .dec = .3f,
        .sus = .82f,
        .rel = .16f,
        .cut = 9,
        .vib = 11,
        .air = .10f},  // 笛
    {.how = TABLE,
        .wave = W_SINE,
        .gain = .46f,
        .send = .34f,
        .atk = .045f,
        .dec = .3f,
        .sus = .85f,
        .rel = .14f,
        .cut = 12,
        .vib = 14,
        .air = .13f},  // 土笛
    {.how = TABLE,
        .wave = W_REED,
        .gain = .30f,
        .send = .30f,
        .atk = .05f,
        .dec = .3f,
        .sus = .85f,
        .rel = .16f,
        .cut = 7,
        .vib = 8,
        .air = .03f},  // 木管
    {.how = TABLE,
        .wave = W_BOW,
        .gain = .25f,
        .send = .42f,
        .atk = .28f,
        .dec = .5f,
        .sus = .9f,
        .rel = .55f,
        .cut = 7,
        .env = .3f,
        .wide = 9,
        .vib = 9},  // 弦の合奏
    {.how = TABLE,
        .wave = W_VOICE,
        .gain = .27f,
        .send = .55f,
        .atk = .42f,
        .dec = .5f,
        .sus = .92f,
        .rel = .8f,
        .cut = 14,
        .wide = 11,
        .vib = 12,
        .air = .02f},  // 合唱
    {.how = TABLE,
        .wave = W_BRASS,
        .gain = .27f,
        .send = .40f,
        .atk = .09f,
        .dec = .4f,
        .sus = .8f,
        .rel = .25f,
        .cut = 5,
        .env = .8f,
        .wide = 4,
        .vib = 5},  // 角笛
    {.how = TABLE,
        .wave = W_WARM,
        .gain = .24f,
        .send = .45f,
        .atk = .7f,
        .dec = .8f,
        .sus = .9f,
        .rel = 1.3f,
        .cut = 5,
        .env = .2f,
        .wide = 13,
        .vib = 3},  // やわらかい広がり
    {.how = TABLE, .wave = W_WARM, .gain = .46f, .send = .08f, .atk = .012f, .dec = .5f, .sus = .55f, .rel = .16f, .cut = 5, .env = .9f},  // 低い音
    {.how = TABLE, .wave = W_SINE, .gain = .52f, .send = .04f, .atk = .03f, .dec = .6f, .sus = .8f, .rel = .3f, .cut = 9},  // もっと低い音
    {.how = FM, .gain = .40f, .send = .30f, .atk = .003f, .dec = 1.9f, .sus = 0, .rel = .28f, .vib = 0},                    // 電気ピアノ
    {.how = STRUCK,
        .gain = .52f,
        .send = .28f,
        .rel = .35f,
        .m = {{{1, 1, 3.0f}, {2.003f, .52f, 2.0f}, {3.01f, .30f, 1.4f}, {4.03f, .17f, .95f}, {5.06f, .10f, .65f}, {6.1f, .06f, .45f},
            {7.16f, .035f, .3f}}}},  // ピアノ
    {.how = TABLE,
        .wave = W_SAW,
        .gain = .20f,
        .send = .34f,
        .atk = .004f,
        .dec = .22f,
        .sus = .30f,
        .rel = .22f,
        .cut = 3,
        .env = 2.2f,
        .wide = 7},  // 電子の音
};
GB_INLINE f32 decayOf(f32 sec) { return std::exp(-6.9078f / (tmax(sec, .002f) * RATE)); }
GB_INLINE f32 noise(u32& s) {
    s = s * 1664525u + 1013904223u;
    return (f32)(i32)s * (1.f / 2147483648.f);
}
GB_INLINE void panOf(f32 pan, f32 g, f32& l, f32& r) {
    const f32 a = (clamp(pan, -1.f, 1.f) + 1) * PI * .25f;
    l = g * std::cos(a) * 1.19f;
    r = g * std::sin(a) * 1.19f;
}
}  // namespace

f32 hz(f32 m) { return 440.f * std::exp2((m - 69.f) / 12.f); }

Mixer::Mixer() {
    tone_.resize(TONES);
    waves();
    static constexpr int L[8] = {1319, 1583, 1889, 2179, 2503, 2851, 3163, 3557};
    for (int i = 0; i < 8; i++) dl_[i].assign((size_t)L[i], 0.f);
    ap_[0].assign(431, 0.f);
    ap_[1].assign(673, 0.f);
}
void Mixer::waves() {  // 高い音で耳ざわりな折り返しが出ないよう、高さごとに倍音の数を変えた波の表を作る
    tab_.assign((size_t)(WAVES * MIPS * (TAB + 1)), 0.f);
    Rng r(77);
    auto bump = [](f32 f, f32 c, f32 w) {
        const f32 x = std::log2(f / c) / w;
        return std::exp(-x * x);
    };
    for (int w = 0; w < WAVES; w++) {
        f32 ph[512];
        for (f32& p : ph) p = r.f() * TAU;
        for (int m = 0; m < MIPS; m++) {
            f32* t = &tab_[(size_t)((w * MIPS + m) * (TAB + 1))];
            const f32 f0 = 27.5f * std::exp2((f32)m) * 1.414f;
            const int n = clamp((int)(19000.f / (27.5f * std::exp2((f32)m + 1))), 1, 380);
            for (int k = 1; k <= n; k++) {
                const f32 K = (f32)k, f = K * f0;
                f32 a = 0;
                switch (w) {
                    case W_SINE: a = k == 1 ? 1.f : (k == 2 ? .06f : (k == 3 ? .035f : 0.f)); break;
                    case W_FLUTE: a = k > 8 ? 0.f : std::exp(-(K - 1) * 1.05f) * (k == 2 ? 1.25f : 1.f); break;
                    case W_REED: a = (k & 1 ? 1.f : .16f) / std::pow(K, 1.05f) * (.6f + bump(f, 1100, .9f)); break;
                    case W_BOW:
                        a = 1 / K * (.35f + bump(f, 300, .5f) + .8f * bump(f, 520, .5f) + 1.1f * bump(f, 1250, .7f) + .55f * bump(f, 2900, .55f));
                        break;
                    case W_VOICE:
                        a = 1 / std::pow(K, 1.0f)
                            * (.10f + 1.5f * bump(f, 700, .42f) + .9f * bump(f, 1150, .32f) + .42f * bump(f, 2700, .28f) + .6f * bump(f, 260, .8f));
                        break;
                    case W_BRASS: a = 1 / std::pow(K, .85f) * (.5f + bump(f, 900, 1.1f)) * std::exp(-K * .05f); break;
                    case W_SAW: a = 1 / K; break;
                    case W_WARM: a = 1 / std::pow(K, 1.65f); break;
                    default: break;
                }
                if (a < 1e-5f) continue;
                const f32 p0 = w <= W_FLUTE ? 0.f : ph[k];
                for (int i = 0; i < TAB; i++) t[i] += a * std::sin(TAU * std::fmod(K * (f32)i / TAB, 1.f) + p0);
            }
            f32 e = 0;
            for (int i = 0; i < TAB; i++) e += t[i] * t[i];
            e = .5f / std::sqrt(e / TAB + 1e-9f);
            for (int i = 0; i < TAB; i++) t[i] *= e;
            t[TAB] = t[0];
        }
    }
}
void Mixer::bank(std::shared_ptr<const std::vector<Clip>> b) {
    if (own_) return;
    own_ = std::move(b);
    bank_.store(own_.get(), std::memory_order_release);
}

bool Mixer::play(const Play& p) {
    const u32 h = head_.load(std::memory_order_relaxed);
    if (h - tail_.load(std::memory_order_acquire) >= ring_.size()) return false;
    ring_[h % ring_.size()] = p;
    head_.store(h + 1, std::memory_order_release);
    return true;
}
void Mixer::loop(int s, int c, f32 g, f32 p, f32 cut) {
    if (s < 0 || s >= LOOPS) return;
    Lv& v = lv_[(size_t)s];
    v.clip.store(c, std::memory_order_relaxed);
    v.pitch.store(p, std::memory_order_relaxed);
    v.cut.store(clamp(cut, .01f, 1.f), std::memory_order_relaxed);
    v.to.store(tmax(g, 0.f), std::memory_order_relaxed);
}
void Mixer::hush(f32 s) { hush_.store(tmax(s, .02f)); }

void Mixer::start(const Play& p, int wait) {
    if (!p.note) {
        const auto* b = bank_.load(std::memory_order_acquire);
        if (!b || p.what >= b->size() || (*b)[p.what].s.empty()) return;
        Cv* q = nullptr;
        f32 low = 1e9f;
        for (Cv& v : cv_) {
            if (!v.c) {
                q = &v;
                break;
            }
            const f32 k = (v.l + v.r) * (1.f - (f32)(v.pos / (f64)v.c->s.size()));
            if (k < low) {
                low = k;
                q = &v;
            }
        }  // 空きがなければ、いちばん聞こえていない音をゆずる
        if (q->c && low > p.gain) return;
        *q = Cv{};
        q->c = &(*b)[p.what];
        q->inc = clamp(p.pitch, .1f, 8.f);
        q->send = p.send;
        q->cut = clamp(p.cut, .01f, 1.f);
        q->wait = wait;
        q->bus = p.bus;
        panOf(p.pan, p.gain, q->l, q->r);
        return;
    }
    if (p.what >= (u16)Tool::COUNT) return;
    Tone* t = nullptr;
    f32 low = 1e9f;
    for (Tone& v : tone_) {
        if (!v.on) {
            t = &v;
            break;
        }
        const f32 k = v.amp * v.env + (v.age < v.hold ? .2f : 0.f);
        if (k < low) {
            low = k;
            t = &v;
        }
    }
    const ToolDef& d = TOOL[p.what];
    const f32 f = clamp(p.pitch, 24.f, 6000.f);
    t->on = 1;
    t->bus = p.bus;
    t->tool = (u8)p.what;
    t->age = 0;
    t->wait = wait;
    t->hold = (int)(tmax(p.len, .02f) * RATE);
    t->f = f;
    t->amp = p.gain * d.gain;
    t->send = p.send * 2 * d.send;
    t->env = 0;
    t->env2 = 1;
    t->damp = 1;
    t->vib = 0;
    panOf(p.pan, 1, t->l, t->r);
    rnd_ = rnd_ * 69069u + 1;
    t->rnd = rnd_ | 1u;
    if (d.how == STRING) {
        const f32 soft = clamp(d.soft + (1 - clamp(p.gain, 0.f, 1.f)) * .22f, .05f, .9f), T = RATE / f - soft * .5f - .35f;
        int n = (int)T;
        f32 fr = T - (f32)n;
        if (fr < .15f) {
            fr += 1;
            n--;
        }
        n = clamp(n, 4, 2040);
        t->size = n;
        t->w = 0;
        t->ap = (1 - fr) / (1 + fr);
        t->fr = 0;
        t->apx = 0;
        t->lp = 0;
        t->soft = soft * .5f;
        t->g = std::pow(10.f, -3.f * (RATE / f) / (d.t60 * clamp(std::pow(262.f / f, .35f), .45f, 1.6f) * RATE));
        f32 a = 0, b = 0;
        const f32 k = clamp(.75f - soft * .6f, .12f, .9f);
        const int pick = tmax(1, (int)((f32)n * .17f));
        for (int i = 0; i < n; i++) {
            a += (noise(t->rnd) - a) * k;
            b += (a - b) * k;
            t->d[(size_t)i] = b;
        }  // やわらかくはじく
        f32 mean = 0;
        for (int i = 0; i < n; i++) mean += t->d[(size_t)i];
        mean /= (f32)n;
        f32 pk = .02f;
        f32 keep[400];
        const int pn = tmin(pick, 400);
        for (int i = 0; i < pn; i++) keep[i] = t->d[(size_t)(n - pn + i)];
        for (int i = n - 1; i >= 0; i--) {
            const f32 o = i >= pn ? t->d[(size_t)(i - pn)] : keep[i];
            t->d[(size_t)i] = t->d[(size_t)i] - mean - .75f * (o - mean);
        }
        for (int i = 0; i < n; i++) pk = tmax(pk, std::fabs(t->d[(size_t)i]));
        for (int i = 0; i < n; i++) t->d[(size_t)i] *= .62f / pk;
        t->env = 1;
    } else if (d.how == STRUCK) {
        t->n = 0;
        const f32 hard = .55f + .45f * clamp(p.gain, 0.f, 1.f), tall = clamp(std::pow(330.f / f, .45f), .3f, 1.9f);
        for (int i = 0; i < 7; i++) {
            const Struck& s = d.m[(size_t)i];
            if (s.a <= 0 || s.k * f > 17000) break;
            const f32 w = TAU * s.k * f * DT, R = decayOf(s.t * tall);
            t->b1[i] = 2 * R * std::cos(w);
            t->b2[i] = -R * R;
            t->y1[i] = 0;
            t->y2[i] = -s.a * (i ? hard : 1.f) * std::sin(w) * .62f;
            t->n = (u8)(i + 1);
        }
        t->env = 1;
        t->lp = .5f;
    } else {
        const int m = clamp((int)std::floor(std::log2(f / 27.5f)), 0, MIPS - 1);
        t->tab = &tab_[(size_t)((d.wave * MIPS + m) * (TAB + 1))];
        const f32 det = d.wide / 1200.f;
        const f32 k[4] = {std::exp2(-det), std::exp2(det * .55f), std::exp2(det), std::exp2(-det * .45f)};
        t->n = d.wide > 0 ? 4 : 1;
        for (int i = 0; i < 4; i++) {
            t->ph[i] = d.wide > 0 ? (noise(t->rnd) * .5f + .5f) * TAB : 0.f;
            t->inc[i] = f * TAB * DT * (d.wide > 0 ? k[i] : 1.f);
        }
        t->s1[0] = t->s1[1] = t->s2[0] = t->s2[1] = t->bp1 = t->bp2 = 0;
    }
}

void Mixer::tone(Tone& t, f32* L, f32* R, f32* S) {
    const ToolDef& d = TOOL[t.tool];
    int i0 = 0;
    if (t.wait > 0) {
        i0 = tmin(t.wait, BLOCK);
        t.wait -= i0;
        if (i0 >= BLOCK) return;
    }
    const f32 a = t.amp * (t.bus == Bus::Music ? fade_ : 1.f), ks = a * t.send * volNow_[(int)t.bus];
    f32 buf[2][BLOCK]{};
    const bool wide = d.wide > 0;
    const bool off = t.age >= t.hold;
    const f32 relK = decayOf(d.rel * 2);
    if (d.how == STRING) {
        for (int i = i0; i < BLOCK; i++) {
            const f32 x = t.d[(size_t)t.w], y = x + (t.lp - x) * t.soft;
            t.lp = x;
            const f32 z = t.ap * (y - t.fr) + t.apx;
            t.apx = y;
            t.fr = z;
            t.d[(size_t)t.w] = z * t.g;
            if (++t.w >= t.size) t.w = 0;
            if (off) t.damp *= relK;
            buf[0][i] = y * t.damp;
        }
        t.env = tmax(t.env * .9995f, std::fabs(buf[0][BLOCK - 1]));
        if (t.damp < .002f || (t.age > RATE / 2 && t.env < .0008f)) t.on = 0;
    } else if (d.how == STRUCK) {
        f32 pk = 0;
        for (int i = i0; i < BLOCK; i++) {
            f32 s = 0;
            for (int k = 0; k < t.n; k++) {
                const f32 y = t.b1[k] * t.y1[k] + t.b2[k] * t.y2[k];
                t.y2[k] = t.y1[k];
                t.y1[k] = y;
                s += y;
            }
            if (off) t.damp *= relK;
            const f32 up = tmin(1.f, (f32)(t.age + i - i0) * (1.f / 60.f));
            buf[0][i] = s * t.damp * up;
            pk = tmax(pk, std::fabs(buf[0][i]));
        }
        t.env = tmax(pk, t.env * .97f);
        if (t.age > RATE / 8 && t.env < .0006f) t.on = 0;
    } else {
        const f32 atk = DT / tmax(d.atk, .001f), dec = 1 - decayOf(d.dec * 2.2f), e0 = t.env;
        f32 e = t.env;
        const f32 v = (f32)(t.age) * DT, lfo = std::sin(TAU * std::fmod(v * 5.1f + (f32)(t.rnd & 255) / 255.f, 1.f)) * sat((v - .18f) * 2.2f),
                  bend = std::exp2(lfo * d.vib / 1200.f);
        (void)e0;
        if (off)
            e *= std::pow(relK, (f32)(BLOCK - i0));
        else if (t.vib < 1) {
            t.vib = tmin(1.f, t.vib + atk * (f32)(BLOCK - i0));
            e = t.vib * t.vib * (3 - 2 * t.vib);
        } else
            e += (d.sus - e) * (1 - std::pow(1 - dec, (f32)(BLOCK - i0)));
        t.env2 *= std::pow(1 - dec, (f32)(BLOCK - i0));
        const f32 st = (e - t.env) / (f32)(BLOCK - i0);
        f32 g = t.env;
        if (d.how == FM) {
            const f32 inc = t.f * DT, idx = (1.5f * t.env2 + .16f) * (.5f + .6f * tmin(1.f, t.amp * 2)), tine = .22f * std::pow(t.env2, 5.f);
            f32 p = t.ph[0] / TAB, q = t.ph[1] / TAB;
            for (int i = i0; i < BLOCK; i++) {
                p += inc;
                if (p >= 1) p -= 1;
                q += inc * 14;
                q -= std::floor(q);
                g += st;
                buf[0][i] = (std::sin(TAU * p + idx * std::sin(TAU * p)) + tine * std::sin(TAU * q)) * g * .7f;
            }
            t.ph[0] = p * TAB;
            t.ph[1] = q * TAB;
        } else {
            const f32 fc = clamp(t.f * (d.cut + d.env * d.cut * t.env2) * (.55f + .45f * sat(e)), 60.f, 17000.f), w = std::tan(PI * fc * DT),
                      k = 1.35f, a1 = 1 / (1 + w * (w + k)), a2 = w * a1, a3 = w * a2;
            for (int c = 0; c < (wide ? 2 : 1); c++) {
                f32 s1 = t.s1[c], s2 = t.s2[c];
                g = t.env;
                f32 p0 = t.ph[c * 2], p1 = t.ph[c * 2 + 1];
                const f32 n0 = t.inc[c * 2] * bend, n1 = t.inc[c * 2 + 1] * bend;
                for (int i = i0; i < BLOCK; i++) {
                    p0 += n0;
                    if (p0 >= TAB) p0 -= TAB;
                    int j = (int)p0;
                    f32 x = t.tab[j] + (t.tab[j + 1] - t.tab[j]) * (p0 - (f32)j);
                    if (wide) {
                        p1 += n1;
                        if (p1 >= TAB) p1 -= TAB;
                        j = (int)p1;
                        x = (x + t.tab[j] + (t.tab[j + 1] - t.tab[j]) * (p1 - (f32)j)) * .72f;
                    }
                    if (d.air > 0) {
                        const f32 nz = noise(t.rnd) * d.air * 2.4f;
                        t.bp1 += (nz - t.bp1) * .30f;
                        t.bp2 += (t.bp1 - t.bp2) * .10f;
                        x += (t.bp1 - t.bp2) * (1.f + 2.4f * t.env2);
                    }
                    const f32 v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
                    s1 = 2 * v1 - s1;
                    s2 = 2 * v2 - s2;
                    g += st;
                    buf[c][i] = v2 * g;
                }
                t.s1[c] = s1;
                t.s2[c] = s2;
                t.ph[c * 2] = p0;
                t.ph[c * 2 + 1] = p1;
            }
        }
        t.env = e;
        if (off && e < .0008f) t.on = 0;
    }
    t.age += BLOCK - i0;
    const f32 l = t.l * a, r = t.r * a;
    if (wide)
        for (int i = i0; i < BLOCK; i++) {
            const f32 x = buf[0][i], y = buf[1][i];
            L[i] += (x * .82f + y * .18f) * l;
            R[i] += (y * .82f + x * .18f) * r;
            S[i] += (x + y) * .5f * ks;
        }
    else
        for (int i = i0; i < BLOCK; i++) {
            const f32 x = buf[0][i];
            L[i] += x * l;
            R[i] += x * r;
            S[i] += x * ks;
        }
}

void Mixer::verb(const f32* in, f32* L, f32* R) {
    static constexpr f32 G[8] = {.862f, .840f, .814f, .789f, .761f, .734f, .710f, .681f};
    lfo_ += (f32)BLOCK * DT * .37f;
    if (lfo_ > 1) lfo_ -= 1;
    for (int i = 0; i < BLOCK; i++) {
        f32 x = in[i];
        hp_ += (x - hp_) * .012f;
        x -= hp_;  // 低い音は響かせすぎない
        for (int k = 0; k < 2; k++) {
            auto& b = ap_[k];
            int& p = app_[k];
            const f32 o = b[(size_t)p], y = o - .62f * x;
            b[(size_t)p] = x + .62f * y;
            if (++p >= (int)b.size()) p = 0;
            x = y;
        }
        f32 v[8], sum = 0;
        for (int k = 0; k < 8; k++) {
            const f32 o = dl_[k][(size_t)dp_[k]];
            lp_[k] += (o - lp_[k]) * .42f;
            v[k] = lp_[k] * G[k];
            sum += v[k];
        }
        sum *= .25f;
        for (int k = 0; k < 8; k++) {
            dl_[k][(size_t)dp_[k]] = x * (k & 1 ? .5f : -.5f) + v[k] - sum + 1e-18f;
            if (++dp_[k] >= (int)dl_[k].size()) dp_[k] = 0;
        }
        L[i] += (v[0] + v[2] - v[4] + v[6]) * .9f;
        R[i] += (v[1] + v[3] - v[5] + v[7]) * .9f;
    }
}

void Mixer::block() {
    const i64 now = clock_.load(std::memory_order_relaxed);
    f32 L[2][BLOCK]{}, R[2][BLOCK]{}, S[BLOCK]{};
    auto drop = [&] {
        int n = 0;
        for (int i = 0; i < dueN_; i++)
            if (due_[(size_t)i].bus != Bus::Music) due_[(size_t)n++] = due_[(size_t)i];
        dueN_ = n;
    };
    {
        u32 t = tail_.load(std::memory_order_relaxed);
        const u32 e = head_.load(std::memory_order_acquire);
        const f32 h = hush_.exchange(0);
        for (; t != e && dueN_ < (int)due_.size(); t++) due_[(size_t)dueN_++] = ring_[t % ring_.size()];
        tail_.store(t, std::memory_order_release);
        if (h > 0) fadeV_ = 1.f / (h * RATE / BLOCK);
    }
    if (fadeV_ > 0) {
        drop();
        fade_ -= fadeV_;
        if (fade_ <= 0) {
            fadeV_ = 0;
            fade_ = 1;
            for (Tone& t : tone_)
                if (t.bus == Bus::Music) t.on = 0;
            for (Cv& v : cv_)
                if (v.bus == Bus::Music) v.c = nullptr;
        }
    }  // 音楽だけを静かに終わらせる。効果音は止めない
    for (int i = 0; i < dueN_;) {
        const Play& p = due_[(size_t)i];
        if (p.at < now + BLOCK) {
            if (p.at == 0 || p.at > now - RATE / 5) start(p, p.at > now ? (int)(p.at - now) : 0);
            due_[(size_t)i] = due_[(size_t)--dueN_];
        } else
            i++;
    }
    int nv = 0;
    for (Cv& v : cv_)
        if (v.c) {
            nv++;
            const f32 g = v.bus == Bus::Music ? fade_ : 1.f, ks = (v.l + v.r) * .5f * v.send * volNow_[(int)v.bus];
            f32 *l = L[(int)v.bus], *r = R[(int)v.bus];
            const i16* s = v.c->s.data();
            const f64 end = (f64)v.c->s.size() - 1;
            int i = 0;
            if (v.wait > 0) {
                i = tmin(v.wait, BLOCK);
                v.wait -= i;
            }
            const f32 K = v.cut * v.cut * v.cut;
            for (; i < BLOCK; i++) {
                if (v.pos >= end) {
                    v.c = nullptr;
                    break;
                }
                const int j = (int)v.pos;
                const f32 q = (f32)(v.pos - j);
                f32 x = ((f32)s[j] + ((f32)s[j + 1] - (f32)s[j]) * q) * (1.f / 32768.f) * g;
                if (K < .98f) {
                    v.lp += (x - v.lp) * K;
                    x = v.lp;
                }
                l[i] += x * v.l;
                r[i] += x * v.r;
                S[i] += x * ks;
                v.pos += v.inc;
            }
        }
    if (const auto* b = bank_.load(std::memory_order_acquire))
        for (Lv& v : lv_) {
            const int c = v.clip.load(std::memory_order_relaxed);
            const Clip* w = c >= 0 && c < (int)b->size() && (*b)[(size_t)c].loop ? &(*b)[(size_t)c] : nullptr;
            const f32 to = w == v.c ? v.to.load(std::memory_order_relaxed) : 0.f;
            if (w != v.c && v.gain < 1e-4f) {
                v.c = w;
                v.pos = w ? (f64)(rnd_ % (u32)w->s.size()) : 0;
                v.gain = 0;
            }
            if (!v.c || (to <= 1e-5f && v.gain <= 1e-5f)) continue;
            const f32 g0 = v.gain;
            v.gain += (to - v.gain) * .006f;
            v.inc += (v.pitch.load(std::memory_order_relaxed) - v.inc) * .01f;
            v.k += (v.cut.load(std::memory_order_relaxed) - v.k) * .02f;
            const f32 st = (v.gain - g0) / BLOCK, K = v.k * v.k * v.k;
            f32 g = g0;
            const int n = (int)v.c->s.size();
            const i16* s = v.c->s.data();
            for (int i = 0; i < BLOCK; i++) {  // 左と右で、同じ音の離れた所を読む。1 本の音から広がりができる
                const int j = (int)v.pos, j1 = j + 1 < n ? j + 1 : 0;
                const f32 q = (f32)(v.pos - j);
                int h = j + n / 2;
                if (h >= n) h -= n;
                const int h1 = h + 1 < n ? h + 1 : 0;
                const f32 x = ((f32)s[j] + ((f32)s[j1] - (f32)s[j]) * q) * (1.f / 32768.f),
                          y = ((f32)s[h] + ((f32)s[h1] - (f32)s[h]) * q) * (1.f / 32768.f);
                v.lpl += (x - v.lpl) * K;
                v.lpr += (y - v.lpr) * K;
                L[0][i] += v.lpl * g;
                R[0][i] += v.lpr * g;
                g += st;
                v.pos += v.inc;
                if (v.pos >= n) v.pos -= n;
            }
        }
    for (Tone& t : tone_)
        if (t.on) {
            nv++;
            tone(t, L[(int)t.bus], R[(int)t.bus], S);
        }
    voices_.store(nv, std::memory_order_relaxed);
    f32 wl[BLOCK]{}, wr[BLOCK]{};
    verb(S, wl, wr);
    const f32 gt = open_.load(std::memory_order_relaxed) ? 1.f : 0.f, v0[2] = {volNow_[0], volNow_[1]}, k0 = gate_;
    for (int b = 0; b < 2; b++) volNow_[b] += (vol_[b].load(std::memory_order_relaxed) - volNow_[b]) * .05f;
    gate_ += clamp(gt - gate_, -.03f, .03f);
    silent_.store(gate_ <= 0, std::memory_order_relaxed);
    f32 now_[BLOCK * 2], pk = 0;
    for (int i = 0; i < BLOCK; i++) {
        const f32 u = (f32)i / BLOCK, a = lerp(v0[0], volNow_[0], u), m = lerp(v0[1], volNow_[1], u), g = lerp(k0, gate_, u);
        f32 x[2] = {(L[0][i] * a + L[1][i] * m + wl[i]) * g, (R[0][i] * a + R[1][i] * m + wr[i]) * g};
        for (int c = 0; c < 2; c++) {
            const f32 y = x[c] - dcx_[c] + .9985f * dcy_[c];
            dcx_[c] = x[c];
            dcy_[c] = y;
            now_[i * 2 + c] = y;
            pk = tmax(pk, std::fabs(y));
        }
    }
    const f32 req = pk > .90f ? .90f / pk : 1.f, g1 = tmin(tmin(need_, req), g_ + (1 - g_) * .012f);  // 1 区切り先を見て、割れる前に下げる
    for (int i = 0; i < BLOCK; i++) {
        const f32 g = lerp(g_, g1, (f32)i / BLOCK);
        for (int c = 0; c < 2; c++) {
            const f32 y = hold_[i * 2 + c] * g;
            out_[i * 2 + c] = y > .95f ? .95f + .05f * std::tanh((y - .95f) * 20) : (y < -.95f ? -.95f + .05f * std::tanh((y + .95f) * 20) : y);
        }
    }
    std::memcpy(hold_, now_, sizeof hold_);
    g_ = g1;
    need_ = req;
    clock_.store(now + BLOCK, std::memory_order_release);
}
void Mixer::render(f32* o, int n) {
    while (n > 0) {
        if (outAt_ >= BLOCK) {
            block();
            outAt_ = 0;
        }
        const int k = tmin(n, BLOCK - outAt_);
        std::memcpy(o, out_ + outAt_ * 2, (size_t)k * 2 * sizeof(f32));
        o += k * 2;
        outAt_ += k;
        n -= k;
    }
}

}  // namespace gb::audio
