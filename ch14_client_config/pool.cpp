#include "pool.hpp"
#include <stdexcept>

ConnectionPool::ConnectionPool(std::size_t max_size)
    : max_size_(max_size) {
    if (max_size == 0)
        throw std::invalid_argument("ConnectionPool: max_size must be > 0");
}

ConnectionPool::~ConnectionPool() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (CURL* h : pool_) {
        curl_easy_cleanup(h);
    }
    pool_.clear();
}

CURL* ConnectionPool::acquire() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!pool_.empty()) {
        CURL* h = pool_.back();
        pool_.pop_back();
        // Reset all options before reuse so previous request's settings don't leak
        curl_easy_reset(h);
        return h;
    }
    // Pool is empty: create a fresh handle
    CURL* h = curl_easy_init();
    if (!h) throw std::runtime_error("curl_easy_init failed");
    return h;
}

void ConnectionPool::release(CURL* handle) {
    if (!handle) return;
    std::lock_guard<std::mutex> lock(mutex_);
    if (pool_.size() < max_size_) {
        pool_.push_back(handle);
    } else {
        // Pool is full: just clean it up
        curl_easy_cleanup(handle);
    }
}

std::size_t ConnectionPool::idle_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return pool_.size();
}
