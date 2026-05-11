#pragma once
#include <string>
#include <vector>
#include <optional>
#include <mutex>
#include <atomic>
#include <algorithm>

struct Todo {
    int id{};
    std::string text;
    bool done{false};
};

class TodoStore {
public:
    Todo       create(std::string text);
    std::vector<Todo> list() const;
    std::optional<Todo> find(int id) const;
    // Full replacement (PUT): replaces text and done. Returns nullopt if missing.
    std::optional<Todo> replace(int id, std::string text, bool done);
    // Partial update (PATCH): updates only provided fields. Returns nullopt if missing.
    std::optional<Todo> patch(int id,
                               std::optional<std::string> text,
                               std::optional<bool> done);
    bool remove(int id);   // DELETE — idempotent (returns false if absent)

private:
    mutable std::mutex mutex_;
    std::vector<Todo> todos_;
    std::atomic<int> next_id_{1};

    // Internal helper — must be called under lock.
    Todo *find_locked(int id);
};
