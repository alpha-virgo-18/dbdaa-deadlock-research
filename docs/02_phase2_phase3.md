# Phases 2 and 3: contention benchmark and profiling

All numbers come from `results/phase2/` and `results/phase3/`. They were produced by
`src/phase2_contention.c` and `src/phase3_profile.c` built on the shared core `src/dl_core.c`
(`python -m ziglang cc -O2 -std=c11`). The aggregated tables are in `results/phase23_tables.md`.

## Method (applies to every timing in the project)
* **One implementation of each algorithm** (`src/dl_core.c`) serves every benchmark, the
  profiler and the web demo. The core does no allocation; the caller supplies a workspace, so no
  `malloc` or `printf` ever runs inside a timed region. This fixes the `dl_core.c` / `dbdaa.c`
  problem found in Phase 1.
* **Two builds of the same source:** one with operation counters (used for counts) and one
  without (used for timing). Both produce identical sequences, checked on 20,000 states (E2.0)
  and 50,000 states (Phase 4).
* **Timing:** Windows `QueryPerformanceCounter`; the thread is pinned to one core at high
  priority. For each algorithm the repetition count is calibrated so that one batch lasts at
  least 2 ms, then 11 batches are run with the algorithm order rotated every batch. We report the
  median per call (quartiles are in the CSV files).
* **Fair DBDAA:** the faithful Algorithm 1 check, with the SRQ built by a stable O(n log n) merge
  sort. The insertion sort of our original code is profiled separately in Part A.
* **Counting.** *decision comparisons* are the paper's metric: need-versus-available tests.
  *All comparisons* additionally include the comparisons the paper does not count: Max_Need and
  Min_A scans, sort comparisons and heap comparisons.

## Phase 2: fixing the generator (Finding A)

### E2.0: correctness
On 20,000 random states (7,076 unsafe), Classic and DBDAA always give the same verdict, every
sequence is valid, and the counted and timed builds agree. **0 failures.**

### E2.1: Finding A reproduced and explained
With the old generator (Available = 8n + 20), Classic needs exactly **5n** decision comparisons
and DBDAA exactly **n**, at every n from 10 to 3,200, in a single pass. That is the best case
only. Counting *all* comparisons, DBDAA needs about **22.6n** (72,298 at n = 3,200) against
Classic's 5n, because the per-process argmax/argmin scans and the sort are not counted by the
paper's metric.

### New generator: dependency contention with knob c ∈ [0, 1]
The generator is `gen_dependency` in `src/bench_common.h`. It draws a hidden random safe order
π. The process at position k of π needs at most what the first ⌊c·k⌋ processes of π release.
If ⌊c·k⌋ ≥ 1, it also needs strictly more than ⌊c·k⌋ − 1 of them release in one "binding"
resource.

| c | Meaning |
|---|---|
| 0 | every process fits at once (loose) |
| 1 | strict chain: each process waits for all of its predecessors (tight) |

The construction guarantees safety (π is a valid safe sequence) and Maximum ≤ Total, so DBDAA's
Unsafe_Sequence test can never reject a process. Two further generators were added:
`gen_adversarial` (F4) and `gen_unsafe` (F5).

### E2.2: sweep, c ∈ {0, 0.25, 0.5, 0.75, 1} × n ∈ {10 … 3,200}, 5 instances each, d = 5
Charts: `results/phase2/charts/p2_comparisons_vs_n.png`, `p2_totalops_vs_n.png`,
`p2_time_vs_n.png`.

| c | n | Classic cmp | DBDAA cmp | DBDAA all ops | Classic µs | DBDAA µs | DBDAA / Classic time |
|---|---|---|---|---|---|---|---|
| 0 | 3,200 | 16,000 | 3,200 | 74,127 | 44.1 | 492.0 | **11.2×** |
| 0.5 | 3,200 | 30,926 | 3,225 | 75,643 | 178.1 | 500.8 | **2.8×** |
| 0.75 | 3,200 | 52,048 | 5,800 | 88,432 | 362.9 | 541.0 | **1.5×** |
| 1 | 400 | 72,187 | 59,537 | 300,310 | 621.9 | 982.5 | **1.6×** |
| 1 | 3,200 | 4,469,115 | 4,049,780 | 20,277,292 | 49,637 | 64,650 | **1.3×** |

Findings:
* **Classic's O(n²d) behaviour does appear, but only under tight contention.** At c = 1 its
  comparisons grow about 4× for every doubling of n: 1,124,661 → 4,469,115 from n = 1,600 to
  3,200. At c ≤ 0.75 Classic stays close to linear, so the earlier "best case only" picture
  (Finding A) came from the generator, not from Classic.
* **DBDAA's advantage in its own metric holds at loose to high contention** (5–10× fewer decision
  comparisons). It **shrinks to 1.1× at c = 1**, where DBDAA is also quadratic: the SRQ order
  does not recover the chain, and every deferral costs another cycle.
* **In wall-clock time DBDAA is slower than Classic in every one of the 45 cells** (1.3–11.2×).
  Finding B is confirmed with sound methodology.
* The paper's own Classic variant (restart at P1, full scan) is already quadratic at c = 0.25
  (792,603 comparisons at n = 3,200, against 22,023 for the textbook loop). The choice of
  convention inflates the baseline.

### E2.3: adversarial chain (flaw F4)
Chart: `p2_adversarial.png`. Max_Need decreases along the only feasible order, so the ascending
SRQ is exactly backwards. DBDAA then needs exactly **n cycles and n(n+1)/2 checks**: 5,121,600
checks and 25,576,024 decision comparisons at n = 3,200. Classic's textbook loop needs
2,585,498 checks. DBDAA is **6–10× slower than Classic** on this input (e.g. 61,953 vs 7,541 µs
at n = 1,600). The O(n(d + d/2)) worst case in Table 9 of the paper is therefore false.

### E2.4: unsafe state (flaw F5)
Chart: `p2_unsafe_f5.png`. The state has n = 100 processes, 5 of them mutually blocked, with
Maximum ≤ Total. Classic reports UNSAFE after 781 comparisons. DBDAA with our no-progress exit
reports UNSAFE after 124. **Paper-literal DBDAA never reports UNSAFE.** With a cycle cap of
10 / 100 / 1,000 / 10,000 / 100,000 cycles it does 204 / 1,104 / 10,104 / 100,104 / 1,000,104
comparisons, and 5 processes are still waiting every time. The work grows linearly and without
bound.

## Phase 3: where DBDAA's time goes (Finding B)

### Part A: section profile of the *original* code
`partA_original_sections.csv`, chart `p3_original_sections.png`. The code is copied verbatim
from `benchmark_scale.c` with serialized-RDTSC timers added. The measured cost of an empty timer
pair (≈ 22 ns) is subtracted per timed region. Values are medians of 201 runs, in µs.

| n | algorithm | allocator | compute | **SRQ sort** | check | release + queue | sum |
|---|---|---|---|---|---|---|---|
| 400 | DBDAA | 48.9 | 14.8 | **43.8** | 9.3 | 6.4 | 123.4 |
| 400 | Classic | 47.7 | 9.9 | 0 | 5.8 | 5.9 | 69.3 |
| 1,600 | DBDAA | 243.3 | 63.4 | **631.4** | 46.2 | 35.1 | 1,019.4 |
| 1,600 | Classic | 234.2 | 40.6 | 0 | 22.8 | 24.6 | 322.2 |

* The **SRQ sort explains 81% of DBDAA's extra time at n = 400** (43.8 of the 54.1 µs gap) and
  **91% at n = 1,600** (631.4 of 697.2 µs).
* The per-process `malloc`/`free` costs the same in both algorithms (48.9 vs 47.7 µs). It is an
  artifact of our original code, not of DBDAA, and the shared core removes it for every
  algorithm.
* The previous session concluded that "the sort is not the dominant cost" because switching to
  `qsort` did not help. That was a mis-diagnosis: any comparison sort over n processes costs
  more than a linear O(n·d) pass with d = 5. Part B confirms this with an O(n log n) merge sort.

### Part B: stage decomposition of the fair core DBDAA
`partB_core_stages.csv`, chart `p3_core_stage_shares.png`. Each stage is timed separately, and
the sum of the stages is within −0.4% to −3.7% of the measured total. The paired-check overhead
is measured by swapping DBDAA's check for a plain componentwise check that makes the identical
decisions (asserted).

| Workload | n | DBDAA µs | Max_Need | **SRQ sort** | paired check | rest of loop | Classic µs |
|---|---|---|---|---|---|---|---|
| generous | 3,200 | 430.6 | 3.3% | **77.4%** | 9.9% | 9.5% | 47.9 |
| c = 0.5 | 3,200 | 459.8 | 3.0% | **78.9%** | 8.9% | 9.2% | 210.8 |
| c = 1 | 1,600 | 11,133 | 0.1% | 1.4% | **58.6%** | **39.9%** | 12,087 |

* **Loose and moderate contention: the SRQ sort is 62–79% of DBDAA's time**, and its share
  grows with n.
* **Tight contention: the cycle loop (blind re-checks) is 88–99% of the time.** More than half of
  that is the paired argmax/argmin check, repeated for every deferred process in every cycle.

### Part C: d-sweep
`partC_dsweep.csv`, chart `p3_dsweep.png`. The workload makes every check walk all ⌊d/2⌋
rounds, like every process in the paper's Table 7. DBDAA's comparisons per check grow as
**O(d²)**: 12.2 at d = 2 and 1,940.7 at d = 64, while Classic's equal d. DBDAA's time per
process goes from 10× to **85.5×** Classic's. Flaw F3 is quantified.

## Conclusion of Phase 3: the bottleneck
Both bottlenecks lie in DBDAA's **queue discipline**:

* **B1:** the global comparison sort that builds the SRQ.
* **B2:** the blind cyclic re-check of Primary_Unsafe_Sequence.

The per-process check itself accounts for 9–17% of the time in the common regimes, although it
scales as O(d²). Phase 4 targets the queue discipline.
