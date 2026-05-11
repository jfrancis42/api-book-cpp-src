#pragma once
#include <boost/beast.hpp>
#include <boost/asio.hpp>
#include <string>
#include <stdexcept>

namespace beast = boost::beast;
namespace http  = beast::http;
namespace net   = boost::asio;
using tcp = net::ip::tcp;

struct HttpResponse {
    unsigned         status_code{};
    std::string      body;
    std::string      content_type;

    // Access a response header by name
    std::string header(const http::response<http::string_body> &resp,
                       const std::string &name) const;
};

// Synchronous HTTP/1.1 GET.
// Throws on connection or protocol error.
http::response<http::string_body>
beast_get_sync(const std::string &host,
               const std::string &port,
               const std::string &target);

// Build and return a request object (for testing request construction).
http::request<http::empty_body>
make_get_request(const std::string &host, const std::string &target);
