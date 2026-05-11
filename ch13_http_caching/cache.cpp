#include "cache.hpp"
#include <algorithm>
#include <cctype>

// ---------------------------------------------------------------------------
// ResponseCache
// ---------------------------------------------------------------------------
const CachedResponse* ResponseCache::find(const std::string& url) const {
    const auto it = store_.find(url);
    if (it == store_.end()) return nullptr;
    return &it->second;
}

void ResponseCache::put(const std::string& url, CachedResponse entry) {
    store_.insert_or_assign(url, std::move(entry));
}

void ResponseCache::evict(const std::string& url) {
    store_.erase(url);
}

// ---------------------------------------------------------------------------
// Header helpers
// ---------------------------------------------------------------------------
namespace {
std::string to_lower(std::string s) {
    for (auto& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::optional<std::string> find_header(
        const std::vector<std::pair<std::string, std::string>>& headers,
        const std::string& name_lower) {
    for (const auto& [n, v] : headers) {
        if (to_lower(n) == name_lower) return v;
    }
    return std::nullopt;
}
} // namespace

std::optional<std::string> extract_etag(
        const std::vector<std::pair<std::string, std::string>>& headers) {
    return find_header(headers, "etag");
}

std::optional<std::string> extract_last_modified(
        const std::vector<std::pair<std::string, std::string>>& headers) {
    return find_header(headers, "last-modified");
}
