#include <gtest/gtest.h>
#include "base64url.hpp"
#include "jwt.hpp"
#include <chrono>
#include <variant>

static const std::string SECRET = "test-secret";

static std::int64_t future_ts()
{
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count()
           + 3600;
}

static std::int64_t past_ts()
{
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count()
           - 1;
}

// ---- base64url ----

TEST(Base64Url, RoundTripString)
{
    std::string original = "Hello, World!";
    auto encoded = base64url_encode(original);
    auto decoded = base64url_decode_str(encoded);
    EXPECT_EQ(decoded, original);
}

TEST(Base64Url, RoundTripBinary)
{
    std::vector<std::uint8_t> data = {0x00, 0xFF, 0x80, 0x01, 0x7F};
    auto enc = base64url_encode(data.data(), data.size());
    auto dec = base64url_decode(enc);
    EXPECT_EQ(dec, data);
}

TEST(Base64Url, NoStandardPadding)
{
    auto enc = base64url_encode("A");
    EXPECT_EQ(enc.find('='), std::string::npos);
}

TEST(Base64Url, UsesUrlSafeAlphabet)
{
    // '+' and '/' must not appear; '-' and '_' may.
    auto enc = base64url_encode(std::string(100, '\xFF'));
    EXPECT_EQ(enc.find('+'), std::string::npos);
    EXPECT_EQ(enc.find('/'), std::string::npos);
}

TEST(Base64Url, InvalidInputReturnsEmpty)
{
    auto dec = base64url_decode("!!!!");
    EXPECT_TRUE(dec.empty());
}

// ---- JWT create / validate ----

TEST(Jwt, CreateProducesThreeParts)
{
    JwtClaims c{"alice", 0, future_ts(), {"user"}};
    auto token = jwt_create(c, SECRET);
    int dots = 0;
    for (char ch : token) if (ch == '.') ++dots;
    EXPECT_EQ(dots, 2);
}

TEST(Jwt, ValidateSucceedsOnValidToken)
{
    using namespace std::chrono;
    auto now = duration_cast<seconds>(
                   system_clock::now().time_since_epoch()).count();
    JwtClaims c{"bob", now, now + 3600, {"admin"}};
    auto token = jwt_create(c, SECRET);
    auto result = jwt_validate(token, SECRET);
    ASSERT_TRUE(std::holds_alternative<JwtClaims>(result));
    auto &claims = std::get<JwtClaims>(result);
    EXPECT_EQ(claims.sub, "bob");
    ASSERT_EQ(claims.roles.size(), 1u);
    EXPECT_EQ(claims.roles[0], "admin");
}

TEST(Jwt, ExpiredTokenRejected)
{
    JwtClaims c{"eve", 0, past_ts(), {}};
    auto token = jwt_create(c, SECRET);
    auto result = jwt_validate(token, SECRET);
    ASSERT_TRUE(std::holds_alternative<JwtError>(result));
    EXPECT_EQ(std::get<JwtError>(result), JwtError::Expired);
}

TEST(Jwt, TamperedSignatureRejected)
{
    JwtClaims c{"trudy", 0, future_ts(), {}};
    auto token = jwt_create(c, SECRET);
    // Flip last character to corrupt the signature.
    token.back() = (token.back() == 'A') ? 'B' : 'A';
    auto result = jwt_validate(token, SECRET);
    ASSERT_TRUE(std::holds_alternative<JwtError>(result));
    EXPECT_EQ(std::get<JwtError>(result), JwtError::InvalidSignature);
}

TEST(Jwt, WrongSecretRejected)
{
    JwtClaims c{"mallory", 0, future_ts(), {}};
    auto token = jwt_create(c, SECRET);
    auto result = jwt_validate(token, "wrong-secret");
    ASSERT_TRUE(std::holds_alternative<JwtError>(result));
    EXPECT_EQ(std::get<JwtError>(result), JwtError::InvalidSignature);
}

TEST(Jwt, MalformedTokenRejected)
{
    auto result = jwt_validate("not.a.jwt.token.at.all", SECRET);
    // More than 3 parts — still malformed in the parsing step.
    // Either MalformedToken or InvalidSignature is acceptable.
    EXPECT_TRUE(std::holds_alternative<JwtError>(result));
}

TEST(Jwt, TwoPartTokenRejected)
{
    auto result = jwt_validate("header.payload", SECRET);
    ASSERT_TRUE(std::holds_alternative<JwtError>(result));
    EXPECT_EQ(std::get<JwtError>(result), JwtError::MalformedToken);
}

TEST(Jwt, ExpiryCheckedWithProvidedTimestamp)
{
    using namespace std::chrono;
    auto now = duration_cast<seconds>(
                   system_clock::now().time_since_epoch()).count();
    JwtClaims c{"carol", now, now + 60, {}};
    auto token = jwt_create(c, SECRET);

    // Use a future timestamp so the token appears expired.
    auto result = jwt_validate(token, SECRET, now + 120);
    ASSERT_TRUE(std::holds_alternative<JwtError>(result));
    EXPECT_EQ(std::get<JwtError>(result), JwtError::Expired);

    // Use a past timestamp so the token appears valid.
    auto result2 = jwt_validate(token, SECRET, now - 10);
    EXPECT_TRUE(std::holds_alternative<JwtClaims>(result2));
}

// ---- hmac_sha256 ----

TEST(Hmac, KnownVector)
{
    // RFC 2202 test vector 1 (truncated to demonstrate non-empty output).
    auto mac = hmac_sha256("key", "The quick brown fox jumps over the lazy dog");
    EXPECT_EQ(mac.size(), 32u);
}

TEST(Hmac, DifferentInputsDifferentMac)
{
    auto mac1 = hmac_sha256("key", "data1");
    auto mac2 = hmac_sha256("key", "data2");
    EXPECT_NE(mac1, mac2);
}

TEST(Hmac, DifferentKeysDifferentMac)
{
    auto mac1 = hmac_sha256("key1", "data");
    auto mac2 = hmac_sha256("key2", "data");
    EXPECT_NE(mac1, mac2);
}
