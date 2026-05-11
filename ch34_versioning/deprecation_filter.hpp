#pragma once
#include <drogon/HttpFilter.h>
#include <string>

// Adds Deprecation and Sunset headers to responses for deprecated API versions.
class DeprecationFilter : public drogon::HttpFilter<DeprecationFilter> {
public:
    void doFilter(const drogon::HttpRequestPtr &req,
                  drogon::FilterCallback &&stop,
                  drogon::FilterChainCallback &&next) override;
};
