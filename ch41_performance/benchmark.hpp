#pragma once
#include <curl/curl.h>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>
#include <atomic>
#include <thread>
#include <functional>
#include <cstdint>

struct BenchResult {
    std::int64_t requests_sent{};
    std::int64_t requests_ok{};
    double       elapsed_s{};
    double       throughput_rps{};    // requests per second
    double       mean_latency_ms{};
};

namespace detail {
    inline std::size_t discard_write(char *, std::size_t, std::size_t nmemb, void *) {
        return nmemb;
    }
}

// Run N concurrent GET requests using libcurl multi, measure throughput.
inline BenchResult benchmark_get(
    const std::string &url,
    int total_requests,
    int concurrency = 10)
{
    BenchResult result;
    std::atomic<int> remaining{total_requests};
    std::atomic<std::int64_t> ok{0};
    std::vector<double> latencies;
    latencies.reserve(static_cast<std::size_t>(total_requests));
    std::mutex lat_mu;

    auto worker = [&]() {
        CURL *easy = curl_easy_init();
        curl_easy_setopt(easy, CURLOPT_URL, url.c_str());
        curl_easy_setopt(easy, CURLOPT_WRITEFUNCTION, detail::discard_write);
        curl_easy_setopt(easy, CURLOPT_TIMEOUT_MS, 5000L);
        curl_easy_setopt(easy, CURLOPT_NOSIGNAL, 1L);

        while (--remaining >= 0) {
            auto t0 = std::chrono::steady_clock::now();
            CURLcode rc = curl_easy_perform(easy);
            auto t1 = std::chrono::steady_clock::now();
            double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

            if (rc == CURLE_OK) {
                long code = 0;
                curl_easy_getinfo(easy, CURLINFO_RESPONSE_CODE, &code);
                if (code >= 200 && code < 300) ++ok;
            }
            std::lock_guard<std::mutex> lk(lat_mu);
            latencies.push_back(ms);
        }
        curl_easy_cleanup(easy);
    };

    auto wall_start = std::chrono::steady_clock::now();

    std::vector<std::thread> threads;
    threads.reserve(static_cast<std::size_t>(concurrency));
    for (int i = 0; i < concurrency; ++i)
        threads.emplace_back(worker);
    for (auto &t : threads) t.join();

    auto wall_end = std::chrono::steady_clock::now();
    result.elapsed_s  = std::chrono::duration<double>(wall_end - wall_start).count();
    result.requests_sent = total_requests;
    result.requests_ok   = ok.load();
    result.throughput_rps = static_cast<double>(result.requests_ok) / result.elapsed_s;

    if (!latencies.empty()) {
        double sum = 0;
        for (double l : latencies) sum += l;
        result.mean_latency_ms = sum / static_cast<double>(latencies.size());
    }
    return result;
}
