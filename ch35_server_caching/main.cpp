#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "etag.hpp"
#include "in_memory_cache.hpp"
#include <json/value.h>
#include <json/writer.h>
#include <memory>

// Shared cache: key = path, value = JSON body string
static auto g_cache = std::make_shared<InMemoryCache<std::string,std::string>>(
    1000, std::chrono::seconds{60});

class ItemsController : public drogon::HttpController<ItemsController> {
public:
    void getItems(const drogon::HttpRequestPtr &req,
                  std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        std::string key = req->getPath();

        // Try cache hit
        auto cached = g_cache->get(key);
        std::string body;
        if (cached) {
            body = *cached;
        } else {
            Json::Value arr(Json::arrayValue);
            arr.append("apple"); arr.append("banana");
            Json::FastWriter fw;
            body = fw.write(arr);
            g_cache->put(key, body);
        }

        std::string etag      = make_etag(body);
        std::string client_nm = req->getHeader("If-None-Match");

        if (!client_nm.empty() && etag_matches(client_nm, etag)) {
            auto resp = drogon::HttpResponse::newHttpResponse();
            resp->setStatusCode(drogon::k304NotModified);
            resp->addHeader("ETag", etag);
            cb(resp);
            return;
        }

        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::k200OK);
        resp->setContentTypeCode(drogon::CT_APPLICATION_JSON);
        resp->setBody(body);
        resp->addHeader("ETag",           etag);
        resp->addHeader("Cache-Control",  "public, max-age=60");
        cb(resp);
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ItemsController::getItems, "/items", drogon::Get);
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
