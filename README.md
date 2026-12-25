# Flexible job-shop scheduling: C++20 tabu search vs CP-SAT

[![CI](https://github.com/arshdeepdandiala/flexible-job-shop/actions/workflows/ci.yml/badge.svg)](https://github.com/arshdeepdandiala/flexible-job-shop/actions/workflows/ci.yml)

A hand-written C++20 tabu search and Google OR-Tools CP-SAT, run against each other on 28 public benchmark
instances under the same time limit and the same 4 CPU cores. A dispatching-rule scheduler is the baseline, and one
Python checker validates every schedule before it counts.

## 1. Business problem

A contract machine shop has 10–20 open orders and 5–15 machines. Each order follows a fixed route of operations,
and most operations can run on several machines, each at its own speed. The planner decides **which machine runs each
operation and in what order each machine works through its queue**, so that the last order ships as early as
possible (minimum makespan). This is the finite-capacity scheduling step an APS runs after MRP has released the
orders.

**Result.** On the same 4 cores and 60 s, the C++ tabu search cuts the makespan of the best dispatching rule by
**16%** and lands **0.6%** (Brandimarte) and **1.5%** (Dauzère-Pérès & Paulli) above the best schedules ever
published, against 1.8% and 3.3% for CP-SAT. CP-SAT still wins on 5 of the 28 instances, mostly the least flexible
ones, and it is the only method that can *prove* a schedule optimal (7 instances).

## 2. Mathematical formulation

**Sets and parameters.** Jobs $J$, each an ordered route of operations $O_j = (o_{j,1}, \dots, o_{j,n_j})$, all
operations $O$. Machines $M$; $M_o \subseteq M$ are the machines able to run $o$, with processing time $p_{om}$.

**Variables.** $x_{om} \in \{0,1\}$: operation $o$ runs on machine $m$. $S_o \ge 0$: start time.
$C_o = S_o + \sum_{m \in M_o} p_{om} x_{om}$: completion. $C_{\max}$: makespan.

$$
\begin{aligned}
\min\quad & C_{\max} \\
\text{s.t.}\quad & \textstyle\sum_{m \in M_o} x_{om} = 1 && \forall o \in O && \text{one machine each}\\
& S_{o_{j,i+1}} \ge C_{o_{j,i}} && \forall j,\ i < n_j && \text{route order}\\
& x_{om} = x_{o'm} = 1 \Rightarrow S_{o'} \ge C_o \ \lor\ S_o \ge C_{o'} && \forall m,\ o \ne o' && \text{one operation at a time}\\
& C_{\max} \ge C_{o_{j,n_j}} && \forall j
\end{aligned}
$$

CP-SAT states the disjunction directly: an optional interval per (operation, eligible machine), present iff
$x_{om} = 1$, and one `NoOverlap` per machine ([`model.py`](src/flexible_job_shop/model.py)). The tabu search works
on the **disjunctive graph** of a solution: heads $r_o$ (earliest start), tails $q_o$ (longest path after $o$), and
$C_{\max} = \max_o (r_o + p_o)$. Only critical operations ($r_o + p_o + q_o = C_{\max}$) can shorten the makespan.

## 3. Approach

| Method | What it is | Why |
| --- | --- | --- |
| **Dispatching rules** (baseline) | Forward list scheduling with SPT, MWKR, MOPNR or ECT; each operation to the machine where it finishes first. Best of the four rules reported | What a shop floor or a basic APS does; also the tabu start |
| **Tabu search** (C++20) | Mastrolilli–Gambardella insertion moves of critical operations, costed **exactly in O(1)** after one O(n) pass per operation; operation-based tabu memory with tenure scaled by the critical path; restarts with random moves; 4 independent `std::jthread` runs | The neighbourhood behind the best FJSP metaheuristics; exact costing means no wasted moves |
| **CP-SAT** (OR-Tools) | Model above, 4 workers, dispatching makespan as the horizon | A strong general solver that also proves lower bounds |
| **Hybrid** | 5 s tabu, then 55 s CP-SAT warm-started from the tabu schedule | "Metaheuristic first, exact solver second", common in industry |

The full design reasoning, including what was tried and dropped, is in [docs/plan.md](docs/plan.md).

**Data.** Brandimarte mk01–mk10 (55–240 operations, 9 of 10 proven optimal) and Dauzère-Pérès & Paulli
dpp01a–dpp18a (196–387 operations, 11 of 18 still open), with lower bounds and best-known makespans from the
ScheduleOpt FJSPLib table. Sources and licence: [data/SOURCES.md](data/SOURCES.md).

## 4. Results

Every schedule passed the independent checker ([`schedule.py`](src/flexible_job_shop/schedule.py)). Gap = makespan
above the best known; tabu numbers are means over seeds. Full table and discussion: [docs/results.md](docs/results.md).

| | Brandimarte (10) | Dauzère-Pérès & Paulli (18) |
| --- | --- | --- |
| Best dispatching rule (baseline) | 20.3% | 22.7% |
| **Tabu search, 10 s** | **1.24%** | **1.93%** |
| CP-SAT, 10 s | 3.31% | 4.42% |
| **Tabu search, 60 s** | **0.61%** | **1.52%** |
| CP-SAT, 60 s | 1.76% | 3.32% |
| 5 s tabu, then CP-SAT (60 s total) | 0.69% | 1.93% |
| Tabu better / tied / worse than CP-SAT at 60 s | 2 / 8 / 0 | 13 / 0 / 5 |
| Proven optimal by CP-SAT in 60 s | 5 | 2 |

![Gap to best known per instance at 60 s](results/gap_60s.png)

**Where CP-SAT wins, honestly.** dpp01a and dpp04a (CP-SAT proves the optimum; tabu is 0.3–0.5% above), dpp07a
(2301 vs 2356) and, by under 0.3%, dpp09a and dpp15a. The first three have about 1.1–1.2 machines per operation, so
they are close to a classical job shop. There, CP-SAT's `NoOverlap` propagation is very strong, and a single-insertion
neighbourhood is weaker than the swap moves of the best job-shop tabu searches. CP-SAT also ties on 8 of the 10
Brandimarte instances and proves 5 of them optimal.

**Where the tabu search wins.** Large and flexible instances: after 1 s it is within 3% of the best known on 18 of 28
instances, and CP-SAT's model grows with every (operation, machine) pair. On dpp12a CP-SAT ends 21.6% above the best
known, against 2.4% for tabu. On the instances that are still open, CP-SAT's lower bound after 60 s is very weak
(about 1,300 vs ~2,000–2,200), so it cannot tell how good its own schedules are.

**Business impact.** In a shop that runs to a weekly plan, a 16% shorter makespan than the dispatching rule is
about 6 hours of a 40-hour week freed for more orders, with the same machines. Tabu gets there in seconds, which makes
it usable for rescheduling during the day.

![Convergence on mk10 and dpp13a](results/convergence.png)

## 5. Sensitivity

- **Time budget.** Going from 10 s to 60 s halves the tabu gap on Brandimarte (1.24% → 0.61%) and trims it on
  Dauzère-Pérès (1.93% → 1.52%). CP-SAT gains more from extra time (4.42% → 3.32%) but stays behind.
- **Machine flexibility.** CP-SAT's relative strength grows as flexibility falls: it wins 3 of the 6
  Dauzère-Pérès instances with about 1.1–1.35 machines per operation, and none of the 6 with 2.4–3.0.
- **Tabu memory (ablation, 1 thread, 10 s).** Turning the memory off (best-move descent with restarts) raises the gap
  from 2.31% to 7.34% on Dauzère-Pérès and loses on all 18 instances. The memory is doing the work.
- **Cores.** 4 independent threads vs 1 thread at 10 s: 1.24% vs 1.46% (Brandimarte), 1.93% vs 2.31%
  (Dauzère-Pérès). Real but modest, because the threads share nothing.
- **Warm start.** Handing a 5 s tabu schedule to CP-SAT rescues CP-SAT where it was lost (dpp12a: 2412 → 2035) but is
  worse than 60 s of tabu on 16 of 18 Dauzère-Pérès instances. More tabu time beats the hand-over at these sizes.

## 6. Limitations and next steps

- **Makespan only.** Real shops schedule against due dates (tardiness), with sequence-dependent setups, machine
  calendars and breakdowns. The disjunctive-graph engine extends to these, but each is real work.
- **No lower bound from the tabu search.** It can't say how far from optimal it is. Next: run CP-SAT on the tabu
  schedule for low-flexibility instances, where its bound is strong, to prove or improve it.
- **Neighbourhood.** Add the swap moves on critical blocks (Nowicki–Smutnicki N5/N7) for same-machine sequencing.
  That is where CP-SAT wins today.
- **Parallelism.** Threads share nothing. A shared elite pool (path relinking between threads) is the standard next
  step.
- **Benchmark scope.** 2–3 seeds, one cloud machine, CP-SAT on default settings. Not tested on the Hurink sets.
- **Connection to planning.** This schedules one week of released orders. In the portfolio it sits under the
  lot-sizing planner ([capacitated-lot-sizing](https://github.com/arshdeepdandiala/capacitated-lot-sizing)), which
  decides the weekly quantities.

## 7. How to run

macOS: `brew install cmake ninja`. Ubuntu: `sudo apt install cmake ninja-build g++`. Python 3.11+.

```bash
cd cpp && cmake --preset release && cmake --build --preset release && ctest --preset release && cd ..
./cpp/build/fjs_solve --instance data/instances/mk10.fjs --seconds 10 --threads 4 --out mk10.json
pip install -e ".[dev]" && pytest
python scripts/run_benchmark.py --instances mk01 mk10 --configs dispatch_best tabu_10s cpsat_10s
python -m flexible_job_shop.analysis
```

`cmake --preset dev` builds with AddressSanitizer and UndefinedBehaviorSanitizer (use `CXX=g++` on Linux if your
clang has no sanitizer runtime). `cmake --preset bench && cmake --build --preset bench && ./cpp/build-bench/fjs_bench`
runs the Google Benchmark micro-benchmarks.

## Repo layout

```
data/instances/        28 FJSPLIB benchmark files; data/bounds.csv has the dated bounds
cpp/                   C++20 engine: dispatch.cpp, state.cpp (graph + exact moves), tabu.cpp, apps/fjs_solve.cpp
src/flexible_job_shop/ data.py, schedule.py (checker), model.py (CP-SAT), solve.py (runners), analysis.py
scripts/               run_benchmark.py
results/               runs.csv (every run), summary.csv, tables.md, charts
docs/                  plan.md (design and reasoning), results.md (full results)
```
