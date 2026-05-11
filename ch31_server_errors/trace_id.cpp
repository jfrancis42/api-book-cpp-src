#include "trace_id.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <algorithm>

std::string generate_trace_id()
{
    std::array<std::uint8_t, 16> buf{};
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f) throw std::runtime_error("cannot open /dev/urandom");
    if (fread(buf.data(), 1, buf.size(), f) != buf.size()) {
        fclose(f);
        throw std::runtime_error("short read from /dev/urandom");
    }
    fclose(f);

    constexpr char hex[] = "0123456789abcdef";
    std::string id;
    id.reserve(32);
    for (auto b : buf) {
        id += hex[(b >> 4) & 0xF];
        id += hex[ b       & 0xF];
    }
    return id;
}

bool is_valid_trace_id(const std::string &id)
{
    if (id.size() != 32) return false;
    return std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    });
}
