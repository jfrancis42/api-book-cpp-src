#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "async_helpers.hpp"
#include <json/value.h>

class AsyncController : public drogon::HttpController<AsyncController> {
public:
    // GET /async/hello — async handler using coroutine
    drogon::Task<drogon::HttpResponsePtr> hello(drogon::HttpRequestPtr req)
    {
        auto result = co_await async_lookup("user_1");

        Json::Value body;
        body["result"] = result;
        co_return drogon::HttpResponse::newHttpJsonResponse(std::move(body));
    }

    // GET /async/compose — two async operations chained
    drogon::Task<drogon::HttpResponsePtr> compose(drogon::HttpRequestPtr req)
    {
        auto combined = co_await compose_lookups("a", "b");

        Json::Value body;
        body["combined"] = combined;
        co_return drogon::HttpResponse::newHttpJsonResponse(std::move(body));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AsyncController::hello,   "/async/hello",   drogon::Get);
    ADD_METHOD_TO(AsyncController::compose, "/async/compose", drogon::Get);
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
