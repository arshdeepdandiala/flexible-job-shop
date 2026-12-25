#include "fjs/solution.hpp"

#include <algorithm>
#include <cstddef>

namespace fjs {
namespace {
std::size_t u(int i) { return static_cast<std::size_t>(i); }
}  // namespace

std::string validate(const Instance& inst, const Solution& sol) {
    const int n = inst.n_operations();
    if (static_cast<int>(sol.machine.size()) != n) return "machine vector has the wrong size";
    if (static_cast<int>(sol.sequence.size()) != inst.n_machines()) return "sequence count != machines";
    std::vector<int> seen(u(n), 0);
    for (int m = 0; m < inst.n_machines(); ++m) {
        for (const int op : sol.sequence[u(m)]) {
            if (op < 0 || op >= n) return "unknown operation " + std::to_string(op);
            if (seen[u(op)]++ != 0) return "operation " + std::to_string(op) + " sequenced twice";
            if (sol.machine[u(op)] != m) return "operation " + std::to_string(op) + " sequenced on the wrong machine";
            if (inst.p(op, m) == 0) return "operation " + std::to_string(op) + " on an ineligible machine";
        }
    }
    if (std::find(seen.begin(), seen.end(), 0) != seen.end()) return "an operation is not sequenced";
    if (!decode(inst, sol)) return "sequences create a cycle with the job routes";
    return {};
}

std::optional<Times> decode(const Instance& inst, const Solution& sol) {
    const int n = inst.n_operations();
    if (static_cast<int>(sol.machine.size()) != n || static_cast<int>(sol.sequence.size()) != inst.n_machines())
        return std::nullopt;
    std::vector<int> machine_next(u(n), -1), indegree(u(n), 0), placed(u(n), 0);
    for (int m = 0; m < inst.n_machines(); ++m) {
        const auto& seq = sol.sequence[u(m)];
        for (std::size_t k = 0; k < seq.size(); ++k) {
            const int op = seq[k];
            if (op < 0 || op >= n || sol.machine[u(op)] != m || inst.p(op, m) == 0 || placed[u(op)]++ != 0)
                return std::nullopt;
            if (k + 1 < seq.size()) {
                machine_next[u(op)] = seq[k + 1];
                ++indegree[u(seq[k + 1])];
            }
        }
    }
    for (int op = 0; op < n; ++op) {
        if (placed[u(op)] == 0) return std::nullopt;
        if (inst.job_prev(op) >= 0) ++indegree[u(op)];
    }
    Times t;
    t.start.assign(u(n), 0);
    std::vector<int> stack;
    for (int op = 0; op < n; ++op)
        if (indegree[u(op)] == 0) stack.push_back(op);
    int done = 0;
    while (!stack.empty()) {
        const int op = stack.back();
        stack.pop_back();
        ++done;
        const int end = t.start[u(op)] + inst.p(op, sol.machine[u(op)]);
        t.makespan = std::max(t.makespan, end);
        for (const int next : {inst.job_next(op), machine_next[u(op)]}) {
            if (next < 0) continue;
            t.start[u(next)] = std::max(t.start[u(next)], end);
            if (--indegree[u(next)] == 0) stack.push_back(next);
        }
    }
    if (done != n) return std::nullopt;
    return t;
}

}  // namespace fjs
