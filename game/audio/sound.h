// 場面に合わせて鳴らす所。画面の部品の音・世界の出来事・環境音・生き物の声・音楽を、いまの場面から選んで混ぜる所へわたす
// 描画の流れの中だけで使う。世界の計算には何も返さない
#pragma once
#include <span>
#include <thread>

#include "game/audio/score.h"
#include "game/sim/sim.h"

namespace gb::audio {

enum class S : u16;                                                      // 音の一覧 (clips.h)

enum class Snd : u8 { Tap, Open, Close, Pick, Deny, Dab, Notice, Big, Save, Tick, COUNT };   // 画面の部品の音
struct Heard { sim::FxEv ev; f32 gain = 1, pan = 0; };                    // 世界の出来事。gain, pan: 画面の真ん中からの遠さと左右
struct Call { u8 kind = 0; f32 gain = 0, pan = 0; bool rage = false; };   // 鳴くかもしれない生き物

struct Ear {                                                              // いまの場面。毎フレーム作り直す
    bool world = false, play = false, paused = false; u64 seed = 1; f32 dt = 0, master = .8f, music = .55f, sfx = .85f;   // play: 遊ぶ画面 (false = 題名)
    f32 near = 1;                                                         // 0 上空 .. 1 地面のすぐそば
    f32 day = 1, night = 0, season = 0, rain = 0, storm = 0, cold = 0;    // day: 昼の明るさ
    f32 water = 0, shore = 0, tree = 0, lava = 0, snow = 0, sand = 0, fire = 0;
    f32 town = 0, crowd = 0; int era = 1, race = 0, top = 1;              // いちばん近い街の近さと、人の多さ・文明レベル・種族
    f32 battle = 0, doom = 0, whirl = 0, wave = 0, quake = 0;             // 戦い / 大きな災い / 竜巻や嵐 / 高波 / 地鳴り
    std::vector<Call> calls;
};

class Sound {
public:
    ~Sound(); void init(int cores);                                       // 音を作り始める (裏で)
    void frame(const Ear& e, std::span<const Snd> ui, std::span<const Heard> ev);
    void music(bool on) { music_ = on; }                                  // ほかのアプリの音楽が鳴っているときは、こちらの音楽を休む
    Mixer mix; const Score& score() const { return score_; } bool ready() const { return ready_; } Mood mood() const { return mood_; } bool resting() const { return rest_ > 0; }

private:
    void events(const Ear& e, std::span<const Heard> ev); void air(const Ear& e); void life(const Ear& e); void songs(const Ear& e);
    void shot(S k, f32 gain, f32 pan = 0, f32 rate = 1, f32 send = .10f, f32 cut = 1); void tune(Tool t, f32 midi, f32 len, f32 gain, f32 pan, f32 send = .5f);
    std::thread bake_; std::atomic<bool> ready_{false}; Score score_; Rng r_{0x50a11dULL}; f64 t_ = 0; f64 last_[(size_t)sim::Ev::COUNT]{}; f32 wait_[12]{}; f32 day0_ = 1, heat_ = 0, calm_ = 99, doomT_ = 0, rest_ = 1.2f, in_ = 0; Mood mood_ = Mood::Title; bool music_ = true, play_ = false, world_ = false; int count_ = 0;
};

}  // namespace gb::audio
