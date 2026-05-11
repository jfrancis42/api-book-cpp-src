#pragma once
#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>
#include <list>
#include <memory>
#include <cstdint>

// Token-bucket rate limiter (thread-safe).
// capacity:   max tokens in bucket
// rate_per_s: tokens added per second
class RateLimiter {
public:
    RateLimiter(double capacity, double rate_per_s)
        : capacity_(capacity), rate_(rate_per_s),
          tokens_(capacity),
          last_(std::chrono::steady_clock::now())
    {}

    // Non-copyable (contains mutex), but moveable if needed
    RateLimiter(const RateLimiter&) = delete;
    RateLimiter& operator=(const RateLimiter&) = delete;

    // Returns true if the request is allowed (consumes 1 token).
    bool allow() {
        std::lock_guard<std::mutex> lk(mu_);
        refill();
        if (tokens_ >= 1.0) { tokens_ -= 1.0; return true; }
        return false;
    }

    // Seconds until next token available (0 if allow() would succeed).
    double retry_after_s() {
        std::lock_guard<std::mutex> lk(mu_);
        refill();
        if (tokens_ >= 1.0) return 0.0;
        return (1.0 - tokens_) / rate_;
    }

private:
    void refill() {
        auto now  = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - last_).count();
        last_     = now;
        tokens_   = std::min(capacity_, tokens_ + dt * rate_);
    }

    double      capacity_;
    double      rate_;
    double      tokens_;
    std::chrono::steady_clock::time_point last_;
    std::mutex  mu_;
};

// -----------------------------------------------------------------------
// Sliding-window counter (fixed window, not internally thread-safe;
// callers must synchronise via their own mutex).
// -----------------------------------------------------------------------
class SlidingWindowLimiter {
public:
    explicit SlidingWindowLimiter(std::int64_t max_per_window,
                                  std::chrono::seconds window = std::chrono::seconds{1})
        : max_(max_per_window), window_(window)
    {}

    bool allow() {
        auto now = std::chrono::steady_clock::now();
        // Evict stale entries
        while (!times_.empty() &&
               now - times_.front() >= window_)
            times_.pop_front();
        if (static_cast<std::int64_t>(times_.size()) >= max_)
            return false;
        times_.push_back(now);
        return true;
    }

private:
    std::int64_t                                        max_;
    std::chrono::seconds                                window_;
    std::list<std::chrono::steady_clock::time_point>   times_;
};

// -----------------------------------------------------------------------
// Per-IP rate limiter with LRU eviction (capacity: max_entries IPs).
// RateLimiter is not copyable, so we store shared_ptr<RateLimiter>.
// -----------------------------------------------------------------------
class PerIpLimiter {
public:
    explicit PerIpLimiter(std::size_t max_entries = 10000,
                          double bucket_cap = 10.0,
                          double rate_per_s = 1.0)
        : max_entries_(max_entries),
          bucket_cap_(bucket_cap),
          rate_per_s_(rate_per_s)
    {}

    // Returns true if this IP is allowed.
    bool allow(const std::string &ip) {
        std::lock_guard<std::mutex> lk(mu_);
        return touch(ip).allow();
    }

    // Seconds until next token for this IP.
    double retry_after_s(const std::string &ip) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = map_.find(ip);
        if (it == map_.end()) return 0.0;
        return it->second.limiter->retry_after_s();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return map_.size();
    }

private:
    using LruList = std::list<std::string>;
    using LruIt   = LruList::iterator;

    struct Entry {
        LruIt                       lru_it;
        std::shared_ptr<RateLimiter> limiter;
    };

    RateLimiter &touch(const std::string &ip) {
        auto it = map_.find(ip);
        if (it != map_.end()) {
            lru_.splice(lru_.begin(), lru_, it->second.lru_it);
            return *it->second.limiter;
        }
        // Evict LRU if at capacity
        if (map_.size() >= max_entries_) {
            const std::string oldest = lru_.back();
            map_.erase(oldest);
            lru_.pop_back();
        }
        lru_.push_front(ip);
        auto limiter = std::make_shared<RateLimiter>(bucket_cap_, rate_per_s_);
        map_.emplace(ip, Entry{lru_.begin(), limiter});
        return *limiter;
    }

    std::size_t              max_entries_;
    double                   bucket_cap_;
    double                   rate_per_s_;
    LruList                  lru_;
    std::unordered_map<std::string, Entry> map_;
    mutable std::mutex       mu_;
};
