#pragma once
#include <string>
#include <vector>
#include <functional>
#include <regex>
#include "validation_error.hpp"

// A single validation rule applied to one field.
struct Rule {
    std::string field;
    std::string message;
    std::function<bool(const std::string &)> check;
};

// Builder for chaining validation rules against a string value.
// Usage:
//   auto errs = Validator("title", value)
//       .required()
//       .max_length(128)
//       .matches("[A-Za-z]+", "only letters")
//       .errors();
class Validator {
public:
    Validator(std::string field, std::string value)
        : field_(std::move(field)), value_(std::move(value)) {}

    Validator &required();
    Validator &min_length(std::size_t n);
    Validator &max_length(std::size_t n);
    Validator &matches(const std::string &pattern, const std::string &msg);

    const std::vector<FieldError> &errors() const { return errors_; }
    bool valid() const { return errors_.empty(); }

private:
    std::string field_;
    std::string value_;
    std::vector<FieldError> errors_;

    void add_error(const std::string &msg);
};

// Collect errors from multiple validators.
void collect_errors(const std::vector<Validator> &vs,
                    std::vector<FieldError> &out);

// Throw ValidationError if any errors exist.
void throw_if_invalid(const std::vector<Validator> &vs);
