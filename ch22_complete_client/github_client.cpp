#include "github_client.hpp"
#include <curl/curl.h>
#include <cctype>
#include <stdexcept>
#include <sstream>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// Domain types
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

Repo Repo::from_json(const json& j) {
    Repo r;
    r.full_name        = j.value("full_name", "");
    r.name             = j.value("name",      "");
    r.stargazers_count = j.value("stargazers_count", 0);
    r.is_private       = j.value("private",   false);
    if (j.contains("description") && !j["description"].is_null())
        r.description = j["description"].get<std::string>();
    if (j.contains("language") && !j["language"].is_null())
        r.language = j["language"].get<std::string>();
    return r;
}

Issue Issue::from_json(const json& j) {
    return {j.value("number", 0),
            j.value("title",  ""),
            j.value("state",  ""),
            j.value("body",   "")};
}

nlohmann::json CreateIssueRequest::to_json() const {
    json j;
    j["title"] = title;
    j["body"]  = body;
    if (!labels.empty())    j["labels"]    = labels;
    if (!assignees.empty()) j["assignees"] = assignees;
    return j;
}

nlohmann::json UpdateIssueRequest::to_json() const {
    json j;
    if (title) j["title"] = *title;
    if (body)  j["body"]  = *body;
    if (state) j["state"] = *state;
    return j;
}

// ---------------------------------------------------------------------------
// RawResponse helpers
// ---------------------------------------------------------------------------
static std::string lower(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

std::optional<std::string> RawResponse::header(const std::string& name) const {
    const std::string lname = lower(name);
    for (const auto& [n, v] : headers)
        if (lower(n) == lname) return v;
    return std::nullopt;
}

std::optional<std::string> RawResponse::next_page_url() const {
    auto link = header("link");
    if (!link) return std::nullopt;
    // Parse: <URL>; rel="next"
    const std::string& s = *link;
    const auto rel_next = s.find(R"(rel="next")");
    if (rel_next == std::string::npos) return std::nullopt;
    const auto lt = s.rfind('<', rel_next);
    const auto gt = s.rfind('>', rel_next);
    if (lt == std::string::npos || gt == std::string::npos || lt >= gt)
        return std::nullopt;
    return s.substr(lt + 1, gt - lt - 1);
}

std::optional<RateLimitInfo> RawResponse::rate_limit() const {
    std::vector<std::pair<std::string, std::string>> lc_headers;
    lc_headers.reserve(headers.size());
    for (const auto& [n, v] : headers)
        lc_headers.emplace_back(lower(n), v);
    return parse_rate_limit(lc_headers);
}

// ---------------------------------------------------------------------------
// libcurl callbacks
// ---------------------------------------------------------------------------
namespace {

size_t write_cb(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}

using HeaderList = std::vector<std::pair<std::string, std::string>>;

size_t header_cb(char* buf, size_t sz, size_t n, void* ud) {
    const size_t len = sz * n;
    auto* hdrs = static_cast<HeaderList*>(ud);
    std::string line(buf, len);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
        line.pop_back();
    const auto colon = line.find(':');
    if (colon == std::string::npos) return len;
    std::string name  = lower(line.substr(0, colon));
    std::string value = line.substr(colon + 1);
    const auto vs = value.find_first_not_of(' ');
    if (vs != std::string::npos) value = value.substr(vs);
    hdrs->emplace_back(std::move(name), std::move(value));
    return len;
}

} // namespace

// ---------------------------------------------------------------------------
// GitHubClient
// ---------------------------------------------------------------------------
GitHubClient::GitHubClient(const ClientConfig& config, std::string token)
    : config_(config), token_(std::move(token)),
      pool_(config.pool_size) {}

void GitHubClient::apply_config(CURL* curl) const {
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS,
                     static_cast<long>(config_.timeout_ms));
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS,
                     static_cast<long>(config_.connect_timeout_ms));
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION,
                     config_.max_redirects > 0 ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS,
                     static_cast<long>(config_.max_redirects));
    curl_easy_setopt(curl, CURLOPT_USERAGENT,
                     config_.user_agent.c_str());
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER,
                     config_.verify_ssl ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST,
                     config_.verify_ssl ? 2L : 0L);
    if (config_.proxy)
        curl_easy_setopt(curl, CURLOPT_PROXY, config_.proxy->c_str());
}

std::string GitHubClient::build_url(
        const std::string& base,
        const std::string& path,
        const std::map<std::string, std::string>& params) {
    std::string url = base + path;
    if (params.empty()) return url;
    url += '?';
    bool first = true;
    for (const auto& [k, v] : params) {
        if (!first) url += '&';
        url += k + '=' + v;
        first = false;
    }
    return url;
}

RawResponse GitHubClient::do_get(
        const std::string& path,
        const std::map<std::string, std::string>& params) {

    const std::string url = build_url(config_.api_base, path, params);

    // Check cache for conditional request headers
    std::vector<std::pair<std::string, std::string>> cond_headers;
    if (config_.caching_enabled) {
        const CachedResponse* cached = cache_.find(url);
        if (cached) {
            if (cached->etag)
                cond_headers.emplace_back("If-None-Match", *cached->etag);
            if (cached->last_modified)
                cond_headers.emplace_back("If-Modified-Since", *cached->last_modified);
        }
    }

    CURL* curl = pool_.acquire();

    RawResponse resp;

    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
    hdrs = curl_slist_append(hdrs, "X-GitHub-Api-Version: 2022-11-28");
    if (!token_.empty()) {
        const std::string auth = "Authorization: Bearer " + token_;
        hdrs = curl_slist_append(hdrs, auth.c_str());
    }
    for (const auto& [name, value] : cond_headers) {
        const std::string h = name + ": " + value;
        hdrs = curl_slist_append(hdrs, h.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &resp.headers);
    apply_config(curl);

    const CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.status_code);
    curl_slist_free_all(hdrs);
    pool_.release(curl);

    if (res != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(res));

    // Handle 304 Not Modified from cache
    if (resp.status_code == 304) {
        const CachedResponse* cached = cache_.find(url);
        if (cached) {
            resp.body = cached->body;
            resp.status_code = 200;
            return resp;
        }
    }

    // Update cache on 200
    if (resp.status_code == 200 && config_.caching_enabled) {
        CachedResponse entry;
        entry.body          = resp.body;
        entry.etag          = extract_header(resp.headers, "etag");
        entry.last_modified = extract_header(resp.headers, "last-modified");
        if (entry.etag || entry.last_modified)
            cache_.put(url, std::move(entry));
    }

    update_rate_limit(resp);
    return resp;
}

RawResponse GitHubClient::do_post(const std::string& path,
                                   const std::string& json_body) {
    const std::string url = config_.api_base + path;

    CURL* curl = pool_.acquire();
    RawResponse resp;

    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
    hdrs = curl_slist_append(hdrs, "Content-Type: application/json");
    hdrs = curl_slist_append(hdrs, "X-GitHub-Api-Version: 2022-11-28");
    if (!token_.empty()) {
        const std::string auth = "Authorization: Bearer " + token_;
        hdrs = curl_slist_append(hdrs, auth.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(json_body.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &resp.headers);
    apply_config(curl);

    const CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.status_code);
    curl_slist_free_all(hdrs);
    pool_.release(curl);

    if (res != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(res));

    update_rate_limit(resp);
    return resp;
}

RawResponse GitHubClient::do_patch(const std::string& path,
                                    const std::string& json_body) {
    const std::string url = config_.api_base + path;

    CURL* curl = pool_.acquire();
    RawResponse resp;

    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
    hdrs = curl_slist_append(hdrs, "Content-Type: application/json");
    hdrs = curl_slist_append(hdrs, "X-GitHub-Api-Version: 2022-11-28");
    if (!token_.empty()) {
        const std::string auth = "Authorization: Bearer " + token_;
        hdrs = curl_slist_append(hdrs, auth.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PATCH");
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(json_body.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &resp.headers);
    apply_config(curl);

    const CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.status_code);
    curl_slist_free_all(hdrs);
    pool_.release(curl);

    if (res != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(res));

    update_rate_limit(resp);
    return resp;
}

void GitHubClient::update_rate_limit(const RawResponse& resp) {
    auto rl = resp.rate_limit();
    if (rl) {
        std::lock_guard<std::mutex> lock(rl_mutex_);
        last_rate_limit_ = rl;
    }
}

void GitHubClient::check_response(const RawResponse& resp,
                                   const std::string& context) {
    if (resp.status_code >= 200 && resp.status_code < 300) return;
    throw GitHubError(static_cast<int>(resp.status_code),
                      context + ": HTTP " + std::to_string(resp.status_code));
}

// ---------------------------------------------------------------------------
// Public API methods
// ---------------------------------------------------------------------------
GitHubUser GitHubClient::get_user(const std::string& username) {
    auto resp = do_get("/users/" + username);
    check_response(resp, "get_user");
    return GitHubUser::from_json(json::parse(resp.body));
}

Repo GitHubClient::get_repo(const std::string& owner, const std::string& repo) {
    auto resp = do_get("/repos/" + owner + "/" + repo);
    check_response(resp, "get_repo");
    return Repo::from_json(json::parse(resp.body));
}

std::vector<Repo> GitHubClient::list_repos(const std::string& username,
                                             const Page& page) {
    std::map<std::string, std::string> params{
        {"per_page", std::to_string(page.per_page)},
        {"page",     std::to_string(page.page)}
    };
    auto resp = do_get("/users/" + username + "/repos", params);
    check_response(resp, "list_repos");
    const auto arr = json::parse(resp.body);
    std::vector<Repo> repos;
    repos.reserve(arr.size());
    for (const auto& j : arr) repos.push_back(Repo::from_json(j));
    return repos;
}

SearchResult GitHubClient::search_repos(const std::string& query,
                                          const Page& page) {
    std::map<std::string, std::string> params{
        {"q",        query},
        {"per_page", std::to_string(page.per_page)},
        {"page",     std::to_string(page.page)}
    };
    auto resp = do_get("/search/repositories", params);
    check_response(resp, "search_repos");
    const auto j = json::parse(resp.body);
    SearchResult sr;
    sr.total_count = j.value("total_count", 0);
    for (const auto& item : j["items"])
        sr.items.push_back(Repo::from_json(item));
    return sr;
}

std::vector<Issue> GitHubClient::list_issues(const std::string& owner,
                                               const std::string& repo,
                                               const Page& page) {
    std::map<std::string, std::string> params{
        {"per_page", std::to_string(page.per_page)},
        {"page",     std::to_string(page.page)}
    };
    auto resp = do_get("/repos/" + owner + "/" + repo + "/issues", params);
    check_response(resp, "list_issues");
    const auto arr = json::parse(resp.body);
    std::vector<Issue> issues;
    issues.reserve(arr.size());
    for (const auto& j : arr) issues.push_back(Issue::from_json(j));
    return issues;
}

Issue GitHubClient::create_issue(const std::string& owner,
                                   const std::string& repo,
                                   const CreateIssueRequest& req) {
    const std::string path = "/repos/" + owner + "/" + repo + "/issues";
    auto resp = do_post(path, req.to_json().dump());
    check_response(resp, "create_issue");
    return Issue::from_json(json::parse(resp.body));
}

Issue GitHubClient::update_issue(const std::string& owner,
                                   const std::string& repo,
                                   int number,
                                   const UpdateIssueRequest& req) {
    const std::string path = "/repos/" + owner + "/" + repo +
                             "/issues/" + std::to_string(number);
    auto resp = do_patch(path, req.to_json().dump());
    check_response(resp, "update_issue");
    return Issue::from_json(json::parse(resp.body));
}
