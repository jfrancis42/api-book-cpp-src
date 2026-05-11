#pragma once
#include <nlohmann/json.hpp>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Link header parsing
// ---------------------------------------------------------------------------

struct LinkHeader {
    std::optional<std::string> next;
    std::optional<std::string> prev;
    std::optional<std::string> last;
    std::optional<std::string> first;
};

// Parse a Link header value into a LinkHeader.
// Example: <https://api.github.com/...?page=2>; rel="next",
//          <https://api.github.com/...?page=10>; rel="last"
LinkHeader parse_link_header(const std::string& header_value);

// ---------------------------------------------------------------------------
// Page result
// ---------------------------------------------------------------------------
struct PageResult {
    std::string body;          // Raw JSON body of the page
    LinkHeader  links;
};

// ---------------------------------------------------------------------------
// PageFetcher: a callable that fetches a page by URL.
// Returns std::nullopt when the URL is empty (end of iteration).
// In tests, replaced with a mock.
// ---------------------------------------------------------------------------
using PageFetcher = std::function<std::optional<PageResult>(const std::string& url)>;

// ---------------------------------------------------------------------------
// PageIterator<T>
//
// Forward iterator over paginated API results.
// T must be parseable from a JSON array element (has a from_json static method).
//
// Usage:
//   PageIterator<Issue> it(first_url, fetcher, Issue::from_json);
//   for (auto& issue : it) { ... }
// ---------------------------------------------------------------------------
template<typename T>
class PageIterator {
public:
    using ParseFn = std::function<T(const nlohmann::json&)>;

    explicit PageIterator(std::string first_url,
                          PageFetcher fetcher,
                          ParseFn parse_fn)
        : next_url_(std::move(first_url)),
          fetcher_(std::move(fetcher)),
          parse_fn_(std::move(parse_fn)) {
        advance();
    }

    // Sentinel constructor (end)
    PageIterator() = default;

    bool operator==(const PageIterator& other) const {
        // Both are "done" when item_idx_ >= items_.size() AND next_url_ is empty
        return done_ == other.done_;
    }
    bool operator!=(const PageIterator& other) const { return !(*this == other); }

    T& operator*()  { return items_[item_idx_]; }
    T* operator->() { return &items_[item_idx_]; }

    PageIterator& operator++() {
        ++item_idx_;
        if (item_idx_ >= items_.size()) {
            if (next_url_.empty()) {
                done_ = true;
            } else {
                advance();
            }
        }
        return *this;
    }

    // Range-based for support: begin/end as free functions on the iterator itself
    PageIterator begin() { return std::move(*this); }
    PageIterator end()   { PageIterator e; e.done_ = true; return e; }

private:
    void advance() {
        if (next_url_.empty()) { done_ = true; return; }
        auto result = fetcher_(next_url_);
        if (!result) { done_ = true; return; }

        // Parse items from JSON array
        const auto arr = nlohmann::json::parse(result->body);
        items_.clear();
        item_idx_ = 0;
        for (const auto& j : arr) {
            items_.push_back(parse_fn_(j));
        }
        next_url_ = result->links.next.value_or("");

        if (items_.empty()) {
            if (next_url_.empty()) {
                done_ = true;
            } else {
                // Empty page with a next link — keep going
                advance();
            }
        }
    }

    std::string  next_url_;
    PageFetcher  fetcher_;
    ParseFn      parse_fn_;
    std::vector<T> items_;
    std::size_t    item_idx_{0};
    bool           done_{false};
};

// ---------------------------------------------------------------------------
// collect_all<T>: fetch all pages and return items in a flat vector
// ---------------------------------------------------------------------------
template<typename T>
std::vector<T> collect_all(const std::string& first_url,
                            PageFetcher fetcher,
                            std::function<T(const nlohmann::json&)> parse_fn) {
    std::vector<T> result;
    std::string url = first_url;
    while (!url.empty()) {
        auto page = fetcher(url);
        if (!page) break;
        const auto arr = nlohmann::json::parse(page->body);
        for (const auto& j : arr) result.push_back(parse_fn(j));
        url = page->links.next.value_or("");
    }
    return result;
}
