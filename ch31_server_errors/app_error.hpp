#pragma once
#include <drogon/HttpResponse.h>
#include <string>
#include <stdexcept>

// Base error type for all application-level HTTP errors.
class AppError : public std::exception {
public:
    AppError(std::string code, std::string message, int status)
        : code_(std::move(code)), message_(std::move(message)),
          status_(status) {}

    const char *what()      const noexcept override { return message_.c_str(); }
    const std::string &code()    const noexcept { return code_; }
    const std::string &message() const noexcept { return message_; }
    int               http_status() const noexcept { return status_; }

    // Build: {"error":{"code":"NOT_FOUND","message":"...","trace_id":"..."}}
    drogon::HttpResponsePtr to_response() const;
    drogon::HttpResponsePtr to_response(const std::string &trace_id) const;

private:
    std::string code_;
    std::string message_;
    int         status_;
};

struct NotFoundError    : AppError {
    explicit NotFoundError(std::string msg)
        : AppError("NOT_FOUND", std::move(msg), 404) {}
};

struct ValidationError2 : AppError {
    explicit ValidationError2(std::string msg)
        : AppError("VALIDATION_ERROR", std::move(msg), 422) {}
};

struct ConflictError : AppError {
    explicit ConflictError(std::string msg)
        : AppError("CONFLICT", std::move(msg), 409) {}
};

struct InternalError : AppError {
    explicit InternalError(std::string msg)
        : AppError("INTERNAL_ERROR", std::move(msg), 500) {}
};
