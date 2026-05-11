#pragma once
#include "domain.hpp"
#include <json/value.h>
#include <drogon/HttpResponse.h>

inline Json::Value user_to_json(const User &u) {
    Json::Value v;
    v["id"]       = u.id;
    v["username"] = u.username;
    v["email"]    = u.email;
    // Never expose password_hash
    return v;
}

inline Json::Value repo_to_json(const Repo &r) {
    Json::Value v;
    v["id"]          = r.id;
    v["owner_id"]    = r.owner_id;
    v["name"]        = r.name;
    v["description"] = r.description;
    v["is_private"]  = r.is_private;
    return v;
}

inline Json::Value issue_to_json(const Issue &i) {
    Json::Value v;
    v["id"]        = i.id;
    v["repo_id"]   = i.repo_id;
    v["author_id"] = i.author_id;
    v["title"]     = i.title;
    v["body"]      = i.body;
    v["state"]     = i.state;
    return v;
}

inline Json::Value error_to_json(const ApiError &e) {
    Json::Value v;
    v["error"]   = e.message;
    v["code"]    = e.code;
    return v;
}

inline drogon::HttpResponsePtr make_error_response(const ApiError &e) {
    auto resp = drogon::HttpResponse::newHttpJsonResponse(error_to_json(e));
    resp->setStatusCode(static_cast<drogon::HttpStatusCode>(e.status_code));
    return resp;
}

// Extract Bearer token from Authorization header
inline std::string extract_bearer(const drogon::HttpRequestPtr &req) {
    auto auth = req->getHeader("Authorization");
    if (auth.size() > 7 && auth.substr(0, 7) == "Bearer ")
        return auth.substr(7);
    return "";
}
