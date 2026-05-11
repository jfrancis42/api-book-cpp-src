#pragma once
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>
#include <utility>

inline std::string g_api_base = "https://api.github.com";

// ---------------------------------------------------------------------------
// ClientConfig
//
// All tunable parameters for the HTTP client. Constructed with sane defaults
// so callers only need to set the fields they care about.
// ---------------------------------------------------------------------------
struct ClientConfig {
    int timeout_ms{30'000};           // total request timeout (ms)
    int connect_timeout_ms{5'000};    // TCP connect timeout (ms)
    int max_redirects{5};             // 0 = no redirects allowed
    std::string user_agent{"raw-connections-book/1.0"};
    bool verify_ssl{true};            // false = skip cert verification (testing only)
    std::optional<std::string> proxy; // "http://proxy.example.com:8080"
    std::optional<std::string> ca_bundle; // path to CA certificate file/dir
};

// ---------------------------------------------------------------------------
// CurlHandle
//
// RAII wrapper for CURL*. Non-copyable, moveable.
// Guarantees curl_easy_cleanup is called exactly once.
// ---------------------------------------------------------------------------
class CurlHandle {
public:
    CurlHandle();                               // calls curl_easy_init()
    ~CurlHandle();                              // calls curl_easy_cleanup()

    CurlHandle(const CurlHandle&) = delete;
    CurlHandle& operator=(const CurlHandle&) = delete;

    CurlHandle(CurlHandle&& other) noexcept;
    CurlHandle& operator=(CurlHandle&& other) noexcept;

    CURL* get() const { return handle_; }
    explicit operator bool() const { return handle_ != nullptr; }

    void reset(); // cleanup and set to nullptr

private:
    CURL* handle_{nullptr};
};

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

// ---------------------------------------------------------------------------
// GitHubClient
//
// Configured with a ClientConfig at construction time.
// ---------------------------------------------------------------------------
class GitHubClient {
public:
    explicit GitHubClient(std::string token = "",
                          ClientConfig config = ClientConfig{});

    GitHubUser get_user(const std::string& username);

    const ClientConfig& config() const { return config_; }

private:
    std::string token_;
    ClientConfig config_;

    struct RawResponse {
        long status_code{};
        std::string body;
    };

    RawResponse do_get(const std::string& url);

    // Apply all ClientConfig settings to a freshly-init'd curl handle
    void apply_config(CURL* curl) const;
};
