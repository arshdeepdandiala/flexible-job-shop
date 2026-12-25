# Data sources

All instances are public academic benchmarks. No company data is used.

## Instances (`data/instances/*.fjs`)

| Files | Set | Original paper | Size |
| --- | --- | --- | --- |
| `mk01`–`mk10` | Brandimarte | P. Brandimarte (1993), *Routing and scheduling in a flexible job shop by tabu search*, Annals of Operations Research 41, 157–183 | 10–20 jobs, 4–15 machines, 55–240 operations |
| `dpp01a`–`dpp18a` | Dauzère-Pérès & Paulli | S. Dauzère-Pérès, J. Paulli (1997), *An integrated approach for modeling and solving the general multiprocessor job-shop scheduling problem using tabu search*, Annals of Operations Research 70, 281–306 | 10–20 jobs, 5–10 machines, 196–387 operations |

The files were copied unchanged (only renamed) from
[Lei-Kun/FJSP-benchmarks](https://github.com/Lei-Kun/FJSP-benchmarks) (MIT licence), commit
`af6ebe7c08b6b4872dac5dd51b62c81ce1a365f9`, folders `1_Brandimarte` and `3_DPpaulli`.

Format (FJSPLIB): the first line is `jobs machines avg_machines_per_op` (the third number is wrong in the
Dauzère-Pérès files and is ignored by both parsers). Then one line per job: the number of operations, and for each
operation the number of eligible machines followed by `machine duration` pairs. Machines are numbered from 1 in the
file and from 0 in the code.

## Bounds (`data/bounds.csv`)

Lower bounds and best-known makespans from the ScheduleOpt FJSPLib table,
<https://scheduleopt.github.io/benchmarks/fjsplib>, retrieved 2026-12-25. `status = optimal` means the lower bound
equals the best known makespan, so that makespan is proven optimal. Bounds on open instances keep improving; the
table is the source of truth, and this file is a dated snapshot of it.

Gaps in this repo are reported two ways:

- **gap to best known** = (makespan − best known) / best known, how far from the best schedule anyone has found;
- **gap to lower bound** = (makespan − lower bound) / lower bound, an upper bound on how far from optimal we are.
