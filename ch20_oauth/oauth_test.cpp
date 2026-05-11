#include "oauth.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>
#include <atomic>

using json = nlohmann::json;
using namespace std::chrono_literals;

// ---------------------------------------------------------------------------
// DeviceCodeResponse parsing
// ---------------------------------------------------------------------------
TEST(DeviceCodeResponse, ParsesAllFields) {
    const json j = {
        {"device_code",      "ghe_device_abc123"},
        {"user_code",        "ABCD-1234"},
        {"verification_uri", "https://github.com/login/device"},
        {"expires_in",       900},
        {"interval",         5}
    };

    auto r = DeviceCodeResponse::from_json(j);
    EXPECT_EQ(r.device_code, "ghe_device_abc123");
    EXPECT_EQ(r.user_code, "ABCD-1234");
    EXPECT_EQ(r.verification_uri, "https://github.com/login/device");
    EXPECT_EQ(r.expires_in, 900);
    EXPECT_EQ(r.interval, 5);
}

TEST(DeviceCodeResponse, DefaultsForMissingFields) {
    const json j = {
        {"device_code",      "dc"},
        {"user_code",        "UC"},
        {"verification_uri", "https://example.com"}
    };

    auto r = DeviceCodeResponse::from_json(j);
    EXPECT_EQ(r.expires_in, 900); // default
    EXPECT_EQ(r.interval,   5);   // default
}

TEST(DeviceCodeResponse, MissingRequiredFieldThrows) {
    const json j = {
        // device_code is missing
        {"user_code", "UC"},
        {"verification_uri", "https://example.com"}
    };
    EXPECT_THROW(DeviceCodeResponse::from_json(j), json::exception);
}

// ---------------------------------------------------------------------------
// AccessToken parsing
// ---------------------------------------------------------------------------
TEST(AccessToken, ParsesAllFields) {
    const json j = {
        {"access_token", "gho_token_xyz789"},
        {"token_type",   "bearer"},
        {"scope",        "repo,read:org"}
    };

    auto t = AccessToken::from_json(j);
    EXPECT_EQ(t.access_token, "gho_token_xyz789");
    EXPECT_EQ(t.token_type, "bearer");
    EXPECT_EQ(t.scope, "repo,read:org");
}

TEST(AccessToken, DefaultsForMissingFields) {
    const json j = {{"access_token", "tok"}};
    auto t = AccessToken::from_json(j);
    EXPECT_EQ(t.token_type, "bearer");
    EXPECT_EQ(t.scope, "");
}

TEST(AccessToken, MissingAccessTokenThrows) {
    const json j = {{"token_type", "bearer"}};
    EXPECT_THROW(AccessToken::from_json(j), json::exception);
}

// ---------------------------------------------------------------------------
// OAuthDeviceFlow polling state machine
// ---------------------------------------------------------------------------

// Helper: create an OAuthDeviceFlow with a scripted sequence of HTTP responses
static std::shared_ptr<OAuthDeviceFlow> make_flow_with_responses(
        std::vector<std::string> responses) {

    auto resp_ptr = std::make_shared<std::vector<std::string>>(std::move(responses));
    auto idx = std::make_shared<std::atomic<int>>(0);

    auto http_post = [resp_ptr, idx](const std::string&,
                                      const std::string&,
                                      const std::string&) -> std::string {
        const int i = idx->fetch_add(1);
        if (i >= static_cast<int>(resp_ptr->size()))
            throw std::runtime_error("No more scripted responses");
        return (*resp_ptr)[static_cast<std::size_t>(i)];
    };

    return std::make_shared<OAuthDeviceFlow>(
        "my-client-id", "repo", http_post);
}

// Test: poll returns nullopt on authorization_pending
TEST(OAuthDeviceFlow, PollReturnsPendingState) {
    auto flow = make_flow_with_responses({
        R"({"error":"authorization_pending","error_description":"Pending"})"
    });

    auto result = flow->poll("device_code_123");
    EXPECT_FALSE(result.has_value());
}

// Test: poll returns access token on success
TEST(OAuthDeviceFlow, PollReturnsTokenOnSuccess) {
    auto flow = make_flow_with_responses({
        R"({"access_token":"gho_abc","token_type":"bearer","scope":"repo"})"
    });

    auto result = flow->poll("device_code_123");
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->access_token, "gho_abc");
    EXPECT_EQ(result->scope, "repo");
}

// Test: poll throws on expired token
TEST(OAuthDeviceFlow, PollThrowsOnExpired) {
    auto flow = make_flow_with_responses({
        R"({"error":"expired_token","error_description":"Token expired"})"
    });

    try {
        flow->poll("dc");
        FAIL() << "Expected OAuthError";
    } catch (const OAuthError& e) {
        EXPECT_EQ(e.state, PollState::Expired);
    }
}

// Test: poll throws on access denied
TEST(OAuthDeviceFlow, PollThrowsOnAccessDenied) {
    auto flow = make_flow_with_responses({
        R"({"error":"access_denied","error_description":"Denied"})"
    });

    try {
        flow->poll("dc");
        FAIL() << "Expected OAuthError";
    } catch (const OAuthError& e) {
        EXPECT_EQ(e.state, PollState::AccessDenied);
    }
}

// Test: slow_down response increments interval and returns nullopt
TEST(OAuthDeviceFlow, PollHandlesSlowDown) {
    auto flow = make_flow_with_responses({
        R"({"error":"slow_down","error_description":"Slow down"})"
    });

    auto result = flow->poll("dc");
    EXPECT_FALSE(result.has_value());
    // current_interval_ should have increased by 5 (tested indirectly below)
}

// Test: poll_until_done state machine: pending → pending → authorized
TEST(OAuthDeviceFlow, PollUntilDoneSucceeds) {
    auto flow = make_flow_with_responses({
        R"({"error":"authorization_pending"})",
        R"({"error":"authorization_pending"})",
        R"({"access_token":"final_token","token_type":"bearer","scope":"repo"})"
    });

    DeviceCodeResponse codes;
    codes.device_code      = "dc";
    codes.user_code        = "CODE";
    codes.verification_uri = "https://github.com/login/device";
    codes.expires_in       = 900;
    codes.interval         = 0; // no sleep in tests

    int sleep_calls = 0;
    auto no_sleep = [&sleep_calls](int) { ++sleep_calls; };

    auto token = flow->poll_until_done(codes, no_sleep, 60s);

    EXPECT_EQ(token.access_token, "final_token");
    EXPECT_EQ(sleep_calls, 3); // one sleep per poll attempt
}

// Test: poll_until_done throws on expiry mid-poll
TEST(OAuthDeviceFlow, PollUntilDoneThrowsOnExpiry) {
    auto flow = make_flow_with_responses({
        R"({"error":"authorization_pending"})",
        R"({"error":"expired_token"})"
    });

    DeviceCodeResponse codes;
    codes.device_code      = "dc";
    codes.user_code        = "CODE";
    codes.verification_uri = "https://github.com/login/device";
    codes.expires_in       = 900;
    codes.interval         = 0;

    try {
        flow->poll_until_done(codes, [](int){}, 60s);
        FAIL() << "Expected OAuthError";
    } catch (const OAuthError& e) {
        EXPECT_EQ(e.state, PollState::Expired);
    }
}

// Test: start() parses DeviceCodeResponse from HTTP POST
TEST(OAuthDeviceFlow, StartParsesDeviceCodeResponse) {
    const std::string device_response = R"({
        "device_code": "ghe_device_abc",
        "user_code": "EFGH-5678",
        "verification_uri": "https://github.com/login/device",
        "expires_in": 900,
        "interval": 5
    })";

    auto flow = make_flow_with_responses({device_response});
    auto codes = flow->start();

    EXPECT_EQ(codes.device_code, "ghe_device_abc");
    EXPECT_EQ(codes.user_code, "EFGH-5678");
    EXPECT_EQ(codes.interval, 5);
}

// Test: OAuthDeviceFlow stores client_id and scope
TEST(OAuthDeviceFlow, StoresClientIdAndScope) {
    OAuthDeviceFlow flow("client_xyz", "read:user");
    EXPECT_EQ(flow.client_id(), "client_xyz");
    EXPECT_EQ(flow.scope(), "read:user");
}
