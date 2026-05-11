#include "github.hpp"
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <sstream>
#include <stdexcept>

using json = nlohmann::json;

namespace {

size_t write_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* buf = static_cast<std::string*>(userdata);
    buf->append(ptr, size * nmemb);
    return size * nmemb;
}

} // namespace

GitHubClient::GitHubClient(std::string token) : token_(std::move(token)) {}

std::string GitHubClient::do_get(const std::string& path) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl_easy_init failed");

    std::string body;
    long http_code = 0;

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Accept: application/vnd.github+json");
    headers = curl_slist_append(headers, "X-GitHub-Api-Version: 2022-11-28");

    std::string auth_header;
    if (!token_.empty()) {
        auth_header = "Authorization: Bearer " + token_;
        headers = curl_slist_append(headers, auth_header.c_str());
    }

    const std::string url = g_api_base + path;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "raw-connections-book/1.0");

    CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK)
        throw std::runtime_error(std::string("curl error: ") + curl_easy_strerror(res));

    if (http_code < 200 || http_code >= 300)
        throw GitHubError(static_cast<int>(http_code),
                          "GitHub API error " + std::to_string(http_code) + ": " + body);

    return body;
}

std::string GitHubClient::get_zen() {
    return do_get("/zen");
}

namespace {
// GitHub returns null for optional string fields; treat null as empty.
std::string str_or_empty(const json& j, const std::string& key) {
    if (!j.contains(key) || j[key].is_null()) return "";
    return j[key].get<std::string>();
}
} // namespace

User GitHubClient::get_user(const std::string& username) {
    const auto body = do_get("/users/" + username);
    const auto j = json::parse(body);
    User u;
    u.login     = str_or_empty(j, "login");
    u.name      = str_or_empty(j, "name");
    u.bio       = str_or_empty(j, "bio");
    u.followers = j.value("followers", 0);
    u.following = j.value("following", 0);
    return u;
}

User GitHubClient::get_authenticated_user() {
    const auto body = do_get("/user");
    const auto j = json::parse(body);
    User u;
    u.login     = str_or_empty(j, "login");
    u.name      = str_or_empty(j, "name");
    u.bio       = str_or_empty(j, "bio");
    u.followers = j.value("followers", 0);
    u.following = j.value("following", 0);
    return u;
}

Repo GitHubClient::get_repo(const std::string& owner, const std::string& repo) {
    const auto body = do_get("/repos/" + owner + "/" + repo);
    const auto j = json::parse(body);
    Repo r;
    r.full_name        = j.value("full_name", "");
    r.description      = j.value("description", "");
    r.language         = j.value("language", "");
    r.stargazers_count = j.value("stargazers_count", 0);
    r.forks_count      = j.value("forks_count", 0);
    return r;
}
