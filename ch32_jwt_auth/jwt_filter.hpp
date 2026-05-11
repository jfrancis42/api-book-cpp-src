#pragma once
#include <drogon/HttpFilter.h>
#include <string>

// JwtAuthFilter validates Bearer JWT tokens.
// On success, injects claims into request attributes:
//   "jwt.sub"   -> std::string
//   "jwt.roles" -> std::string (comma-separated)
// On failure, returns 401.
class JwtAuthFilter : public drogon::HttpFilter<JwtAuthFilter> {
public:
    explicit JwtAuthFilter(std::string secret = "change-me-in-production")
        : secret_(std::move(secret)) {}

    void doFilter(const drogon::HttpRequestPtr &req,
                  drogon::FilterCallback &&fcb,
                  drogon::FilterChainCallback &&fccb) override;

private:
    std::string secret_;
};
