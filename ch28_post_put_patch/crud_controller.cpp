#include "crud_controller.hpp"
#include "crud_helpers.hpp"

void CrudController::create(
    const drogon::HttpRequestPtr &req,
    std::function<void(const drogon::HttpResponsePtr &)> &&cb)
{
    auto json = req->getJsonObject();
    if (!json || !(*json).isMember("text")) {
        cb(bad_request_response("field 'text' required"));
        return;
    }
    auto t = store_.create((*json)["text"].asString());
    cb(created_response(t, "http://localhost:8080"));
}

void CrudController::replace(
    const drogon::HttpRequestPtr &req,
    std::function<void(const drogon::HttpResponsePtr &)> &&cb,
    int id)
{
    auto json = req->getJsonObject();
    if (!json || !(*json).isMember("text")) {
        cb(bad_request_response("field 'text' required for PUT"));
        return;
    }
    bool done = (*json).isMember("done") ? (*json)["done"].asBool() : false;
    auto opt = store_.replace(id, (*json)["text"].asString(), done);
    if (!opt) { cb(not_found_response("todo not found")); return; }
    cb(ok_response(*opt));
}

void CrudController::patch(
    const drogon::HttpRequestPtr &req,
    std::function<void(const drogon::HttpResponsePtr &)> &&cb,
    int id)
{
    auto json = req->getJsonObject();
    std::optional<std::string> text;
    std::optional<bool>        done;
    if (json) {
        if ((*json).isMember("text")) text = (*json)["text"].asString();
        if ((*json).isMember("done")) done = (*json)["done"].asBool();
    }
    auto opt = store_.patch(id, text, done);
    if (!opt) { cb(not_found_response("todo not found")); return; }
    cb(ok_response(*opt));
}

void CrudController::remove(
    const drogon::HttpRequestPtr & /*req*/,
    std::function<void(const drogon::HttpResponsePtr &)> &&cb,
    int id)
{
    store_.remove(id);   // idempotent — don't report 404
    cb(no_content_response());
}
