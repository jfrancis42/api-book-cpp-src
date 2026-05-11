#include "rate_limit_filter.hpp"
#include <drogon/HttpResponse.h>
#include <json/value.h>
#include <cmath>
#include <string>

void RateLimitFilter::doFilter(const drogon::HttpRequestPtr &req,
                               drogon::FilterCallback &&stop,
                               drogon::FilterChainCallback &&next)
{
    std::string ip = req->getPeerAddr().toIp();

    if (limiter_->allow(ip)) {
        next();
        return;
    }

    double wait = limiter_->retry_after_s(ip);
    int wait_s  = static_cast<int>(std::ceil(wait));

    Json::Value body;
    body["error"]       = "Too Many Requests";
    body["retry_after"] = wait_s;

    auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(body));
    resp->setStatusCode(drogon::k429TooManyRequests);
    resp->addHeader("Retry-After", std::to_string(wait_s));
    stop(resp);
}
