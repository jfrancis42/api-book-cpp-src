#include "test_server.hpp"
#include <stdexcept>
#include <cstring>
#include <cctype>
#include <sstream>
#include <algorithm>

// POSIX socket headers
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

// ---------------------------------------------------------------------------
// TestServer constructor / destructor
// ---------------------------------------------------------------------------
TestServer::TestServer() {
    server_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ < 0)
        throw std::runtime_error("socket() failed");

    // Allow rapid port reuse
    int opt = 1;
    ::setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port        = 0; // OS picks port

    if (::bind(server_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
        throw std::runtime_error("bind() failed");

    if (::listen(server_fd_, 8) < 0)
        throw std::runtime_error("listen() failed");

    // Discover assigned port
    socklen_t len = sizeof(addr);
    ::getsockname(server_fd_, reinterpret_cast<sockaddr*>(&addr), &len);
    port_ = ntohs(addr.sin_port);
}

TestServer::~TestServer() {
    if (bg_thread_.joinable()) bg_thread_.join();
    if (server_fd_ >= 0) {
        ::close(server_fd_);
        server_fd_ = -1;
    }
}

// ---------------------------------------------------------------------------
// Request parsing
// ---------------------------------------------------------------------------
static std::string read_line(int fd) {
    std::string line;
    char c;
    while (true) {
        ssize_t n = ::read(fd, &c, 1);
        if (n <= 0) break;
        if (c == '\n') break;
        if (c != '\r') line += c;
    }
    return line;
}

static std::string to_lower(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

ParsedRequest TestServer::parse_request(int client_fd) {
    ParsedRequest req;

    // Request line: "GET /path?query HTTP/1.1"
    std::string request_line = read_line(client_fd);
    {
        std::istringstream iss(request_line);
        std::string method, target, version;
        iss >> method >> target >> version;
        req.method = method;

        const auto qpos = target.find('?');
        if (qpos != std::string::npos) {
            req.path         = target.substr(0, qpos);
            req.query_string = target.substr(qpos);
        } else {
            req.path = target;
        }
    }

    // Headers: "Name: value"
    int content_length = 0;
    for (;;) {
        std::string line = read_line(client_fd);
        if (line.empty()) break; // blank line = end of headers
        const auto colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string name  = to_lower(line.substr(0, colon));
        std::string value = line.substr(colon + 1);
        // trim leading space
        const auto vs = value.find_first_not_of(' ');
        if (vs != std::string::npos) value = value.substr(vs);
        req.headers[name] = value;
        if (name == "content-length")
            content_length = std::stoi(value);
    }

    // Body
    if (content_length > 0) {
        req.body.resize(static_cast<std::size_t>(content_length));
        ssize_t total = 0;
        while (total < content_length) {
            ssize_t n = ::read(client_fd,
                               req.body.data() + total,
                               static_cast<std::size_t>(content_length) - static_cast<std::size_t>(total));
            if (n <= 0) break;
            total += n;
        }
    }

    return req;
}

// ---------------------------------------------------------------------------
// Response sending
// ---------------------------------------------------------------------------
void TestServer::send_response(int client_fd, const MockResponse& response) {
    std::ostringstream resp;
    resp << "HTTP/1.1 " << response.status_code
         << " " << response.status_text << "\r\n";
    resp << "Content-Length: " << response.body.size() << "\r\n";
    resp << "Connection: close\r\n";
    for (const auto& [name, value] : response.headers)
        resp << name << ": " << value << "\r\n";
    resp << "\r\n";
    resp << response.body;

    const std::string s = resp.str();
    ::write(client_fd, s.data(), s.size());
}

// ---------------------------------------------------------------------------
// serve_one
// ---------------------------------------------------------------------------
ParsedRequest TestServer::serve_one(const MockResponse& response) {
    int client_fd = ::accept(server_fd_, nullptr, nullptr);
    if (client_fd < 0)
        throw std::runtime_error("accept() failed");

    ParsedRequest req = parse_request(client_fd);
    send_response(client_fd, response);
    ::close(client_fd);
    return req;
}

// ---------------------------------------------------------------------------
// serve_n (background thread)
// ---------------------------------------------------------------------------
void TestServer::serve_n(int n, MockResponse response) {
    requests_.clear();
    bg_thread_ = std::thread([this, n, resp = std::move(response)]() {
        for (int i = 0; i < n; ++i) {
            int client_fd = ::accept(server_fd_, nullptr, nullptr);
            if (client_fd < 0) break;
            ParsedRequest req = parse_request(client_fd);
            send_response(client_fd, resp);
            ::close(client_fd);
            requests_.push_back(std::move(req));
        }
    });
}

void TestServer::wait() {
    if (bg_thread_.joinable()) bg_thread_.join();
}
