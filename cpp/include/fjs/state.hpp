// The disjunctive graph of one solution, with heads, tails and the Mastrolilli-Gambardella insertion
// neighbourhood evaluated exactly (docs/plan.md, sections 3 and 4.2).
#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

#include "fjs/instance.hpp"
#include "fjs/solution.hpp"

namespace fjs {

// Move critical operation `op` to `machine`, at index `position` of that machine's sequence with `op`
// already removed from it. `makespan` is the exact makespan after the move.
struct Move {
    int op = -1;
    int machine = -1;
    int position = -1;
    int pred = -1;     // operation right before `op` after the move, or -1 if first on the machine
    int makespan = 0;  // exact C_max after the move
    int through = 0;   // length of the longest path through `op` after the move (tie-breaker)
};

class State {
   public:
    // Throws std::invalid_argument if the solution is invalid.
    State(const Instance& inst, Solution sol);

    [[nodiscard]] const Instance& instance() const { return *inst_; }
    [[nodiscard]] const Solution& solution() const { return sol_; }
    [[nodiscard]] int makespan() const { return makespan_; }
    [[nodiscard]] int head(int op) const { return head_[u(op)]; }  // r_o, earliest start
    [[nodiscard]] int tail(int op) const { return tail_[u(op)]; }  // q_o, longest path after o ends
    [[nodiscard]] int duration(int op) const { return dur_[u(op)]; }
    [[nodiscard]] int machine_prev(int op) const { return mprev_[u(op)]; }
    // Operations with r + p + q = C_max, in topological order.
    [[nodiscard]] const std::vector<int>& critical() const { return critical_; }

    // Calls f(const Move&) for every feasible insertion of `op` other than leaving it where it is.
    // `op` does not have to be critical, but only critical moves can shorten the makespan.
    template <class F>
    void for_each_insertion(int op, F&& f);

    // Applies a move from for_each_insertion. Returns false and leaves the state unchanged if the move
    // would create a cycle (the M&G rule says it cannot; this is a guard, counted by the tests).
    bool apply(const Move& move);

   private:
    static std::size_t u(int i) { return static_cast<std::size_t>(i); }
    void relink(int machine);
    // Heads, tails and C_max of the graph, with `excluded` (or -1) taken off its machine and given
    // duration 0. Returns -1 if the graph has a cycle.
    int longest_paths(int excluded, std::vector<int>& head, std::vector<int>& tail);
    void prepare_removal(int op);
    // Recomputes heads, tails, C_max and the critical operations; false if the graph has a cycle.
    bool refresh();

    const Instance* inst_;
    Solution sol_;
    int makespan_ = 0;
    std::vector<int> dur_, mprev_, mnext_, pos_, head_, tail_, critical_;
    // Scratch, sized once.
    std::vector<int> indegree_, order_, rm_head_, rm_tail_;
    int rm_makespan_ = 0;
};

template <class F>
void State::for_each_insertion(int op, F&& f) {
    prepare_removal(op);
    const int r_v = rm_head_[u(op)];
    const int q_v = rm_tail_[u(op)];
    const int home = sol_.machine[u(op)];
    for (const Alternative& alt : inst_->alternatives(op)) {
        const int k = alt.machine;
        const auto& full = sol_.sequence[u(k)];
        // Q = machine k's sequence without op. `at(i)` reads it without copying.
        const bool skip = (k == home);
        const int skip_pos = skip ? pos_[u(op)] : -1;
        const int size = static_cast<int>(full.size()) - (skip ? 1 : 0);
        auto at = [&](int i) { return full[u(skip && i >= skip_pos ? i + 1 : i)]; };

        // Feasible positions: after every x in L\R, before every x in R\L (M&G 2000, Theorem 2).
        int lo = 0, hi = size;
        for (int i = 0; i < size; ++i) {
            const int x = at(i);
            const bool in_l = rm_tail_[u(x)] + dur_[u(x)] > q_v;
            const bool in_r = rm_head_[u(x)] + dur_[u(x)] > r_v;
            if (in_l && !in_r) lo = i + 1;
            if (in_r && !in_l && hi == size) hi = i;
        }
        for (int i = lo; i <= hi; ++i) {
            if (skip && i == skip_pos) continue;  // where it already is
            const int pred = i > 0 ? at(i - 1) : -1;
            const int succ = i < size ? at(i) : -1;
            const int start = pred >= 0 ? std::max(r_v, rm_head_[u(pred)] + dur_[u(pred)]) : r_v;
            const int after = succ >= 0 ? std::max(q_v, rm_tail_[u(succ)] + dur_[u(succ)]) : q_v;
            const int through = start + alt.p + after;
            f(Move{op, k, i, pred, std::max(rm_makespan_, through), through});
        }
    }
}

}  // namespace fjs
