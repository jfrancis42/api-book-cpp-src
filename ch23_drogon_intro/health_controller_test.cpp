#include <gtest/gtest.h>
#include <json/value.h>
#include <json/reader.h>
#include "health_controller.hpp"

TEST(HealthController, ReturnsOkStatus)
{
    auto resp = make_health_response();
    ASSERT_NE(resp, nullptr);
    EXPECT_EQ(resp->statusCode(), drogon::k200OK);

    // Parse the body as JSON and verify "status" == "ok"
    std::string body(resp->body());
    Json::Value root;
    Json::Reader reader;
    ASSERT_TRUE(reader.parse(body, root));
    EXPECT_EQ(root["status"].asString(), "ok");
}

TEST(HealthController, ContentTypeIsJson)
{
    auto resp = make_health_response();
    std::string ct = resp->contentTypeString();
    // Content-Type should contain "application/json"
    EXPECT_NE(ct.find("application/json"), std::string::npos);
}

TEST(HealthController, BodyIsNotEmpty)
{
    auto resp = make_health_response();
    EXPECT_FALSE(resp->body().empty());
}
