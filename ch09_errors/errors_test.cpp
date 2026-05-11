#include "github.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// GitHubErrorBody parsing
// ---------------------------------------------------------------------------

TEST(ErrorBodyParsing, SimpleMessage) {
    const std::string body = R"({"message": "Not Found"})";
    auto result = GitHubErrorBody::parse(body);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->message, "Not Found");
    EXPECT_TRUE(result->errors.empty());
}

TEST(ErrorBodyParsing, WithFieldErrors) {
    const std::string body = R"({
        "message": "Validation Failed",
        "errors": [
            {"resource": "Issue", "field": "title", "code": "missing_field"},
            {"resource": "Issue", "field": "body", "code": "too_long"}
        ]
    })";
    auto result = GitHubErrorBody::parse(body);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->message, "Validation Failed");
    ASSERT_EQ(result->errors.size(), 2u);
    EXPECT_EQ(result->errors[0].resource, "Issue");
    EXPECT_EQ(result->errors[0].field,    "title");
    EXPECT_EQ(result->errors[0].code,     "missing_field");
    EXPECT_EQ(result->errors[1].field,    "body");
    EXPECT_EQ(result->errors[1].code,     "too_long");
}

TEST(ErrorBodyParsing, InvalidJsonReturnsNullopt) {
    auto result = GitHubErrorBody::parse("not json at all");
    EXPECT_FALSE(result.has_value());
}

TEST(ErrorBodyParsing, EmptyBodyReturnsNullopt) {
    auto result = GitHubErrorBody::parse("");
    EXPECT_FALSE(result.has_value());
}

TEST(ErrorBodyParsing, JsonWithoutMessageReturnsNullopt) {
    auto result = GitHubErrorBody::parse(R"({"foo": "bar"})");
    EXPECT_FALSE(result.has_value());
}

TEST(ErrorBodyParsing, EmptyErrorsArray) {
    const std::string body = R"({"message": "Bad Request", "errors": []})";
    auto result = GitHubErrorBody::parse(body);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->message, "Bad Request");
    EXPECT_TRUE(result->errors.empty());
}

// ---------------------------------------------------------------------------
// throw_github_error factory — tested via throw/catch to preserve vtable
// ---------------------------------------------------------------------------

// Helper: call throw_github_error, catch as a specific type
template<typename Caught>
bool throws_as(int code, const std::string& body,
               std::optional<int> retry_after = std::nullopt) {
    try {
        throw_github_error(code, body, retry_after);
    } catch (const Caught&) {
        return true;
    } catch (...) {
        return false;
    }
}

TEST(ThrowGitHubError, Returns401AsUnauthorized) {
    EXPECT_TRUE(throws_as<UnauthorizedError>(401, R"({"message":"Bad credentials"})"));
    EXPECT_FALSE(throws_as<NotFoundError>(401, R"({"message":"Bad credentials"})"));
}

TEST(ThrowGitHubError, Returns404AsNotFound) {
    EXPECT_TRUE(throws_as<NotFoundError>(404, R"({"message":"Not Found"})"));
}

TEST(ThrowGitHubError, Returns429AsRateLimit) {
    EXPECT_TRUE(throws_as<RateLimitError>(429, R"({"message":"rate limit exceeded"})", 60));
}

TEST(ThrowGitHubError, RateLimitCarriesRetryAfter) {
    try {
        throw_github_error(429, R"({"message":"rate limit"})", 60);
    } catch (const RateLimitError& e) {
        ASSERT_TRUE(e.retry_after.has_value());
        EXPECT_EQ(*e.retry_after, 60);
        return;
    }
    FAIL() << "Expected RateLimitError";
}

TEST(ThrowGitHubError, Returns429WithoutRetryAfter) {
    try {
        throw_github_error(429, R"({"message":"rate limit exceeded"})");
    } catch (const RateLimitError& e) {
        EXPECT_FALSE(e.retry_after.has_value());
        return;
    }
    FAIL();
}

TEST(ThrowGitHubError, Returns500AsServerError) {
    EXPECT_TRUE(throws_as<ServerError>(500, R"({"message":"Internal Server Error"})"));
}

TEST(ThrowGitHubError, Returns503AsServerError) {
    EXPECT_TRUE(throws_as<ServerError>(503, R"({"message":"Service Unavailable"})"));
}

TEST(ThrowGitHubError, Returns422AsBaseGitHubError) {
    // 422 falls through to base GitHubError, not caught as more specific types
    EXPECT_FALSE(throws_as<NotFoundError>(422, R"({"message":"Unprocessable Entity"})"));
    EXPECT_FALSE(throws_as<UnauthorizedError>(422, R"({"message":"Unprocessable Entity"})"));
    EXPECT_FALSE(throws_as<ServerError>(422, R"({"message":"Unprocessable Entity"})"));
    EXPECT_TRUE(throws_as<GitHubError>(422, R"({"message":"Unprocessable Entity"})"));
}

TEST(ThrowGitHubError, FallbackMessageWhenBodyIsNotJson) {
    try {
        throw_github_error(503, "Service Unavailable");
    } catch (const GitHubError& e) {
        EXPECT_FALSE(std::string(e.what()).empty());
        return;
    }
    FAIL();
}

// ---------------------------------------------------------------------------
// Exception hierarchy — catch correctness
// ---------------------------------------------------------------------------

TEST(ExceptionHierarchy, NotFoundIsCatchableAsGitHubError) {
    bool caught = false;
    try {
        throw NotFoundError("not found");
    } catch (const GitHubError& e) {
        caught = true;
        EXPECT_EQ(e.status_code, 404);
    }
    EXPECT_TRUE(caught);
}

TEST(ExceptionHierarchy, RateLimitIsCatchableAsGitHubError) {
    bool caught = false;
    try {
        throw RateLimitError("rate limit", 30);
    } catch (const GitHubError& e) {
        caught = true;
        EXPECT_EQ(e.status_code, 429);
    }
    EXPECT_TRUE(caught);
}

TEST(ExceptionHierarchy, ServerErrorIsCatchableAsGitHubError) {
    bool caught = false;
    try {
        throw ServerError(502, "Bad Gateway");
    } catch (const GitHubError& e) {
        caught = true;
        EXPECT_EQ(e.status_code, 502);
    }
    EXPECT_TRUE(caught);
}

TEST(ExceptionHierarchy, AllAreCatchableAsStdRuntimeError) {
    auto check = [](auto ex) {
        bool caught = false;
        try {
            throw ex;
        } catch (const std::runtime_error&) {
            caught = true;
        }
        EXPECT_TRUE(caught);
    };
    check(GitHubError(400, "bad request"));
    check(NotFoundError("not found"));
    check(UnauthorizedError("unauth"));
    check(RateLimitError("rate limit"));
    check(ServerError(500, "server error"));
}

// ---------------------------------------------------------------------------
// Issue::from_json
// ---------------------------------------------------------------------------

TEST(IssueParsing, BasicIssue) {
    json j = {{"number", 1}, {"title", "T"}, {"state", "open"}};
    const auto iss = Issue::from_json(j);
    EXPECT_EQ(iss.number, 1);
    EXPECT_EQ(iss.title,  "T");
    EXPECT_EQ(iss.state,  "open");
}

// ---------------------------------------------------------------------------
// ApiError (std::expected pattern)
// ---------------------------------------------------------------------------

TEST(ApiError, FromGitHubError) {
    GitHubError ex(422, "Validation failed");
    auto ae = ApiError::from_exception(ex);
    EXPECT_EQ(ae.status_code, 422);
    EXPECT_EQ(ae.message, "Validation failed");
    EXPECT_FALSE(ae.retry_after.has_value());
}

TEST(ApiError, FromRateLimitErrorCarriesRetryAfter) {
    RateLimitError ex("rate limit", 120);
    auto ae = ApiError::from_exception(ex);
    EXPECT_EQ(ae.status_code, 429);
    ASSERT_TRUE(ae.retry_after.has_value());
    EXPECT_EQ(*ae.retry_after, 120);
}

// ---------------------------------------------------------------------------
// Expected<T,E> usage pattern (our C++20 implementation)
// ---------------------------------------------------------------------------

TEST(ExpectedType, ValuePath) {
    Expected<int, std::string> result = 42;
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 42);
}

TEST(ExpectedType, ErrorPath) {
    Expected<int, std::string> result = Unexpected<std::string>{"oops"};
    EXPECT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), "oops");
}

TEST(ExpectedType, ValueOrFallback) {
    Expected<int, std::string> ok    = 7;
    Expected<int, std::string> error = Unexpected<std::string>{"err"};
    EXPECT_EQ(ok.value_or(-1),    7);
    EXPECT_EQ(error.value_or(-1), -1);
}

TEST(ExpectedType, AndThen) {
    // Monadic chaining: value propagates, error short-circuits
    Expected<int, std::string> ok    = 10;
    Expected<int, std::string> error = Unexpected<std::string>{"fail"};

    auto doubled = ok.and_then([](int v) -> Expected<int, std::string> {
        return v * 2;
    });
    ASSERT_TRUE(doubled.has_value());
    EXPECT_EQ(*doubled, 20);

    auto skipped = error.and_then([](int v) -> Expected<int, std::string> {
        return v * 2;
    });
    EXPECT_FALSE(skipped.has_value());
    EXPECT_EQ(skipped.error(), "fail");
}
