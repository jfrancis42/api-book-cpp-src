#pragma once
#include "github_types.hpp"
#include "connection_pool.hpp"
#include "http_cache.hpp"
#include "rate_limit.hpp"
#include "retry.hpp"
#include <curl/curl.h>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// ClientConfig (from chapter 14, carried forward)
// ---------------------------------------------------------------------------
struct ClientConfig {
    std::string api_base{"https://api.github.com"};
    int timeout_ms{30'000};
    int connect_timeout_ms{5'000};
    int max_redirects{5};
    std::string user_agent{"raw-connections-book/1.0"};
    bool verify_ssl{true};
    std::optional<std::string> proxy;
    std::size_t pool_size{8};
    bool caching_enabled{true};
    RetryConfig retry;
};

// ---------------------------------------------------------------------------
// RawResponse
// ---------------------------------------------------------------------------
struct RawResponse {
    long status_code{};
    std::string body;
    std::vector<std::pair<std::string, std::string>> headers;

    std::optional<std::string> header(const std::string& name) const;
    std::optional<std::string> next_page_url() const;
    std::optional<RateLimitInfo> rate_limit() const;
};

// ---------------------------------------------------------------------------
// GitHubClient
//
// Complete GitHub API client combining:
//   - Connection pool (Chapter 14)
//   - Retry with exponential backoff (Chapter 11)
//   - HTTP caching with ETags (Chapter 13)
//   - Rate limit awareness (Chapter 10)
//   - Pagination (Chapter 12)
//   - Bearer token auth (Chapter 6)
// ---------------------------------------------------------------------------
class GitHubClient {
public:
    explicit GitHubClient(const ClientConfig& config, std::string token);

    // User API
    GitHubUser get_user(const std::string& username);

    // Repository API
    Repo get_repo(const std::string& owner, const std::string& repo);
    std::vector<Repo> list_repos(const std::string& username,
                                  const Page& page = Page{});

    // Search
    SearchResult search_repos(const std::string& query,
                               const Page& page = Page{});

    // Issues API
    std::vector<Issue> list_issues(const std::string& owner,
                                    const std::string& repo,
                                    const Page& page = Page{});
    Issue create_issue(const std::string& owner, const std::string& repo,
                       const CreateIssueRequest& req);
    Issue update_issue(const std::string& owner, const std::string& repo,
                       int number, const UpdateIssueRequest& req);

    // Cache management
    void clear_cache() { cache_.clear(); }
    std::size_t cache_size() const { return cache_.size(); }

    // Last rate limit info (updated after each request)
    std::optional<RateLimitInfo> last_rate_limit() const {
        std::lock_guard<std::mutex> lock(rl_mutex_);
        return last_rate_limit_;
    }

    const ClientConfig& config() const { return config_; }

private:
    ClientConfig config_;
    std::string token_;
    ConnectionPool pool_;
    ResponseCache cache_;
    mutable std::mutex rl_mutex_;
    std::optional<RateLimitInfo> last_rate_limit_;

    // Core HTTP primitives
    RawResponse do_get(const std::string& path,
                        const std::map<std::string, std::string>& params = {});
    RawResponse do_post(const std::string& path, const std::string& json_body);
    RawResponse do_patch(const std::string& path, const std::string& json_body);

    // Apply config to a curl handle
    void apply_config(CURL* curl) const;

    // Build URL with query params
    static std::string build_url(const std::string& base,
                                  const std::string& path,
                                  const std::map<std::string, std::string>& params);

    // Update cached rate limit info
    void update_rate_limit(const RawResponse& resp);

    // Check and handle non-2xx responses
    static void check_response(const RawResponse& resp, const std::string& context);
};

// ---------------------------------------------------------------------------
// GitHubClientBuilder (builder pattern)
// ---------------------------------------------------------------------------
class GitHubClientBuilder {
public:
    GitHubClientBuilder& token(std::string t)        { token_ = std::move(t); return *this; }
    GitHubClientBuilder& api_base(std::string b)     { config_.api_base = std::move(b); return *this; }
    GitHubClientBuilder& timeout_ms(int ms)          { config_.timeout_ms = ms; return *this; }
    GitHubClientBuilder& pool_size(std::size_t s)    { config_.pool_size = s; return *this; }
    GitHubClientBuilder& caching(bool enabled)       { config_.caching_enabled = enabled; return *this; }
    GitHubClientBuilder& verify_ssl(bool v)          { config_.verify_ssl = v; return *this; }
    GitHubClientBuilder& max_retries(int n)          { config_.retry.max_attempts = n; return *this; }
    GitHubClientBuilder& user_agent(std::string ua)  { config_.user_agent = std::move(ua); return *this; }

    GitHubClient build() {
        return GitHubClient(config_, token_);
    }

private:
    ClientConfig config_;
    std::string token_;
};
