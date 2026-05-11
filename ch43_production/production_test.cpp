#include "security_headers_filter.hpp"
#include "migration_runner.hpp"
#include <gtest/gtest.h>
#include <drogon/HttpResponse.h>
#include <filesystem>
#include <fstream>
#include <cstdlib>

// Free function declaration
void add_security_headers(const drogon::HttpResponsePtr &resp);

// ---- SecurityHeaders: verify all required headers -----------------------

TEST(SecurityHeaders, AllHeadersPresent) {
    auto resp = drogon::HttpResponse::newHttpResponse();
    add_security_headers(resp);

    // Drogon doesn't expose a direct header map for testing easily,
    // so we check the headers exist by inspecting the response string.
    // We use the headers we set and verify via getHeader().
    EXPECT_EQ(resp->getHeader("X-Content-Type-Options"),    "nosniff");
    EXPECT_EQ(resp->getHeader("X-Frame-Options"),           "DENY");
    EXPECT_FALSE(resp->getHeader("Strict-Transport-Security").empty());
    EXPECT_FALSE(resp->getHeader("Content-Security-Policy").empty());
    EXPECT_FALSE(resp->getHeader("X-XSS-Protection").empty());
    EXPECT_FALSE(resp->getHeader("Referrer-Policy").empty());
}

TEST(SecurityHeaders, HstsMaxAge) {
    auto resp = drogon::HttpResponse::newHttpResponse();
    add_security_headers(resp);
    auto hsts = resp->getHeader("Strict-Transport-Security");
    EXPECT_NE(hsts.find("max-age="), std::string::npos);
    EXPECT_NE(hsts.find("includeSubDomains"), std::string::npos);
}

TEST(SecurityHeaders, CspDefaultSrc) {
    auto resp = drogon::HttpResponse::newHttpResponse();
    add_security_headers(resp);
    auto csp = resp->getHeader("Content-Security-Policy");
    EXPECT_NE(csp.find("default-src"), std::string::npos);
}

// ---- Migration ordering logic ------------------------------------------

TEST(MigrationRunner, SortOrder) {
    std::vector<std::string> files = {
        "003_add_index.sql",
        "001_create_users.sql",
        "002_create_posts.sql",
    };
    std::sort(files.begin(), files.end());
    EXPECT_EQ(files[0], "001_create_users.sql");
    EXPECT_EQ(files[1], "002_create_posts.sql");
    EXPECT_EQ(files[2], "003_add_index.sql");
}

TEST(MigrationRunner, VersionExtraction) {
    EXPECT_EQ(migration_version("001_create_users.sql"), "001");
    EXPECT_EQ(migration_version("042_fix_index.sql"),    "042");
    EXPECT_EQ(migration_version("no_version.sql"),        "");
}

TEST(MigrationRunner, PendingMigrations) {
    std::vector<std::string> all = {
        "001_create_users.sql",
        "002_create_posts.sql",
        "003_add_index.sql",
    };
    std::vector<std::string> done = {"001_create_users.sql"};
    auto pending = pending_migrations(all, done);
    ASSERT_EQ(pending.size(), 2u);
    EXPECT_EQ(pending[0], "002_create_posts.sql");
    EXPECT_EQ(pending[1], "003_add_index.sql");
}

TEST(MigrationRunner, NoPendingWhenAllDone) {
    std::vector<std::string> all  = {"001.sql", "002.sql"};
    std::vector<std::string> done = {"001.sql", "002.sql"};
    EXPECT_TRUE(pending_migrations(all, done).empty());
}

// ---- Startup check validation ------------------------------------------

TEST(StartupCheck, MissingEnvVar) {
    // Unset the var if it exists
    unsetenv("TEST_REQUIRED_VAR_NOTSET");
    auto checks = check_env_vars({"TEST_REQUIRED_VAR_NOTSET"});
    ASSERT_EQ(checks.size(), 1u);
    EXPECT_FALSE(checks[0].found);
    EXPECT_FALSE(all_env_vars_present(checks));
}

TEST(StartupCheck, PresentEnvVar) {
    setenv("TEST_REQUIRED_VAR_SET", "hello", 1);
    auto checks = check_env_vars({"TEST_REQUIRED_VAR_SET"});
    ASSERT_EQ(checks.size(), 1u);
    EXPECT_TRUE(checks[0].found);
    EXPECT_EQ(checks[0].value, "hello");
    EXPECT_TRUE(all_env_vars_present(checks));
    unsetenv("TEST_REQUIRED_VAR_SET");
}

TEST(StartupCheck, MixedVars) {
    setenv("VAR_PRESENT", "yes", 1);
    unsetenv("VAR_ABSENT");
    auto checks = check_env_vars({"VAR_PRESENT", "VAR_ABSENT"});
    ASSERT_EQ(checks.size(), 2u);
    EXPECT_TRUE(checks[0].found);
    EXPECT_FALSE(checks[1].found);
    EXPECT_FALSE(all_env_vars_present(checks));
    unsetenv("VAR_PRESENT");
}
