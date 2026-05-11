#include "auth.hpp"
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <stdexcept>
#include <sstream>
#include <iomanip>
#include <cstring>

// ---------------------------------------------------------------------------
// TokenAuth
// ---------------------------------------------------------------------------
TokenAuth::TokenAuth(std::string token)
    : token_(std::move(token)) {}

void TokenAuth::sign(HttpRequest& request) const {
    request.add_header("Authorization", "Bearer " + token_);
}

// ---------------------------------------------------------------------------
// HmacAuth helpers
// ---------------------------------------------------------------------------

// Convert raw bytes to lowercase hex string
static std::string to_hex(const unsigned char* data, std::size_t len) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (std::size_t i = 0; i < len; ++i)
        oss << std::setw(2) << static_cast<unsigned int>(data[i]);
    return oss.str();
}

// ---------------------------------------------------------------------------
// HmacAuth
// ---------------------------------------------------------------------------
HmacAuth::HmacAuth(std::string secret)
    : secret_(std::move(secret)) {}

std::string HmacAuth::hmac_sha256_hex(const std::string& key,
                                       const std::string& message) {
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digest_len = 0;

    unsigned char* result = HMAC(
        EVP_sha256(),
        key.data(),
        static_cast<int>(key.size()),
        reinterpret_cast<const unsigned char*>(message.data()),
        message.size(),
        digest,
        &digest_len
    );

    if (!result)
        throw std::runtime_error("HMAC computation failed");

    return to_hex(digest, digest_len);
}

bool HmacAuth::verify(const std::string& key,
                       const std::string& message,
                       const std::string& expected_hex) {
    const std::string computed = hmac_sha256_hex(key, message);
    return constant_time_equal(computed, expected_hex);
}

void HmacAuth::sign(HttpRequest& request) const {
    // Build the message string: method + newline + path + newline + body
    const std::string message =
        request.method + "\n" + request.path + "\n" + request.body;

    const std::string sig = hmac_sha256_hex(secret_, message);
    request.add_header("X-Signature", "sha256=" + sig);
}

// ---------------------------------------------------------------------------
// Constant-time comparison
// ---------------------------------------------------------------------------
bool constant_time_equal(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;

    // CRYPTO_memcmp from OpenSSL is guaranteed constant-time
    return CRYPTO_memcmp(a.data(), b.data(), a.size()) == 0;
}
