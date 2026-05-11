#include "todo_sql.hpp"

std::string sql_create_table()
{
    return R"(
CREATE TABLE IF NOT EXISTS todos (
    id         SERIAL PRIMARY KEY,
    text       TEXT        NOT NULL,
    done       BOOLEAN     NOT NULL DEFAULT FALSE,
    created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);
)";
}

std::string sql_insert()
{
    return "INSERT INTO todos (text) VALUES ($1) "
           "RETURNING id, text, done, created_at::text";
}

std::string sql_select_all()
{
    return "SELECT id, text, done, created_at::text FROM todos ORDER BY id";
}

std::string sql_select_by_id()
{
    return "SELECT id, text, done, created_at::text FROM todos WHERE id = $1";
}

std::string sql_update_done()
{
    return "UPDATE todos SET done = $1 WHERE id = $2 "
           "RETURNING id, text, done, created_at::text";
}

std::string sql_delete_by_id()
{
    return "DELETE FROM todos WHERE id = $1";
}
