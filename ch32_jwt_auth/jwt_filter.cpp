#include "jwt_filter.hpp"
#include "jwt.hpp"
#include <json/value.h>
#include <numeric>

static drogon::HttpResponsePtr make_401(const std::string &msg)
{
    Json::Value body;
    body["error"] = msg;
    auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(body));
    resp->setStatusCode(drogon::k401Unauthorized);
    resp->addHeader("WWW-Authenticate", "Bearer");
    return resp;
}

void JwtAuthFilter::doFilter(
    const drogon::HttpRequestPtr &req,
    drogon::FilterCallback &&fcb,
    drogon::FilterChainCallback &&fccb)
{
    std::string auth = req->getHeader("Authorization");
    constexpr std::string_view prefix = "Bearer ";
    if (auth.size() <= prefix.size() ||
        auth.substr(0, prefix.size()) != prefix) {
        fcb(make_401("Bearer token required"));
        return;
    }
    std::string token = auth.substr(prefix.size());

    auto result = jwt_validate(token, secret_);
    if (auto *err = std::get_if<JwtError>(&result)) {
        switch (*err) {
        case JwtError::Expired:
            fcb(make_401("Token expired")); break;
        case JwtError::InvalidSignature:
            fcb(make_401("Invalid token signature")); break;
        default:
            fcb(make_401("Malformed token")); break;
        }
        return;
    }

    const auto &claims = std::get<JwtClaims>(result);
    auto attrs = req->getAttributes();
    attrs->insert("jwt.sub", claims.sub);

    std::string roles_str;
    for (std::size_t i = 0; i < claims.roles.size(); ++i) {
        if (i) roles_str += ',';
        roles_str += claims.roles[i];
    }
    attrs->insert("jwt.roles", roles_str);

    fccb();
}
