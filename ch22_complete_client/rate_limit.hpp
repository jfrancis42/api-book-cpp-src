#pragma once
#include "github_types.hpp"
#include <optional>
#include <string>
#include <vector>
#include <chrono>
#include <thread>

// Parse rate limit headers from a response header list.
// Headers are expected lowercased.
std::optional<RateLimitInfo> parse_rate_limit(
    const std::vector<std::pair<std::string, std::string>>& headers);

// If remaining == 0, sleep until reset_timestamp + 1 second.
void wait_if_rate_limited(const RateLimitInfo& info);
