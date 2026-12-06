#pragma once
#include "engine.hpp"
#include <set>
#include <utility>

namespace ravel {
// Decides whether two books are equal by comparing only the price levels that either book changed
// since the two were last found equal. Every change to either book must be reported: touch() for
// the level one event changes, touch_all() for a wholesale change such as installing a snapshot.
// A level neither book touched is unchanged in both since they were last equal, so it still matches;
// the answer is therefore exactly a == b, at the cost of the touched levels only.
class EqualityTracker {
    std::set<std::pair<Side, Price>> touched_;
    bool all_ = false;  // a wholesale change: compare everything once
public:
    void touch(Side side, Price price) { if (!all_) touched_.emplace(side, price); }
    void touch(const Event& e) { touch(e.order.side, e.order.price); }
    void touch_all() { all_ = true; touched_.clear(); }
    std::size_t touched() const { return touched_.size(); }

    // Exactly a == b. When they are equal, the touched levels are forgotten: the books are the new baseline.
    bool equal(const Book& a, const Book& b) {
        bool same = true;
        if (all_) {
            same = a == b;
        } else {
            for (const auto& [side, price] : touched_) {
                const Ladder& la = side == Side::buy ? a.bids() : a.asks();
                const Ladder& lb = side == Side::buy ? b.bids() : b.asks();
                const auto ia = la.find(price), ib = lb.find(price);
                const bool in_a = ia != la.end(), in_b = ib != lb.end();
                if (in_a != in_b || (in_a && ia->second != ib->second)) {
                    same = false;
                    break;
                }
            }
        }
        if (same) {
            touched_.clear();
            all_ = false;
        }
        return same;
    }
};
}
