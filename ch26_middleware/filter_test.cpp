#include <gtest/gtest.h>
#include "filter_testable.hpp"

// ---- is_valid_bearer ----

TEST(AuthFilter, MissingHeaderRejected)
{
    EXPECT_FALSE(is_valid_bearer(""));
}

TEST(AuthFilter, BearerPrefixOnlyRejected)
{
    EXPECT_FALSE(is_valid_bearer("Bearer "));
}

TEST(AuthFilter, ValidBearerAccepted)
{
    EXPECT_TRUE(is_valid_bearer("Bearer abc123"));
}

TEST(AuthFilter, WrongSchemeRejected)
{
    EXPECT_FALSE(is_valid_bearer("Basic dXNlcjpwYXNz"));
}

TEST(AuthFilter, LongTokenAccepted)
{
    EXPECT_TRUE(is_valid_bearer("Bearer eyJhbGciOiJIUzI1NiJ9.payload.sig"));
}

// ---- cors_origin ----

TEST(CorsFilter, EmptyOriginReturnsWildcard)
{
    EXPECT_EQ(cors_origin(""), "*");
}

TEST(CorsFilter, SpecificOriginEchoed)
{
    EXPECT_EQ(cors_origin("https://example.com"), "https://example.com");
}

// ---- logging record ----

TEST(LoggingFilter, RecordStoresMethodAndPath)
{
    record_log("GET", "/health");
    EXPECT_EQ(last_log.method, "GET");
    EXPECT_EQ(last_log.path, "/health");
}

TEST(LoggingFilter, RecordOverwritesPreviousEntry)
{
    record_log("POST", "/todos");
    record_log("DELETE", "/todos/1");
    EXPECT_EQ(last_log.method, "DELETE");
    EXPECT_EQ(last_log.path, "/todos/1");
}
