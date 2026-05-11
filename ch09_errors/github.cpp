#include "github.hpp"
#include <curl/curl.h>
#include <cstring>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// GitHubErrorBody
// ---------------------------------------------------------------------------
std::optional<GitHubErrorBody> GitHubErrorBody::parse(const std::string& text) {
    try {
        auto j = json::parse(text);
        if (!j.is_object() || !j.contains("message")) return std::nullopt;
        GitHubErrorBody body;
        body.message = j["message"].get<std::string>();
        if (j.contains("errors") && j["errors"].is_array()) {
            for (const auto& e : j["errors"]) {
                GitHubFieldError fe;
                if (e.contains("resource") && e["resource"].is_string())
                    fe.resource = e["resource"].get<std::string>();
                if (e.contains("field") && e["field"].is_string())
                    fe.field = e["field"].get<std::string>();
                if (e.contains("code") && e["code"].is_string())
                    fe.code = e["code"].get<std::string>();
                body.errors.push_back(std::move(fe));
            }
        }
        return body;
    } catch (...) {
        return std::nullopt;
    }
}

// ---------------------------------------------------------------------------
// throw_github_error
// ---------------------------------------------------------------------------
[[noreturn]] void throw_github_error(int status_code,
                                      const std::string& body,
                                      std::optional<int> retry_after) {
    auto parsed = GitHubErrorBody::parse(body);
    GitHubErrorBody eb = parsed.value_or(
        GitHubErrorBody{"HTTP " + std::to_string(status_code), {}});
    const std::string msg = eb.message.empty()
        ? "HTTP " + std::to_string(status_code)
        : eb.message;

    if (status_code == 401) throw UnauthorizedError(msg, std::move(eb));
    if (status_code == 404) throw NotFoundError(msg, std::move(eb));
    if (status_code == 429) throw RateLimitError(msg, retry_after, std::move(eb));
    if (status_code >= 500) throw ServerError(status_code, msg, std::move(eb));
    throw GitHubError(status_code, msg, std::move(eb));
}

// ---------------------------------------------------------------------------
// ApiError
// ---------------------------------------------------------------------------
ApiError ApiError::from_exception(const GitHubError& e) {
    ApiError a;
    a.status_code = e.status_code;
    a.message     = e.what();
    if (const auto* rl = dynamic_cast<const RateLimitError*>(&e))
        a.retry_after = rl->retry_after;
    return a;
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

struct HeaderCtx {
    std::optional<int> retry_after;
};

size_t header_cb(char* buf, size_t sz, size_t n, void* ud) {
    const size_t len = sz * n;
    auto* ctx = static_cast<HeaderCtx*>(ud);
    std::string line(buf, len);
    // Strip CRLF
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
        line.pop_back();
    const std::string prefix = "Retry-After: ";
    if (line.size() > prefix.size() &&
        line.substr(0, prefix.size()) == prefix) {
        try {
            ctx->retry_after = std::stoi(line.substr(prefix.size()));
        } catch (...) {}
    }
    return len;
}
} // namespace

GitHubClient::GitHubClient(std::string token) : token_(std::move(token)) {}

GitHubClient::Response GitHubClient::do_get(const std::string& path) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl_easy_init failed");

    Response resp;
    HeaderCtx hctx;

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

    resp.retry_after_header = hctx.retry_after;
    return resp;
}

void GitHubClient::throw_for_status(const Response& r) {
    if (r.status_code >= 200 && r.status_code < 300) return;
    throw_github_error(static_cast<int>(r.status_code),
                       r.body, r.retry_after_header);
}

Issue GitHubClient::get_issue(const std::string& owner,
                               const std::string& repo,
                               int number) {
    auto resp = do_get("/repos/" + owner + "/" + repo +
                       "/issues/" + std::to_string(number));
    throw_for_status(resp);
    return Issue::from_json(json::parse(resp.body));
}

Expected<Issue, ApiError>
GitHubClient::try_get_issue(const std::string& owner,
                              const std::string& repo,
                              int number) noexcept {
    try {
        return get_issue(owner, repo, number);
    } catch (const GitHubError& e) {
        return Unexpected<ApiError>{ApiError::from_exception(e)};
    } catch (const std::exception& e) {
        return Unexpected<ApiError>{ApiError{0, e.what(), std::nullopt}};
    }
}
