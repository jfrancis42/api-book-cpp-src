#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "security_headers_filter.hpp"
#include "migration_runner.hpp"
#include <json/value.h>
#include <csignal>
#include <iostream>

// Free function declaration (defined in security_headers_filter.cpp)
void add_security_headers(const drogon::HttpResponsePtr &resp);

// Graceful shutdown handler
static void handle_signal(int sig)
{
    (void)sig;
    std::cout << "\nReceived signal, draining...\n";
    drogon::app().quit();
}

class ApiController : public drogon::HttpController<ApiController> {
public:
    void getStatus(const drogon::HttpRequestPtr &,
                   std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        Json::Value body;
        body["status"] = "ok";
        auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(body));
        add_security_headers(resp);
        cb(resp);
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ApiController::getStatus, "/status", drogon::Get,
                  "SecurityHeadersFilter");
    METHOD_LIST_END
};

int main()
{
    // Install signal handlers for graceful shutdown
    std::signal(SIGTERM, handle_signal);
    std::signal(SIGINT,  handle_signal);

    // Startup checks
    auto checks = check_env_vars({"APP_SECRET"});
    if (!all_env_vars_present(checks)) {
        std::cerr << "Warning: APP_SECRET not set — using default\n";
    }

    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setThreadNum(4)
        .run();
    return 0;
}
