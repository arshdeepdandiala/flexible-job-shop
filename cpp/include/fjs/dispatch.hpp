// Dispatching-rule baseline (docs/plan.md, section 4.1): build the schedule forward in time.
#pragma once

#include <array>
#include <string_view>

#include "fjs/instance.hpp"
#include "fjs/solution.hpp"

namespace fjs {

enum class Rule {
    SPT,    // shortest processing time first
    MWKR,   // most work remaining in the job first
    MOPNR,  // most operations remaining in the job first
    ECT,    // earliest completion time over all (operation, machine) pairs
};

inline constexpr std::array<Rule, 4> kAllRules{Rule::SPT, Rule::MWKR, Rule::MOPNR, Rule::ECT};

std::string_view rule_name(Rule rule);
Rule parse_rule(std::string_view name);  // throws std::invalid_argument

// One forward pass with the given rule. Each chosen operation goes to the eligible machine where it would
// finish earliest (ties: shorter time, then lower machine id).
Solution dispatch(const Instance& inst, Rule rule);

struct DispatchResult {
    Solution solution;
    Rule rule;
    int makespan;
};

// All rules, keeping the shortest makespan (ties: the earlier rule in kAllRules).
DispatchResult best_dispatch(const Instance& inst);

}  // namespace fjs
