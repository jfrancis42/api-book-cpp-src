#include "pagination.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// parse_link_header
// ---------------------------------------------------------------------------

TEST(ParseLinkHeader, EmptyReturnsAllNullopt) {
    const auto lh = parse_link_header("");
    EXPECT_FALSE(lh.next.has_value());
    EXPECT_FALSE(lh.prev.has_value());
    EXPECT_FALSE(lh.last.has_value());
    EXPECT_FALSE(lh.first.has_value());
}

TEST(ParseLinkHeader, SingleNext) {
    const auto lh = parse_link_header(
        R"(<https://api.github.com/repos/o/r/issues?page=2>; rel="next")");
    ASSERT_TRUE(lh.next.has_value());
    EXPECT_EQ(*lh.next, "https://api.github.com/repos/o/r/issues?page=2");
    EXPECT_FALSE(lh.last.has_value());
}

TEST(ParseLinkHeader, NextAndLast) {
    const auto lh = parse_link_header(
        R"(<https://api.github.com/repos/o/r/issues?page=2>; rel="next", )"
        R"(<https://api.github.com/repos/o/r/issues?page=5>; rel="last")");
    ASSERT_TRUE(lh.next.has_value());
    ASSERT_TRUE(lh.last.has_value());
    EXPECT_EQ(*lh.next, "https://api.github.com/repos/o/r/issues?page=2");
    EXPECT_EQ(*lh.last, "https://api.github.com/repos/o/r/issues?page=5");
    EXPECT_FALSE(lh.prev.has_value());
}

TEST(ParseLinkHeader, AllFourRelTypes) {
    const auto lh = parse_link_header(
        R"(<https://example.com/?page=1>; rel="first", )"
        R"(<https://example.com/?page=4>; rel="prev", )"
        R"(<https://example.com/?page=6>; rel="next", )"
        R"(<https://example.com/?page=10>; rel="last")");
    ASSERT_TRUE(lh.first.has_value());
    ASSERT_TRUE(lh.prev.has_value());
    ASSERT_TRUE(lh.next.has_value());
    ASSERT_TRUE(lh.last.has_value());
    EXPECT_EQ(*lh.first, "https://example.com/?page=1");
    EXPECT_EQ(*lh.prev,  "https://example.com/?page=4");
    EXPECT_EQ(*lh.next,  "https://example.com/?page=6");
    EXPECT_EQ(*lh.last,  "https://example.com/?page=10");
}

TEST(ParseLinkHeader, ExtraWhitespaceAroundComma) {
    const auto lh = parse_link_header(
        R"(  <https://example.com/?page=2>; rel="next"  ,  )"
        R"(<https://example.com/?page=5>; rel="last"  )");
    EXPECT_TRUE(lh.next.has_value());
    EXPECT_TRUE(lh.last.has_value());
}

TEST(ParseLinkHeader, LastPageHasNoPrev) {
    // Last page: only first and prev
    const auto lh = parse_link_header(
        R"(<https://example.com/?page=1>; rel="first", )"
        R"(<https://example.com/?page=9>; rel="prev")");
    EXPECT_TRUE(lh.first.has_value());
    EXPECT_TRUE(lh.prev.has_value());
    EXPECT_FALSE(lh.next.has_value());
    EXPECT_FALSE(lh.last.has_value());
}

TEST(ParseLinkHeader, UrlWithQueryParams) {
    const auto lh = parse_link_header(
        R"(<https://api.github.com/user/repos?page=3&per_page=100&sort=stars>; rel="next")");
    ASSERT_TRUE(lh.next.has_value());
    EXPECT_EQ(*lh.next,
        "https://api.github.com/user/repos?page=3&per_page=100&sort=stars");
}

TEST(ParseLinkHeader, MissingRelAttribute) {
    // A link without rel should be ignored
    const auto lh = parse_link_header(
        R"(<https://example.com/nope>; type="text/html", )"
        R"(<https://example.com/next>; rel="next")");
    ASSERT_TRUE(lh.next.has_value());
    EXPECT_EQ(*lh.next, "https://example.com/next");
}

// ---------------------------------------------------------------------------
// Mock fetcher for PageIterator and collect_all tests
// ---------------------------------------------------------------------------

// Build a mock fetcher from a list of (body_json, optional_link_header) pages.
// The first page is fetched by any URL (we pass the first URL in tests).
// Subsequent pages use the "next" URL from the previous Link header.
struct MockFetcher {
    struct Page {
        std::string body;
        std::string link_header; // raw Link header value, empty if last page
    };

    std::vector<Page> pages;
    int fetch_count = 0;

    std::optional<PageResult> operator()(const std::string& /*url*/) {
        if (fetch_count >= static_cast<int>(pages.size())) return std::nullopt;
        const auto& p = pages[fetch_count++];
        PageResult r;
        r.body  = p.body;
        r.links = parse_link_header(p.link_header);
        return r;
    }
};

// Simple domain type for tests
struct Item {
    int id;
    std::string name;
    static Item from_json(const json& j) {
        return {j.at("id").get<int>(), j.at("name").get<std::string>()};
    }
};

// ---------------------------------------------------------------------------
// collect_all tests
// ---------------------------------------------------------------------------

TEST(CollectAll, SinglePage) {
    MockFetcher mock;
    mock.pages = {
        {R"([{"id":1,"name":"a"},{"id":2,"name":"b"}])", ""}
    };

    const auto items = collect_all<Item>(
        "https://example.com/items",
        [&](const std::string& url) { return mock(url); },
        Item::from_json);

    EXPECT_EQ(mock.fetch_count, 1);
    ASSERT_EQ(items.size(), 2u);
    EXPECT_EQ(items[0].id,   1);
    EXPECT_EQ(items[1].name, "b");
}

TEST(CollectAll, TwoPages) {
    MockFetcher mock;
    mock.pages = {
        {R"([{"id":1,"name":"a"},{"id":2,"name":"b"}])",
         R"(<https://example.com/items?page=2>; rel="next")"},
        {R"([{"id":3,"name":"c"}])", ""}
    };

    const auto items = collect_all<Item>(
        "https://example.com/items",
        [&](const std::string& url) { return mock(url); },
        Item::from_json);

    EXPECT_EQ(mock.fetch_count, 2);
    ASSERT_EQ(items.size(), 3u);
    EXPECT_EQ(items[2].id,   3);
    EXPECT_EQ(items[2].name, "c");
}

TEST(CollectAll, ThreePagesAllItems) {
    MockFetcher mock;
    mock.pages = {
        {R"([{"id":1,"name":"x"}])",
         R"(<https://x.com/p2>; rel="next")"},
        {R"([{"id":2,"name":"y"}])",
         R"(<https://x.com/p3>; rel="next")"},
        {R"([{"id":3,"name":"z"}])", ""},
    };

    const auto items = collect_all<Item>(
        "https://x.com/p1",
        [&](const std::string& url) { return mock(url); },
        Item::from_json);

    EXPECT_EQ(mock.fetch_count, 3);
    ASSERT_EQ(items.size(), 3u);
    EXPECT_EQ(items[0].id, 1);
    EXPECT_EQ(items[1].id, 2);
    EXPECT_EQ(items[2].id, 3);
}

TEST(CollectAll, EmptyFirstPage) {
    MockFetcher mock;
    mock.pages = {
        {R"([])", ""}
    };

    const auto items = collect_all<Item>(
        "https://example.com/items",
        [&](const std::string& url) { return mock(url); },
        Item::from_json);

    EXPECT_EQ(mock.fetch_count, 1);
    EXPECT_TRUE(items.empty());
}

// ---------------------------------------------------------------------------
// PageIterator tests (using range-based for)
// ---------------------------------------------------------------------------

TEST(PageIterator, IteratesSinglePage) {
    MockFetcher mock;
    mock.pages = {
        {R"([{"id":10,"name":"foo"},{"id":20,"name":"bar"}])", ""}
    };

    std::vector<int> ids;
    PageIterator<Item> it("https://example.com/items",
                          [&](const std::string& url){ return mock(url); },
                          Item::from_json);
    for (auto& item : it) {
        ids.push_back(item.id);
    }

    EXPECT_EQ(mock.fetch_count, 1);
    ASSERT_EQ(ids.size(), 2u);
    EXPECT_EQ(ids[0], 10);
    EXPECT_EQ(ids[1], 20);
}

TEST(PageIterator, IteratesTwoPages) {
    MockFetcher mock;
    mock.pages = {
        {R"([{"id":1,"name":"a"},{"id":2,"name":"b"}])",
         R"(<https://p2>; rel="next")"},
        {R"([{"id":3,"name":"c"}])", ""}
    };

    std::vector<int> ids;
    PageIterator<Item> it("https://p1",
                          [&](const std::string& url){ return mock(url); },
                          Item::from_json);
    for (auto& item : it) {
        ids.push_back(item.id);
    }

    EXPECT_EQ(mock.fetch_count, 2);
    ASSERT_EQ(ids.size(), 3u);
    EXPECT_EQ(ids[0], 1);
    EXPECT_EQ(ids[1], 2);
    EXPECT_EQ(ids[2], 3);
}

TEST(PageIterator, StopsWhenFetcherReturnsNullopt) {
    // Fetcher that returns nullopt immediately
    auto fetcher = [](const std::string&) -> std::optional<PageResult> {
        return std::nullopt;
    };

    std::vector<Item> items;
    PageIterator<Item> it("https://example.com",
                          fetcher, Item::from_json);
    for (auto& item : it) {
        items.push_back(item);
    }

    EXPECT_TRUE(items.empty());
}

TEST(PageIterator, CountFetchesIsLazy) {
    // First page fetched eagerly in the constructor.
    // Subsequent pages are fetched lazily when the current page is exhausted.
    int fetch_count = 0;
    MockFetcher mock;
    mock.pages = {
        // Two items on page 1 so we can increment within the page
        {R"([{"id":1,"name":"a"},{"id":2,"name":"b"}])",
         R"(<https://p2>; rel="next")"},
        {R"([{"id":3,"name":"c"}])",
         R"(<https://p3>; rel="next")"},
        {R"([{"id":4,"name":"d"}])", ""},
    };
    auto fetcher = [&](const std::string& url) {
        ++fetch_count;
        return mock(url);
    };

    PageIterator<Item> it("https://p1", fetcher, Item::from_json);
    // After construction the first page is fetched eagerly
    EXPECT_EQ(fetch_count, 1);

    auto beg = it.begin();
    // beg now points to item 0 (id=1) of page 1.
    // Incrementing stays within page 1 — no new fetch.
    ++beg;  // points to item 1 (id=2) of page 1
    EXPECT_EQ(fetch_count, 1);

    // Incrementing past the last item of page 1 triggers fetch of page 2
    ++beg;  // exhausts page 1, triggers fetch of page 2
    EXPECT_EQ(fetch_count, 2);

    // Incrementing past last item of page 2 triggers fetch of page 3
    ++beg;
    EXPECT_EQ(fetch_count, 3);
}
