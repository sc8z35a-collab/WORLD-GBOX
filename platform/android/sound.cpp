#include "platform/android/sound.h"

#include <aaudio/AAudio.h>

namespace gb::droid {

aaudio_data_callback_result_t Speaker::pull(AAudioStream*, void* u, void* out, int32_t n) {  // 音の流れの中。待たない・メモリを取らない
#ifdef __aarch64__
    u64 c;
    __asm__ volatile("mrs %0, fpcr" : "=r"(c));
    if (!(c & 1u << 24)) __asm__ volatile("msr fpcr, %0" : : "r"(c | 1u << 24));  // とても小さな数は 0 にする
#endif
    auto& s = *(Speaker*)u;
    const u64 t = nowNs();
    s.mix_->render((f32*)out, n);
    const f32 k = (f32)(nowNs() - t) * 1e-9f * (f32)audio::RATE / (f32)tmax(n, 1);
    s.load_ = s.load_ + (k - s.load_) * .02f;
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
void Speaker::broke(AAudioStream*, void* u, aaudio_result_t e) {
    logf("音の出口が切れました: %s", AAudio_convertResultToText(e));
    if (auto& s = *(Speaker*)u; s.lost_) s.lost_();
}

bool Speaker::open() {
    AAudioStreamBuilder* b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return false;
    AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSampleRate(b, audio::RATE);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setContentType(b, AAUDIO_CONTENT_TYPE_MUSIC);
    AAudioStreamBuilder_setDataCallback(b, pull, this);
    AAudioStreamBuilder_setErrorCallback(b, broke, this);
    aaudio_result_t e = AAudioStreamBuilder_openStream(b, &s_);
    AAudioStreamBuilder_delete(b);
    if (e != AAUDIO_OK) {
        s_ = nullptr;
        logf("音の出口を開けません: %s", AAudio_convertResultToText(e));
        return false;
    }
    burst_ = tmax(1, AAudioStream_getFramesPerBurst(s_));
    gaps_ = 0;
    AAudioStream_setBufferSizeInFrames(
        s_, tmax(2, (audio::RATE / 50 + burst_ - 1) / burst_) * burst_);  // 20 ミリ秒ほどの余裕。指の音は遅れず、途切れもしない
    if ((e = AAudioStream_requestStart(s_)) != AAUDIO_OK) {
        logf("音を始められません: %s", AAudio_convertResultToText(e));
        close();
        return false;
    }
    return true;
}
void Speaker::close() {
    if (!s_) return;
    AAudioStream_requestStop(s_);
    AAudioStream_close(s_);
    s_ = nullptr;
    by_ = 0;
}

bool Speaker::poll(bool want, f64 now) {
    if (!mix_) return false;
    mix_->open(want);
    if (want) {
        by_ = 0;
        if (!s_ && now >= retry_ && !open()) retry_ = now + 3;
        if (s_ && now - look_ > 1) {
            look_ = now;
            if (const int g = AAudioStream_getXRunCount(s_); g > gaps_) {
                gaps_ = g;
                AAudioStream_setBufferSizeInFrames(s_, AAudioStream_getBufferSizeInFrames(s_) + burst_);
            }
        }  // 途切れたら、余裕を 1 つ増やす
        return false;
    }
    retry_ = 0;
    if (!s_) return false;
    if (by_ <= 0) by_ = now + .15;
    if (mix_->silent() || now >= by_) {
        close();
        return false;
    }
    return true;
}
std::string Speaker::text() const {
    if (!s_) return "音 止めている";
    const int r = AAudioStream_getSampleRate(s_);
    return fmt("音 %d Hz ・ 余裕 %.0f ミリ秒 ・ 途切れ %d ・ 重さ %.1f%% ・ 声 %d%s", r,
        1000.f * (f32)AAudioStream_getBufferSizeInFrames(s_) / (f32)tmax(r, 1), gaps_, load_ * 100, mix_->voices(),
        AAudioStream_getPerformanceMode(s_) == AAUDIO_PERFORMANCE_MODE_LOW_LATENCY ? "" : " (ふつうの出口)");
}

}  // namespace gb::droid
