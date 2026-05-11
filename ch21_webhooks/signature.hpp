#pragma once
#include <string>

// ---------------------------------------------------------------------------
// GitHub Webhook Signature Verification
//
// GitHub signs every webhook delivery with HMAC-SHA256 of the payload body,
// using the webhook secret as the key. The signature is sent in the
// X-Hub-Signature-256 header as "sha256=<hex>".
//
// Reference: https://docs.github.com/en/webhooks/using-webhooks/validating-webhook-deliveries
// ---------------------------------------------------------------------------

// Compute HMAC-SHA256(secret, payload) and return as "sha256=<hex>".
std::string compute_github_signature(const std::string& secret,
                                      const std::string& payload);

// Verify a GitHub webhook signature header value against the payload.
// expected_header: the full value of X-Hub-Signature-256, e.g. "sha256=abcdef..."
// Returns true if the signature is valid.
bool verify_github_signature(const std::string& secret,
                               const std::string& payload,
                               const std::string& expected_header);
