#include "fjs/tabu.hpp"

#include <algorithm>
#include <chrono>
#include <random>
#include <thread>

#include "fjs/state.hpp"

namespace fjs {
namespace {

using Clock = std::chrono::steady_clock;

std::size_t u(int i) { return static_cast<std::size_t>(i); }

double since(Clock::time_point t0) { return std::chrono::duration<double>(Clock::now() - t0).count(); }

// Applies one feasible move chosen uniformly at random among all insertions of a random critical op.
void random_move(State& state, std::mt19937_64& rng, std::vector<Move>& scratch) {
    const auto& crit = state.critical();
    if (crit.empty()) return;
    const int op = crit[std::uniform_int_distribution<std::size_t>(0, crit.size() - 1)(rng)];
    scratch.clear();
    state.for_each_insertion(op, [&](const Move& m) { scratch.push_back(m); });
    if (scratch.empty()) return;
    state.apply(scratch[std::uniform_int_distribution<std::size_t>(0, scratch.size() - 1)(rng)]);
}

}  // namespace

TabuResult tabu_search(const Instance& inst, const Solution& start, const TabuParams& params) {
    const auto t0 = Clock::now();
    std::mt19937_64 rng(params.seed);
    State state(inst, start);
    // Tabu memory: an operation that was just moved may not move again until iteration tabu_until[op].
    std::vector<std::int64_t> tabu_until(u(inst.n_operations()), 0);
    std::vector<Move> scratch;
    scratch.reserve(u(inst.n_operations()) * 4);
    std::uniform_int_distribution<int> tenure(params.tenure_min, std::max(params.tenure_min, params.tenure_max));

    TabuResult res;
    res.best = state.solution();
    res.makespan = res.start_makespan = state.makespan();
    res.best_seed = params.seed;
    res.trace.push_back({0.0, res.makespan});
    int stall = 0;

    auto out_of_time = [&]() {
        if (params.iterations >= 0 && res.iterations >= params.iterations) return true;
        return params.seconds > 0 && since(t0) >= params.seconds;
    };
    std::vector<int> critical;
    while (!out_of_time() && res.makespan > params.stop_at) {
        const std::int64_t iter = res.iterations++;
        // Best admissible move: lowest C_max, then shortest path through the moved op, then random.
        Move best;
        bool found = false;
        std::int64_t ties = 0;
        critical = state.critical();  // copy: for_each_insertion reuses the state's scratch, not this list
        for (const int op : critical) {
            state.for_each_insertion(op, [&](const Move& m) {
                ++res.moves_evaluated;
                if (params.use_tabu && tabu_until[u(m.op)] > iter && m.makespan >= res.makespan)
                    return;  // tabu and not aspirating
                if (found && (m.makespan > best.makespan || (m.makespan == best.makespan && m.through > best.through)))
                    return;
                if (found && m.makespan == best.makespan && m.through == best.through) {
                    if (std::uniform_int_distribution<std::int64_t>(0, ties++)(rng) != 0) return;  // reservoir
                } else {
                    ties = 1;
                }
                best = m;
                found = true;
            });
        }
        if (!found) {  // every move tabu: shake instead
            random_move(state, rng, scratch);
            continue;
        }
        if (!state.apply(best)) continue;  // cannot happen with the M&G rule; guard
        if (params.use_tabu) {
            // Tenure grows with the critical path: a long path has more operations to try in the meantime.
            const auto scaled = static_cast<int>(params.tenure_per_critical * static_cast<double>(critical.size()));
            tabu_until[u(best.op)] = iter + 1 + tenure(rng) + scaled;
        }

        if (state.makespan() < res.makespan) {
            res.makespan = state.makespan();
            res.best = state.solution();
            res.time_to_best = since(t0);
            res.trace.push_back({res.time_to_best, res.makespan});
            stall = 0;
        } else if (++stall >= params.stall_limit) {
            state = State(inst, res.best);
            for (int k = 0; k < params.perturbation; ++k) random_move(state, rng, scratch);
            ++res.restarts;
            stall = 0;
        }
    }
    res.seconds = since(t0);
    return res;
}

TabuResult parallel_tabu_search(const Instance& inst, const Solution& start, const TabuParams& params) {
    const auto t0 = Clock::now();
    const int n = std::max(1, params.threads);
    std::vector<TabuResult> results(u(n));
    {
        std::vector<std::jthread> workers;
        workers.reserve(u(n));
        for (int t = 0; t < n; ++t) {
            workers.emplace_back([&, t]() {
                TabuParams p = params;
                p.seed = params.seed + static_cast<std::uint64_t>(t);
                results[u(t)] = tabu_search(inst, start, p);
            });
        }
    }  // jthreads join here
    auto winner = std::min_element(results.begin(), results.end(), [](const TabuResult& a, const TabuResult& b) {
        return a.makespan < b.makespan || (a.makespan == b.makespan && a.time_to_best < b.time_to_best);
    });
    TabuResult res = std::move(*winner);
    res.iterations = res.moves_evaluated = 0;
    res.restarts = 0;
    for (const TabuResult& r : results) {
        res.iterations += r.iterations;
        res.moves_evaluated += r.moves_evaluated;
        res.restarts += r.restarts;
    }
    res.seconds = since(t0);
    return res;
}

}  // namespace fjs
