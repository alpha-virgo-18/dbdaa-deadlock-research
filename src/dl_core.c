/*
 * dl_core.c - algorithm implementations (see dl_core.h)
 *
 * This file is meant to be #included (not compiled on its own) after defining
 *   DL_SUFFIX  : name suffix for every function, e.g. _cnt or _fast
 *   DL_COUNT   : 1 to compile operation counters in, 0 to compile them out
 * It has no include guard on purpose so it can be included twice.
 *
 * Algorithms
 *   classic  - Banker's safety algorithm (Silberschatz, Operating System
 *              Concepts, ch. "Deadlocks", safety algorithm).
 *   dbdaa    - DBDAA safety check, Algorithm 1 of Zohora, Farhin & Kaiser,
 *              PLOS ONE 19(9):e0310807 (2024), reproduced faithfully.
 *   tier3    - our improvement (added in Phase 4; see section at the bottom).
 */
#include "dl_core.h"

#define DL_CAT2(a, b) a##b
#define DL_CAT(a, b) DL_CAT2(a, b)
#define FN(name) DL_CAT(name, DL_SUFFIX)

#undef TRC
#if DL_TRACE
#define TRC(ev, a, b) dl_trace_event((ev), (a), (b))
#else
#define TRC(ev, a, b) ((void)0)
#endif

#undef CNT
#if DL_COUNT
#define CNT(field, x) (st->field += (x))
#else
#define CNT(field, x) ((void)st)
#endif

static void FN(dl_stats_zero)(dl_stats *st)
{
    if (!st) return;
    st->decision_cmp = st->scan_cmp = st->sort_cmp = st->struct_cmp = 0;
    st->checks = st->cycles = st->wakeups = st->aux_ops = 0;
}

/* ===================================================================== */
/* Tier 1: Classic Banker's safety algorithm                             */
/*   restart   = 0: keep scanning after a grant (textbook loop)          */
/*             = 1: restart the scan at P1 after every grant (the variant */
/*                  that reproduces the paper's Table 8 exactly)          */
/*   fail_fast = 1: stop comparing a process at its first failing         */
/*                  resource; 0: always compare all d (paper's counting)  */
/* ===================================================================== */
int FN(dl_classic)(const dl_instance *in, int *ws, int restart, int fail_fast,
                   dl_stats *st, int *seq, int *seq_len)
{
    const int n = in->n, d = in->d;
    int *work = ws;
    int *finish = ws + d;
    FN(dl_stats_zero)(st);
    for (int j = 0; j < d; j++) work[j] = in->avail[j];
    for (int i = 0; i < n; i++) finish[i] = 0;

    int done = 0, progress = 1;
#if DL_TRACE
    int tcyc = 0;
#endif
    while (progress && done < n) {
        progress = 0;
        CNT(cycles, 1);
#if DL_TRACE
        TRC(DL_EV_CYCLE, ++tcyc, 0);
#endif
        for (int i = 0; i < n; i++) {
            if (finish[i]) continue;
            const int *nd = in->need + (long)i * d;
            int ok = 1;
            CNT(checks, 1);
#if DL_TRACE
            int fj = -1;
            for (int j = 0; j < d; j++) {
                CNT(decision_cmp, 1);
                if (nd[j] > work[j]) { ok = 0; if (fj < 0) fj = j; if (fail_fast) break; }
            }
            TRC(ok ? DL_EV_OK : DL_EV_FAIL, i, fj);
#else
            for (int j = 0; j < d; j++) {
                CNT(decision_cmp, 1);
                if (nd[j] > work[j]) { ok = 0; if (fail_fast) break; }
            }
#endif
            if (ok) {
                const int *al = in->alloc + (long)i * d;
                for (int j = 0; j < d; j++) work[j] += al[j];
                finish[i] = 1;
                seq[done++] = i;
                progress = 1;
                if (restart) break;
            }
        }
    }
    *seq_len = done;
    return done == n;
}

/* ===================================================================== */
/* Tier 2: DBDAA (Zohora et al. 2024, Algorithm 1)                       */
/* ===================================================================== */

/* Per-process safety check: Algorithm 1 lines 13-41.
 * Counting follows the paper exactly (short-circuit on line 24), which
 * reproduces the paper's Table 6/7 per-process counts (Phase 1, H2).      */
/* Returns -1 if the process can finish now (Need <= Available in every
 * resource), otherwise the index of the resource on which DBDAA's check
 * failed (L1, L2 or L3).  The decision logic and the counting are exactly
 * Algorithm 1's; only the failing location is reported instead of discarded. */
static inline __attribute__((always_inline)) int FN(dbdaa_check_res)(const int *nd, const int *av, int *marked,
                                                                     int d, dl_stats *st)
{
    for (int j = 0; j < d; j++) marked[j] = 0;
    const int half = d / 2;
    for (int k = 1;; k++) {
        if (k <= half) {
            /* lines 15-18: Max_Need over unmarked Need, Min_A over unmarked Available */
            int L1 = -1, L2 = -1, mx = 0, mn = 0;
            for (int j = 0; j < d; j++) {
                if (marked[j]) continue;
                if (L1 < 0) { L1 = L2 = j; mx = nd[j]; mn = av[j]; continue; }
                CNT(scan_cmp, 2);
                if (nd[j] > mx) { mx = nd[j]; L1 = j; }
                if (av[j] < mn) { mn = av[j]; L2 = j; }
            }
            CNT(decision_cmp, 1);                  /* line 19: Max_Need <= Min_A ? */
            if (mx <= mn) return -1;
            CNT(decision_cmp, 1);                  /* line 24 (first operand)      */
            if (nd[L1] > av[L1]) return L1;
            CNT(decision_cmp, 1);                  /* line 24 (second operand)     */
            if (nd[L2] > av[L2]) return L2;
            /* line 27. L1 != L2 always holds here: if L1 == L2 then
             * mx = nd[L1] > mn = av[L1] and line 24 already returned.    */
            marked[L1] = 1;
            marked[L2] = 1;
        } else {
            int L3 = -1;                           /* lines 31-38 */
            for (int j = 0; j < d; j++) if (!marked[j]) { L3 = j; break; }
            if (L3 < 0) return -1;
            CNT(decision_cmp, 1);
            return nd[L3] <= av[L3] ? -1 : L3;
        }
    }
}

static int FN(dbdaa_check)(const int *nd, const int *av, int *marked, int d, dl_stats *st)
{
    return FN(dbdaa_check_res)(nd, av, marked, d, st) < 0;
}

static void FN(sort_insertion)(int *a, int n, const int *key, dl_stats *st)
{
    for (int x = 1; x < n; x++) {
        int v = a[x], kv = key[v], y = x - 1;
        while (y >= 0) {
            CNT(sort_cmp, 1);
            if (key[a[y]] <= kv) break;            /* stable */
            a[y + 1] = a[y];
            y--;
        }
        a[y + 1] = v;
    }
}

/* stable bottom-up merge sort of index array a[] by key[], tmp = scratch */
static void FN(sort_merge)(int *a, int *tmp, int n, const int *key, dl_stats *st)
{
    int *src = a, *dst = tmp;
    for (int w = 1; w < n; w *= 2) {
        for (int lo = 0; lo < n; lo += 2 * w) {
            int mid = lo + w < n ? lo + w : n;
            int hi = lo + 2 * w < n ? lo + 2 * w : n;
            int i = lo, j = mid, k = lo;
            while (i < mid && j < hi) {
                CNT(sort_cmp, 1);
                if (key[src[j]] < key[src[i]]) dst[k++] = src[j++];
                else dst[k++] = src[i++];
            }
            while (i < mid) dst[k++] = src[i++];
            while (j < hi) dst[k++] = src[j++];
        }
        int *t = src; src = dst; dst = t;
    }
    if (src != a) for (int i = 0; i < n; i++) a[i] = src[i];
}

/* stable LSD radix sort (base 256) of index array a[] by key[] - linear
 * time, no comparisons; produces exactly the same order as any other
 * stable ascending sort, i.e. exactly DBDAA's SRQ.  cnt = 256 ints.      */
static void FN(sort_radix)(int *a, int *tmp, int n, const int *key, int *cnt, dl_stats *st)
{
    if (n < 2) return;
    int mn = key[a[0]], mx = key[a[0]];
    for (int i = 1; i < n; i++) {
        int k = key[a[i]];
        if (k < mn) mn = k;
        if (k > mx) mx = k;
    }
    CNT(aux_ops, n);
    unsigned range = (unsigned)mx - (unsigned)mn;
    int *src = a, *dst = tmp;
    for (int shift = 0; shift < 32 && (range >> shift) != 0; shift += 8) {
        for (int b = 0; b < 256; b++) cnt[b] = 0;
        for (int i = 0; i < n; i++) cnt[(((unsigned)key[src[i]] - (unsigned)mn) >> shift) & 255]++;
        int sum = 0;
        for (int b = 0; b < 256; b++) { int c = cnt[b]; cnt[b] = sum; sum += c; }
        for (int i = 0; i < n; i++) dst[cnt[(((unsigned)key[src[i]] - (unsigned)mn) >> shift) & 255]++] = src[i];
        CNT(aux_ops, 2L * n);
        int *t = src; src = dst; dst = t;
    }
    if (src != a) for (int i = 0; i < n; i++) a[i] = src[i];
}

/*
 * dl_dbdaa
 *   sort_kind  : DL_SORT_INSERTION (as in our original code) or DL_SORT_MERGE
 *   cycle_cap  : 0  -> stop when a whole cycle makes no progress and report
 *                      UNSAFE (OUR documented deviation - the paper has no
 *                      such exit, see flaw F5)
 *                >0 -> paper-literal: Primary_Unsafe_Sequence is put back in
 *                      the SRQ every cycle (lines 44-47) until the queue is
 *                      empty or cycle_cap cycles have run
 *   pus/pus_len: processes left in Primary_Unsafe_Sequence at the end
 * returns 1 if every process was placed in Safe_Sequence
 */
int FN(dl_dbdaa)(const dl_instance *in, int *ws, int sort_kind, long long cycle_cap,
                 dl_stats *st, int *seq, int *seq_len, int *pus, int *pus_len)
{
    const int n = in->n, d = in->d;
    int *av = ws;
    int *maxneed = av + d;
    int *q = maxneed + n;
    int *nq = q + n;
    int *tmp = nq + n;
    int *marked = tmp + n;
    int *cnt = marked + d;
    FN(dl_stats_zero)(st);

    for (int j = 0; j < d; j++) av[j] = in->avail[j];
    /* line 9: Max_Need of every process */
    for (int i = 0; i < n; i++) {
        const int *nd = in->need + (long)i * d;
        int mx = nd[0];
        for (int j = 1; j < d; j++) { CNT(scan_cmp, 1); if (nd[j] > mx) mx = nd[j]; }
        maxneed[i] = mx;
        q[i] = i;
    }
    /* line 10: SRQ = RQ sorted ascending by Max_Need */
    if (sort_kind == DL_SORT_INSERTION) FN(sort_insertion)(q, n, maxneed, st);
    else if (sort_kind == DL_SORT_MERGE) FN(sort_merge)(q, tmp, n, maxneed, st);
    else if (sort_kind == DL_SORT_RADIX) FN(sort_radix)(q, tmp, n, maxneed, cnt, st); /* ablation */
    /* DL_SORT_NONE: ablation only - arrival order, no SRQ */

    int qn = n, done = 0;
    long long cyc = 0;
    while (qn > 0) {
        cyc++;
        CNT(cycles, 1);
        TRC(DL_EV_CYCLE, (int)cyc, 0);
        int nn = 0, progressed = 0;
        for (int x = 0; x < qn; x++) {
            int i = q[x];
            CNT(checks, 1);
#if DL_TRACE
            const int Lt = FN(dbdaa_check_res)(in->need + (long)i * d, av, marked, d, st);
            TRC(Lt < 0 ? DL_EV_OK : DL_EV_FAIL, i, Lt);
            if (Lt < 0) {
#else
            if (FN(dbdaa_check)(in->need + (long)i * d, av, marked, d, st)) {
#endif
                const int *al = in->alloc + (long)i * d;        /* line 43 */
                for (int j = 0; j < d; j++) av[j] += al[j];
                seq[done++] = i;
                progressed = 1;
            } else {
                nq[nn++] = i;                                   /* line 25/36 */
            }
        }
        int *t = q; q = nq; nq = t;
        qn = nn;
        if (qn == 0) break;
        if (cycle_cap == 0) { if (!progressed) break; }       /* our fix (F5) */
        else if (cyc >= cycle_cap) break;                      /* literal mode  */
    }
    for (int x = 0; x < qn; x++) pus[x] = q[x];
    *pus_len = qn;
    *seq_len = done;
    return done == n;
}

/* ===================================================================== */
/* Independent validator: is seq[0..len) a valid (partial) safe sequence? */
/* ===================================================================== */
int FN(dl_validate)(const dl_instance *in, const int *seq, int len, int *ws)
{
    const int n = in->n, d = in->d;
    int *work = ws, *seen = ws + d;
    for (int j = 0; j < d; j++) work[j] = in->avail[j];
    for (int i = 0; i < n; i++) seen[i] = 0;
    for (int k = 0; k < len; k++) {
        int i = seq[k];
        if (i < 0 || i >= n || seen[i]) return 0;
        seen[i] = 1;
        for (int j = 0; j < d; j++) if (in->need[(long)i * d + j] > work[j]) return 0;
        for (int j = 0; j < d; j++) work[j] += in->alloc[(long)i * d + j];
    }
    return 1;
}

/* ===================================================================== */
/* Tier 3 (our improvement): DBDAA-WQ = DBDAA with a resource-indexed     */
/* Primary_Unsafe_Sequence ("wait queues").                               */
/*                                                                        */
/* ONE change to DBDAA: its queue discipline.  Phase 3 measured the two   */
/* parts of that discipline as DBDAA's bottlenecks:                       */
/*   B1  the SRQ comparison sort: 62-79% of DBDAA's time in loose and     */
/*       moderate contention (81-91% of DBDAA's extra time over Classic  */
/*       in the original code);                                           */
/*   B2  the blind re-check of the whole Primary_Unsafe_Sequence every    */
/*       cycle: 88-99% of DBDAA's time in tight contention, Theta(n^2)    */
/*       checks on the adversarial chain.                                 */
/* DBDAA-WQ keeps DBDAA's SRQ order, its per-process check and its cycle  */
/* structure, and changes only how the queues are managed:                */
/*   (1) the SRQ (ascending Max_Need, stable) is built with a linear-time */
/*       radix sort instead of a comparison sort  -> same order as DBDAA  */
/*   (2) a process's FIRST failure is handled exactly like DBDAA: it is   */
/*       re-checked in the next cycle (this keeps DBDAA's cheap cascade   */
/*       when one late release unblocks many processes).  A process that  */
/*       fails AGAIN remembers the resource L it failed on (the L1/L2/L3  */
/*       DBDAA's check already computes) and is never blindly re-checked: */
/*       at the cycle end it is re-queued only if Need[i][L] <=           */
/*       Available[L] (one comparison), otherwise it is parked in a       */
/*       min-heap for L keyed by Need[i][L], and at every later cycle end */
/*       only heap entries whose threshold is met are re-queued.          */
/*                                                                        */
/* Bound: Available only grows, so once Need[i][L] <= Available[L] the    */
/* process never fails on L again.  Every failure after the first is      */
/* followed by a wake-up on a resource that then stays satisfied, so a    */
/* process fails at most d+1 times -> at most n(d+2) checks in total      */
/* (DBDAA: up to n(n+1)/2 on the adversarial chain).                      */
/* Termination: a cycle end that re-queues nobody means every remaining   */
/* process has Need > Available on its parked resource -> UNSAFE, and the */
/* blocked processes are reported with their resource (fixes flaw F5).    */
/*                                                                        */
/* Ablation switches (for the evaluation only):                           */
/*   order = DL_ORDER_ARRIVAL : no SRQ at all                             */
/*   check = DL_CHECK_SIMPLE  : plain componentwise check                 */
/*   wake  = DL_WAKE_EAGER    : push to the heap at once and test the     */
/*                              queues after every release (our first     */
/*                              design; Phase 4 measured it slower in     */
/*                              moderate/high contention)                 */
/* ===================================================================== */
static inline __attribute__((always_inline)) int FN(simple_check_res)(const int *nd, const int *av, int d,
                                                                      dl_stats *st)
{
    for (int j = 0; j < d; j++) {
        CNT(decision_cmp, 1);
        if (nd[j] > av[j]) return j;
    }
    return -1;
}

static void FN(heap_push)(int *h, int *sz, int pid, const int *need, int d, int L, dl_stats *st)
{
    int x = (*sz)++;
    const int key = need[(long)pid * d + L];
    while (x > 0) {
        int p = (x - 1) / 2;
        CNT(struct_cmp, 1);
        if (need[(long)h[p] * d + L] <= key) break;
        h[x] = h[p];
        x = p;
    }
    h[x] = pid;
}

static int FN(heap_pop)(int *h, int *sz, const int *need, int d, int L, dl_stats *st)
{
    const int top = h[0];
    const int m = --(*sz);
    if (m == 0) return top;
    const int last = h[m];
    const int key = need[(long)last * d + L];
    int x = 0;
    for (;;) {
        int c = 2 * x + 1;
        if (c >= m) break;
        if (c + 1 < m) {
            CNT(struct_cmp, 1);
            if (need[(long)h[c + 1] * d + L] < need[(long)h[c] * d + L]) c++;
        }
        CNT(struct_cmp, 1);
        if (key <= need[(long)h[c] * d + L]) break;
        h[x] = h[c];
        x = c;
    }
    h[x] = last;
    return top;
}

/* move every parked process of resource j whose threshold is met to out[] */
static int FN(wake_resource)(int *heaps, int *hsize, int j, int n, const int *need, int d, const int *av,
                             int *out, int on, dl_stats *st)
{
    int *h = heaps + (long)j * n;
    while (hsize[j] > 0) {
        CNT(decision_cmp, 1);                       /* Need[top][j] <= Available[j] ? */
        if (need[(long)h[0] * d + j] > av[j]) break;
        out[on++] = FN(heap_pop)(h, &hsize[j], need, d, j, st);
        CNT(wakeups, 1);
        TRC(DL_EV_WAKE, out[on - 1], j);
    }
    return on;
}

/*
 * dl_tier3 (DBDAA-WQ)
 *   order : DL_ORDER_SRQ (ours) | DL_ORDER_ARRIVAL (ablation)
 *   check : DL_CHECK_DBDAA (ours) | DL_CHECK_SIMPLE (ablation)
 *   wake  : DL_WAKE_CYCLE (ours)  | DL_WAKE_EAGER (ablation)
 *   blocked / blocked_on / blocked_len : on UNSAFE, the processes that can
 *           never run and the resource each one is waiting for
 * returns 1 if SAFE (seq holds a complete safe sequence), 0 if UNSAFE
 */
int FN(dl_tier3)(const dl_instance *in, int *ws, int order, int check_kind, int wake, dl_stats *st, int *seq,
                 int *seq_len, int *blocked, int *blocked_on, int *blocked_len)
{
    const int n = in->n, d = in->d;
    int *av = ws;
    int *marked = av + d;
    int *hsize = marked + d;
    int *q = hsize + d;                /* current cycle's queue            */
    int *heaps = q + n;                /* d heaps, capacity n each         */
    int *maxneed = heaps + (long)d * n;
    int *nq = maxneed + n;             /* next cycle's queue (also radix scratch) */
    int *cnt = nq + n;                 /* 256 */
    int *def_pid = cnt + 256;          /* processes deferred in this cycle */
    int *def_res = def_pid + n;        /* ... and the resource they failed on */
    int *failed = def_res + n;         /* 1 once a process has failed a check */
    const int *need = in->need;
    FN(dl_stats_zero)(st);

    for (int j = 0; j < d; j++) { av[j] = in->avail[j]; hsize[j] = 0; }
    for (int i = 0; i < n; i++) { q[i] = i; failed[i] = 0; }
    if (order == DL_ORDER_SRQ) {
        /* (1) DBDAA's SRQ (ascending Max_Need, stable), built in linear time */
        for (int i = 0; i < n; i++) {
            const int *nd = need + (long)i * d;
            int mx = nd[0];
            for (int j = 1; j < d; j++) { CNT(scan_cmp, 1); if (nd[j] > mx) mx = nd[j]; }
            maxneed[i] = mx;
        }
        FN(sort_radix)(q, nq, n, maxneed, cnt, st);
    }

    int qn = n, done = 0;
#if DL_TRACE
    int tcyc = 0;
#endif
    while (qn > 0) {
        CNT(cycles, 1);
#if DL_TRACE
        TRC(DL_EV_CYCLE, ++tcyc, 0);
#endif
        int nn = 0, ndef = 0;
        for (int x = 0; x < qn; x++) {
            const int i = q[x];
            CNT(checks, 1);
            const int *nd = need + (long)i * d;
            int L;
            if (check_kind == DL_CHECK_DBDAA) L = FN(dbdaa_check_res)(nd, av, marked, d, st);
            else L = FN(simple_check_res)(nd, av, d, st);
            TRC(L < 0 ? DL_EV_OK : DL_EV_FAIL, i, L);
            if (L >= 0) {                               /* deferred on resource L */
                if (wake == DL_WAKE_EAGER) { FN(heap_push)(heaps + (long)L * n, &hsize[L], i, need, d, L, st); TRC(DL_EV_PARK, i, L); }
                else if (!failed[i]) { failed[i] = 1; nq[nn++] = i; TRC(DL_EV_RETRY, i, L); } /* 1st failure: DBDAA's re-check */
                else { def_pid[ndef] = i; def_res[ndef] = L; ndef++; }  /* 2nd+: wait on resource L */
                continue;
            }
            seq[done++] = i;                            /* complete + release */
            const int *al = in->alloc + (long)i * d;
            for (int j = 0; j < d; j++) av[j] += al[j];
            if (wake == DL_WAKE_EAGER)                  /* ablation: wake now */
                for (int j = 0; j < d; j++)
                    if (al[j] != 0 && hsize[j] > 0) nn = FN(wake_resource)(heaps, hsize, j, n, need, d, av, nq, nn, st);
        }
        if (wake == DL_WAKE_CYCLE) {                    /* (2) end of cycle */
            /* processes deferred in this cycle: one test on their blocking
             * resource; still blocked -> park in that resource's queue    */
            for (int k = 0; k < ndef; k++) {
                const int i = def_pid[k], L = def_res[k];
                CNT(decision_cmp, 1);
                if (need[(long)i * d + L] <= av[L]) { nq[nn++] = i; CNT(wakeups, 1); TRC(DL_EV_WAKE, i, L); }
                else { FN(heap_push)(heaps + (long)L * n, &hsize[L], i, need, d, L, st); TRC(DL_EV_PARK, i, L); }
            }
            /* processes parked in earlier cycles whose threshold is now met */
            for (int j = 0; j < d; j++)
                if (hsize[j] > 0) nn = FN(wake_resource)(heaps, hsize, j, n, need, d, av, nq, nn, st);
        }
        int *t = q; q = nq; nq = t;
        qn = nn;
    }
    int bl = 0;
    for (int L = 0; L < d; L++)
        for (int k = 0; k < hsize[L]; k++) { blocked[bl] = heaps[(long)L * n + k]; blocked_on[bl] = L; bl++; }
    *blocked_len = bl;
    *seq_len = done;
    return done == n;
}

#undef FN
#undef CNT
#undef TRC
