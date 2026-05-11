#pragma once
#include <condition_variable>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

// ---------------------------------------------------------------------------
// ThreadPool
//
// Fixed-size pool of worker threads. Tasks are submitted via submit() and
// return a std::future for the result. The pool shuts down cleanly when
// destroyed: pending tasks are drained and all threads join.
// ---------------------------------------------------------------------------
class ThreadPool {
public:
    // Launch `num_threads` worker threads.
    // num_threads = 0 → use hardware_concurrency()
    explicit ThreadPool(std::size_t num_threads = 0);

    // Signal shutdown, drain the queue, and join all threads.
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // Submit a callable f(args...) to the pool.
    // Returns std::future<return_type>.
    template<typename F, typename... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<F, Args...>>;

    std::size_t thread_count() const { return workers_.size(); }

private:
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stop_{false};

    void worker_loop();
};

// ---------------------------------------------------------------------------
// Template implementation
// ---------------------------------------------------------------------------
template<typename F, typename... Args>
auto ThreadPool::submit(F&& f, Args&&... args)
    -> std::future<std::invoke_result_t<F, Args...>> {

    using ReturnType = std::invoke_result_t<F, Args...>;

    auto task = std::make_shared<std::packaged_task<ReturnType()>>(
        [f = std::forward<F>(f),
         ... captured_args = std::forward<Args>(args)]() mutable {
            return f(std::forward<Args>(captured_args)...);
        }
    );

    std::future<ReturnType> result = task->get_future();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stop_)
            throw std::runtime_error("ThreadPool: submit after shutdown");
        tasks_.emplace([task]() { (*task)(); });
    }
    cv_.notify_one();

    return result;
}

// ---------------------------------------------------------------------------
// fetch_all
//
// Submits a collection of callables to the pool and collects all results.
// Preserves the order of results (result[i] corresponds to tasks[i]).
// If any task throws, the exception is stored in the future and rethrown here.
// ---------------------------------------------------------------------------
template<typename F>
auto fetch_all(ThreadPool& pool, std::vector<F> tasks)
    -> std::vector<std::invoke_result_t<F>> {

    using ReturnType = std::invoke_result_t<F>;

    std::vector<std::future<ReturnType>> futures;
    futures.reserve(tasks.size());

    for (auto& task : tasks)
        futures.push_back(pool.submit(std::move(task)));

    std::vector<ReturnType> results;
    results.reserve(futures.size());

    for (auto& fut : futures)
        results.push_back(fut.get()); // rethrows stored exceptions

    return results;
}
