#include "async_github.hpp"
#include <asio/use_awaitable.hpp>
#include <stdexcept>
#include <thread>
#include <future>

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
// Synchronous HTTP helper
// ---------------------------------------------------------------------------
namespace {
size_t write_cb(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}
} // namespace

HttpResponse http_get_sync(const std::string& url, const std::string& token) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl_easy_init failed");

    HttpResponse resp;
    struct curl_slist* hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
    hdrs = curl_slist_append(hdrs, "X-GitHub-Api-Version: 2022-11-28");
    if (!token.empty()) {
        const std::string auth = "Authorization: Bearer " + token;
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

// ---------------------------------------------------------------------------
// Awaitable wrapper: run a blocking function on a new thread and await it.
//
// asio::post(executor, token) schedules a completion on the given executor
// when the token fires. We use a std::promise/future pair to bridge from the
// spawned thread back to the coroutine.
// ---------------------------------------------------------------------------
template<typename F>
static asio::awaitable<std::invoke_result_t<F>>
run_blocking(F f) {
    using T = std::invoke_result_t<F>;

    auto executor = co_await asio::this_coro::executor;

    // We'll use an Asio channel-like pattern: run the work in a thread,
    // then post the result back to the executor.
    std::promise<T> promise;
    auto future = promise.get_future();

    std::thread([f = std::move(f), p = std::move(promise)]() mutable {
        try {
            p.set_value(f());
        } catch (...) {
            p.set_exception(std::current_exception());
        }
    }).detach();

    // Poll the future by yielding until it's ready.
    // In a real application you'd use asio::post or an executor thread pool.
    // For simplicity we busy-wait with a tiny timer.
    while (future.wait_for(std::chrono::milliseconds(0)) !=
           std::future_status::ready) {
        asio::steady_timer t(executor, std::chrono::milliseconds(1));
        co_await t.async_wait(asio::use_awaitable);
    }

    co_return future.get();
}

// ---------------------------------------------------------------------------
// AsyncGitHubClient
// ---------------------------------------------------------------------------
AsyncGitHubClient::AsyncGitHubClient(std::string token)
    : token_(std::move(token)) {}

asio::awaitable<GitHubUser> AsyncGitHubClient::get_user(std::string username) {
    const std::string url = g_api_base + "/users/" + username;
    const std::string tok = token_;

    HttpResponse resp = co_await run_blocking([url, tok]() {
        return http_get_sync(url, tok);
    });

    if (resp.status_code < 200 || resp.status_code >= 300)
        throw GitHubError(static_cast<int>(resp.status_code),
                          "HTTP " + std::to_string(resp.status_code));

    co_return GitHubUser::from_json(json::parse(resp.body));
}

asio::awaitable<std::string> AsyncGitHubClient::get_zen() {
    const std::string url = g_api_base + "/zen";
    const std::string tok = token_;

    HttpResponse resp = co_await run_blocking([url, tok]() {
        return http_get_sync(url, tok);
    });

    if (resp.status_code < 200 || resp.status_code >= 300)
        throw GitHubError(static_cast<int>(resp.status_code),
                          "HTTP " + std::to_string(resp.status_code));

    co_return resp.body;
}

asio::awaitable<GitHubUser>
AsyncGitHubClient::get_user_after_delay(std::string username,
                                         std::chrono::milliseconds delay) {
    auto executor = co_await asio::this_coro::executor;

    // Wait for the specified delay using an Asio timer
    asio::steady_timer timer(executor, delay);
    co_await timer.async_wait(asio::use_awaitable);

    // Now fetch the user
    co_return co_await get_user(std::move(username));
}
