#pragma once
#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include <json/value.h>
#include <json/reader.h>
#include <map>
#include <mutex>
#include <atomic>
#include <string>

// In-memory Todo store shared by all controllers
struct Todo {
    int         id{};
    std::string title;
    bool        done{false};
};

class TodoStore {
public:
    int create(const std::string &title) {
        std::lock_guard<std::mutex> lk(mu_);
        int id = ++next_id_;
        items_[id] = Todo{id, title, false};
        return id;
    }

    std::optional<Todo> get(int id) const {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = items_.find(id);
        if (it == items_.end()) return std::nullopt;
        return it->second;
    }

    bool update(int id, const std::string &title, bool done) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = items_.find(id);
        if (it == items_.end()) return false;
        it->second.title = title;
        it->second.done  = done;
        return true;
    }

    bool remove(int id) {
        std::lock_guard<std::mutex> lk(mu_);
        return items_.erase(id) > 0;
    }

    std::vector<Todo> list() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<Todo> out;
        out.reserve(items_.size());
        for (const auto &kv : items_) out.push_back(kv.second);
        return out;
    }

    void clear() {
        std::lock_guard<std::mutex> lk(mu_);
        items_.clear();
        next_id_ = 0;
    }

private:
    mutable std::mutex       mu_;
    std::map<int, Todo>      items_;
    std::atomic<int>         next_id_{0};
};

inline Json::Value todo_to_json(const Todo &t)
{
    Json::Value v;
    v["id"]    = t.id;
    v["title"] = t.title;
    v["done"]  = t.done;
    return v;
}

inline TodoStore &global_store()
{
    static TodoStore store;
    return store;
}

class TodoController : public drogon::HttpController<TodoController> {
public:
    void list(const drogon::HttpRequestPtr &,
              std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        auto todos = global_store().list();
        Json::Value arr(Json::arrayValue);
        for (const auto &t : todos) arr.append(todo_to_json(t));
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(arr)));
    }

    void create(const drogon::HttpRequestPtr &req,
                std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        auto json = req->getJsonObject();
        if (!json || !(*json).isMember("title")) {
            Json::Value err; err["error"] = "title required";
            auto r = drogon::HttpResponse::newHttpJsonResponse(std::move(err));
            r->setStatusCode(drogon::k400BadRequest);
            cb(r); return;
        }
        int id = global_store().create((*json)["title"].asString());
        auto todo = global_store().get(id);
        auto resp = drogon::HttpResponse::newHttpJsonResponse(todo_to_json(*todo));
        resp->setStatusCode(drogon::k201Created);
        cb(resp);
    }

    void getOne(const drogon::HttpRequestPtr &req,
                std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                int id)
    {
        auto todo = global_store().get(id);
        if (!todo) {
            Json::Value err; err["error"] = "not found";
            auto r = drogon::HttpResponse::newHttpJsonResponse(std::move(err));
            r->setStatusCode(drogon::k404NotFound);
            cb(r); return;
        }
        cb(drogon::HttpResponse::newHttpJsonResponse(todo_to_json(*todo)));
    }

    void update(const drogon::HttpRequestPtr &req,
                std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                int id)
    {
        auto json = req->getJsonObject();
        if (!json) {
            Json::Value err; err["error"] = "body required";
            auto r = drogon::HttpResponse::newHttpJsonResponse(std::move(err));
            r->setStatusCode(drogon::k400BadRequest);
            cb(r); return;
        }
        std::string title = (*json).get("title", "").asString();
        bool done = (*json).get("done", false).asBool();
        if (!global_store().update(id, title, done)) {
            Json::Value err; err["error"] = "not found";
            auto r = drogon::HttpResponse::newHttpJsonResponse(std::move(err));
            r->setStatusCode(drogon::k404NotFound);
            cb(r); return;
        }
        auto todo = global_store().get(id);
        cb(drogon::HttpResponse::newHttpJsonResponse(todo_to_json(*todo)));
    }

    void del(const drogon::HttpRequestPtr &,
             std::function<void(const drogon::HttpResponsePtr &)> &&cb,
             int id)
    {
        if (!global_store().remove(id)) {
            Json::Value err; err["error"] = "not found";
            auto r = drogon::HttpResponse::newHttpJsonResponse(std::move(err));
            r->setStatusCode(drogon::k404NotFound);
            cb(r); return;
        }
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::k204NoContent);
        cb(resp);
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(TodoController::list,   "/todos",     drogon::Get);
    ADD_METHOD_TO(TodoController::create, "/todos",     drogon::Post);
    ADD_METHOD_TO(TodoController::getOne, "/todos/{1}", drogon::Get);
    ADD_METHOD_TO(TodoController::update, "/todos/{1}", drogon::Put);
    ADD_METHOD_TO(TodoController::del,    "/todos/{1}", drogon::Delete);
    METHOD_LIST_END
};
