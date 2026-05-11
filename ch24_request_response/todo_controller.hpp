#pragma once
#include <drogon/HttpController.h>
#include "todo_store.hpp"

class TodoController : public drogon::HttpController<TodoController> {
public:
    // GET /todos
    void list(const drogon::HttpRequestPtr &req,
              std::function<void(const drogon::HttpResponsePtr &)> &&cb);

    // POST /todos
    void create(const drogon::HttpRequestPtr &req,
                std::function<void(const drogon::HttpResponsePtr &)> &&cb);

    // GET /todos/{id}
    void get(const drogon::HttpRequestPtr &req,
             std::function<void(const drogon::HttpResponsePtr &)> &&cb,
             int id);

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(TodoController::list,   "/todos",     drogon::Get);
    ADD_METHOD_TO(TodoController::create, "/todos",     drogon::Post);
    ADD_METHOD_TO(TodoController::get,    "/todos/{id}", drogon::Get);
    METHOD_LIST_END

private:
    TodoStore store_;
};
