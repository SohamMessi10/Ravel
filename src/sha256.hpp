#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace ravel {
// SHA-256 as specified in FIPS 180-4 (sections 4.1.2, 4.2.2, 5.1.1, 5.3.3 and 6.2), for byte messages.
// Used for the viewer page's Content-Security-Policy hashes, not for anything secret.
using Sha256Digest = std::array<std::uint8_t, 32>;
Sha256Digest sha256(std::string_view bytes);
std::string to_hex(const Sha256Digest& digest); // 64 lowercase hex digits
}
