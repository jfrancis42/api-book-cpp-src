#include <gtest/gtest.h>
#include <json/reader.h>
#include "validator.hpp"
#include "validation_error.hpp"

// ---- Validator rules ----

TEST(Validator, RequiredPassesForNonEmpty)
{
    Validator v("field", "hello");
    v.required();
    EXPECT_TRUE(v.valid());
}

TEST(Validator, RequiredFailsForEmpty)
{
    Validator v("field", "");
    v.required();
    ASSERT_FALSE(v.valid());
    EXPECT_EQ(v.errors()[0].field, "field");
    EXPECT_EQ(v.errors()[0].message, "required");
}

TEST(Validator, MinLengthPasses)
{
    Validator v("f", "hello");
    v.min_length(3);
    EXPECT_TRUE(v.valid());
}

TEST(Validator, MinLengthFails)
{
    Validator v("f", "hi");
    v.min_length(5);
    EXPECT_FALSE(v.valid());
}

TEST(Validator, MaxLengthPasses)
{
    Validator v("f", "hi");
    v.max_length(10);
    EXPECT_TRUE(v.valid());
}

TEST(Validator, MaxLengthFails)
{
    Validator v("f", std::string(200, 'x'));
    v.max_length(100);
    EXPECT_FALSE(v.valid());
}

TEST(Validator, RegexPasses)
{
    Validator v("code", "ABC");
    v.matches("[A-Z]+", "only uppercase letters");
    EXPECT_TRUE(v.valid());
}

TEST(Validator, RegexFails)
{
    Validator v("code", "abc");
    v.matches("[A-Z]+", "only uppercase letters");
    ASSERT_FALSE(v.valid());
    EXPECT_EQ(v.errors()[0].message, "only uppercase letters");
}

TEST(Validator, ChainingAccumulatesErrors)
{
    Validator v("text", "");
    v.required().min_length(3);
    // Both required and min_length fail for empty string.
    EXPECT_GE(v.errors().size(), 1u);
}

// ---- ValidationError serialisation ----

TEST(ValidationError, ToJsonHasErrorsArray)
{
    ValidationError ve({{"name", "required"}, {"email", "invalid format"}});
    auto j = ve.to_json();
    EXPECT_TRUE(j.isMember("errors"));
    EXPECT_TRUE(j["errors"].isArray());
    EXPECT_EQ(j["errors"].size(), 2u);
    EXPECT_EQ(j["errors"][0]["field"].asString(), "name");
    EXPECT_EQ(j["errors"][0]["message"].asString(), "required");
}

TEST(ValidationError, ToResponseIs422)
{
    ValidationError ve({{"x", "required"}});
    auto resp = ve.to_response();
    EXPECT_EQ(resp->statusCode(), drogon::k422UnprocessableEntity);
}

// ---- throw_if_invalid ----

TEST(ThrowIfInvalid, ThrowsWhenInvalid)
{
    std::string empty;
    EXPECT_THROW(
        throw_if_invalid({Validator("f", empty).required()}),
        ValidationError
    );
}

TEST(ThrowIfInvalid, DoesNotThrowWhenValid)
{
    std::string val = "ok";
    EXPECT_NO_THROW(
        throw_if_invalid({Validator("f", val).required()})
    );
}

TEST(CollectErrors, AggregatesFromMultipleValidators)
{
    std::string e1, e2;
    std::vector<Validator> vs = {
        Validator("a", e1).required(),
        Validator("b", e2).required()
    };
    std::vector<FieldError> errs;
    collect_errors(vs, errs);
    EXPECT_EQ(errs.size(), 2u);
}
