/*
 * dl_core.h - shared deadlock-avoidance safety-check core
 * Project: OS Research Project - Deadlock Avoidance (Huzaifa, BSSE)
 *
 * One implementation of every algorithm, used by ALL benchmarks, the profiler
 * and the WebAssembly demo, so every number in the report comes from the same
 * code that the demo runs.
 *
 * Design rules
 *   - freestanding C: no libc calls (no malloc/printf) -> compiles to WASM too
 *   - caller provides a workspace of dl_ws_ints(n,d) ints, so no allocation
 *     ever happens inside a timed region
 *   - input is the textbook state (Need, Allocation, Available), row-major
 *   - dl_core.c is compiled twice: once with operation counters
 *     (suffix _cnt) and once without (suffix _fast, used for wall-clock timing)
 */
#ifndef DL_CORE_H
#define DL_CORE_H

typedef struct {
    int n, d;
    const int *need;   /* n*d, Need[i][j] = Maximum[i][j] - Allocation[i][j] */
    const int *alloc;  /* n*d, Allocation[i][j]                              */
    const int *avail;  /* d,   Available[j]                                  */
} dl_instance;

typedef struct {
    long long decision_cmp; /* need-vs-available comparisons that decide safety
                               (the metric the DBDAA paper counts)              */
    long long scan_cmp;     /* comparisons spent computing Max_Need / Min_A     */
    long long sort_cmp;     /* comparisons spent sorting the ready queue (SRQ)  */
    long long struct_cmp;   /* comparisons inside data structures (heap sifts)  */
    long long checks;       /* per-process safety checks performed              */
    long long cycles;       /* passes (Classic) / cycles (DBDAA) / 1 (Tier-3)   */
    long long wakeups;      /* Tier-3: blocked processes woken for a re-check   */
    long long aux_ops;      /* non-comparison key operations (radix-sort passes,
                               max-key scan) - counted so no work is hidden     */
} dl_stats;

/* DBDAA option: how the SRQ is sorted */
enum { DL_SORT_INSERTION = 0, DL_SORT_MERGE = 1, DL_SORT_NONE = 2, DL_SORT_RADIX = 3 };

/* Tier-3 option: which per-process check to run */
enum { DL_CHECK_DBDAA = 0, DL_CHECK_SIMPLE = 1 };

/* Tier-3 option: initial order of the ready queue */
enum { DL_ORDER_ARRIVAL = 0, DL_ORDER_SRQ = 1 };

/* Tier-3 option: when parked processes are re-queued */
enum { DL_WAKE_CYCLE = 0, DL_WAKE_EAGER = 1 };

/* trace events (only emitted by a build compiled with DL_TRACE=1, used by
 * the web demo's step-through; benchmark builds compile them out) */
enum { DL_EV_CYCLE = 1, DL_EV_OK = 2, DL_EV_FAIL = 3, DL_EV_RETRY = 4, DL_EV_PARK = 5, DL_EV_WAKE = 6 };

/* number of ints the caller must provide as workspace */
static inline long dl_ws_ints(int n, int d) { return (long)(d + 8) * n + 6L * d + 272; }

#endif
