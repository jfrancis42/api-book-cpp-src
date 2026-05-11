#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>
#include <functional>

inline std::string g_api_base = "https://api.github.com";

// ---------------------------------------------------------------------------
// Error type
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
struct Label {
    std::string name;
    static Label from_json(const nlohmann::json& j);
};

struct Issue {
    int number{};
    std::string title;
    std::string state;
    std::string body;
    std::vector<Label> labels;

    static Issue from_json(const nlohmann::json& j);
};

struct IssueUpdate {
    std::optional<std::string> title;
    std::optional<std::string> body;
    std::optional<std::string> state;  // "open" or "closed"
    std::optional<std::vector<std::string>> labels;

    // Serialize only the fields that are set
    nlohmann::json to_json() const;
};

// ---------------------------------------------------------------------------
// Client
// ---------------------------------------------------------------------------
class GitHubClient {
public:
    explicit GitHubClient(std::string token = "");

    // Create a new issue; returns the created Issue (HTTP 201)
    Issue create_issue(const std::string& owner,
                       const std::string& repo,
                       const std::string& title,
                       const std::string& body = "",
                       const std::vector<std::string>& labels = {});

    // Partial update of an existing issue (HTTP 200)
    Issue update_issue(const std::string& owner,
                       const std::string& repo,
                       int number,
                       const IssueUpdate& update);

    // Close an issue (HTTP 200)
    Issue close_issue(const std::string& owner,
                      const std::string& repo,
                      int number);

private:
    std::string token_;

    struct Response {
        long status_code{};
        std::string body;
    };

    Response do_request(const std::string& method,
                        const std::string& path,
                        const std::string& json_body = "");
};
