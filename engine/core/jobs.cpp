#include "engine/core/jobs.h"

#include <pthread.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace gb {

JobSystem::JobSystem(int workers, const char* name) : name_(name) {
    tids_.resize((size_t)tmax(workers, 0));
    std::atomic<int> ready{0};
    for (int i = 0; i < workers; i++) {
        threads_.emplace_back([this, i, &ready] {
            char n[16];
            std::snprintf(n, sizeof n, "%.12s%d", name_.c_str(), i);
            pthread_setname_np(pthread_self(), n);
            tids_[(size_t)i] = (int)syscall(SYS_gettid);
            ready.fetch_add(1, std::memory_order_release);
            workerMain(i + 1);
        });
    }
    while (ready.load(std::memory_order_acquire) < workers) std::this_thread::yield();
}

JobSystem::~JobSystem() {
    {
        std::lock_guard l(m_);
        quit_ = true;
    }
    cvWork_.notify_all();
    for (auto& t : threads_) t.join();
}

void JobSystem::drain(int lane) {
    for (;;) {
        int b = next_.fetch_add(grain_, std::memory_order_relaxed);
        if (b >= count_) return;
        fn_(ctx_, b, tmin(b + grain_, count_), lane);
    }
}

void JobSystem::dispatch(int count, int grain, Fn fn, void* ctx) {
    std::lock_guard call(callMutex_);
    {
        std::lock_guard l(m_);
        fn_ = fn;
        ctx_ = ctx;
        count_ = count;
        grain_ = tmax(grain, 1);
        next_.store(0, std::memory_order_relaxed);
        active_ = (int)threads_.size();
        gen_++;
    }
    cvWork_.notify_all();
    drain(0);
    std::unique_lock l(m_);
    cvDone_.wait(l, [&] { return active_ == 0; });
}

void JobSystem::workerMain(int lane) {
    u64 seen = 0;
    for (;;) {
        {
            std::unique_lock l(m_);
            cvWork_.wait(l, [&] { return quit_ || gen_ != seen; });
            if (quit_) return;
            seen = gen_;
        }
        drain(lane);
        {
            std::lock_guard l(m_);
            if (--active_ == 0) cvDone_.notify_one();
        }
    }
}

}  // namespace gb
