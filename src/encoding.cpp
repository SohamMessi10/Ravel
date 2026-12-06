#include "encoding.hpp"
#include "sha256.hpp"
#include <cstdint>

namespace ravel {
std::string base64(std::string_view bytes) {
    static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    std::size_t i = 0;
    // Each 3 input bytes become 4 output characters of 6 bits each.
    for (; i + 3 <= bytes.size(); i += 3) {
        const std::uint32_t v = std::uint32_t{static_cast<std::uint8_t>(bytes[i])} << 16 |
                                std::uint32_t{static_cast<std::uint8_t>(bytes[i + 1])} << 8 |
                                std::uint32_t{static_cast<std::uint8_t>(bytes[i + 2])};
        out += alphabet[v >> 18 & 63];
        out += alphabet[v >> 12 & 63];
        out += alphabet[v >> 6 & 63];
        out += alphabet[v & 63];
    }
    // A final 1 or 2 bytes are zero-filled to whole 6-bit groups and padded to 4 characters.
    const std::size_t rest = bytes.size() - i;
    if (rest == 1) {
        const std::uint32_t v = std::uint32_t{static_cast<std::uint8_t>(bytes[i])} << 16;
        out += alphabet[v >> 18 & 63];
        out += alphabet[v >> 12 & 63];
        out += "==";
    } else if (rest == 2) {
        const std::uint32_t v = std::uint32_t{static_cast<std::uint8_t>(bytes[i])} << 16 |
                                std::uint32_t{static_cast<std::uint8_t>(bytes[i + 1])} << 8;
        out += alphabet[v >> 18 & 63];
        out += alphabet[v >> 12 & 63];
        out += alphabet[v >> 6 & 63];
        out += '=';
    }
    return out;
}

std::string csp_hash_source(std::string_view text) {
    const Sha256Digest d = sha256(text);
    return "'sha256-" + base64(std::string_view(reinterpret_cast<const char*>(d.data()), d.size())) + "'";
}
}
