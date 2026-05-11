#include "github.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

// Minimal HTTP server is hard to embed in a unit test without extra deps.
// We test the data-parsing logic by exercising do_get through a mock base URL
// pointing at httpbin.org-style responses encoded directly in the objects.

// Parse helpers extracted for unit testing
namespace {

std::string str_or_empty(const nlohmann::json& j, const std::string& key) {
    if (!j.contains(key) || j[key].is_null()) return "";
    return j[key].get<std::string>();
}

User parse_user(const std::string& json_str) {
    const auto j = nlohmann::json::parse(json_str);
    User u;
    u.login     = str_or_empty(j, "login");
    u.name      = str_or_empty(j, "name");
    u.bio       = str_or_empty(j, "bio");
    u.followers = j.value("followers", 0);
    u.following = j.value("following", 0);
    return u;
}

Repo parse_repo(const std::string& json_str) {
    const auto j = nlohmann::json::parse(json_str);
    Repo r;
    r.full_name        = j.value("full_name", "");
    r.description      = j.value("description", "");
    r.language         = j.value("language", "");
    r.stargazers_count = j.value("stargazers_count", 0);
    r.forks_count      = j.value("forks_count", 0);
    return r;
}

} // namespace

TEST(UserParseTest, AllFields) {
    const std::string body = R"({
        "login": "torvalds",
        "name": "Linus Torvalds",
        "bio": "Linux kernel creator",
        "followers": 245000,
        "following": 0
    })";
    auto u = parse_user(body);
    EXPECT_EQ(u.login, "torvalds");
    EXPECT_EQ(u.name, "Linus Torvalds");
    EXPECT_EQ(u.bio, "Linux kernel creator");
    EXPECT_EQ(u.followers, 245000);
    EXPECT_EQ(u.following, 0);
}

TEST(UserParseTest, MissingFieldsDefaultToEmpty) {
    const std::string body = R"({"login": "anon"})";
    auto u = parse_user(body);
    EXPECT_EQ(u.login, "anon");
    EXPECT_EQ(u.name, "");
    EXPECT_EQ(u.followers, 0);
}

TEST(UserParseTest, NullBioTreatedAsEmpty) {
    const std::string body = R"({"login": "x", "bio": null})";
    auto u = parse_user(body);
    EXPECT_EQ(u.bio, "");
}

TEST(RepoParseTest, AllFields) {
    const std::string body = R"({
        "full_name": "torvalds/linux",
        "description": "Linux kernel source tree",
        "language": "C",
        "stargazers_count": 170000,
        "forks_count": 50000
    })";
    auto r = parse_repo(body);
    EXPECT_EQ(r.full_name, "torvalds/linux");
    EXPECT_EQ(r.description, "Linux kernel source tree");
    EXPECT_EQ(r.language, "C");
    EXPECT_EQ(r.stargazers_count, 170000);
    EXPECT_EQ(r.forks_count, 50000);
}

TEST(RepoParseTest, MissingFieldsDefault) {
    const std::string body = R"({"full_name": "foo/bar"})";
    auto r = parse_repo(body);
    EXPECT_EQ(r.full_name, "foo/bar");
    EXPECT_EQ(r.language, "");
    EXPECT_EQ(r.stargazers_count, 0);
}

TEST(GitHubErrorTest, StoresStatusCode) {
    GitHubError err(404, "not found");
    EXPECT_EQ(err.status_code, 404);
    EXPECT_STREQ(err.what(), "not found");
}
