#pragma once
#include <string>
#include <optional>
#include <vector>
#include <unordered_map>

// Extract named path parameters from a URL path given a pattern.
// Pattern segments surrounded with {} are variable names.
// e.g. pattern="/api/v1/users/{username}/repos/{repo}"
//      path   ="/api/v1/users/torvalds/repos/linux"
// returns {{"username","torvalds"},{"repo","linux"}}
// Returns nullopt if the path doesn't match the pattern.
std::optional<std::unordered_map<std::string, std::string>>
match_path(const std::string &pattern, const std::string &path);

// Split a path on '/' into segments, dropping empty leading segment.
std::vector<std::string> split_path(const std::string &path);
