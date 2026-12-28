#include "game/audio/sound.h"

#include <algorithm>

#include "engine/core/jobs.h"
#include "game/audio/clips.h"

namespace gb::audio {
using sim::Ev;
namespace {
constexpr S N_ = S::COUNT;   // 鳴らさない
constexpr f32 TRIM = 1.75f;  // 音楽ぜんたいの大きさ
struct Say {
    S c[3];
    f32 gain, gap, wob, send;
};  // どの音か (何通りか)・大きさ・続けて鳴らさない間 (秒)・高さのゆれ・響き
const Say SAY[(size_t)Ev::COUNT] = {
    /* Hit    */ {{S::Hit1, S::Hit2, S::Hit3}, .34f, .05f, .12f, .05f}, /* Smoke   */ {{N_, N_, N_}, 0, 0, 0, 0},
    /* Dust   */ {{S::Dust, S::Dust, S::Dust}, .12f, .12f, .12f, .02f}, /* Fire    */ {{S::Whoosh, S::Whoosh, S::Whoosh}, .34f, .13f, .14f, .08f},
    /* Spark  */ {{S::Spark, S::Clang1, S::Clang2}, .22f, .06f, .10f, .08f}, /* Boom  */ {{S::Boom1, S::Boom2, S::Boom1}, .78f, .06f, .10f, .22f},
    /* BigBoom*/ {{S::BigBoom, S::BigBoom, S::BigBoom}, 1.f, .25f, .05f, .30f},
    /* Splash */ {{S::Splash1, S::Splash2, S::Splash1}, .32f, .09f, .14f, .06f},
    /* Heal   */ {{S::Heal, S::Heal, S::Heal}, .32f, .20f, .03f, .25f}, /* Magic   */ {{S::Magic, S::Magic, S::Magic}, .30f, .14f, .06f, .25f},
    /* Curse  */ {{S::Curse, S::Curse, S::Curse}, .40f, .25f, .06f, .25f},
    /* Bolt   */ {{S::Thunder1, S::Thunder1, S::Thunder1}, .92f, .16f, .08f, .25f},
    /* Level  */ {{S::Level, S::Level, S::Level}, .48f, .45f, 0, .25f}, /* Build   */ {{S::Knock1, S::Knock2, S::Knock1}, .22f, .09f, .10f, .06f},
    /* Crumble*/ {{S::Crumble1, S::Crumble2, S::Crumble1}, .52f, .11f, .12f, .12f},
    /* Chop */ {{S::Chop1, S::Chop2, S::Chop1}, .18f, .08f, .10f, .08f},
    /* Mine   */ {{S::Mine1, S::Mine2, S::Mine1}, .15f, .08f, .10f, .08f}, /* Coin   */ {{S::Coin, S::Coin, S::Coin}, .11f, .20f, .08f, .05f},
    /* Heart  */ {{S::Heart, S::Heart, S::Heart}, .13f, .35f, .04f, .15f}, /* Note   */ {{N_, N_, N_}, .20f, .30f, 0, .4f},
    /* Zzz    */ {{N_, N_, N_}, 0, 0, 0, 0}, /* Pray    */ {{N_, N_, N_}, .13f, .9f, 0, .8f},
    /* Snow   */ {{S::Snow, S::Snow, S::Snow}, .14f, .25f, .12f, .15f}, /* Beam    */ {{S::Beam, S::Beam, S::Beam}, .55f, .16f, .10f, .15f},
    /* Ring   */ {{S::Ring, S::Ring, S::Ring}, .32f, .22f, .06f, .2f}, /* Birth   */ {{S::Birth, S::Birth, S::Birth}, .11f, .50f, .05f, .2f},
    /* Death  */ {{S::Death, S::Death, S::Death}, .11f, .45f, .06f, .25f}, /* Shot   */ {{S::Gun1, S::Gun2, S::Gun1}, .34f, .06f, .10f, .14f},
    /* Cheer  */ {{S::Cheer, S::Cheer, S::Cheer}, .30f, .6f, .08f, .15f},
    /* Harvest */ {{S::Harvest, S::Harvest, S::Harvest}, .12f, .12f, .12f, .04f},
    /* Rocket */ {{S::Rocket, S::Rocket, S::Rocket}, .95f, 1.f, .03f, .25f}, /* Warp */ {{S::Warp, S::Warp, S::Warp}, .55f, .35f, .05f, .25f},
    /* Firework*/ {{S::Firework1, S::Firework2, S::Firework1}, .46f, .13f, .12f, .3f}};
struct Part {
    S c;
    f32 gain, wob;
};
const Part UI[(size_t)Snd::COUNT] = {{S::Tap, .30f, .04f}, {S::Open, .30f, 0}, {S::Close, .26f, 0}, {S::Pick, .32f, .02f}, {S::Deny, .34f, 0},
    {S::Dab, .22f, .14f}, {S::Notice, .34f, 0}, {S::Big, .55f, 0}, {S::Save, .32f, 0}, {S::Tick, .22f, .03f}};
struct Voice {
    S c;
    f32 rate, gain;
};  // 生き物の声: 元の音・高さ・大きさ。並びは art::Beast と同じ
const Voice VOICE[] = {{N_, 1, 0}, {S::Squeak, .6f, .3f}, {S::Pig, .75f, .6f}, {S::Sheep, 1, .7f}, {S::Cow, 1, .8f}, {S::Hen, 1, .7f},
    {S::Horse, 1, .7f}, {S::Sheep, 1.2f, .7f}, {S::Elephant, 1, 1}, {S::Squeak, .8f, .35f}, {S::Cow, 1.3f, .5f}, {S::Sheep, .72f, .4f},
    {S::Pig, 1, .7f}, {N_, 1, 0}, {S::Horse, 1.3f, .5f}, {S::Pig, .55f, .8f}, {S::Wolf, 1, .8f}, {S::Dog, 1.45f, .5f}, {S::Roar, 1.1f, .7f},
    {S::Roar, 1, .9f}, {S::Roar, .75f, .4f}, {S::Shaker, .6f, .3f}, {S::Roar, 1.15f, .8f}, {S::Monkey, .7f, .6f}, {S::Cat, 1, .6f}, {S::Dog, 1, .8f},
    {S::Frog, 1, .7f}, {N_, 1, 0}, {N_, 1, 0}, {S::Gull, .62f, .5f}, {S::Dog, .62f, .6f}, {S::Gull, 1.35f, .5f}, {S::Crow, 1, .8f}, {N_, 1, 0},
    {S::Bee, 1, .5f}, {S::Crow, 1.5f, .5f}, {S::Monkey, 1, .7f}, {S::Owl, 1, .8f}, {S::Bird4, .8f, .8f}, {N_, 1, 0}, {N_, 1, 0}, {S::Whale, 1, .9f},
    {S::Squeak, 1.4f, .4f}, {N_, 1, 0}, {N_, 1, 0}, {S::Slime, 1, .7f}, {S::Wood, 1.3f, .4f}, {S::Roar, .8f, .4f}, {S::Ghost, 1, .7f},
    {S::Monkey, 1.3f, .5f}, {S::Stomp, .9f, .6f}, {S::Stomp, 1, .6f}, {S::Shaker, .8f, .3f}, {S::Roar, .6f, .6f}, {S::Chop2, .5f, .5f},
    {S::Snow, 1, .5f}, {S::Curse, 1.1f, .4f}, {S::Heal, .8f, .5f}, {S::Warp, 1.3f, .3f}, {S::Squeak, .5f, .5f}, {S::Stomp, 1.1f, .6f},
    {S::Horse, 1.2f, .7f}, {S::Gull, .7f, .8f}, {S::Horse, .8f, .8f}, {S::Roar, .62f, 1.3f}, {S::Whale, .6f, 1.2f}, {S::Gull, .55f, 1.2f},
    {S::Stomp, .62f, 1.4f}, {S::Roar, .7f, 1.3f}};
f32 bell(f32 x, f32 a, f32 b, f32 c, f32 d) { return smoothstep(a, b, x) * (1 - smoothstep(c, d, x)); }  // a..b で現れ、c..d で消える
}  // namespace

Sound::~Sound() {
    if (bake_.joinable()) bake_.join();
}
void Sound::init(int cores) {
    if (bake_.joinable()) return;
    bake_ = std::thread([this, cores] {
        auto b = std::make_shared<std::vector<Clip>>((size_t)S::COUNT);
        JobSystem js(clamp(cores - 4, 0, 3), "gbox-bake");
        js.parallelFor((int)S::COUNT, 1, [&](int a, int e, int) {
            for (int i = a; i < e; i++) (*b)[(size_t)i] = std::move(bakeClips(i, (int)S::COUNT)[(size_t)i]);
        });
        mix.bank(b);
        ready_ = true;
    });
}
void Sound::shot(S k, f32 gain, f32 pan, f32 rate, f32 send, f32 cut) {
    if (k >= S::COUNT || gain < .004f) return;
    Play p;
    p.what = (u16)k;
    p.gain = gain;
    p.pan = pan;
    p.pitch = rate;
    p.send = send;
    p.cut = cut;
    mix.play(p);
}
void Sound::tune(Tool t, f32 midi, f32 len, f32 gain, f32 pan, f32 send) {
    Play p;
    p.note = true;
    p.what = (u16)t;
    p.pitch = hz(midi);
    p.len = len;
    p.gain = gain;
    p.pan = pan;
    p.send = send;
    mix.play(p);
}

void Sound::frame(const Ear& e, std::span<const Snd> ui, std::span<const Heard> ev) {
    t_ += (f64)e.dt;
    auto curve = [](f32 v) { return std::pow(sat(v), 1.3f); };
    mix.volume(Bus::Sfx, curve(e.master) * curve(e.sfx));
    mix.volume(Bus::Music, curve(e.master) * curve(e.music));
    int n = 0;
    for (Snd s : ui)
        if (s < Snd::COUNT && n++ < 4) {
            const Part& q = UI[(size_t)s];
            shot(q.c, q.gain, 0, 1 + q.wob * r_.range(-1, 1), .06f);
        }
    if (e.world) events(e, ev);
    air(e);
    if (e.world && !e.paused) life(e);
    songs(e);
    play_ = e.play;
    world_ = e.world;
}

// ------------------------------------------------------------ 世界の出来事
void Sound::events(const Ear& e, std::span<const Heard> ev) {
    if (ev.empty()) return;
    const f32 k = e.play ? 1.f : .45f;
    std::vector<std::pair<f32, const Heard*>> v;
    v.reserve(ev.size());
    for (const Heard& h : ev) {
        const Say& s = SAY[(size_t)h.ev.kind];
        if (s.gain <= 0 || h.gain < .03f) continue;
        v.push_back({s.gain * h.gain * (.65f + .35f * tmin(h.ev.p, 2.4f)), &h});
    }
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
    int n = 0;
    for (auto& [g, h] : v) {  // 大きい音から順に。同じ種類が重なりすぎたら、間引く
        const Say& s = SAY[(size_t)h->ev.kind];
        f64& last = last_[(size_t)h->ev.kind];
        if (t_ - last < (f64)s.gap) continue;
        if (++n > 7) break;
        last = t_;
        const f32 far = sat(1 - h->gain), rate = 1 + s.wob * r_.range(-1, 1), cut = lerp(1.f, .34f, far * far);
        const f32 big = h->ev.p;
        const int i = (int)r_.below(3);
        switch (h->ev.kind) {
            case Ev::Note:
                tune(i ? Tool::Lute : Tool::Flute, score_.tune((int)r_.below(7)) + (i ? 0.f : 12.f), i ? .8f : .45f, g * k, h->pan, .5f);
                break;
            case Ev::Pray: tune(i ? Tool::Temple : Tool::Choir, score_.tune((int)r_.below(3) * 2) + (i ? 0.f : 0.f), 1.4f, g * k, h->pan, .9f); break;
            case Ev::Shot:
                if (big > 1.2f)
                    shot(S::Cannon, g * 1.5f * k, h->pan, rate, .22f, cut);
                else
                    shot(s.c[i], g * k, h->pan, rate, s.send, cut);
                break;
            case Ev::Boom: shot(s.c[big > 1.3f ? 1 : 0], tmin(1.f, g) * k, h->pan * .8f, rate * (1.12f - .10f * tmin(big, 2.5f)), s.send, cut); break;
            case Ev::BigBoom:
                shot(S::BigBoom, tmin(1.1f, g) * k, h->pan * .5f, rate * (1.08f - .05f * tmin(big, 4.f)), s.send, lerp(1.f, .4f, far));
                break;
            case Ev::Bolt: shot(h->gain > .55f ? S::Thunder1 : S::Thunder2, g * k, h->pan * .7f, rate, s.send, 1); break;
            case Ev::Crumble: shot(s.c[big > 1.2f ? 1 : 0], g * k, h->pan, rate, s.send, cut); break;
            default: shot(s.c[i], g * k, h->pan, rate, s.send, cut); break;
        }
    }
}

// ------------------------------------------------------------ ずっと鳴っている音
void Sound::air(const Ear& e) {
    const f32 k = !e.world ? 0.f : (e.play ? 1.f : .6f) * (e.paused ? .7f : 1.f), hi = 1 - e.near, ne = e.near, era = (f32)e.era,
              T = e.town * (.25f + .75f * ne), dayK = .30f + .70f * e.day, white = smoothstep(.55f, .7f, e.cold),
              warm = 1 - smoothstep(.30f, .52f, e.cold);
    const f32 insects = e.season < .2f ? .5f : (e.season < .72f ? 1.f : .25f);
    f32 g[LOOPS]{};
    auto at = [&](S s) -> f32& { return g[(int)s - (int)S::LWind]; };
    at(S::LWind) = .05f + .11f * hi + .20f * e.storm + .09f * e.cold + .05f * e.sand;
    at(S::LLeaves) = e.tree * .20f * ne * (1 - .5f * e.snow);
    at(S::LSea) = e.shore * .30f * (.30f + .70f * ne) + .08f * e.water * hi + .6f * e.wave;
    at(S::LRiver) = ne * sat(e.water * 14) * sat(1 - e.water * 4.2f) * .20f * (1 - .7f * white);
    at(S::LRain) = e.rain * (1 - white) * .40f;
    at(S::LStorm) = tmax(e.storm * .40f, e.whirl * .6f);
    at(S::LNight) = e.night * warm * sat(.35f + e.tree) * .55f * ne * (1 - sat(e.rain * 1.5f)) * insects;
    at(S::LFire) = e.fire * .55f;
    at(S::LLava) = e.lava * .45f * (.3f + .7f * ne) + e.quake * .7f;
    at(S::LTown) = T * e.crowd * dayK * .30f * (era < 2 ? .5f : (era >= 11 ? .6f : 1.f));
    at(S::LMachine) = T * .085f * bell(era, 5.4f, 6.2f, 9.4f, 11);
    at(S::LTraffic) = T * dayK * .32f * bell(era, 6.3f, 7.8f, 8.3f, 11);
    at(S::LFuture) = T * .13f * smoothstep(8.4f, 9.6f, era);
    at(S::LSpace) = hi * .07f * smoothstep(10, 12, (f32)e.top) + e.doom * .10f;
    for (int i = 0; i < LOOPS; i++) mix.loop(i, (int)S::LWind + i, g[i] * k, i == 0 ? .92f + .16f * e.storm : 1.f, i == 9 ? .45f + .55f * ne : 1.f);
}

// ------------------------------------------------------------ ときどき鳴る音
void Sound::life(const Ear& e) {
    const f32 k = e.play ? 1.f : .5f, dry = 1 - sat(e.rain * 1.4f), warm = 1 - smoothstep(.42f, .62f, e.cold);
    auto turn = [&](int i, f32 lo, f32 hi) {
        if ((wait_[i] -= e.dt) > 0) return false;
        wait_[i] = r_.range(lo, hi);
        return true;
    };
    auto pan = [&] { return r_.range(-.85f, .85f); };
    if (turn(0, .5f, 3.4f))
        if (const f32 q = e.tree * e.near * e.day * dry * warm; r_.f() < q * 1.6f)
            shot((S)((int)S::Bird1 + (int)r_.below(5)), r_.range(.10f, .26f) * k * tmin(1.f, .5f + q), pan(), r_.range(.86f, 1.18f), .30f,
                r_.range(.5f, 1.f));
    if (turn(1, 6, 17))
        if (e.night > .5f && r_.f() < e.tree * e.near * dry)
            shot(r_.chance(.75f) || e.town > .3f ? S::Owl : S::Wolf, .20f * k, pan(), r_.range(.9f, 1.08f), .4f, .6f);
    if (turn(2, 2.5f, 8))
        if (r_.f() < e.shore * e.near * e.day * (1 - e.storm)) shot(S::Gull, .16f * k, pan(), r_.range(.88f, 1.15f), .3f, .7f);
    if (turn(3, 5, 14))
        if (r_.f() < e.storm * 1.2f) shot(S::Thunder2, r_.range(.25f, .55f) * k, pan() * .7f, r_.range(.8f, 1.1f), .3f, .55f);
    const f32 T = e.town * e.near;
    const int era = e.era;  // 街の音は、文明レベルで変わる
    if (turn(4, .35f, 2.2f))
        if (e.day > .35f && r_.f() < T * bell((f32)era, 1.5f, 3, 6.4f, 7.6f)) {
            const f32 p = pan(), rt = r_.range(.9f, 1.1f), g = r_.range(.07f, .16f) * k;
            shot(S::Anvil, g, p, rt, .3f, .6f);
            if (r_.chance(.6f)) {
                Play q;
                q.what = (u16)S::Anvil;
                q.at = mix.clock() + (i64)(RATE * .34f);
                q.gain = g * .8f;
                q.pan = p;
                q.pitch = rt;
                q.send = .3f;
                q.cut = .6f;
                mix.play(q);
            }
        }
    if (turn(5, 9, 26))
        if (r_.f() < T * e.day * bell((f32)era, 5.6f, 6.2f, 7, 8)) shot(S::Whistle, .15f * k, pan(), r_.range(.92f, 1.06f), .4f, .5f);
    if (turn(6, 5, 18))
        if (r_.f() < T * bell((f32)era, 6.5f, 7.2f, 8.4f, 9.4f)) shot(S::Horn, .08f * k, pan(), r_.range(.85f, 1.12f), .3f, .5f);
    if (turn(7, 16, 40))
        if (r_.f() < T * smoothstep(7.4f, 8.4f, (f32)era)) shot(S::Chime, .10f * k, pan(), era >= 11 ? 1.26f : 1.f, .4f, .8f);
    if (day0_ < .5f && e.day >= .5f && T > .2f && era >= 3 && era <= 8 && t_ - wait_[8] > 40) {
        wait_[8] = (f32)t_;
        shot(S::Bell, .20f * T * k, pan() * .5f, 1, .4f, .7f);
    }
    day0_ = e.day;  // 朝の鐘
    if (!e.calls.empty() && turn(9, .7f, 2.8f)) {
        const Call& c = e.calls[r_.below((u32)e.calls.size())];
        if (c.kind < std::size(VOICE)) {
            const Voice& v = VOICE[c.kind];
            if (r_.f() < .35f + c.gain * .6f || c.rage)
                shot(v.c, v.gain * c.gain * .42f * k, c.pan, v.rate * r_.range(.92f, 1.08f), .14f, lerp(.4f, 1.f, c.gain));
        }
    }
}

// ------------------------------------------------------------ 音楽
void Sound::songs(const Ear& e) {
    heat_ += (e.battle - heat_) * (1 - std::exp(-e.dt * (e.battle > heat_ ? .55f : .13f)));
    calm_ = heat_ < .14f ? calm_ + e.dt : 0;
    doomT_ = e.doom > .5f ? tmin(9.f, doomT_ + e.dt) : tmax(0.f, doomT_ - e.dt * .8f);
    in_ += e.dt;
    auto end = [&](f32 fade, f32 rest) {
        if (score_.on()) {
            mix.hush(fade);
            score_.stop();
        }
        rest_ = rest;
    };
    if (!music_ || e.music <= .001f || e.master <= .001f) {
        if (score_.on()) end(.6f, 1.5f);
        return;
    }
    if (play_ != e.play) {
        end(e.play ? 2.2f : 1.4f, e.play ? 6.f : 2.f);
        in_ = 0;
    }  // 題名と世界の行き来
    const bool war = e.play && heat_ > .5f, doom = e.play && doomT_ > 5;
    if (score_.on()) {
        const bool usual = mood_ != Mood::War && mood_ != Mood::Peril && mood_ != Mood::Title;
        if (mood_ == Mood::War && calm_ > 9)
            end(5, 14);
        else if (mood_ == Mood::Peril && doomT_ <= 0)
            end(5, 12);
        else if (usual && (war || doom))
            end(1.8f, 2);
        else if (mood_ == Mood::Peril && war)
            end(1.8f, 2);
        else if (score_.over(mix.clock())) {
            score_.stop();
            rest_ = mood_ == Mood::Title ? 8.f : (mood_ == Mood::War || mood_ == Mood::Peril ? .05f : r_.range(22, 55));
        }
    } else {
        if ((war || doom) && rest_ > 2) rest_ = 2;
        if (!ready_ || (rest_ -= e.dt) > 0) return;
        Taste t;
        t.era = e.town > .15f ? e.era : tmax(1, tmin(e.era, e.top));
        t.race = e.race;
        t.season = e.season;
        t.seed = e.seed * 6364136223846793005ull + (u64)++count_ * 7919 + (u64)(t_ * 10);
        t.mood = !e.play
            ? Mood::Title
            : (war ? Mood::War
                   : (doom ? Mood::Peril
                           : (e.night > .55f && r_.chance(.75f)
                                     ? Mood::Night
                                     : (e.snow > .45f || e.season >= .75f
                                               ? (r_.chance(.7f) ? Mood::Snow : Mood::Day)
                                               : (e.top >= 11 && r_.chance(.45f) ? Mood::Grand : (r_.chance(.14f) ? Mood::Night : Mood::Day))))));
        mood_ = t.mood;
        score_.write(t);
        score_.start(mix.clock() + RATE / 8);
    }
    score_.feed(mix, .5f, heat_, TRIM);
}

}  // namespace gb::audio
