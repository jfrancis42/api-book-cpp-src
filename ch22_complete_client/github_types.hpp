#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>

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
struct GitHubUser {
    std::string login;
    std::string name;
    std::string bio;
    int public_repos{};
    int followers{};
    static GitHubUser from_json(const nlohmann::json& j);
};

struct Repo {
    std::string full_name;
    std::string name;
    std::optional<std::string> description;
    std::optional<std::string> language;
    int stargazers_count{};
    bool is_private{};
    static Repo from_json(const nlohmann::json& j);
};

struct Issue {
    int number{};
    std::string title;
    std::string state;
    std::string body;
    static Issue from_json(const nlohmann::json& j);
};

struct CreateIssueRequest {
    std::string title;
    std::string body;
    std::vector<std::string> labels;
    std::vector<std::string> assignees;

    nlohmann::json to_json() const;
};

struct UpdateIssueRequest {
    std::optional<std::string> title;
    std::optional<std::string> body;
    std::optional<std::string> state;  // "open" or "closed"

    nlohmann::json to_json() const;
};

struct SearchResult {
    int total_count{};
    std::vector<Repo> items;
};

// ---------------------------------------------------------------------------
// Pagination
// ---------------------------------------------------------------------------
struct Page {
    int page{1};
    int per_page{30};
};

// Rate limit info from response headers
struct RateLimitInfo {
    int limit{5000};
    int remaining{5000};
    long long reset_timestamp{};
    bool is_exhausted() const { return remaining == 0; }
};
