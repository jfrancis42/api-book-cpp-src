#pragma once
#include <string>
#include <vector>
#include <json/value.h>
#include <drogon/HttpResponse.h>

struct FieldError {
    std::string field;
    std::string message;
};

// Represents one or more field-level validation failures.
class ValidationError : public std::exception {
public:
    explicit ValidationError(std::vector<FieldError> errors)
        : errors_(std::move(errors)) {}

    const std::vector<FieldError> &errors() const noexcept { return errors_; }
    const char *what() const noexcept override { return "Validation failed"; }

    // Serialize to {"errors":[{"field":"...","message":"..."},...]}
    Json::Value to_json() const;

    // Build a 422 HTTP response.
    drogon::HttpResponsePtr to_response() const;

private:
    std::vector<FieldError> errors_;
};
