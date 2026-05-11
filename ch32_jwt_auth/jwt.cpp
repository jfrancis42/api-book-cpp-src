#include "jwt.hpp"
#include "base64url.hpp"
#include <openssl/hmac.h>
#include <openssl/sha.h>
#include <json/writer.h>
#include <json/reader.h>
#include <chrono>
#include <sstream>
#include <variant>

// ---- HMAC-SHA256 ----

std::vector<std::uint8_t> hmac_sha256(const std::string &key,
                                      const std::string &data)
{
    unsigned int len = 0;
    std::vector<std::uint8_t> out(SHA256_DIGEST_LENGTH);
    HMAC(EVP_sha256(),
         key.data(),  static_cast<int>(key.size()),
         reinterpret_cast<const unsigned char *>(data.data()),
         data.size(),
         out.data(), &len);
    out.resize(len);
    return out;
}

// ---- helpers ----

static std::string compact_json(const Json::Value &v)
{
    Json::StreamWriterBuilder swb;
    swb["indentation"] = "";
    swb["commentStyle"] = "None";
    return Json::writeString(swb, v);
}

static std::int64_t now_unix()
{
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

// ---- jwt_create ----

std::string jwt_create(const JwtClaims &claims, const std::string &secret)
{
    // Header
    Json::Value hdr;
    hdr["alg"] = "HS256";
    hdr["typ"] = "JWT";
    std::string header_b64 = base64url_encode(compact_json(hdr));

    // Payload
    Json::Value pay;
    pay["sub"] = claims.sub;
    pay["iat"] = static_cast<Json::Int64>(claims.iat ? claims.iat : now_unix());
    pay["exp"] = static_cast<Json::Int64>(claims.exp);
    Json::Value roles(Json::arrayValue);
    for (const auto &r : claims.roles) roles.append(r);
    pay["roles"] = std::move(roles);
    std::string payload_b64 = base64url_encode(compact_json(pay));

    // Signing input
    std::string signing_input = header_b64 + "." + payload_b64;

    // Signature
    auto sig_bytes = hmac_sha256(secret, signing_input);
    std::string sig_b64 = base64url_encode(sig_bytes.data(), sig_bytes.size());

    return signing_input + "." + sig_b64;
}

// ---- jwt_validate ----

std::variant<JwtClaims, JwtError>
jwt_validate(const std::string &token,
             const std::string &secret,
             std::int64_t now_ts)
{
    // Split into three parts.
    std::vector<std::string> parts;
    {
        std::size_t start = 0;
        for (int i = 0; i < 3; ++i) {
            std::size_t dot = token.find('.', start);
            if (i < 2 && dot == std::string::npos)
                return JwtError::MalformedToken;
            if (i == 2)
                parts.push_back(token.substr(start));
            else {
                parts.push_back(token.substr(start, dot - start));
                start = dot + 1;
            }
        }
    }
    if (parts.size() != 3) return JwtError::MalformedToken;

    // Verify signature.
    std::string signing_input = parts[0] + "." + parts[1];
    auto expected_sig = hmac_sha256(secret, signing_input);
    std::string expected_b64 = base64url_encode(expected_sig.data(),
                                                expected_sig.size());
    if (parts[2] != expected_b64) return JwtError::InvalidSignature;

    // Decode payload.
    std::string payload_json = base64url_decode_str(parts[1]);
    if (payload_json.empty()) return JwtError::MalformedToken;

    Json::Value pay;
    Json::Reader reader;
    if (!reader.parse(payload_json, pay)) return JwtError::MalformedToken;

    std::int64_t now = now_ts ? now_ts : now_unix();

    // Check expiry.
    if (pay.isMember("exp")) {
        std::int64_t exp = pay["exp"].asInt64();
        if (now > exp) return JwtError::Expired;
    }

    // Check not-before.
    if (pay.isMember("nbf")) {
        std::int64_t nbf = pay["nbf"].asInt64();
        if (now < nbf) return JwtError::NotYetValid;
    }

    JwtClaims claims;
    claims.sub = pay["sub"].asString();
    claims.iat = pay["iat"].asInt64();
    claims.exp = pay.isMember("exp") ? pay["exp"].asInt64() : 0;
    if (pay.isMember("roles") && pay["roles"].isArray()) {
        for (const auto &r : pay["roles"]) {
            claims.roles.push_back(r.asString());
        }
    }
    return claims;
}
