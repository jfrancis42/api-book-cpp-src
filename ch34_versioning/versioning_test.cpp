#include "version_router.hpp"
#include <gtest/gtest.h>

// ---- version_from_path --------------------------------------------------

TEST(VersionFromPath, ExtractsVersion) {
    EXPECT_EQ(version_from_path("/api/v1/users"), "v1");
    EXPECT_EQ(version_from_path("/api/v2/users"), "v2");
    EXPECT_EQ(version_from_path("/api/v10/things"), "v10");
}

TEST(VersionFromPath, AtEndOfPath) {
    EXPECT_EQ(version_from_path("/api/v3"), "v3");
}

TEST(VersionFromPath, NoVersion) {
    EXPECT_EQ(version_from_path("/api/users"), std::nullopt);
    EXPECT_EQ(version_from_path("/health"),    std::nullopt);
    EXPECT_EQ(version_from_path(""),           std::nullopt);
}

TEST(VersionFromPath, IgnoresNonVersionSegments) {
    // "value" contains "v" but "alue" is not digits
    EXPECT_EQ(version_from_path("/api/value/foo"), std::nullopt);
}

// ---- version_from_accept ------------------------------------------------

TEST(VersionFromAccept, ExtractsVersion) {
    EXPECT_EQ(version_from_accept("application/vnd.myapi.v2+json"), "v2");
    EXPECT_EQ(version_from_accept("application/vnd.myapi.v1+json"), "v1");
    EXPECT_EQ(version_from_accept("application/vnd.myapi.v10+json"), "v10");
}

TEST(VersionFromAccept, NoVersion) {
    EXPECT_EQ(version_from_accept("application/json"), std::nullopt);
    EXPECT_EQ(version_from_accept(""),                 std::nullopt);
}

TEST(VersionFromAccept, PlainAcceptHeader) {
    EXPECT_EQ(version_from_accept("application/vnd.example.v3"),  "v3");
}

// ---- deprecation_header -------------------------------------------------

TEST(DeprecationHeader, Format) {
    auto h = deprecation_header("2025-12-31");
    EXPECT_EQ(h, "true; sunset=2025-12-31");
}

// ---- routing logic (pure function tests) --------------------------------

TEST(VersionFromPath, V1RouteDetected) {
    auto v = version_from_path("/api/v1/users");
    ASSERT_TRUE(v.has_value());
    EXPECT_EQ(*v, "v1");
}

TEST(VersionFromPath, V2RouteDetected) {
    auto v = version_from_path("/api/v2/repos");
    ASSERT_TRUE(v.has_value());
    EXPECT_EQ(*v, "v2");
}
