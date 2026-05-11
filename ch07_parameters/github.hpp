#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>

inline std::string g_api_base = "https://api.github.com";

struct Repo {
    std::string full_name;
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
    static Issue from_json(const nlohmann::json& j);
};

class GitHubError : public std::runtime_error {
public:
    int status_code;
    explicit GitHubError(int code, const std::string& msg)
        : std::runtime_error(msg), status_code(code) {}
};

struct RepoOptions {
    std::optional<std::string> type;      // "all", "owner", "public", "private"
    std::optional<std::string> sort;      // "created", "updated", "pushed", "full_name"
    std::optional<std::string> direction; // "asc", "desc"
    int per_page{30};
    int page{1};
};

struct SearchOptions {
    int per_page{30};
    int page{1};
    std::optional<std::string> sort;  // "stars", "forks", "updated"
    std::optional<std::string> order; // "asc", "desc"
};

struct IssueOptions {
    std::optional<std::string> state;    // "open", "closed", "all"
    std::optional<std::string> labels;   // comma-separated
    std::optional<std::string> sort;     // "created", "updated", "comments"
    int per_page{30};
    int page{1};
};

class GitHubClient {
public:
    explicit GitHubClient(std::string token = "");

    std::vector<Repo> list_repos(const std::string& username,
                                 const RepoOptions& opts = RepoOptions{});

    std::vector<Repo> search_repos(const std::string& query,
                                   const SearchOptions& opts = SearchOptions{});

    std::vector<Issue> list_issues(const std::string& owner,
                                   const std::string& repo,
                                   const IssueOptions& opts = IssueOptions{});

private:
    std::string token_;
    std::string do_get(const std::string& path,
                       const std::vector<std::pair<std::string,std::string>>& params = {});
};
