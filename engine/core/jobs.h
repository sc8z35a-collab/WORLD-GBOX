// ジョブシステム: 固定ワーカー + 範囲分割の parallelFor
#pragma once
#include <condition_variable>
#include <mutex>
#include <thread>

#include "engine/core/base.h"

namespace gb {

class JobSystem {
public:
    // workers=0 なら呼び出しスレッドのみで実行
    explicit JobSystem(int workers, const char* name = "gbox-job");
    ~JobSystem();
    int workers() const { return (int)threads_.size(); }
    int lanes() const { return workers() + 1; }  // fn に渡る lane 番号の上限

    // [0,count) を grain 個ずつ分割して並列実行。fn(begin, end, lane)
    template<class F> void parallelFor(int count, int grain, F&& fn) {
        if (count <= 0) return;
        if (threads_.empty() || count <= grain) {
            fn(0, count, 0);
            return;
        }
        auto tramp = [](void* c, int b, int e, int lane) { (*(std::remove_reference_t<F>*)c)(b, e, lane); };
        dispatch(count, grain, tramp, (void*)&fn);
    }
    const std::vector<int>& tids() const { return tids_; }

private:
    using Fn = void (*)(void*, int, int, int);
    void dispatch(int count, int grain, Fn fn, void* ctx);
    void workerMain(int lane);
    void drain(int lane);

    std::vector<std::thread> threads_;
    std::vector<int> tids_;
    std::mutex callMutex_;  // 同時に 1 つの parallelFor だけ
    std::mutex m_;
    std::condition_variable cvWork_, cvDone_;
    u64 gen_ = 0;
    bool quit_ = false;
    Fn fn_ = nullptr;
    void* ctx_ = nullptr;
    int count_ = 0, grain_ = 1;
    std::atomic<int> next_{0};
    int active_ = 0;
    std::string name_;
};

}  // namespace gb
