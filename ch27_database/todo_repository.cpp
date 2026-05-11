#include "todo_repository.hpp"
#include "todo_sql.hpp"

TodoRow TodoRepository::row_to_todo(const drogon::orm::Row &row)
{
    TodoRow t;
    t.id         = row["id"].as<int>();
    t.text       = row["text"].as<std::string>();
    t.done       = row["done"].as<bool>();
    t.created_at = row["created_at"].as<std::string>();
    return t;
}

void TodoRepository::create_table(
    std::function<void()> ok,
    std::function<void(const std::string &)> err)
{
    db_->execSqlAsync(
        sql_create_table(),
        [ok = std::move(ok)](const drogon::orm::Result &) { ok(); },
        [err = std::move(err)](const drogon::orm::DrogonDbException &e) {
            err(e.base().what());
        });
}

void TodoRepository::insert(
    const std::string &text,
    std::function<void(const TodoRow &)> ok,
    std::function<void(const std::string &)> err)
{
    db_->execSqlAsync(
        sql_insert(),
        [ok = std::move(ok)](const drogon::orm::Result &r) {
            ok(row_to_todo(r[0]));
        },
        [err = std::move(err)](const drogon::orm::DrogonDbException &e) {
            err(e.base().what());
        },
        text);
}

void TodoRepository::list_all(
    std::function<void(std::vector<TodoRow>)> ok,
    std::function<void(const std::string &)> err)
{
    db_->execSqlAsync(
        sql_select_all(),
        [ok = std::move(ok)](const drogon::orm::Result &r) {
            std::vector<TodoRow> rows;
            rows.reserve(r.size());
            for (const auto &row : r) rows.push_back(row_to_todo(row));
            ok(std::move(rows));
        },
        [err = std::move(err)](const drogon::orm::DrogonDbException &e) {
            err(e.base().what());
        });
}

void TodoRepository::find_by_id(
    int id,
    std::function<void(std::optional<TodoRow>)> ok,
    std::function<void(const std::string &)> err)
{
    db_->execSqlAsync(
        sql_select_by_id(),
        [ok = std::move(ok)](const drogon::orm::Result &r) {
            if (r.empty()) ok(std::nullopt);
            else            ok(row_to_todo(r[0]));
        },
        [err = std::move(err)](const drogon::orm::DrogonDbException &e) {
            err(e.base().what());
        },
        id);
}

void TodoRepository::set_done(
    int id, bool done,
    std::function<void(std::optional<TodoRow>)> ok,
    std::function<void(const std::string &)> err)
{
    db_->execSqlAsync(
        sql_update_done(),
        [ok = std::move(ok)](const drogon::orm::Result &r) {
            if (r.empty()) ok(std::nullopt);
            else            ok(row_to_todo(r[0]));
        },
        [err = std::move(err)](const drogon::orm::DrogonDbException &e) {
            err(e.base().what());
        },
        done, id);
}

void TodoRepository::remove(
    int id,
    std::function<void(bool)> ok,
    std::function<void(const std::string &)> err)
{
    db_->execSqlAsync(
        sql_delete_by_id(),
        [ok = std::move(ok)](const drogon::orm::Result &r) {
            ok(r.affectedRows() > 0);
        },
        [err = std::move(err)](const drogon::orm::DrogonDbException &e) {
            err(e.base().what());
        },
        id);
}
