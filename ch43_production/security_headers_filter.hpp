#pragma once
#include <drogon/HttpFilter.h>

// Adds security headers to every response:
//   X-Content-Type-Options: nosniff
//   X-Frame-Options: DENY
//   Strict-Transport-Security: max-age=31536000; includeSubDomains
//   Content-Security-Policy: default-src 'self'
//   X-XSS-Protection: 1; mode=block
//   Referrer-Policy: strict-origin-when-cross-origin
class SecurityHeadersFilter : public drogon::HttpFilter<SecurityHeadersFilter> {
public:
    void doFilter(const drogon::HttpRequestPtr &req,
                  drogon::FilterCallback &&stop,
                  drogon::FilterChainCallback &&next) override;
};
