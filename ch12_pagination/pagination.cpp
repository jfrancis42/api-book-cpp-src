#include "pagination.hpp"
#include <sstream>

// ---------------------------------------------------------------------------
// parse_link_header
//
// Parses the Link header format used by GitHub:
//   <URL>; rel="next", <URL>; rel="last"
//
// The format is defined in RFC 8288. We implement enough to handle GitHub's
// actual output, which is well-structured (no exotic extensions).
// ---------------------------------------------------------------------------
LinkHeader parse_link_header(const std::string& header_value) {
    LinkHeader result;
    if (header_value.empty()) return result;

    // Split on commas that are outside angle brackets
    // GitHub's URLs don't contain commas, so a simple split works here
    std::vector<std::string> parts;
    {
        std::string part;
        int depth = 0;
        for (char c : header_value) {
            if (c == '<') { ++depth; part += c; }
            else if (c == '>') { --depth; part += c; }
            else if (c == ',' && depth == 0) {
                // Trim whitespace
                const auto s = part.find_first_not_of(" \t");
                if (s != std::string::npos) parts.push_back(part.substr(s));
                part.clear();
            } else {
                part += c;
            }
        }
        const auto s = part.find_first_not_of(" \t");
        if (s != std::string::npos) parts.push_back(part.substr(s));
    }

    for (const auto& p : parts) {
        // Find the URL in angle brackets
        const auto url_start = p.find('<');
        const auto url_end   = p.find('>');
        if (url_start == std::string::npos || url_end == std::string::npos)
            continue;
        const std::string url = p.substr(url_start + 1, url_end - url_start - 1);

        // Find rel="..."
        const std::string rel_prefix = "rel=\"";
        const auto rel_pos = p.find(rel_prefix, url_end);
        if (rel_pos == std::string::npos) continue;
        const auto rel_start = rel_pos + rel_prefix.size();
        const auto rel_end   = p.find('"', rel_start);
        if (rel_end == std::string::npos) continue;
        const std::string rel = p.substr(rel_start, rel_end - rel_start);

        if (rel == "next")  result.next  = url;
        else if (rel == "prev")  result.prev  = url;
        else if (rel == "last")  result.last  = url;
        else if (rel == "first") result.first = url;
    }

    return result;
}
