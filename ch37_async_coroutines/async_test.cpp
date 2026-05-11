#include "async_helpers.hpp"
#include <gtest/gtest.h>
#include <drogon/drogon.h>

// Helper to run a coroutine synchronously in tests.
// Drogon's sync_wait runs a Task on the current event loop.
template <typename T>
T sync_run(drogon::Task<T> task) {
    return drogon::sync_wait(std::move(task));
}

// ---- Basic coroutine task -----------------------------------------------

TEST(AsyncTask, SingleLookup) {
    auto result = sync_run(async_lookup("foo"));
    EXPECT_EQ(result, "value_of_foo");
}

TEST(AsyncTask, ComposedLookups) {
    auto result = sync_run(compose_lookups("x", "y"));
    EXPECT_EQ(result, "value_of_x+value_of_y");
}

// ---- Fan-out (sequential fan-out collecting results) --------------------

TEST(FanOut, CollectsAllResults) {
    // Build tasks inline
    std::vector<drogon::Task<std::string>> tasks;
    tasks.push_back(async_lookup("k1"));
    tasks.push_back(async_lookup("k2"));
    tasks.push_back(async_lookup("k3"));

    auto results = sync_run(fan_out<std::string>(std::move(tasks)));
    ASSERT_EQ(results.size(), 3u);
    EXPECT_EQ(results[0], "value_of_k1");
    EXPECT_EQ(results[1], "value_of_k2");
    EXPECT_EQ(results[2], "value_of_k3");
}

TEST(FanOut, EmptyTaskList) {
    std::vector<drogon::Task<std::string>> tasks;
    auto results = sync_run(fan_out<std::string>(std::move(tasks)));
    EXPECT_TRUE(results.empty());
}

// ---- Error propagation --------------------------------------------------

TEST(AsyncTask, ErrorPropagates) {
    EXPECT_THROW(sync_run(async_failing()), std::runtime_error);
}

// ---- Result type correctness --------------------------------------------

TEST(AsyncTask, ReturnsCorrectType) {
    static_assert(std::is_same_v<
        decltype(sync_run(async_lookup("k"))),
        std::string>);
    SUCCEED();
}
