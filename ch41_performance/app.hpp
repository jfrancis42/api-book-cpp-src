#pragma once
#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include <json/value.h>

class PingController : public drogon::HttpController<PingController> {
public:
    void ping(const drogon::HttpRequestPtr &,
              std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        Json::Value body; body["ok"] = true;
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(PingController::ping, "/ping", drogon::Get);
    METHOD_LIST_END
};
