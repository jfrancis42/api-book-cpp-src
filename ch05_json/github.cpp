#include "github.hpp"
#include <curl/curl.h>

using json = nlohmann::json;

// ---- JSON helpers ----

namespace {

size_t write_cb(char* ptr, size_t size, size_t nmemb, void* ud) {
    static_cast<std::string*>(ud)->append(ptr, size * nmemb);
    return size * nmemb;
}

std::optional<std::string> opt_str(const json& j, const std::string& key) {
    if (!j.contains(key) || j[key].is_null()) return std::nullopt;
    return j[key].get<std::string>();
}

} // namespace

// ---- User ----

User User::from_json(const json& j) {
    User u;
    u.login        = j.at("login").get<std::string>();
    u.name         = j.value("name", "");
    u.bio          = opt_str(j, "bio");
    u.public_repos = j.value("public_repos", 0);
    u.followers    = j.value("followers", 0);
    u.following    = j.value("following", 0);
    return u;
}

json User::to_json() const {
    json j;
    j["login"]        = login;
    j["name"]         = name;
    j["bio"]          = bio.value_or("");
    j["public_repos"] = public_repos;
    j["followers"]    = followers;
    j["following"]    = following;
    return j;
}

// ---- Label ----

Label Label::from_json(const json& j) {
    return {j.at("name").get<std::string>(),
            j.at("color").get<std::string>()};
}

// ---- Issue ----

Issue Issue::from_json(const json& j) {
    Issue i;
    i.number = j.at("number").get<int>();
    i.title  = j.at("title").get<std::string>();
    i.state  = j.at("state").get<std::string>();
    i.body   = opt_str(j, "body");
    for (const auto& lj : j.value("labels", json::array()))
        i.labels.push_back(Label::from_json(lj));
    return i;
}

// ---- Repo ----

Repo Repo::from_json(const json& j) {
    Repo r;
    r.full_name        = j.at("full_name").get<std::string>();
    r.description      = opt_str(j, "description");
    r.language         = opt_str(j, "language");
    r.stargazers_count = j.value("stargazers_count", 0);
    r.forks_count      = j.value("forks_count", 0);
    r.is_private       = j.value("private", false);
    return r;
}

json Repo::to_json() const {
    json j;
    j["full_name"]        = full_name;
    j["description"]      = description.value_or("");
    j["language"]         = language.value_or("");
    j["stargazers_count"] = stargazers_count;
    j["forks_count"]      = forks_count;
    j["private"]          = is_private;
    return j;
}

// ---- GitHubClient ----

GitHubClient::GitHubClient(std::string token) : token_(std::move(token)) {}

std::string GitHubClient::do_get(const std::string& path) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl_easy_init failed");

    std::string body;
    long http_code = 0;

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Accept: application/vnd.github+json");
    headers = curl_slist_append(headers, "X-GitHub-Api-Version: 2022-11-28");
    std::string auth;
    if (!token_.empty()) {
        auth = "Authorization: Bearer " + token_;
        headers = curl_slist_append(headers, auth.c_str());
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
        throw std::runtime_error(std::string("curl: ") + curl_easy_strerror(res));
    if (http_code < 200 || http_code >= 300)
        throw GitHubError(static_cast<int>(http_code),
                          "HTTP " + std::to_string(http_code) + ": " + body);
    return body;
}

User GitHubClient::get_user(const std::string& username) {
    return User::from_json(json::parse(do_get("/users/" + username)));
}

Repo GitHubClient::get_repo(const std::string& owner, const std::string& repo) {
    return Repo::from_json(json::parse(do_get("/repos/" + owner + "/" + repo)));
}

std::vector<Issue> GitHubClient::list_issues(const std::string& owner,
                                              const std::string& repo) {
    const auto arr = json::parse(do_get("/repos/" + owner + "/" + repo + "/issues"));
    std::vector<Issue> issues;
    issues.reserve(arr.size());
    for (const auto& j : arr)
        issues.push_back(Issue::from_json(j));
    return issues;
}
