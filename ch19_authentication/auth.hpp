#pragma once
#include <map>
#include <string>
#include <vector>
#include <memory>

// ---------------------------------------------------------------------------
// HttpRequest
//
// Represents an outgoing HTTP request that an Authenticator can modify by
// adding headers (e.g. Authorization, X-Signature).
// ---------------------------------------------------------------------------
struct HttpRequest {
    std::string method;  // "GET", "POST", etc.
    std::string path;    // "/repos/owner/repo"
    std::string body;    // may be empty
    std::map<std::string, std::string> headers;

    void add_header(std::string name, std::string value) {
        headers[std::move(name)] = std::move(value);
    }
};

// ---------------------------------------------------------------------------
// Authenticator
//
// Abstract interface for request authentication strategies.
// sign() mutates the request by adding the appropriate authentication headers.
// ---------------------------------------------------------------------------
class Authenticator {
public:
    virtual ~Authenticator() = default;
    virtual void sign(HttpRequest& request) const = 0;
};

// ---------------------------------------------------------------------------
// TokenAuth
//
// Bearer token authentication: adds "Authorization: Bearer <token>".
// ---------------------------------------------------------------------------
class TokenAuth : public Authenticator {
public:
    explicit TokenAuth(std::string token);
    void sign(HttpRequest& request) const override;

    const std::string& token() const { return token_; }

private:
    std::string token_;
};

// ---------------------------------------------------------------------------
// HmacAuth
//
// HMAC-SHA256 signature authentication.
//
// Signs a request by computing:
//   signature = HMAC-SHA256(secret, method + "\n" + path + "\n" + body)
//
// Adds headers:
//   X-Signature: sha256=<hex-encoded-signature>
//   X-Timestamp: <unix timestamp as string>  (optional, for replay protection)
// ---------------------------------------------------------------------------
class HmacAuth : public Authenticator {
public:
    explicit HmacAuth(std::string secret);
    void sign(HttpRequest& request) const override;

    // Compute HMAC-SHA256 and return as lowercase hex string.
    // This is public to allow direct testing.
    static std::string hmac_sha256_hex(const std::string& key,
                                       const std::string& message);

    // Verify a signature against a message.
    // Returns true if the signature matches.
    static bool verify(const std::string& key,
                       const std::string& message,
                       const std::string& expected_hex);

private:
    std::string secret_;
};

// ---------------------------------------------------------------------------
// Utility
// ---------------------------------------------------------------------------

// Constant-time comparison to prevent timing attacks on HMAC verification.
bool constant_time_equal(const std::string& a, const std::string& b);
