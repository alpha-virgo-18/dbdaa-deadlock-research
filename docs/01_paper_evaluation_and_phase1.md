# Paper evaluation and Phase 1 baseline

Paper under study (Tier 2): Zohora M.F., Farhin F., Kaiser M.S. *DBDAA: A real-time approach to
Dynamic Banker's Deadlock Avoidance Algorithm with optimized time complexity.* PLOS ONE 19(9):
e0310807, 2024. https://doi.org/10.1371/journal.pone.0310807 (open access, 18 pages; read in full).

Toolchain used in this session: `zig cc` 0.17.1 (clang-based C compiler, installed through pip
`ziglang`), `-O2 -std=c11`, Windows 11, x86-64.

---

## 1. Phase 1 result: reproduction of the paper's datasets

### 1.1 Original code (unchanged, from the zip): reruns reproduce the earlier summary

| Dataset | Classic full-scan | Classic fail-fast | DBDAA (orig. code) |
|---|---|---|---|
| Best (Table 2) | 85 | 60 | 10 |
| Average (Table 3) | 90 | 58 | 40 |
| Worst (Table 4) | 170 | 85 | 84 |

Raw output: `results/phase1/banker_classic_original.txt`, `results/phase1/dbdaa_original.txt`.

### 1.2 Discrepancies found in the earlier summary

1. **The safe sequences did not match in all three cases.** The summary said they did. That is
   true for DBDAA. For Classic Banker's, the original code's sequences for Table 2 and Table 3
   differ from the sequences the paper prints on p.14–15. Only Table 4 matched.
2. **The count gaps were not caused by tie-breaking.** The summary put the gaps (90 vs. 100,
   170 vs. 125, 40 vs. 36, 84 vs. 70) down to tie-breaking. They come from three unstated
   conventions in the paper. Section 1.3 identifies all three, and with them every number
   reproduces exactly.
3. **`dbdaa.c` timings are invalid.** `dbdaa_safety()` calls `printf("(resolved in N cycles)")`
   inside the region timed by `clock_gettime` (line 134, called between lines 143 and 145). The
   30.8 µs "best case" time is mostly console I/O. No timing from `dbdaa.c` can be reported.
4. **The `benchmark_scale.c` timing method can't support Finding B yet.** Each trial times one
   call that takes microseconds. The timed region includes `malloc`/`free`, and the result is the
   mean of 5 runs. Finding B (DBDAA slower in wall-clock time) has to be measured again before it
   goes into the report. Phase 3 does this.

### 1.3 Exact reproduction of all six Table 8 numbers (`src/phase1_reconcile.c`)

We stated two hypotheses about the paper's counting conventions and tested them.

**H1: the paper's Classic Banker's column uses the variant that restarts the scan at P1 after
every grant and compares all d resources of every process it visits.**

| Dataset | Paper | continue + fail-fast | continue + full-scan | restart + fail-fast | **restart + full-scan** |
|---|---|---|---|---|---|
| Best | 85 | 60 (seq differs) | 85 (seq differs) | 61 | **85, sequence exact** |
| Average | 100 | 58 (seq differs) | 90 (seq differs) | 60 | **100, sequence exact** |
| Worst | 125 | 85 | 170 | 72 | **125, sequence exact** |

**H1 is confirmed:** all three counts and all three safe sequences match exactly.

**H2: the paper counts the `||` test in Algorithm 1 line 24 with short-circuit semantics, and
Table 8 reports only the first cycle.**

| Dataset | Paper | Cycle 1 | Cycle 2 (re-checking Primary_Unsafe_Sequence) | **Full total** |
|---|---|---|---|---|
| Best | 10 | **10** | 0 | 10 |
| Average | 36 | **36** | 2 (P3, P7) | **38** |
| Worst | 70 | **70** | 14 (P6, P8) | **84** |

**H2 is confirmed:** the cycle-1 counts, cycle-1 Safe_Sequences and Primary_Unsafe_Sequences all
match p.15 exactly. Raw output: `results/phase1/reconcile.txt`.

---

## 2. Flaws in the paper, each backed by a page reference or a measurement

| # | Flaw | Evidence |
|---|---|---|
| **F1** | **Table 8 compares unequal amounts of work.** For Tables 3 and 4 the DBDAA numbers (36, 70) cover the first cycle only, which places 8 of 10 processes. The Classic numbers (100, 125) cover all 10. The paper says the deferred processes "are added back in the SRQ … after completion of one cycle" (p.15) but leaves those re-checks out of the count. | Phase 1 H2: finishing the sequence costs 38 and 84 comparisons, not 36 and 70 (+5.6% and +20%). |
| **F2** | **The two algorithms are counted differently.** DBDAA stops at the first failing test ("in the second comparison", p.12; "in the seventh comparison", p.14). Classic is charged all d comparisons for every process it visits, using the restart variant. | Phase 1 H1. With short-circuit counting for both, Classic needs 60/58/85 (continue) or 61/60/72 (restart). DBDAA's worst-case total is 84. **On Table 4 DBDAA is no better than a fail-fast Classic (84 vs. 85), and is worse than restart + fail-fast (84 vs. 72).** |
| **F3** | **The "comparison" metric leaves out the work DBDAA adds.** Each step of the safety check computes Max_Need = max over the unmarked Need[i,j] and Min_A = min over the unmarked Available[j] (Algorithm 1 lines 15–18). Each is an O(d) scan, but only the final `Max_Need ≤ Min_A` is counted. Sorting is assumed away: "non-consequential sorting time" (p.8). | Text of Algorithm 1 and p.8. Lower-bound argument: computing Max_Need already reads all n·d Need entries, and every completed process adds d values back to Available. So any execution costs Ω(n·d), and the O(n) best case (p.15, Table 9) only holds for the metric, not for running time. Phase 3 will measure this directly. |
| **F4** | **The worst-case bound covers only one cycle.** Table 9 gives O(n(d+d/2)), but re-checking Primary_Unsafe_Sequence can take up to n cycles when each cycle frees only one process. The real worst case is O(n²·d), the same order as Classic. | To be shown in Phase 2 with an adversarial "chain" generator. |
| **F5** | **DBDAA never reports an unsafe state.** Unsafe_Sequence only receives processes whose Maximum exceeds the total Resource (lines 4–5). Lines 44–47 put Primary_Unsafe_Sequence back into the SRQ every cycle with no "no progress" exit. A state that is actually unsafe loops forever and is never reported, yet detecting that state is the whole purpose of a Banker's safety algorithm. | Text of Algorithm 1 lines 44–50 and step 8 (p.7). Our implementation adds a no-progress exit, which is a documented deviation and also a fix. Phase 2 will demonstrate the loop. |
| **F6** | **The big-O expressions keep constants:** O(n(3d+2)/4) and O(n(d+d/2)). Both simplify to O(n·d). | Table 9, p.16. |
| **F7** | **The evaluation is narrow.** It uses one system size (n = 10, d = 5) and three hand-built datasets. No wall-clock times are reported, even though the paper claims "decreased prediction time" and lists its hardware (p.8). The "real-time" claim is never exercised: every arrival time AT is 0, and burst times BT play no part in the safety logic. No randomized or statistical tests. | p.8, Tables 2–4, Table 8. |
| F8 (minor) | The related-work citations are inconsistent: "Momotaz et al." is cited as [3] on p.3 (ref 3 is Li Y.) and as [4] elsewhere (ref 4 is Begum M. et al.). | p.3–4, reference list. |

Limitations of Classic Banker's that the paper states, and that DBDAA addresses (to be cited in
the "Tier 1 → Tier 2" half of Section 6): O(n²d) average and worst-case time (p.2); a static
process set (p.2); no diagnostic information when the state is unsafe (p.2); unsuitable for
real-time and dynamic use (p.2). DBDAA's answers are the SRQ ordering with the paired
Max_Need/Min_A check, the Primary_Unsafe_Sequence retry, and dynamic insertion into the ready
queue (p.3, p.6–7).

---

## 3. Feasibility, and where Tier 3 could go (hypotheses; Phase 3 decides)

The project is feasible, and the findings above make it stronger than the previous plan. Three
candidate directions follow from the evidence so far. **We have not chosen one.** Phase 3's
profiling picks one, as the professor requires.

* **A. Event-driven re-checks instead of cycle re-scans** (targets F4). DBDAA's paired check
  already knows *which* resource blocked a process (L1, L2 or L3). A deferred process could wait
  in a per-resource priority queue keyed by Need[i,L] and be re-checked only once Available[L]
  reaches that value. Each process can then be blocked at most d times, which gives
  O(n·d·(d + log n)) instead of O(n²·d). Related prior art to cite: Holt's O(m·n log n)
  safety-check algorithm (R.C. Holt, *Some Deadlock Properties of Computer Systems*, ACM
  Computing Surveys 4(3), 1972). Phase 4 must verify that citation.
* **B. A cheaper per-process check** (targets F3). Remove the repeated argmax/argmin scans that
  make each check O(d²) while counting only about 1.5·d "comparisons".
* **C. An explicit unsafe verdict** (targets F5). This is a correctness requirement in any case,
  and Tier 3 will include it whatever the main improvement turns out to be.
