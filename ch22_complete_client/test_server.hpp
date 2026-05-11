#pragma once
#include <map>
#include <string>
#include <thread>
#include <vector>
#include <atomic>

struct MockResponse {
    int status_code{200};
    std::string status_text{"OK"};
    std::map<std::string, std::string> headers;
    std::string body;

    static MockResponse json_ok(std::string body_json) {
        MockResponse r;
        r.headers["Content-Type"] = "application/json";
        r.body = std::move(body_json);
        return r;
    }
    static MockResponse not_found() {
        MockResponse r;
        r.status_code = 404; r.status_text = "Not Found";
        r.headers["Content-Type"] = "application/json";
        r.body = R"({"message":"Not Found"})";
        return r;
    }
    static MockResponse rate_limited() {
        MockResponse r;
        r.status_code = 429; r.status_text = "Too Many Requests";
        r.headers["X-RateLimit-Remaining"] = "0";
        r.headers["X-RateLimit-Reset"]     = "1700000000";
        r.body = R"({"message":"API rate limit exceeded"})";
        return r;
    }
};

struct ParsedRequest {
    std::string method;
    std::string path;
    std::string query_string;
    std::map<std::string, std::string> headers;
    std::string body;
};

class TestServer {
public:
    TestServer();
    ~TestServer();
    TestServer(const TestServer&) = delete;
    TestServer& operator=(const TestServer&) = delete;

    int port() const { return port_; }
    ParsedRequest serve_one(const MockResponse& response);
    void serve_n(int n, MockResponse response);
    void wait();
    const std::vector<ParsedRequest>& requests() const { return requests_; }

private:
    int server_fd_{-1};
    int port_{0};
    std::thread bg_thread_;
    std::vector<ParsedRequest> requests_;
    void send_response(int fd, const MockResponse& r);
    static ParsedRequest parse_request(int fd);
};
