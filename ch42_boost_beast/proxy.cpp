#include "proxy.hpp"

net::awaitable<void>
SimpleProxy::handle_connection(tcp::socket client_sock)
{
    try {
        beast::tcp_stream client_stream{std::move(client_sock)};
        beast::flat_buffer client_buf;

        // Read the incoming request
        http::request<http::string_body> req;
        co_await http::async_read(client_stream, client_buf, req,
                                  net::use_awaitable);

        // Connect to upstream
        tcp::resolver resolver{co_await net::this_coro::executor};
        auto endpoints = co_await resolver.async_resolve(
            upstream_host_, upstream_port_, net::use_awaitable);

        beast::tcp_stream upstream_stream{co_await net::this_coro::executor};
        co_await upstream_stream.async_connect(endpoints, net::use_awaitable);

        // Forward request (rewrite Host header)
        req.set(http::field::host, upstream_host_);
        co_await http::async_write(upstream_stream, req, net::use_awaitable);

        // Read upstream response
        beast::flat_buffer upstream_buf;
        http::response<http::string_body> resp;
        co_await http::async_read(upstream_stream, upstream_buf, resp,
                                  net::use_awaitable);

        // Add Via header
        resp.set(http::field::via, "1.1 simple-proxy");

        // Forward response to client
        co_await http::async_write(client_stream, resp, net::use_awaitable);
    } catch (...) {
        // Swallow connection errors — client may have disconnected
    }
}

net::awaitable<void>
SimpleProxy::accept_loop(tcp::acceptor &acceptor)
{
    while (true) {
        auto sock = co_await acceptor.async_accept(net::use_awaitable);
        net::co_spawn(acceptor.get_executor(),
                      handle_connection(std::move(sock)),
                      net::detached);
    }
}

void SimpleProxy::run()
{
    net::io_context ioc{1};
    tcp::acceptor acceptor{ioc,
        {net::ip::make_address("0.0.0.0"),
         listen_port_}};
    net::co_spawn(ioc, accept_loop(acceptor), net::detached);
    ioc.run();
}
