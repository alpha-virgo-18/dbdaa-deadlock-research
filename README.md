# DBDAA deadlock-avoidance research (OS course project)

This is an evidence-based study of deadlock-avoidance safety algorithms in three tiers:

1. **Classic Banker's algorithm**: the textbook safety algorithm (Silberschatz et al.).
2. **DBDAA**: Zohora, M.F., Farhin, F., Kaiser, M.S. *DBDAA: A real-time approach to Dynamic
   Banker's Deadlock Avoidance Algorithm with optimized time complexity.* PLOS ONE 19(9):
   e0310807 (2024). https://doi.org/10.1371/journal.pone.0310807 (open access; the PDF is in
   `paper/`).
3. **Our own improvement over DBDAA**: chosen only after profiling (Phases 3–4).

Every claim in this project is backed by a citation or by a number measured with the code in
this repository.

## Build

The only requirements are Python and the Zig C toolchain, installed through pip.

```
pip install ziglang matplotlib
python -m ziglang cc -O2 -std=c11 -o build/phase1_reconcile.exe src/phase1_reconcile.c
build/phase1_reconcile.exe
python -m ziglang cc -O2 -std=c11 -o build/phase2_contention.exe src/phase2_contention.c
python -m ziglang cc -O2 -std=c11 -o build/phase3_profile.exe   src/phase3_profile.c
python -P analysis/charts_phase23.py     # charts + tables from the CSV results
python -m ziglang cc -O2 -std=c11 -o build/phase4_verify.exe src/phase4_verify.c   # Tier-3 verification
python -m ziglang cc -O2 -std=c11 -o build/phase4_select.exe src/phase4_select.c   # design selection
python -m ziglang cc -O2 -std=c11 -o build/phase5_benchmark.exe src/phase5_benchmark.c
build/phase5_benchmark.exe all            # paper | unsafe | dsweep | sweep | repeat
python -P analysis/charts_phase5.py
```

Each `src/phaseN_*.c` file is a standalone program and builds with the same command.

## Folder layout

| Path | Contents |
|---|---|
| `src_original/` | Code from the earlier work session, **unmodified** |
| `src/` | Code written in this study |
| `results/phaseN/` | Raw console output, CSV files and charts for each phase |
| `analysis/` | Python scripts that turn the CSV files into charts and tables |
| `scripts/` | Genuine console screenshot capture (`capture_console.ps1`, PrintWindow) |
| `docs/` | Write-ups for each phase |
| `paper/` | The DBDAA paper (CC-BY) and its extracted text |
| `PROJECT_STATE.md` | Phase status and handoff notes |

## Key results so far

### Phase 1: baseline reproduction
All six comparison counts in the paper's Table 8, and every printed safe sequence, reproduce
exactly. This required identifying the paper's unstated conventions:

| | Paper | Ours | Convention identified |
|---|---|---|---|
| Classic Banker's | 85 / 100 / 125 | **85 / 100 / 125** | restart the scan at P1 after every grant, compare all d resources |
| DBDAA | 10 / 36 / 70 | **10 / 36 / 70** | count the first cycle only, short-circuit the `||` test |

**Consequence:** Table 8 compares DBDAA's *first cycle*, which places only 8 of 10 processes in
the average and worst cases, with Classic's *complete* run. A complete DBDAA run needs
**10 / 38 / 84** comparisons. See `docs/01_paper_evaluation_and_phase1.md` for the paper's flaws
F1–F8.

### Phases 2–3: contention benchmark and profiling (`docs/02_phase2_phase3.md`)
* **New workload generator** with a contention knob c ∈ [0, 1], plus adversarial and unsafe
  generators. Classic's O(n²d) appears at c = 1: 4.47 M comparisons at n = 3,200.
* **DBDAA is slower than Classic in wall-clock time in all 45 (c, n) cells**, by 1.3–11.2×, even
  though it needs 5–10× fewer of the paper's "comparisons". Counting all comparisons, DBDAA does
  ≈ 22.6n against Classic's 5n in the loose regime.
* **Paper flaws demonstrated.** F4: on the adversarial chain DBDAA needs exactly n cycles and
  n(n+1)/2 checks. F5: paper-literal DBDAA never reports UNSAFE, and its work grows without bound.
* **The bottleneck is the queue discipline.**
  * The SRQ comparison sort is **62–79%** of DBDAA's time in loose and moderate contention, and
    **81–91%** of its extra time over Classic in the original code.
  * Blind cyclic re-checks are **88–99%** in tight contention.
  * DBDAA's check grows as O(d²): 85× slower than Classic at d = 64.

### Phase 4: our improvement, DBDAA-WQ (`docs/03_phase4_tier3_design.md`)
**One change to DBDAA's queue discipline:**
1. The SRQ (same order) is built with a linear-time radix sort instead of a comparison sort.
2. Primary_Unsafe_Sequence becomes resource-indexed. A process's first failure is retried
   exactly as in DBDAA; a process that fails again waits in a min-heap for the resource it
   failed on, and is re-queued only when that resource suffices.
3. An explicit UNSAFE verdict, with the blocked processes and their resources.

Properties:
* **Bound:** at most n(d+2) checks, against n(n+1)/2 for DBDAA.
* **Verification:** 50,000 states (15,231 unsafe), 0 failures against Classic as ground truth.
* **Paper's own datasets:** identical to DBDAA (sequences and 10/38/84 comparisons).

Measured at n = 3,200 against DBDAA:

| Regime | Speed-up |
|---|---|
| loose | 3.1× |
| moderate | 3.0× |
| high contention | 2.7× |
| tight | **58×** |
| adversarial | **273×** |

Classic Banker's is still the fastest in the loose regime, where DBDAA-WQ is 2.9× slower than it
(DBDAA was 9×).

### Phase 5: three-way benchmark (`docs/04_phase5_three_way_benchmark.md`)
Classic vs DBDAA vs DBDAA-WQ. Six regimes, n = 10 … 6,400, d = 2 … 64, unsafe states, paper
datasets, three independent repeats (spread < 1%), and genuine console screenshots in
`results/screenshots/`.

Speed-up of DBDAA-WQ over DBDAA:

| Regime | n = 3,200 | n = 6,400 |
|---|---|---|
| loose to high contention | 2.8–3.1× | 2.6–3.3× |
| tight chain | 57.6× | **114.7×** |
| adversarial | 272× | **528×** |

* Identical sequences and comparison counts on the paper's datasets.
* DBDAA-WQ beats Classic from n ≥ 100 (tight, adversarial), n ≥ 400 (high) and n ≥ 1,600
  (moderate).
* Classic stays fastest in the loose regime, where DBDAA-WQ runs at 0.34× its speed.

### Phase 6: the two required analysis sections (`docs/05_phase6_analysis.md`)
* **"Flaws in existing algorithms and how we fixed them"** covers Classic → DBDAA (C1–C4, cited
  to the paper and checked against our measurements) and DBDAA → DBDAA-WQ (F1–F7, each with
  evidence, fix and measured effect).
* **"Benefits of our improved algorithm"** gives every gain with a number and its regime, plus
  the regimes where DBDAA-WQ does *not* improve.

### Phase 7: demo (`docs/06_phase7_demo.md`)
**Deadlock avoidance lab**, a single-page web app: https://claude.ai/artifact/Vw3yakHFtHNRg2m343FEkm
(private until shared; also `web/index.html`, which works offline).
* It runs the **same `dl_core.c` compiled to WebAssembly**: a side-by-side safety check on the
  paper datasets or generated workloads, editable process tables, unsafe-state diagnostics,
  step-through playback, and interactive benchmark charts.

### Phase 8: final deliverables
| Deliverable | Where |
|---|---|
| Written report (follows the course's sample format) | `report/Project_Report_DBDAA-WQ.docx` and `.pdf`, 31 pages |
| Interactive demo | https://claude.ai/artifact/Vw3yakHFtHNRg2m343FEkm, or `web/index.html` |
| All code and results | this repository, or `OS_DeadlockProject_Huzaifa_Final.zip` (made by `scripts/package.py`, not committed) |

To rebuild the report: `npm install docx`, then `node report/make_report.js`. Open the result in Word
and update the table of contents, or let the PowerShell snippet in `PROJECT_STATE.md` do it and
export the PDF.

## Shared core
`src/dl_core.c` holds one freestanding implementation of every algorithm, with no `malloc` or
`printf`. It is compiled with operation counters (`*_cnt`) and without them (`*_fast`) from the
same source. Benchmarks, profiler and web demo all use it.

> Note on `src_original/validation_screenshot.png`: this image came from the earlier session.
> Its text does not match what the programs actually print: `dbdaa.c` never prints "safe seq
> matches paper exactly", and both programs print `Comparisons : N`. It is **not** a genuine
> terminal capture and is not used as evidence anywhere in this project.
