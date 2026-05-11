#include "github.hpp"
#include <curl/curl.h>

using json = nlohmann::json;

namespace {
size_t write_cb(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}
} // namespace

// ---------------------------------------------------------------------------
// Label
// ---------------------------------------------------------------------------
Label Label::from_json(const json& j) {
    return {j.at("name").get<std::string>()};
}

// ---------------------------------------------------------------------------
// Issue
// ---------------------------------------------------------------------------
Issue Issue::from_json(const json& j) {
    Issue iss;
    iss.number = j.at("number").get<int>();
    iss.title  = j.at("title").get<std::string>();
    iss.state  = j.at("state").get<std::string>();
    if (j.contains("body") && !j["body"].is_null())
        iss.body = j["body"].get<std::string>();
    if (j.contains("labels") && j["labels"].is_array())
        for (const auto& lj : j["labels"])
            iss.labels.push_back(Label::from_json(lj));
    return iss;
}

// ---------------------------------------------------------------------------
// IssueUpdate
// ---------------------------------------------------------------------------
json IssueUpdate::to_json() const {
    json j = json::object();
    if (title)  j["title"]  = *title;
    if (body)   j["body"]   = *body;
    if (state)  j["state"]  = *state;
    if (labels) {
        j["labels"] = json::array();
        for (const auto& l : *labels) j["labels"].push_back(l);
    }
    return j;
}

// ---------------------------------------------------------------------------
// GitHubClient
// ---------------------------------------------------------------------------
GitHubClient::GitHubClient(std::string token) : token_(std::move(token)) {}

GitHubClient::Response GitHubClient::do_request(const std::string& method,
                                                  const std::string& path,
                                                  const std::string& json_body) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl_easy_init failed");

    Response resp;

    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
    hdrs = curl_slist_append(hdrs, "X-GitHub-Api-Version: 2022-11-28");
    if (!token_.empty()) {
        std::string auth = "Authorization: Bearer " + token_;
        hdrs = curl_slist_append(hdrs, auth.c_str());
    }

    const std::string url = g_api_base + path;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "raw-connections-book/1.0");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);

    if (method == "POST") {
        hdrs = curl_slist_append(hdrs, "Content-Type: application/json");
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_body.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE,
                         static_cast<long>(json_body.size()));
    } else if (method == "PATCH" || method == "PUT") {
        hdrs = curl_slist_append(hdrs, "Content-Type: application/json");
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_body.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE,
                         static_cast<long>(json_body.size()));
    } else {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.status_code);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(res));

    return resp;
}

Issue GitHubClient::create_issue(const std::string& owner,
                                  const std::string& repo,
                                  const std::string& title,
                                  const std::string& body,
                                  const std::vector<std::string>& labels) {
    json req = {{"title", title}};
    if (!body.empty())   req["body"]   = body;
    if (!labels.empty()) req["labels"] = labels;

    const std::string path = "/repos/" + owner + "/" + repo + "/issues";
    auto resp = do_request("POST", path, req.dump());

    if (resp.status_code != 201)
        throw GitHubError(static_cast<int>(resp.status_code),
                          "Expected 201, got " +
                          std::to_string(resp.status_code) + ": " + resp.body);

    return Issue::from_json(json::parse(resp.body));
}

Issue GitHubClient::update_issue(const std::string& owner,
                                  const std::string& repo,
                                  int number,
                                  const IssueUpdate& update) {
    const std::string path = "/repos/" + owner + "/" + repo +
                             "/issues/" + std::to_string(number);
    auto resp = do_request("PATCH", path, update.to_json().dump());

    if (resp.status_code != 200)
        throw GitHubError(static_cast<int>(resp.status_code),
                          "Expected 200, got " +
                          std::to_string(resp.status_code) + ": " + resp.body);

    return Issue::from_json(json::parse(resp.body));
}

Issue GitHubClient::close_issue(const std::string& owner,
                                 const std::string& repo,
                                 int number) {
    IssueUpdate upd;
    upd.state = "closed";
    return update_issue(owner, repo, number, upd);
}
