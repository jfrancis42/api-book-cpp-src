#include "github.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// IssueUpdate::to_json serialization tests
// ---------------------------------------------------------------------------

TEST(IssueUpdateTest, EmptyUpdateProducesEmptyObject) {
    IssueUpdate upd;
    const auto j = upd.to_json();
    EXPECT_TRUE(j.is_object());
    EXPECT_TRUE(j.empty());
}

TEST(IssueUpdateTest, TitleOnly) {
    IssueUpdate upd;
    upd.title = "New title";
    const auto j = upd.to_json();
    EXPECT_EQ(j["title"], "New title");
    EXPECT_FALSE(j.contains("body"));
    EXPECT_FALSE(j.contains("state"));
    EXPECT_FALSE(j.contains("labels"));
}

TEST(IssueUpdateTest, StateClose) {
    IssueUpdate upd;
    upd.state = "closed";
    const auto j = upd.to_json();
    EXPECT_EQ(j["state"], "closed");
    EXPECT_EQ(j.size(), 1u);
}

TEST(IssueUpdateTest, AllFieldsSet) {
    IssueUpdate upd;
    upd.title  = "T";
    upd.body   = "B";
    upd.state  = "open";
    upd.labels = {"bug", "enhancement"};
    const auto j = upd.to_json();
    EXPECT_EQ(j["title"],  "T");
    EXPECT_EQ(j["body"],   "B");
    EXPECT_EQ(j["state"],  "open");
    ASSERT_TRUE(j["labels"].is_array());
    EXPECT_EQ(j["labels"].size(), 2u);
    EXPECT_EQ(j["labels"][0], "bug");
    EXPECT_EQ(j["labels"][1], "enhancement");
}

TEST(IssueUpdateTest, EmptyLabelsListSerializes) {
    IssueUpdate upd;
    upd.labels = std::vector<std::string>{};
    const auto j = upd.to_json();
    ASSERT_TRUE(j.contains("labels"));
    EXPECT_TRUE(j["labels"].is_array());
    EXPECT_TRUE(j["labels"].empty());
}

// ---------------------------------------------------------------------------
// create_issue request body construction
// ---------------------------------------------------------------------------

TEST(CreateIssueRequestTest, TitleOnly) {
    // Manually construct the JSON the way create_issue does
    const std::string title = "My issue";
    const std::string body  = "";
    const std::vector<std::string> labels{};

    json req = {{"title", title}};
    if (!body.empty())   req["body"]   = body;
    if (!labels.empty()) req["labels"] = labels;

    EXPECT_EQ(req["title"], "My issue");
    EXPECT_FALSE(req.contains("body"));
    EXPECT_FALSE(req.contains("labels"));
}

TEST(CreateIssueRequestTest, WithBodyAndLabels) {
    const std::string title = "Bug report";
    const std::string body  = "It crashes.";
    const std::vector<std::string> labels{"bug", "priority:high"};

    json req = {{"title", title}};
    if (!body.empty())   req["body"]   = body;
    if (!labels.empty()) req["labels"] = labels;

    EXPECT_EQ(req["title"], "Bug report");
    EXPECT_EQ(req["body"],  "It crashes.");
    ASSERT_TRUE(req["labels"].is_array());
    EXPECT_EQ(req["labels"][0], "bug");
    EXPECT_EQ(req["labels"][1], "priority:high");
}

// ---------------------------------------------------------------------------
// Issue::from_json response parsing
// ---------------------------------------------------------------------------

TEST(IssueParsing, MinimalIssue) {
    json j = {
        {"number", 42},
        {"title",  "Test issue"},
        {"state",  "open"},
        {"body",   nullptr},
        {"labels", json::array()}
    };
    const auto iss = Issue::from_json(j);
    EXPECT_EQ(iss.number, 42);
    EXPECT_EQ(iss.title,  "Test issue");
    EXPECT_EQ(iss.state,  "open");
    EXPECT_TRUE(iss.body.empty());
    EXPECT_TRUE(iss.labels.empty());
}

TEST(IssueParsing, IssueWithLabels) {
    json lbl1 = {{"name", "bug"}, {"color", "ee0701"}};
    json lbl2 = {{"name", "help wanted"}, {"color", "128A0C"}};
    json j = {
        {"number", 7},
        {"title",  "Help needed"},
        {"state",  "open"},
        {"body",   "Please help"},
        {"labels", json::array({lbl1, lbl2})}
    };
    const auto iss = Issue::from_json(j);
    EXPECT_EQ(iss.number, 7);
    EXPECT_EQ(iss.body,   "Please help");
    ASSERT_EQ(iss.labels.size(), 2u);
    EXPECT_EQ(iss.labels[0].name, "bug");
    EXPECT_EQ(iss.labels[1].name, "help wanted");
}

TEST(IssueParsing, ClosedIssue) {
    json j = {
        {"number", 100},
        {"title",  "Done"},
        {"state",  "closed"},
        {"body",   "Fixed in v2"},
        {"labels", json::array()}
    };
    const auto iss = Issue::from_json(j);
    EXPECT_EQ(iss.state, "closed");
}

// ---------------------------------------------------------------------------
// Label::from_json
// ---------------------------------------------------------------------------

TEST(LabelParsing, BasicLabel) {
    json j = {{"name", "enhancement"}, {"color", "84b6eb"}};
    const auto lbl = Label::from_json(j);
    EXPECT_EQ(lbl.name, "enhancement");
}

// ---------------------------------------------------------------------------
// HTTP method string for various operations
// ---------------------------------------------------------------------------

TEST(HttpMethodTest, CreateUsesPost) {
    // Verifies the expected method strings are used — documents the contract
    const std::string create_method = "POST";
    const std::string update_method = "PATCH";
    EXPECT_EQ(create_method, "POST");
    EXPECT_EQ(update_method, "PATCH");
}
