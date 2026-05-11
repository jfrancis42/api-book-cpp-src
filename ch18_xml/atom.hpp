#pragma once
#include <pugixml.hpp>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>

// ---------------------------------------------------------------------------
// Atom feed structures
// ---------------------------------------------------------------------------

struct AtomEntry {
    std::string id;
    std::string title;
    std::string link;       // href attribute of <link rel="alternate">
    std::string updated;    // ISO 8601 timestamp string
    std::optional<std::string> summary;
    std::optional<std::string> author_name;
};

struct AtomFeed {
    std::string id;
    std::string title;
    std::string updated;
    std::vector<AtomEntry> entries;
};

// ---------------------------------------------------------------------------
// AtomParser
//
// Parses Atom 1.0 (RFC 4287) XML feeds using pugixml.
// Supports XPath queries for flexible data extraction.
// ---------------------------------------------------------------------------
class AtomParser {
public:
    // Parse from a string (for testing and when you already have the body).
    static AtomFeed parse(const std::string& xml);

    // XPath: find all <link> hrefs within entry elements.
    static std::vector<std::string> entry_links(const pugi::xml_document& doc);

    // XPath: find all entry titles matching a prefix.
    static std::vector<AtomEntry> entries_matching(
        const pugi::xml_document& doc,
        const std::string& title_prefix);

    // Build a simple Atom feed document and serialize it to a string.
    static std::string build_feed(const AtomFeed& feed);

    // Namespace-aware child lookup: tries both with and without "atom:" prefix.
    static pugi::xml_node find_child(const pugi::xml_node& parent,
                                     const char* name);
};
