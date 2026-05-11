#include "thread_pool.hpp"

ThreadPool::ThreadPool(std::size_t num_threads) {
    if (num_threads == 0)
        num_threads = std::max(1u, std::thread::hardware_concurrency());

    workers_.reserve(num_threads);
    for (std::size_t i = 0; i < num_threads; ++i)
        workers_.emplace_back(&ThreadPool::worker_loop, this);
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all(); // wake all workers so they can see stop_

    for (auto& w : workers_)
        if (w.joinable()) w.join();
}

void ThreadPool::worker_loop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return stop_ || !tasks_.empty(); });

            if (stop_ && tasks_.empty())
                return;

            task = std::move(tasks_.front());
            tasks_.pop();
        }
        task(); // execute outside the lock
    }
}
