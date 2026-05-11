#include "health_controller.hpp"
#include <json/value.h>

drogon::HttpResponsePtr make_health_response()
{
    Json::Value body;
    body["status"] = "ok";
    return drogon::HttpResponse::newHttpJsonResponse(std::move(body));
}

void HealthController::asyncHandleHttpRequest(
    const drogon::HttpRequestPtr & /*req*/,
    std::function<void(const drogon::HttpResponsePtr &)> &&callback)
{
    callback(make_health_response());
}
