#pragma once
// Use standalone Asio (not Boost.Asio)
#include <asio.hpp>
#include <asio/awaitable.hpp>
#include <asio/co_spawn.hpp>
#include <asio/detached.hpp>
#include <asio/steady_timer.hpp>
#include <asio/use_awaitable.hpp>

#include <nlohmann/json.hpp>
#include <curl/curl.h>

#include <chrono>
#include <optional>
#include <stdexcept>
#include <string>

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
struct GitHubUser {
    std::string login;
    std::string name;
    int public_repos{};
    int followers{};
    static GitHubUser from_json(const nlohmann::json& j);
};

// ---------------------------------------------------------------------------
// Synchronous HTTP helper (runs curl on the calling thread/strand)
//
// We use libcurl synchronously here because libcurl's async interface (the
// multi/socket API) requires its own event loop integration. The real pattern
// for truly async HTTP with Asio is to run the curl work in a thread pool via
// asio::post(executor, ...) so it doesn't block the io_context thread — which
// is exactly what async_get() does below.
// ---------------------------------------------------------------------------
struct HttpResponse {
    long status_code{};
    std::string body;
};

HttpResponse http_get_sync(const std::string& url, const std::string& token);

// ---------------------------------------------------------------------------
// AsyncGitHubClient
//
// Methods return asio::awaitable<T> so they can be co_await'd inside
// coroutines running on an asio::io_context.
//
// Each awaitable runs the synchronous curl call in a detached thread via
// asio::post to avoid blocking the io_context event loop.
// ---------------------------------------------------------------------------
class AsyncGitHubClient {
public:
    explicit AsyncGitHubClient(std::string token = "");

    // Fetch a user; returns awaitable so callers can co_await it.
    asio::awaitable<GitHubUser> get_user(std::string username);

    // Fetch GitHub's "zen" endpoint (returns a random aphorism string).
    asio::awaitable<std::string> get_zen();

    // Wait for `delay` then fetch a user (demonstrates co_await on a timer).
    asio::awaitable<GitHubUser> get_user_after_delay(
        std::string username,
        std::chrono::milliseconds delay);

private:
    std::string token_;
};
