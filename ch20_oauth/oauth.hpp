#pragma once
#include <nlohmann/json.hpp>
#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <stdexcept>

// ---------------------------------------------------------------------------
// OAuth 2.0 Device Authorization Flow (RFC 8628)
//
// Used by CLI tools and headless applications that cannot open a browser.
// The flow:
//   1. Client registers with the auth server, gets a device_code and
//      a user_code to display to the human.
//   2. Human visits verification_uri and enters the user_code.
//   3. Client polls the token endpoint until the human approves or the
//      codes expire.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Step 1 response: POST /login/device/code
// ---------------------------------------------------------------------------
struct DeviceCodeResponse {
    std::string device_code;
    std::string user_code;
    std::string verification_uri;
    int expires_in{900};           // seconds until codes expire
    int interval{5};               // minimum polling interval (seconds)

    static DeviceCodeResponse from_json(const nlohmann::json& j);
};

// ---------------------------------------------------------------------------
// Step 2 access token (on success)
// ---------------------------------------------------------------------------
struct AccessToken {
    std::string access_token;
    std::string token_type;    // typically "bearer"
    std::string scope;         // space-separated list of granted scopes

    static AccessToken from_json(const nlohmann::json& j);
};

// ---------------------------------------------------------------------------
// Polling state
// ---------------------------------------------------------------------------
enum class PollState {
    Pending,            // authorization_pending: keep polling
    SlowDown,           // slow_down: increase polling interval
    Authorized,         // success: access token is available
    Expired,            // expired_token: codes expired, restart flow
    AccessDenied,       // access_denied: user denied access
    Error,              // any other error
};

// ---------------------------------------------------------------------------
// OAuthDeviceFlow
//
// Implements the GitHub device authorization flow:
//   POST https://github.com/login/device/code
//   POST https://github.com/login/oauth/access_token
//
// Uses a configurable HTTP post function to allow easy testing.
// ---------------------------------------------------------------------------
class OAuthDeviceFlow {
public:
    // http_post: takes (url, body, content_type) and returns response body.
    // Default implementation uses libcurl.
    using HttpPostFn = std::function<std::string(
        const std::string& url,
        const std::string& body,
        const std::string& content_type)>;

    explicit OAuthDeviceFlow(
        std::string client_id,
        std::string scope = "repo",
        HttpPostFn http_post = nullptr);  // nullptr = use default curl impl

    // Step 1: Request device and user codes from GitHub.
    DeviceCodeResponse start();

    // Step 2: Poll the token endpoint once.
    // Returns the access token on success, std::nullopt if still pending.
    // Throws OAuthError on expiry, denial, or error.
    std::optional<AccessToken> poll(const std::string& device_code);

    // Convenience: poll until authorized, expired, or denied.
    // Calls sleep_fn(interval_seconds) between polls.
    // Returns the access token, or throws.
    AccessToken poll_until_done(
        const DeviceCodeResponse& codes,
        std::function<void(int seconds)> sleep_fn = nullptr,
        std::chrono::seconds timeout = std::chrono::seconds{900});

    // Accessors for testing
    const std::string& client_id() const { return client_id_; }
    const std::string& scope() const { return scope_; }

private:
    std::string client_id_;
    std::string scope_;
    HttpPostFn http_post_;
    int current_interval_{5}; // adjusted on slow_down responses

    std::string device_code_url_{"https://github.com/login/device/code"};
    std::string token_url_{"https://github.com/login/oauth/access_token"};

    friend class OAuthDeviceFlowTest; // for testing private fields

    static std::string default_http_post(const std::string& url,
                                          const std::string& body,
                                          const std::string& content_type);

    static PollState parse_poll_state(const nlohmann::json& j);
};

// ---------------------------------------------------------------------------
// Errors
// ---------------------------------------------------------------------------
class OAuthError : public std::runtime_error {
public:
    PollState state;
    explicit OAuthError(PollState s, const std::string& msg)
        : std::runtime_error(msg), state(s) {}
};
