"""Run the experiment of docs/plan.md section 5 and append to results/runs.csv (resumable).

python scripts/run_benchmark.py                      # everything (about 2.5 hours on 4 cores)
python scripts/run_benchmark.py --instances mk01 mk02 --configs cpsat_10s tabu_10s
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import platform
import sys
from collections.abc import Callable
from pathlib import Path

from flexible_job_shop.data import REPO_ROOT, Instance, instance_names, load_bounds, load_instance
from flexible_job_shop.solve import Run, run_cpsat, run_engine, run_hybrid

RESULTS = REPO_ROOT / "results"
FIELDS = [
    "instance",
    "family",
    "config",
    "seed",
    "makespan",
    "best_known",
    "lower_bound",
    "gap_best_known_pct",
    "cpsat_lower_bound",
    "seconds",
    "time_to_best",
    "detail",
]

CORES = 4  # both methods get the same 4 cores


def configs() -> dict[str, tuple[list[int], Callable[[Instance, int], Run]]]:
    """config name -> (seeds, runner)."""
    table: dict[str, tuple[list[int], Callable[[Instance, int], Run]]] = {}
    for rule in ["spt", "mwkr", "mopnr", "ect", "best"]:
        table[f"dispatch_{rule}"] = ([0], lambda inst, seed, rule=rule: run_engine(inst, "dispatch", rule=rule))
    table["tabu_10s"] = ([101, 102, 103], lambda i, s: run_engine(i, "tabu", seconds=10, threads=CORES, seed=s))
    table["tabu_60s"] = ([101, 102], lambda i, s: run_engine(i, "tabu", seconds=60, threads=CORES, seed=s))
    table["cpsat_10s"] = ([0], lambda i, s: run_cpsat(i, seconds=10, workers=CORES, seed=s))
    table["cpsat_60s"] = ([0], lambda i, s: run_cpsat(i, seconds=60, workers=CORES, seed=s))
    table["hybrid_60s"] = ([101], lambda i, s: run_hybrid(i, seconds=60, tabu_seconds=5, threads=CORES, seed=s))
    # Ablation, single thread: is the tabu memory doing anything?
    table["tabu_10s_1t"] = ([101], lambda i, s: run_engine(i, "tabu", seconds=10, threads=1, seed=s))
    table["notabu_10s_1t"] = (
        [101],
        lambda i, s: run_engine(i, "tabu", seconds=10, threads=1, seed=s, no_tabu=True),
    )
    return table


def done_keys(path: Path) -> set[tuple[str, str, int]]:
    if not path.exists():
        return set()
    with path.open() as f:
        return {(r["instance"], r["config"], int(r["seed"])) for r in csv.DictReader(f)}


def machine_info() -> dict:
    cpu = platform.processor() or ""
    try:
        for line in Path("/proc/cpuinfo").read_text().splitlines():
            if line.startswith("model name"):
                cpu = line.split(":", 1)[1].strip()
                break
    except OSError:
        pass
    return {
        "cpu": cpu,
        "logical_cores": os.cpu_count(),
        "python": sys.version.split()[0],
        "os": platform.platform(),
    }


def main() -> None:
    table = configs()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--instances", nargs="*", default=instance_names())
    parser.add_argument("--configs", nargs="*", default=list(table), choices=list(table))
    parser.add_argument("--out", type=Path, default=RESULTS / "runs.csv")
    args = parser.parse_args()

    args.out.parent.mkdir(parents=True, exist_ok=True)
    (args.out.parent / "machine.json").write_text(json.dumps(machine_info(), indent=2) + "\n")
    bounds = load_bounds()
    done = done_keys(args.out)
    new_file = not args.out.exists()
    with args.out.open("a", newline="") as f, (args.out.parent / "traces.jsonl").open("a") as traces:
        writer = csv.DictWriter(f, fieldnames=FIELDS)
        if new_file:
            writer.writeheader()
        for name in args.instances:
            inst = load_instance(name)
            b = bounds[name]
            for config in args.configs:
                seeds, runner = table[config]
                for seed in seeds:
                    if (name, config, seed) in done:
                        continue
                    run = runner(inst, seed)
                    writer.writerow(
                        {
                            "instance": name,
                            "family": b.family,
                            "config": config,
                            "seed": seed,
                            "makespan": run.makespan,
                            "best_known": b.best_known,
                            "lower_bound": b.lower_bound,
                            "gap_best_known_pct": round(100 * (run.makespan - b.best_known) / b.best_known, 3),
                            "cpsat_lower_bound": "" if run.lower_bound is None else run.lower_bound,
                            "seconds": round(run.seconds, 3),
                            "time_to_best": round(run.time_to_best, 3),
                            "detail": json.dumps(run.detail, sort_keys=True),
                        }
                    )
                    f.flush()
                    if run.trace:
                        record = {"instance": name, "config": config, "seed": seed, "trace": run.trace}
                        traces.write(json.dumps(record) + "\n")
                        traces.flush()
                    print(f"{name:7s} {config:14s} seed {seed:3d}: {run.makespan} (best known {b.best_known})")


if __name__ == "__main__":
    main()
