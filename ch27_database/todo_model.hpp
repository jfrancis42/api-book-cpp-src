#pragma once
#include <string>
#include <optional>

struct TodoRow {
    int         id{};
    std::string text;
    bool        done{false};
    std::string created_at; // ISO-8601 from DB
};
