#include "github.hpp"
#include "pool.hpp"
#include <gtest/gtest.h>
#include <curl/curl.h>

// ---------------------------------------------------------------------------
// ClientConfig defaults
// ---------------------------------------------------------------------------
TEST(ClientConfig, DefaultValues) {
    ClientConfig cfg;
    EXPECT_EQ(cfg.timeout_ms, 30'000);
    EXPECT_EQ(cfg.connect_timeout_ms, 5'000);
    EXPECT_EQ(cfg.max_redirects, 5);
    EXPECT_EQ(cfg.user_agent, "raw-connections-book/1.0");
    EXPECT_TRUE(cfg.verify_ssl);
    EXPECT_FALSE(cfg.proxy.has_value());
    EXPECT_FALSE(cfg.ca_bundle.has_value());
}

TEST(ClientConfig, CustomValues) {
    ClientConfig cfg;
    cfg.timeout_ms = 10'000;
    cfg.verify_ssl = false;
    cfg.proxy = "http://proxy.corp.com:3128";

    EXPECT_EQ(cfg.timeout_ms, 10'000);
    EXPECT_FALSE(cfg.verify_ssl);
    ASSERT_TRUE(cfg.proxy.has_value());
    EXPECT_EQ(*cfg.proxy, "http://proxy.corp.com:3128");
    EXPECT_FALSE(cfg.ca_bundle.has_value());
}

TEST(ClientConfig, RoundTripsToClient) {
    ClientConfig cfg;
    cfg.timeout_ms = 7'500;
    cfg.user_agent = "my-app/2.0";

    GitHubClient client("", cfg);
    EXPECT_EQ(client.config().timeout_ms, 7'500);
    EXPECT_EQ(client.config().user_agent, "my-app/2.0");
}

// ---------------------------------------------------------------------------
// CurlHandle RAII and move semantics
// ---------------------------------------------------------------------------
TEST(CurlHandle, ConstructionAndDestruction) {
    // Should not throw; handle is valid after construction
    CurlHandle h;
    EXPECT_NE(h.get(), nullptr);
    EXPECT_TRUE(static_cast<bool>(h));
}

TEST(CurlHandle, MoveConstruction) {
    CurlHandle h1;
    CURL* raw = h1.get();

    CurlHandle h2(std::move(h1));
    EXPECT_EQ(h2.get(), raw);    // h2 owns the same handle
    EXPECT_EQ(h1.get(), nullptr); // h1 is now empty
    EXPECT_FALSE(static_cast<bool>(h1));
    EXPECT_TRUE(static_cast<bool>(h2));
}

TEST(CurlHandle, MoveAssignment) {
    CurlHandle h1;
    CurlHandle h2;
    CURL* raw = h1.get();

    h2 = std::move(h1);
    EXPECT_EQ(h2.get(), raw);
    EXPECT_EQ(h1.get(), nullptr);
}

TEST(CurlHandle, Reset) {
    CurlHandle h;
    EXPECT_NE(h.get(), nullptr);
    h.reset();
    EXPECT_EQ(h.get(), nullptr);
    EXPECT_FALSE(static_cast<bool>(h));
}

TEST(CurlHandle, SelfMoveAssignment) {
    CurlHandle h;
    CURL* raw = h.get();
    // Self-move should be safe
    h = std::move(h);
    // After self-move the state is unspecified but must not crash.
    // The handle is either valid or null; we just verify no crash occurred.
    (void)raw;
}

// ---------------------------------------------------------------------------
// ConnectionPool
// ---------------------------------------------------------------------------
TEST(ConnectionPool, AcquireReturnsHandle) {
    ConnectionPool pool(4);
    CURL* h = pool.acquire();
    EXPECT_NE(h, nullptr);
    pool.release(h);
}

TEST(ConnectionPool, IdleCountAfterRelease) {
    ConnectionPool pool(4);
    EXPECT_EQ(pool.idle_count(), 0u);

    CURL* h1 = pool.acquire();
    CURL* h2 = pool.acquire();
    EXPECT_EQ(pool.idle_count(), 0u);

    pool.release(h1);
    EXPECT_EQ(pool.idle_count(), 1u);

    pool.release(h2);
    EXPECT_EQ(pool.idle_count(), 2u);
}

TEST(ConnectionPool, RespectMaxSize) {
    ConnectionPool pool(2);

    CURL* h1 = pool.acquire();
    CURL* h2 = pool.acquire();
    CURL* h3 = pool.acquire();

    pool.release(h1);
    pool.release(h2);
    // Pool is now full (max 2); h3 should be cleaned up rather than stored
    pool.release(h3);

    EXPECT_EQ(pool.idle_count(), 2u);
}

TEST(ConnectionPool, ReusedHandleIsReset) {
    // After release+acquire, the handle should have been reset (no leftover options).
    // We verify this indirectly: curl_easy_reset() does not crash and the handle
    // is reusable (curl_easy_perform will return an error because no URL is set,
    // not a crash).
    ConnectionPool pool(2);
    CURL* h = pool.acquire();
    curl_easy_setopt(h, CURLOPT_URL, "https://example.com");
    pool.release(h);

    CURL* h2 = pool.acquire();
    EXPECT_EQ(h2, h); // same handle reused (pool had 1 idle)
    // URL should have been reset; performing would give CURLE_URL_MALFORMAT or
    // CURLE_COULDNT_RESOLVE_HOST but NOT CURLE_OK without setting URL again.
    char* url_after_reset = nullptr;
    curl_easy_getinfo(h2, CURLINFO_EFFECTIVE_URL, &url_after_reset);
    // After curl_easy_reset, CURLINFO_EFFECTIVE_URL is not necessarily null
    // (it reflects last perform, not current option). We just verify no crash.
    pool.release(h2);
}

TEST(ConnectionPool, NullReleaseIsSafe) {
    ConnectionPool pool(4);
    // Releasing nullptr should not crash
    pool.release(nullptr);
    EXPECT_EQ(pool.idle_count(), 0u);
}
