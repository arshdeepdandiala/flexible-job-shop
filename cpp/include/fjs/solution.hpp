// A solution is an assignment plus a sequence on every machine; the schedule follows from it.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "fjs/instance.hpp"

namespace fjs {

struct Solution {
    std::vector<int> machine;                // machine of each operation (x_om = 1)
    std::vector<std::vector<int>> sequence;  // operation ids on each machine, in processing order
};

struct Times {
    std::vector<int> start;  // earliest (semi-active) start of each operation
    int makespan = 0;
};

// Earliest start times for the given assignment and sequences, or nullopt if they are inconsistent
// (an operation missing or on an ineligible machine) or create a cycle with the job routes.
std::optional<Times> decode(const Instance& inst, const Solution& sol);

// Plain-text reason a solution is invalid, or empty if it is valid.
std::string validate(const Instance& inst, const Solution& sol);

}  // namespace fjs
