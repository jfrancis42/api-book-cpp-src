#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "rate_limit_filter.hpp"
#include <json/value.h>

class HelloController : public drogon::HttpController<HelloController> {
public:
    void hello(const drogon::HttpRequestPtr &,
               std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        Json::Value body;
        body["message"] = "Hello, world!";
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(HelloController::hello, "/hello", drogon::Get,
                  "RateLimitFilter");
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
