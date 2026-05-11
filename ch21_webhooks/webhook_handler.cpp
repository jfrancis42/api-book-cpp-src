#include "webhook_handler.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/time.h>
#include <cctype>
#include <cstring>
#include <sstream>
#include <stdexcept>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// Constructor / destructor
// ---------------------------------------------------------------------------
WebhookHandler::WebhookHandler(std::string secret)
    : secret_(std::move(secret)) {

    server_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ < 0)
        throw std::runtime_error("socket() failed");

    int opt = 1;
    ::setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port        = 0;

    if (::bind(server_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
        throw std::runtime_error("bind() failed");

    if (::listen(server_fd_, 8) < 0)
        throw std::runtime_error("listen() failed");

    socklen_t len = sizeof(addr);
    ::getsockname(server_fd_, reinterpret_cast<sockaddr*>(&addr), &len);
    port_ = ntohs(addr.sin_port);
}

WebhookHandler::~WebhookHandler() {
    stop();
    if (server_fd_ >= 0) {
        ::close(server_fd_);
        server_fd_ = -1;
    }
}

// ---------------------------------------------------------------------------
// Start / stop
// ---------------------------------------------------------------------------
void WebhookHandler::start() {
    running_.store(true);
    thread_ = std::thread(&WebhookHandler::accept_loop, this);
}

void WebhookHandler::stop() {
    running_.store(false);
    // Connect to ourselves to unblock accept()
    if (server_fd_ >= 0 && port_ > 0) {
        int wake = ::socket(AF_INET, SOCK_STREAM, 0);
        if (wake >= 0) {
            sockaddr_in addr{};
            addr.sin_family      = AF_INET;
            addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            addr.sin_port        = htons(static_cast<uint16_t>(port_));
            ::connect(wake, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
            ::close(wake);
        }
    }
    if (thread_.joinable()) thread_.join();
}

// ---------------------------------------------------------------------------
// HTTP parsing helpers
// ---------------------------------------------------------------------------
static std::string read_line_from_fd(int fd) {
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

static void send_response(int fd, int code, const std::string& status,
                           const std::string& body = "") {
    std::ostringstream resp;
    resp << "HTTP/1.1 " << code << " " << status << "\r\n"
         << "Content-Length: " << body.size() << "\r\n"
         << "Connection: close\r\n\r\n"
         << body;
    const std::string s = resp.str();
    ::write(fd, s.data(), s.size());
}

// ---------------------------------------------------------------------------
// Connection handler
// ---------------------------------------------------------------------------
bool WebhookHandler::handle_connection(int client_fd) {
    // Read request line
    std::string request_line = read_line_from_fd(client_fd);
    if (request_line.empty()) return false;

    std::istringstream iss(request_line);
    std::string method, path;
    iss >> method >> path;

    // Read headers
    std::map<std::string, std::string> headers;
    int content_length = 0;
    for (;;) {
        std::string line = read_line_from_fd(client_fd);
        if (line.empty()) break;
        const auto colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string name  = to_lower(line.substr(0, colon));
        std::string value = line.substr(colon + 1);
        const auto vs = value.find_first_not_of(' ');
        if (vs != std::string::npos) value = value.substr(vs);
        headers[name] = value;
        if (name == "content-length")
            content_length = std::stoi(value);
    }

    // Read body
    std::string body;
    if (content_length > 0) {
        body.resize(static_cast<std::size_t>(content_length));
        ssize_t total = 0;
        while (total < content_length) {
            ssize_t n = ::read(client_fd, body.data() + total,
                               static_cast<std::size_t>(content_length - total));
            if (n <= 0) break;
            total += n;
        }
    }

    // Only accept POST
    if (method != "POST") {
        send_response(client_fd, 405, "Method Not Allowed");
        return true;
    }

    // Verify signature if a secret is configured
    if (!secret_.empty()) {
        auto sig_it = headers.find("x-hub-signature-256");
        if (sig_it == headers.end()) {
            last_error_ = "Missing X-Hub-Signature-256 header";
            send_response(client_fd, 403, "Forbidden", last_error_);
            return true;
        }
        if (!verify_github_signature(secret_, body, sig_it->second)) {
            last_error_ = "Invalid signature";
            send_response(client_fd, 403, "Forbidden", last_error_);
            return true;
        }
    }

    // Parse event
    WebhookEvent event;
    auto event_it = headers.find("x-github-event");
    if (event_it != headers.end())
        event.event_type = event_it->second;

    auto delivery_it = headers.find("x-github-delivery");
    if (delivery_it != headers.end())
        event.delivery_id = delivery_it->second;

    try {
        event.payload = json::parse(body);
    } catch (...) {
        send_response(client_fd, 400, "Bad Request", "Invalid JSON");
        return true;
    }

    events_.push_back(event);
    if (callback_) callback_(events_.back());

    send_response(client_fd, 200, "OK");
    return true;
}

// ---------------------------------------------------------------------------
// Accept loop
// ---------------------------------------------------------------------------
void WebhookHandler::accept_loop() {
    while (running_.load()) {
        int client_fd = ::accept(server_fd_, nullptr, nullptr);
        if (client_fd < 0) break; // stop() closed the socket or signalled
        if (!running_.load()) {
            ::close(client_fd);
            break;
        }
        handle_connection(client_fd);
        ::close(client_fd);
    }
}
