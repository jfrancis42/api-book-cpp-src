#include "oauth.hpp"
#include <curl/curl.h>
#include <stdexcept>
#include <thread>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// DeviceCodeResponse
// ---------------------------------------------------------------------------
DeviceCodeResponse DeviceCodeResponse::from_json(const json& j) {
    DeviceCodeResponse r;
    r.device_code       = j.at("device_code").get<std::string>();
    r.user_code         = j.at("user_code").get<std::string>();
    r.verification_uri  = j.at("verification_uri").get<std::string>();
    r.expires_in        = j.value("expires_in", 900);
    r.interval          = j.value("interval", 5);
    return r;
}

// ---------------------------------------------------------------------------
// AccessToken
// ---------------------------------------------------------------------------
AccessToken AccessToken::from_json(const json& j) {
    AccessToken t;
    t.access_token = j.at("access_token").get<std::string>();
    t.token_type   = j.value("token_type", "bearer");
    t.scope        = j.value("scope", "");
    return t;
}

// ---------------------------------------------------------------------------
// Default HTTP POST using libcurl
// ---------------------------------------------------------------------------
namespace {
size_t write_cb(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}
} // namespace

std::string OAuthDeviceFlow::default_http_post(const std::string& url,
                                                 const std::string& body,
                                                 const std::string& content_type) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl_easy_init failed");

    std::string response;
    struct curl_slist* hdrs = nullptr;
    const std::string ct_header = "Content-Type: " + content_type;
    hdrs = curl_slist_append(hdrs, ct_header.c_str());
    hdrs = curl_slist_append(hdrs, "Accept: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "raw-connections-book/1.0");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 10000L);

    const CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(res));

    return response;
}

// ---------------------------------------------------------------------------
// OAuthDeviceFlow
// ---------------------------------------------------------------------------
OAuthDeviceFlow::OAuthDeviceFlow(std::string client_id,
                                   std::string scope,
                                   HttpPostFn http_post)
    : client_id_(std::move(client_id)),
      scope_(std::move(scope)),
      http_post_(http_post ? std::move(http_post) : &OAuthDeviceFlow::default_http_post) {}

DeviceCodeResponse OAuthDeviceFlow::start() {
    const std::string body =
        "client_id=" + client_id_ + "&scope=" + scope_;

    const std::string response = http_post_(
        device_code_url_, body, "application/x-www-form-urlencoded");

    return DeviceCodeResponse::from_json(json::parse(response));
}

PollState OAuthDeviceFlow::parse_poll_state(const json& j) {
    // GitHub returns either an access_token (success) or an error field
    if (j.contains("access_token")) return PollState::Authorized;

    if (!j.contains("error")) return PollState::Error;

    const std::string error = j["error"].get<std::string>();
    if (error == "authorization_pending") return PollState::Pending;
    if (error == "slow_down")             return PollState::SlowDown;
    if (error == "expired_token")         return PollState::Expired;
    if (error == "access_denied")         return PollState::AccessDenied;

    return PollState::Error;
}

std::optional<AccessToken> OAuthDeviceFlow::poll(const std::string& device_code) {
    const std::string body =
        "client_id=" + client_id_ +
        "&device_code=" + device_code +
        "&grant_type=urn:ietf:params:oauth:grant-type:device_code";

    const std::string response = http_post_(
        token_url_, body, "application/x-www-form-urlencoded");

    const json j = json::parse(response);
    const PollState state = parse_poll_state(j);

    switch (state) {
    case PollState::Authorized:
        return AccessToken::from_json(j);

    case PollState::Pending:
        return std::nullopt;

    case PollState::SlowDown:
        current_interval_ += 5; // RFC 8628: increase by at least 5 seconds
        return std::nullopt;

    case PollState::Expired:
        throw OAuthError(PollState::Expired, "Device code expired");

    case PollState::AccessDenied:
        throw OAuthError(PollState::AccessDenied, "User denied access");

    case PollState::Error:
    default: {
        std::string msg = "OAuth error";
        if (j.contains("error_description"))
            msg = j["error_description"].get<std::string>();
        throw OAuthError(PollState::Error, msg);
    }
    }
}

AccessToken OAuthDeviceFlow::poll_until_done(
        const DeviceCodeResponse& codes,
        std::function<void(int seconds)> sleep_fn,
        std::chrono::seconds timeout) {

    if (!sleep_fn) {
        sleep_fn = [](int s) {
            std::this_thread::sleep_for(std::chrono::seconds(s));
        };
    }

    current_interval_ = codes.interval;
    const auto deadline = std::chrono::steady_clock::now() + timeout;

    while (std::chrono::steady_clock::now() < deadline) {
        sleep_fn(current_interval_);

        auto result = poll(codes.device_code);
        if (result) return *result;
    }

    throw OAuthError(PollState::Expired, "Polling timeout exceeded");
}
