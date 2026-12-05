#include "TaskScheduler.h"

TaskScheduler::TaskScheduler(uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) {
        workers_.emplace_back([this] {
            for (;;) {
                std::function<void()> t;
                {
                    std::unique_lock lk(mtx_);
                    cv_.wait(lk, [&] { return stop_ || !tasks_.empty(); });
                    if (stop_ && tasks_.empty()) return;
                    t = std::move(tasks_.front());
                    tasks_.pop();
                }
                t();
            }
        });
    }
}

void TaskScheduler::enqueue(std::function<void()> t) {
    {
        std::lock_guard lk(mtx_);
        tasks_.push(std::move(t));
    }
    cv_.notify_one();
}

TaskScheduler::~TaskScheduler() {
    stop_ = true;
    cv_.notify_all();
    for (auto& w : workers_) {
        if (w.joinable()) w.join();
    }
}