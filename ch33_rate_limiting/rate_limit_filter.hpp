#pragma once
#include <drogon/HttpFilter.h>
#include "rate_limiter.hpp"
#include <memory>

class RateLimitFilter : public drogon::HttpFilter<RateLimitFilter> {
public:
    explicit RateLimitFilter()
        : limiter_(std::make_shared<PerIpLimiter>(10000, 10.0, 2.0))
    {}

    void doFilter(const drogon::HttpRequestPtr &req,
                  drogon::FilterCallback &&stop,
                  drogon::FilterChainCallback &&next) override;

private:
    std::shared_ptr<PerIpLimiter> limiter_;
};
