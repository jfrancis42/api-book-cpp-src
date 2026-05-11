#include <gtest/gtest.h>
#include <json/reader.h>
#include "crud_helpers.hpp"
#include "todo_store.hpp"

static Json::Value parse_body(const drogon::HttpResponsePtr &resp)
{
    Json::Value root;
    Json::Reader r;
    r.parse(std::string(resp->body()), root);
    return root;
}

// ---- POST / 201 Created ----

TEST(CrudHelpers, CreatedResponseIs201)
{
    Todo t{1, "buy milk", false};
    auto resp = created_response(t, "http://localhost:8080");
    EXPECT_EQ(resp->statusCode(), drogon::k201Created);
}

TEST(CrudHelpers, CreatedResponseHasLocationHeader)
{
    Todo t{7, "todo text", false};
    auto resp = created_response(t, "http://localhost:8080");
    std::string loc = resp->getHeader("Location");
    EXPECT_EQ(loc, "http://localhost:8080/todos/7");
}

TEST(CrudHelpers, CreatedResponseBodyContainsId)
{
    Todo t{3, "test", false};
    auto resp = created_response(t, "http://localhost:8080");
    auto body = parse_body(resp);
    EXPECT_EQ(body["id"].asInt(), 3);
}

// ---- PUT / 200 OK ----

TEST(CrudHelpers, OkResponseIs200)
{
    Todo t{1, "updated", true};
    auto resp = ok_response(t);
    EXPECT_EQ(resp->statusCode(), drogon::k200OK);
}

// ---- DELETE / 204 No Content ----

TEST(CrudHelpers, NoContentResponseIs204)
{
    auto resp = no_content_response();
    EXPECT_EQ(resp->statusCode(), drogon::k204NoContent);
}

TEST(CrudHelpers, NoContentResponseHasEmptyBody)
{
    auto resp = no_content_response();
    EXPECT_TRUE(resp->body().empty());
}

// ---- 404 Not Found ----

TEST(CrudHelpers, NotFoundResponseIs404)
{
    auto resp = not_found_response("missing");
    EXPECT_EQ(resp->statusCode(), drogon::k404NotFound);
    auto body = parse_body(resp);
    EXPECT_EQ(body["error"].asString(), "missing");
}

// ---- TodoStore PATCH semantics ----

TEST(TodoStore, PatchUpdatesOnlyText)
{
    TodoStore store;
    auto t = store.create("original");
    auto updated = store.patch(t.id, "changed", std::nullopt);
    ASSERT_TRUE(updated.has_value());
    EXPECT_EQ(updated->text, "changed");
    EXPECT_FALSE(updated->done);
}

TEST(TodoStore, PatchUpdatesOnlyDone)
{
    TodoStore store;
    auto t = store.create("task");
    auto updated = store.patch(t.id, std::nullopt, true);
    ASSERT_TRUE(updated.has_value());
    EXPECT_EQ(updated->text, "task");
    EXPECT_TRUE(updated->done);
}

TEST(TodoStore, ReplaceIsIdempotent)
{
    TodoStore store;
    auto t = store.create("task");
    auto r1 = store.replace(t.id, "new text", true);
    auto r2 = store.replace(t.id, "new text", true);
    ASSERT_TRUE(r1.has_value());
    ASSERT_TRUE(r2.has_value());
    EXPECT_EQ(r1->text, r2->text);
    EXPECT_EQ(r1->done, r2->done);
}

TEST(TodoStore, DeleteIsIdempotent)
{
    TodoStore store;
    auto t = store.create("task");
    EXPECT_TRUE(store.remove(t.id));
    // Second delete on missing id returns false, but that's ok for idempotency
    // — the caller ignores the return value.
    EXPECT_FALSE(store.remove(t.id));
}
