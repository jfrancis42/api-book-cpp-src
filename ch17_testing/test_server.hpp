#pragma once
#include <map>
#include <string>
#include <thread>
#include <vector>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <atomic>

// ---------------------------------------------------------------------------
// MockResponse
//
// A preset HTTP response that TestServer will send for incoming requests.
// ---------------------------------------------------------------------------
struct MockResponse {
    int status_code{200};
    std::string status_text{"OK"};
    std::map<std::string, std::string> headers; // response headers
    std::string body;

    // Convenience factory for common cases
    static MockResponse json_ok(std::string body_json) {
        MockResponse r;
        r.status_code = 200;
        r.headers["Content-Type"] = "application/json";
        r.body = std::move(body_json);
        return r;
    }

    static MockResponse not_found() {
        MockResponse r;
        r.status_code = 404;
        r.status_text = "Not Found";
        r.headers["Content-Type"] = "application/json";
        r.body = R"({"message":"Not Found"})";
        return r;
    }

    static MockResponse rate_limited(int retry_after = 60) {
        MockResponse r;
        r.status_code = 429;
        r.status_text = "Too Many Requests";
        r.headers["X-RateLimit-Remaining"] = "0";
        r.headers["X-RateLimit-Reset"]     = "1700000000";
        r.headers["Retry-After"]            = std::to_string(retry_after);
        r.body = R"({"message":"API rate limit exceeded"})";
        return r;
    }
};

// ---------------------------------------------------------------------------
// ParsedRequest
//
// HTTP request as parsed by TestServer from a raw socket read.
// ---------------------------------------------------------------------------
struct ParsedRequest {
    std::string method;         // "GET", "POST", etc.
    std::string path;           // "/users/torvalds"
    std::string query_string;   // "?per_page=10" (may be empty)
    std::map<std::string, std::string> headers; // lowercased names
    std::string body;
};

// ---------------------------------------------------------------------------
// TestServer
//
// Minimal embedded HTTP/1.1 server using raw POSIX sockets. Binds to
// 127.0.0.1:0 (port chosen by OS) in the constructor. Each call to
// serve_one() handles a single incoming connection in the calling thread.
//
// For multi-request testing use serve_n() which spawns a background thread
// that serves exactly n connections and then stops.
//
// The server only implements the subset of HTTP needed for testing:
//   - GET and POST requests
//   - No chunked transfer encoding
//   - Connection: close on every response
// ---------------------------------------------------------------------------
class TestServer {
public:
    TestServer();
    ~TestServer();

    TestServer(const TestServer&) = delete;
    TestServer& operator=(const TestServer&) = delete;

    // Port bound by the OS. Use this to construct URLs: "http://127.0.0.1:<port>/..."
    int port() const { return port_; }

    // Handle exactly one incoming connection: parse the request, call handler,
    // send the response. Blocks until a connection arrives.
    ParsedRequest serve_one(const MockResponse& response);

    // Background mode: spawn a thread that serves exactly n connections,
    // each returning the given response. Call wait() to join the thread.
    void serve_n(int n, MockResponse response);

    // Wait for the background thread to finish.
    void wait();

    // Convenience: serve n connections returning the same response and wait.
    void serve_n_and_wait(int n, MockResponse response) {
        serve_n(n, std::move(response));
        wait();
    }

    // Access recorded requests (populated by serve_n).
    const std::vector<ParsedRequest>& requests() const { return requests_; }

private:
    int server_fd_{-1};
    int port_{0};
    std::thread bg_thread_;
    std::vector<ParsedRequest> requests_;

    // Send HTTP response on the given file descriptor.
    void send_response(int client_fd, const MockResponse& response);

    // Parse one HTTP request from the given file descriptor.
    static ParsedRequest parse_request(int client_fd);
};
