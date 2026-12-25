#include "fjs/report.hpp"

#include <stdexcept>

namespace fjs {

void write_schedule_json(std::ostream& out, const Instance& inst, const Solution& sol,
                         const std::string& extra_fields) {
    const auto times = decode(inst, sol);
    if (!times) throw std::invalid_argument("cannot write an invalid solution");
    out << "{\n  \"instance\": \"" << inst.name() << "\",\n  \"makespan\": " << times->makespan << ",\n";
    out << extra_fields;
    out << "  \"schedule\": [\n";
    for (int op = 0; op < inst.n_operations(); ++op) {
        const int m = sol.machine[static_cast<std::size_t>(op)];
        const int s = times->start[static_cast<std::size_t>(op)];
        out << "    {\"op\": " << op << ", \"job\": " << inst.job(op) << ", \"index\": " << inst.index_in_job(op)
            << ", \"machine\": " << m << ", \"start\": " << s << ", \"end\": " << s + inst.p(op, m) << "}"
            << (op + 1 < inst.n_operations() ? ",\n" : "\n");
    }
    out << "  ]\n}\n";
}

}  // namespace fjs
