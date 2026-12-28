#include "game/audio/score.h"

#include <algorithm>

#include "game/audio/clips.h"

namespace gb::audio {
namespace {
using enum Tool;
using Row = std::array<i8, 8>;
struct Mode {
    const char* name;
    std::array<i8, 7> s;
    bool minor;
    std::initializer_list<Row> a, b;
};  // s: 音の並び / a, b: 8 小節の和音の進み方 (0 = 主の和音)
const Mode IONIAN = {"明るい", {0, 2, 4, 5, 7, 9, 11}, false,
    {{0, 4, 5, 2, 3, 0, 3, 4}, {0, 5, 3, 4, 0, 5, 1, 4}, {3, 4, 2, 5, 3, 4, 0, 0}, {0, 3, 0, 4, 5, 3, 4, 0}, {0, 2, 3, 0, 3, 0, 1, 4}},
    {{5, 3, 0, 4, 5, 3, 4, 4}, {3, 0, 1, 5, 3, 0, 4, 4}, {5, 2, 3, 0, 1, 0, 3, 4}}};
const Mode LYDIAN = {"はずむ", {0, 2, 4, 6, 7, 9, 11}, false, {{0, 1, 5, 4, 0, 1, 2, 1}, {0, 0, 1, 1, 5, 5, 1, 1}, {0, 1, 0, 1, 5, 4, 1, 0}},
    {{2, 1, 5, 4, 2, 1, 0, 0}, {5, 4, 1, 1, 5, 4, 0, 1}}};
const Mode MIXO = {"旅の", {0, 2, 4, 5, 7, 9, 10}, false, {{0, 6, 3, 0, 0, 6, 3, 3}, {0, 3, 6, 0, 5, 3, 6, 0}, {0, 0, 6, 6, 3, 3, 0, 6}},
    {{5, 3, 0, 6, 5, 3, 6, 6}, {3, 0, 6, 0, 3, 5, 6, 6}}};
const Mode DORIAN = {"遠い", {0, 2, 3, 5, 7, 9, 10}, true, {{0, 3, 0, 3, 2, 6, 3, 0}, {0, 6, 3, 0, 0, 6, 2, 3}, {0, 0, 3, 3, 2, 3, 0, 0}},
    {{2, 6, 0, 3, 2, 6, 4, 4}, {2, 3, 0, 6, 2, 3, 4, 0}}};
const Mode AEOLIAN = {"静かな", {0, 2, 3, 5, 7, 8, 10}, true, {{0, 5, 2, 6, 0, 5, 3, 4}, {0, 6, 5, 6, 0, 6, 5, 4}, {0, 3, 5, 6, 0, 3, 6, 0}},
    {{5, 6, 0, 0, 5, 6, 2, 4}, {3, 0, 6, 2, 3, 0, 5, 4}, {2, 6, 3, 0, 5, 2, 3, 4}}};
const Mode PHRYG = {"いくさの", {0, 1, 3, 5, 7, 8, 10}, true, {{0, 0, 1, 0, 0, 5, 1, 0}, {0, 1, 0, 1, 0, 5, 1, 0}},
    {{3, 0, 1, 0, 3, 0, 5, 1}, {5, 6, 0, 0, 5, 6, 1, 1}}};

f32 middle(Tool t) {
    static constexpr u8 M[(int)Tool::COUNT] = {72, 67, 70, 75, 84, 70, 82, 60, 78, 76, 70, 72, 69, 62, 64, 40, 34, 70, 74, 73};
    return M[(int)t];
}  // その楽器の、いちばんよく鳴る高さ

struct Pen {  // 拍で書いて、秒にする。少しだけ人の手のゆれを入れる
    std::vector<Note>& o;
    Rng& r;
    f32 spb = .7f, end = 1e9f, loose = .006f;
    Mode mode = IONIAN;
    int key = 60;
    f32 time(f32 b) const {
        const f32 x = b - (end - 6);
        return b * spb + (x > 0 ? x * x * .035f * spb : 0.f);
    }  // 終わりに向かって、少しずつゆっくり
    f32 pitch(int d) const {
        const int o7 = d >= 0 ? d / 7 : -((6 - d) / 7), k = d - o7 * 7;
        return (f32)(key + o7 * 12 + mode.s[(size_t)k]);
    }
    void put(Tool t, f32 b, f32 len, f32 midi, f32 vel, f32 pan = 0, f32 send = .5f, int layer = 0) {
        if (vel <= .004f) return;
        const f32 j = (r.f() + r.f() - 1) * loose;
        const f32 t0 = time(b);
        o.push_back({tmax(0.f, t0 + j), tmax(.05f, time(b + len) - t0), (u16)t, 0, (u8)layer, midi, vel * r.range(.93f, 1.06f), pan, send});
    }
    void hit(S c, f32 b, f32 vel, f32 pan = 0, f32 rate = 1, int layer = 0, f32 send = .10f) {
        o.push_back({tmax(0.f, time(b) + (r.f() + r.f() - 1) * loose), 0, (u16)c, 1, (u8)layer, rate * r.range(.985f, 1.015f),
            vel * r.range(.86f, 1.06f), pan, send});
    }
};
int fold(f32 midi, f32 lo) {
    int m = (int)midi;
    while ((f32)m < lo) m += 12;
    while ((f32)m >= lo + 12) m -= 12;
    return m;
}

struct Mn {
    int at, len, deg;
};  // 節の音。8 分音符の単位
struct Motif {
    std::vector<int> len, step;
};
const std::vector<std::vector<int>> R4 = {{3, 1, 4, 3, 1, 4}, {2, 2, 4, 2, 2, 4}, {4, 2, 2, 6, 2}, {3, 1, 2, 2, 8}, {6, 2, 4, 4}, {2, 2, 2, 2, 6, 2},
                                        {4, 4, 2, 2, 4}, {3, 3, 2, 8}, {2, 4, 2, 8}, {4, 3, 1, 8}},
                                    C4 = {{2, 2, 4, 8}, {3, 1, 4, 8}, {4, 4, 8}, {2, 2, 2, 2, 8}};
const std::vector<std::vector<int>> R3 = {{4, 2, 6}, {2, 2, 2, 6}, {3, 1, 2, 4, 2}, {4, 2, 2, 2, 2}, {6, 4, 2}, {4, 2, 4, 2}},
                                    C3 = {{4, 2, 6}, {2, 2, 2, 6}, {6, 6}};

int nearTone(int d, int chord, int dir) {
    for (int k = 0; k < 4; k++)
        for (int s : {dir >= 0 ? 1 : -1, dir >= 0 ? -1 : 1}) {
            const int q = (((d + s * k - chord) % 7) + 7) % 7;
            if (q == 0 || q == 2 || q == 4) return d + s * k;
        }
    return d;
}  // 一番近い、和音の音
bool sweet(int d, bool minor) {
    const int q = ((d % 7) + 7) % 7;
    return minor ? (q != 1 && q != 5) : (q != 3 && q != 6);
}  // 和音とぶつかりにくい 5 つの音
Motif motif(const std::vector<int>& len, Rng& r, int bias) {
    Motif m;
    m.len = len;
    int last = 0;
    static constexpr i8 ST[12] = {-2, -1, -1, -1, 0, 1, 1, 1, 1, 2, 2, 3};
    for (size_t i = 0; i < len.size(); i++) {
        int s = ST[r.below(12)];
        if (bias < 0 && r.chance(.45f)) s = -std::abs(s);
        if (bias > 0 && r.chance(.4f)) s = std::abs(s);
        if (std::abs(last) >= 2) s = last > 0 ? -1 : 1;
        if (s == 0 && last == 0) s = 1;
        m.step.push_back(i ? s : 0);
        last = s;
    }
    return m;
}
void sing(std::vector<Mn>& o, const Motif& m, int at, int start, const Row& prog, int bar, int u, bool minor, int lo, int hi,
    bool close) {  // 形を保ったまま、その小節の和音に合わせて歌う
    int d = start, t = at;
    const int n = (int)m.len.size();
    for (int i = 0; i < n; i++) {
        const int c = prog[(size_t)((bar + (t - at) / u) % 8)], pos = t % u;
        const int s = m.step[(size_t)i], prev = d;
        d += s;
        if (d > hi) d -= 2 * std::abs(s) + 1;
        if (d < lo) d += 2 * std::abs(s) + 1;
        const bool strong = pos == 0 || (u == 8 && pos == 4) || m.len[(size_t)i] >= 4;
        if (strong)
            d = nearTone(d, c, s);
        else if (!sweet(d, minor))
            d += s >= 0 ? 1 : -1;
        if (i && d == prev && s && !strong) d += s > 0 ? 1 : -1;
        if (close && i == n - 1) d = nearTone(clamp(d, 0, 7) > 4 ? 7 : 0, c, 1);
        o.push_back({t, m.len[(size_t)i], d});
        t += m.len[(size_t)i];
    }
}
std::vector<Mn> melody(
    const Row& prog, int u, bool minor, Rng& r, int start, bool second) {  // 8 小節の節: 初めの形・少し変えた形・ちがう形・しめくくり
    const auto &R = u == 8 ? R4 : R3, &C = u == 8 ? C4 : C3;
    std::vector<Mn> o;
    const Motif a = motif(R[r.below((u32)R.size())], r, second ? 1 : 0), b = motif(R[r.below((u32)R.size())], r, -1),
                c = motif(C[r.below((u32)C.size())], r, -1);
    Motif a2 = a;
    if (a2.step.size() > 2) {
        a2.step.back() = -a2.step.back();
        a2.step[a2.step.size() - 2] += r.chance(.5f) ? 1 : 0;
    }
    const int lo = -1, hi = second ? 12 : 10;
    start = nearTone(start, prog[0], 1);
    sing(o, a, 0, start, prog, 0, u, minor, lo, hi, false);
    sing(o, a2, u * 2, start + (int)r.below(3) - 1, prog, 2, u, minor, lo, hi, false);
    sing(o, b, u * 4, tmin(hi, start + 2 + (int)r.below(2)), prog, 4, u, minor, lo, hi, false);
    sing(o, c, u * 6, tmax(2, o.back().deg), prog, 6, u, minor, lo, hi, true);
    return o;
}

struct Band {
    Tool mel, mel2, arp, pad, bass;
    int drums;
};  // drums: 0 なし 1 はじめの人々 2 むかし 3 町 4 今 5 未来
Band bandOf(const Taste& t, Rng& r) {
    auto pick = [&](std::initializer_list<Tool> v) { return v.begin()[r.below((u32)v.size())]; };
    const int e = t.era;
    Band b;
    if (e <= 2)
        b = {pick({Ocarina, Flute, Ocarina}), Kalimba, pick({Kalimba, Marimba, Lute}), Choir, Lute, 1};
    else if (e <= 4)
        b = {pick({Flute, Reed, Lute, Ocarina}), pick({Flute, Harp}), pick({Harp, Lute, Harp}), Strings, Bass, 2};
    else if (e <= 6)
        b = {pick({Strings, Reed, Flute, Horn}), pick({Flute, Reed}), pick({Harp, Piano, Musicbox}), Strings, Bass, 3};
    else if (e <= 8)
        b = {pick({Piano, EPiano, Flute, Strings}), pick({Strings, Flute}), pick({EPiano, Piano, EPiano}), Pad, Bass, 4};
    else if (e <= 10)
        b = {pick({Glass, EPiano, Synth, Flute}), pick({Glass, Strings}), pick({Synth, Marimba, EPiano}), Pad, Sub, 5};
    else
        b = {pick({Choir, Glass, Flute, Strings}), pick({Glass, Choir}), pick({Harp, Glass, Synth}), Pad, Sub, 5};
    switch (t.race) {  // 種族の色。0 ヒューマ 1 シルヴァ 2 ガルド 3 オルガ 4 サウラ 5 フェリア 6 ネレア 7 オートマ
        case 1:
            if (r.chance(.6f)) b.arp = Harp;
            if (r.chance(.4f)) b.mel = Flute;
            break;
        case 2:
            if (r.chance(.4f)) b.mel = Horn;
            break;
        case 3:
            if (e <= 6) b.drums = 1;
            if (r.chance(.4f)) b.arp = Marimba;
            break;
        case 4:
            if (r.chance(.6f)) b.arp = Koto;
            if (r.chance(.3f)) b.mel = Koto;
            break;
        case 5:
            if (r.chance(.6f)) b.arp = Musicbox;
            break;
        case 6:
            if (r.chance(.5f)) b.arp = Glass;
            break;
        case 7:
            if (r.chance(.6f)) b.arp = Synth;
            if (r.chance(.3f)) b.mel = Synth;
            break;
        default: break;
    }
    if (t.mood == Mood::Night) {
        b.mel = e >= 6 ? pick({Musicbox, Piano, Glass, Harp}) : pick({Musicbox, Harp, Ocarina, Kalimba});
        b.mel2 = Glass;
        b.arp = e >= 7 ? pick({Harp, EPiano}) : Harp;
        b.pad = e >= 7 ? Pad : Strings;
        b.drums = 0;
    }
    if (t.mood == Mood::Snow) {
        b.mel = pick({Musicbox, Glass, Flute, Musicbox});
        b.mel2 = Strings;
        b.arp = pick({Harp, Kalimba, e >= 5 ? Piano : Harp});
        b.drums = 0;
    }
    if (t.mood == Mood::Grand) {
        b.mel = pick({Strings, Choir, Horn});
        b.mel2 = Glass;
        b.arp = pick({Harp, Synth});
        b.pad = Choir;
    }
    if (b.arp == b.mel) b.arp = b.mel == Harp ? Kalimba : Harp;
    return b;
}
const Mode& modeOf(const Taste& t, Rng& r) {
    const f32 q = r.f();
    if (t.mood == Mood::Night) return q < .4f ? AEOLIAN : (q < .75f ? DORIAN : IONIAN);
    if (t.mood == Mood::Snow) return q < .5f ? AEOLIAN : (q < .8f ? IONIAN : LYDIAN);
    if (t.mood == Mood::Grand) return q < .4f ? LYDIAN : (q < .75f ? IONIAN : MIXO);
    switch (t.race) {
        case 1:
            if (q < .4f) return LYDIAN;
            if (q < .7f) return DORIAN;
            break;
        case 2:
            if (q < .5f) return DORIAN;
            break;
        case 3:
            if (q < .4f) return AEOLIAN;
            if (q < .7f) return DORIAN;
            break;
        case 4:
            if (q < .45f) return AEOLIAN;
            if (q < .7f) return MIXO;
            break;
        case 5:
            if (q < .5f) return LYDIAN;
            break;
        case 6:
            if (q < .5f) return MIXO;
            break;
        case 7:
            if (q < .4f) return DORIAN;
            if (q < .6f) return LYDIAN;
            break;
        default: break;
    }
    const int s = (int)(t.season * 4) & 3;
    const f32 w = r.f();
    return s == 0 ? (w < .6f ? IONIAN : LYDIAN)
                  : (s == 1 ? (w < .5f ? IONIAN : MIXO) : (s == 2 ? (w < .4f ? DORIAN : (w < .7f ? IONIAN : MIXO)) : (w < .5f ? AEOLIAN : IONIAN)));
}
}  // namespace

void Score::done(f32 tail) {
    std::stable_sort(n_.begin(), n_.end(), [](const Note& a, const Note& b) { return a.t < b.t; });
    f32 e = 0;
    for (const Note& q : n_) e = tmax(e, q.t + q.len);
    len_ = e + tail;
}
void Score::feed(Mixer& m, f32 ahead, f32 heat, f32 gain) {
    if (!on_) return;
    const i64 now = m.clock(), to = now + (i64)(ahead * RATE);
    while (next_ < n_.size()) {
        const Note& q = n_[next_];
        const i64 at = at_ + (i64)(q.t * RATE);
        if (at > to) return;
        next_++;
        if (at < now || (q.layer && heat < .45f)) continue;
        Play p;
        p.at = at;
        p.what = q.what;
        p.note = !q.clip;
        p.bus = Bus::Music;
        p.gain = q.vel * gain;
        p.pan = q.pan;
        p.pitch = q.clip ? q.pitch : hz(q.pitch);
        p.len = q.len;
        p.send = q.send;
        m.play(p);
    }
}
f32 Score::tune(int k) const {
    static constexpr i8 P[2][5] = {{0, 2, 4, 7, 9}, {0, 3, 5, 7, 10}};
    const int o = k >= 0 ? k / 5 : -((4 - k) / 5);
    return (f32)(key_ + o * 12 + P[minor_][k - o * 5]);
}
void Score::write(const Taste& t) {
    n_.clear();
    next_ = 0;
    on_ = false;
    switch (t.mood) {
        case Mood::Title: title(); break;
        case Mood::War: war(t); break;
        case Mood::Peril: peril(t); break;
        default: song(t); break;
    }
}

// ------------------------------------------------------------ 世界の曲
void Score::song(const Taste& t) {
    Rng r(t.seed * 2654435761ull + (u64)t.mood * 977 + 5);
    const Band b = bandOf(t, r);
    const Mode& mode = modeOf(t, r);
    const bool night = t.mood == Mood::Night, snow = t.mood == Mood::Snow, grand = t.mood == Mood::Grand,
               three = !grand && r.chance(t.race == 5 || t.race == 6 ? .5f : .28f), soft = night || snow;
    name_ = mode.name;
    const f32 bpm = night
        ? r.range(56, 66)
        : (snow ? r.range(60, 72) : (grand ? r.range(70, 82) : r.range(74, 94) + (t.era >= 7 && t.era <= 9 ? 4.f : 0.f))) * (three ? 1.12f : 1.f);
    static constexpr i8 KEY[7] = {60, 62, 64, 65, 67, 57, 59};
    Pen p{n_, r};
    p.spb = 60.f / bpm;
    p.mode = mode;
    p.key = KEY[r.below(7)];
    p.loose = soft ? .011f : .007f;
    key_ = p.key;
    minor_ = mode.minor;
    const int u = three ? 6 : 8;
    const f32 B = (f32)u * .5f;
    auto one = [&](const auto& v) -> const Row& { return v.begin()[r.below((u32)v.size())]; };
    const Row pa = one(mode.a), pb = one(mode.b);
    const std::vector<Mn> ma = melody(pa, u, mode.minor, r, r.chance(.5f) ? 4 : 2, false), mb = melody(pb, u, mode.minor, r, 6, true);
    enum K : u8 { INTRO, A, B2, OUTRO };
    struct Sec {
        K k;
        int bars;
        f32 mel, arp, pad, bass, drum, two;
    };
    std::vector<Sec> form;
    const f32 dr = b.drums ? 1.f : 0.f;
    if (soft)
        form = {{INTRO, 4, 0, .8f, .5f, 0, 0, 0}, {A, 8, .9f, .8f, .8f, .3f, 0, 0}, {B2, 8, .85f, .7f, 1, .5f, 0, .5f},
            {A, 8, 1, .9f, 1, .5f, 0, .5f}, {OUTRO, 4, 0, .7f, .8f, .2f, 0, 0}};
    else
        form = {{INTRO, 4, 0, .9f, .4f, 0, dr * .4f, 0}, {A, 8, 1, .9f, .5f, .8f, dr * .6f, 0}, {A, 8, 1, .9f, .9f, 1, dr, .55f},
            {B2, 8, .95f, .8f, 1.1f, 1, dr * .8f, .5f}, {A, 8, 1.05f, 1, 1.1f, 1, dr, .7f}, {OUTRO, 4, 0, .8f, .9f, .5f, 0, 0}};
    if (grand) form.insert(form.begin() + 4, Sec{B2, 8, 1.05f, 1, 1.2f, 1.1f, dr, .8f});
    int bars = 0;
    for (const Sec& s : form) bars += s.bars;
    p.end = (f32)bars * B;
    static constexpr i8 P8[7][8] = {{0, 1, 2, 3, 4, 3, 2, 1}, {0, 2, 1, 3, 2, 4, 3, 2}, {0, -1, 2, 3, -1, 4, 3, -1}, {0, 1, 3, 4, 5, 4, 3, 1},
        {0, -1, 3, -1, 2, -1, 4, -1}, {0, 3, 2, 4, 3, 5, 4, 3}, {0, -1, 1, 2, 3, -1, 2, 1}},
                        P6[4][8] = {{0, 1, 2, 3, 2, 1}, {0, 2, 3, 4, 3, 2}, {0, -1, 2, 3, 4, 3}, {0, 1, 3, 2, 4, 3}};
    const int pat = three ? (int)r.below(4) : (soft && r.chance(.6f) ? 2 + 2 * (int)r.below(2) : (int)r.below(7)),
              pat2 = three ? (int)r.below(4) : (int)r.below(7);
    const bool ninth = t.era >= 7 && r.chance(.6f);
    const f32 side = r.chance(.5f) ? .32f : -.32f;
    auto mean = [&](const std::vector<Mn>& v) {
        f32 a = 0, w = 0;
        for (const Mn& m : v) {
            a += p.pitch(m.deg) * (f32)m.len;
            w += (f32)m.len;
        }
        return a / tmax(w, 1.f);
    };
    const f32 heart[2] = {mean(ma), mean(mb)};
    auto shift = [&](Tool q, int part = 0) {
        f32 c = heart[part];
        int o = 0;
        while (c + (f32)o < middle(q) - 6) o += 12;
        while (c + (f32)o > middle(q) + 6) o -= 12;
        return (f32)o;
    };
    f32 v0[3] = {60, 64, 67};
    f32 at = 0;
    for (size_t si = 0; si < form.size(); si++) {
        const Sec& s = form[si];
        const Row& pr = s.k == B2 ? pb : pa;
        const std::vector<Mn>& mel = s.k == B2 ? mb : ma;
        const bool last = s.k == OUTRO, lead2 = s.k == B2 && s.two > 0 && r.chance(.5f);
        const f32 grow = soft ? .8f : 1.f;
        for (int bar = 0; bar < s.bars; bar++) {
            const f32 b0 = at + (f32)bar * B;
            const bool fin = last && bar == s.bars - 1;
            const int c = last ? (bar == 0 ? pr[6] : (bar == 1 ? pr[7] : 0)) : pr[(size_t)(bar % 8)];
            const bool dom = mode.minor && c == 4 && !fin && &mode == &AEOLIAN;  // 短い調の 5 の和音は、少し明るくして次へ引っぱる
            auto tone = [&](int d) { return p.pitch(d) + (dom && ((d % 7) + 7) % 7 == 6 ? 1.f : 0.f); };
            const f32 rootLow = (f32)fold(tone(c), 43);
            const f32 base = rootLow - tone(c);
            const int v[7] = {c, c + 4, c + 7, c + (ninth ? 8 : 9), c + 11, c + 14, c + 16};
            // 伴奏
            if (fin) {
                for (int i = 0; i < 6; i++) p.put(b.arp, b0 + (f32)i * .12f, B, tone(v[i]) + base, .30f * s.arp, side, .8f);
                p.put(b.mel, b0 + .7f, B, p.pitch(7) + shift(b.mel) - (b.mel == Horn || b.mel == Strings || b.mel == Choir ? 12.f : 0.f), .22f,
                    -side * .5f, .9f);
            } else {
                const auto& P = three ? P6[s.k == B2 ? pat2 % 4 : pat % 4] : P8[s.k == B2 ? pat2 : pat];
                for (int i = 0; i < u; i++)
                    if (P[i] >= 0) {
                        const f32 ac = i == 0 ? 1.f : (i % 2 ? .66f : .80f);
                        p.put(b.arp, b0 + (f32)i * .5f, b.arp == Synth ? .32f : 1.4f,
                            tone(v[P[i]]) + base + (b.arp == Musicbox || b.arp == Glass ? 24.f : (b.arp == Kalimba || b.arp == Marimba ? 12.f : 0.f)),
                            .34f * ac * s.arp * grow, side, .55f);
                    }
            }
            // 広がり。前の和音から、いちばん近い形へ動く
            if (s.pad > 0) {
                f32 best[3] = {60, 64, 67}, cost = 1e9f;
                for (int inv = 0; inv < 3; inv++)
                    for (int o = -24; o <= 24; o += 12) {
                        f32 q[3];
                        for (int i = 0; i < 3; i++) q[i] = tone(c + (inv + i) % 3 * 2 + (inv + i) / 3 * 7) + (f32)o;
                        f32 k = 0;
                        for (int i = 0; i < 3; i++) k += std::fabs(q[i] - v0[i]);
                        if (q[0] < 52 || q[2] > 77) k += 30;
                        if (k < cost) {
                            cost = k;
                            std::copy(q, q + 3, best);
                        }
                    }
                for (int i = 0; i < 3; i++) {
                    v0[i] = best[i];
                    p.put(b.pad, b0, B * (fin ? 1.2f : 1.0f), best[i], .30f * s.pad * grow, (f32)(i - 1) * .5f, .7f);
                }
            }
            if (s.bass > 0) {
                const f32 lo = (f32)fold(tone(c), b.bass == Lute ? 43.f : 36.f);
                p.put(b.bass, b0, fin ? B : (three ? 2.4f : 1.8f), lo, .40f * s.bass * grow, 0, .2f);
                if (!fin && !soft) {
                    if (three)
                        p.put(b.bass, b0 + 2, .9f, (f32)fold(tone(c + 4), lo), .24f * s.bass, 0, .2f);
                    else {
                        p.put(b.bass, b0 + 2, 1.4f, bar % 2 ? (f32)fold(tone(c + 4), lo) : lo, .31f * s.bass, 0, .2f);
                        if (bar % 4 == 3)
                            p.put(b.bass, b0 + 3.5f, .5f, tone(pr[(size_t)((bar + 1) % 8)]) > tone(c) ? lo + 2 : lo - 2, .24f * s.bass, 0, .2f);
                    }
                }
            }
            // 太鼓。静かに
            if (s.drum > 0) {
                const f32 g = .30f * s.drum;
                const bool fill = bar % 8 == 7;
                auto h = [&](S k, f32 q, f32 a, f32 pan = 0, f32 rate = 1) {
                    if (q < B) p.hit(k, b0 + q, a * g, pan, rate);
                };
                switch (b.drums) {
                    case 1:
                        h(S::FrameLow, 0, 1);
                        if (!three) {
                            h(S::FrameLow, 2.5f, .7f);
                            h(S::FrameHigh, 1, .45f, .2f);
                            h(S::FrameHigh, 3, .5f, .2f);
                        } else
                            h(S::FrameHigh, 2, .5f, .2f);
                        for (int i = 1; i < u; i += 2) h(S::Shaker, (f32)i * .5f, .40f, -.4f);
                        if (bar & 1) h(S::Wood, B - .5f, .35f, .45f, .8f);
                        if (fill)
                            for (int i = 0; i < 4; i++) h(S::FrameHigh, B - 1 + (f32)i * .25f, .35f + .1f * (f32)i, .2f);
                        break;
                    case 2:
                        h(S::FrameLow, 0, .8f, 0, 1.1f);
                        h(S::FrameHigh, three ? 1.f : 1.5f, .35f, .2f);
                        h(S::FrameHigh, three ? 2.f : 3.f, .45f, .2f);
                        for (int i = 1; i < u; i += 2) h(S::Shaker, (f32)i * .5f, .28f, -.4f, 1.1f);
                        break;
                    case 3:
                        h(S::FrameLow, 0, .55f, 0, .9f);
                        h(S::Shaker, 1, .25f, -.3f);
                        h(S::Shaker, three ? 2.f : 3.f, .3f, -.3f);
                        break;
                    case 4:
                        h(S::Kick, 0, .75f);
                        if (!three) {
                            h(S::Kick, 2.5f, .5f);
                            h(S::Rim, 1, .5f, .15f);
                            h(S::Rim, 3, .55f, .15f);
                        } else
                            h(S::Rim, 2, .45f, .15f);
                        for (int i = 0; i < u; i++) h(S::Hat, (f32)i * .5f + (i & 1 ? .04f : 0.f), i & 1 ? .30f : .45f, -.25f);
                        break;
                    default:
                        h(S::Kick, 0, .7f);
                        if (!three) h(S::Kick, 2, .45f);
                        for (int i = 1; i < u; i += 2) h(S::Hat, (f32)i * .5f, .38f, -.25f, 1.1f);
                        if (bar & 1) h(S::Rim, B - 1.25f, .35f, .3f, 1.3f);
                        break;
                }
            }
        }
        // 節
        if (s.mel > 0) {
            const Tool q = lead2 ? b.mel2 : b.mel;
            const f32 sh = shift(q, s.k == B2);
            const bool plucked =
                q == Harp || q == Lute || q == Koto || q == Kalimba || q == Musicbox || q == Marimba || q == Glass || q == Piano || q == EPiano;
            for (const Mn& m : mel) {
                const f32 u0 = (f32)(m.at % (u * 2)) / (f32)(u * 2), arch = .84f + .18f * std::sin(PI * (.15f + .7f * u0));
                const int c = pr[(size_t)(m.at / u % 8)];
                const f32 b0 = at + (f32)m.at * .5f, L = (f32)m.len * .5f;
                if (soft && m.len <= 1 && r.chance(.5f)) continue;
                p.put(q, b0, L * (plucked ? 1.2f : .94f), p.pitch(m.deg) + sh, .52f * s.mel * arch * (soft ? .84f : 1.f), -side * .35f, .62f);
                if (s.two > 0 && s.k == A && m.len >= 2) {
                    const int d2 = nearTone(m.deg - 2, c, -1);
                    p.put(b.mel2, b0, L * .94f, p.pitch(d2) + sh, .24f * s.two, side * .7f, .7f);
                }
            }
            if (s.two > 0 && s.k == B2)
                for (int bar = 0; bar < s.bars; bar++) {
                    const int c = pr[(size_t)(bar % 8)], d = nearTone(4 + (bar % 2 ? 1 : -1), c, 1);
                    p.put(lead2 ? b.mel : b.mel2, at + (f32)bar * B, B * .96f, p.pitch(d) + shift(lead2 ? b.mel : b.mel2), .22f * s.two, side * .7f,
                        .8f);
                }
        }
        if (si + 1 < form.size() && form[si + 1].k != OUTRO && s.k != INTRO && !soft && b.drums)
            p.hit(S::Swell, at + (f32)s.bars * B - 2.f / p.spb, .16f * tmax(.5f, s.drum), .2f, 1, 0, .3f);
        at += (f32)s.bars * B;
    }
    done(3.5f);
}

// ------------------------------------------------------------ いくさ
void Score::war(const Taste& t) {
    Rng r(t.seed * 40503u + 71);
    const Mode& mode = r.chance(.5f) ? AEOLIAN : (r.chance(.5f) ? PHRYG : DORIAN);
    name_ = "いくさの";
    Pen p{n_, r};
    p.spb = 60.f / r.range(112, 128);
    p.mode = mode;
    static constexpr i8 KEY[4] = {57, 60, 62, 55};
    p.key = KEY[r.below(4)];
    p.loose = .005f;
    key_ = p.key;
    minor_ = true;
    const f32 B = 4;
    auto one = [&](const auto& v) -> const Row& { return v.begin()[r.below((u32)v.size())]; };
    const Row pa = one(mode.a), pb = one(mode.b);
    const std::vector<Mn> ma = melody(pa, 8, true, r, 4, false), mb = melody(pb, 8, true, r, 6, true);
    const bool old = t.era <= 6;
    const Tool lead = r.chance(.6f) ? Horn : Strings, second = lead == Horn ? Strings : Horn, run = old ? Strings : Synth;
    f32 v0[3] = {57, 60, 64};
    static constexpr i8 RUN[3][8] = {{0, 0, 1, 0, 2, 0, 1, 0}, {0, 1, 2, 1, 0, 1, 2, 1}, {0, 0, 0, 1, 0, 0, 2, 1}};
    const auto& R = RUN[r.below(3)];
    struct Sec {
        int k, bars;
        f32 mel, pow;
    };
    const Sec form[] = {{0, 4, 0, .6f}, {0, 8, 1, .8f}, {0, 8, 1.05f, 1}, {1, 8, 1.05f, 1}, {0, 8, 1.1f, 1.1f}};
    p.end = 1e9f;
    f32 at = 0;
    for (const Sec& s : form) {
        const Row& pr = s.k ? pb : pa;
        for (int bar = 0; bar < s.bars; bar++) {
            const f32 b0 = at + (f32)bar * B;
            const int c = pr[(size_t)(bar % 8)];
            const bool dom = &mode == &AEOLIAN && c == 4;
            auto tone = [&](int d) { return p.pitch(d) + (dom && ((d % 7) + 7) % 7 == 6 ? 1.f : 0.f); };
            const f32 lo = (f32)fold(tone(c), 41);
            const f32 q[3] = {lo, (f32)fold(tone(c + 4), lo), lo + 12};
            for (int i = 0; i < 8; i++)
                p.put(run, b0 + (f32)i * .5f, .26f, q[R[i]] + (old ? 0.f : 12.f), (i % 4 == 0 ? .50f : .34f) * s.pow, i & 1 ? .25f : -.25f, .3f);
            p.put(Bass, b0, 1.6f, lo - (lo > 47 ? 12.f : 0.f), .5f * s.pow, 0, .15f);
            p.put(Bass, b0 + 2, 1.4f, lo - (lo > 47 ? 12.f : 0.f), .42f * s.pow, 0, .15f);
            if (s.mel > 0) {
                f32 best[3] = {57, 60, 64}, cost = 1e9f;
                for (int inv = 0; inv < 3; inv++)
                    for (int o = -24; o <= 24; o += 12) {
                        f32 w[3];
                        for (int i = 0; i < 3; i++) w[i] = tone(c + (inv + i) % 3 * 2 + (inv + i) / 3 * 7) + (f32)o;
                        f32 k = 0;
                        for (int i = 0; i < 3; i++) k += std::fabs(w[i] - v0[i]);
                        if (w[0] < 52 || w[2] > 76) k += 30;
                        if (k < cost) {
                            cost = k;
                            std::copy(w, w + 3, best);
                        }
                    }
                for (int i = 0; i < 3; i++) {
                    v0[i] = best[i];
                    p.put(Choir, b0, B, best[i], .24f * s.pow, (f32)(i - 1) * .55f, .8f);
                }
            }
            const f32 g = .42f * s.pow;
            for (f32 x : {0.f, 1.5f, 3.f}) p.hit(S::Taiko, b0 + x, g * (x == 0 ? 1.f : .7f));
            p.hit(S::FrameHigh, b0 + 1, g * .5f, .25f);
            p.hit(S::FrameHigh, b0 + 3, g * .6f, .25f);
            for (int i = 0; i < 8; i++) p.hit(S::FrameHigh, b0 + (f32)i * .5f + .25f, g * .28f, -.3f, 1.25f, 1);
            for (f32 x : {.75f, 2.25f, 2.75f}) p.hit(S::Taiko, b0 + x, g * .5f, 0, 1.3f, 1);
            if (bar % 4 == 3)
                for (int i = 0; i < 6; i++) p.hit(S::Taiko, b0 + 2.5f + (f32)i * .25f, g * (.4f + .09f * (f32)i), 0, 1.15f);
        }
        auto up = [&](Tool q) {
            f32 o = 0;
            const f32 c = p.pitch(4);
            while (c + o < middle(q) - 6) o += 12;
            while (c + o > middle(q) + 6) o -= 12;
            return o;
        };
        if (s.mel > 0)
            for (const Mn& m : s.k ? mb : ma) {
                const f32 b0 = at + (f32)m.at * .5f, L = (f32)m.len * .5f;
                p.put(lead, b0, L * .95f, p.pitch(m.deg) + up(lead), .56f * s.mel, -.15f, .55f);
                if (s.pow >= 1 && m.len >= 2) p.put(second, b0, L * .95f, p.pitch(m.deg) + up(second), .30f * s.mel, .3f, .6f);
            }
        at += (f32)s.bars * B;
        p.hit(S::Swell, at - 2.f / p.spb, .22f, 0, 1, 0, .3f);
    }
    done(.05f);
}

// ------------------------------------------------------------ 大きな災い
void Score::peril(const Taste& t) {
    Rng r(t.seed * 8191 + 3);
    name_ = "災いの";
    Pen p{n_, r};
    p.mode = PHRYG;
    p.key = 57 - (int)r.below(4);
    p.spb = 60.f / 60;
    p.loose = .02f;
    key_ = p.key;
    minor_ = true;
    for (int bar = 0; bar < 16; bar++) {
        const f32 b0 = (f32)bar * 4;
        const int c = (bar / 2) % 4 == 3 ? 1 : 0;
        const f32 lo = (f32)fold(p.pitch(c), 33);
        p.put(Sub, b0, 4.1f, lo, .6f, 0, .2f);
        p.put(Strings, b0, 4.2f, lo + 12, .34f, -.4f, .6f);
        p.put(Strings, b0, 4.2f, lo + 19, .28f, .4f, .6f);
        if (bar >= 2) p.put(Choir, b0, 4.1f, (f32)fold(p.pitch(c + (bar & 1 ? 2 : 4)), 57), .30f, .1f, 1);
        p.hit(S::Taiko, b0, .40f, 0, .8f);
        p.hit(S::Taiko, b0 + 2.5f, .22f, 0, .8f);
        if (bar % 4 == 3) {
            p.hit(S::Taiko, b0 + 3, .3f, 0, .8f);
            p.hit(S::Taiko, b0 + 3.5f, .36f, 0, .8f);
        }
        if (bar >= 4)
            for (int i = 0; i < 8; i++) p.put(Strings, b0 + (f32)i * .5f, .22f, lo + 24 + (i % 4 == 3 ? 1.f : 0.f), .24f, .2f, .4f, 1);
        if (bar % 2) p.put(Glass, b0 + 1 + r.f(), 2, p.pitch(r.chance(.5f) ? 8 : 11) + 12, .18f, r.range(-.6f, .6f), 1);
        if (bar % 8 == 6) {
            p.put(Horn, b0, 3, p.pitch(0) - 12, .44f, 0, .8f);
            p.put(Horn, b0 + 4, 3.6f, p.pitch(1) - 12, .5f, 0, .8f);
        }
    }
    done(.05f);
}

// ------------------------------------------------------------ 題名の画面の曲「箱の中の朝」。ニ長調、4 拍子
void Score::title() {
    Rng r(2026);
    name_ = "箱の中の朝";
    key_ = 62;
    minor_ = false;
    Pen p{n_, r};
    p.mode = IONIAN;
    p.key = 62;
    p.spb = 60.f / 84;
    p.loose = .008f;
    struct T {
        u8 m, l;
    };  // m: 音の高さ (0 = 休み) / l: 8 分音符の数
    static constexpr T A1[] = {{66, 3}, {69, 1}, {74, 4}, {73, 2}, {71, 1}, {69, 3}, {64, 2}, {66, 3}, {71, 1}, {74, 2}, {78, 2}, {76, 2}, {73, 6},
        {74, 3}, {71, 1}, {67, 2}, {71, 2}, {69, 3}, {66, 1}, {62, 4}, {64, 2}, {66, 2}, {67, 2}, {71, 2}, {69, 6}, {0, 2}};
    static constexpr T A2[] = {{66, 3}, {69, 1}, {74, 4}, {73, 2}, {71, 1}, {69, 3}, {64, 2}, {66, 3}, {71, 1}, {74, 2}, {78, 2}, {76, 2}, {73, 6},
        {74, 2}, {76, 2}, {78, 2}, {79, 2}, {81, 3}, {78, 1}, {74, 4}, {76, 2}, {79, 1}, {78, 1}, {76, 2}, {73, 2}, {74, 8}};
    static constexpr T B1[] = {{74, 1}, {73, 1}, {71, 2}, {66, 4}, {67, 1}, {69, 1}, {71, 2}, {74, 4}, {69, 2}, {74, 2}, {78, 4}, {76, 6}, {73, 2},
        {74, 1}, {76, 1}, {78, 2}, {83, 4}, {81, 1}, {79, 1}, {78, 2}, {74, 4}, {76, 2}, {78, 2}, {79, 2}, {71, 2}, {69, 4}, {73, 2}, {76, 2}};
    struct C {
        u8 bass;
        u8 v[4];
    };
    static constexpr C HA[8] = {{50, {57, 62, 66, 69}}, {49, {57, 61, 64, 69}}, {47, {54, 59, 62, 69}}, {42, {57, 61, 66, 69}},
        {43, {55, 59, 62, 67}}, {42, {57, 62, 66, 69}}, {40, {55, 59, 62, 67}}, {45, {57, 61, 64, 69}}},
                       HB[8] = {{47, {54, 59, 62, 66}}, {43, {55, 59, 62, 67}}, {50, {57, 62, 66, 69}}, {45, {57, 61, 64, 69}},
                           {47, {54, 59, 62, 66}}, {43, {55, 59, 62, 67}}, {40, {55, 59, 64, 67}}, {45, {57, 62, 64, 69}}},
                       END = {50, {57, 62, 66, 69}}, SUB = {43, {55, 59, 62, 67}}, DOM = {45, {57, 62, 64, 69}};
    auto arp = [&](f32 b, const C& c, f32 g, Tool q) {
        static constexpr i8 P[8] = {-1, 0, 1, 2, 3, 2, 1, 0};
        p.put(q, b, 3.6f, c.bass, .42f * g, -.25f, .5f);
        for (int i = 1; i < 8; i++) p.put(q, b + (f32)i * .5f, 1.6f, c.v[P[i]], (.24f + (i == 4 ? .07f : 0.f)) * g, -.25f + .06f * (f32)i, .55f);
    };
    auto half = [&](f32 b, const C& c, const C& d, f32 g, Tool q) {
        static constexpr i8 P[8] = {-1, 0, 1, 2, -1, 0, 1, 2};
        for (int i = 0; i < 8; i++) {
            const C& e = i < 4 ? c : d;
            p.put(q, b + (f32)i * .5f, P[i] < 0 ? 1.9f : 1.3f, P[i] < 0 ? e.bass : e.v[P[i]], (P[i] < 0 ? .38f : .24f) * g, -.25f + .06f * (f32)i,
                .55f);
        }
    };  // 2 拍ずつ和音が変わる小節
    auto pad = [&](f32 b, const C& c, f32 g, Tool q) {
        for (int i = 0; i < 4; i++) p.put(q, b, 4.05f, c.v[i], .24f * g, (f32)i * .35f - .5f, .75f);
        p.put(Bass, b, 2.6f, c.bass - (c.bass >= 45 ? 12.f : 0.f), .40f * g, 0, .15f);
    };
    auto line = [&](f32 b, const auto& v, Tool q, f32 g, f32 up, f32 pan) {
        int t = 0;
        for (const T& n : v) {
            if (n.m)
                p.put(q, b + (f32)t * .5f, (f32)n.l * .5f * .95f, (f32)n.m + up,
                    g * (.86f + .14f * std::sin(PI * (.1f + .8f * (f32)(t % 16) / 16.f))), pan, .65f);
            t += n.l;
        }
    };
    p.end = 48 * 4;
    const C IN[4] = {END, SUB, END, DOM};
    f32 b = 0;
    for (int i = 0; i < 4; i++, b += 4) {
        arp(b, IN[i], .8f + .06f * (f32)i, Harp);
        if (i >= 2)
            for (int k = 0; k < 4; k++) p.put(Pad, b, 4.1f, IN[i].v[k], .16f, (f32)k * .3f - .45f, .8f);
    }
    line(b, A1, Flute, .50f, 0, .12f);
    for (int i = 0; i < 8; i++, b += 4) {
        arp(b, HA[i], .9f, Harp);
        if (i >= 4) pad(b, HA[i], .5f, Strings);
    }
    line(b, A2, Flute, .46f, 0, .15f);
    line(b, A2, Strings, .34f, 0, -.2f);
    for (int i = 0; i < 8; i++, b += 4) {
        if (i == 6) {
            half(b, HA[6], DOM, 1, Harp);
            for (int k = 0; k < 2; k++) {
                const C& e = k ? HA[7] : HA[6];
                for (int j = 0; j < 4; j++) p.put(Strings, b + (f32)k * 2, 2.05f, e.v[j], .20f, (f32)j * .35f - .5f, .75f);
                p.put(Bass, b + (f32)k * 2, 1.7f, e.bass - (e.bass >= 45 ? 12.f : 0.f), .34f, 0, .15f);
            }
        } else {
            arp(b, i == 7 ? END : HA[i], 1, Harp);
            pad(b, i == 7 ? END : HA[i], .85f, Strings);
        }
        for (int k = 0; k < 4; k++) p.hit(k % 2 ? S::Shaker : S::FrameLow, b + (f32)k, k ? .07f : .12f, k % 2 ? -.3f : 0.f);
    }
    p.hit(S::Swell, b - 2.8f, .10f, 0, 1, 0, .3f);
    line(b, B1, Horn, .46f, -12, -.1f);
    line(b, B1, Glass, .16f, 12, .35f);
    for (int i = 0; i < 8; i++, b += 4) {
        arp(b, HB[i], .85f, Piano);
        pad(b, HB[i], 1, Strings);
        p.hit(S::FrameLow, b, .14f);
        p.hit(S::FrameLow, b + 2.5f, .08f);
        p.hit(S::Shaker, b + 1, .07f, -.3f);
        p.hit(S::Shaker, b + 3, .07f, -.3f);
    }
    p.hit(S::Swell, b - 2.8f, .13f, 0, 1, 0, .3f);
    for (int rep = 0; rep < 2; rep++) {
        const auto& hy = HA;
        if (rep == 0) {
            line(b, A1, Strings, .46f, 0, -.15f);
            line(b, A1, Flute, .34f, 12, .2f);
        } else {
            line(b, A2, Strings, .48f, 0, -.15f);
            line(b, A2, Flute, .36f, 12, .2f);
            line(b, A2, Horn, .26f, -12, 0);
        }
        for (int i = 0; i < 8; i++, b += 4) {
            const C& c = rep && i == 7 ? END : hy[i];
            if (rep && i == 6) {
                half(b, HA[6], DOM, 1.05f, Harp);
                for (int k = 0; k < 2; k++) {
                    const C& e = k ? HA[7] : HA[6];
                    for (int j = 0; j < 4; j++) {
                        p.put(Strings, b + (f32)k * 2, 2.05f, e.v[j], .25f, (f32)j * .35f - .5f, .75f);
                        p.put(Choir, b + (f32)k * 2, 2.05f, e.v[j], .15f, (f32)j * .4f - .6f, .9f);
                    }
                    p.put(Bass, b + (f32)k * 2, 1.7f, e.bass - (e.bass >= 45 ? 12.f : 0.f), .42f, 0, .15f);
                }
            } else {
                arp(b, c, 1.05f, Harp);
                pad(b, c, 1.05f, Strings);
                for (int k = 0; k < 4; k++)
                    if (rep) p.put(Choir, b, 4.1f, c.v[k], .15f, (f32)k * .4f - .6f, .9f);
            }
            p.hit(S::FrameLow, b, .17f);
            p.hit(S::FrameLow, b + 2.5f, .10f);
            p.hit(S::FrameHigh, b + 1, .05f, .2f);
            p.hit(S::FrameHigh, b + 3, .06f, .2f);
            for (int k = 0; k < 4; k++) p.hit(S::Shaker, b + (f32)k + .5f, .055f, -.3f);
            if (i % 4 == 0) p.put(Glass, b, 4, 86, .16f, .4f, 1);
        }
    }
    const C OUT[4] = {SUB, END, SUB, END};
    for (int i = 0; i < 4; i++, b += 4) {
        if (i < 3)
            arp(b, OUT[i], .8f - .12f * (f32)i, Harp);
        else
            for (int k = 0; k < 5; k++) p.put(Harp, b + (f32)k * .14f, 5, k ? OUT[i].v[k - 1] : 38, .3f, -.2f, .8f);
        for (int k = 0; k < 4; k++) p.put(Pad, b, 4.2f, OUT[i].v[k], .20f, (f32)k * .3f - .45f, .8f);
    }
    static constexpr T Z[] = {{71, 3}, {74, 1}, {79, 4}, {78, 2}, {76, 2}, {74, 4}, {71, 2}, {67, 2}, {71, 2}, {73, 2}, {74, 8}};
    line(b - 16, Z, Musicbox, .26f, 12, .2f);
    done(5);
}

}  // namespace gb::audio
