#pragma once
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

// ---------------------------------------------------------------------------
// A single cached response
// ---------------------------------------------------------------------------
struct CachedResponse {
    std::string body;
    std::optional<std::string> etag;
    std::optional<std::string> last_modified;
};

// ---------------------------------------------------------------------------
// ResponseCache
//
// Maps URL -> CachedResponse. Thread safety is not provided; add a mutex
// if the cache is shared across threads.
// ---------------------------------------------------------------------------
class ResponseCache {
public:
    // Return cached entry for this URL, if any.
    const CachedResponse* find(const std::string& url) const;

    // Store a new or updated entry.
    void put(const std::string& url, CachedResponse entry);

    // Remove an entry.
    void evict(const std::string& url);

    // Number of cached entries.
    std::size_t size() const { return store_.size(); }

    // Clear everything.
    void clear() { store_.clear(); }

private:
    std::unordered_map<std::string, CachedResponse> store_;
};

// ---------------------------------------------------------------------------
// Header helpers
// ---------------------------------------------------------------------------

// Extract ETag from a response header list (case-insensitive header name).
std::optional<std::string> extract_etag(
    const std::vector<std::pair<std::string, std::string>>& headers);

// Extract Last-Modified from response headers.
std::optional<std::string> extract_last_modified(
    const std::vector<std::pair<std::string, std::string>>& headers);
