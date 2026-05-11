#include "todo_controller.hpp"
#include "response_helpers.hpp"
#include <json/reader.h>

void TodoController::list(
    const drogon::HttpRequestPtr & /*req*/,
    std::function<void(const drogon::HttpResponsePtr &)> &&cb)
{
    auto arr = todos_to_json(store_.list());
    cb(drogon::HttpResponse::newHttpJsonResponse(std::move(arr)));
}

void TodoController::create(
    const drogon::HttpRequestPtr &req,
    std::function<void(const drogon::HttpResponsePtr &)> &&cb)
{
    auto json_ptr = req->getJsonObject();
    if (!json_ptr || !(*json_ptr).isMember("text")) {
        cb(bad_request_response("field 'text' is required"));
        return;
    }
    std::string text = (*json_ptr)["text"].asString();
    if (text.empty()) {
        cb(bad_request_response("'text' must not be empty"));
        return;
    }
    auto todo = store_.create(std::move(text));
    auto resp = drogon::HttpResponse::newHttpJsonResponse(todo_to_json(todo));
    resp->setStatusCode(drogon::k201Created);
    cb(resp);
}

void TodoController::get(
    const drogon::HttpRequestPtr & /*req*/,
    std::function<void(const drogon::HttpResponsePtr &)> &&cb,
    int id)
{
    auto opt = store_.find(id);
    if (!opt) {
        cb(not_found_response("todo not found"));
        return;
    }
    cb(drogon::HttpResponse::newHttpJsonResponse(todo_to_json(*opt)));
}
