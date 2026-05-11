#include <gtest/gtest.h>
#include "path_utils.hpp"

TEST(SplitPath, EmptyPath)
{
    EXPECT_TRUE(split_path("").empty());
    EXPECT_TRUE(split_path("/").empty());
}

TEST(SplitPath, SimpleSegments)
{
    auto segs = split_path("/api/v1/users");
    ASSERT_EQ(segs.size(), 3u);
    EXPECT_EQ(segs[0], "api");
    EXPECT_EQ(segs[1], "v1");
    EXPECT_EQ(segs[2], "users");
}

TEST(MatchPath, ExactMatch)
{
    auto result = match_path("/health", "/health");
    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->empty());
}

TEST(MatchPath, SingleParam)
{
    auto result = match_path("/todos/{id}", "/todos/42");
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ((*result)["id"], "42");
}

TEST(MatchPath, MultipleParams)
{
    auto result = match_path(
        "/api/v1/users/{username}/repos/{repo}",
        "/api/v1/users/torvalds/repos/linux");
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ((*result)["username"], "torvalds");
    EXPECT_EQ((*result)["repo"], "linux");
}

TEST(MatchPath, WrongSegmentCount)
{
    auto result = match_path("/todos/{id}", "/todos/1/extra");
    EXPECT_FALSE(result.has_value());
}

TEST(MatchPath, LiteralMismatch)
{
    auto result = match_path("/api/users/{id}", "/api/items/5");
    EXPECT_FALSE(result.has_value());
}

TEST(MatchPath, TrailingSlashInsignificant)
{
    auto result = match_path("/health", "/health");
    EXPECT_TRUE(result.has_value());
}
