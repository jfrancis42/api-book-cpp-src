#include "path_utils.hpp"
#include <sstream>

std::vector<std::string> split_path(const std::string &path)
{
    std::vector<std::string> segments;
    std::istringstream stream(path);
    std::string seg;
    while (std::getline(stream, seg, '/')) {
        if (!seg.empty()) segments.push_back(seg);
    }
    return segments;
}

std::optional<std::unordered_map<std::string, std::string>>
match_path(const std::string &pattern, const std::string &path)
{
    auto pat_segs  = split_path(pattern);
    auto path_segs = split_path(path);

    if (pat_segs.size() != path_segs.size()) return std::nullopt;

    std::unordered_map<std::string, std::string> params;
    for (std::size_t i = 0; i < pat_segs.size(); ++i) {
        const auto &p = pat_segs[i];
        if (p.size() >= 2 && p.front() == '{' && p.back() == '}') {
            // Variable segment — extract name and bind value.
            std::string name = p.substr(1, p.size() - 2);
            params[name] = path_segs[i];
        } else if (p != path_segs[i]) {
            return std::nullopt;
        }
    }
    return params;
}
