#include <gtest/gtest.h>
#include "todo_sql.hpp"
#include <string>

// Verify SQL strings contain the required keywords — unit tests,
// no database required.

TEST(TodoSql, CreateTableContainsCreateTable)
{
    auto sql = sql_create_table();
    EXPECT_NE(sql.find("CREATE TABLE"), std::string::npos);
    EXPECT_NE(sql.find("todos"), std::string::npos);
    EXPECT_NE(sql.find("IF NOT EXISTS"), std::string::npos);
}

TEST(TodoSql, CreateTableHasRequiredColumns)
{
    auto sql = sql_create_table();
    EXPECT_NE(sql.find("id"), std::string::npos);
    EXPECT_NE(sql.find("text"), std::string::npos);
    EXPECT_NE(sql.find("done"), std::string::npos);
    EXPECT_NE(sql.find("created_at"), std::string::npos);
}

TEST(TodoSql, InsertUsesParameter)
{
    auto sql = sql_insert();
    EXPECT_NE(sql.find("INSERT INTO todos"), std::string::npos);
    EXPECT_NE(sql.find("$1"), std::string::npos);
    EXPECT_NE(sql.find("RETURNING"), std::string::npos);
}

TEST(TodoSql, SelectAllOrdersById)
{
    auto sql = sql_select_all();
    EXPECT_NE(sql.find("SELECT"), std::string::npos);
    EXPECT_NE(sql.find("ORDER BY"), std::string::npos);
}

TEST(TodoSql, SelectByIdUsesParameter)
{
    auto sql = sql_select_by_id();
    EXPECT_NE(sql.find("WHERE id = $1"), std::string::npos);
}

TEST(TodoSql, UpdateDoneHasTwoParameters)
{
    auto sql = sql_update_done();
    EXPECT_NE(sql.find("$1"), std::string::npos);
    EXPECT_NE(sql.find("$2"), std::string::npos);
    EXPECT_NE(sql.find("done"), std::string::npos);
}

TEST(TodoSql, DeleteByIdUsesParameter)
{
    auto sql = sql_delete_by_id();
    EXPECT_NE(sql.find("DELETE FROM todos"), std::string::npos);
    EXPECT_NE(sql.find("$1"), std::string::npos);
}
