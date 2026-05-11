#pragma once
#include <chrono>
#include <string>
#include <vector>
#include <cstdint>
#include <openssl/hmac.h>
#include <openssl/sha.h>
#include <sstream>
#include <iomanip>
#include <functional>

// --- HMAC-SHA256 signing -------------------------------------------------

// Compute HMAC-SHA256 and return as lowercase hex string.
inline std::string hmac_sha256_hex(const std::string &key,
                                   const std::string &data)
{
    unsigned char digest[SHA256_DIGEST_LENGTH];
    unsigned int  len = 0;
    HMAC(EVP_sha256(),
         key.data(),  static_cast<int>(key.size()),
         reinterpret_cast<const unsigned char *>(data.data()), data.size(),
         digest, &len);
    std::ostringstream oss;
    for (unsigned int i = 0; i < len; ++i)
        oss << std::hex << std::setw(2) << std::setfill('0')
            << static_cast<int>(digest[i]);
    return oss.str();
}

// Sign a webhook payload. Returns the X-Hub-Signature-256 header value.
inline std::string sign_payload(const std::string &secret,
                                const std::string &payload)
{
    return "sha256=" + hmac_sha256_hex(secret, payload);
}

// --- Data structures -----------------------------------------------------

struct DeliveryAttempt {
    std::chrono::system_clock::time_point timestamp;
    int                                    status_code;  // 0 = network error
    bool                                   success;
    std::string                            error_msg;
};

struct WebhookDelivery {
    std::string              url;
    std::string              event_type;
    std::string              payload;       // JSON string
    std::string              secret;        // signing secret
    int                      max_attempts{3};
    std::vector<DeliveryAttempt> log;
};

// --- Retry policy --------------------------------------------------------

// Returns the delay before attempt N (0-based).
inline std::chrono::milliseconds retry_delay(int attempt)
{
    // Exponential backoff: 0ms, 1s, 2s (capped)
    if (attempt == 0) return std::chrono::milliseconds{0};
    int secs = 1 << (attempt - 1);  // 1, 2, 4, …
    if (secs > 60) secs = 60;
    return std::chrono::seconds{secs};
}
