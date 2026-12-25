// Command-line front end: dispatching rules or tabu search on one FJSPLIB instance.
//
//   fjs_solve --instance ../data/instances/mk01.fjs --method tabu --seconds 10 --threads 4 --out mk01.json
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>

#include "fjs/dispatch.hpp"
#include "fjs/instance.hpp"
#include "fjs/report.hpp"
#include "fjs/tabu.hpp"

namespace {

constexpr std::string_view kUsage = R"(usage: fjs_solve --instance FILE [options]

  --method dispatch|tabu   default tabu (tabu starts from the best dispatching rule)
  --rule best|spt|mwkr|mopnr|ect   dispatching rule (default best)
  --seconds S              time limit per run (default 10)
  --iterations N           iteration limit per run, for reproducible runs (default none)
  --threads T              parallel independent runs (default 1)
  --seed N                 base seed (default 1)
  --no-tabu                ablation: best-move descent with restarts, no tabu memory
  --tenure MIN MAX         random part of the tabu tenure (default 2 5)
  --tenure-per-critical F  tenure added per critical operation (default 0.5)
  --stall N                iterations without improvement before a restart (default 8000)
  --perturb K              random moves per restart (default 4)
  --stop-at C              stop once the makespan reaches C (default never)
  --out FILE               write JSON there (default stdout)
  --quiet                  no progress line on stderr
)";

[[noreturn]] void fail(const std::string& msg) {
    std::cerr << "fjs_solve: " << msg << "\n\n" << kUsage;
    std::exit(2);
}

}  // namespace

int main(int argc, char** argv) {
    std::string instance_path, method = "tabu", rule = "best", out_path;
    fjs::TabuParams params;
    bool quiet = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) fail("missing value after " + std::string(a));
            return argv[++i];
        };
        try {
            if (a == "--instance")
                instance_path = next();
            else if (a == "--method")
                method = next();
            else if (a == "--rule")
                rule = next();
            else if (a == "--seconds")
                params.seconds = std::stod(next());
            else if (a == "--iterations")
                params.iterations = std::stoll(next());
            else if (a == "--threads")
                params.threads = std::stoi(next());
            else if (a == "--seed")
                params.seed = std::stoull(next());
            else if (a == "--no-tabu")
                params.use_tabu = false;
            else if (a == "--tenure-per-critical")
                params.tenure_per_critical = std::stod(next());
            else if (a == "--tenure") {
                params.tenure_min = std::stoi(next());
                params.tenure_max = std::stoi(next());
            } else if (a == "--stall")
                params.stall_limit = std::stoi(next());
            else if (a == "--perturb")
                params.perturbation = std::stoi(next());
            else if (a == "--stop-at")
                params.stop_at = std::stoi(next());
            else if (a == "--out")
                out_path = next();
            else if (a == "--quiet")
                quiet = true;
            else if (a == "--help" || a == "-h") {
                std::cout << kUsage;
                return 0;
            } else
                fail("unknown option " + std::string(a));
        } catch (const std::logic_error&) {
            fail("bad value for " + std::string(a));
        }
    }
    if (instance_path.empty()) fail("--instance is required");
    if (method != "dispatch" && method != "tabu") fail("--method must be dispatch or tabu");

    try {
        const fjs::Instance inst = fjs::load_fjs(instance_path);
        fjs::Solution start;
        std::string start_rule;
        if (rule == "best") {
            auto best = fjs::best_dispatch(inst);
            start = std::move(best.solution);
            start_rule = fjs::rule_name(best.rule);
        } else {
            start = fjs::dispatch(inst, fjs::parse_rule(rule));
            start_rule = rule;
        }

        std::ostringstream extra;
        extra << "  \"method\": \"" << method << "\",\n  \"rule\": \"" << start_rule << "\",\n";
        fjs::Solution result = start;
        if (method == "tabu") {
            const auto r = fjs::parallel_tabu_search(inst, start, params);
            result = r.best;
            extra << "  \"start_makespan\": " << r.start_makespan << ",\n"
                  << "  \"seconds\": " << r.seconds << ",\n"
                  << "  \"time_to_best\": " << r.time_to_best << ",\n"
                  << "  \"iterations\": " << r.iterations << ",\n"
                  << "  \"moves_evaluated\": " << r.moves_evaluated << ",\n"
                  << "  \"restarts\": " << r.restarts << ",\n"
                  << "  \"threads\": " << params.threads << ",\n"
                  << "  \"seed\": " << params.seed << ",\n"
                  << "  \"best_seed\": " << r.best_seed << ",\n"
                  << "  \"use_tabu\": " << (params.use_tabu ? "true" : "false") << ",\n"
                  << "  \"trace\": [";
            for (std::size_t k = 0; k < r.trace.size(); ++k)
                extra << (k ? ", " : "") << "[" << r.trace[k].seconds << ", " << r.trace[k].makespan << "]";
            extra << "],\n";
            if (!quiet)
                std::cerr << inst.name() << ": " << r.start_makespan << " -> " << r.makespan << " in " << r.time_to_best
                          << " s (" << r.iterations << " iterations, "
                          << static_cast<double>(r.moves_evaluated) / std::max(r.seconds, 1e-9) / 1e6
                          << " M moves/s)\n";
        } else if (!quiet) {
            std::cerr << inst.name() << ": " << start_rule << " -> " << fjs::decode(inst, start)->makespan << "\n";
        }

        if (out_path.empty()) {
            fjs::write_schedule_json(std::cout, inst, result, extra.str());
        } else {
            std::ofstream out(out_path);
            if (!out) fail("cannot write " + out_path);
            fjs::write_schedule_json(out, inst, result, extra.str());
        }
    } catch (const std::exception& e) {
        std::cerr << "fjs_solve: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
