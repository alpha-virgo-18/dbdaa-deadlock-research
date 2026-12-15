# Phase 4: Tier 3 design, implementation and verification (DBDAA-WQ)

## 1. Why this change: the Phase 3 evidence

Phase 3 (`docs/02_phase2_phase3.md`) measured where DBDAA's wall-clock time goes:

| Regime | Dominant cost | Share of DBDAA time | Source |
|---|---|---|---|
| Loose / moderate contention (generous, c = 0, c = 0.5) | **SRQ comparison sort** | 62–79% (fair core); 81% (n = 400) and 91% (n = 1,600) of DBDAA's extra time over Classic in the original code | Phase 3 Part A, Part B |
| Tight contention (c = 1) | **Cycle loop: blind re-checks of Primary_Unsafe_Sequence** | 88–99% (51–67% inside the paired argmax/argmin check) | Phase 3 Part B |
| Adversarial chain | **n cycles, n(n+1)/2 checks** | DBDAA 7× slower than Classic at n = 3200 | Phase 2 E2.3 |

Both bottlenecks sit in the same component of DBDAA: its **queue discipline**, meaning how the
ready queue is ordered (B1) and how deferred processes are retried (B2). The per-process check
itself accounts for only 9–17% of the time in the common regimes. The change is therefore scoped
to the queue discipline, and the check is left exactly as the paper defines it.

## 2. The change: DBDAA-WQ (DBDAA with resource-indexed wait queues)

Everything below is identical to DBDAA (Algorithm 1): the per-process check (lines 13–41,
including Max_Need/Min_A pairing and counting), the SRQ *order*, the cycle structure, release
(line 43), and the Safe_Sequence output. Only the queue discipline changes:

1. **SRQ built in linear time.** The same stable ascending order by Max_Need is produced by an
   LSD radix sort (base 256) instead of a comparison sort. It does O(n) key operations, versus
   Θ(n log n) branchy comparisons for merge sort or Θ(n²) for insertion sort. Verified to give
   exactly DBDAA's order and comparison counts on all 50,000 test states.
2. **Resource-indexed Primary_Unsafe_Sequence.** When DBDAA's check fails, it already knows the
   failing resource (L1, L2 or L3). We keep that index instead of discarding it.
   * A process's **first** failure is handled exactly as in DBDAA: the process is re-checked in
     the next cycle. This preserves DBDAA's cheap cascade, where one late release unblocks many
     processes.
   * A process that fails **again** on resource L is never blindly re-checked. At the end of the
     cycle it is re-queued if `Need[i][L] <= Available[L]` (one comparison). Otherwise it is
     parked in a min-heap for resource L keyed by `Need[i][L]`. At each later cycle end, only the
     heap entries whose threshold is now met are re-queued.
3. **Explicit UNSAFE verdict (fixes F5).** A cycle end that re-queues nobody proves that every
   remaining process has `Need > Available` on the resource it is parked on. The state is
   reported UNSAFE, together with each blocked process, its blocking resource and the shortfall.

### Pseudocode
```
DBDAA-WQ(Need, Alloc, Available):
  for each process i: Max_Need[i] = max_j Need[i][j]
  Q = processes sorted ascending by Max_Need        # radix sort: same order as DBDAA's SRQ
  failed[i] = false for all i;  heaps H[0..d-1] empty
  while Q not empty:
      NQ = [];  D = []
      for i in Q:
          L = DBDAA_check(i)                         # Algorithm 1 lines 13-41, returns failing L or OK
          if L == OK:  Safe_Sequence.append(i);  Available += Alloc[i]
          elif not failed[i]:  failed[i] = true;  NQ.append(i)   # DBDAA's own retry
          else:  D.append((i, L))                    # repeat offender
      for (i, L) in D:                               # end of cycle
          if Need[i][L] <= Available[L]: NQ.append(i) else push i into H[L] (key Need[i][L])
      for each resource j:
          while H[j] not empty and key(top) <= Available[j]: NQ.append(pop H[j])
      Q = NQ
  if every process is in Safe_Sequence: SAFE
  else: UNSAFE; blocked = contents of H with their resources and shortfalls
```

### Complexity bound (proof sketch)
Available never decreases, so once `Need[i][L] <= Available[L]` holds, process i can never fail
on L again. Every failure after a process's first is followed, before its next check, by a
re-queue on a resource that is then satisfied permanently. So a process fails at most d + 1
times and is checked at most d + 2 times: **at most n(d+2) checks in total**. DBDAA's worst case
is n(n+1)/2 (Phase 2, E2.3). Total cost is O(n·d·(c_check + log n)), where c_check is the cost
of DBDAA's check. That compares with Θ(n²) checks for both DBDAA and Classic on the adversarial
chain.

## 3. Design log: four iterations, each driven by a measurement

| Version | Rule | What the measurement showed | Kept? |
|---|---|---|---|
| v1 "eager" | park every failure in a heap at once; test the heaps after every release | High contention (c = 0.75, n = 3200): 449 µs vs 196 µs for radix-only, and 10,010 vs 5,378 decision comparisons, all from wake tests after every release | as ablation `abl_wq_eager` |
| v2 "cycle wake" | test the heaps only at cycle ends | Moderate contention, nothing deferred: **identical operation counts** to radix-only (3,203 decision / 38,404 scan / 16,000 key ops) but 188 vs 135 µs, i.e. pure code-structure overhead. c = 0.75 seed 1: 46,899 heap comparisons for 3,183 processes that DBDAA's next cycle re-checks cheaply | no |
| v3 "lazy heap + lean loop" | branch-free release loop, forced inline check, one-comparison end-of-cycle test before any heap push | no deferrals: 140–146 µs vs 161 µs for radix-only (overhead gone). c = 0.75 seed 1 still 567 vs 260 µs: a late release unblocks almost everyone, and wait queues spread that cascade over 18 cycles | no |
| **v4 "second chance" (final)** | first failure → DBDAA's re-check; repeat failures → wait queues | c = 0.75 seed 1: **259 vs 273 µs, 9,674 vs 9,673** decision comparisons; paper datasets identical to DBDAA | **yes** |

The v1–v3 figures come from intermediate builds during this phase; their console output was
overwritten by later runs. The reproducible evidence for the final choice is the selection
experiment below (`src/phase4_select.c`), in which v1 is still available as the eager-wake
ablation.

## 4. Selection experiment: every candidate on every regime

`results/phase4/selection_console.txt` and `selection.csv`. d = 5, mean of 3 instances per row,
median wall-clock time per safety check with batches interleaved. Times in µs; the number after
each time is the count of decision comparisons.

| Regime | n | Classic | DBDAA | radix-only | no sort | WQ only (arrival) | eager WQ | **DBDAA-WQ** |
|---|---|---|---|---|---|---|---|---|
| loose c=0 | 3200 | **54.3** | 495.5 | 162.6 | 141.9 | 114.3 | 212.5 | 159.7 |
| moderate c=0.5 | 3200 | 210.5 | 505.5 | 171.3 | 591.1 | 793.6 | 225.5 | **169.1** |
| high c=0.75 | 3200 | 412.7 | 535.2 | 203.8 | 1106.4 | 802.0 | 444.9 | **198.1** |
| tight c=1 | 3200 | 53,848.6 | 63,728.4 | 63,364.2 | 81,419.2 | 1,191.0 | **1,038.7** | 1,098.4 |
| adversarial | 3200 | 32,890.3 | 246,202.0 | 246,054.5 | 122,749.8 | 1,082.4 | **821.6** | 903.0 |
| paper-size n=10 (all regimes) | 10 | 0.2–0.3 | 0.8–2.6 | 0.8–2.6 | 0.5–1.4 | 0.5–1.2 | 0.8–1.5 | 0.8–1.8 |

What each ablation shows:
* **Radix-only** (fix B1 only): good up to c = 0.75, but no help in the tight or adversarial
  cases (63 ms and 246 ms).
* **No sort / WQ with arrival order**: dropping DBDAA's SRQ ordering is the fastest choice in the
  loose regime (114–142 µs vs 160 µs), because nothing needs ordering there. In moderate and high
  contention it costs **3.5–5.6×** relative to DBDAA-WQ. DBDAA's ordering heuristic is valuable,
  so we keep it.
* **Eager WQ** (v1): 5–9% faster than the final design in the tight and adversarial cases, but
  2.2× slower at c = 0.75.
* **DBDAA-WQ** is the fastest DBDAA-derived variant in moderate and high contention, and within
  10% of the fastest in the tight and adversarial cases. In the loose regime it is 1.4× slower
  than the sort-free variants and 2.9× slower than Classic Banker's. **Classic Banker's remains
  the fastest algorithm overall in the loose regime.** No variant is best everywhere, and
  DBDAA-WQ has the smallest worst-case loss.

## 5. Verification (`src/phase4_verify.c`, `results/phase4/phase4_verify_console.txt`)
* **Differential test against Classic Banker's as ground truth.** 50,000 random states, 15,231
  of them unsafe. Generators: dependency, unsafe, generous, adversarial, fully random; n up to
  80, d up to 10. All 8 variants (order × check × wake mode) in both the counted and the timed
  build. Results: **0 failures**. Verdicts are identical, every safe sequence is valid, the
  reported blocked set equals the set Classic cannot finish, and every blocked process really
  has Need > Available on its reported resource.
* **Bound:** the largest observed checks / n(d+2) is 0.993, so the proven bound holds.
* **Radix SRQ equals DBDAA's merge-sort SRQ:** identical sequences and decision counts on all
  50,000 states.
* **Paper datasets:** DBDAA-WQ produces exactly DBDAA's safe sequences with **10 / 38 / 84**
  decision comparisons, the same as complete DBDAA runs. There is no regression on the paper's
  own data.
