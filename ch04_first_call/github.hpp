#pragma once
#include <string>
#include <stdexcept>

// Overridable for testing
inline std::string g_api_base = "https://api.github.com";

struct User {
    std::string login;
    std::string name;
    std::string bio;
    int followers{};
    int following{};
};

struct Repo {
    std::string full_name;
    std::string description;
    std::string language;
    int stargazers_count{};
    int forks_count{};
};

class GitHubError : public std::runtime_error {
public:
    int status_code;
    explicit GitHubError(int code, const std::string& msg)
        : std::runtime_error(msg), status_code(code) {}
};

class GitHubClient {
public:
    explicit GitHubClient(std::string token = "");

    std::string get_zen();
    User get_user(const std::string& username);
    User get_authenticated_user();
    Repo get_repo(const std::string& owner, const std::string& repo);

private:
    std::string token_;
    std::string do_get(const std::string& path);
};
