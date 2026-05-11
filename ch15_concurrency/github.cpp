#include "github.hpp"
#include <curl/curl.h>
#include <stdexcept>

using json = nlohmann::json;

GitHubUser GitHubUser::from_json(const json& j) {
    GitHubUser u;
    u.login = j.value("login", "");
    u.name  = j.value("name",  "");
    u.public_repos = j.value("public_repos", 0);
    u.followers    = j.value("followers",    0);
    return u;
}

namespace {
size_t write_cb(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}
} // namespace

GitHubClient::GitHubClient(std::string token)
    : token_(std::move(token)) {}

GitHubClient::RawResponse GitHubClient::do_get(const std::string& url) {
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

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "raw-connections-book/1.0");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 15000L);

    const CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.status_code);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);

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
