#include "rate_limiter.hpp"
#include <thread>
#include <algorithm>

RateLimiter::RateLimiter(double rate_per_second, double burst_size)
    : rate_(rate_per_second),
      burst_(burst_size),
      tokens_(burst_size),
      last_refill_(std::chrono::steady_clock::now()) {}

void RateLimiter::refill() {
    const auto now = std::chrono::steady_clock::now();
    const double elapsed =
        std::chrono::duration<double>(now - last_refill_).count();
    tokens_ = std::min(burst_, tokens_ + elapsed * rate_);
    last_refill_ = now;
}

void RateLimiter::acquire() {
    for (;;) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            refill();
            if (tokens_ >= 1.0) {
                tokens_ -= 1.0;
                return;
            }
        }
        // No token available: sleep for the approximate time until one arrives
        const double wait_sec = 1.0 / rate_;
        std::this_thread::sleep_for(
            std::chrono::duration<double>(wait_sec * 0.5));
    }
}

bool RateLimiter::try_acquire() {
    std::lock_guard<std::mutex> lock(mutex_);
    refill();
    if (tokens_ >= 1.0) {
        tokens_ -= 1.0;
        return true;
    }
    return false;
}
