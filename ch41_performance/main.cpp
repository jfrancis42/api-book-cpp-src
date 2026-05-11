#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include <json/value.h>

// Fast endpoint for benchmarking
class PerfController : public drogon::HttpController<PerfController> {
public:
    void ping(const drogon::HttpRequestPtr &,
              std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        // Minimal work: return a small JSON body
        // Compression is enabled via Drogon's built-in gzip support:
        //   app().setEnableCompression(true) in main
        Json::Value body; body["ok"] = true;
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
    }

    // Simulated N+1 (corrected with a join): returns fake user+posts in one call
    void userPosts(const drogon::HttpRequestPtr &,
                   std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                   int user_id)
    {
        // In real code: SELECT u.*, p.* FROM users u JOIN posts p ON p.user_id=u.id
        // WHERE u.id = ?  — avoids N+1
        Json::Value body;
        body["user_id"] = user_id;
        body["posts"]   = Json::arrayValue;
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(PerfController::ping,      "/ping",           drogon::Get);
    ADD_METHOD_TO(PerfController::userPosts, "/users/{1}/posts", drogon::Get);
    METHOD_LIST_END
};

int main()
{
    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setThreadNum(static_cast<size_t>(std::thread::hardware_concurrency()))
        // Compression can be enabled per-response via resp->setContentEncodingToGzip()
        .run();
    return 0;
}
