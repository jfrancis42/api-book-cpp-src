#include "openapi_builder.hpp"
#include <gtest/gtest.h>

// Helper: build a simple spec
static Json::Value make_test_spec()
{
    OpenApiBuilder b("Test API", "2.0.0");
    b.add_schema("Item", generate_schema<TodoTag>());
    b.add_operation({
        .method   = "get",
        .path     = "/items",
        .summary  = "List items",
        .tag      = "items",
        .response_schema_ref = "#/components/schemas/Item",
    });
    b.add_operation({
        .method   = "post",
        .path     = "/items",
        .summary  = "Create item",
        .tag      = "items",
        .request_schema_ref  = "#/components/schemas/Item",
        .response_schema_ref = "#/components/schemas/Item",
        .response_code       = 201,
    });
    b.add_operation({
        .method   = "get",
        .path     = "/items/{id}",
        .summary  = "Get item",
        .tag      = "items",
        .params   = {"id"},
        .response_schema_ref = "#/components/schemas/Item",
    });
    return b.build();
}

// ---- Required top-level fields -----------------------------------------

TEST(OpenApi, HasOpenApiVersion) {
    auto spec = make_test_spec();
    ASSERT_TRUE(spec.isMember("openapi"));
    EXPECT_EQ(spec["openapi"].asString(), "3.1.0");
}

TEST(OpenApi, HasInfo) {
    auto spec = make_test_spec();
    ASSERT_TRUE(spec.isMember("info"));
    EXPECT_EQ(spec["info"]["title"].asString(), "Test API");
    EXPECT_EQ(spec["info"]["version"].asString(), "2.0.0");
}

TEST(OpenApi, HasPaths) {
    auto spec = make_test_spec();
    ASSERT_TRUE(spec.isMember("paths"));
    EXPECT_TRUE(spec["paths"].isMember("/items"));
    EXPECT_TRUE(spec["paths"].isMember("/items/{id}"));
}

TEST(OpenApi, HasComponents) {
    auto spec = make_test_spec();
    ASSERT_TRUE(spec.isMember("components"));
    ASSERT_TRUE(spec["components"].isMember("schemas"));
    EXPECT_TRUE(spec["components"]["schemas"].isMember("Item"));
}

// ---- Correct path structure --------------------------------------------

TEST(OpenApi, GetMethodPresent) {
    auto spec = make_test_spec();
    EXPECT_TRUE(spec["paths"]["/items"].isMember("get"));
    EXPECT_EQ(spec["paths"]["/items"]["get"]["summary"].asString(), "List items");
}

TEST(OpenApi, PostMethodPresent) {
    auto spec = make_test_spec();
    EXPECT_TRUE(spec["paths"]["/items"].isMember("post"));
}

TEST(OpenApi, PathParameterPresent) {
    auto spec = make_test_spec();
    const auto &params = spec["paths"]["/items/{id}"]["get"]["parameters"];
    ASSERT_TRUE(params.isArray());
    ASSERT_GT(params.size(), 0u);
    EXPECT_EQ(params[0]["name"].asString(), "id");
    EXPECT_EQ(params[0]["in"].asString(),   "path");
    EXPECT_TRUE(params[0]["required"].asBool());
}

TEST(OpenApi, ResponseCode) {
    auto spec = make_test_spec();
    EXPECT_TRUE(spec["paths"]["/items"]["post"]["responses"].isMember("201"));
}

// ---- Schema generation --------------------------------------------------

TEST(SchemaGeneration, TodoHasRequiredFields) {
    auto s = generate_schema<TodoTag>();
    ASSERT_TRUE(s.isMember("required"));
    bool has_id = false, has_title = false;
    for (const auto &r : s["required"]) {
        if (r.asString() == "id")    has_id    = true;
        if (r.asString() == "title") has_title = true;
    }
    EXPECT_TRUE(has_id);
    EXPECT_TRUE(has_title);
}

TEST(SchemaGeneration, TodoHasProperties) {
    auto s = generate_schema<TodoTag>();
    ASSERT_TRUE(s.isMember("properties"));
    EXPECT_TRUE(s["properties"].isMember("id"));
    EXPECT_TRUE(s["properties"].isMember("title"));
    EXPECT_TRUE(s["properties"].isMember("done"));
    EXPECT_EQ(s["properties"]["id"]["type"].asString(),    "integer");
    EXPECT_EQ(s["properties"]["title"]["type"].asString(), "string");
    EXPECT_EQ(s["properties"]["done"]["type"].asString(),  "boolean");
}

TEST(SchemaGeneration, UserSchema) {
    auto s = generate_schema<UserTag>();
    EXPECT_EQ(s["type"].asString(), "object");
    EXPECT_TRUE(s["properties"].isMember("username"));
}
