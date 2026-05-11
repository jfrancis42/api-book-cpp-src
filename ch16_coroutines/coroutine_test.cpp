#include "async_github.hpp"
#include <gtest/gtest.h>
#include <asio.hpp>
#include <asio/co_spawn.hpp>
#include <asio/use_future.hpp>
#include <asio/steady_timer.hpp>
#include <chrono>
#include <stdexcept>
#include <string>
#include <future>

using namespace std::chrono_literals;

// Helper: run a coroutine on an io_context and return its result synchronously.
// This pattern wraps co_spawn + use_future so tests can call .get() directly.
template<typename Coro>
auto run_coro(Coro&& coro) {
    asio::io_context ioc;
    auto fut = asio::co_spawn(ioc, std::forward<Coro>(coro), asio::use_future);
    ioc.run();
    return fut.get();
}

// ---------------------------------------------------------------------------
// Timer coroutine (no network; pure Asio mechanics)
// ---------------------------------------------------------------------------
TEST(Coroutines, TimerCoroutineCompletes) {
    asio::io_context ioc;
    bool completed = false;

    asio::co_spawn(ioc,
        [&]() -> asio::awaitable<void> {
            auto executor = co_await asio::this_coro::executor;
            asio::steady_timer t(executor, 10ms);
            co_await t.async_wait(asio::use_awaitable);
            completed = true;
        },
        asio::detached);

    ioc.run();
    EXPECT_TRUE(completed);
}

TEST(Coroutines, MultipleTimerCoroutinesRunConcurrently) {
    asio::io_context ioc;
    int count = 0;

    // Spawn 4 coroutines that each wait 20ms.
    // All run on the same io_context, so they're concurrent (cooperative),
    // not parallel, but all should finish before the io_context runs out of work.
    for (int i = 0; i < 4; ++i) {
        asio::co_spawn(ioc,
            [&]() -> asio::awaitable<void> {
                auto executor = co_await asio::this_coro::executor;
                asio::steady_timer t(executor, 20ms);
                co_await t.async_wait(asio::use_awaitable);
                ++count;
            },
            asio::detached);
    }

    ioc.run();
    EXPECT_EQ(count, 4);
}

// ---------------------------------------------------------------------------
// Coroutine that returns a value via use_future
// ---------------------------------------------------------------------------
TEST(Coroutines, CoroutineReturnsValue) {
    asio::io_context ioc;

    auto coro = [&]() -> asio::awaitable<int> {
        auto executor = co_await asio::this_coro::executor;
        asio::steady_timer t(executor, 5ms);
        co_await t.async_wait(asio::use_awaitable);
        co_return 42;
    };

    auto fut = asio::co_spawn(ioc, coro(), asio::use_future);
    ioc.run();
    EXPECT_EQ(fut.get(), 42);
}

// ---------------------------------------------------------------------------
// Chained coroutines: co_await another awaitable
// ---------------------------------------------------------------------------
TEST(Coroutines, ChainedCoroutines) {
    asio::io_context ioc;

    auto inner = [&]() -> asio::awaitable<std::string> {
        auto executor = co_await asio::this_coro::executor;
        asio::steady_timer t(executor, 5ms);
        co_await t.async_wait(asio::use_awaitable);
        co_return std::string("hello from inner");
    };

    auto outer = [&]() -> asio::awaitable<std::string> {
        std::string result = co_await inner();
        co_return result + " via outer";
    };

    auto fut = asio::co_spawn(ioc, outer(), asio::use_future);
    ioc.run();
    EXPECT_EQ(fut.get(), "hello from inner via outer");
}

// ---------------------------------------------------------------------------
// Exception propagation through coroutines
// ---------------------------------------------------------------------------
TEST(Coroutines, ExceptionPropagatesToFuture) {
    asio::io_context ioc;

    auto coro = []() -> asio::awaitable<int> {
        throw std::runtime_error("coroutine error");
        co_return 0;
    };

    auto fut = asio::co_spawn(ioc, coro(), asio::use_future);
    ioc.run();
    EXPECT_THROW(fut.get(), std::runtime_error);
}

// ---------------------------------------------------------------------------
// io_context::stop() cancels pending operations
// ---------------------------------------------------------------------------
TEST(Coroutines, StopCancelsPendingTimers) {
    asio::io_context ioc;
    bool timer_fired = false;

    asio::co_spawn(ioc,
        [&]() -> asio::awaitable<void> {
            auto executor = co_await asio::this_coro::executor;
            // Long timer — will be cancelled when ioc.stop() is called
            asio::steady_timer t(executor, 10s);
            asio::error_code ec;
            co_await t.async_wait(
                asio::redirect_error(asio::use_awaitable, ec));
            // ec will be asio::error::operation_aborted on cancellation
            if (!ec) timer_fired = true;
            // If ec is set, timer was cancelled — timer_fired stays false
        },
        asio::detached);

    // Run briefly, then stop the io_context
    ioc.run_for(20ms);
    ioc.stop();

    EXPECT_FALSE(timer_fired);
}

// ---------------------------------------------------------------------------
// run_blocking helper: verifies synchronous work completes in a coroutine
// ---------------------------------------------------------------------------
TEST(Coroutines, RunBlockingExecutesOnThread) {
    // Test the run_blocking pattern independently of network calls.
    // We simulate "blocking work" with a plain computation.
    asio::io_context ioc;

    auto coro = []() -> asio::awaitable<int> {
        // Run "blocking" work (a trivial lambda here)
        auto executor = co_await asio::this_coro::executor;

        std::promise<int> p;
        auto future = p.get_future();
        std::thread([&p]() mutable {
            p.set_value(21 * 2);
        }).detach();

        while (future.wait_for(std::chrono::milliseconds(0)) !=
               std::future_status::ready) {
            asio::steady_timer t(executor, 1ms);
            co_await t.async_wait(asio::use_awaitable);
        }
        co_return future.get();
    };

    auto fut = asio::co_spawn(ioc, coro(), asio::use_future);
    ioc.run();
    EXPECT_EQ(fut.get(), 42);
}

// ---------------------------------------------------------------------------
// delay_then_value: verifies get_user_after_delay-style pattern
// ---------------------------------------------------------------------------
TEST(Coroutines, DelayThenValue) {
    asio::io_context ioc;

    auto coro = []() -> asio::awaitable<std::string> {
        auto executor = co_await asio::this_coro::executor;
        asio::steady_timer t(executor, 15ms);
        co_await t.async_wait(asio::use_awaitable);
        co_return std::string("delayed result");
    };

    const auto start = std::chrono::steady_clock::now();
    auto fut = asio::co_spawn(ioc, coro(), asio::use_future);
    ioc.run();
    const auto elapsed = std::chrono::steady_clock::now() - start;
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();

    EXPECT_EQ(fut.get(), "delayed result");
    EXPECT_GE(ms, 10); // at least ~15ms elapsed
}

// ---------------------------------------------------------------------------
// Multiple concurrent coroutines sharing one io_context
// ---------------------------------------------------------------------------
TEST(Coroutines, ConcurrentCoroutinesShareExecutor) {
    asio::io_context ioc;
    std::vector<int> order;
    std::mutex order_mutex;

    auto make_task = [&](int id, int delay_ms) -> asio::awaitable<void> {
        auto executor = co_await asio::this_coro::executor;
        asio::steady_timer t(executor, std::chrono::milliseconds(delay_ms));
        co_await t.async_wait(asio::use_awaitable);
        std::lock_guard<std::mutex> lock(order_mutex);
        order.push_back(id);
    };

    // Task 0: 30ms, task 1: 10ms, task 2: 20ms
    // Expected completion order: 1, 2, 0
    asio::co_spawn(ioc, make_task(0, 30), asio::detached);
    asio::co_spawn(ioc, make_task(1, 10), asio::detached);
    asio::co_spawn(ioc, make_task(2, 20), asio::detached);

    ioc.run();

    ASSERT_EQ(order.size(), 3u);
    EXPECT_EQ(order[0], 1);
    EXPECT_EQ(order[1], 2);
    EXPECT_EQ(order[2], 0);
}
