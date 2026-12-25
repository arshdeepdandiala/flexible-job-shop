# Results

All numbers come from [`results/runs.csv`](../results/runs.csv) (420 runs), produced by
`python scripts/run_benchmark.py` and summarised by `python -m flexible_job_shop.analysis`. Every schedule, from
every method, passed the independent Python checker before it was written. Machine: 4-vCPU cloud container,
Intel Xeon @ 2.30 GHz ([`machine.json`](../results/machine.json)). Both methods get the same 4 cores: the tabu search
runs 4 independent threads and keeps the best, and CP-SAT runs 4 workers.

Gap = (makespan − best known) / best known, against the ScheduleOpt table snapshot in
[`data/bounds.csv`](../data/bounds.csv). Tabu numbers are the mean over seeds (3 seeds at 10 s, 2 at 60 s).

## 1. Headline

| | Brandimarte (10) | Dauzère-Pérès & Paulli (18) |
| --- | --- | --- |
| Best dispatching rule, gap | 20.3% | 22.7% |
| **Tabu 10 s**, gap | **1.24%** | **1.93%** |
| CP-SAT 10 s, gap | 3.31% | 4.42% |
| **Tabu 60 s**, gap | **0.61%** | **1.52%** |
| CP-SAT 60 s, gap | 1.76% | 3.32% |
| Tabu 60 s better / tied / worse than CP-SAT 60 s | 2 / 8 / 0 | 13 / 0 / 5 |
| Instances CP-SAT **proves** optimal in 60 s | 5 | 2 |
| Makespan cut vs best dispatching rule (tabu 60 s) | 15.5% | 16.4% |

**Reading it.** On the small Brandimarte set the two methods tie on 8 of 10 instances at 60 s (6 at the optimum,
mk05 and mk07 one and two units above it), and CP-SAT also *proves* 5 of them optimal, which the tabu search can
never do. The tabu search wins on the two hardest
(mk06: 58 vs 60, optimum 57; mk10: 197.5 vs 213, best known 193). On the larger Dauzère-Pérès set the tabu search
is better on 13 of 18 at 60 s and has about half CP-SAT's average gap.

## 2. Where CP-SAT wins (and why)

CP-SAT is better at 60 s on five Dauzère-Pérès instances:

| Instance | Machines per op | Tabu 60 s | CP-SAT 60 s | Best known |
| --- | --- | --- | --- | --- |
| dpp01a | 1.13 | 2517 | **2505 (proven optimal)** | 2505 |
| dpp04a | 1.13 | 2510 | **2503 (proven optimal)** | 2503 |
| dpp07a | 1.24 | 2355.5 | **2301** | 2249 |
| dpp09a | 4.03 | 2066.5 | **2066** | 2061 |
| dpp15a | 5.02 | 2168.5 | **2163** | 2161 |

- **Low flexibility (dpp01a, dpp04a, dpp07a).** With ~1.1–1.2 machines per operation the problem is almost a
  classical job shop. CP-SAT's `NoOverlap` propagation (edge-finding, energetic reasoning) is very strong there:
  it closes dpp01a and dpp04a in under 60 s. The tabu search's moves are mostly re-sequencing on the same machine,
  and its neighbourhood (insert one critical operation) is weaker than the swap-based neighbourhoods of the best
  job-shop tabu searches (Nowicki–Smutnicki). This is the clearest gap in the C++ engine.
- **Very high flexibility (dpp09a, dpp15a).** With 4–5 machines per operation nearly every instance has a schedule
  at the lower bound, and both methods are within 0.4% of it; the differences are 0.5–5.5 time units.
- Three other low-flexibility instances (dpp10a, dpp13a, dpp16a, 1.24–1.34) still go to the tabu search, so
  flexibility explains the pattern only partly. Size matters too: those three have 293–387 operations.

**Lower bounds.** CP-SAT's 60 s bound equals the optimum on 13 instances (it proves its own schedule optimal on 7
of them). On most of the others the optimum is the length of the longest job, which CP-SAT gets almost at once.
On the instances that are still open in the literature its bound is weak: about 1,300 against published bounds of
2,019–2,195 on dpp05a, 06a, 11a, 12a, 17a and 18a, and 33–113 against 57–189 on mk06, mk07 and mk10. So on exactly the
hard instances CP-SAT cannot say how good its schedules are. The tabu search gives no bound at all, which is why every
gap here is measured against published bounds.

## 3. Where the tabu search wins (and why)

- **Speed of the first good schedule.** After 1 s the tabu search is within 3% of the best known on 18 of 28
  instances (see the convergence chart). On dpp13a CP-SAT needs about 7 s to reach what the tabu search has at 1 s.
- **Large, flexible instances.** The CP model grows with operations × eligible machines (optional intervals), and
  propagation through many optional intervals is weak. The tabu search only looks at the critical path and costs each
  move in O(1), so its work per iteration grows with the critical path, not with the whole instance.
- **dpp12a is the extreme case:** CP-SAT 2412 (21.6% gap) vs tabu 2032 (2.4%). CP-SAT's 4 workers spent the 60 s
  without finding a good schedule. With the tabu schedule as a hint (hybrid), it gets 2035.

![Gap to best known, 60 s](../results/gap_60s.png)

![Convergence on mk10 and dpp13a](../results/convergence.png)

The convergence chart shows the run that ended best for each method (for tabu, the best of its 4 threads; for the
hybrid, the same seed's tabu phase and then CP-SAT). On mk10 the hybrid's first 5 s is the same tabu run, so the
lines overlap.

## 4. Hybrid: 5 s tabu, then 55 s CP-SAT with the tabu schedule as a hint

| | Brandimarte | Dauzère-Pérès |
| --- | --- | --- |
| Hybrid 60 s, gap | 0.69% | 1.93% |
| Hybrid better / tied / worse than CP-SAT 60 s | 2 / 8 / 0 | 12 / 0 / 6 |
| Hybrid better / tied / worse than tabu 60 s | 0 / 9 / 1 | 2 / 0 / 16 |

The warm start rescues CP-SAT where it was lost on its own (dpp12a: 2412 → 2035; dpp16a: 2380 → 2279). But in the
55 s after the hand-over CP-SAT improves the tabu schedule only a little: by 0–9 units on most instances, and by
21–31 on the three least flexible ones (dpp01a, dpp04a, dpp16a), where its propagation is strongest. **At these
sizes, 55 more seconds of tabu beat 55 seconds of CP-SAT started from the same point.** A hybrid makes sense where
CP-SAT's bound is strong (low flexibility), as a way to polish and possibly prove a tabu schedule optimal.

## 5. Does the tabu memory matter? (ablation, 1 thread, 10 s)

| | Brandimarte | Dauzère-Pérès |
| --- | --- | --- |
| Tabu search, gap | 1.46% | 2.31% |
| Same search with the tabu memory off (best-move descent + restarts) | 3.11% | 7.34% |
| Tabu better / tied / worse | 5 / 3 / 2 | 18 / 0 / 0 |

Without memory the search falls back into the local optimum it just left: on dpp01a it ends at 2864 instead of 2556.
The memory is what makes it a tabu search rather than a descent with restarts.

The same table also shows what 4 threads buy over 1 at 10 s: 1.24% vs 1.46% (Brandimarte) and 1.93% vs 2.31%
(Dauzère-Pérès). Independent runs are a crude use of 4 cores; a shared elite pool would do better.

## 6. Speed of the C++ inner loop (Google Benchmark, release build)

| | mk10 (240 ops) | dpp13a (387 ops) |
| --- | --- | --- |
| Critical operations in a mid-search solution | 70 | 58 |
| One removal pass + all insertions of one operation | 1.3 µs | 2.2 µs |
| Full neighbourhood scan (one iteration) | 108 µs | 137 µs |
| Moves costed per second | 6.7 M | 1.7 M |
| Tabu iterations per second, one thread | 11.6 k | 9.3 k |

Exact costing needs one O(n) longest-path pass per critical operation instead of Mastrolilli–Gambardella's
approximation. At 1–2 µs per pass that costs little, and it means the search never picks a move on a wrong estimate.

## 7. Full table

Makespans; tabu columns are means over seeds. "CP-SAT LB" is the lower bound CP-SAT proved in its 60 s run.

| instance   |   best known |   LB |   dispatch |   tabu 10 s |   CP-SAT 10 s |   tabu 60 s |   CP-SAT 60 s |   CP-SAT LB | CP-SAT status   |   hybrid 60 s |   tabu 1 thread |   no memory 1 thread |
|:-----------|-------------:|-----:|-----------:|------------:|--------------:|------------:|--------------:|------------:|:----------------|--------------:|----------------:|---------------------:|
| mk01       |           40 |   40 |         44 |       40    |            40 |        40   |            40 |          40 | optimal         |            40 |              40 |                   42 |
| mk02       |           26 |   26 |         32 |       26    |            26 |        26   |            26 |          25 | feasible        |            26 |              26 |                   26 |
| mk03       |          204 |  204 |        204 |      204    |           204 |       204   |           204 |         204 | optimal         |           204 |             204 |                  204 |
| mk04       |           60 |   60 |         83 |       60    |            60 |        60   |            60 |          60 | optimal         |            60 |              60 |                   61 |
| mk05       |          172 |  172 |        187 |      176    |           174 |       173   |           173 |         170 | feasible        |           173 |             176 |                  175 |
| mk06       |           57 |   57 |         76 |       58    |            63 |        58   |            60 |          33 | feasible        |            58 |              58 |                   59 |
| mk07       |          139 |  139 |        170 |      147    |           145 |       141   |           141 |          45 | feasible        |           141 |             150 |                  148 |
| mk08       |          523 |  523 |        578 |      523    |           523 |       523   |           523 |         523 | optimal         |           523 |             523 |                  523 |
| mk09       |          307 |  307 |        382 |      307    |           307 |       307   |           307 |         307 | optimal         |           307 |             307 |                  311 |
| mk10       |          193 |  189 |        255 |      198    |           226 |       197.5 |           213 |         113 | feasible        |           199 |             198 |                  215 |
| dpp01a     |         2505 | 2505 |       3243 |     2523    |          2509 |      2517   |          2505 |        2505 | optimal         |          2518 |            2556 |                 2864 |
| dpp02a     |         2228 | 2228 |       2742 |     2232    |          2312 |      2231.5 |          2243 |        2228 | feasible        |          2232 |            2233 |                 2323 |
| dpp03a     |         2228 | 2228 |       2481 |     2232    |          2244 |      2229.5 |          2232 |        2228 | feasible        |          2231 |            2232 |                 2249 |
| dpp04a     |         2503 | 2503 |       3104 |     2521    |          2565 |      2510   |          2503 |        2503 | optimal         |          2506 |            2552 |                 2743 |
| dpp05a     |         2197 | 2195 |       2835 |     2218.33 |          2303 |      2214   |          2233 |        1371 | feasible        |          2220 |            2214 |                 2337 |
| dpp06a     |         2169 | 2164 |       2427 |     2215    |          2239 |      2208   |          2215 |        1339 | feasible        |          2214 |            2217 |                 2262 |
| dpp07a     |         2249 | 2216 |       3317 |     2391    |          2487 |      2355.5 |          2301 |        2206 | feasible        |          2399 |            2420 |                 2583 |
| dpp08a     |         2061 | 2061 |       2407 |     2072    |          2135 |      2069   |          2104 |        2061 | feasible        |          2072 |            2081 |                 2139 |
| dpp09a     |         2061 | 2061 |       2220 |     2068    |          2066 |      2066.5 |          2066 |        2061 | feasible        |          2068 |            2070 |                 2099 |
| dpp10a     |         2241 | 2212 |       3235 |     2375    |          2511 |      2342   |          2365 |        1834 | feasible        |          2385 |            2380 |                 2567 |
| dpp11a     |         2037 | 2019 |       2431 |     2070.33 |          2180 |      2064   |          2103 |        1337 | feasible        |          2068 |            2081 |                 2166 |
| dpp12a     |         1984 | 1969 |       2216 |     2037    |          2066 |      2032   |          2412 |        1310 | feasible        |          2035 |            2035 |                 2071 |
| dpp13a     |         2227 | 2206 |       3240 |     2296    |          2372 |      2282.5 |          2311 |        2189 | feasible        |          2295 |            2304 |                 2527 |
| dpp14a     |         2161 | 2161 |       2486 |     2172.67 |          2200 |      2169.5 |          2189 |        2161 | feasible        |          2176 |            2174 |                 2237 |
| dpp15a     |         2161 | 2161 |       2299 |     2169.33 |          2166 |      2168.5 |          2163 |        2161 | feasible        |          2164 |            2171 |                 2208 |
| dpp16a     |         2224 | 2202 |       3152 |     2279.33 |          2420 |      2262   |          2380 |        1626 | feasible        |          2279 |            2306 |                 2600 |
| dpp17a     |         2105 | 2089 |       2408 |     2153    |          2204 |      2148.5 |          2186 |        1291 | feasible        |          2157 |            2150 |                 2206 |
| dpp18a     |         2070 | 2057 |       2274 |     2142.67 |          2168 |      2136   |          2154 |        1289 | feasible        |          2149 |            2151 |                 2190 |

## 8. Threats to validity

- **One machine, shared cores.** Times are wall-clock on a 4-vCPU cloud container. Both methods had the same cores
  but not an idle machine; small time differences mean little.
- **Few seeds.** 2–3 tabu seeds per configuration and one CP-SAT seed. A 0.5-unit difference on dpp09a is noise.
- **Tuning.** Tabu parameters were screened on 6 of the 28 instances (mk06, mk10, dpp05a, dpp11a, dpp13a, dpp17a)
  with other seeds ([`results/tuning/tabu_screen.txt`](../results/tuning/tabu_screen.txt)). CP-SAT ran with its
  defaults. A tuned CP-SAT (more workers, search strategy hints) would do better.
- **Bounds move.** Best-known values are a dated snapshot (2026-12-25); several open instances improved in 2026.
