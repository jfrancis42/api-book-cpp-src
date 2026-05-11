#include "beast_get.hpp"
#include <gtest/gtest.h>

// ---- HTTP request construction -----------------------------------------

TEST(BeastRequest, HasCorrectMethod) {
    auto req = make_get_request("example.com", "/api/items");
    EXPECT_EQ(req.method(), http::verb::get);
}

TEST(BeastRequest, HasCorrectTarget) {
    auto req = make_get_request("example.com", "/api/items?page=2");
    EXPECT_EQ(std::string{req.target()}, "/api/items?page=2");
}

TEST(BeastRequest, HasHostHeader) {
    auto req = make_get_request("api.example.com", "/");
    auto host = req[http::field::host];
    EXPECT_EQ(std::string{host}, "api.example.com");
}

TEST(BeastRequest, HasUserAgentHeader) {
    auto req = make_get_request("example.com", "/");
    auto ua = req[http::field::user_agent];
    EXPECT_FALSE(std::string{ua}.empty());
}

TEST(BeastRequest, HasAcceptHeader) {
    auto req = make_get_request("example.com", "/");
    auto accept = req[http::field::accept];
    EXPECT_NE(std::string{accept}.find("json"), std::string::npos);
}

TEST(BeastRequest, HttpVersion11) {
    auto req = make_get_request("example.com", "/");
    EXPECT_EQ(req.version(), 11);
}

// ---- Response parsing (using a locally fabricated response) -------------

TEST(BeastResponse, StatusCode) {
    http::response<http::string_body> resp{http::status::ok, 11};
    resp.set(http::field::content_type, "application/json");
    resp.body() = R"({"ok":true})";
    resp.prepare_payload();

    EXPECT_EQ(resp.result_int(), 200);
    EXPECT_EQ(resp.body(), R"({"ok":true})");
}

TEST(BeastResponse, HeaderAccess) {
    http::response<http::string_body> resp{http::status::not_found, 11};
    resp.set(http::field::content_type, "application/json");
    resp.set("X-Request-Id", "abc123");
    resp.prepare_payload();

    EXPECT_EQ(resp.result_int(), 404);
    EXPECT_EQ(std::string{resp["X-Request-Id"]}, "abc123");
}

TEST(BeastResponse, NotFoundStatus) {
    http::response<http::string_body> resp{http::status::not_found, 11};
    EXPECT_EQ(resp.result(), http::status::not_found);
    EXPECT_EQ(resp.result_int(), 404);
}

// ---- Live HTTP test (may fail if network unavailable) ------------------

TEST(BeastGet, DISABLED_LiveRequest) {
    // Disabled by default — requires internet access
    auto resp = beast_get_sync("httpbin.org", "80", "/get");
    EXPECT_EQ(resp.result_int(), 200);
    EXPECT_FALSE(resp.body().empty());
}
