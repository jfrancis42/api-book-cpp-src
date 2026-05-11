#include "user_controller.hpp"
#include <json/value.h>

void UserController::getUser(
    const drogon::HttpRequestPtr & /*req*/,
    std::function<void(const drogon::HttpResponsePtr &)> &&cb,
    std::string username)
{
    Json::Value body;
    body["username"] = username;
    body["resource"] = "user";
    cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
}

void UserController::listRepos(
    const drogon::HttpRequestPtr & /*req*/,
    std::function<void(const drogon::HttpResponsePtr &)> &&cb,
    std::string username)
{
    Json::Value body;
    body["username"] = username;
    body["repos"]    = Json::arrayValue;
    cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
}

void UserController::getRepo(
    const drogon::HttpRequestPtr & /*req*/,
    std::function<void(const drogon::HttpResponsePtr &)> &&cb,
    std::string username,
    std::string repo)
{
    Json::Value body;
    body["username"] = username;
    body["repo"]     = repo;
    cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
}
