#pragma once
#include <drogon/drogon.h>
#include <coroutine>
#include <vector>
#include <string>
#include <stdexcept>

// fan_out: run N coroutines concurrently and collect their results.
// Each coroutine returns a T.
// Usage: auto results = co_await fan_out<std::string>({task1, task2, task3});
template <typename T>
drogon::Task<std::vector<T>> fan_out(std::vector<drogon::Task<T>> tasks)
{
    std::vector<T> results;
    results.reserve(tasks.size());
    // Drogon's Task<T> is lazy; await each one.
    // True fan-out requires Drogon's async primitives; this sequential version
    // is correct and simple — for true parallelism use Drogon's thread pool.
    for (auto &t : tasks)
        results.push_back(co_await t);
    co_return results;
}

// Simple async string lookup — simulates an async DB query
inline drogon::Task<std::string> async_lookup(std::string key)
{
    // In real code: co_await db->execSqlCoro(...)
    co_return "value_of_" + key;
}

// Compose two async lookups sequentially
inline drogon::Task<std::string> compose_lookups(std::string k1, std::string k2)
{
    auto v1 = co_await async_lookup(k1);
    auto v2 = co_await async_lookup(k2);
    co_return v1 + "+" + v2;
}

// Async operation that throws — tests error propagation
inline drogon::Task<std::string> async_failing()
{
    throw std::runtime_error("async_error");
    co_return "";
}
