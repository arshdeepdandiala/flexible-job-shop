#include <gtest/gtest.h>

#include "fjs/solution.hpp"
#include "fjs/state.hpp"
#include "helpers.hpp"

using namespace fjs;

TEST(State, HeadsAreTheDecodedStartTimes) {
    for (const char* name : {"mk01", "mk06", "dpp07a"}) {
        const Instance inst = test::benchmark(name);
        const Solution sol = test::random_solution(inst, 200, 7);
        const State s(inst, sol);
        const auto t = decode(inst, sol);
        ASSERT_TRUE(t.has_value());
        EXPECT_EQ(s.makespan(), t->makespan);
        for (int op = 0; op < inst.n_operations(); ++op) {
            EXPECT_EQ(s.head(op), t->start[static_cast<std::size_t>(op)]);
            EXPECT_LE(s.head(op) + s.duration(op) + s.tail(op), s.makespan());
        }
    }
}

TEST(State, CriticalOperationsFormAPathFromZeroToMakespan) {
    const Instance inst = test::benchmark("mk03");
    const State s(inst, test::random_solution(inst, 100, 3));
    ASSERT_FALSE(s.critical().empty());
    bool starts_at_zero = false, ends_at_cmax = false;
    for (const int op : s.critical()) {
        starts_at_zero |= s.head(op) == 0;
        ends_at_cmax |= s.head(op) + s.duration(op) == s.makespan();
    }
    EXPECT_TRUE(starts_at_zero);
    EXPECT_TRUE(ends_at_cmax);
}

// The core claim of docs/plan.md 4.2: every insertion the M&G rule allows is acyclic, and its
// O(1) makespan is exact. Checked by applying every move to a copy and recomputing from scratch.
TEST(State, EveryInsertionIsFeasibleAndExactlyCosted) {
    long checked = 0;
    for (const char* name : {"mk01", "mk02", "mk06", "dpp03a", "dpp09a"}) {
        const Instance inst = test::benchmark(name);
        for (std::uint64_t seed = 1; seed <= 3; ++seed) {
            State s(inst, test::random_solution(inst, 300, seed));
            for (int op = 0; op < inst.n_operations(); op += 3) {  // every third op, critical or not
                std::vector<Move> moves;
                s.for_each_insertion(op, [&](const Move& m) { moves.push_back(m); });
                for (const Move& m : moves) {
                    State copy = s;
                    ASSERT_TRUE(copy.apply(m)) << name << " op " << op;
                    const auto t = decode(inst, copy.solution());
                    ASSERT_TRUE(t.has_value());
                    ASSERT_EQ(t->makespan, m.makespan) << name << " op " << op << " to m" << m.machine;
                    ASSERT_EQ(copy.makespan(), m.makespan);
                    ++checked;
                }
            }
        }
    }
    EXPECT_GT(checked, 5000);
}

TEST(State, OwnMachineReinsertionIsOffered) {
    // An op alone on its only machine has no move; an op with two machines has moves on both.
    const Instance inst = test::from_text(test::kTiny);
    State s(inst, Solution{{0, 1, 0, 1, 2, 1}, {{2, 0}, {3, 1, 5}, {4}}});
    int n4 = 0;
    s.for_each_insertion(4, [&](const Move&) { ++n4; });
    EXPECT_EQ(n4, 0);
    bool other_machine = false;
    s.for_each_insertion(0, [&](const Move& m) { other_machine |= m.machine == 1; });
    EXPECT_TRUE(other_machine);
}

TEST(State, RejectsInvalidSolutions) {
    const Instance inst = test::from_text(test::kTiny);
    EXPECT_THROW(State(inst, Solution{{0, 1, 0, 1, 2, 1}, {{2}, {3, 1, 5}, {4}}}), std::invalid_argument);
}
