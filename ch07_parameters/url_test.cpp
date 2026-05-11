#include "url.hpp"
#include <gtest/gtest.h>

TEST(UrlEncode, PlainString) {
    EXPECT_EQ(url_encode("hello"), "hello");
}

TEST(UrlEncode, SpaceBecomesPlus) {
    // curl_easy_escape uses %20 for spaces (application/x-www-form-urlencoded uses +)
    EXPECT_EQ(url_encode("hello world"), "hello%20world");
}

TEST(UrlEncode, SpecialChars) {
    EXPECT_EQ(url_encode("a&b=c"), "a%26b%3Dc");
}

TEST(UrlEncode, AtSign) {
    EXPECT_EQ(url_encode("user@example.com"), "user%40example.com");
}

TEST(UrlEncode, EmptyString) {
    EXPECT_EQ(url_encode(""), "");
}

TEST(UrlEncode, Slash) {
    EXPECT_EQ(url_encode("a/b"), "a%2Fb");
}

TEST(BuildQuery, SingleParam) {
    auto q = build_query({{"key", "value"}});
    EXPECT_EQ(q, "key=value");
}

TEST(BuildQuery, MultipleParams) {
    auto q = build_query({{"a", "1"}, {"b", "2"}, {"c", "3"}});
    EXPECT_EQ(q, "a=1&b=2&c=3");
}

TEST(BuildQuery, SpecialValueChars) {
    auto q = build_query({{"q", "language:C++ stars:>1000"}});
    EXPECT_EQ(q, "q=language%3AC%2B%2B%20stars%3A%3E1000");
}

TEST(BuildQuery, Empty) {
    EXPECT_EQ(build_query({}), "");
}

TEST(AppendQuery, AddsQuestionMark) {
    auto url = append_query("https://api.example.com/repos",
                            {{"per_page", "10"}, {"page", "1"}});
    EXPECT_EQ(url, "https://api.example.com/repos?per_page=10&page=1");
}

TEST(AppendQuery, EmptyParamsReturnsBase) {
    auto url = append_query("https://api.example.com/repos", {});
    EXPECT_EQ(url, "https://api.example.com/repos");
}

TEST(AppendQuery, EncodesValues) {
    auto url = append_query("https://api.example.com/search",
                            {{"q", "hello world"}});
    EXPECT_EQ(url, "https://api.example.com/search?q=hello%20world");
}
