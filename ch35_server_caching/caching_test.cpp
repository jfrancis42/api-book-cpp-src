#include "etag.hpp"
#include "in_memory_cache.hpp"
#include <gtest/gtest.h>
#include <thread>

// ---- ETag generation ----------------------------------------------------

TEST(ETag, Deterministic) {
    auto e1 = make_etag("hello world");
    auto e2 = make_etag("hello world");
    EXPECT_EQ(e1, e2);
}

TEST(ETag, DifferentContent) {
    auto e1 = make_etag("aaa");
    auto e2 = make_etag("bbb");
    EXPECT_NE(e1, e2);
}

TEST(ETag, Quoted) {
    auto e = make_etag("test");
    EXPECT_EQ(e.front(), '"');
    EXPECT_EQ(e.back(),  '"');
}

TEST(ETag, Length) {
    // 16 hex chars + 2 quotes = 18
    auto e = make_etag("content");
    EXPECT_EQ(e.size(), 18u);
}

// ---- ETag matching (304 logic) ------------------------------------------

TEST(ETagMatch, ExactMatch) {
    auto etag = make_etag("data");
    EXPECT_TRUE(etag_matches(etag, etag));
}

TEST(ETagMatch, WildcardMatches) {
    EXPECT_TRUE(etag_matches("*", make_etag("anything")));
}

TEST(ETagMatch, NoMatch) {
    auto e1 = make_etag("a");
    auto e2 = make_etag("b");
    EXPECT_FALSE(etag_matches(e1, e2));
}

TEST(ETagMatch, EmptyClientHeader) {
    EXPECT_FALSE(etag_matches("", make_etag("data")));
}

// ---- InMemoryCache ------------------------------------------------------

TEST(Cache, PutAndGet) {
    InMemoryCache<std::string, int> c(10, std::chrono::seconds{60});
    c.put("a", 42);
    auto v = c.get("a");
    ASSERT_TRUE(v.has_value());
    EXPECT_EQ(*v, 42);
}

TEST(Cache, MissingKeyReturnsNullopt) {
    InMemoryCache<std::string, int> c(10, std::chrono::seconds{60});
    EXPECT_FALSE(c.get("nope").has_value());
}

TEST(Cache, TTLExpiry) {
    InMemoryCache<std::string, int> c(10, std::chrono::seconds{0});
    // TTL=0 means immediately expired
    c.put("x", 7);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    // get triggers expiry check
    auto v = c.get("x");
    EXPECT_FALSE(v.has_value());
}

TEST(Cache, LRUEviction) {
    InMemoryCache<std::string, int> c(3, std::chrono::seconds{60});
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    EXPECT_EQ(c.size(), 3u);
    c.put("d", 4);  // evicts "a" (LRU)
    EXPECT_EQ(c.size(), 3u);
    EXPECT_FALSE(c.get("a").has_value());
    EXPECT_TRUE(c.get("d").has_value());
}

TEST(Cache, LRUTouchPromotes) {
    InMemoryCache<std::string, int> c(3, std::chrono::seconds{60});
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    c.get("a"); // touch a → now MRU; b is LRU
    c.put("d", 4); // evicts "b"
    EXPECT_FALSE(c.get("b").has_value());
    EXPECT_TRUE(c.get("a").has_value());
}

TEST(Cache, Remove) {
    InMemoryCache<std::string, int> c(10, std::chrono::seconds{60});
    c.put("k", 99);
    c.remove("k");
    EXPECT_FALSE(c.get("k").has_value());
}
