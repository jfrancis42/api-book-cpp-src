#include "signature.hpp"
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/crypto.h>
#include <stdexcept>
#include <sstream>
#include <iomanip>

static std::string to_hex(const unsigned char* data, std::size_t len) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (std::size_t i = 0; i < len; ++i)
        oss << std::setw(2) << static_cast<unsigned int>(data[i]);
    return oss.str();
}

static std::string hmac_sha256_hex(const std::string& key,
                                    const std::string& message) {
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digest_len = 0;

    unsigned char* result = HMAC(
        EVP_sha256(),
        key.data(), static_cast<int>(key.size()),
        reinterpret_cast<const unsigned char*>(message.data()),
        message.size(),
        digest, &digest_len
    );

    if (!result)
        throw std::runtime_error("HMAC computation failed");

    return to_hex(digest, digest_len);
}

std::string compute_github_signature(const std::string& secret,
                                      const std::string& payload) {
    return "sha256=" + hmac_sha256_hex(secret, payload);
}

bool verify_github_signature(const std::string& secret,
                               const std::string& payload,
                               const std::string& expected_header) {
    if (expected_header.size() < 7) return false;
    if (expected_header.substr(0, 7) != "sha256=") return false;

    const std::string expected_hex = expected_header.substr(7);
    const std::string computed_hex = hmac_sha256_hex(secret, payload);

    if (computed_hex.size() != expected_hex.size()) return false;
    return CRYPTO_memcmp(computed_hex.data(), expected_hex.data(),
                          computed_hex.size()) == 0;
}
