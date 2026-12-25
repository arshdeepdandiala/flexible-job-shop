"""CP-SAT model of the flexible job shop (docs/plan.md section 3, "CP-SAT version").

Names match the formulation: x[o, m] assignment, S[o] start, C[o] completion, C_max makespan.
"""

from __future__ import annotations

import time
from dataclasses import dataclass, field

from ortools.sat.python import cp_model

from flexible_job_shop.data import Instance
from flexible_job_shop.schedule import Schedule, ScheduledOperation


@dataclass
class CpSatResult:
    schedule: Schedule | None
    makespan: int | None
    lower_bound: int
    status: str  # OPTIMAL, FEASIBLE, INFEASIBLE, UNKNOWN
    seconds: float
    time_to_best: float
    trace: list[tuple[float, int]] = field(default_factory=list)


class _Trace(cp_model.CpSolverSolutionCallback):
    """Records (wall time, makespan) at each improving solution."""

    def __init__(self, C_max: cp_model.IntVar, t0: float):
        super().__init__()
        self._C_max = C_max
        self._t0 = t0
        self.points: list[tuple[float, int]] = []

    def on_solution_callback(self) -> None:
        self.points.append((time.perf_counter() - self._t0, int(self.Value(self._C_max))))


def build_model(instance: Instance, horizon: int | None = None, hint: Schedule | None = None):
    """Return (model, x, S, C, C_max). `horizon` caps every time variable; use a known makespan."""
    if horizon is None:
        horizon = sum(max(op.p.values()) for op in instance.operations)
    model = cp_model.CpModel()
    x: dict[tuple[int, int], cp_model.IntVar] = {}
    S: dict[int, cp_model.IntVar] = {}
    C: dict[int, cp_model.IntVar] = {}
    intervals_on: list[list[cp_model.IntervalVar]] = [[] for _ in range(instance.n_machines)]

    for op in instance.operations:
        o = op.id
        S[o] = model.new_int_var(0, horizon, f"S[{o}]")
        C[o] = model.new_int_var(0, horizon, f"C[{o}]")
        if len(op.p) == 1:
            ((m, p),) = op.p.items()
            x[o, m] = model.new_constant(1)
            model.add(C[o] == S[o] + p)
            intervals_on[m].append(model.new_fixed_size_interval_var(S[o], p, f"I[{o},{m}]"))
            continue
        for m, p in op.p.items():
            x[o, m] = model.new_bool_var(f"x[{o},{m}]")
            # Present only if o runs on m. Same start as o, so it has to fit the machine's timeline there.
            intervals_on[m].append(model.new_optional_fixed_size_interval_var(S[o], p, x[o, m], f"I[{o},{m}]"))
        model.add_exactly_one(x[o, m] for m in op.p)
        model.add(C[o] == S[o] + sum(p * x[o, m] for m, p in op.p.items()))

    for m in range(instance.n_machines):
        model.add_no_overlap(intervals_on[m])  # one operation at a time
    for ops in instance.jobs:
        for a, b in zip(ops, ops[1:], strict=False):
            model.add(S[b] >= C[a])  # route order

    C_max = model.new_int_var(0, horizon, "C_max")
    model.add_max_equality(C_max, [C[ops[-1]] for ops in instance.jobs])
    model.minimize(C_max)

    if hint is not None:
        for s in hint.operations:
            model.add_hint(S[s.op], s.start)
            model.add_hint(C[s.op], s.end)
            for m in instance.operations[s.op].p:
                if len(instance.operations[s.op].p) > 1:
                    model.add_hint(x[s.op, m], int(m == s.machine))
        model.add_hint(C_max, hint.makespan)
    return model, x, S, C, C_max


def solve_cpsat(
    instance: Instance,
    seconds: float,
    workers: int = 4,
    seed: int = 0,
    horizon: int | None = None,
    hint: Schedule | None = None,
) -> CpSatResult:
    """Solve with CP-SAT. Returns the best schedule found (or None) and CP-SAT's proven lower bound."""
    model, x, S, C, C_max = build_model(instance, horizon=horizon, hint=hint)
    solver = cp_model.CpSolver()
    solver.parameters.max_time_in_seconds = seconds
    solver.parameters.num_workers = workers
    solver.parameters.random_seed = seed
    t0 = time.perf_counter()
    trace = _Trace(C_max, t0)
    status = solver.solve(model, trace)
    seconds_used = time.perf_counter() - t0
    status_name = solver.status_name(status)

    if status not in (cp_model.OPTIMAL, cp_model.FEASIBLE):
        return CpSatResult(None, None, int(solver.best_objective_bound), status_name, seconds_used, 0.0, [])

    ops = []
    for op in instance.operations:
        machine = next(m for m in op.p if solver.value(x[op.id, m]) == 1)
        ops.append(
            ScheduledOperation(op=op.id, machine=machine, start=solver.value(S[op.id]), end=solver.value(C[op.id]))
        )
    makespan = int(solver.value(C_max))
    # C_max is a max-equality, so it equals the latest completion; Schedule.makespan must match it.
    schedule = Schedule(operations=tuple(ops), makespan=makespan)
    time_to_best = next((t for t, c in trace.points if c == makespan), seconds_used)
    return CpSatResult(
        schedule=schedule,
        makespan=makespan,
        lower_bound=int(solver.best_objective_bound),
        status=status_name,
        seconds=seconds_used,
        time_to_best=time_to_best,
        trace=trace.points,
    )
