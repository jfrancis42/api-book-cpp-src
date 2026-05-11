#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "metrics.hpp"
// Include json_logger after drogon so our #ifndef guards take effect
// (Drogon defines LOG_INFO etc. in trantor)
#include "json_logger.hpp"
#include <json/value.h>
#include <chrono>

class ObsController : public drogon::HttpController<ObsController> {
public:
    // GET /hello — a timed endpoint
    void hello(const drogon::HttpRequestPtr &,
               std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        auto t0 = std::chrono::steady_clock::now();

        Json::Value body; body["message"] = "hello";
        auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(body));

        double ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - t0).count();
        MetricsRegistry::instance().get("/hello").record(ms, false);
        JsonLogger::instance().info("request",
            JsonLogger::field("path", "/hello") + ","
            + JsonLogger::field("duration_ms", static_cast<long long>(ms)));
        cb(resp);
    }

    // GET /metrics — Prometheus text format
    void metrics(const drogon::HttpRequestPtr &,
                 std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        std::string body = MetricsRegistry::instance().to_prometheus();
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setContentTypeString("text/plain; version=0.0.4; charset=utf-8");
        resp->setBody(std::move(body));
        cb(resp);
    }

    // GET /health — simple health check
    void health(const drogon::HttpRequestPtr &,
                std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        Json::Value body;
        body["status"] = "ok";
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ObsController::hello,   "/hello",   drogon::Get);
    ADD_METHOD_TO(ObsController::metrics, "/metrics", drogon::Get);
    ADD_METHOD_TO(ObsController::health,  "/health",  drogon::Get);
    METHOD_LIST_END
};

int main()
{
    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setThreadNum(4)
        .run();
    return 0;
}
