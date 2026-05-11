#include "cors_filter.hpp"
#include "filter_testable.hpp"

void CorsFilter::doFilter(
    const drogon::HttpRequestPtr &req,
    drogon::FilterCallback &&fcb,
    drogon::FilterChainCallback &&fccb)
{
    // Handle preflight OPTIONS request directly.
    if (req->getMethod() == drogon::Options) {
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::k204NoContent);
        std::string origin = req->getHeader("Origin");
        resp->addHeader("Access-Control-Allow-Origin", cors_origin(origin));
        resp->addHeader("Access-Control-Allow-Methods",
                        "GET, POST, PUT, PATCH, DELETE, OPTIONS");
        resp->addHeader("Access-Control-Allow-Headers",
                        "Content-Type, Authorization");
        fcb(resp);
        return;
    }
    fccb();
}
