#include "platform/android/perf.h"

#include <cmath>

namespace gb::droid {

void Perf::start(int tid, const std::vector<i32>& sim) {
    mgr_ = APerformanceHint_getManager();
    thermal_ = AThermal_acquireManager();
    drawTids_ = {tid};
    simTids_.assign(sim.begin(), sim.end());
    if (!mgr_ || !APerformanceHint_isFeatureSupported(APERF_HINT_SESSIONS)) {
        mgr_ = nullptr;
        logf("性能ヒントは使えません");
        return;
    }
    work_ = AWorkDuration_create();
    open();
    if (!simTids_.empty()) {  // 世界の計算: 1 回 100 ミリ秒の間に終わればよい
        ASessionCreationConfig* c = ASessionCreationConfig_create();
        ASessionCreationConfig_setTids(c, simTids_.data(), simTids_.size());
        ASessionCreationConfig_setTargetWorkDurationNanos(c, 60'000'000);
        if (APerformanceHint_isFeatureSupported(APERF_HINT_POWER_EFFICIENCY)) ASessionCreationConfig_setPreferPowerEfficiency(c, true);
        if (const int e = APerformanceHint_createSessionUsingConfig(mgr_, c, &sim_)) {
            logf("計算の性能ヒント: %d", e);
            sim_ = nullptr;
        }
        ASessionCreationConfig_release(c);
    }
}
void Perf::open() {
    if (!mgr_) return;
    if (draw_) {
        APerformanceHint_closeSession(draw_);
        draw_ = nullptr;
    }
    ASessionCreationConfig* c = ASessionCreationConfig_create();
    ASessionCreationConfig_setTids(c, drawTids_.data(), drawTids_.size());
    ASessionCreationConfig_setTargetWorkDurationNanos(c, target_);
    if (APerformanceHint_isFeatureSupported(APERF_HINT_GRAPHICS_PIPELINE)) ASessionCreationConfig_setGraphicsPipeline(c, true);
    if (win_ && APerformanceHint_isFeatureSupported(APERF_HINT_SURFACE_BINDING)) ASessionCreationConfig_setNativeSurfaces(c, &win_, 1, nullptr, 0);
    if (const int e = APerformanceHint_createSessionUsingConfig(mgr_, c, &draw_)) {
        logf("描画の性能ヒント: %d", e);
        draw_ = nullptr;
    }
    ASessionCreationConfig_release(c);
}
void Perf::window(ANativeWindow* w) {
    if (w == win_) return;
    win_ = w;
    if (!draw_ || !APerformanceHint_isFeatureSupported(APERF_HINT_SURFACE_BINDING)) return;
    APerformanceHint_setNativeSurfaces(draw_, w ? &win_ : nullptr, w ? 1 : 0, nullptr, 0);
}
void Perf::target(i64 n) {
    if (n == target_) return;
    target_ = n;
    if (draw_) APerformanceHint_updateTargetWorkDuration(draw_, n);
}
void Perf::frame(i64 began, i64 cpu, i64 gpu) {
    if (!draw_ || cpu <= 0) return;
    AWorkDuration_setWorkPeriodStartTimestampNanos(work_, began);
    AWorkDuration_setActualTotalDurationNanos(work_, tmax(cpu, gpu));
    AWorkDuration_setActualCpuDurationNanos(work_, cpu);
    AWorkDuration_setActualGpuDurationNanos(work_, tmax<i64>(gpu, 0));
    APerformanceHint_reportActualWorkDuration2(draw_, work_);
}
void Perf::spike(const char* what) {
    if (draw_) APerformanceHint_notifyWorkloadSpike(draw_, true, true, what);
}
void Perf::outside(bool on) {
    out_ = on;
    if (draw_ && APerformanceHint_isFeatureSupported(APERF_HINT_POWER_EFFICIENCY)) APerformanceHint_setPreferPowerEfficiency(draw_, on);
    at_ = -99;
}

bool Perf::poll(f64 now) {
    if (now - at_ < 10 || !thermal_) return false;
    at_ = now;
    status_ = (int)AThermal_getCurrentThermalStatus(thermal_);
    if (const f32 h = AThermal_getThermalHeadroom(thermal_, 10); std::isfinite(h)) room_ = h;  // 1.0 = もうすぐ速さを落とされる熱さ
    int fps = 120;
    f32 k = 1;
    if (status_ >= ATHERMAL_STATUS_SEVERE || room_ >= 1.f) {
        fps = 60;
        k = .5f;
    } else if (status_ >= ATHERMAL_STATUS_MODERATE || room_ >= .92f)
        fps = 90;
    if (status_ >= ATHERMAL_STATUS_CRITICAL) {
        fps = 30;
        k = .25f;
    }
    if (out_)
        k = status_ >= ATHERMAL_STATUS_SEVERE
            ? .1f
            : (status_ >= ATHERMAL_STATUS_MODERATE || room_ >= .95f ? .25f : (status_ >= ATHERMAL_STATUS_LIGHT || room_ >= .85f ? .5f : 1.f));
    if (fps < capFps || k < heat)
        coolAt_ = now;
    else if ((fps > capFps || k > heat) && now - coolAt_ < 40)
        return false;  // 上げるのは、冷めてから 40 秒たった後
    const bool ch = fps != capFps || k != heat;
    capFps = fps;
    heat = k;
    return ch;
}
std::string Perf::text() const {
    static const char* const N[] = {"ふつう", "少し熱い", "熱い", "とても熱い", "危ない", "危ない", "止まる前"};
    return fmt("熱さ %s (%.2f)%s ・ 性能ヒント %s", N[clamp(status_, 0, 6)], room_, capFps < 120 ? fmt(" ・ %d 枚まで", capFps).c_str() : "",
        draw_ ? "あり" : "なし");
}

}  // namespace gb::droid
