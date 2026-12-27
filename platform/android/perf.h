// スマホの性能の仕組みとの話し合い (Android 17)。
//   性能ヒント: 1 枚ごとの締め切りと、実際にかかった CPU と GPU の時間を伝え、ちょうどよい速さで動かしてもらう
//   熱さ      : 熱くなる前に、1 秒の枚数と世界の速さを少しずつ下げる
#pragma once
#include <android/native_window.h>
#include <android/performance_hint.h>
#include <android/thermal.h>

#include <string>
#include <vector>

#include "engine/core/base.h"

namespace gb::droid {

class Perf {
public:
    void start(int drawTid, const std::vector<i32>& simTids);
    void window(ANativeWindow* w);                       // 描く相手の画面。nullptr = なくなった
    void target(i64 nanos);                              // 1 枚に使える時間
    void frame(i64 began, i64 cpu, i64 gpu);             // 1 枚の実際の時間
    void spike(const char* what);                        // これから重い仕事がある (作り直し・大きな爆発)
    void outside(bool on);                               // 画面の外: 省電力を優先する
    bool poll(f64 now);                                  // ときどき呼ぶ。熱さを見る。true = capFps か heat が変わった

    int capFps = 120;                                    // 熱さから見た、1 秒の枚数の上限
    f32 heat = 1;                                        // 世界の速さに掛ける数 (1, 1/2, 1/4, 1/10)
    std::string text() const;

private:
    APerformanceHintManager* mgr_ = nullptr; APerformanceHintSession *draw_ = nullptr, *sim_ = nullptr; AWorkDuration* work_ = nullptr; ANativeWindow* win_ = nullptr; std::vector<pid_t> drawTids_, simTids_; i64 target_ = 8'333'333; bool out_ = false;
    AThermalManager* thermal_ = nullptr; int status_ = 0; f32 room_ = 0; f64 at_ = -99, coolAt_ = 0;
    void open();
};

// 落ちたときに、場所の番号を crash.txt へ書く。次に開いたとき、動きの記録に出せる
void watchCrash(const std::string& path);
std::string lastCrash(const std::string& path, bool keep = true);

}  // namespace gb::droid
