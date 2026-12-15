# PROJECT STATE / HANDOFF (living document, updated after every phase)

Use this file as the master prompt if work continues in a new chat: paste it in with the project
folder and say "continue from the next open phase".

## Project
This is an OS course research project on deadlock avoidance by Huzaifa (BSSE). The instructor
permits AI use. Every claim needs a citation or a benchmark number measured in this project.

* Tier 1: Classic Banker's safety algorithm (Silberschatz).
* Tier 2: DBDAA. Zohora, Farhin & Kaiser, PLOS ONE 19(9):e0310807 (2024). The PDF is in `paper/`.
* Tier 3: our own scoped improvement over DBDAA. Phase 3's profiling evidence decides what it is.

The professor's two questions: (1) What does our improvement measurably gain? (2) What were the
flaws of Tier 1 and Tier 2, and how does each tier fix them?

## Folder layout
* `src_original/`: the code from the zip, **never modified**.
* `src/`: new code in this session.
* `build/`: compiled .exe files, made with `python -m ziglang cc -O2 -std=c11`.
* `results/phaseN/`: raw terminal output, CSV files, charts.
* `docs/`: write-ups. `01_paper_evaluation_and_phase1.md` covers the paper flaws F1–F8 and the
  Phase 1 results.
* `paper/`: the paper PDF and its extracted text.

## Phase status
* [x] **Phase 1, baseline.** All 6 Table 8 numbers and all sequences reproduce exactly
  (`src/phase1_reconcile.c`). Classic = restart-at-P1 + full-scan (85/100/125). DBDAA = Table 8
  counts cycle 1 only, with short-circuit counting (10/36/70). The full DBDAA totals are 10/38/84.
  The previous summary's "exact sequence match" and "tie-breaking" explanations were corrected.
  `dbdaa.c` timing is invalid because of a printf inside the timed region.
* [x] **Phase 2** (`docs/02_phase2_phase3.md`). Dependency-contention generator with knob c.
  * The sweep covers c ∈ {0, .25, .5, .75, 1} × n ∈ {10 … 3,200}. Classic's O(n²d) appears at
    c = 1.
  * DBDAA is slower than Classic in wall-clock time in all 45 cells (1.3–11.2×).
  * Adversarial chain: DBDAA needs n cycles and n(n+1)/2 checks (F4).
  * Paper-literal DBDAA never reports UNSAFE (F5).
  * 20,000-state differential test: 0 failures.
* [x] **Phase 3.**
  * The SRQ sort is 62–79% of DBDAA's time in loose and moderate contention, and 81–91% of its
    extra time over Classic in the original code. The previous session's "sort is not the cause"
    was wrong.
  * Blind re-check cycles are 88–99% in tight contention.
  * The paired check is O(d²): 85× slower than Classic at d = 64.
  * Bottleneck = DBDAA's queue discipline.
* [x] **Phase 4** (`docs/03_phase4_tier3_design.md`). Tier 3 = **DBDAA-WQ**: SRQ via radix sort,
  plus a resource-indexed Primary_Unsafe_Sequence with a second chance, plus an explicit UNSAFE
  verdict.
  * Four design iterations, each driven by measurement: v1 eager, v2 cycle wake, v3 lazy heap,
    v4 second chance (final). Ablations remain in the code: `abl_*`.
  * Bound: ≤ n(d+2) checks.
  * Verification: 50,000-state test, 0 failures.
  * Paper datasets identical to DBDAA.
  * At n = 3,200, faster than DBDAA by 3.1× / 3.0× / 2.7× / 58× / 273× (loose / moderate / high /
    tight / adversarial). Classic is still fastest in the loose regime.
  * Code: `dl_tier3()` in `src/dl_core.c`. Algorithm ids: `A_TIER3` and ablations `A_WQ_EAGER`,
    `A_WQ_ARRIVAL`, `A_DBDAA_RADIX`, `A_DBDAA_NOSORT`, `A_TIER3_SIMPLE` (`src/algs.h`).
* [x] **Phase 5** (`docs/04_phase5_three_way_benchmark.md`). Program `src/phase5_benchmark.c` (modes paper,
  unsafe, dsweep, sweep, repeat).
  * DBDAA-WQ against DBDAA at n = 6,400: 2.6–3.3× (loose to high), 114.7× (tight), 527.6×
    (adversarial). At n = 3,200: 2.8–3.1×, 57.6× and 272×.
  * Identical to DBDAA on the paper datasets.
  * Repeats agree within 1%.
  * Classic is still fastest in the loose regime (WQ runs at 0.34× its speed) and at large d.
  * Screenshots: `results/screenshots/s1..s6`, genuine PrintWindow captures.
* [x] **Phase 6** (`docs/05_phase6_analysis.md`). The two sections are written with exact headings:
  * "Flaws in existing algorithms and how we fixed them", covering Classic → DBDAA C1–C4 and
    DBDAA → DBDAA-WQ F1–F7.
  * "Benefits of our improved algorithm", with numbers per regime plus the limits.
* [x] **Phase 7** (`docs/06_phase7_demo.md`). Web app "Deadlock avoidance lab": https://claude.ai/artifact/Vw3yakHFtHNRg2m343FEkm
  * Artifact slug `ea4be13b-04b5-4b5e-a8e4-7e30073e376e`. Rebuild with `python -P web/build_web.py`,
    then republish `web/index.html`.
  * It runs `dl_core.c` compiled to WASM (`src/wasm_api.c`); trace hooks are compiled out of the
    benchmark builds.
* [ ] Phase 8: report, demo, final code zip.

## Fair-comparison rules adopted (keep them consistent)
* Report both counting conventions: the paper's (full-scan Classic, short-circuit DBDAA) and an
  equal one (both short-circuit).
* Every DBDAA count is a **complete** run: all cycles until every process is placed, or until a
  cycle makes no progress, which means "UNSAFE".
* Wall-clock timing: repeat ≥1000 times per instance and report median and IQR. Inputs are
  allocated before the timer starts. Run the algorithms in interleaved order.
