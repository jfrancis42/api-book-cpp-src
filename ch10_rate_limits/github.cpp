#include "github.hpp"
#include <curl/curl.h>
#include <thread>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// RateLimitState
// ---------------------------------------------------------------------------
RateLimitState RateLimitState::from_headers(
        const std::vector<std::pair<std::string, std::string>>& headers) {
    RateLimitState s;
    for (const auto& [name, value] : headers) {
        try {
            if (name == "x-ratelimit-limit")     s.limit     = std::stoi(value);
            else if (name == "x-ratelimit-remaining") s.remaining = std::stoi(value);
            else if (name == "x-ratelimit-used")  s.used      = std::stoi(value);
            else if (name == "x-ratelimit-reset") s.reset_at  = std::stoll(value);
        } catch (...) {}
    }
    return s;
}

// ---------------------------------------------------------------------------
// ProactiveRateLimiter
// ---------------------------------------------------------------------------
ProactiveRateLimiter::ProactiveRateLimiter(
        int threshold,
        ClockFn clock,
        std::function<void(std::chrono::milliseconds)> sleep_fn)
    : threshold_(threshold), clock_(std::move(clock)),
      sleep_fn_(sleep_fn ? std::move(sleep_fn)
                         : [](std::chrono::milliseconds ms) {
                               std::this_thread::sleep_for(ms);
                           }) {}

void ProactiveRateLimiter::check_before_request(const RateLimitState& state) {
    if (!state.valid()) return;
    if (state.remaining > threshold_) return;

    const std::int64_t now  = clock_();
    const std::int64_t wait = state.reset_at - now;
    if (wait <= 0) return;

    // Sleep with a 100 ms safety margin
    const auto wait_ms = std::chrono::milliseconds{wait * 1000 + 100};
    sleep_fn_(wait_ms);
}

// ---------------------------------------------------------------------------
// Issue
// ---------------------------------------------------------------------------
Issue Issue::from_json(const json& j) {
    return {j.at("number").get<int>(),
            j.at("title").get<std::string>(),
            j.at("state").get<std::string>()};
}

// ---------------------------------------------------------------------------
// GitHubClient
// ---------------------------------------------------------------------------
namespace {
size_t write_cb(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}

// Context passed to header_cb
struct HeaderCtx {
    std::vector<std::pair<std::string, std::string>>* headers;
};

// Lowercase a header name for case-insensitive matching
std::string to_lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

size_t header_cb(char* buf, size_t sz, size_t n, void* ud) {
    const size_t len = sz * n;
    auto* ctx = static_cast<HeaderCtx*>(ud);
    std::string line(buf, len);
    // Strip CRLF
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
        line.pop_back();
    const auto colon = line.find(':');
    if (colon == std::string::npos) return len;
    std::string name  = to_lower(line.substr(0, colon));
    std::string value = line.substr(colon + 1);
    // Trim leading whitespace from value
    const auto vstart = value.find_first_not_of(' ');
    if (vstart != std::string::npos) value = value.substr(vstart);
    ctx->headers->emplace_back(std::move(name), std::move(value));
    return len;
}
} // namespace

GitHubClient::GitHubClient(std::string token,
                             std::optional<ProactiveRateLimiter> limiter)
    : token_(std::move(token)), limiter_(std::move(limiter)) {}

GitHubClient::Response GitHubClient::do_get(const std::string& path) {
    // Proactive check before making the request
    if (limiter_) limiter_->check_before_request(rl_state_);

    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl_easy_init failed");

    Response resp;
    HeaderCtx hctx{&resp.headers};

    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
    hdrs = curl_slist_append(hdrs, "X-GitHub-Api-Version: 2022-11-28");
    if (!token_.empty()) {
        std::string auth = "Authorization: Bearer " + token_;
        hdrs = curl_slist_append(hdrs, auth.c_str());
    }

    const std::string url = g_api_base + path;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "raw-connections-book/1.0");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &hctx);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.status_code);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(res));

    // Update stored rate limit state from response headers
    rl_state_ = RateLimitState::from_headers(resp.headers);

    return resp;
}

Issue GitHubClient::get_issue(const std::string& owner,
                               const std::string& repo,
                               int number) {
    auto resp = do_get("/repos/" + owner + "/" + repo +
                       "/issues/" + std::to_string(number));
    if (resp.status_code < 200 || resp.status_code >= 300)
        throw GitHubError(static_cast<int>(resp.status_code),
                          "HTTP " + std::to_string(resp.status_code));
    return Issue::from_json(json::parse(resp.body));
}
