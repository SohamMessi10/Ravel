#include "../src/encoding.hpp"
#include "check.hpp"
#include <iostream>
using namespace ravel;

int main() try {
    // RFC 4648 section 10.
    CHECK(base64("") == "");
    CHECK(base64("f") == "Zg==");
    CHECK(base64("fo") == "Zm8=");
    CHECK(base64("foo") == "Zm9v");
    CHECK(base64("foob") == "Zm9vYg==");
    CHECK(base64("fooba") == "Zm9vYmE=");
    CHECK(base64("foobar") == "Zm9vYmFy");
    // Bytes above 0x7f, and the last two alphabet characters: 0xfb 0xff -> 111110 111111 1111(00).
    CHECK(base64("\xfb\xff") == "+/8=");

    // The SHA-256 of "abc" (RFC 6234 TEST1, ba7816bf...15ad) in base64, worked by hand from the hex:
    // ba 78 16 -> 101110 100111 100000 010110 -> u n g W, and so on for all 32 bytes.
    CHECK(csp_hash_source("abc") == "'sha256-ungWv48Bz+pBQUDeXa4iI7ADYaOWF3qctBD/YfIAFa0='");
    CHECK(csp_hash_source("abc ") != csp_hash_source("abc")); // whitespace is part of the hashed text
    std::cout << "PASS encoding: RFC 4648 vectors, CSP hash-source\n";
} catch (const std::exception& e) {std::cerr << "FAIL " << e.what() << '\n'; return 1;}
