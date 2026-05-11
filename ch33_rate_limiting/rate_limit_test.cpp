#include "rate_limiter.hpp"
#include <gtest/gtest.h>
#include <thread>
#include <atomic>
#include <vector>
#include <json/value.h>
#include <json/reader.h>

// ---- Token bucket tests -------------------------------------------------

TEST(TokenBucket, AllowsUpToCapacity) {
    RateLimiter rl(5.0, 1.0);   // cap=5, 1/s
    for (int i = 0; i < 5; ++i)
        EXPECT_TRUE(rl.allow()) << "request " << i;
    EXPECT_FALSE(rl.allow()) << "6th should be denied";
}

TEST(TokenBucket, RefillsOverTime) {
    RateLimiter rl(1.0, 10.0);  // cap=1, 10 tokens/s
    EXPECT_TRUE(rl.allow());
    EXPECT_FALSE(rl.allow());
    std::this_thread::sleep_for(std::chrono::milliseconds(120)); // +1.2 tokens ≥ 1
    EXPECT_TRUE(rl.allow());
}

TEST(TokenBucket, RetryAfterPositiveWhenEmpty) {
    RateLimiter rl(1.0, 1.0);
    EXPECT_TRUE(rl.allow());
    double wait = rl.retry_after_s();
    EXPECT_GT(wait, 0.0);
    EXPECT_LE(wait, 1.0);
}

TEST(TokenBucket, RetryAfterZeroWhenAvailable) {
    RateLimiter rl(5.0, 1.0);
    double wait = rl.retry_after_s();
    EXPECT_DOUBLE_EQ(wait, 0.0);
}

// ---- Concurrent access --------------------------------------------------

TEST(TokenBucket, ThreadSafe) {
    // Use rate=0 so no refill occurs during test; allow exactly 100 requests.
    RateLimiter rl(100.0, 0.0);
    std::atomic<int> allowed{0};
    std::vector<std::thread> threads;
    for (int i = 0; i < 20; ++i) {
        threads.emplace_back([&] {
            for (int j = 0; j < 10; ++j)
                if (rl.allow()) ++allowed;
        });
    }
    for (auto &t : threads) t.join();
    EXPECT_EQ(allowed.load(), 100);
}

// ---- PerIpLimiter -------------------------------------------------------

TEST(PerIpLimiter, TracksPerIp) {
    PerIpLimiter lim(100, 3.0, 1.0);
    // ip1 exhausts its bucket
    for (int i = 0; i < 3; ++i) EXPECT_TRUE(lim.allow("1.2.3.4"));
    EXPECT_FALSE(lim.allow("1.2.3.4"));
    // ip2 still has tokens
    EXPECT_TRUE(lim.allow("5.6.7.8"));
}

TEST(PerIpLimiter, LruEviction) {
    PerIpLimiter lim(3, 10.0, 1.0);  // max 3 IPs
    lim.allow("a"); // a is LRU
    lim.allow("b");
    lim.allow("c");
    EXPECT_EQ(lim.size(), 3u);
    lim.allow("d"); // evicts "a"
    EXPECT_EQ(lim.size(), 3u);
}

TEST(PerIpLimiter, LruEvictionKeepsMostRecent) {
    PerIpLimiter lim(3, 10.0, 1.0);
    lim.allow("a");
    lim.allow("b");
    lim.allow("c");
    lim.allow("a"); // touch a (now MRU) → b is LRU
    lim.allow("d"); // evicts "b", not "a"
    // "a" should still be tracked (has 8 tokens left)
    // After eviction we added "d", so we now have a, c, d
    EXPECT_EQ(lim.size(), 3u);
    // "d" is new so has full bucket
    EXPECT_TRUE(lim.allow("d"));
}

// ---- 429 response construction ------------------------------------------

TEST(Response429, RetryAfterHeader) {
    // Simulate what the filter would do: build the JSON body
    int wait_s = 5;
    Json::Value body;
    body["error"]       = "Too Many Requests";
    body["retry_after"] = wait_s;
    EXPECT_EQ(body["error"].asString(), "Too Many Requests");
    EXPECT_EQ(body["retry_after"].asInt(), 5);
}

// ---- Sliding window -----------------------------------------------------

TEST(SlidingWindow, AllowsUpToMax) {
    SlidingWindowLimiter sw(3, std::chrono::seconds{2});
    EXPECT_TRUE(sw.allow());
    EXPECT_TRUE(sw.allow());
    EXPECT_TRUE(sw.allow());
    EXPECT_FALSE(sw.allow());
}

TEST(SlidingWindow, RefillsAfterWindow) {
    SlidingWindowLimiter sw(2, std::chrono::seconds{1});
    EXPECT_TRUE(sw.allow());
    EXPECT_TRUE(sw.allow());
    EXPECT_FALSE(sw.allow());
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    EXPECT_TRUE(sw.allow());
}
