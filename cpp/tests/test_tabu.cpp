#include <gtest/gtest.h>

#include "fjs/dispatch.hpp"
#include "fjs/solution.hpp"
#include "fjs/tabu.hpp"
#include "helpers.hpp"

using namespace fjs;

namespace {
TabuParams fixed_iterations(std::int64_t n, std::uint64_t seed = 1) {
    TabuParams p;
    p.seconds = 0;
    p.iterations = n;
    p.seed = seed;
    return p;
}
}  // namespace

TEST(Tabu, ImprovesOnDispatchAndStaysValid) {
    for (const char* name : {"mk01", "mk08", "dpp01a"}) {
        const Instance inst = test::benchmark(name);
        const auto start = best_dispatch(inst);
        const auto r = tabu_search(inst, start.solution, fixed_iterations(2000));
        EXPECT_EQ(validate(inst, r.best), "") << name;
        EXPECT_EQ(decode(inst, r.best)->makespan, r.makespan);
        EXPECT_LE(r.makespan, start.makespan);
        EXPECT_EQ(r.start_makespan, start.makespan);
        EXPECT_EQ(r.iterations, 2000);
    }
}

TEST(Tabu, SameSeedSameResult) {
    const Instance inst = test::benchmark("mk06");
    const auto start = best_dispatch(inst).solution;
    const auto a = tabu_search(inst, start, fixed_iterations(3000, 42));
    const auto b = tabu_search(inst, start, fixed_iterations(3000, 42));
    EXPECT_EQ(a.makespan, b.makespan);
    EXPECT_EQ(a.best.sequence, b.best.sequence);
    EXPECT_EQ(a.moves_evaluated, b.moves_evaluated);
}

TEST(Tabu, FindsTheOptimumOfMk01) {
    const Instance inst = test::benchmark("mk01");
    TabuParams p = fixed_iterations(50000);
    p.stop_at = 40;  // proven optimum
    const auto r = tabu_search(inst, best_dispatch(inst).solution, p);
    EXPECT_EQ(r.makespan, 40);
}

TEST(Tabu, TraceIsStrictlyImproving) {
    const Instance inst = test::benchmark("mk10");
    const auto r = tabu_search(inst, best_dispatch(inst).solution, fixed_iterations(3000));
    ASSERT_GE(r.trace.size(), 2u);
    for (std::size_t k = 1; k < r.trace.size(); ++k) {
        EXPECT_LT(r.trace[k].makespan, r.trace[k - 1].makespan);
        EXPECT_GE(r.trace[k].seconds, r.trace[k - 1].seconds);
    }
    EXPECT_EQ(r.trace.back().makespan, r.makespan);
}

TEST(Tabu, ParallelRunsReturnTheBestThread) {
    const Instance inst = test::benchmark("mk07");
    const auto start = best_dispatch(inst).solution;
    TabuParams p = fixed_iterations(1500, 10);
    p.threads = 3;
    const auto par = parallel_tabu_search(inst, start, p);
    int best_single = 1 << 30;
    for (std::uint64_t s = 10; s < 13; ++s)
        best_single = std::min(best_single, tabu_search(inst, start, fixed_iterations(1500, s)).makespan);
    EXPECT_EQ(par.makespan, best_single);
    EXPECT_EQ(par.iterations, 3 * 1500);
}

TEST(Tabu, AblationWithoutMemoryRuns) {
    const Instance inst = test::benchmark("mk02");
    TabuParams p = fixed_iterations(1000);
    p.use_tabu = false;
    const auto r = tabu_search(inst, best_dispatch(inst).solution, p);
    EXPECT_EQ(validate(inst, r.best), "");
}

TEST(Tabu, ReachesTheTinyOptimumProvenByCpSat) {
    const Instance inst = test::from_text(test::kTiny);
    const auto r = tabu_search(inst, best_dispatch(inst).solution, fixed_iterations(500));
    EXPECT_EQ(r.makespan, 7);  // tests/test_model.py: CP-SAT proves 7 optimal
}
