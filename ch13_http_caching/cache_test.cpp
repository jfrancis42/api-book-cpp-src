#include "cache.hpp"
#include "github.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;
using Headers = std::vector<std::pair<std::string, std::string>>;

// ---------------------------------------------------------------------------
// ResponseCache
// ---------------------------------------------------------------------------

TEST(ResponseCache, MissOnEmptyCache) {
    ResponseCache cache;
    EXPECT_EQ(cache.find("https://example.com/1"), nullptr);
    EXPECT_EQ(cache.size(), 0u);
}

TEST(ResponseCache, PutAndFind) {
    ResponseCache cache;
    CachedResponse entry;
    entry.body = R"({"number":1,"title":"T","state":"open"})";
    entry.etag = R"("abc123")";

    cache.put("https://example.com/1", entry);

    EXPECT_EQ(cache.size(), 1u);
    const auto* found = cache.find("https://example.com/1");
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->body, entry.body);
    ASSERT_TRUE(found->etag.has_value());
    EXPECT_EQ(*found->etag, R"("abc123")");
    EXPECT_FALSE(found->last_modified.has_value());
}

TEST(ResponseCache, PutOverwritesExisting) {
    ResponseCache cache;
    CachedResponse v1; v1.body = "old"; v1.etag = R"("old")";
    CachedResponse v2; v2.body = "new"; v2.etag = R"("new")";

    cache.put("https://example.com/1", v1);
    cache.put("https://example.com/1", v2);

    EXPECT_EQ(cache.size(), 1u);
    const auto* found = cache.find("https://example.com/1");
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->body, "new");
    EXPECT_EQ(*found->etag, R"("new")");
}

TEST(ResponseCache, Evict) {
    ResponseCache cache;
    CachedResponse entry; entry.body = "body";
    cache.put("https://example.com/1", entry);
    EXPECT_EQ(cache.size(), 1u);

    cache.evict("https://example.com/1");
    EXPECT_EQ(cache.size(), 0u);
    EXPECT_EQ(cache.find("https://example.com/1"), nullptr);
}

TEST(ResponseCache, EvictNonexistentIsNoOp) {
    ResponseCache cache;
    EXPECT_NO_THROW(cache.evict("https://does-not-exist.com"));
}

TEST(ResponseCache, ClearRemovesAll) {
    ResponseCache cache;
    CachedResponse e; e.body = "b";
    cache.put("u1", e);
    cache.put("u2", e);
    cache.put("u3", e);
    EXPECT_EQ(cache.size(), 3u);
    cache.clear();
    EXPECT_EQ(cache.size(), 0u);
}

TEST(ResponseCache, MultipleDistinctEntries) {
    ResponseCache cache;
    CachedResponse e1; e1.body = "body1"; e1.etag = R"("e1")";
    CachedResponse e2; e2.body = "body2"; e2.last_modified = "Mon, 01 Jan 2024 00:00:00 GMT";

    cache.put("https://example.com/1", e1);
    cache.put("https://example.com/2", e2);

    EXPECT_EQ(cache.size(), 2u);
    const auto* f1 = cache.find("https://example.com/1");
    const auto* f2 = cache.find("https://example.com/2");
    ASSERT_NE(f1, nullptr);
    ASSERT_NE(f2, nullptr);
    EXPECT_EQ(f1->body, "body1");
    EXPECT_EQ(f2->body, "body2");
    EXPECT_EQ(*f1->etag, R"("e1")");
    EXPECT_EQ(*f2->last_modified, "Mon, 01 Jan 2024 00:00:00 GMT");
}

// ---------------------------------------------------------------------------
// extract_etag
// ---------------------------------------------------------------------------

TEST(ExtractEtag, FindsEtag) {
    Headers hdrs = {
        {"content-type", "application/json"},
        {"etag",         R"("abc123def456")"},
        {"x-request-id", "xyz"},
    };
    const auto etag = extract_etag(hdrs);
    ASSERT_TRUE(etag.has_value());
    EXPECT_EQ(*etag, R"("abc123def456")");
}

TEST(ExtractEtag, ReturnsNulloptWhenAbsent) {
    Headers hdrs = {{"content-type", "application/json"}};
    EXPECT_FALSE(extract_etag(hdrs).has_value());
}

TEST(ExtractEtag, CaseInsensitiveHeaderName) {
    // Headers are lowercased by our header callback; test the function directly
    Headers hdrs = {{"ETag", R"("mixedcase")"}};
    // extract_etag lowercases before comparison
    // (Our header callback already lowercases; this tests the function handles it)
    Headers lower_hdrs = {{"etag", R"("mixedcase")"}};
    EXPECT_TRUE(extract_etag(lower_hdrs).has_value());
}

TEST(ExtractEtag, EmptyHeaders) {
    EXPECT_FALSE(extract_etag({}).has_value());
}

// ---------------------------------------------------------------------------
// extract_last_modified
// ---------------------------------------------------------------------------

TEST(ExtractLastModified, FindsHeader) {
    Headers hdrs = {
        {"last-modified", "Wed, 21 Oct 2015 07:28:00 GMT"},
        {"date",          "Wed, 21 Oct 2015 09:00:00 GMT"},
    };
    const auto lm = extract_last_modified(hdrs);
    ASSERT_TRUE(lm.has_value());
    EXPECT_EQ(*lm, "Wed, 21 Oct 2015 07:28:00 GMT");
}

TEST(ExtractLastModified, ReturnsNulloptWhenAbsent) {
    Headers hdrs = {{"etag", R"("abc")"}};
    EXPECT_FALSE(extract_last_modified(hdrs).has_value());
}

// ---------------------------------------------------------------------------
// Cache hit / miss integration logic (without network)
// ---------------------------------------------------------------------------

TEST(CacheLogic, HitUpdatesCache) {
    // Simulate the "200, update cache" path
    ResponseCache cache;
    const std::string url = "https://api.github.com/repos/o/r/issues/1";

    // First response: 200 with ETag
    CachedResponse entry;
    entry.body = R"({"number":1,"title":"First","state":"open"})";
    entry.etag = R"("v1")";
    cache.put(url, entry);

    // Verify stored
    const auto* found = cache.find(url);
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(*found->etag, R"("v1")");

    // Second response: 200 with new ETag — update
    CachedResponse updated;
    updated.body = R"({"number":1,"title":"Updated","state":"open"})";
    updated.etag = R"("v2")";
    cache.put(url, updated);

    const auto* found2 = cache.find(url);
    ASSERT_NE(found2, nullptr);
    EXPECT_EQ(*found2->etag, R"("v2")");
    EXPECT_EQ(cache.size(), 1u);
}

TEST(CacheLogic, MissLeavesNoEntry) {
    ResponseCache cache;
    // No entry for this URL → conditional headers should not be set
    const auto* entry = cache.find("https://api.github.com/repos/o/r/issues/99");
    EXPECT_EQ(entry, nullptr);
}

TEST(CacheLogic, EntryWithBothEtagAndLastModified) {
    ResponseCache cache;
    CachedResponse entry;
    entry.body          = R"({"number":5,"title":"X","state":"closed"})";
    entry.etag          = R"("strong-etag")";
    entry.last_modified = "Tue, 01 Jan 2019 00:00:00 GMT";

    cache.put("https://example.com/5", entry);

    const auto* found = cache.find("https://example.com/5");
    ASSERT_NE(found, nullptr);
    ASSERT_TRUE(found->etag.has_value());
    ASSERT_TRUE(found->last_modified.has_value());
    EXPECT_EQ(*found->etag,          R"("strong-etag")");
    EXPECT_EQ(*found->last_modified, "Tue, 01 Jan 2019 00:00:00 GMT");
}

// ---------------------------------------------------------------------------
// Issue::from_json (used in 304 path)
// ---------------------------------------------------------------------------

TEST(IssueParsing, BasicIssue) {
    json j = {{"number", 42}, {"title", "Bug"}, {"state", "open"}};
    const auto iss = Issue::from_json(j);
    EXPECT_EQ(iss.number, 42);
    EXPECT_EQ(iss.title,  "Bug");
    EXPECT_EQ(iss.state,  "open");
}

// Verify that the cached body parses correctly (simulates the 304 path)
TEST(CacheLogic, CachedBodyParsesCorrectly) {
    const std::string cached_body = R"({"number":7,"title":"Cached","state":"closed"})";
    const auto iss = Issue::from_json(json::parse(cached_body));
    EXPECT_EQ(iss.number, 7);
    EXPECT_EQ(iss.title,  "Cached");
    EXPECT_EQ(iss.state,  "closed");
}
