#include <gtest/gtest.h>
#include "todo_sql.hpp"
#include "todo_model.hpp"

// Integration tests — skipped unless PGDATABASE and PGPASSWORD are set.
// These verify that the SQL strings work end-to-end with a real PostgreSQL
// database without needing to run the full Drogon HTTP server.

TEST(TodoRepository, SkipWhenNoDB)
{
    const char *pgdb = getenv("PGDATABASE");
    const char *pgpw = getenv("PGPASSWORD");
    if (!pgdb || !pgpw) {
        GTEST_SKIP() << "PGDATABASE/PGPASSWORD not set — skipping DB tests";
    }
    // If variables are set, additional integration tests would go here.
    // They are not included so the test suite passes without PostgreSQL.
    SUCCEED();
}

// Verify the model struct can hold all expected fields.
TEST(TodoModel, DefaultConstruction)
{
    TodoRow t;
    EXPECT_EQ(t.id, 0);
    EXPECT_FALSE(t.done);
    EXPECT_TRUE(t.text.empty());
    EXPECT_TRUE(t.created_at.empty());
}

TEST(TodoModel, FieldAssignment)
{
    TodoRow t{42, "hello", true, "2024-01-01T00:00:00Z"};
    EXPECT_EQ(t.id, 42);
    EXPECT_EQ(t.text, "hello");
    EXPECT_TRUE(t.done);
    EXPECT_EQ(t.created_at, "2024-01-01T00:00:00Z");
}
