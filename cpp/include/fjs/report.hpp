// JSON output of a schedule, read back by the Python checker (src/flexible_job_shop/schedule.py).
#pragma once

#include <ostream>
#include <string>

#include "fjs/instance.hpp"
#include "fjs/solution.hpp"

namespace fjs {

// Writes {"instance", "makespan", "schedule": [{op, job, index, machine, start, end}, ...], <extra>}.
// `extra_fields` is inserted as-is after "makespan" and must be valid JSON members ending in a comma, or empty.
void write_schedule_json(std::ostream& out, const Instance& inst, const Solution& sol, const std::string& extra_fields);

}  // namespace fjs
