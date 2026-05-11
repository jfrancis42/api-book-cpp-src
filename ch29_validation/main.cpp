#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "validator.hpp"
#include <json/value.h>

class TodoController : public drogon::HttpController<TodoController> {
public:
    void create(const drogon::HttpRequestPtr &req,
                std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        auto json = req->getJsonObject();
        std::string text = json ? (*json)["text"].asString() : "";
        try {
            throw_if_invalid({
                Validator("text", text).required().max_length(512)
            });
        } catch (const ValidationError &e) {
            cb(e.to_response());
            return;
        }
        Json::Value body;
        body["text"] = text;
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(TodoController::create, "/todos", drogon::Post);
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
