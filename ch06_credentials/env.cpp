#include "env.hpp"
#include <cstdlib>
#include <fstream>
#include <stdexcept>

namespace {

// Strip optional surrounding quotes from a value string.
std::string strip_quotes(std::string s) {
    if (s.size() >= 2 &&
        ((s.front() == '"' && s.back() == '"') ||
         (s.front() == '\'' && s.back() == '\'')))
        return s.substr(1, s.size() - 2);
    return s;
}

} // namespace

void load_dotenv(const std::string& path) {
    std::ifstream file(path);
    if (!file) return;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;

        std::string key   = line.substr(0, eq);
        std::string value = strip_quotes(line.substr(eq + 1));

        // Existing env vars take precedence over .env
        if (!std::getenv(key.c_str()))
            setenv(key.c_str(), value.c_str(), 0);
    }
}

std::string require_env(const std::string& name) {
    const char* val = std::getenv(name.c_str());
    if (!val || val[0] == '\0')
        throw std::runtime_error("Environment variable not set: " + name);
    return val;
}

std::string require_env(const std::string& name, const std::string& default_val) {
    const char* val = std::getenv(name.c_str());
    if (!val || val[0] == '\0') return default_val;
    return val;
}

std::optional<std::string> get_env(const std::string& name) {
    const char* val = std::getenv(name.c_str());
    if (!val || val[0] == '\0') return std::nullopt;
    return val;
}
