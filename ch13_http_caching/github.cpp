#include "github.hpp"
#include <curl/curl.h>
#include <cctype>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// Issue
// ---------------------------------------------------------------------------
Issue Issue::from_json(const json& j) {
    return {j.at("number").get<int>(),
            j.at("title").get<std::string>(),
            j.at("state").get<std::string>()};
}

// ---------------------------------------------------------------------------
// CachingGitHubClient
// ---------------------------------------------------------------------------
CachingGitHubClient::CachingGitHubClient(std::string token,
                                           ResponseCache* cache)
    : token_(std::move(token)),
      cache_(cache ? cache : &owned_cache_) {}

namespace {
size_t write_cb(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}

std::string to_lower(std::string s) {
    for (auto& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

using HeaderList = std::vector<std::pair<std::string,std::string>>;

size_t header_cb(char* buf, size_t sz, size_t n, void* ud) {
    const size_t len = sz * n;
    auto* hdrs = static_cast<HeaderList*>(ud);
    std::string line(buf, len);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
        line.pop_back();
    const auto colon = line.find(':');
    if (colon == std::string::npos) return len;
    std::string name  = to_lower(line.substr(0, colon));
    std::string value = line.substr(colon + 1);
    const auto vs = value.find_first_not_of(' ');
    if (vs != std::string::npos) value = value.substr(vs);
    hdrs->emplace_back(std::move(name), std::move(value));
    return len;
}
} // namespace

CachingGitHubClient::RawResponse CachingGitHubClient::do_get(
        const std::string& url,
        const std::vector<std::pair<std::string,std::string>>& extra_headers) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl_easy_init failed");

    RawResponse resp;

    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
    hdrs = curl_slist_append(hdrs, "X-GitHub-Api-Version: 2022-11-28");
    if (!token_.empty()) {
        const std::string auth = "Authorization: Bearer " + token_;
        hdrs = curl_slist_append(hdrs, auth.c_str());
    }
    // Inject conditional headers
    for (const auto& [name, value] : extra_headers) {
        const std::string h = name + ": " + value;
        hdrs = curl_slist_append(hdrs, h.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "raw-connections-book/1.0");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &resp.headers);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.status_code);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(res));

    return resp;
}

Issue CachingGitHubClient::get_issue(const std::string& owner,
                                      const std::string& repo,
                                      int number) {
    const std::string url = g_api_base + "/repos/" + owner + "/" + repo +
                            "/issues/" + std::to_string(number);

    // Build conditional request headers from cache
    std::vector<std::pair<std::string,std::string>> cond_headers;
    const CachedResponse* cached = cache_->find(url);
    if (cached) {
        if (cached->etag)          cond_headers.emplace_back("If-None-Match",     *cached->etag);
        if (cached->last_modified) cond_headers.emplace_back("If-Modified-Since", *cached->last_modified);
    }

    auto resp = do_get(url, cond_headers);

    if (resp.status_code == 304) {
        // Not Modified — return the cached body
        if (!cached) throw std::runtime_error("304 with no cached entry");
        return Issue::from_json(json::parse(cached->body));
    }

    if (resp.status_code < 200 || resp.status_code >= 300)
        throw GitHubError(static_cast<int>(resp.status_code),
                          "HTTP " + std::to_string(resp.status_code));

    // Update cache with new response
    CachedResponse entry;
    entry.body          = resp.body;
    entry.etag          = extract_etag(resp.headers);
    entry.last_modified = extract_last_modified(resp.headers);
    cache_->put(url, std::move(entry));

    return Issue::from_json(json::parse(resp.body));
}
