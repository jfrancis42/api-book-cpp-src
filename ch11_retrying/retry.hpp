#pragma once
#include <chrono>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <algorithm>
#include <thread>

// ---------------------------------------------------------------------------
// Errors
// ---------------------------------------------------------------------------
class GitHubError : public std::runtime_error {
public:
    int status_code;
    std::optional<int> retry_after; // seconds, from Retry-After header

    explicit GitHubError(int code, const std::string& msg,
                         std::optional<int> retry_after = std::nullopt)
        : std::runtime_error(msg), status_code(code),
          retry_after(retry_after) {}
};

class NetworkError : public std::runtime_error {
public:
    explicit NetworkError(const std::string& msg)
        : std::runtime_error(msg) {}
};

// ---------------------------------------------------------------------------
// RetryPolicy
// ---------------------------------------------------------------------------
struct RetryPolicy {
    int max_attempts{3};         // total attempts (1 = no retry)
    int initial_delay_ms{500};   // delay before second attempt
    int max_delay_ms{30000};     // cap on any single delay
    double multiplier{2.0};      // exponential backoff factor

    // Compute delay for attempt N (0-based: after attempt 0, before attempt 1)
    int delay_ms_for_attempt(int attempt) const {
        if (attempt <= 0) return initial_delay_ms;
        double d = static_cast<double>(initial_delay_ms);
        for (int i = 0; i < attempt; ++i) d *= multiplier;
        return static_cast<int>(std::min(d, static_cast<double>(max_delay_ms)));
    }
};

// ---------------------------------------------------------------------------
// Should this error trigger a retry?
// ---------------------------------------------------------------------------
inline bool is_retryable(const GitHubError& e) {
    return e.status_code == 429 || e.status_code >= 500;
}

inline bool is_retryable(const NetworkError&) {
    return true;
}

// ---------------------------------------------------------------------------
// retry_with_backoff
//
// Calls `fn()` up to policy.max_attempts times.
// On retryable failure, sleeps for the computed delay before trying again.
// On non-retryable failure, rethrows immediately.
// On exhausting all attempts, rethrows the last exception.
//
// sleep_fn: injectable; defaults to std::this_thread::sleep_for
// ---------------------------------------------------------------------------
template<typename Fn>
auto retry_with_backoff(
        Fn&& fn,
        const RetryPolicy& policy,
        std::function<void(std::chrono::milliseconds)> sleep_fn =
            [](std::chrono::milliseconds ms) {
                std::this_thread::sleep_for(ms);
            })
    -> decltype(fn()) {

    for (int attempt = 0; attempt < policy.max_attempts; ++attempt) {
        try {
            return fn();
        } catch (const GitHubError& e) {
            if (!is_retryable(e) || attempt + 1 >= policy.max_attempts) throw;

            int delay = policy.delay_ms_for_attempt(attempt);
            // If the server told us exactly how long to wait, honour it
            if (e.retry_after) {
                delay = std::min(*e.retry_after * 1000, policy.max_delay_ms);
            }
            sleep_fn(std::chrono::milliseconds{delay});
        } catch (const NetworkError&) {
            if (attempt + 1 >= policy.max_attempts) throw;
            const int delay = policy.delay_ms_for_attempt(attempt);
            sleep_fn(std::chrono::milliseconds{delay});
        }
    }
    // Unreachable: loop always exits via return or throw
    throw std::logic_error("retry_with_backoff: unreachable");
}
