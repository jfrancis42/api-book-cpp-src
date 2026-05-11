#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "pagination.hpp"
#include <json/value.h>

// Toy dataset — 50 items.
static Json::Value make_dataset()
{
    Json::Value arr(Json::arrayValue);
    for (int i = 1; i <= 50; ++i) {
        Json::Value obj;
        obj["id"] = i;
        obj["title"] = "item " + std::to_string(i);
        arr.append(std::move(obj));
    }
    return arr;
}

class ItemController : public drogon::HttpController<ItemController> {
public:
    void list(const drogon::HttpRequestPtr &req,
              std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        static Json::Value all = make_dataset();
        auto p     = parse_page_params(req);
        int total  = static_cast<int>(all.size());
        int offset = p.offset();
        Json::Value page(Json::arrayValue);
        for (int i = offset; i < std::min(offset + p.per_page, total); ++i)
            page.append(all[i]);
        cb(paged_http_response("/items", page, total, p));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ItemController::list, "/items", drogon::Get);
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
