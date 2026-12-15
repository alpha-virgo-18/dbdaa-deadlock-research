# Phase 5: three-way benchmark: Classic Banker's vs DBDAA vs DBDAA-WQ

Program: `src/phase5_benchmark.c`. Raw data: `results/phase5/*.csv` and `*_console.txt`. Tables:
`results/phase5_tables.md`. Charts: `results/phase5/charts/`.

The algorithms compared are:
* **Classic Banker's:** the textbook loop, stopping at the first failing resource.
* **DBDAA:** the faithful Algorithm 1 with a merge-sort SRQ, plus our no-progress exit, without
  which it never terminates on unsafe states.
* **DBDAA-WQ:** ours.

The method is the same as in Phases 2–3. Before any instance is timed, all three verdicts are
checked for agreement and every sequence is re-validated; the program aborts on any mismatch, and
none occurred.

## 5.1 The paper's own datasets (n = 10, d = 5)
| Dataset | Algorithm | Safe sequence | Decision cmp | All cmp | µs |
|---|---|---|---|---|---|
| Best (T2) | Classic | P7 P9 P10 P1 P2 P3 P4 P5 P6 P8 | 60 | 60 | 0.348 |
| | DBDAA | P10 P7 P9 P4 P2 P1 P5 P3 P6 P8 | 10 | 150 | 1.112 |
| | **DBDAA-WQ** | P10 P7 P9 P4 P2 P1 P5 P3 P6 P8 | **10** | 160 | 1.162 |
| Average (T3) | Classic | P4 P5 P6 P1 P2 P3 P8 P9 P10 P7 | 58 | 58 | 0.245 |
| | DBDAA | P4 P6 P5 P1 P2 P9 P8 P10 P3 P7 | 38 | 230 | 0.941 |
| | **DBDAA-WQ** | P4 P6 P5 P1 P2 P9 P8 P10 P3 P7 | **38** | 236 | 0.906 |
| Worst (T4) | Classic | P3 P2 P7 P4 P9 P1 P10 P5 P6 P8 | 85 | 85 | 0.341 |
| | DBDAA | P3 P2 P7 P4 P9 P1 P10 P5 P6 P8 | 84 | 292 | 1.066 |
| | **DBDAA-WQ** | P3 P2 P7 P4 P9 P1 P10 P5 P6 P8 | **84** | 298 | 1.056 |

DBDAA-WQ is **identical to DBDAA** on the paper's data: the same safe sequences and the same
decision comparisons. Time differs by +4.5%, −3.7% and −0.9%, which is noise at about 1 µs.
Classic is the fastest of the three at n = 10.

## 5.2 Contention sweep: c ∈ {0, 0.25, 0.5, 0.75, 1} plus the adversarial chain, n = 10 … 6,400
Charts: `p5_time_vs_n.png`, `p5_cmp_vs_n.png`, `p5_totalops_vs_n.png`, `p5_speedup.png`.

Speed-up of DBDAA-WQ over DBDAA (ratio of median times; values above 1 mean DBDAA-WQ is faster):

| Regime | n=10 | 100 | 400 | 1,600 | 3,200 | 6,400 |
|---|---|---|---|---|---|---|
| loose (c = 0) | 0.96× | 1.84× | 2.28× | 2.77× | 3.10× | 3.27× |
| c = 0.25 | 1.00× | 1.92× | 2.11× | 2.61× | 2.94× | 3.13× |
| moderate (c = 0.5) | 1.00× | 1.76× | 2.13× | 2.45× | 2.94× | 2.62× |
| high (c = 0.75) | 0.99× | 1.54× | 1.70× | 2.49× | 2.77× | 3.15× |
| tight chain (c = 1) | 1.01× | 3.30× | 9.07× | 29.44× | 57.59× | **114.66×** |
| adversarial chain | 1.51× | 12.25× | 37.38× | 138.41× | 271.96× | **527.56×** |

Ratio of decision comparisons, DBDAA ÷ DBDAA-WQ:

| Regime | n=10 | 25 | 100 | 1,600 | 6,400 |
|---|---|---|---|---|---|
| c = 0 … 0.75 | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| tight chain (c = 1) | 0.98 | **0.81** | 2.62 | 41.99 | **172.22** |
| adversarial chain | 1.59 | 3.83 | 15.51 | 249.87 | **999.87** |

At c = 1, n = 25, DBDAA-WQ needs 269 decision comparisons against DBDAA's 219. That is 23% more,
caused by its end-of-cycle wake tests, and it is the only case in the sweep where DBDAA-WQ needs
more decision comparisons than DBDAA. It is still 1.12× faster in time there.

Against Classic Banker's, DBDAA-WQ is faster from:

| Regime | DBDAA-WQ faster than Classic from | Speed-up at 6,400 |
|---|---|---|
| tight chain | n ≥ 100 | 107.8× |
| adversarial | n ≥ 100 | 75.1× |
| high (c = 0.75) | n ≥ 400 | 2.55× |
| moderate (c = 0.5) | n ≥ 1,600 | 1.05× |
| loose (c = 0) and c = 0.25 | never | 0.34× and 0.72× (Classic is faster) |

## 5.3 Repeatability (`repeat.csv`)
Three independent process runs, n = 3,200, 3 instances each. Speed-up of DBDAA-WQ:

| Regime | vs DBDAA, min–max | vs Classic, min–max |
|---|---|---|
| loose | 3.09–3.11× | 0.34–0.34× |
| moderate | 2.96–2.98× | 1.26–1.26× |
| high | 2.94–2.97× | 2.47–2.49× |
| tight | 57.23–57.48× | 50.31–50.67× |
| adversarial | 268.27–269.52× | 38.20–38.52× |

The spread is below 1% in every regime.

## 5.4 Number of resource types (`dsweep.csv`, `p5_dsweep.png`), n = 400
* **Full-path workload:** DBDAA-WQ is faster than DBDAA at every d (2.36× at d = 2, 1.08× at
  d = 64). Both grow as O(d²), because DBDAA-WQ keeps DBDAA's paired check. At d = 64 both are
  about 113–122× slower than Classic (2,796 / 3,017 µs vs 24.7 µs).
* **Dependency workload, c = 0.5:** DBDAA-WQ is 1.3–2.4× faster than DBDAA, and 1.7–2.4× slower
  than Classic.

## 5.5 Unsafe states (`unsafe.csv`)
| n | blocked | Classic µs | DBDAA µs | DBDAA-WQ µs | Diagnostics |
|---|---|---|---|---|---|
| 100 | 5 | 3.45 | 10.26 | 6.53 | Classic: none. DBDAA: process list. **DBDAA-WQ: process + blocking resource + shortfall** |
| 1,000 | 50 | 55.71 | 135.81 | 55.82 | as above |
| 3,200 | 160 | 216.43 | 512.12 | **178.51** | as above |

All three give the same verdict and place the same processes. "DBDAA" in this table includes our
no-progress exit; the paper-literal algorithm never terminates on these states (Phase 2, E2.4).

## 5.6 Screenshots
Genuine captures of a Windows console window running the commands are in
`results/screenshots/`. They are taken with `scripts/capture_console.ps1`, which uses the Win32
`PrintWindow` API on the console window.
