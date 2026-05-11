#include "auth.hpp"
#include <gtest/gtest.h>

// ---------------------------------------------------------------------------
// HMAC-SHA256 known test vectors
// RFC 4231 HMAC-SHA256 test vectors
// ---------------------------------------------------------------------------

// Test case 1: short key and data
// Key: "Jefe"
// Data: "what do ya want for nothing?"
// HMAC-SHA256 verified with: echo -n "what do ya want for nothing?" | openssl dgst -sha256 -hmac "Jefe"
TEST(HmacSha256, KnownVector1) {
    const std::string key  = "Jefe";
    const std::string msg  = "what do ya want for nothing?";
    const std::string expected = "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843";
    EXPECT_EQ(HmacAuth::hmac_sha256_hex(key, msg), expected);
}

// Test case 2: key and data are both 20 bytes of 0x0b
// Key: 0x0b repeated 20 times
// Data: "Hi There"
// HMAC-SHA256: b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7
TEST(HmacSha256, KnownVector2) {
    const std::string key(20, '\x0b');
    const std::string msg  = "Hi There";
    const std::string expected =
        "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7";
    EXPECT_EQ(HmacAuth::hmac_sha256_hex(key, msg), expected);
}

// Test case 3: empty message
// Key: "key", Data: ""
// Computed with: echo -n "" | openssl dgst -sha256 -hmac "key"
TEST(HmacSha256, EmptyMessage) {
    const std::string sig = HmacAuth::hmac_sha256_hex("key", "");
    EXPECT_EQ(sig.size(), 64u); // 32 bytes = 64 hex chars
    // All-zero message produces a non-zero HMAC (the key matters)
    EXPECT_NE(sig, std::string(64, '0'));
}

// Test case 4: empty key
TEST(HmacSha256, EmptyKey) {
    const std::string sig = HmacAuth::hmac_sha256_hex("", "message");
    EXPECT_EQ(sig.size(), 64u);
}

// Test case 5: both empty
TEST(HmacSha256, BothEmpty) {
    const std::string sig = HmacAuth::hmac_sha256_hex("", "");
    EXPECT_EQ(sig.size(), 64u);
}

// Different messages produce different signatures
TEST(HmacSha256, DifferentMessagesDifferentSigs) {
    const std::string k = "secretkey";
    const std::string s1 = HmacAuth::hmac_sha256_hex(k, "message1");
    const std::string s2 = HmacAuth::hmac_sha256_hex(k, "message2");
    EXPECT_NE(s1, s2);
}

// Different keys produce different signatures for the same message
TEST(HmacSha256, DifferentKeysDifferentSigs) {
    const std::string msg = "same message";
    const std::string s1 = HmacAuth::hmac_sha256_hex("key1", msg);
    const std::string s2 = HmacAuth::hmac_sha256_hex("key2", msg);
    EXPECT_NE(s1, s2);
}

// Output is always lowercase hex
TEST(HmacSha256, OutputIsLowercaseHex) {
    const std::string sig = HmacAuth::hmac_sha256_hex("k", "m");
    for (char c : sig) {
        EXPECT_TRUE(std::isxdigit(static_cast<unsigned char>(c)));
        EXPECT_FALSE(std::isupper(static_cast<unsigned char>(c)));
    }
}

// ---------------------------------------------------------------------------
// HmacAuth::verify
// ---------------------------------------------------------------------------
TEST(HmacAuth, VerifyCorrectSignature) {
    const std::string key = "webhook-secret";
    const std::string msg = "GET\n/repos\n";
    const std::string sig = HmacAuth::hmac_sha256_hex(key, msg);
    EXPECT_TRUE(HmacAuth::verify(key, msg, sig));
}

TEST(HmacAuth, VerifyIncorrectSignature) {
    const std::string key = "webhook-secret";
    const std::string msg = "GET\n/repos\n";
    EXPECT_FALSE(HmacAuth::verify(key, msg, std::string(64, '0')));
}

TEST(HmacAuth, VerifyWrongKey) {
    const std::string msg = "GET\n/repos\n";
    const std::string sig = HmacAuth::hmac_sha256_hex("correct-key", msg);
    EXPECT_FALSE(HmacAuth::verify("wrong-key", msg, sig));
}

TEST(HmacAuth, VerifyWrongMessage) {
    const std::string key = "key";
    const std::string sig = HmacAuth::hmac_sha256_hex(key, "original message");
    EXPECT_FALSE(HmacAuth::verify(key, "tampered message", sig));
}

// ---------------------------------------------------------------------------
// TokenAuth
// ---------------------------------------------------------------------------
TEST(TokenAuth, AppliesBearerHeader) {
    TokenAuth auth("ghp_test_token_abc123");
    HttpRequest req;
    req.method = "GET";
    req.path   = "/user";

    auth.sign(req);

    auto it = req.headers.find("Authorization");
    ASSERT_NE(it, req.headers.end());
    EXPECT_EQ(it->second, "Bearer ghp_test_token_abc123");
}

TEST(TokenAuth, EmptyTokenStillAddsHeader) {
    TokenAuth auth("");
    HttpRequest req;
    req.method = "GET";
    req.path   = "/user";
    auth.sign(req);

    auto it = req.headers.find("Authorization");
    ASSERT_NE(it, req.headers.end());
    EXPECT_EQ(it->second, "Bearer ");
}

TEST(TokenAuth, TokenAccessor) {
    TokenAuth auth("mytoken");
    EXPECT_EQ(auth.token(), "mytoken");
}

// ---------------------------------------------------------------------------
// HmacAuth::sign
// ---------------------------------------------------------------------------
TEST(HmacAuth, SignAddsXSignatureHeader) {
    HmacAuth auth("my-secret");
    HttpRequest req;
    req.method = "POST";
    req.path   = "/webhooks/receive";
    req.body   = R"({"event":"push"})";

    auth.sign(req);

    auto it = req.headers.find("X-Signature");
    ASSERT_NE(it, req.headers.end());
    EXPECT_EQ(it->second.substr(0, 7), "sha256=");
}

TEST(HmacAuth, SignatureIsVerifiable) {
    const std::string secret = "test-secret-xyz";
    HmacAuth auth(secret);

    HttpRequest req;
    req.method = "POST";
    req.path   = "/payload";
    req.body   = "hello world";

    auth.sign(req);

    const std::string& header_val = req.headers.at("X-Signature");
    // Strip "sha256=" prefix
    const std::string sig_hex = header_val.substr(7);

    // Verify the signature independently
    const std::string message = req.method + "\n" + req.path + "\n" + req.body;
    EXPECT_TRUE(HmacAuth::verify(secret, message, sig_hex));
}

TEST(HmacAuth, BodyChangeInvalidatesSignature) {
    const std::string secret = "s";
    HmacAuth auth(secret);

    HttpRequest req;
    req.method = "POST";
    req.path   = "/p";
    req.body   = "original";
    auth.sign(req);

    const std::string sig_hex = req.headers.at("X-Signature").substr(7);

    // Tampered body
    const std::string tampered_message = req.method + "\n" + req.path + "\ntampered";
    EXPECT_FALSE(HmacAuth::verify(secret, tampered_message, sig_hex));
}

// ---------------------------------------------------------------------------
// Authenticator interface (polymorphism)
// ---------------------------------------------------------------------------
TEST(Authenticator, PolymorphicSign) {
    std::unique_ptr<Authenticator> auth =
        std::make_unique<TokenAuth>("poly_token");

    HttpRequest req;
    req.method = "GET";
    req.path   = "/test";
    auth->sign(req);

    EXPECT_EQ(req.headers.at("Authorization"), "Bearer poly_token");
}

// ---------------------------------------------------------------------------
// Constant-time comparison
// ---------------------------------------------------------------------------
TEST(ConstantTimeEqual, EqualStrings) {
    EXPECT_TRUE(constant_time_equal("hello", "hello"));
    EXPECT_TRUE(constant_time_equal("", ""));
}

TEST(ConstantTimeEqual, DifferentStrings) {
    EXPECT_FALSE(constant_time_equal("hello", "world"));
    EXPECT_FALSE(constant_time_equal("a", "b"));
}

TEST(ConstantTimeEqual, DifferentLengths) {
    EXPECT_FALSE(constant_time_equal("short", "longer string"));
    EXPECT_FALSE(constant_time_equal("", "x"));
}
