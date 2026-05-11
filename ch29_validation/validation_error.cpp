#include "validation_error.hpp"

Json::Value ValidationError::to_json() const
{
    Json::Value root;
    Json::Value arr(Json::arrayValue);
    for (const auto &fe : errors_) {
        Json::Value obj;
        obj["field"]   = fe.field;
        obj["message"] = fe.message;
        arr.append(std::move(obj));
    }
    root["errors"] = std::move(arr);
    return root;
}

drogon::HttpResponsePtr ValidationError::to_response() const
{
    auto resp = drogon::HttpResponse::newHttpJsonResponse(to_json());
    resp->setStatusCode(drogon::k422UnprocessableEntity);
    return resp;
}
