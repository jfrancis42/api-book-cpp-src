#include "todo_store.hpp"

Todo *TodoStore::find_locked(int id)
{
    for (auto &t : todos_) {
        if (t.id == id) return &t;
    }
    return nullptr;
}

Todo TodoStore::create(std::string text)
{
    std::lock_guard lock(mutex_);
    Todo t{next_id_++, std::move(text), false};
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

std::optional<Todo> TodoStore::replace(int id, std::string text, bool done)
{
    std::lock_guard lock(mutex_);
    auto *t = find_locked(id);
    if (!t) return std::nullopt;
    t->text = std::move(text);
    t->done = done;
    return *t;
}

std::optional<Todo> TodoStore::patch(int id,
                                      std::optional<std::string> text,
                                      std::optional<bool> done)
{
    std::lock_guard lock(mutex_);
    auto *t = find_locked(id);
    if (!t) return std::nullopt;
    if (text) t->text = std::move(*text);
    if (done) t->done = *done;
    return *t;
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
