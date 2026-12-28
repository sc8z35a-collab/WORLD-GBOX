// 音を混ぜる所。48 kHz ステレオ。録音した音は 1 つも使わず、全部を計算で作る
//   Clip: 先に作っておく短い音 (効果音) と、つなぎ目のない長い音 (風・雨・波)
//   Tone: その場で鳴らす楽器。音符 1 つにつき 1 つ
// 描画の流れは命令を列に入れるだけ。音の流れは render() で取り出して混ぜる (待たない・メモリを取らない)
#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "engine/core/base.h"

namespace gb::audio {

constexpr int RATE = 48000, BLOCK = 64, LOOPS = 14, TONES = 44, CLIPS = 44;

enum class Bus : u8 { Sfx, Music, COUNT };
enum class Tool : u8 {
    Harp,
    Lute,
    Koto,
    Kalimba,
    Musicbox,
    Marimba,
    Glass,
    Temple,
    Flute,
    Ocarina,
    Reed,
    Strings,
    Choir,
    Horn,
    Pad,
    Bass,
    Sub,
    EPiano,
    Piano,
    Synth,
    COUNT
};  // 楽器

struct Clip {
    std::vector<i16> s;
    bool loop = false;
};  // 1 本の音。48 kHz

// 鳴らす命令。at: 音の時計 (標本の数) で、いつ鳴らすか。0 = すぐ
struct Play {
    i64 at = 0;
    u16 what = 0;
    bool note = false;
    Bus bus = Bus::Sfx;  // what: 音の番号 / 楽器の番号
    f32 gain = 1, pan = 0, pitch = 1, len = 0, send = .12f,
        cut = 1;  // pitch: 音は速さの倍率、楽器は周波数 (Hz) / len: 押している秒 / send: 残響へ送る量 / cut: 高い音の残り方 0..1
};

class Mixer {
public:
    Mixer();
    void bank(std::shared_ptr<const std::vector<Clip>> b);  // 音の一覧をわたす (1 回だけ)。それまでは、音符だけが鳴る
    // ---- 描画の流れから
    bool play(const Play& p);
    void loop(int slot, int clip, f32 gain, f32 pitch = 1, f32 cut = 1);  // 長い音の大きさ。急に変えても、なめらかに動く
    void volume(Bus b, f32 v) { vol_[(size_t)b] = v; }
    void hush(f32 sec);                      // 音楽を、sec 秒で静かに終わらせる (これから鳴る音符も捨てる)
    void open(bool on) { open_ = on; }       // false: 0.05 秒ほどで静かになる
    bool silent() const { return silent_; }  // 静かになり終えた
    i64 clock() const { return clock_.load(std::memory_order_acquire); }
    int voices() const { return voices_; }
    // ---- 音の流れから
    void render(f32* out, int frames);  // 左右交互

private:
    struct Cv {
        const Clip* c = nullptr;
        f64 pos = 0;
        f32 inc = 1, l = 0, r = 0, send = 0, cut = 1, lp = 0;
        int wait = 0;
        Bus bus = Bus::Sfx;
    };
    struct Lv {
        std::atomic<int> clip{-1};
        std::atomic<f32> to{0}, pitch{1}, cut{1};
        const Clip* c = nullptr;
        f64 pos = 0;
        f32 gain = 0, inc = 1, k = 1, lpl = 0, lpr = 0;
    };
    struct Tone {
        u8 on = 0, tool = 0, n = 0;
        Bus bus = Bus::Music;
        int age = 0, hold = 0, wait = 0;
        f32 f = 0, amp = 0, l = 0, r = 0, send = 0, env = 0, env2 = 0, damp = 1, vib = 0;
        f32 ph[4]{}, inc[4]{};
        const f32* tab = nullptr;
        f32 s1[2]{}, s2[2]{}, bp1 = 0, bp2 = 0;  // 波の表
        f32 y1[7]{}, y2[7]{}, b1[7]{}, b2[7]{};  // 鳴りもの (たたいて鳴る物)
        std::array<f32, 2048> d;
        int w = 0, size = 0;
        f32 fr = 0, ap = 0, apx = 0, lp = 0, g = 0, soft = 0;
        u32 rnd = 1;  // 弦
    };
    void block();
    void start(const Play& p, int wait);
    void tone(Tone& t, f32* l, f32* r, f32* s);
    void verb(const f32* in, f32* l, f32* r);
    void waves();

    std::shared_ptr<const std::vector<Clip>> own_;
    std::atomic<const std::vector<Clip>*> bank_{nullptr};
    std::array<Play, 2048> ring_;
    std::atomic<u32> head_{0}, tail_{0};
    std::array<Play, 1024> due_;
    int dueN_ = 0;
    std::array<Cv, CLIPS> cv_;
    std::array<Lv, LOOPS> lv_;
    std::vector<Tone> tone_;
    std::vector<f32> tab_;
    std::atomic<f32> vol_[2]{1.f, 1.f};
    f32 volNow_[2]{0, 0};
    std::atomic<bool> open_{true}, silent_{false};
    std::atomic<f32> hush_{0};
    f32 fade_ = 1, fadeV_ = 0, gate_ = 0;
    std::atomic<i64> clock_{0};
    std::atomic<int> voices_{0};
    // 残響 (8 本の遅れの輪) と、割れ止め
    std::vector<f32> dl_[8], ap_[2];
    int dp_[8]{}, app_[2]{};
    f32 lp_[8]{}, hp_ = 0, lfo_ = 0;
    f32 out_[BLOCK * 2]{}, hold_[BLOCK * 2]{};
    int outAt_ = BLOCK;
    f32 g_ = 1, need_ = 1;
    f32 dcx_[2]{}, dcy_[2]{};
    u32 rnd_ = 12345;
};

f32 hz(f32 midi);  // 音の高さ (69 = 440 Hz) を周波数に

}  // namespace gb::audio
