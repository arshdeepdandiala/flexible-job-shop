#include "fjs/dispatch.hpp"

#include <limits>
#include <stdexcept>
#include <string>

namespace fjs {
namespace {
std::size_t u(int i) { return static_cast<std::size_t>(i); }
}  // namespace

std::string_view rule_name(Rule rule) {
    switch (rule) {
        case Rule::SPT: return "spt";
        case Rule::MWKR: return "mwkr";
        case Rule::MOPNR: return "mopnr";
        case Rule::ECT: return "ect";
    }
    return "?";
}

Rule parse_rule(std::string_view name) {
    for (const Rule r : kAllRules)
        if (rule_name(r) == name) return r;
    throw std::invalid_argument("unknown rule '" + std::string(name) + "' (spt, mwkr, mopnr, ect)");
}

Solution dispatch(const Instance& inst, Rule rule) {
    const int n_jobs = inst.n_jobs();
    Solution sol;
    sol.machine.assign(u(inst.n_operations()), -1);
    sol.sequence.assign(u(inst.n_machines()), {});

    // Average processing time per operation, used for "work remaining".
    std::vector<double> avg_p(u(inst.n_operations()));
    for (int op = 0; op < inst.n_operations(); ++op) {
        double sum = 0;
        for (const Alternative& a : inst.alternatives(op)) sum += a.p;
        avg_p[u(op)] = sum / static_cast<double>(inst.alternatives(op).size());
    }
    std::vector<double> work_left(u(n_jobs), 0.0);
    for (int op = 0; op < inst.n_operations(); ++op) work_left[u(inst.job(op))] += avg_p[u(op)];

    std::vector<int> next_op(u(n_jobs)), job_ready(u(n_jobs), 0), machine_ready(u(inst.n_machines()), 0);
    for (int j = 0; j < n_jobs; ++j) next_op[u(j)] = inst.job_first(j);

    // Best machine for an operation: earliest completion, then shorter time, then lower id.
    auto best_machine = [&](int op, int& completion) {
        int best = -1;
        completion = std::numeric_limits<int>::max();
        int best_p = 0;
        for (const Alternative& a : inst.alternatives(op)) {
            const int c = std::max(job_ready[u(inst.job(op))], machine_ready[u(a.machine)]) + a.p;
            if (c < completion || (c == completion && (a.p < best_p || (a.p == best_p && a.machine < best)))) {
                best = a.machine;
                completion = c;
                best_p = a.p;
            }
        }
        return best;
    };

    for (int step = 0; step < inst.n_operations(); ++step) {
        int chosen = -1, chosen_machine = -1, chosen_completion = 0;
        double chosen_key = 0;  // larger is better
        for (int j = 0; j < n_jobs; ++j) {
            const int op = next_op[u(j)];
            if (op < 0) continue;
            int completion = 0;
            const int m = best_machine(op, completion);
            double key = 0;
            switch (rule) {
                case Rule::SPT: key = -static_cast<double>(inst.p(op, m)); break;
                case Rule::MWKR: key = work_left[u(j)]; break;
                case Rule::MOPNR: key = inst.job_first(j) + inst.job_size(j) - op; break;
                case Rule::ECT: key = -static_cast<double>(completion) + 1e-9 * work_left[u(j)]; break;
            }
            if (chosen < 0 || key > chosen_key) {  // ties keep the lower job id
                chosen = op;
                chosen_machine = m;
                chosen_completion = completion;
                chosen_key = key;
            }
        }
        const int j = inst.job(chosen);
        sol.machine[u(chosen)] = chosen_machine;
        sol.sequence[u(chosen_machine)].push_back(chosen);
        job_ready[u(j)] = chosen_completion;
        machine_ready[u(chosen_machine)] = chosen_completion;
        work_left[u(j)] -= avg_p[u(chosen)];
        next_op[u(j)] = inst.job_next(chosen);
    }
    return sol;
}

DispatchResult best_dispatch(const Instance& inst) {
    DispatchResult best{{}, Rule::SPT, std::numeric_limits<int>::max()};
    for (const Rule r : kAllRules) {
        Solution s = dispatch(inst, r);
        const int c = decode(inst, s).value().makespan;
        if (c < best.makespan) best = {std::move(s), r, c};
    }
    return best;
}

}  // namespace fjs
