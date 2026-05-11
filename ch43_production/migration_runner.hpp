#pragma once
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
#include <stdexcept>
#include <algorithm>
#include <regex>

// SQL migration entry
struct Migration {
    std::string version;   // e.g. "001", "002"
    std::string name;      // e.g. "create_users"
    std::string sql;       // full SQL content
    std::string filename;
};

// Parse the migration version prefix from a filename like "001_create_users.sql"
inline std::string migration_version(const std::string &filename)
{
    static const std::regex re(R"(^(\d+)_)");
    std::smatch m;
    if (std::regex_search(filename, m, re))
        return m[1].str();
    return "";
}

// Collect and sort .sql files from a directory.
inline std::vector<std::string> collect_migrations(const std::string &dir)
{
    std::vector<std::string> files;
    if (!std::filesystem::exists(dir)) return files;

    for (const auto &entry : std::filesystem::directory_iterator(dir)) {
        if (entry.path().extension() == ".sql")
            files.push_back(entry.path().filename().string());
    }
    std::sort(files.begin(), files.end());
    return files;
}

// Determine which migrations are pending (not in already_run).
inline std::vector<std::string> pending_migrations(
    const std::vector<std::string> &all_files,
    const std::vector<std::string> &already_run)
{
    std::vector<std::string> pending;
    for (const auto &f : all_files) {
        bool found = std::find(already_run.begin(), already_run.end(), f)
                     != already_run.end();
        if (!found) pending.push_back(f);
    }
    return pending;
}

// Startup check: validate that required environment variables are set.
struct StartupCheck {
    std::string var;
    bool        found{false};
    std::string value;
};

inline std::vector<StartupCheck> check_env_vars(
    const std::vector<std::string> &required_vars)
{
    std::vector<StartupCheck> results;
    for (const auto &var : required_vars) {
        StartupCheck check;
        check.var = var;
        const char *val = std::getenv(var.c_str());
        check.found = (val != nullptr && val[0] != '\0');
        if (check.found) check.value = val;
        results.push_back(check);
    }
    return results;
}

inline bool all_env_vars_present(const std::vector<StartupCheck> &checks)
{
    for (const auto &c : checks)
        if (!c.found) return false;
    return true;
}
