#include <gtest/gtest.h>
#include <json/value.h>
#include <json/reader.h>
#include "pagination.hpp"
#include "cursor.hpp"

// ---- paged_response_json ----

TEST(PagedResponse, FirstPageHasNoNext)
{
    PageParams p{1, 10};
    Json::Value data(Json::arrayValue);
    auto j = paged_response_json(data, 10, p);
    EXPECT_FALSE(j["has_next"].asBool());
    EXPECT_EQ(j["total"].asInt(), 10);
}

TEST(PagedResponse, FirstPageHasNextWhenMoreExist)
{
    PageParams p{1, 10};
    Json::Value data(Json::arrayValue);
    auto j = paged_response_json(data, 25, p);
    EXPECT_TRUE(j["has_next"].asBool());
    EXPECT_EQ(j["page"].asInt(), 1);
    EXPECT_EQ(j["per_page"].asInt(), 10);
}

TEST(PagedResponse, LastPageHasNoNext)
{
    PageParams p{3, 10};
    Json::Value data(Json::arrayValue);
    auto j = paged_response_json(data, 25, p);
    EXPECT_FALSE(j["has_next"].asBool());
}

TEST(PagedResponse, HasDataField)
{
    PageParams p{1, 5};
    Json::Value data(Json::arrayValue);
    data.append(42);
    auto j = paged_response_json(data, 1, p);
    EXPECT_TRUE(j["data"].isArray());
    EXPECT_EQ(j["data"].size(), 1u);
}

// ---- link_header ----

TEST(LinkHeader, ContainsFirstAndLast)
{
    PageParams p{1, 10};
    auto lh = link_header("/todos", p, 50);
    EXPECT_NE(lh.find("rel=\"first\""), std::string::npos);
    EXPECT_NE(lh.find("rel=\"last\""), std::string::npos);
}

TEST(LinkHeader, FirstPageHasNext)
{
    PageParams p{1, 10};
    auto lh = link_header("/todos", p, 50);
    EXPECT_NE(lh.find("rel=\"next\""), std::string::npos);
    EXPECT_EQ(lh.find("rel=\"prev\""), std::string::npos);
}

TEST(LinkHeader, MiddlePageHasBothPrevAndNext)
{
    PageParams p{3, 10};
    auto lh = link_header("/todos", p, 50);
    EXPECT_NE(lh.find("rel=\"next\""), std::string::npos);
    EXPECT_NE(lh.find("rel=\"prev\""), std::string::npos);
}

TEST(LinkHeader, LastPageHasPrevNoNext)
{
    PageParams p{5, 10};
    auto lh = link_header("/todos", p, 50);
    EXPECT_NE(lh.find("rel=\"prev\""), std::string::npos);
    EXPECT_EQ(lh.find("rel=\"next\""), std::string::npos);
}

TEST(LinkHeader, ContainsBaseUrl)
{
    PageParams p{1, 20};
    auto lh = link_header("/api/v1/items", p, 100);
    EXPECT_NE(lh.find("/api/v1/items"), std::string::npos);
}

TEST(LinkHeader, PerPageEmbeddedInUrl)
{
    PageParams p{2, 15};
    auto lh = link_header("/todos", p, 45);
    EXPECT_NE(lh.find("per_page=15"), std::string::npos);
}

// ---- cursor encode / decode ----

TEST(Cursor, RoundTrip)
{
    for (int id : {1, 42, 1000, 99999}) {
        auto token = encode_cursor(id);
        auto decoded = decode_cursor(token);
        ASSERT_TRUE(decoded.has_value()) << "id=" << id;
        EXPECT_EQ(*decoded, id) << "id=" << id;
    }
}

TEST(Cursor, EncodedIsNonEmpty)
{
    EXPECT_FALSE(encode_cursor(1).empty());
}

TEST(Cursor, InvalidTokenReturnsNullopt)
{
    EXPECT_FALSE(decode_cursor("!!!invalid!!!").has_value());
}

TEST(Cursor, ShortTokenReturnsNullopt)
{
    EXPECT_FALSE(decode_cursor("AA").has_value());
}

TEST(Cursor, DifferentIdsProduceDifferentTokens)
{
    EXPECT_NE(encode_cursor(1), encode_cursor(2));
}
