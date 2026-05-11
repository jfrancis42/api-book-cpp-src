#include "github.hpp"
#include <gtest/gtest.h>
#include <chrono>
#include <vector>

using Headers = std::vector<std::pair<std::string, std::string>>;

// ---------------------------------------------------------------------------
// RateLimitState::from_headers
// ---------------------------------------------------------------------------

TEST(RateLimitState, ParsesAllFourHeaders) {
    Headers hdrs = {
        {"x-ratelimit-limit",     "5000"},
        {"x-ratelimit-remaining", "4998"},
        {"x-ratelimit-used",      "2"},
        {"x-ratelimit-reset",     "1735689600"},
    };
    const auto s = RateLimitState::from_headers(hdrs);
    EXPECT_EQ(s.limit,     5000);
    EXPECT_EQ(s.remaining, 4998);
    EXPECT_EQ(s.used,      2);
    EXPECT_EQ(s.reset_at,  1735689600LL);
    EXPECT_TRUE(s.valid());
}

TEST(RateLimitState, ParsesSubsetOfHeaders) {
    // Only limit and remaining — the client might not see all headers
    Headers hdrs = {
        {"x-ratelimit-limit",     "60"},
        {"x-ratelimit-remaining", "0"},
    };
    const auto s = RateLimitState::from_headers(hdrs);
    EXPECT_EQ(s.limit,     60);
    EXPECT_EQ(s.remaining, 0);
    EXPECT_EQ(s.used,      0);   // default
    EXPECT_EQ(s.reset_at,  0LL); // default
}

TEST(RateLimitState, EmptyHeadersProducesInvalidState) {
    const auto s = RateLimitState::from_headers({});
    EXPECT_FALSE(s.valid());
    EXPECT_EQ(s.limit, 0);
}

TEST(RateLimitState, IgnoresUnrelatedHeaders) {
    Headers hdrs = {
        {"content-type",          "application/json"},
        {"x-ratelimit-limit",     "5000"},
        {"x-ratelimit-remaining", "100"},
        {"x-github-request-id",   "ABC:123"},
        {"x-ratelimit-used",      "4900"},
        {"x-ratelimit-reset",     "1735689600"},
    };
    const auto s = RateLimitState::from_headers(hdrs);
    EXPECT_EQ(s.limit,     5000);
    EXPECT_EQ(s.remaining, 100);
    EXPECT_EQ(s.used,      4900);
    EXPECT_TRUE(s.valid());
}

TEST(RateLimitState, ToleratesNonNumericValues) {
    // Malformed headers should not throw; fields should stay at defaults
    Headers hdrs = {
        {"x-ratelimit-limit",     "not-a-number"},
        {"x-ratelimit-remaining", ""},
    };
    // Should not throw
    EXPECT_NO_THROW({
        const auto s = RateLimitState::from_headers(hdrs);
        EXPECT_EQ(s.limit, 0);
        EXPECT_EQ(s.remaining, 0);
    });
}

// ---------------------------------------------------------------------------
// RateLimitState::seconds_until_reset
// ---------------------------------------------------------------------------

TEST(RateLimitState, SecondsUntilReset) {
    RateLimitState s;
    s.limit     = 5000;
    s.remaining = 0;
    s.reset_at  = 1000;
    EXPECT_EQ(s.seconds_until_reset(900), 100);
    EXPECT_EQ(s.seconds_until_reset(1000), 0);
    EXPECT_EQ(s.seconds_until_reset(1100), -100);  // already reset
}

// ---------------------------------------------------------------------------
// ProactiveRateLimiter — no real sleeping; use injectable clock + sleep_fn
// ---------------------------------------------------------------------------

TEST(ProactiveRateLimiter, DoesNotSleepWhenAboveThreshold) {
    bool slept = false;
    auto sleep_fn = [&](std::chrono::milliseconds) { slept = true; };
    auto clock_fn = []() -> std::int64_t { return 1000; };

    ProactiveRateLimiter lim(5, clock_fn, sleep_fn);

    RateLimitState state;
    state.limit     = 5000;
    state.remaining = 100;  // well above threshold of 5
    state.reset_at  = 2000;

    lim.check_before_request(state);
    EXPECT_FALSE(slept);
}

TEST(ProactiveRateLimiter, SleepsWhenAtThreshold) {
    std::chrono::milliseconds slept_for{0};
    auto sleep_fn = [&](std::chrono::milliseconds ms) { slept_for = ms; };
    // Clock says it is t=1000; reset is at t=1060 → 60 seconds to wait
    auto clock_fn = []() -> std::int64_t { return 1000; };

    ProactiveRateLimiter lim(5, clock_fn, sleep_fn);

    RateLimitState state;
    state.limit     = 60;
    state.remaining = 5;   // exactly at threshold
    state.reset_at  = 1060;

    lim.check_before_request(state);
    // Expected: (1060 - 1000) * 1000 + 100 = 60100 ms
    EXPECT_EQ(slept_for.count(), 60100);
}

TEST(ProactiveRateLimiter, SleepsWhenBelowThreshold) {
    std::chrono::milliseconds slept_for{0};
    auto sleep_fn = [&](std::chrono::milliseconds ms) { slept_for = ms; };
    auto clock_fn = []() -> std::int64_t { return 500; };

    ProactiveRateLimiter lim(10, clock_fn, sleep_fn);

    RateLimitState state;
    state.limit     = 60;
    state.remaining = 2;   // below threshold of 10
    state.reset_at  = 560;

    lim.check_before_request(state);
    EXPECT_EQ(slept_for.count(), 60100); // (560-500)*1000 + 100
}

TEST(ProactiveRateLimiter, DoesNotSleepWhenResetAlreadyPassed) {
    bool slept = false;
    auto sleep_fn = [&](std::chrono::milliseconds) { slept = true; };
    // Clock is past the reset time
    auto clock_fn = []() -> std::int64_t { return 9999; };

    ProactiveRateLimiter lim(5, clock_fn, sleep_fn);

    RateLimitState state;
    state.limit     = 60;
    state.remaining = 0;
    state.reset_at  = 1000;  // in the past

    lim.check_before_request(state);
    EXPECT_FALSE(slept);
}

TEST(ProactiveRateLimiter, DoesNotSleepWithInvalidState) {
    bool slept = false;
    auto sleep_fn = [&](std::chrono::milliseconds) { slept = true; };
    auto clock_fn = []() -> std::int64_t { return 1000; };

    ProactiveRateLimiter lim(5, clock_fn, sleep_fn);

    // Invalid state (limit == 0 means we've never seen rate limit headers)
    RateLimitState state;  // default-constructed: limit=0

    lim.check_before_request(state);
    EXPECT_FALSE(slept);
}

TEST(ProactiveRateLimiter, DefaultThresholdIs5) {
    auto clock_fn = []() -> std::int64_t { return 0; };
    ProactiveRateLimiter lim(5, clock_fn, [](std::chrono::milliseconds){});
    EXPECT_EQ(lim.threshold(), 5);
}

// ---------------------------------------------------------------------------
// State tracking across multiple mock responses
// ---------------------------------------------------------------------------

TEST(RateLimitStateTracking, StateUpdatesAfterEachResponse) {
    // Simulate two sequential responses from the API with decreasing remaining
    Headers first_response = {
        {"x-ratelimit-limit",     "5000"},
        {"x-ratelimit-remaining", "4999"},
        {"x-ratelimit-used",      "1"},
        {"x-ratelimit-reset",     "1735689600"},
    };
    Headers second_response = {
        {"x-ratelimit-limit",     "5000"},
        {"x-ratelimit-remaining", "4998"},
        {"x-ratelimit-used",      "2"},
        {"x-ratelimit-reset",     "1735689600"},
    };

    RateLimitState state = RateLimitState::from_headers(first_response);
    EXPECT_EQ(state.remaining, 4999);

    state = RateLimitState::from_headers(second_response);
    EXPECT_EQ(state.remaining, 4998);
    EXPECT_EQ(state.used, 2);
}
