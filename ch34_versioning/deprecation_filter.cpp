#include "deprecation_filter.hpp"
#include "version_router.hpp"
#include <drogon/HttpResponse.h>

void DeprecationFilter::doFilter(const drogon::HttpRequestPtr &req,
                                 drogon::FilterCallback &&stop,
                                 drogon::FilterChainCallback &&next)
{
    // Capture the callback to wrap the response
    auto wrap = [stop = std::move(stop)](const drogon::HttpResponsePtr &resp) mutable {
        (void)stop;
        // We pass through; headers are added after routing
    };
    (void)wrap;

    std::string version = resolve_version(req);

    // Wrap the next-callback to add deprecation headers after response is built
    auto nextWithHeaders = [next = std::move(next), version]() mutable {
        next();
    };

    // For v1 routes, inject deprecation headers via response hook
    if (version == "v1") {
        // Store deprecation info in attributes for use by response hooks
        req->getAttributes()->insert("deprecated", true);
        req->getAttributes()->insert("sunset", std::string{"2025-12-31"});
    }

    nextWithHeaders();
}
