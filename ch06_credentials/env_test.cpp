#include "env.hpp"
#include <gtest/gtest.h>
#include <cstdlib>
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

// Helper: write a temp .env file, return its path
static std::string write_env_file(const std::string& content) {
    auto tmp = fs::temp_directory_path() / "test_dotenv.env";
    std::ofstream f(tmp);
    f << content;
    return tmp.string();
}

TEST(LoadDotenv, BasicKeyValue) {
    auto path = write_env_file("TEST_KEY_BASIC=hello\n");
    unsetenv("TEST_KEY_BASIC");
    load_dotenv(path);
    EXPECT_STREQ(std::getenv("TEST_KEY_BASIC"), "hello");
    unsetenv("TEST_KEY_BASIC");
}

TEST(LoadDotenv, DoubleQuotedValue) {
    auto path = write_env_file("TEST_QUOTED=\"hello world\"\n");
    unsetenv("TEST_QUOTED");
    load_dotenv(path);
    EXPECT_STREQ(std::getenv("TEST_QUOTED"), "hello world");
    unsetenv("TEST_QUOTED");
}

TEST(LoadDotenv, SingleQuotedValue) {
    auto path = write_env_file("TEST_SQ='foo bar'\n");
    unsetenv("TEST_SQ");
    load_dotenv(path);
    EXPECT_STREQ(std::getenv("TEST_SQ"), "foo bar");
    unsetenv("TEST_SQ");
}

TEST(LoadDotenv, SkipsComments) {
    auto path = write_env_file("# this is a comment\nTEST_NC=value\n");
    unsetenv("TEST_NC");
    load_dotenv(path);
    EXPECT_STREQ(std::getenv("TEST_NC"), "value");
    unsetenv("TEST_NC");
}

TEST(LoadDotenv, SkipsEmptyLines) {
    auto path = write_env_file("\n\nTEST_EMPTY_LINE=yes\n\n");
    unsetenv("TEST_EMPTY_LINE");
    load_dotenv(path);
    EXPECT_STREQ(std::getenv("TEST_EMPTY_LINE"), "yes");
    unsetenv("TEST_EMPTY_LINE");
}

TEST(LoadDotenv, DoesNotOverwriteExisting) {
    auto path = write_env_file("TEST_NOOVER=from_file\n");
    setenv("TEST_NOOVER", "from_env", 1);
    load_dotenv(path);
    EXPECT_STREQ(std::getenv("TEST_NOOVER"), "from_env");
    unsetenv("TEST_NOOVER");
}

TEST(LoadDotenv, MissingFileIsNoop) {
    EXPECT_NO_THROW(load_dotenv("/nonexistent/path/.env"));
}

TEST(RequireEnv, PresentVariable) {
    setenv("TEST_PRESENT", "myvalue", 1);
    EXPECT_EQ(require_env("TEST_PRESENT"), "myvalue");
    unsetenv("TEST_PRESENT");
}

TEST(RequireEnv, MissingVariableThrows) {
    unsetenv("TEST_MISSING_REQ");
    EXPECT_THROW(require_env("TEST_MISSING_REQ"), std::runtime_error);
}

TEST(RequireEnv, DefaultReturnsDefault) {
    unsetenv("TEST_DEFAULT_VAR");
    EXPECT_EQ(require_env("TEST_DEFAULT_VAR", "fallback"), "fallback");
}

TEST(RequireEnv, DefaultReturnsPresentValue) {
    setenv("TEST_DEFAULT_PRESENT", "real", 1);
    EXPECT_EQ(require_env("TEST_DEFAULT_PRESENT", "fallback"), "real");
    unsetenv("TEST_DEFAULT_PRESENT");
}

TEST(GetEnv, PresentVariable) {
    setenv("TEST_GET_PRESENT", "hello", 1);
    auto val = get_env("TEST_GET_PRESENT");
    ASSERT_TRUE(val.has_value());
    EXPECT_EQ(*val, "hello");
    unsetenv("TEST_GET_PRESENT");
}

TEST(GetEnv, MissingVariableIsNullopt) {
    unsetenv("TEST_GET_MISSING");
    EXPECT_FALSE(get_env("TEST_GET_MISSING").has_value());
}
