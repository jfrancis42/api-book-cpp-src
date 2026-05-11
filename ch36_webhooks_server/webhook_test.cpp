#include "webhook_delivery.hpp"
#include "delivery_worker.hpp"
#include <gtest/gtest.h>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <vector>

// ---- HMAC signing -------------------------------------------------------

TEST(HmacSign, Format) {
    auto sig = sign_payload("mysecret", R"({"event":"test"})");
    EXPECT_EQ(sig.substr(0, 7), "sha256=");
    EXPECT_EQ(sig.size(), 7u + 64u);  // sha256= + 64 hex chars
}

TEST(HmacSign, Deterministic) {
    std::string payload = R"({"id":1})";
    auto s1 = sign_payload("key", payload);
    auto s2 = sign_payload("key", payload);
    EXPECT_EQ(s1, s2);
}

TEST(HmacSign, DifferentKeysProduceDifferentSigs) {
    std::string payload = "data";
    auto s1 = sign_payload("key1", payload);
    auto s2 = sign_payload("key2", payload);
    EXPECT_NE(s1, s2);
}

// ---- Retry delay --------------------------------------------------------

TEST(RetryDelay, FirstAttemptZero) {
    EXPECT_EQ(retry_delay(0).count(), 0);
}

TEST(RetryDelay, ExponentialBackoff) {
    EXPECT_EQ(retry_delay(1), std::chrono::seconds{1});
    EXPECT_EQ(retry_delay(2), std::chrono::seconds{2});
    EXPECT_EQ(retry_delay(3), std::chrono::seconds{4});
}

// ---- DeliveryWorker: queue operations -----------------------------------

TEST(DeliveryWorker, EnqueueAndProcess) {
    std::mutex mu;
    std::condition_variable cv;
    std::vector<WebhookDelivery> results;

    auto http_fn = [](const std::string &, const std::string &,
                      const std::string &, const std::string &)
        -> std::pair<int,std::string> { return {200, ""}; };

    DeliveryWorker worker(http_fn,
        [&](const WebhookDelivery &d) {
            std::lock_guard<std::mutex> lk(mu);
            results.push_back(d);
            cv.notify_all();
        });

    WebhookDelivery d;
    d.url = "http://localhost/wh"; d.event_type = "x"; d.payload = "{}";
    d.secret = "s"; d.max_attempts = 1;
    worker.enqueue(d);

    std::unique_lock<std::mutex> lk(mu);
    cv.wait_for(lk, std::chrono::seconds{5},
                [&] { return !results.empty(); });
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].log.size(), 1u);
    EXPECT_TRUE(results[0].log[0].success);
}

// ---- Retry count --------------------------------------------------------

TEST(DeliveryWorker, RetriesOnFailure) {
    std::mutex mu;
    std::condition_variable cv;
    std::vector<WebhookDelivery> results;
    std::atomic<int> call_count{0};

    auto http_fn = [&](const std::string &, const std::string &,
                       const std::string &, const std::string &)
        -> std::pair<int,std::string>
    {
        ++call_count;
        return {500, "server error"};
    };

    DeliveryWorker worker(http_fn,
        [&](const WebhookDelivery &d) {
            std::lock_guard<std::mutex> lk(mu);
            results.push_back(d);
            cv.notify_all();
        });

    WebhookDelivery d;
    d.url = "http://localhost/wh"; d.event_type = "x"; d.payload = "{}";
    d.secret = "s"; d.max_attempts = 3;
    worker.enqueue(d);

    std::unique_lock<std::mutex> lk(mu);
    cv.wait_for(lk, std::chrono::seconds{10},
                [&] { return !results.empty(); });
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].log.size(), 3u);
    EXPECT_FALSE(results[0].log.back().success);
    EXPECT_EQ(call_count.load(), 3);
}

// ---- Delivery log entries -----------------------------------------------

TEST(DeliveryWorker, LogEntries) {
    std::mutex mu;
    std::condition_variable cv;
    std::vector<WebhookDelivery> results;

    auto http_fn = [](const std::string &, const std::string &,
                      const std::string &, const std::string &)
        -> std::pair<int,std::string> { return {201, ""}; };

    DeliveryWorker worker(http_fn,
        [&](const WebhookDelivery &d) {
            std::lock_guard<std::mutex> lk(mu);
            results.push_back(d);
            cv.notify_all();
        });

    WebhookDelivery d;
    d.url = "http://a"; d.event_type = "push"; d.payload = R"({"x":1})";
    d.secret = "k"; d.max_attempts = 1;
    worker.enqueue(d);

    std::unique_lock<std::mutex> lk(mu);
    cv.wait_for(lk, std::chrono::seconds{5},
                [&] { return !results.empty(); });

    ASSERT_FALSE(results.empty());
    const auto &attempt = results[0].log[0];
    EXPECT_EQ(attempt.status_code, 201);
    EXPECT_TRUE(attempt.success);
    EXPECT_LT(attempt.timestamp.time_since_epoch().count(),
              std::chrono::system_clock::now().time_since_epoch().count() + 1000);
}
