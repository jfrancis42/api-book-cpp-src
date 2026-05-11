#include "http_cache.hpp"

const CachedResponse* ResponseCache::find(const std::string& url) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = store_.find(url);
    return (it != store_.end()) ? &it->second : nullptr;
}

void ResponseCache::put(const std::string& url, CachedResponse entry) {
    std::lock_guard<std::mutex> lock(mutex_);
    store_[url] = std::move(entry);
}

void ResponseCache::evict(const std::string& url) {
    std::lock_guard<std::mutex> lock(mutex_);
    store_.erase(url);
}

std::size_t ResponseCache::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return store_.size();
}

void ResponseCache::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    store_.clear();
}

std::optional<std::string> extract_header(
        const std::vector<std::pair<std::string, std::string>>& headers,
        const std::string& name) {
    for (const auto& [n, v] : headers)
        if (n == name) return v;
    return std::nullopt;
}
