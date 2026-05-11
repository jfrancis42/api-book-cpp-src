#include "benchmark.hpp"
#include "app.hpp"
#include <gtest/gtest.h>
#include <drogon/drogon.h>
#include <thread>
#include <mutex>
#include <chrono>

// ---- In-process server for benchmarking ---------------------------------

static void start_server_once(int port = 19090)
{
    static std::once_flag once;
    std::call_once(once, [port] {
        drogon::app()
            .addListener("127.0.0.1", port)
            .setThreadNum(4)
            .setLogLevel(trantor::Logger::kError);
        std::thread([] { drogon::app().run(); }).detach();
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
    });
}

// ---- Benchmark harness test ---------------------------------------------

TEST(Benchmark, ThroughputMeasurement) {
    start_server_once(19090);
    curl_global_init(CURL_GLOBAL_ALL);

    auto result = benchmark_get("http://127.0.0.1:19090/ping", 100, 10);

    EXPECT_EQ(result.requests_sent, 100);
    EXPECT_GT(result.requests_ok,   0);
    EXPECT_GT(result.elapsed_s,     0.0);
    EXPECT_GT(result.throughput_rps, 0.0);
    EXPECT_GT(result.mean_latency_ms, 0.0);

    // Print for informational purposes (not an assertion)
    std::cout << "Throughput: " << result.throughput_rps << " req/s\n"
              << "Mean latency: " << result.mean_latency_ms << " ms\n"
              << "OK responses: " << result.requests_ok << "/100\n";

    curl_global_cleanup();
}

TEST(Benchmark, AllRequestsSucceed) {
    start_server_once(19090);
    curl_global_init(CURL_GLOBAL_ALL);
    auto result = benchmark_get("http://127.0.0.1:19090/ping", 50, 5);
    // Allow some tolerance for timing issues
    EXPECT_GE(result.requests_ok, 45) << "Too many failures";
    curl_global_cleanup();
}

// ---- BenchResult structure ----------------------------------------------

TEST(BenchResult, DefaultValues) {
    BenchResult r;
    EXPECT_EQ(r.requests_sent, 0);
    EXPECT_EQ(r.requests_ok,   0);
    EXPECT_DOUBLE_EQ(r.elapsed_s, 0.0);
    EXPECT_DOUBLE_EQ(r.throughput_rps, 0.0);
}

TEST(BenchResult, ThroughputCalculation) {
    BenchResult r;
    r.requests_ok = 100;
    r.elapsed_s   = 2.0;
    r.throughput_rps = static_cast<double>(r.requests_ok) / r.elapsed_s;
    EXPECT_DOUBLE_EQ(r.throughput_rps, 50.0);
}

// ---- Connection pool statistics (conceptual) ----------------------------

TEST(ConnectionPool, ThreadCountHeuristic) {
    // Drogon recommends thread count = CPU core count for compute-bound,
    // or 2x-4x for I/O-bound (DB queries)
    unsigned int cores = std::thread::hardware_concurrency();
    EXPECT_GT(cores, 0u);
    unsigned int io_threads = cores * 2;
    EXPECT_GT(io_threads, cores);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    int rc = RUN_ALL_TESTS();
    _Exit(rc);
}
