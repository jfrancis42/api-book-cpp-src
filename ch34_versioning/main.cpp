#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "version_router.hpp"
#include <json/value.h>

// Users controller — serves both v1 and v2 from the same class,
// adding deprecation headers on v1 responses.
class UsersController : public drogon::HttpController<UsersController> {
public:
    void getUsers(const drogon::HttpRequestPtr &req,
                  std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        std::string version = resolve_version(req);

        Json::Value body;
        body["version"] = version;
        body["users"]   = Json::arrayValue;

        auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(body));

        if (version == "v1") {
            resp->addHeader("Deprecation", deprecation_header("2025-12-31"));
            resp->addHeader("Sunset",      "2025-12-31");
        }
        cb(resp);
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(UsersController::getUsers, "/api/v1/users", drogon::Get);
    ADD_METHOD_TO(UsersController::getUsers, "/api/v2/users", drogon::Get);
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
