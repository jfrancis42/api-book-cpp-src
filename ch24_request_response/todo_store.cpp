#include "todo_store.hpp"
#include <algorithm>

Todo TodoStore::create(std::string text)
{
    std::lock_guard lock(mutex_);
    Todo t;
    t.id   = next_id_++;
    t.text = std::move(text);
    t.done = false;
    todos_.push_back(t);
    return t;
}

std::vector<Todo> TodoStore::list() const
{
    std::lock_guard lock(mutex_);
    return todos_;
}

std::optional<Todo> TodoStore::find(int id) const
{
    std::lock_guard lock(mutex_);
    for (const auto &t : todos_) {
        if (t.id == id) return t;
    }
    return std::nullopt;
}

bool TodoStore::remove(int id)
{
    std::lock_guard lock(mutex_);
    auto it = std::find_if(todos_.begin(), todos_.end(),
                           [id](const Todo &t) { return t.id == id; });
    if (it == todos_.end()) return false;
    todos_.erase(it);
    return true;
}
