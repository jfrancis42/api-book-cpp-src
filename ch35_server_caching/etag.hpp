#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <openssl/sha.h>
#include <openssl/evp.h>

// Generate an ETag from content bytes.
// Returns the first 16 hex characters of the SHA-256 hash, quoted.
inline std::string make_etag(const std::string &content)
{
    unsigned char digest[SHA256_DIGEST_LENGTH];
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(ctx,
                     reinterpret_cast<const unsigned char *>(content.data()),
                     content.size());
    EVP_DigestFinal_ex(ctx, digest, nullptr);
    EVP_MD_CTX_free(ctx);

    // Hex-encode first 16 hex chars (8 bytes)
    constexpr char hex[] = "0123456789abcdef";
    std::string tag;
    tag.reserve(16);
    for (int i = 0; i < 8; ++i) {
        tag += hex[(digest[i] >> 4) & 0xF];
        tag += hex[digest[i] & 0xF];
    }
    return "\"" + tag + "\"";
}

// Returns true if the client's If-None-Match header matches the given ETag.
// Handles the quoted form and the wildcard (*).
inline bool etag_matches(const std::string &if_none_match,
                         const std::string &etag)
{
    if (if_none_match == "*") return true;
    // Simple linear scan; real code would parse the list
    return if_none_match.find(etag) != std::string::npos;
}
