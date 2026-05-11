#include <gtest/gtest.h>
#include <json/reader.h>
#include "trace_id.hpp"
#include "app_error.hpp"

// ---- trace_id ----

TEST(TraceId, IsThirtyTwoChars)
{
    auto id = generate_trace_id();
    EXPECT_EQ(id.size(), 32u);
}

TEST(TraceId, IsLowercaseHex)
{
    auto id = generate_trace_id();
    EXPECT_TRUE(is_valid_trace_id(id));
}

TEST(TraceId, IsUnique)
{
    auto id1 = generate_trace_id();
    auto id2 = generate_trace_id();
    EXPECT_NE(id1, id2);
}

TEST(TraceId, ValidatorAcceptsValidId)
{
    EXPECT_TRUE(is_valid_trace_id("a1b2c3d4e5f6a1b2c3d4e5f6a1b2c3d4"));
}

TEST(TraceId, ValidatorRejectsUppercase)
{
    EXPECT_FALSE(is_valid_trace_id("A1B2C3D4E5F6A1B2C3D4E5F6A1B2C3D4"));
}

TEST(TraceId, ValidatorRejectsShortString)
{
    EXPECT_FALSE(is_valid_trace_id("abc123"));
}

// ---- AppError -> HTTP status ----

TEST(AppError, NotFoundMapsTo404)
{
    NotFoundError e("item missing");
    EXPECT_EQ(e.http_status(), 404);
}

TEST(AppError, ValidationErrorMapsTo422)
{
    ValidationError2 e("bad input");
    EXPECT_EQ(e.http_status(), 422);
}

TEST(AppError, ConflictErrorMapsTo409)
{
    ConflictError e("duplicate key");
    EXPECT_EQ(e.http_status(), 409);
}

TEST(AppError, InternalErrorMapsTo500)
{
    InternalError e("oops");
    EXPECT_EQ(e.http_status(), 500);
}

// ---- Error body serialisation ----

static Json::Value parse_error_body(const drogon::HttpResponsePtr &resp)
{
    Json::Value root;
    Json::Reader r;
    r.parse(std::string(resp->body()), root);
    return root;
}

TEST(AppError, BodyHasErrorObject)
{
    NotFoundError e("missing");
    auto resp = e.to_response("deadbeefdeadbeefdeadbeefdeadbeef");
    auto j = parse_error_body(resp);
    EXPECT_TRUE(j.isMember("error"));
    EXPECT_EQ(j["error"]["code"].asString(), "NOT_FOUND");
    EXPECT_EQ(j["error"]["message"].asString(), "missing");
    EXPECT_EQ(j["error"]["trace_id"].asString(),
              "deadbeefdeadbeefdeadbeefdeadbeef");
}

TEST(AppError, ResponseStatusMatchesError)
{
    ConflictError e("duplicate");
    auto resp = e.to_response("00000000000000000000000000000000");
    EXPECT_EQ(resp->statusCode(), drogon::k409Conflict);
}

TEST(AppError, InternalErrorResponse500)
{
    InternalError e("crash");
    auto resp = e.to_response("ffffffffffffffffffffffffffffffff");
    EXPECT_EQ(resp->statusCode(), drogon::k500InternalServerError);
}
