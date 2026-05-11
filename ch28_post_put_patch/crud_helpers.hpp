#pragma once
#include <drogon/HttpResponse.h>
#include <json/value.h>
#include "todo_store.hpp"
#include <string>

// JSON serialisation
Json::Value todo_to_json(const Todo &t);

// Response factories
drogon::HttpResponsePtr created_response(const Todo &t, const std::string &base_url);
drogon::HttpResponsePtr ok_response(const Todo &t);
drogon::HttpResponsePtr no_content_response();
drogon::HttpResponsePtr not_found_response(const std::string &msg);
drogon::HttpResponsePtr bad_request_response(const std::string &msg);
