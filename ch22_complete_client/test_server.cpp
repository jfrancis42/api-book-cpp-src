#include "test_server.hpp"
#include <stdexcept>
#include <cstring>
#include <cctype>
#include <sstream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

TestServer::TestServer() {
    server_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ < 0) throw std::runtime_error("socket() failed");
    int opt = 1;
    ::setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (::bind(server_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
        throw std::runtime_error("bind() failed");
    if (::listen(server_fd_, 8) < 0)
        throw std::runtime_error("listen() failed");
    socklen_t len = sizeof(addr);
    ::getsockname(server_fd_, reinterpret_cast<sockaddr*>(&addr), &len);
    port_ = ntohs(addr.sin_port);
}

TestServer::~TestServer() {
    if (bg_thread_.joinable()) bg_thread_.join();
    if (server_fd_ >= 0) { ::close(server_fd_); server_fd_ = -1; }
}

static std::string read_line_fd(int fd) {
    std::string line; char c;
    while (true) {
        ssize_t n = ::read(fd, &c, 1);
        if (n <= 0) break;
        if (c == '\n') break;
        if (c != '\r') line += c;
    }
    return line;
}

static std::string lower(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

ParsedRequest TestServer::parse_request(int fd) {
    ParsedRequest req;
    std::string rl = read_line_fd(fd);
    std::istringstream iss(rl);
    std::string target;
    iss >> req.method >> target;
    auto q = target.find('?');
    if (q != std::string::npos) { req.path = target.substr(0,q); req.query_string = target.substr(q); }
    else req.path = target;

    int content_length = 0;
    for (;;) {
        std::string line = read_line_fd(fd);
        if (line.empty()) break;
        auto colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string name = lower(line.substr(0, colon));
        std::string val  = line.substr(colon + 1);
        auto vs = val.find_first_not_of(' ');
        if (vs != std::string::npos) val = val.substr(vs);
        req.headers[name] = val;
        if (name == "content-length") content_length = std::stoi(val);
    }
    if (content_length > 0) {
        req.body.resize(static_cast<std::size_t>(content_length));
        ssize_t total = 0;
        while (total < content_length) {
            ssize_t n = ::read(fd, req.body.data() + total,
                               static_cast<std::size_t>(content_length - total));
            if (n <= 0) break; total += n;
        }
    }
    return req;
}

void TestServer::send_response(int fd, const MockResponse& r) {
    std::ostringstream resp;
    resp << "HTTP/1.1 " << r.status_code << " " << r.status_text << "\r\n"
         << "Content-Length: " << r.body.size() << "\r\n"
         << "Connection: close\r\n";
    for (const auto& [n, v] : r.headers) resp << n << ": " << v << "\r\n";
    resp << "\r\n" << r.body;
    const std::string s = resp.str();
    ::write(fd, s.data(), s.size());
}

ParsedRequest TestServer::serve_one(const MockResponse& response) {
    int cfd = ::accept(server_fd_, nullptr, nullptr);
    if (cfd < 0) throw std::runtime_error("accept() failed");
    ParsedRequest req = parse_request(cfd);
    send_response(cfd, response);
    ::close(cfd);
    return req;
}

void TestServer::serve_n(int n, MockResponse response) {
    requests_.clear();
    bg_thread_ = std::thread([this, n, resp = std::move(response)]() {
        for (int i = 0; i < n; ++i) {
            int cfd = ::accept(server_fd_, nullptr, nullptr);
            if (cfd < 0) break;
            requests_.push_back(parse_request(cfd));
            send_response(cfd, resp);
            ::close(cfd);
        }
    });
}

void TestServer::wait() { if (bg_thread_.joinable()) bg_thread_.join(); }
