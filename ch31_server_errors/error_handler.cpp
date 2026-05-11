#include "error_handler.hpp"
#include "app_error.hpp"
#include "trace_id.hpp"
#include <drogon/HttpAppFramework.h>
#include <json/value.h>

drogon::HttpResponsePtr make_404_response(const drogon::HttpRequestPtr &req)
{
    NotFoundError err("route not found: " + req->getPath());
    return err.to_response();
}

void install_error_handlers()
{
    // Custom error handler covers 404 and other HTTP error codes.
    drogon::app().setCustomErrorHandler(
        [](drogon::HttpStatusCode code,
           const drogon::HttpRequestPtr &req) -> drogon::HttpResponsePtr {
            if (code == drogon::k404NotFound) {
                return make_404_response(req);
            }
            Json::Value err;
            err["code"]     = "HTTP_ERROR";
            err["message"]  = "HTTP error " + std::to_string(static_cast<int>(code));
            err["trace_id"] = generate_trace_id();
            Json::Value root;
            root["error"] = std::move(err);
            auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(root));
            resp->setStatusCode(code);
            return resp;
        });

    // Global exception handler — catches AppError subclasses and anything else.
    drogon::app().setExceptionHandler(
        [](const std::exception &e,
           [[maybe_unused]] const drogon::HttpRequestPtr &req,
           std::function<void(const drogon::HttpResponsePtr &)> &&cb) {
            if (const auto *ae = dynamic_cast<const AppError *>(&e)) {
                cb(ae->to_response());
            } else {
                InternalError ie(e.what());
                cb(ie.to_response());
            }
        });
}
