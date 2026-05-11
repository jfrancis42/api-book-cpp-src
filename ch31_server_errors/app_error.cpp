#include "app_error.hpp"
#include "trace_id.hpp"
#include <json/value.h>

drogon::HttpResponsePtr AppError::to_response() const
{
    return to_response(generate_trace_id());
}

drogon::HttpResponsePtr AppError::to_response(const std::string &trace_id) const
{
    Json::Value err;
    err["code"]     = code_;
    err["message"]  = message_;
    err["trace_id"] = trace_id;

    Json::Value root;
    root["error"] = std::move(err);

    auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(root));
    resp->setStatusCode(static_cast<drogon::HttpStatusCode>(status_));
    return resp;
}
