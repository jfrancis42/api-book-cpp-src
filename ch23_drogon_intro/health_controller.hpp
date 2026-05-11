#pragma once
#include <drogon/HttpSimpleController.h>
#include <drogon/HttpResponse.h>

// HealthController handles GET /health -> {"status":"ok"}
// It uses HttpSimpleController — one class, one path, one handler.
class HealthController
    : public drogon::HttpSimpleController<HealthController>
{
public:
    void asyncHandleHttpRequest(
        const drogon::HttpRequestPtr &req,
        std::function<void(const drogon::HttpResponsePtr &)> &&callback)
        override;

    PATH_LIST_BEGIN
    PATH_ADD("/health", drogon::Get);
    PATH_LIST_END
};

// Pure function so tests can call it without a running server.
drogon::HttpResponsePtr make_health_response();
