#include "rate_limit.hpp"
#include <chrono>
#include <thread>

std::optional<RateLimitInfo> parse_rate_limit(
        const std::vector<std::pair<std::string, std::string>>& headers) {
    RateLimitInfo info;
    bool found = false;

    for (const auto& [name, value] : headers) {
        if (name == "x-ratelimit-limit") {
            try { info.limit = std::stoi(value); found = true; } catch (...) {}
        } else if (name == "x-ratelimit-remaining") {
            try { info.remaining = std::stoi(value); found = true; } catch (...) {}
        } else if (name == "x-ratelimit-reset") {
            try { info.reset_timestamp = std::stoll(value); found = true; } catch (...) {}
        }
    }

    if (!found) return std::nullopt;
    return info;
}

void wait_if_rate_limited(const RateLimitInfo& info) {
    if (!info.is_exhausted()) return;

    using namespace std::chrono;
    const auto reset_time = system_clock::time_point{
        seconds{info.reset_timestamp + 1}
    };
    const auto now = system_clock::now();
    if (reset_time > now) {
        std::this_thread::sleep_until(reset_time);
    }
}
