#pragma once
#include <curl/curl.h>
#include <mutex>
#include <vector>
#include <stdexcept>
#include <cstddef>

class ConnectionPool {
public:
    explicit ConnectionPool(std::size_t max_size = 8);
    ~ConnectionPool();

    ConnectionPool(const ConnectionPool&) = delete;
    ConnectionPool& operator=(const ConnectionPool&) = delete;

    CURL* acquire();
    void release(CURL* handle);
    std::size_t idle_count() const;

private:
    const std::size_t max_size_;
    mutable std::mutex mutex_;
    std::vector<CURL*> pool_;
};
