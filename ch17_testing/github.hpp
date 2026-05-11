#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>
#include <map>
#include <stdexcept>

// Allow overriding the API base URL for testing
inline std::string g_api_base = "https://api.github.com";

class GitHubError : public std::runtime_error {
public:
    int status_code;
    explicit GitHubError(int code, const std::string& msg)
        : std::runtime_error(msg), status_code(code) {}
};

struct GitHubUser {
    std::string login;
    std::string name;
    int public_repos{};
    int followers{};
    static GitHubUser from_json(const nlohmann::json& j);
};

struct RateLimitInfo {
    int limit{};
    int remaining{};
    long long reset_timestamp{};
};

// Full HTTP response details exposed for testing
struct HttpResponse {
    long status_code{};
    std::string body;
    std::map<std::string, std::string> headers;

    std::optional<RateLimitInfo> rate_limit() const;
    std::optional<std::string> link_header() const;
};

class GitHubClient {
public:
    explicit GitHubClient(std::string token = "",
                          std::string api_base = g_api_base);

    GitHubUser get_user(const std::string& username);

    // Low-level: returns full HTTP response for inspection in tests
    HttpResponse get_raw(const std::string& path);

private:
    std::string token_;
    std::string api_base_;
};
