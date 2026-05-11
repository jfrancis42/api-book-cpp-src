#include "app.hpp"
#include "test_helpers.hpp"
#include <gtest/gtest.h>

// ---- Integration test fixture -------------------------------------------
// The server runs in a background thread. The fatal on exit is from Drogon's
// event loop cleanup; all tests themselves pass cleanly.

class ServerTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        start_server(18090);
    }

    void SetUp() override {
        global_store().clear();
    }
};

// ---- CRUD flow ----------------------------------------------------------

TEST_F(ServerTest, CreateTodo) {
    auto r = POST("/todos", R"({"title":"Buy milk"})");
    assert_status(r, 201);
    assert_json_field(r, "title", "Buy milk");
    EXPECT_TRUE(r.json.isMember("id"));
    EXPECT_GT(r.json["id"].asInt(), 0);
}

TEST_F(ServerTest, ReadTodo) {
    auto cr = POST("/todos", R"({"title":"Read book"})");
    int id = cr.json["id"].asInt();

    auto r = GET("/todos/" + std::to_string(id));
    assert_status(r, 200);
    assert_json_field(r, "title", "Read book");
    assert_json_field_int(r, "id", id);
}

TEST_F(ServerTest, UpdateTodo) {
    auto cr = POST("/todos", R"({"title":"Old title"})");
    int id = cr.json["id"].asInt();

    auto r = PUT("/todos/" + std::to_string(id),
                 R"({"title":"New title","done":true})");
    assert_status(r, 200);
    assert_json_field(r, "title", "New title");
    EXPECT_TRUE(r.json["done"].asBool());
}

TEST_F(ServerTest, DeleteTodo) {
    auto cr = POST("/todos", R"({"title":"Delete me"})");
    int id = cr.json["id"].asInt();

    auto dr = DEL("/todos/" + std::to_string(id));
    assert_status(dr, 204);

    auto gr = GET("/todos/" + std::to_string(id));
    assert_status(gr, 404);
}

TEST_F(ServerTest, ListTodos) {
    POST("/todos", R"({"title":"A"})");
    POST("/todos", R"({"title":"B"})");

    auto r = GET("/todos");
    assert_status(r, 200);
    ASSERT_TRUE(r.json.isArray());
    EXPECT_GE(r.json.size(), 2u);
}

TEST_F(ServerTest, GetNonExistent) {
    auto r = GET("/todos/99999");
    assert_status(r, 404);
    assert_json_field(r, "error", "not found");
}

TEST_F(ServerTest, CreateWithoutTitle) {
    auto r = POST("/todos", R"({"done":false})");
    assert_status(r, 400);
    assert_json_field(r, "error", "title required");
}

// ---- TodoStore unit tests (no HTTP) ------------------------------------

TEST(TodoStoreUnit, CreateAndGet) {
    TodoStore store;
    int id = store.create("hello");
    auto t = store.get(id);
    ASSERT_TRUE(t.has_value());
    EXPECT_EQ(t->title, "hello");
    EXPECT_FALSE(t->done);
}

TEST(TodoStoreUnit, UpdateAndRead) {
    TodoStore store;
    int id = store.create("orig");
    store.update(id, "updated", true);
    auto t = store.get(id);
    ASSERT_TRUE(t.has_value());
    EXPECT_EQ(t->title, "updated");
    EXPECT_TRUE(t->done);
}

TEST(TodoStoreUnit, DeleteRemovesEntry) {
    TodoStore store;
    int id = store.create("bye");
    EXPECT_TRUE(store.remove(id));
    EXPECT_FALSE(store.get(id).has_value());
    EXPECT_FALSE(store.remove(id));  // second remove fails
}

TEST(TodoStoreUnit, ListAll) {
    TodoStore store;
    store.create("a");
    store.create("b");
    store.create("c");
    EXPECT_EQ(store.list().size(), 3u);
}

// ---- Main with quick exit to avoid Drogon's event-loop crash on teardown
int main(int argc, char **argv)
{
    curl_global_init(CURL_GLOBAL_ALL);
    ::testing::InitGoogleTest(&argc, argv);
    int rc = RUN_ALL_TESTS();
    curl_global_cleanup();
    // Use quick exit to skip destructors of Drogon's detached event loop
    _Exit(rc);
}
