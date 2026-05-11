#pragma once
#include <drogon/HttpResponse.h>
#include <json/value.h>
#include "todo_store.hpp"

// Serialize a single Todo to JSON object.
Json::Value todo_to_json(const Todo &t);

// Serialize a vector of Todos to JSON array.
Json::Value todos_to_json(const std::vector<Todo> &todos);

// Build a 404 JSON error response.
drogon::HttpResponsePtr not_found_response(const std::string &msg);

// Build a 400 JSON error response.
drogon::HttpResponsePtr bad_request_response(const std::string &msg);
