#pragma once
#include <string>
#include <vector>
#include <cstdint>

// RFC 4648 §5 base64url encoding (URL-safe, no padding).
std::string base64url_encode(const std::uint8_t *data, std::size_t len);
std::string base64url_encode(const std::string &s);

// Returns decoded bytes, or empty vector on error.
std::vector<std::uint8_t> base64url_decode(const std::string &s);

// Decode directly to string (for JSON payloads).
// Returns empty string on error.
std::string base64url_decode_str(const std::string &s);
