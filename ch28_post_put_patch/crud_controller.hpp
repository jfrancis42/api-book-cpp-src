#pragma once
#include <drogon/HttpController.h>
#include "todo_store.hpp"

class CrudController : public drogon::HttpController<CrudController> {
public:
    void create(const drogon::HttpRequestPtr &,
                std::function<void(const drogon::HttpResponsePtr &)> &&);

    void replace(const drogon::HttpRequestPtr &,
                 std::function<void(const drogon::HttpResponsePtr &)> &&,
                 int id);

    void patch(const drogon::HttpRequestPtr &,
               std::function<void(const drogon::HttpResponsePtr &)> &&,
               int id);

    void remove(const drogon::HttpRequestPtr &,
                std::function<void(const drogon::HttpResponsePtr &)> &&,
                int id);

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(CrudController::create,  "/todos",     drogon::Post);
    ADD_METHOD_TO(CrudController::replace, "/todos/{id}", drogon::Put);
    ADD_METHOD_TO(CrudController::patch,   "/todos/{id}", drogon::Patch);
    ADD_METHOD_TO(CrudController::remove,  "/todos/{id}", drogon::Delete);
    METHOD_LIST_END

private:
    TodoStore store_;
};
