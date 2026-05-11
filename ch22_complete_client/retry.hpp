#pragma once
#include <chrono>
#include <functional>

struct RetryConfig {
    int max_attempts{3};
    std::chrono::milliseconds initial_delay{500};
    double backoff_multiplier{2.0};
    std::chrono::milliseconds max_delay{30'000};
};

// Retry `fn` up to cfg.max_attempts times on exception.
// `is_retryable(exception)` controls whether to retry.
// Returns the result of fn on success; rethrows on final failure.
template<typename F, typename IsRetryable>
auto retry_with_backoff(F fn, IsRetryable is_retryable,
                         const RetryConfig& cfg = RetryConfig{})
    -> decltype(fn()) {

    auto delay = cfg.initial_delay;
    int attempts = 0;

    while (true) {
        try {
            return fn();
        } catch (...) {
            ++attempts;
            if (attempts >= cfg.max_attempts || !is_retryable(std::current_exception()))
                throw;
            std::this_thread::sleep_for(delay);
            delay = std::min(cfg.max_delay,
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::duration<double, std::milli>(
                        delay.count() * cfg.backoff_multiplier)));
        }
    }
}
