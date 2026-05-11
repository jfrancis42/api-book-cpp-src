#include <gtest/gtest.h>
#include <json/reader.h>
#include "response_helpers.hpp"

TEST(ResponseHelpers, TodoToJson)
{
    Todo t{1, "buy milk", false};
    auto j = todo_to_json(t);
    EXPECT_EQ(j["id"].asInt(), 1);
    EXPECT_EQ(j["text"].asString(), "buy milk");
    EXPECT_FALSE(j["done"].asBool());
}

TEST(ResponseHelpers, TodosToJsonArray)
{
    std::vector<Todo> todos = {{1,"a",false},{2,"b",true}};
    auto arr = todos_to_json(todos);
    EXPECT_TRUE(arr.isArray());
    EXPECT_EQ(arr.size(), 2u);
    EXPECT_EQ(arr[1]["text"].asString(), "b");
    EXPECT_TRUE(arr[1]["done"].asBool());
}

TEST(ResponseHelpers, NotFoundResponseIs404)
{
    auto resp = not_found_response("not found");
    EXPECT_EQ(resp->statusCode(), drogon::k404NotFound);

    Json::Value root;
    Json::Reader r;
    ASSERT_TRUE(r.parse(std::string(resp->body()), root));
    EXPECT_FALSE(root["error"].asString().empty());
}

TEST(ResponseHelpers, BadRequestResponseIs400)
{
    auto resp = bad_request_response("bad input");
    EXPECT_EQ(resp->statusCode(), drogon::k400BadRequest);

    Json::Value root;
    Json::Reader r;
    ASSERT_TRUE(r.parse(std::string(resp->body()), root));
    EXPECT_EQ(root["error"].asString(), "bad input");
}
