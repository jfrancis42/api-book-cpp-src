#include "atom.hpp"
#include <gtest/gtest.h>
#include <pugixml.hpp>

// ---------------------------------------------------------------------------
// Sample Atom feed XML (minimal, no namespace prefix on elements)
// ---------------------------------------------------------------------------
static const char* SAMPLE_ATOM = R"(<?xml version="1.0" encoding="UTF-8"?>
<feed xmlns="http://www.w3.org/2005/Atom">
  <id>tag:github.com,2008:UserPushEvent/123</id>
  <title>activity for torvalds</title>
  <updated>2024-12-01T10:00:00Z</updated>
  <entry>
    <id>tag:github.com,2008:event/1</id>
    <title>torvalds pushed to linux</title>
    <link rel="alternate" href="https://github.com/torvalds/linux/commit/abc"/>
    <updated>2024-12-01T09:00:00Z</updated>
    <summary>Merge branch 'net'</summary>
    <author><name>torvalds</name></author>
  </entry>
  <entry>
    <id>tag:github.com,2008:event/2</id>
    <title>torvalds starred gcc</title>
    <link rel="alternate" href="https://github.com/gcc-mirror/gcc"/>
    <updated>2024-12-01T08:00:00Z</updated>
    <author><name>torvalds</name></author>
  </entry>
  <entry>
    <id>tag:github.com,2008:event/3</id>
    <title>bjarne forked cpp-docs</title>
    <link rel="alternate" href="https://github.com/bjarne/cpp-docs"/>
    <updated>2024-12-01T07:30:00Z</updated>
    <author><name>bjarne</name></author>
  </entry>
</feed>
)";

// ---------------------------------------------------------------------------
// AtomParser::parse tests
// ---------------------------------------------------------------------------
TEST(AtomParser, ParsesFeedMetadata) {
    AtomFeed feed = AtomParser::parse(SAMPLE_ATOM);
    EXPECT_FALSE(feed.title.empty());
    EXPECT_EQ(feed.title, "activity for torvalds");
    EXPECT_EQ(feed.updated, "2024-12-01T10:00:00Z");
}

TEST(AtomParser, ParsesEntryCount) {
    AtomFeed feed = AtomParser::parse(SAMPLE_ATOM);
    EXPECT_EQ(feed.entries.size(), 3u);
}

TEST(AtomParser, ParsesFirstEntry) {
    AtomFeed feed = AtomParser::parse(SAMPLE_ATOM);
    const AtomEntry& e = feed.entries[0];
    EXPECT_EQ(e.title, "torvalds pushed to linux");
    EXPECT_EQ(e.link,  "https://github.com/torvalds/linux/commit/abc");
    EXPECT_EQ(e.updated, "2024-12-01T09:00:00Z");
    ASSERT_TRUE(e.summary.has_value());
    EXPECT_EQ(*e.summary, "Merge branch 'net'");
    ASSERT_TRUE(e.author_name.has_value());
    EXPECT_EQ(*e.author_name, "torvalds");
}

TEST(AtomParser, ParsesEntryWithNoSummary) {
    AtomFeed feed = AtomParser::parse(SAMPLE_ATOM);
    // Entry 2 has no <summary>
    EXPECT_FALSE(feed.entries[1].summary.has_value());
}

TEST(AtomParser, ParsesEntryLinks) {
    AtomFeed feed = AtomParser::parse(SAMPLE_ATOM);
    EXPECT_EQ(feed.entries[0].link, "https://github.com/torvalds/linux/commit/abc");
    EXPECT_EQ(feed.entries[1].link, "https://github.com/gcc-mirror/gcc");
    EXPECT_EQ(feed.entries[2].link, "https://github.com/bjarne/cpp-docs");
}

TEST(AtomParser, RejectsInvalidXml) {
    EXPECT_THROW(AtomParser::parse("<not valid xml <><"), std::runtime_error);
}

TEST(AtomParser, RejectsXmlWithNoFeedElement) {
    EXPECT_THROW(AtomParser::parse("<root><child/></root>"), std::runtime_error);
}

// ---------------------------------------------------------------------------
// XPath queries
// ---------------------------------------------------------------------------
TEST(AtomParser, EntryLinksXPath) {
    pugi::xml_document doc;
    doc.load_string(SAMPLE_ATOM);

    auto links = AtomParser::entry_links(doc);
    // Should find all 3 link hrefs
    EXPECT_EQ(links.size(), 3u);
    EXPECT_EQ(links[0], "https://github.com/torvalds/linux/commit/abc");
}

TEST(AtomParser, EntriesMatchingTitlePrefix) {
    pugi::xml_document doc;
    doc.load_string(SAMPLE_ATOM);

    auto matches = AtomParser::entries_matching(doc, "torvalds");
    // 2 entries start with "torvalds"
    EXPECT_EQ(matches.size(), 2u);
    for (const auto& e : matches)
        EXPECT_EQ(e.title.substr(0, 8), "torvalds");
}

TEST(AtomParser, EntriesMatchingTitlePrefixNoMatch) {
    pugi::xml_document doc;
    doc.load_string(SAMPLE_ATOM);

    auto matches = AtomParser::entries_matching(doc, "nonexistent");
    EXPECT_EQ(matches.size(), 0u);
}

// ---------------------------------------------------------------------------
// XML serialization: build_feed
// ---------------------------------------------------------------------------
TEST(AtomParser, BuildFeedProducesValidXml) {
    AtomFeed feed;
    feed.id      = "urn:test:feed:1";
    feed.title   = "Test Feed";
    feed.updated = "2024-12-01T00:00:00Z";

    AtomEntry e1;
    e1.id      = "urn:test:entry:1";
    e1.title   = "First Entry";
    e1.link    = "https://example.com/1";
    e1.updated = "2024-12-01T00:00:00Z";
    e1.summary = "A summary";
    feed.entries.push_back(e1);

    AtomEntry e2;
    e2.id      = "urn:test:entry:2";
    e2.title   = "Second Entry";
    e2.link    = "https://example.com/2";
    e2.updated = "2024-11-30T00:00:00Z";
    e2.author_name = "Test Author";
    feed.entries.push_back(e2);

    std::string xml = AtomParser::build_feed(feed);

    EXPECT_FALSE(xml.empty());
    EXPECT_NE(xml.find("Test Feed"), std::string::npos);
    EXPECT_NE(xml.find("First Entry"), std::string::npos);
    EXPECT_NE(xml.find("Second Entry"), std::string::npos);
    EXPECT_NE(xml.find("A summary"), std::string::npos);
    EXPECT_NE(xml.find("Test Author"), std::string::npos);
}

TEST(AtomParser, BuildAndReparseFeed) {
    AtomFeed original;
    original.id      = "urn:test:roundtrip";
    original.title   = "Roundtrip Feed";
    original.updated = "2024-12-01T12:00:00Z";

    AtomEntry e;
    e.id      = "urn:test:e:1";
    e.title   = "Round Trip Entry";
    e.link    = "https://example.com/rt";
    e.updated = "2024-12-01T11:00:00Z";
    e.summary = "Testing round trip";
    original.entries.push_back(e);

    // Serialize
    std::string xml = AtomParser::build_feed(original);
    ASSERT_FALSE(xml.empty());

    // Re-parse
    AtomFeed reparsed = AtomParser::parse(xml);

    EXPECT_EQ(reparsed.title, "Roundtrip Feed");
    ASSERT_EQ(reparsed.entries.size(), 1u);
    EXPECT_EQ(reparsed.entries[0].title, "Round Trip Entry");
    EXPECT_EQ(reparsed.entries[0].link,  "https://example.com/rt");
    ASSERT_TRUE(reparsed.entries[0].summary.has_value());
    EXPECT_EQ(*reparsed.entries[0].summary, "Testing round trip");
}

TEST(AtomParser, BuildFeedWithAtomNamespace) {
    AtomFeed feed;
    feed.id      = "urn:test:ns";
    feed.title   = "NS Test";
    feed.updated = "2024-01-01T00:00:00Z";

    std::string xml = AtomParser::build_feed(feed);
    EXPECT_NE(xml.find("http://www.w3.org/2005/Atom"), std::string::npos);
}

// ---------------------------------------------------------------------------
// Empty feed parsing
// ---------------------------------------------------------------------------
TEST(AtomParser, ParsesEmptyFeed) {
    const char* empty_feed = R"(<?xml version="1.0"?>
<feed xmlns="http://www.w3.org/2005/Atom">
  <id>urn:empty</id>
  <title>Empty Feed</title>
  <updated>2024-01-01T00:00:00Z</updated>
</feed>)";

    AtomFeed feed = AtomParser::parse(empty_feed);
    EXPECT_EQ(feed.title, "Empty Feed");
    EXPECT_EQ(feed.entries.size(), 0u);
}
