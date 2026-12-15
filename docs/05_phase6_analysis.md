# Phase 6: analysis

The two sections below answer the professor's two grading questions. Every statement cites a page
of the paper (Zohora, Farhin & Kaiser, PLOS ONE 19(9):e0310807, 2024) or a number measured in this
project, with the file it comes from.

---

## Flaws in existing algorithms and how we fixed them

### A. Classic Banker's algorithm → DBDAA (flaws the paper addressed)

| # | Flaw of the Classic Banker's safety algorithm | Evidence | How DBDAA addresses it | Did the fix hold up in our measurements? |
|---|---|---|---|---|
| C1 | **O(n²d) time** in the average and worst case, from repeatedly rescanning all unfinished processes | Paper p.2 and Table 9. **Measured:** at c = 1, Classic's comparisons grow about 4× per doubling of n: 1,124,661 → 4,469,115 from n = 1,600 to 3,200 (`results/phase2/e22_sweep.csv`) | Sorts the ready queue by Max_Need (SRQ) and checks a pair of resources at a time (pp.6–7, Algorithm 1) | **Partly.** In the paper's own metric DBDAA needs 5–10× fewer comparisons at c ≤ 0.75 (Phase 2). At c = 1 the reduction is only about 1.1× (4,049,780 vs 4,469,115), and on the adversarial chain DBDAA needs 10× **more** (25.6 M vs 2.6 M) |
| C2 | **No diagnostic information** when the state is unsafe | Paper p.2. **Measured:** Classic reports only "unsafe" (`results/phase5/unsafe.csv`) | Separates Safe_Sequence, Primary_Unsafe_Sequence and Unsafe_Sequence (p.6, step 8) | **Partly.** DBDAA lists the deferred processes, but it never reports an unsafe *state* (flaw F5 below) |
| C3 | **Static set of processes**; requests cannot join during a check | Paper p.2 | Processes join the ready queue in real time (p.3, contribution 3) | **Not evaluated by the paper:** every arrival time is 0 (p.8, Tables 2–4) |
| C4 | **Unsuited to time-sensitive use**: long waits, no partial results | Paper p.2 | Cycle timer m; returns partial sequences per cycle (steps 2 and 8) | **Not evaluated by the paper:** no wall-clock times are reported (F7) |

### B. DBDAA → DBDAA-WQ (flaws we found, and how our algorithm fixes them)

| # | Flaw of DBDAA | Evidence | How DBDAA-WQ (or our method) fixes it | Measured effect of the fix |
|---|---|---|---|---|
| F1 | **Table 8 compares unequal amounts of work.** DBDAA's first cycle (8 of 10 processes placed) is compared with Classic's complete run | Paper p.14–15. **Measured:** Phase 1 reproduces 10/36/70 only by counting cycle 1; complete runs need **10/38/84** (`results/phase1/reconcile.txt`) | Method: every count in this project covers a complete run | All later comparisons are like-for-like |
| F2 | **The two algorithms are counted differently.** DBDAA's tests short-circuit; Classic is charged all d comparisons and restarts at P1 | Phase 1: 85/100/125 reproduced exactly only with restart + full scan. With equal counting Classic needs 60/58/85, and DBDAA's worst-case 84 is no better | Method: both conventions reported; the realistic textbook loop is the baseline | Fair baseline in Phases 2–5 |
| F3 | **The "comparison" metric hides DBDAA's real work**: the Max_Need/Min_A scans (Algorithm 1 lines 15–18) and the sort ("non-consequential sorting time", p.8) | Loose regime: DBDAA does ≈ 22.6n total comparisons against Classic's 5n (E2.1). **Wall-clock: DBDAA slower than Classic in all 45 cells, 1.3–11.2×** (Phase 2). Original code: the sort is 81–91% of DBDAA's extra time (Phase 3 Part A) | DBDAA-WQ builds the same SRQ with a **linear-time radix sort**, verified identical to DBDAA's order on 50,000 states | Loose regime, n = 3,200 (same run): DBDAA's 9.1× gap to Classic shrinks to 2.9× (493.8 → 159.4 µs; Classic 54.1 µs). **Not fixed:** the paired check is still O(d²) (see limitations) |
| F4 | **The worst-case bound is false.** Table 9's O(n(d + d/2)) covers one cycle; re-checking Primary_Unsafe_Sequence can take n cycles | **Measured:** adversarial chain → DBDAA needs exactly n cycles and n(n+1)/2 checks; 25,576,024 comparisons at n = 3,200 (E2.3). Blind re-checks are 88–99% of DBDAA's time at c = 1 (Phase 3 Part B) | **Resource-indexed Primary_Unsafe_Sequence.** A process that fails twice waits in a min-heap on the resource it failed on, and is re-checked only when that resource suffices. **Proven bound: ≤ n(d+2) checks** | Adversarial chain at n = 6,400: **527.6× faster** and **999.9× fewer** decision comparisons. Tight c = 1 at n = 6,400: **114.7× faster** and **172× fewer** comparisons. Largest observed checks / n(d+2) = 0.993 |
| F5 | **No UNSAFE verdict.** Unsafe_Sequence only catches Maximum > Resource (lines 4–5); Primary_Unsafe_Sequence is re-queued forever (lines 44–47) | **Measured:** paper-literal DBDAA on an unsafe state does 204 / 1,104 / … / 1,000,104 comparisons under cycle caps of 10 … 100,000, and never terminates on its own (E2.4) | **Explicit termination proof.** A cycle end that wakes nobody means every remaining process has Need > Available on its parked resource → UNSAFE, reported with each blocked process's **resource and shortfall** | Correct verdict on all 15,231 unsafe states tested (Phase 4). n = 3,200 unsafe: 178.5 µs, against 512.1 µs for DBDAA with an exit and 216.4 µs for Classic (5.5) |
| F6 | Constants inside big-O, O(n(3d+2)/4) and O(n(d + d/2)) | Paper Table 9, p.16 | Method: the bound is stated as O(n·d·(c_check + log n)), with checks ≤ n(d+2) | — |
| F7 | Narrow evaluation: one size (n = 10, d = 5), three hand-made datasets, no wall-clock time | Paper p.8, Tables 2–4 and 8 | Method: random generators with a contention knob, n up to 6,400, d up to 64, wall-clock medians, three independent repeats (spread < 1%) | Phases 2–5 |

**Correction of the earlier session's conclusions** (`docs/01`, `docs/02`):
* The Table 8 count gaps were not caused by tie-breaking. They come from F1 and F2.
* The claim that "the sort is not the dominant cost" was wrong. It is 81–91% of DBDAA's extra time
  in the original code.
* `dbdaa.c` timings included a `printf`.
* `src_original/validation_screenshot.png` is not a genuine terminal capture.

---

## Benefits of our improved algorithm

DBDAA-WQ against DBDAA. Native build, d = 5, median times, mean of 5 instances
(`results/phase5/sweep.csv`) unless stated otherwise.

1. **No regression on the paper's own data.** On Tables 2–4 DBDAA-WQ produces DBDAA's exact safe
   sequences with exactly the same decision comparisons (10 / 38 / 84). Time is within noise:
   +4.5% / −3.7% / −0.9% at about 1 µs (5.1).
2. **2.6–3.3× faster in loose to high contention once n ≥ 3,200**, with identical comparison
   counts:

   | Regime | n = 3,200 | n = 6,400 |
   |---|---|---|
   | loose | 3.10× | 3.27× |
   | c = 0.25 | 2.94× | 3.13× |
   | moderate | 2.94× | 2.62× |
   | high | 2.77× | 3.15× |

   The gain is already 1.5–1.9× at n = 100 and grows with n, because the O(n log n) comparison
   sort is replaced by an O(n) radix sort.
3. **Orders of magnitude faster under tight contention** (c = 1):

   | n | Speed-up over DBDAA | Fewer decision comparisons |
   |---|---|---|
   | 100 | 3.3× | 2.6× |
   | 1,600 | 29.4× | 42× |
   | 6,400 | **114.7×** | **172×** |

   At n = 6,400: 2.36 ms against 270.4 ms.
4. **The adversarial worst case is removed.** DBDAA's Θ(n²) cycles become at most n(d+2) checks:

   | n | Speed-up over DBDAA | Fewer decision comparisons |
   |---|---|---|
   | 100 | 12.3× | 15.5× |
   | 6,400 | **527.6×** | **999.9×** |

   At n = 6,400: 1.9 ms against 1,004 ms.
5. **A correct UNSAFE verdict with diagnostics.** The paper's DBDAA never reports UNSAFE. DBDAA-WQ
   does, on all 15,231 unsafe test states, and names each blocked process, the resource it waits
   for and the shortfall. Example from 5.5: "P7 waits for R1 (needs 457, 456 free)". At
   n = 3,200 it is 2.9× faster than DBDAA with an exit added.
6. **Faster than Classic Banker's where Banker's is quadratic.**

   | Regime | DBDAA-WQ faster than Classic from | Speed-up at 6,400 |
   |---|---|---|
   | tight | n ≥ 100 | 107.8× |
   | adversarial | n ≥ 100 | 75.1× |
   | high | n ≥ 400 | 2.55× |
   | moderate | n ≥ 1,600 | 1.05× |

7. **Results are stable:** three independent runs agree within 1% in every regime (5.3).

### Where DBDAA-WQ does *not* improve (stated so the benefits are not over-read)
* **Loose contention:** Classic Banker's remains the fastest algorithm. DBDAA-WQ is 0.34× its
  speed (54.1 vs 159.4 µs at n = 3,200), although that is much better than DBDAA's 0.11×.
* **Very small n (n = 10):** DBDAA-WQ is 0.96–1.01× DBDAA in the c-regimes, so there is no gain.
  Classic is 3–9× faster than both.
* **Small tight chains:** at c = 1, n = 25, DBDAA-WQ needs 23% *more* decision comparisons than
  DBDAA (269 vs 219) because of its wake tests, but it is still 1.12× faster in time.
* **Many resource types:** DBDAA-WQ keeps DBDAA's paired check, so it inherits the O(d²) cost.
  At d = 64 it is only 1.08× faster than DBDAA, and both are about 113–122× slower than Classic
  (5.4). Replacing the check is measured in the ablation `abl_wq_simplecheck` and left as future
  work, since the scoped change was the queue discipline.
* **Not evaluated:** dynamic arrivals during a check (DBDAA's "real-time" claim) were not tested
  by the paper and are not tested here either.
