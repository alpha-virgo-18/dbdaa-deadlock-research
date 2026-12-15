# Phase 7: the demo (web app)

**Live page:** "Deadlock avoidance lab" on claude.ai: https://claude.ai/artifact/Vw3yakHFtHNRg2m343FEkm
It is private to the owner until shared from its page. The file is `web/index.html`, a single
self-contained page that also opens offline.

## What it is
A small OS resource-manager simulator, framed as a demonstration layer. The research numbers come
from the native benchmarks, not from this page.

* **Simulator.** Load the paper's three datasets or a generated workload (loose / moderate /
  tight / adversarial / unsafe; n up to 6,400, d up to 16, any seed), or edit Allocation, Maximum
  and Total directly (up to 30 processes). Run the three safety checks side by side and compare:
  verdict, safe sequence, decision comparisons, all comparisons, checks, cycles and browser time.
* **Diagnostics.** On an unsafe state, Classic only says "unsafe", DBDAA lists its
  Primary_Unsafe_Sequence, and DBDAA-WQ names each blocked process, the resource it waits for and
  the shortfall.
* **Step-through** (n ≤ 80). Event-by-event playback of each algorithm, showing the Available
  vector, each process's state (done / deferred / parked on Rk), and the event log.
* **Benchmark results.** Interactive charts of the Phase 5 data (hover for values), all six
  regimes, the d-sweep, the paper datasets and the repeatability table.
* **Flaws and fixes / Method.** The Phase 6 tables and the measurement method.

## Why the demo is trustworthy
* The algorithms are **the same C source** (`src/dl_core.c`) compiled to WebAssembly by
  `src/wasm_api.c` (`zig cc -target wasm32-freestanding`). No JavaScript re-implementation exists.
* The trace hooks used by the step-through sit inside `#if DL_TRACE` blocks and compile to
  nothing in the benchmark builds. After adding them, `phase4_verify` still reports 0 failures on
  50,000 states, and the unsafe-state counts are identical (screenshots s3 and s5).
* Checked in a browser on 2026-12-16:
  * On the paper's worst case, the page shows Classic 85 / DBDAA 84 / DBDAA-WQ 84 decision
    comparisons with identical safe sequences, the same as the native run.
  * The WebAssembly generator reproduces the native instances exactly: on the native unsafe
    instance (n = 100, seed 31100) it counts 829 / 133 / 139, as the native benchmark does.
  * Every sequence is re-validated in the page.

## Build
```
python -P analysis/charts_phase5.py    # writes web/results_data.json
python -P web/build_web.py             # compiles the wasm, writes web/index.html
```
Screenshots rendered by headless Microsoft Edge: `results/screenshots/demo_lab.png`,
`demo_results.png`, `demo_findings.png`.
