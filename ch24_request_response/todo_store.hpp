#pragma once
#include <string>
#include <vector>
#include <optional>
#include <mutex>
#include <atomic>

struct Todo {
    int id{};
    std::string text;
    bool done{false};
};

// Thread-safe in-memory store for todos.
class TodoStore {
public:
    Todo create(std::string text);
    std::vector<Todo> list() const;
    std::optional<Todo> find(int id) const;
    bool remove(int id);

private:
    mutable std::mutex mutex_;
    std::vector<Todo> todos_;
    std::atomic<int> next_id_{1};
};
