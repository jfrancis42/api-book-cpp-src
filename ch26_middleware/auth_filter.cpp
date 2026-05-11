#include "auth_filter.hpp"
#include "filter_testable.hpp"
#include <json/value.h>

void AuthFilter::doFilter(
    const drogon::HttpRequestPtr &req,
    drogon::FilterCallback &&fcb,
    drogon::FilterChainCallback &&fccb)
{
    std::string auth = req->getHeader("Authorization");
    if (!is_valid_bearer(auth)) {
        Json::Value body;
        body["error"] = "Missing or invalid Authorization header";
        auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(body));
        resp->setStatusCode(drogon::k401Unauthorized);
        resp->addHeader("WWW-Authenticate", "Bearer");
        fcb(resp);
        return;
    }
    fccb();
}
