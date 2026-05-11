#include "pagination.hpp"
#include <sstream>
#include <algorithm>
#include <cmath>

PageParams parse_page_params(const drogon::HttpRequestPtr &req,
                             int default_per_page)
{
    PageParams p;
    p.per_page = default_per_page;

    const auto &page_str     = req->getParameter("page");
    const auto &per_page_str = req->getParameter("per_page");

    if (!page_str.empty()) {
        try { p.page = std::max(1, std::stoi(page_str)); } catch (...) {}
    }
    if (!per_page_str.empty()) {
        try {
            p.per_page = std::max(1, std::min(100, std::stoi(per_page_str)));
        } catch (...) {}
    }
    return p;
}

Json::Value paged_response_json(const Json::Value &data,
                                int total,
                                const PageParams &p)
{
    int total_pages = (total + p.per_page - 1) / p.per_page;
    bool has_next   = p.page < total_pages;

    Json::Value root;
    root["data"]     = data;
    root["total"]    = total;
    root["page"]     = p.page;
    root["per_page"] = p.per_page;
    root["has_next"] = has_next;
    return root;
}

std::string link_header(const std::string &base_url,
                        const PageParams &p,
                        int total)
{
    int total_pages = (p.per_page > 0)
                          ? (total + p.per_page - 1) / p.per_page
                          : 1;

    auto make_link = [&](int page_num, const char *rel) -> std::string {
        std::ostringstream oss;
        oss << "<" << base_url
            << "?page=" << page_num
            << "&per_page=" << p.per_page
            << ">; rel=\"" << rel << "\"";
        return oss.str();
    };

    std::vector<std::string> parts;
    parts.push_back(make_link(1,           "first"));
    parts.push_back(make_link(total_pages, "last"));
    if (p.page > 1)
        parts.push_back(make_link(p.page - 1, "prev"));
    if (p.page < total_pages)
        parts.push_back(make_link(p.page + 1, "next"));

    std::string result;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) result += ", ";
        result += parts[i];
    }
    return result;
}

drogon::HttpResponsePtr paged_http_response(const std::string &base_url,
                                             const Json::Value &data,
                                             int total,
                                             const PageParams &p)
{
    auto body = paged_response_json(data, total, p);
    auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(body));
    resp->addHeader("X-Total-Count", std::to_string(total));
    resp->addHeader("Link", link_header(base_url, p, total));
    return resp;
}
