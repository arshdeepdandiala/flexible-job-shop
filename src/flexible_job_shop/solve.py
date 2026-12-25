"""Run every method the same way and return checked results (docs/plan.md section 5).

Each runner returns a `Run`: the makespan is recomputed by `schedule.check`, never taken on trust.
"""

from __future__ import annotations

import json
import os
import subprocess
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

from flexible_job_shop.data import REPO_ROOT, Instance, instance_path
from flexible_job_shop.model import solve_cpsat
from flexible_job_shop.schedule import Schedule, check

DEFAULT_ENGINE = REPO_ROOT / "cpp" / "build" / "fjs_solve"


def engine_path() -> Path:
    """The C++ binary: $FJS_SOLVE if set, else cpp/build/fjs_solve (cmake --preset release)."""
    path = Path(os.environ.get("FJS_SOLVE", DEFAULT_ENGINE))
    if not path.exists():
        raise FileNotFoundError(
            f"{path} not found. Build it: cd cpp && cmake --preset release && cmake --build --preset release"
        )
    return path


@dataclass
class Run:
    instance: str
    method: str  # dispatch, tabu, cpsat, hybrid
    makespan: int
    seconds: float
    time_to_best: float
    lower_bound: int | None = None  # proven by CP-SAT; None for heuristics
    detail: dict = field(default_factory=dict)
    trace: list[tuple[float, int]] = field(default_factory=list)
    schedule: Schedule | None = None


def run_engine(instance: Instance, method: str = "tabu", **options) -> Run:
    """Run cpp fjs_solve. Options map to flags: seconds=10 -> --seconds 10, no_tabu=True -> --no-tabu."""
    args = [str(engine_path()), "--instance", str(instance_path(instance.name)), "--method", method, "--quiet"]
    for key, value in options.items():
        flag = "--" + key.replace("_", "-")
        if value is True:
            args.append(flag)
        elif value is not False and value is not None:
            args += [flag, *map(str, value if isinstance(value, (list, tuple)) else [value])]
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "out.json"
        subprocess.run([*args, "--out", str(out)], check=True)
        data = json.loads(out.read_text())
    schedule = Schedule.from_json(data)
    makespan = check(instance, schedule)
    detail = {k: v for k, v in data.items() if k not in ("schedule", "trace", "instance", "makespan")}
    return Run(
        instance=instance.name,
        method=method,
        makespan=makespan,
        seconds=float(data.get("seconds", 0.0)),
        time_to_best=float(data.get("time_to_best", 0.0)),
        detail=detail,
        trace=[(float(t), int(c)) for t, c in data.get("trace", [])],
        schedule=schedule,
    )


def run_cpsat(instance: Instance, seconds: float, workers: int = 4, seed: int = 0, **kwargs) -> Run:
    res = solve_cpsat(instance, seconds=seconds, workers=workers, seed=seed, **kwargs)
    if res.schedule is None:
        raise RuntimeError(f"CP-SAT found no schedule for {instance.name} in {seconds} s ({res.status})")
    makespan = check(instance, res.schedule)
    return Run(
        instance=instance.name,
        method="cpsat",
        makespan=makespan,
        seconds=res.seconds,
        time_to_best=res.time_to_best,
        lower_bound=res.lower_bound,
        detail={"status": res.status, "workers": workers, "seed": seed},
        trace=res.trace,
        schedule=res.schedule,
    )


def run_hybrid(instance: Instance, seconds: float, tabu_seconds: float, threads: int = 4, seed: int = 1) -> Run:
    """Tabu search first, then CP-SAT warm-started from its schedule with its makespan as the horizon."""
    tabu = run_engine(instance, "tabu", seconds=tabu_seconds, threads=threads, seed=seed)
    cp = run_cpsat(
        instance,
        seconds=seconds - tabu.seconds,
        workers=threads,
        horizon=tabu.makespan,
        hint=tabu.schedule,
    )
    best = cp if cp.makespan <= tabu.makespan else tabu
    offset = tabu.seconds
    trace = tabu.trace + [(offset + t, c) for t, c in cp.trace if c < tabu.makespan]
    return Run(
        instance=instance.name,
        method="hybrid",
        makespan=best.makespan,
        seconds=tabu.seconds + cp.seconds,
        time_to_best=tabu.time_to_best if best is tabu else offset + cp.time_to_best,
        lower_bound=cp.lower_bound,
        detail={"tabu_makespan": tabu.makespan, "cpsat_status": cp.detail["status"]},
        trace=trace,
        schedule=best.schedule,
    )
