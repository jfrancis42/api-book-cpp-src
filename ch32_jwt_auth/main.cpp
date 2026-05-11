#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "jwt.hpp"
#include "jwt_filter.hpp"
#include <json/value.h>
#include <chrono>

static const std::string SECRET = "example-secret-key";

class AuthController : public drogon::HttpController<AuthController> {
public:
    // POST /auth/login  {"username":"alice","password":"secret"}
    void login(const drogon::HttpRequestPtr &req,
               std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        auto json = req->getJsonObject();
        if (!json || !(*json).isMember("username")) {
            Json::Value err; err["error"] = "username required";
            auto r = drogon::HttpResponse::newHttpJsonResponse(std::move(err));
            r->setStatusCode(drogon::k400BadRequest);
            cb(r);
            return;
        }
        std::string username = (*json)["username"].asString();

        using namespace std::chrono;
        auto now = duration_cast<seconds>(
                       system_clock::now().time_since_epoch()).count();
        JwtClaims claims;
        claims.sub   = username;
        claims.iat   = now;
        claims.exp   = now + 3600;
        claims.roles = {"user"};

        std::string token = jwt_create(claims, SECRET);
        Json::Value body;
        body["token"] = token;
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
    }

    // GET /auth/whoami (protected)
    void whoami(const drogon::HttpRequestPtr &req,
                std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        auto attrs = req->getAttributes();
        std::string sub = attrs->get<std::string>("jwt.sub");
        Json::Value body;
        body["sub"] = sub;
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AuthController::login,  "/auth/login",  drogon::Post);
    ADD_METHOD_TO(AuthController::whoami, "/auth/whoami", drogon::Get,
                  "JwtAuthFilter");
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
