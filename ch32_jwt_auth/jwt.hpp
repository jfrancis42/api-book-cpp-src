#pragma once
#include <string>
#include <vector>
#include <variant>
#include <cstdint>
#include <optional>
#include <json/value.h>

// JWT error reasons.
enum class JwtError {
    MalformedToken,
    InvalidSignature,
    Expired,
    NotYetValid,
};

struct JwtClaims {
    std::string              sub;
    std::int64_t             iat{};
    std::int64_t             exp{};
    std::vector<std::string> roles;
};

// Create a signed JWT with HMAC-SHA256.
// exp_seconds: seconds until expiry from now.
std::string jwt_create(const JwtClaims &claims,
                       const std::string &secret);

// Validate a JWT. Returns claims on success, JwtError on failure.
// now_ts: UNIX timestamp to use for expiry check (0 = use real time).
std::variant<JwtClaims, JwtError>
jwt_validate(const std::string &token,
             const std::string &secret,
             std::int64_t now_ts = 0);

// Compute HMAC-SHA256. Returns raw bytes.
std::vector<std::uint8_t> hmac_sha256(const std::string &key,
                                      const std::string &data);
