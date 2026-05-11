#pragma once
#include <drogon/HttpController.h>

// Demonstrates nested routes:
//   GET /api/v1/users/{username}
//   GET /api/v1/users/{username}/repos
//   GET /api/v1/users/{username}/repos/{repo}
class UserController : public drogon::HttpController<UserController> {
public:
    void getUser(const drogon::HttpRequestPtr &req,
                 std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                 std::string username);

    void listRepos(const drogon::HttpRequestPtr &req,
                   std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                   std::string username);

    void getRepo(const drogon::HttpRequestPtr &req,
                 std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                 std::string username,
                 std::string repo);

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(UserController::getUser,
                  "/api/v1/users/{username}", drogon::Get);
    ADD_METHOD_TO(UserController::listRepos,
                  "/api/v1/users/{username}/repos", drogon::Get);
    ADD_METHOD_TO(UserController::getRepo,
                  "/api/v1/users/{username}/repos/{repo}", drogon::Get);
    METHOD_LIST_END
};
