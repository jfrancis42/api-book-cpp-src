#include "validator.hpp"

void Validator::add_error(const std::string &msg)
{
    errors_.push_back({field_, msg});
}

Validator &Validator::required()
{
    if (value_.empty()) add_error("required");
    return *this;
}

Validator &Validator::min_length(std::size_t n)
{
    if (value_.size() < n)
        add_error("must be at least " + std::to_string(n) + " characters");
    return *this;
}

Validator &Validator::max_length(std::size_t n)
{
    if (value_.size() > n)
        add_error("must be at most " + std::to_string(n) + " characters");
    return *this;
}

Validator &Validator::matches(const std::string &pattern,
                               const std::string &msg)
{
    std::regex re(pattern);
    if (!std::regex_match(value_, re)) add_error(msg);
    return *this;
}

void collect_errors(const std::vector<Validator> &vs,
                    std::vector<FieldError> &out)
{
    for (const auto &v : vs) {
        const auto &errs = v.errors();
        out.insert(out.end(), errs.begin(), errs.end());
    }
}

void throw_if_invalid(const std::vector<Validator> &vs)
{
    std::vector<FieldError> all;
    collect_errors(vs, all);
    if (!all.empty()) throw ValidationError(std::move(all));
}
