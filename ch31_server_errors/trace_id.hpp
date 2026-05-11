#pragma once
#include <string>

// Generate a unique trace ID: 32 lowercase hexadecimal characters,
// e.g. "a3f2b1c0d4e5f6a7b8c9d0e1f2a3b4c5".
// Uses /dev/urandom without external dependencies.
std::string generate_trace_id();

// Validate that a string is a valid trace ID (32 lowercase hex chars).
bool is_valid_trace_id(const std::string &id);
