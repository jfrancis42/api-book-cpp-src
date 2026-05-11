#pragma once
#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "service.hpp"
#include "json_helpers.hpp"
#include <json/value.h>

// ---- Auth controller ---------------------------------------------------

class AuthController : public drogon::HttpController<AuthController> {
public:
    void registerUser(const drogon::HttpRequestPtr &req,
                      std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        auto json = req->getJsonObject();
        if (!json) {
            cb(make_error_response({400, "JSON body required", "BAD_REQUEST"}));
            return;
        }
        auto res = user_svc().register_user(
            (*json).get("username", "").asString(),
            (*json).get("email",    "").asString(),
            (*json).get("password", "").asString());

        if (auto *err = std::get_if<ApiError>(&res)) {
            cb(make_error_response(*err)); return;
        }
        auto uid  = std::get<UserService::RegisterResult>(res).user_id;
        auto user = user_repo().find_by_id(uid);
        auto resp = drogon::HttpResponse::newHttpJsonResponse(user_to_json(*user));
        resp->setStatusCode(drogon::k201Created);
        cb(resp);
    }

    void login(const drogon::HttpRequestPtr &req,
               std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        auto json = req->getJsonObject();
        if (!json) {
            cb(make_error_response({400, "JSON body required", "BAD_REQUEST"})); return;
        }
        auto res = user_svc().login(
            (*json).get("username", "").asString(),
            (*json).get("password", "").asString());

        if (auto *err = std::get_if<ApiError>(&res)) {
            cb(make_error_response(*err)); return;
        }
        auto &lr = std::get<UserService::LoginResult>(res);
        Json::Value body;
        body["token"]   = lr.token;
        body["user_id"] = lr.user_id;
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(body)));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AuthController::registerUser, "/auth/register", drogon::Post);
    ADD_METHOD_TO(AuthController::login,        "/auth/login",    drogon::Post);
    METHOD_LIST_END
};

// ---- Users controller --------------------------------------------------

class UsersController : public drogon::HttpController<UsersController> {
public:
    void getUser(const drogon::HttpRequestPtr &,
                 std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                 int id)
    {
        auto u = user_repo().find_by_id(id);
        if (!u) { cb(make_error_response({404, "user not found", "NOT_FOUND"})); return; }
        cb(drogon::HttpResponse::newHttpJsonResponse(user_to_json(*u)));
    }

    void deleteUser(const drogon::HttpRequestPtr &req,
                    std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                    int id)
    {
        auto token = extract_bearer(req);
        auto auth  = user_svc().validate_token(token);
        if (std::holds_alternative<ApiError>(auth)) {
            cb(make_error_response(std::get<ApiError>(auth))); return;
        }
        if (!user_repo().remove(id)) {
            cb(make_error_response({404, "user not found", "NOT_FOUND"})); return;
        }
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::k204NoContent);
        cb(resp);
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(UsersController::getUser,    "/users/{1}", drogon::Get);
    ADD_METHOD_TO(UsersController::deleteUser, "/users/{1}", drogon::Delete);
    METHOD_LIST_END
};

// ---- Repos controller --------------------------------------------------

class ReposController : public drogon::HttpController<ReposController> {
public:
    void createRepo(const drogon::HttpRequestPtr &req,
                    std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        auto token = extract_bearer(req);
        auto auth  = user_svc().validate_token(token);
        if (std::holds_alternative<ApiError>(auth)) {
            cb(make_error_response(std::get<ApiError>(auth))); return;
        }
        int owner_id = std::get<int>(auth);

        auto json = req->getJsonObject();
        if (!json) {
            cb(make_error_response({400, "JSON body required", "BAD_REQUEST"})); return;
        }
        auto res = repo_svc().create_repo(
            owner_id,
            (*json).get("name",        "").asString(),
            (*json).get("description", "").asString(),
            (*json).get("private",     false).asBool());

        if (auto *err = std::get_if<ApiError>(&res)) {
            cb(make_error_response(*err)); return;
        }
        auto resp = drogon::HttpResponse::newHttpJsonResponse(
            repo_to_json(std::get<Repo>(res)));
        resp->setStatusCode(drogon::k201Created);
        cb(resp);
    }

    void getRepo(const drogon::HttpRequestPtr &,
                 std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                 int id)
    {
        auto res = repo_svc().get_repo(id);
        if (auto *err = std::get_if<ApiError>(&res)) {
            cb(make_error_response(*err)); return;
        }
        cb(drogon::HttpResponse::newHttpJsonResponse(repo_to_json(std::get<Repo>(res))));
    }

    void searchRepos(const drogon::HttpRequestPtr &req,
                     std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        std::string q = req->getParameter("q");
        auto repos = repo_svc().search_repos(q);
        Json::Value arr(Json::arrayValue);
        for (const auto &r : repos) arr.append(repo_to_json(r));
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(arr)));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ReposController::createRepo,  "/repos",     drogon::Post);
    ADD_METHOD_TO(ReposController::getRepo,     "/repos/{1}", drogon::Get);
    ADD_METHOD_TO(ReposController::searchRepos, "/search/repos", drogon::Get);
    METHOD_LIST_END
};

// ---- Issues controller -------------------------------------------------

class IssuesController : public drogon::HttpController<IssuesController> {
public:
    void createIssue(const drogon::HttpRequestPtr &req,
                     std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                     int repo_id)
    {
        auto token = extract_bearer(req);
        auto auth  = user_svc().validate_token(token);
        if (std::holds_alternative<ApiError>(auth)) {
            cb(make_error_response(std::get<ApiError>(auth))); return;
        }
        int author_id = std::get<int>(auth);

        auto json = req->getJsonObject();
        if (!json) {
            cb(make_error_response({400, "JSON body required", "BAD_REQUEST"})); return;
        }
        auto res = issue_svc().create_issue(
            repo_id, author_id,
            (*json).get("title", "").asString(),
            (*json).get("body",  "").asString());

        if (auto *err = std::get_if<ApiError>(&res)) {
            cb(make_error_response(*err)); return;
        }
        auto resp = drogon::HttpResponse::newHttpJsonResponse(
            issue_to_json(std::get<Issue>(res)));
        resp->setStatusCode(drogon::k201Created);
        cb(resp);
    }

    void listIssues(const drogon::HttpRequestPtr &,
                    std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                    int repo_id)
    {
        auto issues = issue_svc().list_issues(repo_id);
        Json::Value arr(Json::arrayValue);
        for (const auto &i : issues) arr.append(issue_to_json(i));
        cb(drogon::HttpResponse::newHttpJsonResponse(std::move(arr)));
    }

    void closeIssue(const drogon::HttpRequestPtr &req,
                    std::function<void(const drogon::HttpResponsePtr &)> &&cb,
                    int, int issue_id)
    {
        auto token = extract_bearer(req);
        auto auth  = user_svc().validate_token(token);
        if (std::holds_alternative<ApiError>(auth)) {
            cb(make_error_response(std::get<ApiError>(auth))); return;
        }
        auto res = issue_svc().close_issue(issue_id);
        if (auto *err = std::get_if<ApiError>(&res)) {
            cb(make_error_response(*err)); return;
        }
        cb(drogon::HttpResponse::newHttpJsonResponse(issue_to_json(std::get<Issue>(res))));
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(IssuesController::createIssue, "/repos/{1}/issues",          drogon::Post);
    ADD_METHOD_TO(IssuesController::listIssues,  "/repos/{1}/issues",          drogon::Get);
    ADD_METHOD_TO(IssuesController::closeIssue,  "/repos/{1}/issues/{2}/close", drogon::Post);
    METHOD_LIST_END
};
