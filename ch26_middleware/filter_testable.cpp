#include "filter_testable.hpp"
#include <string_view>

thread_local LogRecord last_log{};

bool is_valid_bearer(const std::string &header_value)
{
    constexpr std::string_view prefix = "Bearer ";
    if (header_value.size() <= prefix.size()) return false;
    if (header_value.substr(0, prefix.size()) != prefix) return false;
    std::string token = header_value.substr(prefix.size());
    return !token.empty();
}

std::string cors_origin(const std::string &origin)
{
    return origin.empty() ? "*" : origin;
}

void record_log(const std::string &method, const std::string &path)
{
    last_log.method = method;
    last_log.path   = path;
}
