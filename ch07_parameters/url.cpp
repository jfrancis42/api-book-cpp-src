#include "url.hpp"
#include <curl/curl.h>
#include <sstream>

std::string url_encode(const std::string& s) {
    // curl_easy_escape requires a handle; nullptr works for encoding only.
    char* encoded = curl_easy_escape(nullptr, s.c_str(),
                                     static_cast<int>(s.size()));
    if (!encoded) return s;
    std::string result(encoded);
    curl_free(encoded);
    return result;
}

std::string build_query(const std::vector<std::pair<std::string, std::string>>& params) {
    std::ostringstream oss;
    bool first = true;
    for (const auto& [key, val] : params) {
        if (!first) oss << '&';
        oss << url_encode(key) << '=' << url_encode(val);
        first = false;
    }
    return oss.str();
}

std::string append_query(const std::string& base,
                         const std::vector<std::pair<std::string, std::string>>& params) {
    if (params.empty()) return base;
    return base + '?' + build_query(params);
}
