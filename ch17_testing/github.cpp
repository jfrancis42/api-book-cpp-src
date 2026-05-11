#include "github.hpp"
#include <curl/curl.h>
#include <cctype>
#include <stdexcept>
#include <sstream>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// GitHubUser
// ---------------------------------------------------------------------------
GitHubUser GitHubUser::from_json(const json& j) {
    GitHubUser u;
    u.login = j.value("login", "");
    u.name  = j.value("name",  "");
    u.public_repos = j.value("public_repos", 0);
    u.followers    = j.value("followers",    0);
    return u;
}

// ---------------------------------------------------------------------------
// HttpResponse helpers
// ---------------------------------------------------------------------------
static std::string header_lower(const std::string& s) {
    std::string r = s;
    for (char& c : r)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

std::optional<RateLimitInfo> HttpResponse::rate_limit() const {
    auto it_limit = headers.find("x-ratelimit-limit");
    auto it_rem   = headers.find("x-ratelimit-remaining");
    auto it_reset = headers.find("x-ratelimit-reset");

    if (it_limit == headers.end() || it_rem == headers.end() ||
        it_reset == headers.end())
        return std::nullopt;

    RateLimitInfo info;
    try {
        info.limit            = std::stoi(it_limit->second);
        info.remaining        = std::stoi(it_rem->second);
        info.reset_timestamp  = std::stoll(it_reset->second);
    } catch (...) {
        return std::nullopt;
    }
    return info;
}

std::optional<std::string> HttpResponse::link_header() const {
    auto it = headers.find("link");
    if (it == headers.end()) return std::nullopt;
    return it->second;
}

// ---------------------------------------------------------------------------
// libcurl callbacks
// ---------------------------------------------------------------------------
namespace {

size_t write_cb(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}

size_t header_cb(char* buf, size_t sz, size_t n, void* ud) {
    const size_t len = sz * n;
    auto* hdrs = static_cast<std::map<std::string,std::string>*>(ud);
    std::string line(buf, len);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
        line.pop_back();
    const auto colon = line.find(':');
    if (colon == std::string::npos) return len;
    std::string name  = header_lower(line.substr(0, colon));
    std::string value = line.substr(colon + 1);
    const auto vs = value.find_first_not_of(' ');
    if (vs != std::string::npos) value = value.substr(vs);
    (*hdrs)[name] = value;
    return len;
}

} // namespace

// ---------------------------------------------------------------------------
// GitHubClient
// ---------------------------------------------------------------------------
GitHubClient::GitHubClient(std::string token, std::string api_base)
    : token_(std::move(token)), api_base_(std::move(api_base)) {}

HttpResponse GitHubClient::get_raw(const std::string& path) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl_easy_init failed");

    HttpResponse resp;
    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
    hdrs = curl_slist_append(hdrs, "X-GitHub-Api-Version: 2022-11-28");
    if (!token_.empty()) {
        const std::string auth = "Authorization: Bearer " + token_;
        hdrs = curl_slist_append(hdrs, auth.c_str());
    }

    const std::string url = api_base_ + path;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "raw-connections-book/1.0");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &resp.headers);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 5000L);

    const CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.status_code);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(res));

    return resp;
}

GitHubUser GitHubClient::get_user(const std::string& username) {
    auto resp = get_raw("/users/" + username);
    if (resp.status_code == 404)
        throw GitHubError(404, "User not found: " + username);
    if (resp.status_code == 429)
        throw GitHubError(429, "Rate limited");
    if (resp.status_code < 200 || resp.status_code >= 300)
        throw GitHubError(static_cast<int>(resp.status_code),
                          "HTTP " + std::to_string(resp.status_code));
    return GitHubUser::from_json(json::parse(resp.body));
}
