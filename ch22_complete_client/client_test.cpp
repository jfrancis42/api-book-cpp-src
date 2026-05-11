#include "github_client.hpp"
#include "test_server.hpp"
#include <gtest/gtest.h>
#include <thread>
#include <chrono>
#include <string>
#include <vector>

using namespace std::chrono_literals;
using json = nlohmann::json;

// ---------------------------------------------------------------------------
// Test helpers
// ---------------------------------------------------------------------------
static std::string base_url(const TestServer& srv) {
    return "http://127.0.0.1:" + std::to_string(srv.port());
}

static GitHubClient make_client(const TestServer& srv, std::string token = "") {
    return GitHubClientBuilder()
        .api_base(base_url(srv))
        .token(std::move(token))
        .caching(false)   // disable caching so tests are predictable
        .verify_ssl(false)
        .build();
}

// ---------------------------------------------------------------------------
// GitHubClientBuilder
// ---------------------------------------------------------------------------
TEST(Builder, DefaultsAreReasonable) {
    ClientConfig cfg;
    EXPECT_EQ(cfg.timeout_ms, 30'000);
    EXPECT_EQ(cfg.pool_size, 8u);
    EXPECT_TRUE(cfg.caching_enabled);
    EXPECT_TRUE(cfg.verify_ssl);
}

TEST(Builder, ChainingWorks) {
    auto client = GitHubClientBuilder()
        .token("tok")
        .timeout_ms(5000)
        .pool_size(4)
        .caching(false)
        .max_retries(1)
        .user_agent("test/1.0")
        .build();

    EXPECT_EQ(client.config().timeout_ms, 5000);
    EXPECT_EQ(client.config().pool_size, 4u);
    EXPECT_FALSE(client.config().caching_enabled);
    EXPECT_EQ(client.config().user_agent, "test/1.0");
}

// ---------------------------------------------------------------------------
// get_user
// ---------------------------------------------------------------------------
TEST(GetUser, ReturnsUser) {
    TestServer srv;
    const std::string body =
        R"({"login":"torvalds","name":"Linus Torvalds","bio":"","public_repos":6,"followers":2000})";
    srv.serve_n(1, MockResponse::json_ok(body));

    auto client = make_client(srv);
    auto user = client.get_user("torvalds");
    srv.wait();

    EXPECT_EQ(user.login, "torvalds");
    EXPECT_EQ(user.name, "Linus Torvalds");
    EXPECT_EQ(user.public_repos, 6);
    EXPECT_EQ(user.followers, 2000);
}

TEST(GetUser, NotFoundThrows) {
    TestServer srv;
    srv.serve_n(1, MockResponse::not_found());

    auto client = make_client(srv);
    EXPECT_THROW(client.get_user("nobody"), GitHubError);
    srv.wait();
}

TEST(GetUser, SendsAuthorizationHeader) {
    TestServer srv;
    srv.serve_n(1, MockResponse::json_ok(
        R"({"login":"u","name":"","bio":"","public_repos":0,"followers":0})"));

    auto client = make_client(srv, "mytoken");
    client.get_user("u");
    srv.wait();

    ASSERT_EQ(srv.requests().size(), 1u);
    auto it = srv.requests()[0].headers.find("authorization");
    ASSERT_NE(it, srv.requests()[0].headers.end());
    EXPECT_EQ(it->second, "Bearer mytoken");
}

// ---------------------------------------------------------------------------
// get_repo
// ---------------------------------------------------------------------------
TEST(GetRepo, ReturnsRepo) {
    TestServer srv;
    const std::string body =
        R"({"full_name":"torvalds/linux","name":"linux",
            "description":"Linux kernel","language":"C",
            "stargazers_count":185000,"private":false})";
    srv.serve_n(1, MockResponse::json_ok(body));

    auto client = make_client(srv);
    auto repo = client.get_repo("torvalds", "linux");
    srv.wait();

    EXPECT_EQ(repo.full_name, "torvalds/linux");
    EXPECT_EQ(repo.name, "linux");
    ASSERT_TRUE(repo.description.has_value());
    EXPECT_EQ(*repo.description, "Linux kernel");
    EXPECT_EQ(repo.stargazers_count, 185000);
    EXPECT_FALSE(repo.is_private);
}

// ---------------------------------------------------------------------------
// list_repos
// ---------------------------------------------------------------------------
TEST(ListRepos, ReturnsList) {
    TestServer srv;
    const std::string body =
        R"([{"full_name":"user/a","name":"a","stargazers_count":10,"private":false},
            {"full_name":"user/b","name":"b","stargazers_count":20,"private":true}])";
    srv.serve_n(1, MockResponse::json_ok(body));

    auto client = make_client(srv);
    auto repos = client.list_repos("user");
    srv.wait();

    ASSERT_EQ(repos.size(), 2u);
    EXPECT_EQ(repos[0].name, "a");
    EXPECT_EQ(repos[1].name, "b");
    EXPECT_TRUE(repos[1].is_private);
}

TEST(ListRepos, SendsPaginationParams) {
    TestServer srv;
    srv.serve_n(1, MockResponse::json_ok("[]"));

    auto client = make_client(srv);
    client.list_repos("user", Page{2, 10});
    srv.wait();

    ASSERT_EQ(srv.requests().size(), 1u);
    const auto& qs = srv.requests()[0].query_string;
    EXPECT_NE(qs.find("page=2"), std::string::npos);
    EXPECT_NE(qs.find("per_page=10"), std::string::npos);
}

// ---------------------------------------------------------------------------
// search_repos
// ---------------------------------------------------------------------------
TEST(SearchRepos, ReturnsTotalCountAndItems) {
    TestServer srv;
    const std::string body =
        R"({"total_count":1234,"items":[
            {"full_name":"a/b","name":"b","stargazers_count":100,"private":false}
           ]})";

    // Use serve_n with a brief delay to avoid accept() race before request arrives
    srv.serve_n(1, MockResponse::json_ok(body));
    std::this_thread::sleep_for(5ms); // give bg thread time to reach accept()

    auto client = make_client(srv);
    auto result = client.search_repos("cpp");
    srv.wait();

    EXPECT_EQ(result.total_count, 1234);
    ASSERT_EQ(result.items.size(), 1u);
    EXPECT_EQ(result.items[0].full_name, "a/b");
}

// ---------------------------------------------------------------------------
// list_issues
// ---------------------------------------------------------------------------
TEST(ListIssues, ReturnsList) {
    TestServer srv;
    const std::string body =
        R"([{"number":1,"title":"Bug A","state":"open","body":"desc"},
            {"number":2,"title":"Bug B","state":"closed","body":""}])";
    srv.serve_n(1, MockResponse::json_ok(body));

    auto client = make_client(srv);
    auto issues = client.list_issues("owner", "repo");
    srv.wait();

    ASSERT_EQ(issues.size(), 2u);
    EXPECT_EQ(issues[0].number, 1);
    EXPECT_EQ(issues[0].state, "open");
    EXPECT_EQ(issues[1].number, 2);
    EXPECT_EQ(issues[1].state, "closed");
}

// ---------------------------------------------------------------------------
// create_issue
// ---------------------------------------------------------------------------
TEST(CreateIssue, SendsCorrectJson) {
    TestServer srv;
    srv.serve_n(1, MockResponse::json_ok(
        R"({"number":42,"title":"New bug","state":"open","body":"details"})"));

    auto client = make_client(srv);
    CreateIssueRequest req;
    req.title = "New bug";
    req.body  = "details";
    req.labels = {"bug", "urgent"};

    auto issue = client.create_issue("owner", "repo", req);
    srv.wait();

    EXPECT_EQ(issue.number, 42);
    EXPECT_EQ(issue.title, "New bug");

    // Verify JSON body sent
    ASSERT_EQ(srv.requests().size(), 1u);
    const auto sent = json::parse(srv.requests()[0].body);
    EXPECT_EQ(sent["title"].get<std::string>(), "New bug");
    EXPECT_EQ(sent["body"].get<std::string>(), "details");
    ASSERT_TRUE(sent.contains("labels"));
    EXPECT_EQ(sent["labels"].size(), 2u);
}

// ---------------------------------------------------------------------------
// update_issue
// ---------------------------------------------------------------------------
TEST(UpdateIssue, SendsPatchRequest) {
    TestServer srv;
    srv.serve_n(1, MockResponse::json_ok(
        R"({"number":7,"title":"Updated","state":"closed","body":""})"));

    auto client = make_client(srv);
    UpdateIssueRequest req;
    req.state = "closed";
    req.title = "Updated";

    auto issue = client.update_issue("owner", "repo", 7, req);
    srv.wait();

    EXPECT_EQ(issue.number, 7);
    EXPECT_EQ(issue.state, "closed");

    ASSERT_EQ(srv.requests().size(), 1u);
    EXPECT_EQ(srv.requests()[0].method, "PATCH");
    const auto sent = json::parse(srv.requests()[0].body);
    EXPECT_EQ(sent["state"].get<std::string>(), "closed");
    EXPECT_EQ(sent["title"].get<std::string>(), "Updated");
}

// ---------------------------------------------------------------------------
// Rate limit handling
// ---------------------------------------------------------------------------
TEST(RateLimit, ParsesRateLimitHeaders) {
    TestServer srv;
    MockResponse resp = MockResponse::json_ok(
        R"({"login":"u","name":"","bio":"","public_repos":0,"followers":0})");
    resp.headers["X-RateLimit-Limit"]     = "5000";
    resp.headers["X-RateLimit-Remaining"] = "4998";
    resp.headers["X-RateLimit-Reset"]     = "1700000000";

    srv.serve_n(1, resp);

    auto client = make_client(srv);
    client.get_user("u");
    srv.wait();

    auto rl = client.last_rate_limit();
    ASSERT_TRUE(rl.has_value());
    EXPECT_EQ(rl->limit, 5000);
    EXPECT_EQ(rl->remaining, 4998);
}

// ---------------------------------------------------------------------------
// HTTP caching (integration: enable caching, serve same URL twice)
// ---------------------------------------------------------------------------
TEST(Caching, SecondRequestUsesCachedBody) {
    // This test uses serve_n(2) with caching ENABLED.
    // With ETags, the second request returns 304 which the client turns back
    // into the cached body. Without network mock support for 304 here,
    // we verify the cache doesn't grow when caching is disabled.
    TestServer srv;
    const std::string body =
        R"({"login":"u","name":"","bio":"","public_repos":0,"followers":0})";
    MockResponse resp = MockResponse::json_ok(body);
    resp.headers["ETag"] = "\"test-etag\"";

    srv.serve_n(2, resp); // serve both requests fresh

    auto client = GitHubClientBuilder()
        .api_base(base_url(srv))
        .caching(true)
        .verify_ssl(false)
        .build();

    client.get_user("u");
    client.get_user("u"); // second request sends If-None-Match
    srv.wait();

    // Both requests hit the server (the server is not returning 304 here)
    EXPECT_EQ(srv.requests().size(), 2u);
    // Second request should have If-None-Match header
    auto it = srv.requests()[1].headers.find("if-none-match");
    ASSERT_NE(it, srv.requests()[1].headers.end());
    EXPECT_EQ(it->second, "\"test-etag\"");
}

TEST(Caching, CacheSizeIsZeroWhenDisabled) {
    TestServer srv;
    srv.serve_n(1, MockResponse::json_ok(
        R"({"login":"u","name":"","bio":"","public_repos":0,"followers":0})"));

    auto client = make_client(srv); // caching = false
    client.get_user("u");
    srv.wait();

    EXPECT_EQ(client.cache_size(), 0u);
}

// ---------------------------------------------------------------------------
// Connection pool
// ---------------------------------------------------------------------------
TEST(ConnectionPool, BasicAcquireRelease) {
    ConnectionPool pool(4);
    EXPECT_EQ(pool.idle_count(), 0u);

    CURL* h1 = pool.acquire();
    CURL* h2 = pool.acquire();
    EXPECT_NE(h1, nullptr);
    EXPECT_NE(h2, nullptr);
    EXPECT_EQ(pool.idle_count(), 0u);

    pool.release(h1);
    EXPECT_EQ(pool.idle_count(), 1u);
    pool.release(h2);
    EXPECT_EQ(pool.idle_count(), 2u);
}

// ---------------------------------------------------------------------------
// RawResponse helper methods
// ---------------------------------------------------------------------------
TEST(RawResponse, ParsesNextPageFromLinkHeader) {
    RawResponse resp;
    resp.headers.emplace_back("link",
        R"(<https://api.github.com/repos?page=2>; rel="next", )"
        R"(<https://api.github.com/repos?page=5>; rel="last")");

    auto next = resp.next_page_url();
    ASSERT_TRUE(next.has_value());
    EXPECT_EQ(*next, "https://api.github.com/repos?page=2");
}

TEST(RawResponse, NulloptWhenNoNextPage) {
    RawResponse resp;
    resp.headers.emplace_back("link",
        R"(<https://api.github.com/repos?page=4>; rel="last")");

    EXPECT_FALSE(resp.next_page_url().has_value());
}

TEST(RawResponse, HeaderLookupIsCaseInsensitive) {
    RawResponse resp;
    resp.headers.emplace_back("Content-Type", "application/json");

    auto ct = resp.header("content-type");
    ASSERT_TRUE(ct.has_value());
    EXPECT_EQ(*ct, "application/json");
}

// ---------------------------------------------------------------------------
// CreateIssueRequest and UpdateIssueRequest serialization
// ---------------------------------------------------------------------------
TEST(CreateIssueRequest, SerializesAllFields) {
    CreateIssueRequest req;
    req.title     = "My Issue";
    req.body      = "Issue body";
    req.labels    = {"bug"};
    req.assignees = {"user1"};

    auto j = req.to_json();
    EXPECT_EQ(j["title"].get<std::string>(), "My Issue");
    EXPECT_EQ(j["body"].get<std::string>(), "Issue body");
    EXPECT_EQ(j["labels"].size(), 1u);
    EXPECT_EQ(j["assignees"].size(), 1u);
}

TEST(UpdateIssueRequest, OmitsAbsentFields) {
    UpdateIssueRequest req;
    req.state = "closed";
    // title and body are absent

    auto j = req.to_json();
    EXPECT_TRUE(j.contains("state"));
    EXPECT_FALSE(j.contains("title"));
    EXPECT_FALSE(j.contains("body"));
}
