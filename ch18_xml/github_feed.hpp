#pragma once
#include "atom.hpp"
#include <string>

// ---------------------------------------------------------------------------
// GitHubActivityFeed
//
// Fetches GitHub's public Atom activity feed for a user:
//   https://github.com/<username>.atom
//
// GitHub's activity feed is not part of the REST API but is served as
// standard Atom 1.0 XML from the main github.com domain.
// ---------------------------------------------------------------------------
class GitHubActivityFeed {
public:
    explicit GitHubActivityFeed(std::string token = "");

    // Fetch and parse the public activity feed for a user.
    AtomFeed get_user_activity(const std::string& username);

private:
    std::string token_;

    std::string fetch_xml(const std::string& url);
};
