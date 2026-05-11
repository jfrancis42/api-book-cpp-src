#pragma once
#include <drogon/HttpRequest.h>
#include <string>
#include <optional>

// Extract the API version from a URL path like /api/v2/users → "v2"
// Returns std::nullopt if no version segment is found.
inline std::optional<std::string> version_from_path(const std::string &path)
{
    // Find /vN/ or /vN at the end
    auto pos = path.find("/v");
    while (pos != std::string::npos) {
        std::size_t start = pos + 2;
        std::size_t end   = start;
        while (end < path.size() && std::isdigit(static_cast<unsigned char>(path[end])))
            ++end;
        if (end > start) {
            // Ensure what follows is / or end-of-string
            if (end == path.size() || path[end] == '/') {
                return "v" + path.substr(start, end - start);
            }
        }
        pos = path.find("/v", pos + 1);
    }
    return std::nullopt;
}

// Extract the API version from an Accept header like
// "application/vnd.myapi.v2+json" → "v2"
// Returns std::nullopt if no version is encoded in the Accept header.
inline std::optional<std::string> version_from_accept(const std::string &accept)
{
    // Look for .vN+  or .vN"  or .vN  followed by non-digit
    auto pos = accept.find(".v");
    while (pos != std::string::npos) {
        std::size_t start = pos + 2;
        std::size_t end   = start;
        while (end < accept.size() && std::isdigit(static_cast<unsigned char>(accept[end])))
            ++end;
        if (end > start) {
            return "v" + accept.substr(start, end - start);
        }
        pos = accept.find(".v", pos + 1);
    }
    return std::nullopt;
}

// Resolve version from a Drogon request:
// 1. URL path takes precedence.
// 2. Accept header fallback.
// 3. Default to "v1".
inline std::string resolve_version(const drogon::HttpRequestPtr &req)
{
    if (auto v = version_from_path(req->getPath()))     return *v;
    if (auto v = version_from_accept(req->getHeader("Accept"))) return *v;
    return "v1";
}

// Deprecation header value builder.
// Returns the Deprecation header value string for a given sunset date.
inline std::string deprecation_header(const std::string &sunset_date)
{
    return "true; sunset=" + sunset_date;
}
