/*
 * bench_common.h - shared benchmark infrastructure
 *   - compiles dl_core.c twice: counting (_cnt) and timing (_fast)
 *   - reproducible RNG (splitmix64; NOT rand(), which is 15-bit on Windows)
 *   - workload generators (generous / dependency-contention / adversarial / unsafe)
 *   - wall-clock timing: QueryPerformanceCounter, pinned core, high priority,
 *     repeated batches, interleaved algorithm order, median + IQR
 */
#ifndef BENCH_COMMON_H
#define BENCH_COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define DL_COUNT 1
#define DL_SUFFIX _cnt
#include "dl_core.c"
#undef DL_COUNT
#undef DL_SUFFIX
#define DL_COUNT 0
#define DL_SUFFIX _fast
#include "dl_core.c"
#undef DL_COUNT
#undef DL_SUFFIX

/* ------------------------------------------------------------------ */
/* RNG                                                                 */
/* ------------------------------------------------------------------ */
typedef struct { unsigned long long s; } rng_t;
static unsigned long long rng_next(rng_t *r)
{
    unsigned long long z = (r->s += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
static int rng_int(rng_t *r, int lo, int hi) /* inclusive */
{
    if (hi <= lo) return lo;
    return lo + (int)(rng_next(r) % (unsigned long long)(hi - lo + 1));
}
static void rng_perm(rng_t *r, int *p, int n)
{
    for (int i = 0; i < n; i++) p[i] = i;
    for (int i = n - 1; i > 0; i--) { int j = rng_int(r, 0, i); int t = p[i]; p[i] = p[j]; p[j] = t; }
}

/* ------------------------------------------------------------------ */
/* Instance buffers                                                    */
/* ------------------------------------------------------------------ */
typedef struct {
    int n, d;
    int *need, *alloc, *avail;
    int *pi;             /* hidden safe order used by the generator (if any) */
    dl_instance in;
} inst_t;

static void inst_alloc(inst_t *b, int n, int d)
{
    b->n = n; b->d = d;
    b->need = calloc((size_t)n * d, sizeof(int));
    b->alloc = calloc((size_t)n * d, sizeof(int));
    b->avail = calloc((size_t)d, sizeof(int));
    b->pi = calloc((size_t)n, sizeof(int));
    b->in.n = n; b->in.d = d; b->in.need = b->need; b->in.alloc = b->alloc; b->in.avail = b->avail;
}
static void inst_free(inst_t *b) { free(b->need); free(b->alloc); free(b->avail); free(b->pi); }

/* Build an instance from the paper's (Maximum, Allocation, Total) form */
static void inst_from_paper(inst_t *b, int n, int d, const int *Max, const int *Alloc, const int *Total)
{
    inst_alloc(b, n, d);
    for (int j = 0; j < d; j++) {
        int s = 0;
        for (int i = 0; i < n; i++) s += Alloc[i * d + j];
        b->avail[j] = Total[j] - s;
    }
    for (int i = 0; i < n * d; i++) { b->alloc[i] = Alloc[i]; b->need[i] = Max[i] - Alloc[i]; }
    for (int i = 0; i < n; i++) b->pi[i] = i;
}

/* G0 "generous": the generator of the earlier benchmark_scale.c
 * (Allocation 0..9, extra need 0..14, Available = 8n+20).  Every process
 * fits on its first check -> this is why Finding A saw only the best case. */
static void gen_generous(inst_t *b, int n, int d, unsigned long long seed)
{
    rng_t r = {seed};
    inst_alloc(b, n, d);
    for (int i = 0; i < n * d; i++) { b->alloc[i] = rng_int(&r, 0, 9); b->need[i] = rng_int(&r, 0, 14); }
    for (int j = 0; j < d; j++) b->avail[j] = 8 * n + 20;
    for (int i = 0; i < n; i++) b->pi[i] = i;
}

/* G1 "dependency contention" (safe by construction), knob c in [0,1].
 *   A hidden safe order pi is drawn at random. W[r] = Available plus the
 *   allocations of the first r processes of pi.  The process at position k
 *   of pi gets r = floor(c*k) and needs at most W[r] in every resource, and
 *   (if r>=1) MORE than W[r-1] in one "binding" resource -> it cannot be
 *   satisfied until roughly r other processes have released resources.
 *     c = 0   : everything fits immediately (loose / best case)
 *     c = 1   : strict chain, each process waits for all predecessors (tight)
 *   pi is a valid safe sequence, and Maximum <= Total for every process, so
 *   DBDAA's Unsafe_Sequence test (Algorithm 1 line 4) never fires.          */
static void gen_dependency(inst_t *b, int n, int d, double c, unsigned long long seed)
{
    rng_t r = {seed};
    inst_alloc(b, n, d);
    rng_perm(&r, b->pi, n);
    for (int i = 0; i < n; i++) {
        int any = 0;
        for (int j = 0; j < d; j++) { b->alloc[i * d + j] = rng_int(&r, 0, 9); any |= b->alloc[i * d + j]; }
        if (!any) b->alloc[i * d + rng_int(&r, 0, d - 1)] = rng_int(&r, 1, 9);
    }
    for (int j = 0; j < d; j++) b->avail[j] = rng_int(&r, 0, 9);
    int *W = malloc((size_t)(n + 1) * d * sizeof(int));
    for (int j = 0; j < d; j++) W[j] = b->avail[j];
    for (int k = 1; k <= n; k++)
        for (int j = 0; j < d; j++) W[k * d + j] = W[(k - 1) * d + j] + b->alloc[b->pi[k - 1] * d + j];
    for (int k = 0; k < n; k++) {
        int p = b->pi[k];
        int rr = (int)(c * k);
        if (rr > k) rr = k;
        for (int j = 0; j < d; j++) b->need[p * d + j] = rng_int(&r, 0, W[rr * d + j]);
        if (rr >= 1) {
            int q = b->pi[rr - 1], js = -1, cnt = 0;
            for (int j = 0; j < d; j++)
                if (b->alloc[q * d + j] >= 1 && rng_int(&r, 0, cnt++) == 0) js = j; /* reservoir pick */
            b->need[p * d + js] = W[(rr - 1) * d + js] + rng_int(&r, 1, b->alloc[q * d + js]);
        }
    }
    free(W);
}

/* G2 "adversarial chain" against DBDAA's SRQ ordering (flaw F4).
 *   Resource R1 is scarce: Available[R1]=0, each process holds 1 unit and the
 *   process at chain position k needs k units -> strict chain.  Resource R2 is
 *   plentiful and the k-th process needs BIG-1-k of it, so Max_Need DECREASES
 *   along the chain and the ascending SRQ is the exact reverse of the only
 *   order that works.  Process ids are a random permutation of the chain.   */
static void gen_adversarial(inst_t *b, int n, int d, unsigned long long seed)
{
    rng_t r = {seed};
    inst_alloc(b, n, d);
    rng_perm(&r, b->pi, n);
    const int BIG = 2 * n + 20;
    b->avail[0] = 0;
    if (d > 1) b->avail[1] = BIG;
    for (int j = 2; j < d; j++) b->avail[j] = 5;
    for (int k = 0; k < n; k++) {
        int p = b->pi[k];
        b->alloc[p * d + 0] = 1;
        b->need[p * d + 0] = k;
        if (d > 1) b->need[p * d + 1] = BIG - 1 - k;
        for (int j = 2; j < d; j++) b->need[p * d + j] = rng_int(&r, 0, 5);
    }
}

/* G3 "unsafe": a dependency instance in which the last s processes of pi are
 * made mutually blocked (each needs one more unit than can ever be free
 * without another blocked process releasing first).  Maximum <= Total still
 * holds, so DBDAA's Unsafe_Sequence test cannot catch them.               */
static void gen_unsafe(inst_t *b, int n, int d, double c, int s, unsigned long long seed)
{
    gen_dependency(b, n, d, c, seed);
    if (s < 2) s = 2;
    if (s > n) s = n;
    int *Wx = calloc((size_t)d, sizeof(int));
    for (int j = 0; j < d; j++) Wx[j] = b->avail[j];
    for (int k = 0; k < n - s; k++)
        for (int j = 0; j < d; j++) Wx[j] += b->alloc[b->pi[k] * d + j];
    for (int k = n - s; k < n; k++) {
        int p = b->pi[k], js = -1;
        int other = b->pi[k == n - 1 ? n - s : k + 1];  /* another stuck process */
        for (int j = 0; j < d && js < 0; j++) if (b->alloc[other * d + j] >= 1) js = j;
        b->need[p * d + js] = Wx[js] + 1;
    }
    free(Wx);
}

/* ------------------------------------------------------------------ */
/* Timing                                                              */
/* ------------------------------------------------------------------ */
#ifdef _WIN32
#include <windows.h>
static double now_sec(void)
{
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
}
static void bench_setup(void)
{
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << 2);
}
#else
#include <time.h>
static double now_sec(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}
static void bench_setup(void) {}
#endif

static int cmp_dbl(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

typedef struct { double med, p25, p75, min; long reps; } timing_t;

#define TIMING_BATCHES 11
volatile long long g_sink;

/* runner signature: run algorithm `alg` once on `in` */
typedef long long (*run_fn)(int alg, const dl_instance *in, int *ws, int *seq, int *aux);

/* Measure several algorithms on one instance.
 * For each algorithm, reps R is calibrated so one batch lasts >= target_s.
 * Then TIMING_BATCHES batches are run, rotating the algorithm order every
 * batch (interleaving removes order/warm-cache bias).  Result = per-call
 * median, quartiles and min over the batches, in microseconds.           */
static void measure(run_fn run, const int *algs, int nalgs, const dl_instance *in,
                    int *ws, int *seq, int *aux, double target_s, timing_t *out)
{
    long reps[16];
    double samples[16][TIMING_BATCHES];
    for (int a = 0; a < nalgs; a++) {             /* warm-up + calibration */
        long R = 1;
        for (;;) {
            double t0 = now_sec();
            for (long k = 0; k < R; k++) g_sink += run(algs[a], in, ws, seq, aux);
            double t = now_sec() - t0;
            if (t >= target_s || R >= (1L << 24)) break;
            R *= 2;
        }
        reps[a] = R;
    }
    for (int bch = 0; bch < TIMING_BATCHES; bch++) {
        for (int t = 0; t < nalgs; t++) {
            int a = (bch + t) % nalgs;
            double t0 = now_sec();
            for (long k = 0; k < reps[a]; k++) g_sink += run(algs[a], in, ws, seq, aux);
            samples[a][bch] = (now_sec() - t0) / reps[a] * 1e6;
        }
    }
    for (int a = 0; a < nalgs; a++) {
        qsort(samples[a], TIMING_BATCHES, sizeof(double), cmp_dbl);
        out[a].med = samples[a][TIMING_BATCHES / 2];
        out[a].p25 = 0.5 * (samples[a][2] + samples[a][3]);
        out[a].p75 = 0.5 * (samples[a][7] + samples[a][8]);
        out[a].min = samples[a][0];
        out[a].reps = reps[a];
    }
}

static void ensure_dir(const char *path)
{
#ifdef _WIN32
    CreateDirectoryA(path, NULL);
#endif
}

#endif
