#pragma once
#include <chrono>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

// Thread-safe LRU cache with TTL eviction.
// K must be hashable; V must be copyable.
template <typename K, typename V>
class InMemoryCache {
public:
    explicit InMemoryCache(std::size_t max_size,
                           std::chrono::seconds ttl)
        : max_size_(max_size), ttl_(ttl)
    {}

    // Insert or update a value.
    void put(const K &key, V value) {
        std::lock_guard<std::mutex> lk(mu_);
        evict_expired_locked();
        auto it = map_.find(key);
        if (it != map_.end()) {
            // Update existing entry
            lru_.erase(it->second.lru_it);
            map_.erase(it);
        } else if (map_.size() >= max_size_) {
            // Evict LRU entry
            const K &oldest = lru_.back();
            map_.erase(oldest);
            lru_.pop_back();
        }
        lru_.push_front(key);
        auto expiry = std::chrono::steady_clock::now() + ttl_;
        map_.emplace(key, Entry{lru_.begin(), std::move(value), expiry});
    }

    // Retrieve a value. Returns nullopt if missing or expired.
    std::optional<V> get(const K &key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
        if (std::chrono::steady_clock::now() > it->second.expiry) {
            lru_.erase(it->second.lru_it);
            map_.erase(it);
            return std::nullopt;
        }
        // Move to front (most-recently used)
        lru_.splice(lru_.begin(), lru_, it->second.lru_it);
        it->second.lru_it = lru_.begin();
        return it->second.value;
    }

    // Remove a key if present.
    void remove(const K &key) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(key);
        if (it == map_.end()) return;
        lru_.erase(it->second.lru_it);
        map_.erase(it);
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return map_.size();
    }

private:
    void evict_expired_locked() {
        auto now = std::chrono::steady_clock::now();
        // Scan from back (LRU end) and remove expired entries
        for (auto it = lru_.end(); it != lru_.begin(); ) {
            --it;
            auto mit = map_.find(*it);
            if (mit != map_.end() && now > mit->second.expiry) {
                map_.erase(mit);
                it = lru_.erase(it);
            }
        }
    }

    using LruList = std::list<K>;
    using LruIt   = typename LruList::iterator;

    struct Entry {
        LruIt                                   lru_it;
        V                                       value;
        std::chrono::steady_clock::time_point   expiry;
    };

    std::size_t        max_size_;
    std::chrono::seconds ttl_;
    LruList            lru_;
    std::unordered_map<K, Entry> map_;
    mutable std::mutex mu_;
};
