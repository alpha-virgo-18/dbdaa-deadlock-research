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
```

Each `src/phaseN_*.c` file is a standalone program and builds with the same command.

## Folder layout

| Path | Contents |
|---|---|
| `src_original/` | Code from the earlier work session, **unmodified** |
| `src/` | Code written in this study |
| `results/phaseN/` | Raw console output, CSV files and charts for each phase |
| `analysis/` | Python scripts that turn the CSV files into charts and tables |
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

## Shared core
`src/dl_core.c` holds one freestanding implementation of every algorithm, with no `malloc` or
`printf`. It is compiled with operation counters (`*_cnt`) and without them (`*_fast`) from the
same source. Benchmarks, profiler and web demo all use it.

> Note on `src_original/validation_screenshot.png`: this image came from the earlier session.
> Its text does not match what the programs actually print: `dbdaa.c` never prints "safe seq
> matches paper exactly", and both programs print `Comparisons : N`. It is **not** a genuine
> terminal capture and is not used as evidence anywhere in this project.
