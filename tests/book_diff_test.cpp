#include "../src/book_diff.hpp"
#include "../src/random.hpp"
#include "check.hpp"
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <iterator>
using namespace ravel;

int main() try {
    auto add = [](Seq s, Id id, Side side, Price p, Qty q) { return Event{s, 0, Kind::add, {id, side, p, q}}; };

    // A level present in one book only, then in both, then in neither.
    {
        Book a, b;
        EqualityTracker t;
        CHECK(t.equal(a, b));
        const Event e1 = add(1, 1, Side::buy, 100, 5);
        a.apply(e1);
        t.touch(e1);
        CHECK(!t.equal(a, b));
        b.apply(e1);
        t.touch(e1);
        CHECK(t.equal(a, b));
        CHECK(t.touched() == 0);  // equal books become the new baseline
        const Event c1{2, 0, Kind::cancel, {1, Side::buy, 100, 5}};
        b.apply(c1);
        t.touch(c1);
        CHECK(!t.equal(a, b));    // the level is gone from b only
        CHECK(t.touched() == 1);  // unequal: the touched level is kept
        a.apply(c1);
        t.touch(c1);
        CHECK(t.equal(a, b));
    }
    // Same orders, different queue order at one level.
    {
        Book a, b;
        EqualityTracker t;
        for (const Event& e : {add(1, 1, Side::sell, 103, 4), add(2, 2, Side::sell, 103, 6)}) { a.apply(e); t.touch(e); }
        for (const Event& e : {add(1, 2, Side::sell, 103, 6), add(2, 1, Side::sell, 103, 4)}) { b.apply(e); t.touch(e); }
        CHECK(!t.equal(a, b));
        CHECK(!(a == b));
    }
    // touch_all() after a wholesale change compares everything once.
    {
        Book a, b;
        EqualityTracker t;
        a.apply(add(1, 1, Side::buy, 99, 3));  // deliberately not touched
        t.touch_all();
        CHECK(!t.equal(a, b));
        b = a;
        CHECK(t.equal(a, b));
    }

    // Random agreement with a == b: a applies every event; b misses about 1 in 10 (later removals of
    // what it missed fail and leave it unchanged), and is sometimes replaced by a copy of a.
    {
        SplitMix64 rng(2026);
        Book a, b;
        EqualityTracker t;
        Id next_id = 1;
        Seq seq = 0;
        std::uint64_t equal_seen = 0, unequal_seen = 0;
        for (int step = 0; step < 4000; ++step) {
            const auto live = a.orders();
            Event e{++seq, 0, Kind::add, {}};
            if (live.empty() || rng.below(10) < 5) {
                e.order = {next_id++, rng.below(2) ? Side::buy : Side::sell, 95 + static_cast<Price>(rng.below(11)),
                           1 + static_cast<Qty>(rng.below(5))};
            } else {
                const Order& o = std::next(live.begin(), static_cast<std::ptrdiff_t>(rng.below(live.size())))->second;
                e.order = o;
                if (o.qty > 1 && rng.below(2)) {
                    e.kind = Kind::reduce;
                    e.order.qty = 1;
                } else {
                    e.kind = Kind::cancel;
                }
            }
            a.apply(e);
            t.touch(e);
            if (rng.below(10) != 0) {
                try { b.apply(e); } catch (const std::exception&) {}
                t.touch(e);
            }
            if (rng.below(200) == 0) {
                b = a;
                t.touch_all();
            }
            const bool same = t.equal(a, b);
            CHECK(same == (a == b));
            ++(same ? equal_seen : unequal_seen);
        }
        CHECK(equal_seen > 20 && unequal_seen > 20);
    }
    std::cout << "PASS: the equality tracker agrees with full book comparison\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
