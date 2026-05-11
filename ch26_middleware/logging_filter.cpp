#include "logging_filter.hpp"
#include "filter_testable.hpp"
#include <trantor/utils/Logger.h>
#include <chrono>

void LoggingFilter::doFilter(
    const drogon::HttpRequestPtr &req,
    drogon::FilterCallback && /*fcb*/,
    drogon::FilterChainCallback &&fccb)
{
    auto start = std::chrono::steady_clock::now();
    record_log(req->getMethodString(), req->getPath());
    LOG_INFO << req->getMethodString() << " " << req->getPath();
    // Wrap fccb to measure duration after the handler replies.
    fccb();
    auto end = std::chrono::steady_clock::now();
    auto ms  = std::chrono::duration_cast<std::chrono::milliseconds>(
                   end - start).count();
    LOG_INFO << "  -> " << ms << " ms";
}
