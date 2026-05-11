#include "beast_get.hpp"

http::request<http::empty_body>
make_get_request(const std::string &host, const std::string &target)
{
    http::request<http::empty_body> req{http::verb::get, target, 11};
    req.set(http::field::host, host);
    req.set(http::field::user_agent, "RawConnections/1.0");
    req.set(http::field::accept, "application/json");
    return req;
}

http::response<http::string_body>
beast_get_sync(const std::string &host,
               const std::string &port,
               const std::string &target)
{
    net::io_context ioc;
    tcp::resolver resolver{ioc};
    beast::tcp_stream stream{ioc};

    auto const results = resolver.resolve(host, port);
    stream.connect(results);

    auto req = make_get_request(host, target);
    http::write(stream, req);

    beast::flat_buffer buf;
    http::response<http::string_body> resp;
    http::read(stream, buf, resp);

    beast::error_code ec;
    stream.socket().shutdown(tcp::socket::shutdown_both, ec);
    // ec is intentionally ignored (connection may already be closed)

    return resp;
}

std::string HttpResponse::header(const http::response<http::string_body> &resp,
                                  const std::string &name) const
{
    auto it = resp.find(name);
    if (it == resp.end()) return "";
    return std::string{it->value()};
}
