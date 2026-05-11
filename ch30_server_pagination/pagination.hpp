#pragma once
#include <string>
#include <vector>
#include <json/value.h>
#include <drogon/HttpResponse.h>
#include <drogon/HttpRequest.h>

struct PageParams {
    int page{1};       // 1-based
    int per_page{20};
    int offset() const { return (page - 1) * per_page; }
};

// Parse ?page= and ?per_page= from request.
PageParams parse_page_params(const drogon::HttpRequestPtr &req,
                             int default_per_page = 20);

// Wrapper JSON: {"data":[...],"total":N,"page":P,"per_page":PP,"has_next":bool}
Json::Value paged_response_json(const Json::Value &data,
                                int total,
                                const PageParams &p);

// Generate RFC 5988 Link header value for offset pagination.
// base_url: the resource URL without query params
// Example: </todos?page=2&per_page=20>; rel="next", ...
std::string link_header(const std::string &base_url,
                        const PageParams &p,
                        int total);

// Build a complete paginated response, setting X-Total-Count and Link headers.
drogon::HttpResponsePtr paged_http_response(const std::string &base_url,
                                             const Json::Value &data,
                                             int total,
                                             const PageParams &p);
