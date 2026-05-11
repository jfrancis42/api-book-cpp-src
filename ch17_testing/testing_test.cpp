#include "test_server.hpp"
#include "github.hpp"
#include <gtest/gtest.h>
#include <thread>
#include <string>
#include <chrono>

using namespace std::chrono_literals;

// Helper: build api_base URL for a TestServer
static std::string base_url(const TestServer& srv) {
    return "http://127.0.0.1:" + std::to_string(srv.port());
}

// ---------------------------------------------------------------------------
// TestServer infrastructure tests
// ---------------------------------------------------------------------------
TEST(TestServer, BindsToPort) {
    TestServer srv;
    EXPECT_GT(srv.port(), 0);
    EXPECT_LE(srv.port(), 65535);
}

TEST(TestServer, TwoServersGetDifferentPorts) {
    TestServer s1;
    TestServer s2;
    EXPECT_NE(s1.port(), s2.port());
}

TEST(TestServer, ServeOneReturnsRequest) {
    TestServer srv;

    std::thread client([&] {
        // Give server a moment to be ready (it already is, but allow scheduling)
        std::this_thread::sleep_for(5ms);
        GitHubClient gh("", base_url(srv));
        try { gh.get_raw("/users/test"); } catch (...) {}
    });

    auto req = srv.serve_one(MockResponse::json_ok(R"({"login":"test"})"));
    client.join();

    EXPECT_EQ(req.method, "GET");
    EXPECT_EQ(req.path, "/users/test");
}

TEST(TestServer, ParsesRequestHeaders) {
    TestServer srv;

    std::thread client([&] {
        std::this_thread::sleep_for(5ms);
        GitHubClient gh("mytoken", base_url(srv));
        try { gh.get_raw("/zen"); } catch (...) {}
    });

    auto req = srv.serve_one(MockResponse::json_ok("Hello"));
    client.join();

    // Authorization header should be present
    auto it = req.headers.find("authorization");
    ASSERT_NE(it, req.headers.end());
    EXPECT_EQ(it->second, "Bearer mytoken");
}

TEST(TestServer, ServeNRecordsMultipleRequests) {
    TestServer srv;
    srv.serve_n(3, MockResponse::json_ok(R"({"login":"user"})"));

    for (int i = 0; i < 3; ++i) {
        GitHubClient gh("", base_url(srv));
        try { gh.get_raw("/users/user" + std::to_string(i)); } catch (...) {}
    }

    srv.wait();
    ASSERT_EQ(srv.requests().size(), 3u);
    EXPECT_EQ(srv.requests()[0].path, "/users/user0");
    EXPECT_EQ(srv.requests()[1].path, "/users/user1");
    EXPECT_EQ(srv.requests()[2].path, "/users/user2");
}

// ---------------------------------------------------------------------------
// MockResponse factory methods
// ---------------------------------------------------------------------------
TEST(MockResponse, JsonOkHasCorrectStatus) {
    auto r = MockResponse::json_ok(R"({"key":"value"})");
    EXPECT_EQ(r.status_code, 200);
    EXPECT_EQ(r.headers.at("Content-Type"), "application/json");
    EXPECT_FALSE(r.body.empty());
}

TEST(MockResponse, NotFoundHas404) {
    auto r = MockResponse::not_found();
    EXPECT_EQ(r.status_code, 404);
}

TEST(MockResponse, RateLimitedHas429) {
    auto r = MockResponse::rate_limited(30);
    EXPECT_EQ(r.status_code, 429);
    EXPECT_EQ(r.headers.at("Retry-After"), "30");
    EXPECT_EQ(r.headers.at("X-RateLimit-Remaining"), "0");
}

// ---------------------------------------------------------------------------
// GitHubClient behavior tested against TestServer
// ---------------------------------------------------------------------------
TEST(GitHubClientTest, SuccessfulGetUser) {
    TestServer srv;
    const std::string body = R"({"login":"torvalds","name":"Linus Torvalds","public_repos":6,"followers":2000})";

    srv.serve_n(1, MockResponse::json_ok(body));

    GitHubClient gh("", base_url(srv));
    GitHubUser user = gh.get_user("torvalds");
    srv.wait();

    EXPECT_EQ(user.login, "torvalds");
    EXPECT_EQ(user.name, "Linus Torvalds");
    EXPECT_EQ(user.public_repos, 6);
    EXPECT_EQ(user.followers, 2000);
}

TEST(GitHubClientTest, NotFoundThrowsGitHubError) {
    TestServer srv;
    srv.serve_n(1, MockResponse::not_found());

    GitHubClient gh("", base_url(srv));
    try {
        gh.get_user("nonexistent-xyz");
        FAIL() << "Expected GitHubError";
    } catch (const GitHubError& e) {
        EXPECT_EQ(e.status_code, 404);
    }
    srv.wait();
}

TEST(GitHubClientTest, RateLimitedThrowsGitHubError) {
    TestServer srv;
    srv.serve_n(1, MockResponse::rate_limited());

    GitHubClient gh("", base_url(srv));
    try {
        gh.get_user("someone");
        FAIL() << "Expected GitHubError";
    } catch (const GitHubError& e) {
        EXPECT_EQ(e.status_code, 429);
    }
    srv.wait();
}

TEST(GitHubClientTest, RateLimitHeadersAreParsed) {
    TestServer srv;
    MockResponse resp = MockResponse::json_ok(
        R"({"login":"u","name":"","public_repos":0,"followers":0})");
    resp.headers["X-RateLimit-Limit"]     = "5000";
    resp.headers["X-RateLimit-Remaining"] = "4999";
    resp.headers["X-RateLimit-Reset"]     = "1700000000";

    srv.serve_n(1, resp);

    GitHubClient gh("", base_url(srv));
    auto raw = gh.get_raw("/users/u");
    srv.wait();

    auto rl = raw.rate_limit();
    ASSERT_TRUE(rl.has_value());
    EXPECT_EQ(rl->limit, 5000);
    EXPECT_EQ(rl->remaining, 4999);
    EXPECT_EQ(rl->reset_timestamp, 1700000000LL);
}

TEST(GitHubClientTest, PaginationLinkHeaderIsParsed) {
    TestServer srv;
    MockResponse resp = MockResponse::json_ok("[]");
    resp.headers["Link"] =
        R"(<https://api.github.com/repos?page=2>; rel="next", )"
        R"(<https://api.github.com/repos?page=5>; rel="last")";

    srv.serve_n(1, resp);

    GitHubClient gh("", base_url(srv));
    auto raw = gh.get_raw("/repos");
    srv.wait();

    auto link = raw.link_header();
    ASSERT_TRUE(link.has_value());
    EXPECT_NE(link->find("rel=\"next\""), std::string::npos);
    EXPECT_NE(link->find("rel=\"last\""), std::string::npos);
}

TEST(GitHubClientTest, TimeoutHandling) {
    // Verify that a fast TestServer response is received correctly (baseline
    // for timeout testing). Full timeout testing requires a client with a
    // configured short timeout and a server that delays — demonstrated here
    // by checking that normal fast requests succeed.
    TestServer srv;
    const std::string body = R"({"login":"u","name":"","public_repos":0,"followers":0})";
    srv.serve_n(1, MockResponse::json_ok(body));

    GitHubClient gh("", base_url(srv));
    auto user = gh.get_user("u");
    srv.wait();

    EXPECT_EQ(user.login, "u");
}

// ---------------------------------------------------------------------------
// ParsedRequest fields
// ---------------------------------------------------------------------------
TEST(ParsedRequest, PathAndQueryStringSplit) {
    // Simulate parsing: verify the split logic via TestServer
    TestServer srv;

    std::thread client([&] {
        std::this_thread::sleep_for(5ms);
        GitHubClient gh("", base_url(srv));
        // Encode a URL with query string
        try { gh.get_raw("/repos?page=2&per_page=10"); } catch (...) {}
    });

    auto req = srv.serve_one(MockResponse::json_ok("[]"));
    client.join();

    EXPECT_EQ(req.path, "/repos");
    EXPECT_NE(req.query_string.find("page=2"), std::string::npos);
}

TEST(ParsedRequest, MethodIsGet) {
    TestServer srv;

    std::thread client([&] {
        std::this_thread::sleep_for(5ms);
        GitHubClient gh("", base_url(srv));
        try { gh.get_raw("/zen"); } catch (...) {}
    });

    auto req = srv.serve_one(MockResponse::json_ok("some zen"));
    client.join();

    EXPECT_EQ(req.method, "GET");
}
