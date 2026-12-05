#pragma once
#include <thread>
#include <vector>
#include <functional>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>

class TaskScheduler {
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex mtx_;
    std::condition_variable cv_;
    std::atomic<bool> stop_{false};

public:
    explicit TaskScheduler(uint32_t n = std::thread::hardware_concurrency());
    void enqueue(std::function<void()> t);
    ~TaskScheduler();
};