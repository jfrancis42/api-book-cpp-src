#pragma once
#include "domain.hpp"
#include "repository.hpp"
#include <variant>
#include <string>
#include <openssl/sha.h>
#include <openssl/evp.h>
#include <iomanip>
#include <sstream>

// ---- Password hashing (SHA-256 for demo; use bcrypt in production) ------

inline std::string sha256_hex(const std::string &s)
{
    unsigned char digest[SHA256_DIGEST_LENGTH];
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(ctx,
                     reinterpret_cast<const unsigned char *>(s.data()),
                     s.size());
    EVP_DigestFinal_ex(ctx, digest, nullptr);
    EVP_MD_CTX_free(ctx);

    std::ostringstream oss;
    for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i)
        oss << std::hex << std::setw(2) << std::setfill('0')
            << static_cast<int>(digest[i]);
    return oss.str();
}

// ---- Service layer (business logic) ------------------------------------

class UserService {
public:
    struct RegisterResult { int user_id{}; };

    std::variant<RegisterResult, ApiError>
    register_user(const std::string &username,
                  const std::string &email,
                  const std::string &password)
    {
        if (username.empty() || email.empty() || password.empty())
            return ApiError{400, "username, email, and password required", "MISSING_FIELD"};

        if (username.size() < 3)
            return ApiError{422, "username must be at least 3 characters", "VALIDATION_ERROR"};

        if (user_repo().find_by_username(username))
            return ApiError{409, "username already taken", "CONFLICT"};

        std::string hash = sha256_hex(password);
        int id = user_repo().create(username, email, hash);
        return RegisterResult{id};
    }

    struct LoginResult { std::string token; int user_id{}; };

    std::variant<LoginResult, ApiError>
    login(const std::string &username, const std::string &password)
    {
        auto user = user_repo().find_by_username(username);
        if (!user)
            return ApiError{401, "invalid credentials", "UNAUTHORIZED"};

        if (user->password_hash != sha256_hex(password))
            return ApiError{401, "invalid credentials", "UNAUTHORIZED"};

        // Simple demo token: user_id:username:sha256(username+password)
        std::string token = std::to_string(user->id) + ":" + username + ":"
                          + sha256_hex(username + password).substr(0, 16);
        return LoginResult{token, user->id};
    }

    // Parse our demo token → user_id or error
    std::variant<int, ApiError> validate_token(const std::string &token) const
    {
        if (token.empty())
            return ApiError{401, "missing token", "UNAUTHORIZED"};

        // Format: user_id:username:hash
        auto pos1 = token.find(':');
        if (pos1 == std::string::npos)
            return ApiError{401, "malformed token", "UNAUTHORIZED"};

        try {
            int uid = std::stoi(token.substr(0, pos1));
            auto user = user_repo().find_by_id(uid);
            if (!user)
                return ApiError{401, "user not found", "UNAUTHORIZED"};
            return uid;
        } catch (...) {
            return ApiError{401, "malformed token", "UNAUTHORIZED"};
        }
    }
};

class RepoService {
public:
    std::variant<Repo, ApiError>
    create_repo(int owner_id, const std::string &name,
                const std::string &desc, bool is_private)
    {
        if (name.empty())
            return ApiError{400, "name required", "MISSING_FIELD"};
        int id = repo_repo().create(owner_id, name, desc, is_private);
        return *repo_repo().find_by_id(id);
    }

    std::variant<Repo, ApiError> get_repo(int id) const
    {
        auto r = repo_repo().find_by_id(id);
        if (!r) return ApiError{404, "repo not found", "NOT_FOUND"};
        return *r;
    }

    std::vector<Repo> list_public_repos(int owner_id) const {
        auto all = repo_repo().list_by_owner(owner_id);
        std::vector<Repo> out;
        for (const auto &r : all)
            if (!r.is_private) out.push_back(r);
        return out;
    }

    std::vector<Repo> search_repos(const std::string &q) const {
        return repo_repo().search(q);
    }
};

class IssueService {
public:
    std::variant<Issue, ApiError>
    create_issue(int repo_id, int author_id,
                 const std::string &title, const std::string &body)
    {
        if (title.empty())
            return ApiError{400, "title required", "MISSING_FIELD"};

        auto repo = repo_repo().find_by_id(repo_id);
        if (!repo) return ApiError{404, "repo not found", "NOT_FOUND"};

        int id = issue_repo().create(repo_id, author_id, title, body);
        return *issue_repo().find_by_id(id);
    }

    std::variant<Issue, ApiError> get_issue(int id) const {
        auto i = issue_repo().find_by_id(id);
        if (!i) return ApiError{404, "issue not found", "NOT_FOUND"};
        return *i;
    }

    std::vector<Issue> list_issues(int repo_id) const {
        return issue_repo().list_by_repo(repo_id);
    }

    std::variant<Issue, ApiError> close_issue(int id) {
        if (!issue_repo().close(id))
            return ApiError{404, "issue not found", "NOT_FOUND"};
        return *issue_repo().find_by_id(id);
    }
};

inline UserService  &user_svc()  { static UserService  s; return s; }
inline RepoService  &repo_svc()  { static RepoService  s; return s; }
inline IssueService &issue_svc() { static IssueService s; return s; }
