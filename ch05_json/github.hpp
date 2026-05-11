#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>

inline std::string g_api_base = "https://api.github.com";

// ---- Domain types ----

struct User {
    std::string login;
    std::string name;
    std::optional<std::string> bio;
    int public_repos{};
    int followers{};
    int following{};

    static User from_json(const nlohmann::json& j);
    nlohmann::json to_json() const;
};

struct Label {
    std::string name;
    std::string color;
    static Label from_json(const nlohmann::json& j);
};

struct Issue {
    int number{};
    std::string title;
    std::string state;
    std::optional<std::string> body;
    std::vector<Label> labels;

    static Issue from_json(const nlohmann::json& j);
};

struct Repo {
    std::string full_name;
    std::optional<std::string> description;
    std::optional<std::string> language;
    int stargazers_count{};
    int forks_count{};
    bool is_private{};

    static Repo from_json(const nlohmann::json& j);
    nlohmann::json to_json() const;
};

class GitHubError : public std::runtime_error {
public:
    int status_code;
    explicit GitHubError(int code, const std::string& msg)
        : std::runtime_error(msg), status_code(code) {}
};

// ---- Client ----

class GitHubClient {
public:
    explicit GitHubClient(std::string token = "");
    User get_user(const std::string& username);
    Repo get_repo(const std::string& owner, const std::string& repo);
    std::vector<Issue> list_issues(const std::string& owner,
                                   const std::string& repo);
private:
    std::string token_;
    std::string do_get(const std::string& path);
};
