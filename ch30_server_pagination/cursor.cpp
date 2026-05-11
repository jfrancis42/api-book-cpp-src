#include "cursor.hpp"
#include <array>
#include <cstdint>
#include <vector>

// Minimal base64url (RFC 4648 §5) encode/decode — no external dependency.

static constexpr std::string_view B64URL =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static std::string base64url_encode(const std::uint8_t *data, std::size_t len)
{
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (std::size_t i = 0; i < len; i += 3) {
        std::uint32_t b = static_cast<std::uint32_t>(data[i]) << 16;
        if (i + 1 < len) b |= static_cast<std::uint32_t>(data[i + 1]) << 8;
        if (i + 2 < len) b |= static_cast<std::uint32_t>(data[i + 2]);
        out += B64URL[(b >> 18) & 0x3F];
        out += B64URL[(b >> 12) & 0x3F];
        if (i + 1 < len) out += B64URL[(b >> 6) & 0x3F];
        if (i + 2 < len) out += B64URL[(b)      & 0x3F];
    }
    return out;
}

static std::optional<std::vector<std::uint8_t>>
base64url_decode(const std::string &s)
{
    std::array<int, 128> tbl{};
    tbl.fill(-1);
    for (int i = 0; i < 64; ++i)
        tbl[static_cast<unsigned char>(B64URL[i])] = i;

    std::vector<std::uint8_t> out;
    int buf = 0, bits = 0;
    for (char c : s) {
        if (static_cast<unsigned char>(c) >= 128) return std::nullopt;
        int v = tbl[static_cast<unsigned char>(c)];
        if (v < 0) return std::nullopt;
        buf = (buf << 6) | v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<std::uint8_t>((buf >> bits) & 0xFF));
        }
    }
    return out;
}

std::string encode_cursor(int last_id)
{
    // Store id as 4-byte big-endian.
    std::uint8_t bytes[4] = {
        static_cast<std::uint8_t>((last_id >> 24) & 0xFF),
        static_cast<std::uint8_t>((last_id >> 16) & 0xFF),
        static_cast<std::uint8_t>((last_id >>  8) & 0xFF),
        static_cast<std::uint8_t>( last_id        & 0xFF),
    };
    return base64url_encode(bytes, 4);
}

std::optional<int> decode_cursor(const std::string &token)
{
    auto bytes = base64url_decode(token);
    if (!bytes || bytes->size() < 4) return std::nullopt;
    int id = (static_cast<int>((*bytes)[0]) << 24) |
             (static_cast<int>((*bytes)[1]) << 16) |
             (static_cast<int>((*bytes)[2]) <<  8) |
              static_cast<int>((*bytes)[3]);
    return id;
}
