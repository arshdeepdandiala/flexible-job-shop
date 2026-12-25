#include <gtest/gtest.h>

#include "fjs/dispatch.hpp"
#include "fjs/solution.hpp"
#include "helpers.hpp"

using namespace fjs;

TEST(Dispatch, EveryRuleGivesAValidSchedule) {
    for (const char* name : {"mk01", "mk10", "dpp01a", "dpp18a"}) {
        const Instance inst = test::benchmark(name);
        for (const Rule r : kAllRules) {
            const Solution s = dispatch(inst, r);
            EXPECT_EQ(validate(inst, s), "") << name << " " << rule_name(r);
        }
    }
}

TEST(Dispatch, BestRuleIsTheMinimum) {
    const Instance inst = test::benchmark("mk04");
    const auto best = best_dispatch(inst);
    for (const Rule r : kAllRules) EXPECT_LE(best.makespan, decode(inst, dispatch(inst, r))->makespan);
    EXPECT_EQ(decode(inst, best.solution)->makespan, best.makespan);
    EXPECT_GE(best.makespan, 60);  // proven optimum of mk04
}

TEST(Dispatch, RuleNamesRoundTrip) {
    for (const Rule r : kAllRules) EXPECT_EQ(parse_rule(rule_name(r)), r);
    EXPECT_THROW(parse_rule("fifo"), std::invalid_argument);
}

TEST(Decode, StartTimesRespectRoutesAndMachines) {
    const Instance inst = test::from_text(test::kTiny);
    // Hand-built: m1 runs op2 then op0; m2 runs op3, op1, op5; m3 runs op4.
    Solution s{{0, 1, 0, 1, 2, 1}, {{2, 0}, {3, 1, 5}, {4}}};
    const auto t = decode(inst, s);
    ASSERT_TRUE(t.has_value());
    EXPECT_EQ(t->start, (std::vector<int>{2, 5, 0, 2, 0, 7}));
    EXPECT_EQ(t->makespan, 8);
    // A cycle: op1 (job 0, second) before op3 on m2, but op3's job ... make op1 wait on op0 which waits on op2.
    Solution cyc{{0, 1, 0, 1, 2, 1}, {{0, 2}, {3, 1, 5}, {4}}};
    EXPECT_TRUE(decode(inst, cyc).has_value());  // still acyclic
    Solution bad{{0, 1, 0, 1, 2, 1}, {{2, 0}, {1, 3, 5}, {4}}};
    EXPECT_TRUE(decode(inst, bad).has_value());
    Solution wrong_machine{{2, 1, 0, 1, 2, 1}, {{2}, {3, 1, 5}, {4, 0}}};
    EXPECT_NE(validate(inst, wrong_machine), "");
}

TEST(Decode, DetectsCycles) {
    // Two jobs on two machines: job 0 = a(m1) -> b(m2), job 1 = c(m2) -> d(m1).
    const Instance inst = test::from_text("2 2 1\n2 1 1 1 1 2 1\n2 1 2 1 1 1 1\n");
    // m1: d before a, m2: b before c  =>  a -> b -> c -> d -> a.
    Solution s{{0, 1, 1, 0}, {{3, 0}, {1, 2}}};
    EXPECT_FALSE(decode(inst, s).has_value());
    EXPECT_NE(validate(inst, s), "");
}
