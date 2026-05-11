#pragma once
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include <mutex>

struct CachedResponse {
    std::string body;
    std::optional<std::string> etag;
    std::optional<std::string> last_modified;
};

class ResponseCache {
public:
    const CachedResponse* find(const std::string& url) const;
    void put(const std::string& url, CachedResponse entry);
    void evict(const std::string& url);
    std::size_t size() const;
    void clear();

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, CachedResponse> store_;
};

std::optional<std::string> extract_header(
    const std::vector<std::pair<std::string, std::string>>& headers,
    const std::string& name);
