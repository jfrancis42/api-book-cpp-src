#include <gtest/gtest.h>
#include "todo_store.hpp"

TEST(TodoStore, CreateReturnsItemWithId)
{
    TodoStore store;
    auto t = store.create("buy milk");
    EXPECT_EQ(t.id, 1);
    EXPECT_EQ(t.text, "buy milk");
    EXPECT_FALSE(t.done);
}

TEST(TodoStore, IdsAreSequential)
{
    TodoStore store;
    auto t1 = store.create("a");
    auto t2 = store.create("b");
    EXPECT_EQ(t2.id, t1.id + 1);
}

TEST(TodoStore, ListReturnsAllItems)
{
    TodoStore store;
    store.create("a");
    store.create("b");
    EXPECT_EQ(store.list().size(), 2u);
}

TEST(TodoStore, FindReturnsItem)
{
    TodoStore store;
    auto t = store.create("test");
    auto found = store.find(t.id);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->text, "test");
}

TEST(TodoStore, FindMissingReturnsNullopt)
{
    TodoStore store;
    EXPECT_FALSE(store.find(999).has_value());
}

TEST(TodoStore, RemoveDeletesItem)
{
    TodoStore store;
    auto t = store.create("delete me");
    EXPECT_TRUE(store.remove(t.id));
    EXPECT_FALSE(store.find(t.id).has_value());
}

TEST(TodoStore, RemoveMissingReturnsFalse)
{
    TodoStore store;
    EXPECT_FALSE(store.remove(42));
}
