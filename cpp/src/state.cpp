#include "fjs/state.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace fjs {

State::State(const Instance& inst, Solution sol) : inst_(&inst), sol_(std::move(sol)) {
    if (const std::string why = validate(inst, sol_); !why.empty()) throw std::invalid_argument(why);
    const auto n = u(inst.n_operations());
    dur_.resize(n);
    mprev_.assign(n, -1);
    mnext_.assign(n, -1);
    pos_.assign(n, -1);
    head_.resize(n);
    tail_.resize(n);
    indegree_.resize(n);
    order_.resize(n);
    rm_head_.resize(n);
    rm_tail_.resize(n);
    critical_.reserve(n);
    for (int op = 0; op < inst.n_operations(); ++op) dur_[u(op)] = inst.p(op, sol_.machine[u(op)]);
    for (int m = 0; m < inst.n_machines(); ++m) relink(m);
    if (!refresh()) throw std::invalid_argument("solution has a cycle");
}

void State::relink(int machine) {
    const auto& seq = sol_.sequence[u(machine)];
    for (std::size_t k = 0; k < seq.size(); ++k) {
        const int op = seq[k];
        pos_[u(op)] = static_cast<int>(k);
        mprev_[u(op)] = k > 0 ? seq[k - 1] : -1;
        mnext_[u(op)] = k + 1 < seq.size() ? seq[k + 1] : -1;
    }
}

int State::longest_paths(int excluded, std::vector<int>& head, std::vector<int>& tail) {
    const int n = inst_->n_operations();
    // Machine neighbours with `excluded` spliced out of its machine.
    auto mp = [&](int op) {
        if (op == excluded) return -1;
        const int p = mprev_[u(op)];
        return (excluded >= 0 && p == excluded) ? mprev_[u(p)] : p;
    };
    auto mn = [&](int op) {
        if (op == excluded) return -1;
        const int s = mnext_[u(op)];
        return (excluded >= 0 && s == excluded) ? mnext_[u(s)] : s;
    };
    auto d = [&](int op) { return op == excluded ? 0 : dur_[u(op)]; };

    int top = 0;
    for (int op = 0; op < n; ++op) {
        indegree_[u(op)] = (inst_->job_prev(op) >= 0 ? 1 : 0) + (mp(op) >= 0 ? 1 : 0);
        head[u(op)] = 0;
        if (indegree_[u(op)] == 0) order_[u(top++)] = op;
    }
    // order_ doubles as the queue: [read, top) are ready, [0, read) are done.
    int makespan = 0;
    for (int read = 0; read < top; ++read) {
        const int op = order_[u(read)];
        const int end = head[u(op)] + d(op);
        makespan = std::max(makespan, end);
        for (const int next : {inst_->job_next(op), mn(op)}) {
            if (next < 0) continue;
            head[u(next)] = std::max(head[u(next)], end);
            if (--indegree_[u(next)] == 0) order_[u(top++)] = next;
        }
    }
    if (top != n) return -1;
    for (int k = n - 1; k >= 0; --k) {
        const int op = order_[u(k)];
        int q = 0;
        for (const int next : {inst_->job_next(op), mn(op)})
            if (next >= 0) q = std::max(q, d(next) + tail[u(next)]);
        tail[u(op)] = q;
    }
    return makespan;
}

bool State::refresh() {
    const int c = longest_paths(-1, head_, tail_);
    if (c < 0) return false;
    makespan_ = c;
    critical_.clear();
    for (int k = 0; k < inst_->n_operations(); ++k) {
        const int op = order_[u(k)];
        if (head_[u(op)] + dur_[u(op)] + tail_[u(op)] == makespan_) critical_.push_back(op);
    }
    return true;
}

void State::prepare_removal(int op) {
    rm_makespan_ = longest_paths(op, rm_head_, rm_tail_);
    if (rm_makespan_ < 0) throw std::logic_error("removal pass found a cycle");
}

bool State::apply(const Move& move) {
    const int op = move.op;
    const int old_machine = sol_.machine[u(op)];
    const int old_pos = pos_[u(op)];
    auto& from = sol_.sequence[u(old_machine)];
    from.erase(from.begin() + old_pos);
    auto& to = sol_.sequence[u(move.machine)];
    to.insert(to.begin() + move.position, op);
    sol_.machine[u(op)] = move.machine;
    dur_[u(op)] = inst_->p(op, move.machine);
    relink(old_machine);
    if (move.machine != old_machine) relink(move.machine);
    if (refresh()) return true;
    // Undo.
    to.erase(to.begin() + move.position);
    from.insert(from.begin() + old_pos, op);
    sol_.machine[u(op)] = old_machine;
    dur_[u(op)] = inst_->p(op, old_machine);
    relink(old_machine);
    if (move.machine != old_machine) relink(move.machine);
    if (!refresh()) throw std::logic_error("State::apply could not undo a move");
    return false;
}

}  // namespace fjs
