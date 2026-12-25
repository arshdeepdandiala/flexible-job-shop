// A flexible job-shop instance in flat arrays indexed by operation id (docs/plan.md, section 3).
#pragma once

#include <filesystem>
#include <istream>
#include <span>
#include <string>
#include <vector>

namespace fjs {

struct Alternative {
    int machine;
    int p;  // processing time p_om on this machine
};

class Instance {
   public:
    // Builds the instance from each job's operations, each a list of (machine, p) alternatives.
    Instance(std::string name, int n_machines, const std::vector<std::vector<std::vector<Alternative>>>& jobs);

    [[nodiscard]] const std::string& name() const { return name_; }
    [[nodiscard]] int n_jobs() const { return static_cast<int>(job_first_.size()); }
    [[nodiscard]] int n_machines() const { return n_machines_; }
    [[nodiscard]] int n_operations() const { return static_cast<int>(job_.size()); }

    [[nodiscard]] int job(int op) const { return job_[idx(op)]; }
    [[nodiscard]] int index_in_job(int op) const { return op - job_first_[idx(job(op))]; }
    // Job predecessor / successor of an operation, or -1 at either end of the route.
    [[nodiscard]] int job_prev(int op) const { return job_prev_[idx(op)]; }
    [[nodiscard]] int job_next(int op) const { return job_next_[idx(op)]; }
    [[nodiscard]] int job_first(int j) const { return job_first_[idx(j)]; }
    [[nodiscard]] int job_size(int j) const { return job_size_[idx(j)]; }

    [[nodiscard]] std::span<const Alternative> alternatives(int op) const {
        return {alts_.data() + alt_begin_[idx(op)], alts_.data() + alt_begin_[idx(op) + 1]};
    }
    // p_om, or 0 if machine m cannot run operation op.
    [[nodiscard]] int p(int op, int m) const { return p_table_[idx(op) * idx(n_machines_) + idx(m)]; }
    [[nodiscard]] int min_p(int op) const { return min_p_[idx(op)]; }

   private:
    static std::size_t idx(int i) { return static_cast<std::size_t>(i); }

    std::string name_;
    int n_machines_;
    std::vector<int> job_, job_prev_, job_next_, job_first_, job_size_, alt_begin_, p_table_, min_p_;
    std::vector<Alternative> alts_;
};

// Parses the FJSPLIB text format (data/SOURCES.md). Throws std::runtime_error on malformed input.
Instance parse_fjs(std::istream& in, std::string name);
Instance load_fjs(const std::filesystem::path& path);

}  // namespace fjs
