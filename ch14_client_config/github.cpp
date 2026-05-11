#include "github.hpp"
#include <curl/curl.h>
#include <stdexcept>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// CurlHandle
// ---------------------------------------------------------------------------
CurlHandle::CurlHandle() : handle_(curl_easy_init()) {
    if (!handle_) throw std::runtime_error("curl_easy_init failed");
}

CurlHandle::~CurlHandle() {
    if (handle_) {
        curl_easy_cleanup(handle_);
        handle_ = nullptr;
    }
}

CurlHandle::CurlHandle(CurlHandle&& other) noexcept
    : handle_(other.handle_) {
    other.handle_ = nullptr;
}

CurlHandle& CurlHandle::operator=(CurlHandle&& other) noexcept {
    if (this != &other) {
        if (handle_) curl_easy_cleanup(handle_);
        handle_ = other.handle_;
        other.handle_ = nullptr;
    }
    return *this;
}

void CurlHandle::reset() {
    if (handle_) {
        curl_easy_cleanup(handle_);
        handle_ = nullptr;
    }
}

// ---------------------------------------------------------------------------
// GitHubUser
// ---------------------------------------------------------------------------
GitHubUser GitHubUser::from_json(const json& j) {
    GitHubUser u;
    u.login = j.value("login", "");
    u.name  = j.value("name",  "");
    u.bio   = j.value("bio",   "");
    u.public_repos = j.value("public_repos", 0);
    u.followers    = j.value("followers",    0);
    return u;
}

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------
namespace {

size_t write_cb(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}

} // namespace

// ---------------------------------------------------------------------------
// GitHubClient
// ---------------------------------------------------------------------------
GitHubClient::GitHubClient(std::string token, ClientConfig config)
    : token_(std::move(token)), config_(std::move(config)) {}

void GitHubClient::apply_config(CURL* curl) const {
    // Timeouts
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS,        static_cast<long>(config_.timeout_ms));
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, static_cast<long>(config_.connect_timeout_ms));

    // Redirects
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, config_.max_redirects > 0 ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS,      static_cast<long>(config_.max_redirects));

    // User-Agent
    curl_easy_setopt(curl, CURLOPT_USERAGENT, config_.user_agent.c_str());

    // SSL verification
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, config_.verify_ssl ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, config_.verify_ssl ? 2L : 0L);

    // Optional proxy
    if (config_.proxy) {
        curl_easy_setopt(curl, CURLOPT_PROXY, config_.proxy->c_str());
    }

    // Optional CA bundle
    if (config_.ca_bundle) {
        curl_easy_setopt(curl, CURLOPT_CAINFO, config_.ca_bundle->c_str());
    }
}

GitHubClient::RawResponse GitHubClient::do_get(const std::string& url) {
    CurlHandle handle;

    RawResponse resp;

    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
    hdrs = curl_slist_append(hdrs, "X-GitHub-Api-Version: 2022-11-28");
    if (!token_.empty()) {
        const std::string auth = "Authorization: Bearer " + token_;
        hdrs = curl_slist_append(hdrs, auth.c_str());
    }

    CURL* curl = handle.get();
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);

    apply_config(curl);

    const CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.status_code);
    curl_slist_free_all(hdrs);

    if (res != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(res));

    return resp;
}

GitHubUser GitHubClient::get_user(const std::string& username) {
    const std::string url = g_api_base + "/users/" + username;
    auto resp = do_get(url);

    if (resp.status_code < 200 || resp.status_code >= 300)
        throw GitHubError(static_cast<int>(resp.status_code),
                          "HTTP " + std::to_string(resp.status_code));

    return GitHubUser::from_json(json::parse(resp.body));
}
