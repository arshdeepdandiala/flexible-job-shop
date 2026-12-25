#include "fjs/instance.hpp"

#include <algorithm>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace fjs {

Instance::Instance(std::string name, int n_machines, const std::vector<std::vector<std::vector<Alternative>>>& jobs)
    : name_(std::move(name)), n_machines_(n_machines) {
    if (n_machines <= 0) throw std::invalid_argument("instance needs at least one machine");
    alt_begin_.push_back(0);
    for (std::size_t j = 0; j < jobs.size(); ++j) {
        if (jobs[j].empty()) throw std::invalid_argument("job " + std::to_string(j) + " has no operations");
        job_first_.push_back(static_cast<int>(job_.size()));
        job_size_.push_back(static_cast<int>(jobs[j].size()));
        for (std::size_t i = 0; i < jobs[j].size(); ++i) {
            const int op = static_cast<int>(job_.size());
            job_.push_back(static_cast<int>(j));
            job_prev_.push_back(i == 0 ? -1 : op - 1);
            job_next_.push_back(i + 1 == jobs[j].size() ? -1 : op + 1);
            if (jobs[j][i].empty()) throw std::invalid_argument("an operation has no eligible machine");
            for (const Alternative& a : jobs[j][i]) {
                if (a.machine < 0 || a.machine >= n_machines) throw std::invalid_argument("machine out of range");
                if (a.p <= 0) throw std::invalid_argument("processing times must be positive");
                alts_.push_back(a);
            }
            alt_begin_.push_back(static_cast<int>(alts_.size()));
        }
    }
    const auto n = static_cast<std::size_t>(n_operations());
    p_table_.assign(n * static_cast<std::size_t>(n_machines), 0);
    min_p_.assign(n, std::numeric_limits<int>::max());
    for (std::size_t op = 0; op < n; ++op) {
        for (const Alternative& a : alternatives(static_cast<int>(op))) {
            int& cell = p_table_[op * static_cast<std::size_t>(n_machines) + static_cast<std::size_t>(a.machine)];
            cell = cell == 0 ? a.p : std::min(cell, a.p);  // a repeated machine keeps the faster time
            min_p_[op] = std::min(min_p_[op], a.p);
        }
    }
}

Instance parse_fjs(std::istream& in, std::string name) {
    auto take = [&in, &name]() {
        double value = 0;  // some files write the header average as a decimal
        if (!(in >> value)) throw std::runtime_error(name + ": file ends early or has a non-number");
        return value;
    };
    auto take_int = [&take, &name]() {
        const double v = take();
        const int i = static_cast<int>(v);
        if (static_cast<double>(i) != v) throw std::runtime_error(name + ": expected an integer");
        return i;
    };
    const int n_jobs = take_int();
    const int n_machines = take_int();
    (void)take();  // average machines per operation: wrong in some files, not needed
    if (n_jobs <= 0 || n_machines <= 0) throw std::runtime_error(name + ": bad header");

    std::vector<std::vector<std::vector<Alternative>>> jobs(static_cast<std::size_t>(n_jobs));
    for (auto& job : jobs) {
        const int n_ops = take_int();
        if (n_ops <= 0) throw std::runtime_error(name + ": job with no operations");
        job.resize(static_cast<std::size_t>(n_ops));
        for (auto& op : job) {
            const int n_alts = take_int();
            if (n_alts <= 0) throw std::runtime_error(name + ": operation with no machine");
            for (int a = 0; a < n_alts; ++a) {
                const int machine = take_int() - 1;  // 1-based in the file
                const int p = take_int();
                if (machine < 0 || machine >= n_machines) throw std::runtime_error(name + ": machine out of range");
                if (p <= 0) throw std::runtime_error(name + ": non-positive processing time");
                op.push_back({machine, p});
            }
        }
    }
    double extra = 0;
    if (in >> extra) throw std::runtime_error(name + ": unread numbers at the end");
    return {std::move(name), n_machines, jobs};
}

Instance load_fjs(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open " + path.string());
    return parse_fjs(in, path.stem().string());
}

}  // namespace fjs
