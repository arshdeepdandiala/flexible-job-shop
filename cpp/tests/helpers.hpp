#pragma once

#include <random>
#include <sstream>
#include <string>

#include "fjs/dispatch.hpp"
#include "fjs/instance.hpp"
#include "fjs/state.hpp"

namespace fjs::test {

inline Instance from_text(const std::string& text, const std::string& name = "tiny") {
    std::istringstream in(text);
    return parse_fjs(in, name);
}

inline Instance benchmark(const std::string& name) {
    return load_fjs(std::string(FJS_INSTANCE_DIR) + "/" + name + ".fjs");
}

// 3 jobs, 3 machines. Job 0: op0 on m1 (3) or m2 (5), op1 on m2 (2). Job 1: op2 on m1 (2) or m3 (4),
// op3 on m2 (3) or m3 (3). Job 2: op4 on m3 (2), op5 on m1 (4) or m2 (1). (Machines 1-based in the text.)
inline const char* kTiny = R"(3 3 1.7
2 2 1 3 2 5 1 2 2
2 2 1 2 3 4 2 2 3 3 3
2 1 3 2 2 1 4 2 1
)";

// A random walk of `steps` random feasible moves from the best dispatching solution.
inline Solution random_solution(const Instance& inst, int steps, std::uint64_t seed) {
    std::mt19937_64 rng(seed);
    State s(inst, best_dispatch(inst).solution);
    std::vector<Move> moves;
    for (int k = 0; k < steps; ++k) {
        const int op = std::uniform_int_distribution<int>(0, inst.n_operations() - 1)(rng);
        moves.clear();
        s.for_each_insertion(op, [&](const Move& m) { moves.push_back(m); });
        if (!moves.empty()) s.apply(moves[std::uniform_int_distribution<std::size_t>(0, moves.size() - 1)(rng)]);
    }
    return s.solution();
}

}  // namespace fjs::test
