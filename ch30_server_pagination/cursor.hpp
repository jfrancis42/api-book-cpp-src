#pragma once
#include <string>
#include <optional>

// Opaque cursor encoding/decoding for cursor-based pagination.
// The cursor carries the last-seen id as an opaque base64url string.
// Callers never see the raw integer — they get a cursor token they pass
// back verbatim as ?cursor=<token>.

std::string encode_cursor(int last_id);
std::optional<int> decode_cursor(const std::string &token);
