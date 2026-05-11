#pragma once
#include <nlohmann/json.hpp>
#include <string>
#include <stdexcept>
#include <optional>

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

// A minimal GitHub client used for concurrency examples.
// Each call is independent; the class is safe to share across threads
// because it holds no mutable state beyond the token (which is only read).
class GitHubClient {
public:
    explicit GitHubClient(std::string token = "");

    GitHubUser get_user(const std::string& username);

private:
    std::string token_;

    struct RawResponse {
        long status_code{};
        std::string body;
    };
    RawResponse do_get(const std::string& url);
};
