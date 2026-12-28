// 曲を書く所。時代・種族・季節・昼夜・戦いに合わせて、和音の進み方・節・伴奏・太鼓をその場で組み立てる
// 同じ種からは、いつも同じ曲ができる。題名の画面の曲だけは、節も和音も決めてある
#pragma once
#include "engine/audio/mixer.h"

namespace gb::audio {

enum class Mood : u8 { Title, Day, Night, Snow, War, Peril, Grand, COUNT };
struct Taste {
    Mood mood = Mood::Day;
    int era = 1, race = 0;
    f32 season = 0;
    u64 seed = 1;
};  // era: 文明レベル / season: 0 春 .25 夏 .5 秋 .75 冬
struct Note {
    f32 t = 0, len = .2f;
    u16 what = 0;
    u8 clip = 0, layer = 0;
    f32 pitch = 60, vel = .5f, pan = 0, send = .5f;
};  // t: 曲の初めからの秒 / pitch: 音の高さ (69 = 440 Hz)。clip なら速さの倍率 / layer 1: 激しいときだけ

class Score {
public:
    void write(const Taste& t);
    void start(i64 clock) {
        at_ = clock;
        next_ = 0;
        on_ = true;
    }
    void stop() { on_ = false; }
    void feed(Mixer& m, f32 ahead, f32 heat, f32 gain = 1);  // ahead 秒先までの音符をわたす。heat: 激しさ 0..1
    bool on() const { return on_; }
    bool over(i64 clock) const { return !on_ || clock > at_ + (i64)(len_ * RATE); }
    f32 tune(int step) const;  // いまの調に合う 5 つの音の、step 番目 (0 = 主の音)
    f32 length() const { return len_; }
    const std::vector<Note>& notes() const { return n_; }
    const char* name() const { return name_; }

private:
    void title();
    void song(const Taste& t);
    void war(const Taste& t);
    void peril(const Taste& t);
    void done(f32 tail);
    std::vector<Note> n_;
    size_t next_ = 0;
    i64 at_ = 0;
    f32 len_ = 0;
    bool on_ = false;
    const char* name_ = "";
    int key_ = 62;
    bool minor_ = false;
};

}  // namespace gb::audio
