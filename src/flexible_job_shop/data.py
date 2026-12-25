"""Read FJSPLIB instances and the bounds table.

Notation follows docs/plan.md section 3: jobs J, operations O, eligible machines M_o, times p_om.
"""

from __future__ import annotations

import csv
from dataclasses import dataclass
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
DATA_DIR = REPO_ROOT / "data"
INSTANCE_DIR = DATA_DIR / "instances"


@dataclass(frozen=True)
class Operation:
    """One operation: the i-th step of job `job`, with p_om for each eligible machine m."""

    id: int
    job: int
    index: int
    p: dict[int, int]  # machine -> processing time (machines numbered from 0)


@dataclass(frozen=True)
class Instance:
    name: str
    n_machines: int
    jobs: tuple[tuple[int, ...], ...]  # operation ids of each job, in route order
    operations: tuple[Operation, ...]

    @property
    def n_jobs(self) -> int:
        return len(self.jobs)

    @property
    def n_operations(self) -> int:
        return len(self.operations)

    def flexibility(self) -> float:
        """Average number of eligible machines per operation."""
        return sum(len(op.p) for op in self.operations) / self.n_operations

    def trivial_lower_bound(self) -> int:
        """max(longest job with fastest machines, total min work / machines). Cheap sanity bound."""
        job_lb = max(sum(min(self.operations[o].p.values()) for o in ops) for ops in self.jobs)
        work = sum(min(op.p.values()) for op in self.operations)
        return max(job_lb, -(-work // self.n_machines))


def parse_fjs(text: str, name: str = "instance") -> Instance:
    """Parse the FJSPLIB text format (see data/SOURCES.md). The header's third number is ignored."""
    tokens = [int(float(t)) for t in text.split()]
    if len(tokens) < 3:
        raise ValueError(f"{name}: header too short")
    n_jobs, n_machines = tokens[0], tokens[1]
    pos = 3
    jobs: list[tuple[int, ...]] = []
    operations: list[Operation] = []

    def take() -> int:
        nonlocal pos
        if pos >= len(tokens):
            raise ValueError(f"{name}: file ends early")
        value = tokens[pos]
        pos += 1
        return value

    for j in range(n_jobs):
        ids = []
        for i in range(take()):
            p: dict[int, int] = {}
            for _ in range(take()):
                machine, duration = take() - 1, take()
                if not 0 <= machine < n_machines:
                    raise ValueError(f"{name}: job {j} op {i} uses machine {machine + 1} of {n_machines}")
                if duration <= 0:
                    raise ValueError(f"{name}: job {j} op {i} has duration {duration}")
                # A repeated machine keeps the faster time.
                p[machine] = min(duration, p.get(machine, duration))
            if not p:
                raise ValueError(f"{name}: job {j} op {i} has no eligible machine")
            op_id = len(operations)
            operations.append(Operation(id=op_id, job=j, index=i, p=p))
            ids.append(op_id)
        jobs.append(tuple(ids))
    if pos != len(tokens):
        raise ValueError(f"{name}: {len(tokens) - pos} unread numbers at the end")
    return Instance(name=name, n_machines=n_machines, jobs=tuple(jobs), operations=tuple(operations))


def instance_path(name: str) -> Path:
    return INSTANCE_DIR / f"{name}.fjs"


def load_instance(name_or_path: str | Path) -> Instance:
    """Load by benchmark name (`mk01`, `dpp05a`) or by file path."""
    path = Path(name_or_path)
    if not path.suffix:
        path = instance_path(str(name_or_path))
    return parse_fjs(path.read_text(), name=path.stem)


def instance_names() -> list[str]:
    """All benchmark names, Brandimarte first, in the order of data/bounds.csv."""
    return list(load_bounds())


@dataclass(frozen=True)
class Bounds:
    family: str
    lower_bound: int
    best_known: int
    status: str


def load_bounds(path: Path | None = None) -> dict[str, Bounds]:
    path = path or DATA_DIR / "bounds.csv"
    with path.open() as f:
        return {
            row["instance"]: Bounds(
                family=row["family"],
                lower_bound=int(row["lower_bound"]),
                best_known=int(row["best_known"]),
                status=row["status"],
            )
            for row in csv.DictReader(f)
        }
