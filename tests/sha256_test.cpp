#include "../src/sha256.hpp"
#include "check.hpp"
#include <iostream>
using namespace ravel;

// Known answers from RFC 6234 section 8.5 (TEST1, TEST2_1, TEST3), which are the FIPS 180-4 examples.
int main() try {
    CHECK(to_hex(sha256("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    // 56 bytes: the length no longer fits in the first padded block, so padding needs a second block.
    const std::string two_block = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    CHECK(two_block.size() == 56);
    CHECK(to_hex(sha256(two_block)) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(to_hex(sha256(std::string(1'000'000, 'a'))) ==
          "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    CHECK(sha256("abc") != sha256("abd"));
    std::cout << "PASS sha256: RFC 6234 TEST1, TEST2_1, TEST3\n";
} catch (const std::exception& e) {std::cerr << "FAIL " << e.what() << '\n'; return 1;}
