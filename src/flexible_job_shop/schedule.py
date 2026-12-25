"""A schedule and the one checker every method's output goes through (docs/plan.md section 4.4)."""

from __future__ import annotations

import json
from dataclasses import dataclass
from pathlib import Path

from flexible_job_shop.data import Instance


class ScheduleError(ValueError):
    """The schedule breaks a constraint of the model."""


@dataclass(frozen=True)
class ScheduledOperation:
    op: int
    machine: int
    start: int
    end: int


@dataclass(frozen=True)
class Schedule:
    operations: tuple[ScheduledOperation, ...]
    makespan: int

    @classmethod
    def from_json(cls, data: dict) -> Schedule:
        ops = tuple(
            ScheduledOperation(op=o["op"], machine=o["machine"], start=o["start"], end=o["end"])
            for o in data["schedule"]
        )
        return cls(operations=ops, makespan=int(data["makespan"]))

    @classmethod
    def read(cls, path: Path) -> Schedule:
        return cls.from_json(json.loads(Path(path).read_text()))

    def machine_sequences(self, n_machines: int) -> list[list[int]]:
        """Operation ids on each machine, in start order."""
        seqs: list[list[ScheduledOperation]] = [[] for _ in range(n_machines)]
        for s in self.operations:
            seqs[s.machine].append(s)
        return [[s.op for s in sorted(seq, key=lambda s: (s.start, s.end))] for seq in seqs]


def check(instance: Instance, schedule: Schedule) -> int:
    """Raise ScheduleError if `schedule` is infeasible or misreports its makespan; return the makespan."""
    by_op: dict[int, ScheduledOperation] = {}
    for s in schedule.operations:
        if s.op in by_op:
            raise ScheduleError(f"operation {s.op} scheduled twice")
        if not 0 <= s.op < instance.n_operations:
            raise ScheduleError(f"unknown operation {s.op}")
        by_op[s.op] = s
    if len(by_op) != instance.n_operations:
        missing = sorted(set(range(instance.n_operations)) - by_op.keys())
        raise ScheduleError(f"{len(missing)} operations not scheduled, e.g. {missing[:5]}")

    for op in instance.operations:
        s = by_op[op.id]
        if s.machine not in op.p:
            raise ScheduleError(f"operation {op.id} on machine {s.machine}, eligible {sorted(op.p)}")
        if s.start < 0:
            raise ScheduleError(f"operation {op.id} starts at {s.start}")
        if s.end - s.start != op.p[s.machine]:
            raise ScheduleError(
                f"operation {op.id} lasts {s.end - s.start} on machine {s.machine}, should be {op.p[s.machine]}"
            )

    for j, ops in enumerate(instance.jobs):
        for a, b in zip(ops, ops[1:], strict=False):
            if by_op[b].start < by_op[a].end:
                raise ScheduleError(f"job {j}: operation {b} starts before {a} ends")

    for m, seq in enumerate(schedule.machine_sequences(instance.n_machines)):
        for a, b in zip(seq, seq[1:], strict=False):
            if by_op[b].start < by_op[a].end:
                raise ScheduleError(f"machine {m}: operations {a} and {b} overlap")

    makespan = max(s.end for s in schedule.operations)
    if makespan != schedule.makespan:
        raise ScheduleError(f"reported makespan {schedule.makespan}, real {makespan}")
    return makespan


def schedule_to_json(instance: Instance, schedule: Schedule) -> dict:
    return {
        "instance": instance.name,
        "makespan": schedule.makespan,
        "schedule": [
            {
                "op": s.op,
                "job": instance.operations[s.op].job,
                "index": instance.operations[s.op].index,
                "machine": s.machine,
                "start": s.start,
                "end": s.end,
            }
            for s in sorted(schedule.operations, key=lambda s: s.op)
        ],
    }
