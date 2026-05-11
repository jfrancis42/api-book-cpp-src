#include "response_helpers.hpp"

Json::Value todo_to_json(const Todo &t)
{
    Json::Value obj;
    obj["id"]   = t.id;
    obj["text"] = t.text;
    obj["done"] = t.done;
    return obj;
}

Json::Value todos_to_json(const std::vector<Todo> &todos)
{
    Json::Value arr(Json::arrayValue);
    for (const auto &t : todos) {
        arr.append(todo_to_json(t));
    }
    return arr;
}

drogon::HttpResponsePtr not_found_response(const std::string &msg)
{
    Json::Value body;
    body["error"] = msg;
    auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(body));
    resp->setStatusCode(drogon::k404NotFound);
    return resp;
}

drogon::HttpResponsePtr bad_request_response(const std::string &msg)
{
    Json::Value body;
    body["error"] = msg;
    auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(body));
    resp->setStatusCode(drogon::k400BadRequest);
    return resp;
}
