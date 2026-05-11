#pragma once
#include <boost/beast.hpp>
#include <boost/asio.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <string>
#include <cstdint>

namespace beast = boost::beast;
namespace http  = beast::http;
namespace net   = boost::asio;
using tcp = net::ip::tcp;

// A minimal async HTTP reverse proxy in ~100 lines.
// Listens on listen_port; forwards requests to upstream_host:upstream_port.
class SimpleProxy {
public:
    SimpleProxy(std::uint16_t listen_port,
                std::string upstream_host,
                std::string upstream_port)
        : listen_port_(listen_port),
          upstream_host_(std::move(upstream_host)),
          upstream_port_(std::move(upstream_port))
    {}

    // Run until stopped (blocking).
    void run();

private:
    net::awaitable<void> handle_connection(tcp::socket client_sock);
    net::awaitable<void> accept_loop(tcp::acceptor &acceptor);

    std::uint16_t listen_port_;
    std::string   upstream_host_;
    std::string   upstream_port_;
};
