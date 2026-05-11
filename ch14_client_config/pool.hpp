#pragma once
#include <curl/curl.h>
#include <mutex>
#include <vector>
#include <stdexcept>
#include <cstddef>

// ---------------------------------------------------------------------------
// ConnectionPool
//
// Manages a pool of reusable CURL* easy handles. Acquiring a handle from
// the pool avoids repeated curl_easy_init / curl_easy_cleanup overhead
// and—when combined with connection reuse—keeps the underlying TCP connection
// alive between requests to the same host.
//
// Thread-safe: acquire() and release() are protected by a mutex.
// Handles that were never released are cleaned up in the destructor.
// ---------------------------------------------------------------------------
class ConnectionPool {
public:
    // max_size: maximum number of handles kept in the pool.
    // Handles beyond this count are cleaned up immediately on release().
    explicit ConnectionPool(std::size_t max_size = 8);
    ~ConnectionPool();

    ConnectionPool(const ConnectionPool&) = delete;
    ConnectionPool& operator=(const ConnectionPool&) = delete;

    // Borrow a handle from the pool (or create a new one if the pool is empty).
    // The caller must call release() when done.
    CURL* acquire();

    // Return a handle to the pool. If the pool is at capacity, the handle
    // is cleaned up rather than stored.
    void release(CURL* handle);

    // Number of handles currently idle in the pool.
    std::size_t idle_count() const;

private:
    const std::size_t max_size_;
    mutable std::mutex mutex_;
    std::vector<CURL*> pool_;
};
