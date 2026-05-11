#pragma once
#include <chrono>
#include <mutex>

// ---------------------------------------------------------------------------
// RateLimiter
//
// Token-bucket rate limiter. Accumulates tokens at `rate_per_second`
// up to `burst_size`. Each call to acquire() consumes one token.
// If no token is available, acquire() blocks until one is.
//
// Thread-safe.
// ---------------------------------------------------------------------------
class RateLimiter {
public:
    // rate_per_second: average calls allowed per second
    // burst_size:      maximum tokens that can accumulate (for bursting)
    explicit RateLimiter(double rate_per_second, double burst_size = 1.0);

    // Block until a token is available, then consume it.
    void acquire();

    // Try to acquire a token without blocking.
    // Returns true if successful, false if no token is available.
    bool try_acquire();

private:
    const double rate_;   // tokens per second
    const double burst_;  // maximum token bucket size
    double tokens_;       // current token count
    std::chrono::steady_clock::time_point last_refill_;
    std::mutex mutex_;

    // Add tokens based on elapsed time (called under mutex_)
    void refill();
};
