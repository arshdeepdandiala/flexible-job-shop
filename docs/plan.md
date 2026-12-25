# Plan: flexible job-shop scheduling, C++ tabu search vs CP-SAT

Status: built. This is the design written before the code, kept so the reasoning reads in order. Section 9 lists where
the build departed from it. Results are in [results.md](results.md).

## 1. The business problem

A contract machine shop has 20 open orders and 10 CNC machines. Each order is a fixed route of operations (turn,
mill, drill, deburr…). Most operations can run on several machines, and each machine runs them at its own speed: the
new 5-axis mill is fast at everything, the old 3-axis is slow but free. The planner has to decide **which machine runs
each operation and in what order each machine works through its queue**, so that the last order ships as early as
possible.

This is the flexible job-shop scheduling problem (FJSP). It is two decisions at once, routing (assignment) and
sequencing, and the plain job shop alone is already NP-hard. In ERP terms it is finite-capacity scheduling: what an
APS module does after MRP has released the orders, where MRP assumes infinite capacity and fixed routings.

Why it is in this portfolio:

- It is the scheduling layer under the production planner (core repo 4, `capacitated-lot-sizing`). The lot-sizing
  MIP decides *how much per week*; the FJSP decides *who runs what, when* inside the week.
- It is the classic case where a purpose-built metaheuristic and a general CP solver both work well, so it is an
  honest test of when hand-written C++ is worth it.

## 2. Data

Public benchmarks only (see [`data/SOURCES.md`](../data/SOURCES.md)):

| Set | Instances | Operations | Machines per operation | Why |
| --- | --- | --- | --- | --- |
| Brandimarte (1993) | mk01–mk10 | 55–240 | 1.4–4.1 | The standard set. 9 of 10 are solved to optimality, so the gap to optimal is exact |
| Dauzère-Pérès & Paulli (1997) | dpp01a–dpp18a | 196–387 | 1.1–5.0 | Larger, long processing times; 11 of 18 are still open. This is where solvers struggle |

The two sets are chosen together on purpose: one where an exact solver should shine, one where it should struggle.

## 3. Mathematical formulation

**Sets and parameters**

- $J$: jobs (orders); $O_j = (o_{j,1}, \dots, o_{j,n_j})$: the ordered operations of job $j$; $O = \bigcup_j O_j$.
- $M$: machines; $M_o \subseteq M$: machines able to run operation $o$.
- $p_{om}$: processing time of $o$ on $m \in M_o$.

**Variables**

- $x_{om} \in \{0,1\}$: operation $o$ runs on machine $m$.
- $S_o \ge 0$: start time of $o$; $C_o = S_o + \sum_{m \in M_o} p_{om} x_{om}$ its completion.
- $C_{\max}$: makespan.

**Model**

$$
\begin{aligned}
\min\quad & C_{\max} \\
\text{s.t.}\quad & \textstyle\sum_{m \in M_o} x_{om} = 1 && \forall o \in O \quad\text{(one machine each)}\\
& S_{o_{j,i+1}} \ge C_{o_{j,i}} && \forall j,\ i < n_j \quad\text{(route order)}\\
& x_{om} = x_{o'm} = 1 \Rightarrow S_{o'} \ge C_o \ \lor\ S_o \ge C_{o'} && \forall m,\ o \ne o' \quad\text{(one at a time)}\\
& C_{\max} \ge C_{o_{j,n_j}} && \forall j
\end{aligned}
$$

A MIP writes the disjunction with an order binary $y_{oo'm}$ and big-M constraints. That LP relaxation is famously
weak (it ignores the disjunctions until branching), which is why nobody solves FJSP with a MIP solver at this size.

**CP-SAT version** (`src/flexible_job_shop/model.py`): one interval $[S_o, C_o)$ per operation, plus one *optional*
interval per eligible machine, present iff $x_{om} = 1$, constrained to the same start and end. Then one
`AddNoOverlap` per machine over its optional intervals, `AddExactlyOne` over the presences, and precedences on the
job route. NoOverlap is propagated with edge-finding and energetic reasoning, so CP-SAT gets strong lower bounds a big-M
MIP never sees. Variable names in the code match the symbols above (`x[o, m]`, `S[o]`, `C[o]`, `C_max`).

**Disjunctive-graph view** (what the tabu search works on). Fix an assignment and a sequence on every machine. Make
one node per operation weighted by its processing time, with an arc from each operation to its job successor and to
its machine successor. If the graph is acyclic, the earliest start of each operation is its **head** $r_o$ (longest
path from the source), its **tail** $q_o$ is the longest path from the end of $o$ to the sink, and
$C_{\max} = \max_o (r_o + p_o)$. An operation is **critical** if $r_o + p_o + q_o = C_{\max}$. Any move that does not
touch a critical operation cannot shorten the makespan, so the search only moves critical operations.

## 4. Methods

### 4.1 Baseline: dispatching rules (`cpp/src/dispatch.cpp`)

What a shop floor or a simple APS does: build the schedule forward in time. At each step, look at the next
unscheduled operation of every job and pick one by a priority rule; put it on the eligible machine where it would
finish earliest. Rules:

| Rule | Picks the operation with | Intuition |
| --- | --- | --- |
| SPT | shortest processing time | clear quick work |
| MWKR | most work remaining in its job | start long jobs early (usually best for makespan) |
| MOPNR | most operations remaining | same idea, counts steps |
| ECT | earliest completion over all (operation, machine) pairs | greedy on the clock |

The reported **baseline** is the best of the four rules on each instance, which is generous to the baseline. It
also seeds the tabu search.

### 4.2 Tabu search (`cpp/`)

The neighbourhood is the one of Mastrolilli & Gambardella (2000), "Effective neighbourhood functions for the flexible
job shop problem", which is still the core of the best FJSP metaheuristics:

1. Take a **critical operation** $v$.
2. **Remove** it from its machine and recompute heads $r^-$ and tails $q^-$ in the graph without $v$ (one $O(|O|)$
   pass), and the makespan $C^-_{\max}$ of that graph.
3. For every eligible machine $k$ (its own included), **insert** $v$ in a position of $k$'s sequence. Only some
   positions keep the graph acyclic. With $R = \{x : r^-_x + p_x > r^-_v\}$ and $L = \{x : q^-_x + p_x > q^-_v\}$, the
   insertion is feasible if $v$ goes after every operation in $L \setminus R$ and before every operation in
   $R \setminus L$ (M&G, Theorem 2). This is $O(|Q_k|)$ per machine.
4. Each insertion between $u$ and $w$ is costed **exactly in O(1)**:
   $C'_{\max} = \max\big(C^-_{\max},\ \max(r^-_{JP(v)} + p_{JP(v)}, r^-_u + p_u) + p_{vk} + \max(q^-_{JS(v)} + p_{JS(v)}, q^-_w + p_w)\big)$.
   (M&G approximate this; recomputing $r^-, q^-$ makes it exact for one extra linear pass per critical
   operation, which is cheap at these sizes. §9 says whether that held.)

**Search loop.** Take the best non-tabu move each iteration (ties broken by the length of the path through $v$, then
at random), even if it is worse: that is what lets tabu climb out of local optima.

- *Tabu attribute*: after moving $v$ off machine $m$ where it followed $u$, the move "put $v$ back on $m$ right after
  $u$" is tabu for $t$ iterations, $t$ drawn uniformly from a range that grows with the number of critical
  operations.
- *Aspiration*: a tabu move is allowed if it beats the best makespan found so far.
- *Restarts*: after a stall of $K$ iterations without a new best, go back to the best schedule and apply a few random
  feasible moves (a perturbation, as in iterated local search).
- *Parallel runs*: `--threads T` runs $T$ independent searches with different seeds in `std::jthread`s and keeps the
  best. This is how the comparison gives both methods the same 4 cores.

C++ choices: C++20, flat `std::vector` arrays indexed by operation id (no node objects, no pointers), all scratch
buffers allocated once per search, `<random>` with explicit seeds so every run is reproducible, CMake presets, ASan
and UBSan in CI, GoogleTest, Google Benchmark for the move evaluation.

### 4.3 CP-SAT (`src/flexible_job_shop/model.py`)

OR-Tools CP-SAT on the model in §3, 4 workers, with the best dispatching makespan as the horizon. CP-SAT reports a
**lower bound** as well as a schedule, so it can prove optimality; the tabu search never can. One extra run warm-starts
CP-SAT with the tabu schedule as a solution hint, because "metaheuristic first, then exact solver" is how this is
often done in industry.

### 4.4 One checker for everything (`src/flexible_job_shop/schedule.py`)

Every schedule, from any method, is checked by the same Python function before it is counted: every operation once,
on an eligible machine, with the right duration, route order kept, no overlaps on a machine, and the reported makespan
equal to the real one. The C++ code has its own GoogleTest checks, but a separate checker in another language is what
makes the comparison trustworthy.

## 5. Experiment

| Method | Cores | Time limits | Seeds |
| --- | --- | --- | --- |
| Best dispatching rule | 1 | instant | – |
| Tabu search, 4 parallel runs | 4 | 10 s, 60 s | 3 at 10 s, 2 at 60 s |
| CP-SAT, 4 workers | 4 | 10 s, 60 s | 1 (it is close to deterministic at fixed workers) |
| CP-SAT warm-started from tabu (5 s tabu + 55 s CP-SAT) | 4 | 60 s total | 1 |
| Ablation: tabu memory off (pure best-move descent with restarts) | 1 | 10 s | 1 |

Reported: makespan, gap to best known, gap to lower bound, time to the best solution, and CP-SAT's own lower bound.
All runs on the same machine (4 vCPU cloud container), the CPU written into the results file.

## 6. What I expect, and what would change the plan

- **Brandimarte**: CP-SAT finds the optimum on most instances within 60 s and proves it. Tabu should get within ~1%
  of optimal on all and hit the optimum on the easy ones. If CP-SAT wins here, that is the honest answer and it goes
  in the README.
- **Dauzère-Pérès**: long processing times (in the hundreds) make the CP domain large and the propagation weaker, and
  instances have up to 387 operations. Expect the tabu search to beat CP-SAT at 10 s and to be close at 60 s.
- If tabu is worse than CP-SAT on both sets at both budgets, the README says so, and the value of the repo becomes
  "what a solver gives you for free vs what it costs to hand-build", plus the warm-start hybrid.

## 7. Scope

In: makespan, the two benchmark sets, one metaheuristic done well, CP-SAT, a dispatching baseline, a checker, CI.

Out (named as next steps in the README): sequence-dependent setups, due dates and tardiness, machine calendars,
rescheduling when a machine breaks down, the Hurink sets, a Gantt-chart app. Each of these is a real shop-floor need,
but each one would add a week, and a finished repo beats an unfinished one.

## 8. Repo layout

```
data/instances/*.fjs, data/bounds.csv, data/SOURCES.md
cpp/                         C++20 engine: dispatching rules + tabu search (CMake, GoogleTest, Google Benchmark)
src/flexible_job_shop/
  data.py                    FJSPLIB parser, Instance
  schedule.py                Schedule + independent checker
  model.py                   CP-SAT model
  solve.py                   run the C++ engine and CP-SAT the same way
  analysis.py                tables and charts from results/
scripts/run_benchmark.py     the experiment in §5
results/                     raw CSV, summary, charts
tests/                       pytest
```

## 9. Where the build departed from the plan

1. **The tabu attribute.** The plan made "put $v$ back on machine $m$ right after $u$" tabu. It cycled: on mk01 the
   search alternated two operations forever, because once the second one moved, the first one's old predecessor had
   changed and the return move was no longer tabu. It stuck at 42 (optimum 40) for 900,000 iterations. The build
   makes the **moved operation itself** tabu for $U[2,5] + 0.5 \times |\text{critical ops}|$ iterations. That reached
   40 on mk01 in milliseconds. The tenure must scale with the critical path: with a fixed short tenure the mean gap on
   the screening instances went from 3.3% to 7.4%.
2. **Parameters were screened, not guessed.** Tenure, the stall limit before a restart and the perturbation size
   were screened on 6 of the 28 instances with seeds the benchmark does not use
   ([`results/tuning/tabu_screen.txt`](../results/tuning/tabu_screen.txt)). Defaults: tenure 2–5 + 0.5 per critical
   operation, restart after 8,000 iterations without a new best, 4 random moves per restart. Differences between
   the good settings were within noise; the memory on or off was not.
3. **Exact costing held up.** One removal pass costs 1.3–2.2 µs, so exact evaluation of every insertion costs about
   110–140 µs per iteration, about 10,000 iterations per second per thread. No approximation was needed.
4. **The hybrid uses the tabu makespan as CP-SAT's horizon**, not only as a hint, so CP-SAT starts with a tight
   upper bound.
5. **The expectations in section 6** were half right. The tabu search did win on most large instances, but CP-SAT
   also won on large ones when flexibility was low (dpp07a, 293 operations), and the tabu search did not lose on
   Brandimarte: the two tied on 8 of 10 at 60 s, and the tabu search won mk06 and mk10. See
   [results.md](results.md), sections 2 and 3.
