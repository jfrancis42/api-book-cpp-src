#include "logging_filter.hpp"
#include "json_logger.hpp"
#include "metrics.hpp"
#include <drogon/HttpResponse.h>
#include <chrono>
#include <sstream>

void LoggingFilter::doFilter(const drogon::HttpRequestPtr &req,
                              drogon::FilterCallback &&stop,
                              drogon::FilterChainCallback &&next)
{
    auto start    = std::chrono::steady_clock::now();
    std::string method = req->getMethodString();
    std::string path   = std::string{req->getPath()};

    auto nextCb = [start, method, path](std::function<void()> &&innerNext) mutable {
        innerNext();
    };
    (void)nextCb;

    // We cannot wrap the response callback in a plain filter easily without
    // Drogon's response callbacks, so we record start time in an attribute
    // and let the controller record the end in a postHandler if needed.
    // For the chapter, we log on the way IN and track in metrics.
    req->getAttributes()->insert("req_start",
        std::chrono::steady_clock::now());

    next();
}
