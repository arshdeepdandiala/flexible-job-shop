// Tabu search over the M&G insertion neighbourhood (docs/plan.md, section 4.2).
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "fjs/instance.hpp"
#include "fjs/solution.hpp"

namespace fjs {

struct TabuParams {
    double seconds = 10.0;         // wall-clock limit per run (<= 0: no limit)
    std::int64_t iterations = -1;  // iteration limit per run (< 0: no limit); use this for reproducible runs
    std::uint64_t seed = 1;
    int threads = 1;       // independent runs in parallel; the best one is returned
    bool use_tabu = true;  // false: plain best-move descent with restarts (ablation)
    // A moved operation stays tabu for U[tenure_min, tenure_max] + tenure_per_critical * |critical ops| iterations.
    int tenure_min = 2;
    int tenure_max = 5;
    double tenure_per_critical = 0.5;
    int stall_limit = 8000;  // iterations without a new best before a restart from the best
    int perturbation = 4;    // random moves applied at each restart
    int stop_at = 0;         // stop as soon as C_max <= stop_at (e.g. a known optimum); 0: never
};

struct TracePoint {
    double seconds;
    int makespan;
};

struct TabuResult {
    Solution best;
    int makespan = 0;
    int start_makespan = 0;
    std::int64_t iterations = 0;       // summed over threads
    std::int64_t moves_evaluated = 0;  // summed over threads
    int restarts = 0;                  // summed over threads
    double seconds = 0;                // wall-clock time of the whole call
    double time_to_best = 0;           // when the winning run found its best
    std::uint64_t best_seed = 0;       // seed of the winning run
    std::vector<TracePoint> trace;     // improvements of the winning run
};

// One run, single-threaded.
TabuResult tabu_search(const Instance& inst, const Solution& start, const TabuParams& params);

// params.threads independent runs (seeds seed, seed+1, ...) in std::jthread; returns the best.
TabuResult parallel_tabu_search(const Instance& inst, const Solution& start, const TabuParams& params);

}  // namespace fjs
