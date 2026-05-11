#pragma once
#include "cache.hpp"
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>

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
// Domain types
// ---------------------------------------------------------------------------
struct Issue {
    int number{};
    std::string title;
    std::string state;
    static Issue from_json(const nlohmann::json& j);
};

// ---------------------------------------------------------------------------
// CachingGitHubClient
//
// Wraps a ResponseCache. On GET:
//   - If cached entry exists: add If-None-Match / If-Modified-Since headers.
//   - On 200: update cache, return new body.
//   - On 304: return cached body (doesn't count against rate limit).
// ---------------------------------------------------------------------------
class CachingGitHubClient {
public:
    explicit CachingGitHubClient(std::string token = "",
                                  ResponseCache* cache = nullptr);

    Issue get_issue(const std::string& owner,
                    const std::string& repo,
                    int number);

    // Expose the cache for inspection in tests / monitoring
    const ResponseCache* cache() const { return cache_; }

private:
    std::string    token_;
    ResponseCache* cache_;
    ResponseCache  owned_cache_; // used if cache == nullptr

    struct RawResponse {
        long   status_code{};
        std::string body;
        std::vector<std::pair<std::string,std::string>> headers;
    };

    // Perform a GET with optional conditional headers injected.
    // Returns the raw server response.
    RawResponse do_get(const std::string& url,
                       const std::vector<std::pair<std::string,std::string>>& extra_headers = {});
};
