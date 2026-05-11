#pragma once
// Pure logic extracted from filters so tests don't need a live Drogon event loop.
#include <string>

// Returns true when the Authorization header value is a valid Bearer token
// (non-empty string after "Bearer ").
bool is_valid_bearer(const std::string &header_value);

// Build the CORS header value for the given origin.
// Returns "*" when origin is empty, otherwise echoes the origin.
std::string cors_origin(const std::string &origin);

struct LogRecord {
    std::string method;
    std::string path;
};

// Simple synchronous call log for tests.
extern thread_local LogRecord last_log;
void record_log(const std::string &method, const std::string &path);
