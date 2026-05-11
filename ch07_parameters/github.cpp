#include "github.hpp"
#include "url.hpp"
#include <curl/curl.h>

using json = nlohmann::json;

namespace {
size_t write_cb(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}
std::optional<std::string> opt_str(const json& j, const std::string& k) {
    if (!j.contains(k) || j[k].is_null()) return std::nullopt;
    return j[k].get<std::string>();
}
} // namespace

Repo Repo::from_json(const json& j) {
    Repo r;
    r.full_name        = j.at("full_name").get<std::string>();
    r.description      = opt_str(j, "description");
    r.language         = opt_str(j, "language");
    r.stargazers_count = j.value("stargazers_count", 0);
    r.is_private       = j.value("private", false);
    return r;
}

Issue Issue::from_json(const json& j) {
    return {j.at("number").get<int>(),
            j.at("title").get<std::string>(),
            j.at("state").get<std::string>()};
}

GitHubClient::GitHubClient(std::string token) : token_(std::move(token)) {}

std::string GitHubClient::do_get(
        const std::string& path,
        const std::vector<std::pair<std::string,std::string>>& params) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl_easy_init failed");

    std::string body;
    long http_code = 0;

    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
    hdrs = curl_slist_append(hdrs, "X-GitHub-Api-Version: 2022-11-28");
    std::string auth;
    if (!token_.empty()) {
        auth = "Authorization: Bearer " + token_;
        hdrs = curl_slist_append(hdrs, auth.c_str());
    }

    const std::string url = append_query(g_api_base + path, params);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "raw-connections-book/1.0");

    CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(res));
    if (http_code < 200 || http_code >= 300)
        throw GitHubError(static_cast<int>(http_code),
                          "HTTP " + std::to_string(http_code) + ": " + body);
    return body;
}

std::vector<Repo> GitHubClient::list_repos(const std::string& username,
                                            const RepoOptions& opts) {
    std::vector<std::pair<std::string,std::string>> params;
    if (opts.type)      params.emplace_back("type",      *opts.type);
    if (opts.sort)      params.emplace_back("sort",      *opts.sort);
    if (opts.direction) params.emplace_back("direction", *opts.direction);
    params.emplace_back("per_page", std::to_string(opts.per_page));
    params.emplace_back("page",     std::to_string(opts.page));

    const auto arr = json::parse(do_get("/users/" + username + "/repos", params));
    std::vector<Repo> repos;
    repos.reserve(arr.size());
    for (const auto& j : arr) repos.push_back(Repo::from_json(j));
    return repos;
}

std::vector<Repo> GitHubClient::search_repos(const std::string& query,
                                              const SearchOptions& opts) {
    std::vector<std::pair<std::string,std::string>> params;
    params.emplace_back("q", query);
    params.emplace_back("per_page", std::to_string(opts.per_page));
    params.emplace_back("page",     std::to_string(opts.page));
    if (opts.sort)  params.emplace_back("sort",  *opts.sort);
    if (opts.order) params.emplace_back("order", *opts.order);

    const auto j = json::parse(do_get("/search/repositories", params));
    const auto& arr = j.at("items");
    std::vector<Repo> repos;
    repos.reserve(arr.size());
    for (const auto& item : arr) repos.push_back(Repo::from_json(item));
    return repos;
}

std::vector<Issue> GitHubClient::list_issues(const std::string& owner,
                                              const std::string& repo,
                                              const IssueOptions& opts) {
    std::vector<std::pair<std::string,std::string>> params;
    if (opts.state)  params.emplace_back("state",  *opts.state);
    if (opts.labels) params.emplace_back("labels", *opts.labels);
    if (opts.sort)   params.emplace_back("sort",   *opts.sort);
    params.emplace_back("per_page", std::to_string(opts.per_page));
    params.emplace_back("page",     std::to_string(opts.page));

    const auto arr = json::parse(do_get("/repos/" + owner + "/" + repo + "/issues", params));
    std::vector<Issue> issues;
    issues.reserve(arr.size());
    for (const auto& j : arr) issues.push_back(Issue::from_json(j));
    return issues;
}
