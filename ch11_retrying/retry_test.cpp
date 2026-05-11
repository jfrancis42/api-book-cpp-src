#include "retry.hpp"
#include <gtest/gtest.h>
#include <vector>
#include <stdexcept>

// ---------------------------------------------------------------------------
// Helper: a callable that fails N times then succeeds
// ---------------------------------------------------------------------------
struct FailNTimes {
    int remaining_failures;
    int call_count = 0;
    int return_value;

    // Throws GitHubError(code) for the first `remaining_failures` calls,
    // then returns `return_value`.
    explicit FailNTimes(int failures, int code = 503,
                        std::optional<int> retry_after = std::nullopt,
                        int value = 42)
        : remaining_failures(failures), return_value(value),
          code_(code), retry_after_(retry_after) {}

    int operator()() {
        ++call_count;
        if (remaining_failures-- > 0)
            throw GitHubError(code_, "error", retry_after_);
        return return_value;
    }

    int code_;
    std::optional<int> retry_after_;
};

struct AlwaysNetworkFail {
    int call_count = 0;
    int operator()() {
        ++call_count;
        throw NetworkError("connection refused");
    }
};

// ---------------------------------------------------------------------------
// RetryPolicy::delay_ms_for_attempt
// ---------------------------------------------------------------------------

TEST(RetryPolicy, FirstDelay) {
    RetryPolicy p{3, 500, 30000, 2.0};
    EXPECT_EQ(p.delay_ms_for_attempt(0), 500);
}

TEST(RetryPolicy, SecondDelay) {
    RetryPolicy p{3, 500, 30000, 2.0};
    EXPECT_EQ(p.delay_ms_for_attempt(1), 1000);
}

TEST(RetryPolicy, ThirdDelay) {
    RetryPolicy p{3, 500, 30000, 2.0};
    EXPECT_EQ(p.delay_ms_for_attempt(2), 2000);
}

TEST(RetryPolicy, DelayCapsAtMaxDelay) {
    RetryPolicy p{10, 1000, 5000, 2.0};
    // After enough doublings: 1000 -> 2000 -> 4000 -> 8000 (capped at 5000)
    EXPECT_EQ(p.delay_ms_for_attempt(3), 5000);
    EXPECT_EQ(p.delay_ms_for_attempt(9), 5000);
}

TEST(RetryPolicy, DelayWithMultiplierOne) {
    RetryPolicy p{5, 200, 10000, 1.0};
    EXPECT_EQ(p.delay_ms_for_attempt(0), 200);
    EXPECT_EQ(p.delay_ms_for_attempt(3), 200);
}

// ---------------------------------------------------------------------------
// retry_with_backoff — success paths
// ---------------------------------------------------------------------------

TEST(RetryWithBackoff, SucceedsFirstAttempt) {
    std::vector<std::chrono::milliseconds> sleeps;
    auto sleep_fn = [&](std::chrono::milliseconds ms) { sleeps.push_back(ms); };

    RetryPolicy policy{3, 100, 5000, 2.0};
    FailNTimes fn(0); // succeeds immediately

    const int result = retry_with_backoff([&]{ return fn(); }, policy, sleep_fn);
    EXPECT_EQ(result, 42);
    EXPECT_EQ(fn.call_count, 1);
    EXPECT_TRUE(sleeps.empty());
}

TEST(RetryWithBackoff, SucceedsAfterOneRetry) {
    std::vector<std::chrono::milliseconds> sleeps;
    auto sleep_fn = [&](std::chrono::milliseconds ms) { sleeps.push_back(ms); };

    RetryPolicy policy{3, 100, 5000, 2.0};
    FailNTimes fn(1, 503); // fails once with 503, then succeeds

    const int result = retry_with_backoff([&]{ return fn(); }, policy, sleep_fn);
    EXPECT_EQ(result, 42);
    EXPECT_EQ(fn.call_count, 2);
    ASSERT_EQ(sleeps.size(), 1u);
    EXPECT_EQ(sleeps[0].count(), 100); // initial_delay_ms for attempt 0
}

TEST(RetryWithBackoff, SucceedsAfterTwoRetries) {
    std::vector<std::chrono::milliseconds> sleeps;
    auto sleep_fn = [&](std::chrono::milliseconds ms) { sleeps.push_back(ms); };

    RetryPolicy policy{3, 100, 5000, 2.0};
    FailNTimes fn(2, 503);

    retry_with_backoff([&]{ return fn(); }, policy, sleep_fn);
    EXPECT_EQ(fn.call_count, 3);
    ASSERT_EQ(sleeps.size(), 2u);
    EXPECT_EQ(sleeps[0].count(), 100); // attempt 0
    EXPECT_EQ(sleeps[1].count(), 200); // attempt 1: 100 * 2
}

// ---------------------------------------------------------------------------
// retry_with_backoff — exhaustion
// ---------------------------------------------------------------------------

TEST(RetryWithBackoff, ThrowsAfterMaxAttempts) {
    std::vector<std::chrono::milliseconds> sleeps;
    auto sleep_fn = [&](std::chrono::milliseconds ms) { sleeps.push_back(ms); };

    RetryPolicy policy{3, 100, 5000, 2.0};
    FailNTimes fn(99, 503); // always fails

    EXPECT_THROW(
        retry_with_backoff([&]{ return fn(); }, policy, sleep_fn),
        GitHubError
    );
    EXPECT_EQ(fn.call_count, 3);          // max_attempts = 3
    EXPECT_EQ(sleeps.size(), 2u);         // slept between attempts 0→1 and 1→2
}

// ---------------------------------------------------------------------------
// retry_with_backoff — non-retryable errors
// ---------------------------------------------------------------------------

TEST(RetryWithBackoff, DoesNotRetryOn404) {
    std::vector<std::chrono::milliseconds> sleeps;
    auto sleep_fn = [&](std::chrono::milliseconds ms) { sleeps.push_back(ms); };

    RetryPolicy policy{3, 100, 5000, 2.0};
    FailNTimes fn(99, 404); // always throws 404

    EXPECT_THROW(
        retry_with_backoff([&]{ return fn(); }, policy, sleep_fn),
        GitHubError
    );
    // Must not retry — 404 is not retryable
    EXPECT_EQ(fn.call_count, 1);
    EXPECT_TRUE(sleeps.empty());
}

TEST(RetryWithBackoff, DoesNotRetryOn401) {
    auto sleep_fn = [](std::chrono::milliseconds){};
    RetryPolicy policy{3, 100, 5000, 2.0};
    FailNTimes fn(99, 401);

    EXPECT_THROW(
        retry_with_backoff([&]{ return fn(); }, policy, sleep_fn),
        GitHubError
    );
    EXPECT_EQ(fn.call_count, 1);
}

TEST(RetryWithBackoff, DoesNotRetryOn422) {
    auto sleep_fn = [](std::chrono::milliseconds){};
    RetryPolicy policy{3, 100, 5000, 2.0};
    FailNTimes fn(99, 422);

    EXPECT_THROW(
        retry_with_backoff([&]{ return fn(); }, policy, sleep_fn),
        GitHubError
    );
    EXPECT_EQ(fn.call_count, 1);
}

// ---------------------------------------------------------------------------
// retry_with_backoff — Retry-After header on 429
// ---------------------------------------------------------------------------

TEST(RetryWithBackoff, HonoursRetryAfterHeader) {
    std::vector<std::chrono::milliseconds> sleeps;
    auto sleep_fn = [&](std::chrono::milliseconds ms) { sleeps.push_back(ms); };

    RetryPolicy policy{3, 100, 60000, 2.0};
    // 429 with Retry-After: 30 seconds
    FailNTimes fn(1, 429, 30);

    retry_with_backoff([&]{ return fn(); }, policy, sleep_fn);
    ASSERT_EQ(sleeps.size(), 1u);
    // Should use Retry-After (30s = 30000ms), not the backoff calculation
    EXPECT_EQ(sleeps[0].count(), 30000);
}

TEST(RetryWithBackoff, CapsRetryAfterAtMaxDelay) {
    std::vector<std::chrono::milliseconds> sleeps;
    auto sleep_fn = [&](std::chrono::milliseconds ms) { sleeps.push_back(ms); };

    RetryPolicy policy{3, 100, 5000, 2.0}; // max_delay_ms = 5000
    // Retry-After of 3600 seconds (1 hour)
    FailNTimes fn(1, 429, 3600);

    retry_with_backoff([&]{ return fn(); }, policy, sleep_fn);
    ASSERT_EQ(sleeps.size(), 1u);
    EXPECT_EQ(sleeps[0].count(), 5000); // capped at max_delay_ms
}

// ---------------------------------------------------------------------------
// retry_with_backoff — NetworkError
// ---------------------------------------------------------------------------

TEST(RetryWithBackoff, RetriesNetworkError) {
    std::vector<std::chrono::milliseconds> sleeps;
    auto sleep_fn = [&](std::chrono::milliseconds ms) { sleeps.push_back(ms); };

    RetryPolicy policy{3, 200, 5000, 2.0};
    AlwaysNetworkFail fn;

    EXPECT_THROW(
        retry_with_backoff([&]{ return fn(); }, policy, sleep_fn),
        NetworkError
    );
    EXPECT_EQ(fn.call_count, 3);
    EXPECT_EQ(sleeps.size(), 2u);
    EXPECT_EQ(sleeps[0].count(), 200);
    EXPECT_EQ(sleeps[1].count(), 400);
}

// ---------------------------------------------------------------------------
// retry_with_backoff — max_attempts = 1 (no retry)
// ---------------------------------------------------------------------------

TEST(RetryWithBackoff, MaxAttemptsOneNeverRetries) {
    auto sleep_fn = [](std::chrono::milliseconds){};
    RetryPolicy policy{1, 100, 5000, 2.0};
    FailNTimes fn(99, 503);

    EXPECT_THROW(
        retry_with_backoff([&]{ return fn(); }, policy, sleep_fn),
        GitHubError
    );
    EXPECT_EQ(fn.call_count, 1);
}

// ---------------------------------------------------------------------------
// is_retryable
// ---------------------------------------------------------------------------

TEST(IsRetryable, RetryOn429And5xx) {
    EXPECT_TRUE(is_retryable(GitHubError{429, "rate limit"}));
    EXPECT_TRUE(is_retryable(GitHubError{500, "server error"}));
    EXPECT_TRUE(is_retryable(GitHubError{503, "service unavailable"}));
}

TEST(IsRetryable, DoNotRetryOn4xx) {
    EXPECT_FALSE(is_retryable(GitHubError{400, "bad request"}));
    EXPECT_FALSE(is_retryable(GitHubError{401, "unauthorized"}));
    EXPECT_FALSE(is_retryable(GitHubError{404, "not found"}));
    EXPECT_FALSE(is_retryable(GitHubError{422, "unprocessable"}));
}

TEST(IsRetryable, AlwaysRetryNetworkError) {
    EXPECT_TRUE(is_retryable(NetworkError{"connection refused"}));
}
