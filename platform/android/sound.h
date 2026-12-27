// 音の出口。スマホの音の流れ (AAudio) が、混ぜる所から少しずつ取り出して鳴らす
//   開け閉めは描画の流れだけが行う。急に切ると「ぷつっ」と鳴るので、静かになってから閉じる
//   出口が切れたとき (イヤホンの抜き差しなど) は lost() で知らせるだけ。次の poll() で開き直す
#pragma once
#include <aaudio/AAudio.h>

#include <functional>
#include <string>

#include "engine/audio/mixer.h"

namespace gb::droid {

class Speaker {
public:
    ~Speaker() { close(); }
    void init(audio::Mixer* m, std::function<void()> lost) { mix_ = m; lost_ = std::move(lost); }
    bool poll(bool want, f64 now);                                        // 鳴らしたいかどうかを伝える。true = 閉じる途中なので、すぐまた呼ぶ
    void cut() { close(); }                                               // 切れた出口を捨てる
    bool on() const { return s_ != nullptr; }
    std::string text() const;

private:
    static aaudio_data_callback_result_t pull(AAudioStream* s, void* u, void* out, int32_t n);
    static void broke(AAudioStream* s, void* u, aaudio_result_t e);
    bool open(); void close();

    audio::Mixer* mix_ = nullptr; std::function<void()> lost_; AAudioStream* s_ = nullptr; int burst_ = 0, gaps_ = 0; f64 retry_ = 0, by_ = 0, look_ = 0; std::atomic<f32> load_{0};
};

}  // namespace gb::droid
