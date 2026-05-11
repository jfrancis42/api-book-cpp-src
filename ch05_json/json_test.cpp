#include "github.hpp"
#include <gtest/gtest.h>

// ---- User ----

TEST(UserFromJson, AllFields) {
    auto j = nlohmann::json::parse(R"({
        "login": "torvalds",
        "name": "Linus Torvalds",
        "bio": "Linux kernel creator",
        "public_repos": 10,
        "followers": 245000,
        "following": 0
    })");
    auto u = User::from_json(j);
    EXPECT_EQ(u.login, "torvalds");
    EXPECT_EQ(u.name, "Linus Torvalds");
    ASSERT_TRUE(u.bio.has_value());
    EXPECT_EQ(u.bio.value(), "Linux kernel creator");
    EXPECT_EQ(u.public_repos, 10);
    EXPECT_EQ(u.followers, 245000);
    EXPECT_EQ(u.following, 0);
}

TEST(UserFromJson, NullBioIsNullopt) {
    auto j = nlohmann::json::parse(R"({"login":"x","bio":null})");
    auto u = User::from_json(j);
    EXPECT_FALSE(u.bio.has_value());
}

TEST(UserFromJson, MissingBioIsNullopt) {
    auto j = nlohmann::json::parse(R"({"login":"x"})");
    auto u = User::from_json(j);
    EXPECT_FALSE(u.bio.has_value());
}

TEST(UserRoundTrip, ToJsonAndBack) {
    User original;
    original.login        = "jsmith";
    original.name         = "John Smith";
    original.bio          = "C++ developer";
    original.public_repos = 42;
    original.followers    = 100;
    original.following    = 50;

    auto j = original.to_json();
    EXPECT_EQ(j["login"], "jsmith");
    EXPECT_EQ(j["name"], "John Smith");
    EXPECT_EQ(j["public_repos"], 42);
}

// ---- Label ----

TEST(LabelFromJson, Basic) {
    auto j = nlohmann::json::parse(R"({"name":"bug","color":"d73a4a"})");
    auto l = Label::from_json(j);
    EXPECT_EQ(l.name, "bug");
    EXPECT_EQ(l.color, "d73a4a");
}

// ---- Issue ----

TEST(IssueFromJson, WithLabels) {
    auto j = nlohmann::json::parse(R"({
        "number": 42,
        "title": "Fix the thing",
        "state": "open",
        "body": "Description here",
        "labels": [
            {"name": "bug", "color": "d73a4a"},
            {"name": "help wanted", "color": "008672"}
        ]
    })");
    auto i = Issue::from_json(j);
    EXPECT_EQ(i.number, 42);
    EXPECT_EQ(i.title, "Fix the thing");
    EXPECT_EQ(i.state, "open");
    ASSERT_TRUE(i.body.has_value());
    EXPECT_EQ(i.body.value(), "Description here");
    ASSERT_EQ(i.labels.size(), 2u);
    EXPECT_EQ(i.labels[0].name, "bug");
    EXPECT_EQ(i.labels[1].name, "help wanted");
}

TEST(IssueFromJson, NoLabels) {
    auto j = nlohmann::json::parse(R"({
        "number": 1, "title": "T", "state": "closed", "body": null, "labels": []
    })");
    auto i = Issue::from_json(j);
    EXPECT_TRUE(i.labels.empty());
    EXPECT_FALSE(i.body.has_value());
}

// ---- Repo ----

TEST(RepoFromJson, AllFields) {
    auto j = nlohmann::json::parse(R"({
        "full_name": "torvalds/linux",
        "description": "Linux kernel source tree",
        "language": "C",
        "stargazers_count": 170000,
        "forks_count": 50000,
        "private": false
    })");
    auto r = Repo::from_json(j);
    EXPECT_EQ(r.full_name, "torvalds/linux");
    ASSERT_TRUE(r.description.has_value());
    EXPECT_EQ(r.description.value(), "Linux kernel source tree");
    ASSERT_TRUE(r.language.has_value());
    EXPECT_EQ(r.language.value(), "C");
    EXPECT_EQ(r.stargazers_count, 170000);
    EXPECT_FALSE(r.is_private);
}

TEST(RepoFromJson, NullLanguage) {
    auto j = nlohmann::json::parse(R"({
        "full_name": "x/y", "language": null, "description": null
    })");
    auto r = Repo::from_json(j);
    EXPECT_FALSE(r.language.has_value());
    EXPECT_FALSE(r.description.has_value());
}

TEST(RepoRoundTrip, ToJson) {
    Repo r;
    r.full_name        = "owner/name";
    r.description      = "A repo";
    r.stargazers_count = 99;
    auto j = r.to_json();
    EXPECT_EQ(j["full_name"], "owner/name");
    EXPECT_EQ(j["stargazers_count"], 99);
}

// ---- JSON construction ----

TEST(JsonConstruct, BuildObject) {
    nlohmann::json j;
    j["title"] = "New issue";
    j["body"]  = "Details here";
    j["labels"] = nlohmann::json::array({"bug", "enhancement"});

    EXPECT_EQ(j["title"], "New issue");
    EXPECT_EQ(j["labels"].size(), 2u);
    EXPECT_EQ(j.dump(), R"({"body":"Details here","labels":["bug","enhancement"],"title":"New issue"})");
}

TEST(JsonConstruct, ParseAndModify) {
    auto j = nlohmann::json::parse(R"({"count": 0})");
    j["count"] = j["count"].get<int>() + 1;
    EXPECT_EQ(j["count"], 1);
}
