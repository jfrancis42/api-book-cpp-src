#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>
#include <chrono>
#include <functional>
#include <cstdint>

inline std::string g_api_base = "https://api.github.com";

// ---------------------------------------------------------------------------
// Errors
// ---------------------------------------------------------------------------
class GitHubError : public std::runtime_error {
public:
    int status_code;
    explicit GitHubError(int code, const std::string& msg)
        : std::runtime_error(msg), status_code(code) {}
};

// ---------------------------------------------------------------------------
// Rate limit state — populated from response headers
// ---------------------------------------------------------------------------
struct RateLimitState {
    int limit{};        // X-RateLimit-Limit
    int remaining{};    // X-RateLimit-Remaining
    int used{};         // X-RateLimit-Used
    // Unix timestamp when the limit resets
    std::int64_t reset_at{};

    bool valid() const { return limit > 0; }

    // Seconds until reset (may be negative if already reset)
    std::int64_t seconds_until_reset(std::int64_t now_unix) const {
        return reset_at - now_unix;
    }

    // Parse from a map of header name -> value
    static RateLimitState from_headers(
        const std::vector<std::pair<std::string, std::string>>& headers);
};

// ---------------------------------------------------------------------------
// Clock abstraction — injectable for testing
// ---------------------------------------------------------------------------
using ClockFn = std::function<std::int64_t()>;

// Default clock: current Unix time
inline std::int64_t real_clock() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

// ---------------------------------------------------------------------------
// Proactive rate limiter — checks remaining before each request
// ---------------------------------------------------------------------------
class ProactiveRateLimiter {
public:
    // threshold: if remaining <= threshold, sleep until reset
    // sleep_fn: injectable sleep (so tests don't actually sleep)
    explicit ProactiveRateLimiter(
        int threshold = 5,
        ClockFn clock = real_clock,
        std::function<void(std::chrono::milliseconds)> sleep_fn = nullptr);

    // Call before making an API request.
    // If remaining <= threshold and we know the reset time, sleeps until reset.
    void check_before_request(const RateLimitState& state);

    int threshold() const { return threshold_; }

private:
    int threshold_;
    ClockFn clock_;
    std::function<void(std::chrono::milliseconds)> sleep_fn_;
};

// ---------------------------------------------------------------------------
// Domain types
// ---------------------------------------------------------------------------
struct Issue {
    int number{};
    std::string title;
    std::string state;
    static Issue from_json(const nlohmann::json& j);
};

// ---------------------------------------------------------------------------
// Client
// ---------------------------------------------------------------------------
class GitHubClient {
public:
    explicit GitHubClient(std::string token = "",
                          std::optional<ProactiveRateLimiter> limiter = std::nullopt);

    // Access the current rate limit state (updated after every response)
    const RateLimitState& rate_limit_state() const { return rl_state_; }

    Issue get_issue(const std::string& owner,
                    const std::string& repo,
                    int number);

private:
    std::string token_;
    RateLimitState rl_state_;
    std::optional<ProactiveRateLimiter> limiter_;

    struct Response {
        long status_code{};
        std::string body;
        std::vector<std::pair<std::string,std::string>> headers;
    };

    Response do_get(const std::string& path);
};
