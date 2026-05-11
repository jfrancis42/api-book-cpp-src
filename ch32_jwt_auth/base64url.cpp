#include "base64url.hpp"
#include <array>
#include <stdexcept>

static constexpr std::string_view ALPHABET =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

std::string base64url_encode(const std::uint8_t *data, std::size_t len)
{
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (std::size_t i = 0; i < len; i += 3) {
        std::uint32_t b = static_cast<std::uint32_t>(data[i]) << 16;
        if (i + 1 < len) b |= static_cast<std::uint32_t>(data[i + 1]) << 8;
        if (i + 2 < len) b |= static_cast<std::uint32_t>(data[i + 2]);
        out += ALPHABET[(b >> 18) & 0x3F];
        out += ALPHABET[(b >> 12) & 0x3F];
        if (i + 1 < len) out += ALPHABET[(b >>  6) & 0x3F];
        if (i + 2 < len) out += ALPHABET[(b)       & 0x3F];
    }
    return out;
}

std::string base64url_encode(const std::string &s)
{
    return base64url_encode(
        reinterpret_cast<const std::uint8_t *>(s.data()), s.size());
}

std::vector<std::uint8_t> base64url_decode(const std::string &s)
{
    std::array<int, 128> tbl{};
    tbl.fill(-1);
    for (int i = 0; i < 64; ++i)
        tbl[static_cast<unsigned char>(ALPHABET[i])] = i;

    std::vector<std::uint8_t> out;
    int buf = 0, bits = 0;
    for (char c : s) {
        auto uc = static_cast<unsigned char>(c);
        if (uc >= 128 || tbl[uc] < 0) return {};
        buf = (buf << 6) | tbl[uc];
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<std::uint8_t>((buf >> bits) & 0xFF));
        }
    }
    return out;
}

std::string base64url_decode_str(const std::string &s)
{
    auto bytes = base64url_decode(s);
    return std::string(bytes.begin(), bytes.end());
}
