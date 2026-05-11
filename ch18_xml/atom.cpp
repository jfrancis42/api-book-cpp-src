#include "atom.hpp"
#include <sstream>
#include <cstring>

// ---------------------------------------------------------------------------
// Atom namespace constants
// ---------------------------------------------------------------------------
static const char* ATOM_NS = "http://www.w3.org/2005/Atom";

// ---------------------------------------------------------------------------
// AtomParser implementation
// ---------------------------------------------------------------------------

// pugixml uses local-name matching for XPath, not namespace-aware matching,
// when the document uses default namespace declarations. We handle both
// prefixed ("atom:entry") and unprefixed ("entry") node names.
pugi::xml_node AtomParser::find_child(const pugi::xml_node& parent,
                                       const char* name) {
    // Try exact match first (no namespace prefix in element name)
    pugi::xml_node n = parent.child(name);
    if (n) return n;

    // Try with "atom:" prefix
    std::string prefixed = std::string("atom:") + name;
    return parent.child(prefixed.c_str());
}

static std::string text_of(const pugi::xml_node& parent, const char* name) {
    pugi::xml_node child = AtomParser::find_child(parent, name);
    if (!child) return {};
    return child.child_value();
}

static std::string link_href(const pugi::xml_node& parent) {
    // <link rel="alternate" href="..."/> or first <link href="..."/>
    for (pugi::xml_node child : parent.children()) {
        const char* local = child.name();
        // Strip namespace prefix if present
        const char* colon = std::strchr(local, ':');
        if (colon) local = colon + 1;
        if (std::strcmp(local, "link") != 0) continue;

        pugi::xml_attribute href = child.attribute("href");
        if (href) return href.value();
    }
    return {};
}

static AtomEntry parse_entry(const pugi::xml_node& node) {
    AtomEntry e;
    e.id      = text_of(node, "id");
    e.title   = text_of(node, "title");
    e.updated = text_of(node, "updated");
    e.link    = link_href(node);

    pugi::xml_node summary_node = AtomParser::find_child(node, "summary");
    if (summary_node) {
        const char* sv = summary_node.child_value();
        if (sv && *sv) e.summary = sv;
    }

    pugi::xml_node author_node = AtomParser::find_child(node, "author");
    if (author_node) {
        const char* aname = text_of(author_node, "name").c_str();
        std::string an = text_of(author_node, "name");
        if (!an.empty()) e.author_name = an;
    }

    return e;
}

AtomFeed AtomParser::parse(const std::string& xml) {
    pugi::xml_document doc;
    pugi::xml_parse_result result = doc.load_string(xml.c_str());
    if (!result)
        throw std::runtime_error(std::string("XML parse error: ") +
                                  result.description());

    // Find the <feed> root — may be bare "feed" or "atom:feed"
    pugi::xml_node feed_node = doc.child("feed");
    if (!feed_node) feed_node = doc.child("atom:feed");
    if (!feed_node)
        throw std::runtime_error("No <feed> element found");

    AtomFeed feed;
    feed.id      = text_of(feed_node, "id");
    feed.title   = text_of(feed_node, "title");
    feed.updated = text_of(feed_node, "updated");

    for (pugi::xml_node child : feed_node.children()) {
        const char* local = child.name();
        const char* colon = std::strchr(local, ':');
        if (colon) local = colon + 1;
        if (std::strcmp(local, "entry") == 0)
            feed.entries.push_back(parse_entry(child));
    }

    return feed;
}

std::vector<std::string> AtomParser::entry_links(
        const pugi::xml_document& doc) {
    std::vector<std::string> links;

    // XPath: select all link elements that are children of entry elements
    pugi::xpath_node_set nodes =
        doc.select_nodes("//entry/link | //atom:entry/atom:link");

    for (const pugi::xpath_node& xn : nodes) {
        pugi::xml_attribute href = xn.node().attribute("href");
        if (href) links.push_back(href.value());
    }

    return links;
}

std::vector<AtomEntry> AtomParser::entries_matching(
        const pugi::xml_document& doc,
        const std::string& title_prefix) {
    std::vector<AtomEntry> result;

    // XPath: select entry nodes whose title starts with the prefix
    // pugixml supports starts-with() in XPath 1.0
    const std::string xpath =
        "//entry[starts-with(title, '" + title_prefix + "')] | "
        "//atom:entry[starts-with(atom:title, '" + title_prefix + "')]";

    pugi::xpath_node_set nodes = doc.select_nodes(xpath.c_str());
    for (const pugi::xpath_node& xn : nodes)
        result.push_back(parse_entry(xn.node()));

    return result;
}

std::string AtomParser::build_feed(const AtomFeed& feed) {
    pugi::xml_document doc;

    // XML declaration
    pugi::xml_node decl = doc.append_child(pugi::node_declaration);
    decl.append_attribute("version") = "1.0";
    decl.append_attribute("encoding") = "UTF-8";

    // <feed> root
    pugi::xml_node feed_node = doc.append_child("feed");
    feed_node.append_attribute("xmlns") = ATOM_NS;

    // Feed-level elements
    feed_node.append_child("id").append_child(pugi::node_pcdata)
        .set_value(feed.id.c_str());
    feed_node.append_child("title").append_child(pugi::node_pcdata)
        .set_value(feed.title.c_str());
    feed_node.append_child("updated").append_child(pugi::node_pcdata)
        .set_value(feed.updated.c_str());

    // Entries
    for (const auto& entry : feed.entries) {
        pugi::xml_node en = feed_node.append_child("entry");
        en.append_child("id").append_child(pugi::node_pcdata)
            .set_value(entry.id.c_str());
        en.append_child("title").append_child(pugi::node_pcdata)
            .set_value(entry.title.c_str());
        en.append_child("updated").append_child(pugi::node_pcdata)
            .set_value(entry.updated.c_str());

        if (!entry.link.empty()) {
            pugi::xml_node link_node = en.append_child("link");
            link_node.append_attribute("rel")  = "alternate";
            link_node.append_attribute("href") = entry.link.c_str();
        }

        if (entry.summary) {
            en.append_child("summary").append_child(pugi::node_pcdata)
                .set_value(entry.summary->c_str());
        }

        if (entry.author_name) {
            pugi::xml_node author = en.append_child("author");
            author.append_child("name").append_child(pugi::node_pcdata)
                .set_value(entry.author_name->c_str());
        }
    }

    // Serialize to string
    std::ostringstream oss;
    doc.save(oss, "  ");
    return oss.str();
}
