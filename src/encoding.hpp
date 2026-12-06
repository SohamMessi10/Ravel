#pragma once
#include <string>
#include <string_view>

namespace ravel {
// Base64 with the standard alphabet of RFC 4648 section 4 ('+' and '/', padded with '=').
std::string base64(std::string_view bytes);

// A Content-Security-Policy hash-source for an inline <script> or <style> element whose text content
// is `text` (CSP Level 3 section 2.3.1): 'sha256-' + base64(SHA-256(UTF-8 bytes)), in single quotes.
// `text` must already be UTF-8.
std::string csp_hash_source(std::string_view text);
}
