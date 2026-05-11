#include "service.hpp"
#include "repository.hpp"
#include "domain.hpp"
#include "json_helpers.hpp"
#include "controllers.hpp"
#include <gtest/gtest.h>
#include <curl/curl.h>
#include <drogon/drogon.h>
#include <thread>
#include <mutex>
#include <chrono>
#include <string>
#include <cstdlib>

// ---- HTTP helpers -------------------------------------------------------

namespace {
    std::size_t curl_write(char *ptr, std::size_t, std::size_t n, void *ud) {
        static_cast<std::string *>(ud)->append(ptr, n);
        return n;
    }

    struct Resp {
        long        status{};
        std::string body;
        Json::Value json;
    };

    Resp http(const std::string &method, const std::string &path,
              const std::string &body = "",
              const std::string &token = "")
    {
        const int PORT = 18091;
        Resp r;
        CURL *c = curl_easy_init();
        std::string url = "http://127.0.0.1:" + std::to_string(PORT) + path;
        curl_easy_setopt(c, CURLOPT_URL, url.c_str());
        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, curl_write);
        curl_easy_setopt(c, CURLOPT_WRITEDATA, &r.body);
        curl_easy_setopt(c, CURLOPT_TIMEOUT_MS, 5000L);
        curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);

        struct curl_slist *hdrs = nullptr;
        hdrs = curl_slist_append(hdrs, "Content-Type: application/json");
        if (!token.empty()) {
            std::string auth = "Authorization: Bearer " + token;
            hdrs = curl_slist_append(hdrs, auth.c_str());
        }
        curl_easy_setopt(c, CURLOPT_HTTPHEADER, hdrs);

        if (method == "POST" || method == "PUT") {
            curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, method.c_str());
            curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
            curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
        } else if (method == "DELETE") {
            curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, "DELETE");
        }

        curl_easy_perform(c);
        curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &r.status);
        curl_slist_free_all(hdrs);
        curl_easy_cleanup(c);
        if (!r.body.empty()) { Json::Reader rd; rd.parse(r.body, r.json); }
        return r;
    }
}

// ---- Server start -------------------------------------------------------

static void start_server_once()
{
    static std::once_flag once;
    std::call_once(once, [] {
        drogon::app()
            .addListener("127.0.0.1", 18091)
            .setThreadNum(2)
            .setLogLevel(trantor::Logger::kError);
        std::thread([] { drogon::app().run(); }).detach();
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
    });
}

// ---- Fixture ------------------------------------------------------------

class CompleteServerTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        curl_global_init(CURL_GLOBAL_ALL);
        start_server_once();
    }
    void SetUp() override {
        user_repo().clear();
        repo_repo().clear();
        issue_repo().clear();
    }
};

// ---- Auth flow ----------------------------------------------------------

TEST_F(CompleteServerTest, RegisterAndLogin) {
    // Register
    auto r = http("POST", "/auth/register",
                  R"({"username":"alice","email":"a@b.com","password":"pass123"})");
    EXPECT_EQ(r.status, 201);
    EXPECT_EQ(r.json["username"].asString(), "alice");

    // Login
    auto lr = http("POST", "/auth/login",
                   R"({"username":"alice","password":"pass123"})");
    EXPECT_EQ(lr.status, 200);
    EXPECT_TRUE(lr.json.isMember("token"));
    EXPECT_FALSE(lr.json["token"].asString().empty());
}

TEST_F(CompleteServerTest, LoginWithWrongPassword) {
    http("POST", "/auth/register",
         R"({"username":"bob","email":"b@b.com","password":"secret"})");
    auto r = http("POST", "/auth/login",
                  R"({"username":"bob","password":"wrong"})");
    EXPECT_EQ(r.status, 401);
}

TEST_F(CompleteServerTest, DuplicateUsername) {
    http("POST", "/auth/register",
         R"({"username":"carol","email":"c@b.com","password":"p"})");
    auto r = http("POST", "/auth/register",
                  R"({"username":"carol","email":"c2@b.com","password":"p"})");
    EXPECT_EQ(r.status, 409);
}

// ---- CRUD: repos --------------------------------------------------------

TEST_F(CompleteServerTest, CreateAndGetRepo) {
    // Register and get token
    http("POST", "/auth/register",
         R"({"username":"dave","email":"d@b.com","password":"pw"})");
    auto lr = http("POST", "/auth/login",
                   R"({"username":"dave","password":"pw"})");
    std::string token = lr.json["token"].asString();

    // Create repo
    auto cr = http("POST", "/repos",
                   R"({"name":"my-project","description":"test","private":false})",
                   token);
    EXPECT_EQ(cr.status, 201);
    int repo_id = cr.json["id"].asInt();
    EXPECT_EQ(cr.json["name"].asString(), "my-project");

    // Get repo
    auto gr = http("GET", "/repos/" + std::to_string(repo_id));
    EXPECT_EQ(gr.status, 200);
    EXPECT_EQ(gr.json["name"].asString(), "my-project");
}

TEST_F(CompleteServerTest, CreateRepoWithoutAuth) {
    auto r = http("POST", "/repos",
                  R"({"name":"secret"})");
    EXPECT_EQ(r.status, 401);
}

// ---- CRUD: issues -------------------------------------------------------

TEST_F(CompleteServerTest, CreateAndListIssues) {
    // Setup user + repo
    http("POST", "/auth/register",
         R"({"username":"eve","email":"e@b.com","password":"pw"})");
    auto lr = http("POST", "/auth/login",
                   R"({"username":"eve","password":"pw"})");
    std::string token = lr.json["token"].asString();

    auto cr = http("POST", "/repos",
                   R"({"name":"repo","description":"","private":false})",
                   token);
    int repo_id = cr.json["id"].asInt();

    // Create issues
    auto ir1 = http("POST", "/repos/" + std::to_string(repo_id) + "/issues",
                    R"({"title":"Bug A","body":"details"})", token);
    EXPECT_EQ(ir1.status, 201);
    EXPECT_EQ(ir1.json["state"].asString(), "open");

    auto ir2 = http("POST", "/repos/" + std::to_string(repo_id) + "/issues",
                    R"({"title":"Bug B","body":"more"})", token);
    EXPECT_EQ(ir2.status, 201);

    // List issues
    auto list = http("GET", "/repos/" + std::to_string(repo_id) + "/issues");
    EXPECT_EQ(list.status, 200);
    ASSERT_TRUE(list.json.isArray());
    EXPECT_EQ(list.json.size(), 2u);
}

TEST_F(CompleteServerTest, CloseIssue) {
    http("POST", "/auth/register",
         R"({"username":"frank","email":"f@b.com","password":"pw"})");
    auto lr = http("POST", "/auth/login",
                   R"({"username":"frank","password":"pw"})");
    std::string token = lr.json["token"].asString();

    auto cr = http("POST", "/repos",
                   R"({"name":"r","description":"","private":false})", token);
    int repo_id = cr.json["id"].asInt();

    auto ir = http("POST", "/repos/" + std::to_string(repo_id) + "/issues",
                   R"({"title":"Issue","body":""})", token);
    int issue_id = ir.json["id"].asInt();

    auto close_r = http("POST",
        "/repos/" + std::to_string(repo_id) +
        "/issues/" + std::to_string(issue_id) + "/close",
        "", token);
    EXPECT_EQ(close_r.status, 200);
    EXPECT_EQ(close_r.json["state"].asString(), "closed");
}

// ---- Search ------------------------------------------------------------

TEST_F(CompleteServerTest, SearchRepos) {
    http("POST", "/auth/register",
         R"({"username":"grace","email":"g@b.com","password":"pw"})");
    auto lr = http("POST", "/auth/login",
                   R"({"username":"grace","password":"pw"})");
    std::string token = lr.json["token"].asString();

    http("POST", "/repos",
         R"({"name":"awesome-project","description":"great","private":false})", token);
    http("POST", "/repos",
         R"({"name":"other-thing","description":"stuff","private":false})", token);

    auto r = http("GET", "/search/repos?q=awesome");
    EXPECT_EQ(r.status, 200);
    ASSERT_TRUE(r.json.isArray());
    EXPECT_GE(r.json.size(), 1u);
    EXPECT_EQ(r.json[0]["name"].asString(), "awesome-project");
}

// ---- Error cases -------------------------------------------------------

TEST_F(CompleteServerTest, GetNonExistentRepo) {
    auto r = http("GET", "/repos/99999");
    EXPECT_EQ(r.status, 404);
    EXPECT_EQ(r.json["code"].asString(), "NOT_FOUND");
}

TEST_F(CompleteServerTest, CreateIssueMissingTitle) {
    http("POST", "/auth/register",
         R"({"username":"hank","email":"h@b.com","password":"pw"})");
    auto lr = http("POST", "/auth/login",
                   R"({"username":"hank","password":"pw"})");
    std::string token = lr.json["token"].asString();

    auto cr = http("POST", "/repos",
                   R"({"name":"r2","description":"","private":false})", token);
    int repo_id = cr.json["id"].asInt();

    auto r = http("POST",
                  "/repos/" + std::to_string(repo_id) + "/issues",
                  R"({"body":"no title"})", token);
    EXPECT_EQ(r.status, 400);
}

// ---- Unit tests: service layer -----------------------------------------

TEST(ServiceUnit, RegisterValidation) {
    user_repo().clear();
    auto res = user_svc().register_user("", "", "");
    ASSERT_TRUE(std::holds_alternative<ApiError>(res));
    EXPECT_EQ(std::get<ApiError>(res).status_code, 400);
}

TEST(ServiceUnit, ShortUsernameRejected) {
    user_repo().clear();
    auto res = user_svc().register_user("ab", "x@y.com", "pass");
    ASSERT_TRUE(std::holds_alternative<ApiError>(res));
    EXPECT_EQ(std::get<ApiError>(res).status_code, 422);
}

TEST(ServiceUnit, PasswordHash) {
    // sha256_hex is deterministic
    EXPECT_EQ(sha256_hex("hello"), sha256_hex("hello"));
    EXPECT_NE(sha256_hex("hello"), sha256_hex("world"));
}

TEST(ServiceUnit, JsonHelpers) {
    User u{1, "alice", "a@b.com", "hash"};
    auto j = user_to_json(u);
    EXPECT_EQ(j["id"].asInt(),       1);
    EXPECT_EQ(j["username"].asString(), "alice");
    EXPECT_FALSE(j.isMember("password_hash"));
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    int rc = RUN_ALL_TESTS();
    curl_global_cleanup();
    _Exit(rc);
}
