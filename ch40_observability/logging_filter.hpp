#pragma once
#include <drogon/HttpFilter.h>

class LoggingFilter : public drogon::HttpFilter<LoggingFilter> {
public:
    void doFilter(const drogon::HttpRequestPtr &req,
                  drogon::FilterCallback &&stop,
                  drogon::FilterChainCallback &&next) override;
};
