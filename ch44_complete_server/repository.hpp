#pragma once
#include "domain.hpp"
#include <map>
#include <mutex>
#include <atomic>
#include <algorithm>
#include <string>
#include <optional>

// ---- In-memory repositories (repository layer) --------------------------

class UserRepository {
public:
    int create(const std::string &username, const std::string &email,
               const std::string &password_hash) {
        std::lock_guard<std::mutex> lk(mu_);
        int id = ++next_id_;
        users_[id] = User{id, username, email, password_hash};
        return id;
    }

    std::optional<User> find_by_id(int id) const {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = users_.find(id);
        if (it == users_.end()) return std::nullopt;
        return it->second;
    }

    std::optional<User> find_by_username(const std::string &username) const {
        std::lock_guard<std::mutex> lk(mu_);
        for (const auto &kv : users_)
            if (kv.second.username == username) return kv.second;
        return std::nullopt;
    }

    std::vector<User> list_all() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<User> out;
        for (const auto &kv : users_) out.push_back(kv.second);
        return out;
    }

    bool remove(int id) {
        std::lock_guard<std::mutex> lk(mu_);
        return users_.erase(id) > 0;
    }

    void clear() {
        std::lock_guard<std::mutex> lk(mu_);
        users_.clear(); next_id_ = 0;
    }

private:
    mutable std::mutex   mu_;
    std::map<int, User>  users_;
    std::atomic<int>     next_id_{0};
};

class RepoRepository {
public:
    int create(int owner_id, const std::string &name,
               const std::string &desc, bool is_private) {
        std::lock_guard<std::mutex> lk(mu_);
        int id = ++next_id_;
        repos_[id] = Repo{id, owner_id, name, desc, is_private};
        return id;
    }

    std::optional<Repo> find_by_id(int id) const {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = repos_.find(id);
        if (it == repos_.end()) return std::nullopt;
        return it->second;
    }

    std::vector<Repo> list_by_owner(int owner_id) const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<Repo> out;
        for (const auto &kv : repos_)
            if (kv.second.owner_id == owner_id) out.push_back(kv.second);
        return out;
    }

    std::vector<Repo> search(const std::string &query) const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<Repo> out;
        for (const auto &kv : repos_) {
            const auto &r = kv.second;
            if (!r.is_private &&
                (r.name.find(query) != std::string::npos ||
                 r.description.find(query) != std::string::npos))
                out.push_back(r);
        }
        return out;
    }

    bool remove(int id) {
        std::lock_guard<std::mutex> lk(mu_);
        return repos_.erase(id) > 0;
    }

    void clear() {
        std::lock_guard<std::mutex> lk(mu_);
        repos_.clear(); next_id_ = 0;
    }

private:
    mutable std::mutex   mu_;
    std::map<int, Repo>  repos_;
    std::atomic<int>     next_id_{0};
};

class IssueRepository {
public:
    int create(int repo_id, int author_id,
               const std::string &title, const std::string &body) {
        std::lock_guard<std::mutex> lk(mu_);
        int id = ++next_id_;
        issues_[id] = Issue{id, repo_id, author_id, title, body, "open"};
        return id;
    }

    std::optional<Issue> find_by_id(int id) const {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = issues_.find(id);
        if (it == issues_.end()) return std::nullopt;
        return it->second;
    }

    std::vector<Issue> list_by_repo(int repo_id) const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<Issue> out;
        for (const auto &kv : issues_)
            if (kv.second.repo_id == repo_id) out.push_back(kv.second);
        return out;
    }

    bool close(int id) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = issues_.find(id);
        if (it == issues_.end()) return false;
        it->second.state = "closed";
        return true;
    }

    bool remove(int id) {
        std::lock_guard<std::mutex> lk(mu_);
        return issues_.erase(id) > 0;
    }

    void clear() {
        std::lock_guard<std::mutex> lk(mu_);
        issues_.clear(); next_id_ = 0;
    }

private:
    mutable std::mutex    mu_;
    std::map<int, Issue>  issues_;
    std::atomic<int>      next_id_{0};
};

// ---- Singleton global stores --------------------------------------------
inline UserRepository  &user_repo()  { static UserRepository  r; return r; }
inline RepoRepository  &repo_repo()  { static RepoRepository  r; return r; }
inline IssueRepository &issue_repo() { static IssueRepository r; return r; }
