#pragma once
#include <drogon/orm/DbClient.h>
#include <functional>
#include <vector>
#include <optional>
#include "todo_model.hpp"

using DbClientPtr = drogon::orm::DbClientPtr;

// Repository encapsulates all database access for todos.
// All operations are asynchronous — they accept a callback and an error callback.
class TodoRepository {
public:
    explicit TodoRepository(DbClientPtr db) : db_(std::move(db)) {}

    void create_table(
        std::function<void()> ok,
        std::function<void(const std::string &)> err);

    void insert(
        const std::string &text,
        std::function<void(const TodoRow &)> ok,
        std::function<void(const std::string &)> err);

    void list_all(
        std::function<void(std::vector<TodoRow>)> ok,
        std::function<void(const std::string &)> err);

    void find_by_id(
        int id,
        std::function<void(std::optional<TodoRow>)> ok,
        std::function<void(const std::string &)> err);

    void set_done(
        int id, bool done,
        std::function<void(std::optional<TodoRow>)> ok,
        std::function<void(const std::string &)> err);

    void remove(
        int id,
        std::function<void(bool)> ok,
        std::function<void(const std::string &)> err);

private:
    DbClientPtr db_;
    static TodoRow row_to_todo(const drogon::orm::Row &row);
};
