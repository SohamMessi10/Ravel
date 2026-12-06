#include "../src/bench.hpp"
#include "check.hpp"
#include <cstdint>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <vector>
using namespace ravel;

int main() try {
    // Nearest rank on 1..10: rank ceil(per_mille * 10 / 1000).
    {
        std::vector<std::int64_t> v(10);
        std::iota(v.begin(), v.end(), 1);
        CHECK(percentile(v, 990) == 10);  // rank ceil(9.9) = 10
        CHECK(percentile(v, 900) == 9);   // rank exactly 9
        CHECK(percentile(v, 500) == 5);
        CHECK(percentile(v, 1) == 1);     // rank ceil(0.01) = 1
        CHECK(percentile(v, 1000) == 10);
    }
    // 1..1000: p99.9 is the 999th value and p99 the 990th.
    {
        std::vector<std::int64_t> v(1000);
        std::iota(v.begin(), v.end(), 1);
        CHECK(percentile(v, 999) == 999);
        CHECK(percentile(v, 990) == 990);
        CHECK(percentile(v, 501) == 501);
    }
    // A single sample is every percentile.
    CHECK(percentile({7}, 1) == 7 && percentile({7}, 1000) == 7);
    for (std::uint32_t bad : {0u, 1001u}) {
        bool threw = false;
        try { percentile({1, 2}, bad); } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
    }
    {
        bool threw = false;
        try { percentile({}, 500); } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
    }

    // distribution() sorts first: 1..5 given out of order.
    CHECK(distribution({5, 1, 4, 2, 3}) == Distribution{5, 1, 3, 5, 5, 5, 5});
    CHECK(distribution({-2, 9}) == Distribution{2, -2, -2, 9, 9, 9, 9});
    {
        bool threw = false;
        try { distribution({}); } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
    }

    // book_fingerprint(): the FNV offset basis for an empty book; equal for equal books; different
    // when only queue order or one share differs.
    {
        CHECK(book_fingerprint(Book{}) == 0xcbf29ce484222325u);
        auto add = [](Seq s, Id id, Side side, Price p, Qty q) { return Event{s, 0, Kind::add, {id, side, p, q}}; };
        Book a, b, c;
        for (const Event& e : {add(1, 1, Side::buy, 100, 5), add(2, 2, Side::buy, 100, 7), add(3, 3, Side::sell, 103, 4)})
            a.apply(e);
        for (const Event& e : {add(1, 1, Side::buy, 100, 5), add(2, 2, Side::buy, 100, 7), add(3, 3, Side::sell, 103, 4)})
            b.apply(e);
        for (const Event& e : {add(1, 2, Side::buy, 100, 7), add(2, 1, Side::buy, 100, 5), add(3, 3, Side::sell, 103, 4)})
            c.apply(e);  // the same orders, with 1 and 2 in the other queue order
        CHECK(book_fingerprint(a) == book_fingerprint(b));
        CHECK(book_fingerprint(a) != book_fingerprint(c));
        CHECK(book_fingerprint(a) != book_fingerprint(Book{}));
        b.apply(Event{4, 0, Kind::reduce, {3, Side::sell, 103, 1}});
        CHECK(book_fingerprint(a) != book_fingerprint(b));
    }
    std::cout << "PASS: nearest-rank percentiles, distributions and book fingerprints\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
