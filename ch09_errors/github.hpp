#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>
#include <variant>
#include <functional>

inline std::string g_api_base = "https://api.github.com";

// ---------------------------------------------------------------------------
// GitHub error body format:
//   {"message": "...", "errors": [{"resource":"..","field":"..","code":".."}]}
// ---------------------------------------------------------------------------
struct GitHubFieldError {
    std::string resource;
    std::string field;
    std::string code;
};

struct GitHubErrorBody {
    std::string message;
    std::vector<GitHubFieldError> errors;

    static std::optional<GitHubErrorBody> parse(const std::string& json_text);
};

// ---------------------------------------------------------------------------
// Exception hierarchy
// ---------------------------------------------------------------------------

// Base: carries HTTP status code
class GitHubError : public std::runtime_error {
public:
    int status_code;
    GitHubErrorBody error_body;

    explicit GitHubError(int code, const std::string& msg,
                         GitHubErrorBody body = GitHubErrorBody{})
        : std::runtime_error(msg), status_code(code),
          error_body(std::move(body)) {}
};

class NotFoundError : public GitHubError {
public:
    explicit NotFoundError(const std::string& msg,
                           GitHubErrorBody body = GitHubErrorBody{})
        : GitHubError(404, msg, std::move(body)) {}
};

class UnauthorizedError : public GitHubError {
public:
    explicit UnauthorizedError(const std::string& msg,
                               GitHubErrorBody body = GitHubErrorBody{})
        : GitHubError(401, msg, std::move(body)) {}
};

class RateLimitError : public GitHubError {
public:
    // retry_after: seconds until the limit resets (from Retry-After header)
    std::optional<int> retry_after;

    explicit RateLimitError(const std::string& msg,
                            std::optional<int> retry_after_secs = std::nullopt,
                            GitHubErrorBody body = GitHubErrorBody{})
        : GitHubError(429, msg, std::move(body)),
          retry_after(retry_after_secs) {}
};

class ServerError : public GitHubError {
public:
    explicit ServerError(int code, const std::string& msg,
                         GitHubErrorBody body = GitHubErrorBody{})
        : GitHubError(code, msg, std::move(body)) {}
};

// ---------------------------------------------------------------------------
// Factory: throw the right exception type for an HTTP error response.
// Always throws; return type is [[noreturn]].
// ---------------------------------------------------------------------------
[[noreturn]] void throw_github_error(int status_code,
                                      const std::string& body,
                                      std::optional<int> retry_after = std::nullopt);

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
// Expected<T,E> — a C++20 implementation of the std::expected (C++23) interface.
// Sufficient for this chapter's demonstration purposes.
// ---------------------------------------------------------------------------

template<typename E>
struct Unexpected {
    E error;
    explicit Unexpected(E e) : error(std::move(e)) {}
};

template<typename T, typename E>
class Expected {
public:
    // Construct from value
    Expected(T val) : data_(std::move(val)) {}                 // NOLINT
    // Construct from unexpected
    Expected(Unexpected<E> u) : data_(std::move(u.error)) {}  // NOLINT

    bool has_value() const { return std::holds_alternative<T>(data_); }
    explicit operator bool() const { return has_value(); }

    T& value()             { return std::get<T>(data_); }
    const T& value() const { return std::get<T>(data_); }
    T* operator->()        { return &std::get<T>(data_); }
    T& operator*()         { return std::get<T>(data_); }
    const T& operator*() const { return std::get<T>(data_); }

    E& error()             { return std::get<E>(data_); }
    const E& error() const { return std::get<E>(data_); }

    T value_or(T fallback) const {
        return has_value() ? std::get<T>(data_) : fallback;
    }

    template<typename F>
    auto and_then(F&& f) -> decltype(f(std::declval<T>())) {
        if (has_value()) return f(std::get<T>(data_));
        return Unexpected<E>{std::get<E>(data_)};
    }

private:
    std::variant<T, E> data_;
};

// ---------------------------------------------------------------------------
// Error value for use with Expected
// ---------------------------------------------------------------------------
struct ApiError {
    int status_code{};
    std::string message;
    std::optional<int> retry_after;

    static ApiError from_exception(const GitHubError& e);
};

// ---------------------------------------------------------------------------
// Client — demonstrates both patterns
// ---------------------------------------------------------------------------
class GitHubClient {
public:
    explicit GitHubClient(std::string token = "");

    // Exception-throwing variant
    Issue get_issue(const std::string& owner,
                    const std::string& repo,
                    int number);

    // Expected variant — never throws (except on logic errors)
    Expected<Issue, ApiError> try_get_issue(const std::string& owner,
                                             const std::string& repo,
                                             int number) noexcept;

private:
    std::string token_;

    struct Response {
        long status_code{};
        std::string body;
        std::optional<int> retry_after_header;
    };

    Response do_get(const std::string& path);
    static void throw_for_status(const Response& r);
};
