#pragma once
#include <optional>
#include <stdexcept>
#include <string>

// Load KEY=VALUE pairs from a .env file into the process environment.
// Existing environment variables are NOT overwritten.
// Silent no-op if the file does not exist.
void load_dotenv(const std::string& path = ".env");

// Return the value of an environment variable, or throw if it is not set.
std::string require_env(const std::string& name);

// Return the value of an environment variable, or the given default.
std::string require_env(const std::string& name, const std::string& default_val);

// Return the value of an environment variable, or std::nullopt.
std::optional<std::string> get_env(const std::string& name);
