#pragma once
#include <string>
#include <vector>
#include <utility>

// URL-encode a single string (percent-encode all reserved characters).
std::string url_encode(const std::string& s);

// Build a query string from key-value pairs: "key1=val1&key2=val2"
// Both keys and values are URL-encoded.
std::string build_query(const std::vector<std::pair<std::string, std::string>>& params);

// Append a query string to a base URL.
// If params is empty, returns base unchanged.
std::string append_query(const std::string& base,
                         const std::vector<std::pair<std::string, std::string>>& params);
