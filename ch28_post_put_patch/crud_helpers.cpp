#include "crud_helpers.hpp"

Json::Value todo_to_json(const Todo &t)
{
    Json::Value obj;
    obj["id"]   = t.id;
    obj["text"] = t.text;
    obj["done"] = t.done;
    return obj;
}

drogon::HttpResponsePtr created_response(const Todo &t, const std::string &base_url)
{
    auto resp = drogon::HttpResponse::newHttpJsonResponse(todo_to_json(t));
    resp->setStatusCode(drogon::k201Created);
    resp->addHeader("Location", base_url + "/todos/" + std::to_string(t.id));
    return resp;
}

drogon::HttpResponsePtr ok_response(const Todo &t)
{
    return drogon::HttpResponse::newHttpJsonResponse(todo_to_json(t));
}

drogon::HttpResponsePtr no_content_response()
{
    auto resp = drogon::HttpResponse::newHttpResponse();
    resp->setStatusCode(drogon::k204NoContent);
    return resp;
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
