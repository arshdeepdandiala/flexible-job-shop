// Micro-benchmarks of the inner loop: one neighbourhood scan, one move, one tabu iteration.
//   cmake --preset bench && cmake --build --preset bench && ./build-bench/fjs_bench
#include <benchmark/benchmark.h>

#include <string>

#include "fjs/dispatch.hpp"
#include "fjs/instance.hpp"
#include "fjs/state.hpp"
#include "fjs/tabu.hpp"

namespace {

const fjs::Instance& instance(int which) {
    static const fjs::Instance mk10 = fjs::load_fjs(std::string(FJS_INSTANCE_DIR) + "/mk10.fjs");
    static const fjs::Instance dpp13 = fjs::load_fjs(std::string(FJS_INSTANCE_DIR) + "/dpp13a.fjs");
    return which == 0 ? mk10 : dpp13;
}

// A mid-search solution: 2000 tabu iterations from the best dispatching rule.
fjs::Solution warm(const fjs::Instance& inst) {
    fjs::TabuParams p;
    p.seconds = 0;
    p.iterations = 2000;
    return fjs::tabu_search(inst, fjs::best_dispatch(inst).solution, p).best;
}

// Every insertion of every critical operation, costed exactly: the work of one tabu iteration.
void BM_NeighbourhoodScan(benchmark::State& bs) {
    const auto& inst = instance(static_cast<int>(bs.range(0)));
    fjs::State s(inst, warm(inst));
    const auto critical = s.critical();
    std::int64_t moves = 0;
    for (auto _ : bs) {
        int best = 1 << 30;
        for (const int op : critical)
            s.for_each_insertion(op, [&](const fjs::Move& m) {
                best = std::min(best, m.makespan);
                ++moves;
            });
        benchmark::DoNotOptimize(best);
    }
    bs.counters["critical_ops"] = static_cast<double>(critical.size());
    bs.counters["moves/s"] = benchmark::Counter(static_cast<double>(moves), benchmark::Counter::kIsRate);
    bs.SetLabel(inst.name());
}
BENCHMARK(BM_NeighbourhoodScan)->Arg(0)->Arg(1)->Unit(benchmark::kMicrosecond);

// Removal pass for one operation (one O(|O|) longest-path pass) plus its insertions.
void BM_OneOperation(benchmark::State& bs) {
    const auto& inst = instance(static_cast<int>(bs.range(0)));
    fjs::State s(inst, warm(inst));
    const int op = s.critical()[s.critical().size() / 2];
    for (auto _ : bs) {
        int best = 1 << 30;
        s.for_each_insertion(op, [&](const fjs::Move& m) { best = std::min(best, m.makespan); });
        benchmark::DoNotOptimize(best);
    }
    bs.SetLabel(inst.name());
}
BENCHMARK(BM_OneOperation)->Arg(0)->Arg(1)->Unit(benchmark::kMicrosecond);

// A full tabu iteration including the move and the head/tail refresh.
void BM_TabuIterations(benchmark::State& bs) {
    const auto& inst = instance(static_cast<int>(bs.range(0)));
    const auto start = warm(inst);
    fjs::TabuParams p;
    p.seconds = 0;
    p.iterations = 1000;
    for (auto _ : bs) benchmark::DoNotOptimize(fjs::tabu_search(inst, start, p).makespan);
    bs.counters["iterations/s"] =
        benchmark::Counter(1000.0 * static_cast<double>(bs.iterations()), benchmark::Counter::kIsRate);
    bs.SetLabel(inst.name());
}
BENCHMARK(BM_TabuIterations)->Arg(0)->Arg(1)->Unit(benchmark::kMillisecond);

}  // namespace

BENCHMARK_MAIN();
