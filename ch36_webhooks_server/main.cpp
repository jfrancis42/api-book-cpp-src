#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "delivery_worker.hpp"
#include <json/value.h>
#include <json/writer.h>
#include <iostream>
#include <memory>

// Stub HTTP POST — prints to stdout; replace with libcurl in production
static std::pair<int,std::string> stub_post(
    const std::string &url,
    const std::string &body,
    const std::string &sig,
    const std::string &event)
{
    std::cout << "[webhook] POST " << url
              << " event=" << event
              << " sig=" << sig.substr(0, 20) << "...\n"
              << "  body=" << body << "\n";
    return {200, ""};  // Assume success
}

static auto g_worker = std::make_shared<DeliveryWorker>(stub_post,
    [](const WebhookDelivery &d) {
        bool ok = !d.log.empty() && d.log.back().success;
        std::cout << "[webhook] delivery to " << d.url
                  << " done; success=" << ok
                  << " attempts=" << d.log.size() << "\n";
    });

class WebhookController : public drogon::HttpController<WebhookController> {
public:
    void trigger(const drogon::HttpRequestPtr &req,
                 std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        WebhookDelivery d;
        d.url        = "https://example.com/webhook";
        d.event_type = "test.event";
        d.payload    = R"({"event":"test","data":"hello"})";
        d.secret     = "super-secret";
        d.max_attempts = 3;
        g_worker->enqueue(d);

        Json::Value body;
        body["queued"] = true;
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(WebhookController::trigger, "/trigger", drogon::Post);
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
