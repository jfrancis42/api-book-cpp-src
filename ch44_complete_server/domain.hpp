#pragma once
#include <string>
#include <vector>
#include <optional>
#include <cstdint>
#include <chrono>

// ---- Domain entities ----------------------------------------------------

struct User {
    int         id{};
    std::string username;
    std::string email;
    std::string password_hash; // bcrypt or sha256 for demo
};

struct Repo {
    int         id{};
    int         owner_id{};
    std::string name;
    std::string description;
    bool        is_private{false};
};

struct Issue {
    int         id{};
    int         repo_id{};
    int         author_id{};
    std::string title;
    std::string body;
    std::string state;  // "open" | "closed"
};

// ---- Pagination ---------------------------------------------------------

struct PageParams {
    int page{1};
    int per_page{20};
    int offset() const { return (page - 1) * per_page; }
};

template <typename T>
struct Page {
    std::vector<T> items;
    int            total{};
    int            page{};
    int            per_page{};
    int            total_pages{};
};

// ---- Error type ---------------------------------------------------------

struct ApiError {
    int         status_code{};
    std::string message;
    std::string code;   // machine-readable error code
};
