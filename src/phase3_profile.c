/*
 * phase3_profile.c - Phase 3: where does DBDAA's wall-clock time go? (Finding B)
 *
 * Part A  Section profile of the ORIGINAL implementation from
 *         benchmark_scale.c (code copied verbatim, timers added).  Cost
 *         centres: per-process malloc, Need/Max_Need computation, SRQ sort,
 *         per-process check (argmax/argmin marking loop), release,
 *         queue rebuild, free.  Timer = serialized RDTSC; the measured cost
 *         of an empty timer pair is subtracted from every timed region.
 * Part B  Stage decomposition of the fair core implementation (dl_core.c,
 *         no allocation): Max_Need, SRQ sort, cycle loop, and the cycle loop
 *         with DBDAA's paired argmax/argmin check replaced by a plain
 *         componentwise check (identical decisions) -> isolates the cost of
 *         the paired check itself.  Additivity is verified.
 * Part C  d-sweep on the paper's "full path" case (every check walks all
 *         floor(d/2) rounds, like every process of the paper's Table 7).
 */
#include "algs.h"
#include <x86intrin.h>

static inline unsigned long long tsc(void) { _mm_lfence(); unsigned long long t = __rdtsc(); _mm_lfence(); return t; }
static double g_ns_per_tick;
static double g_tsc_overhead;

static int cmp_u64(const void *a, const void *b)
{
    unsigned long long x = *(const unsigned long long *)a, y = *(const unsigned long long *)b;
    return (x > y) - (x < y);
}
static void calibrate_tsc(void)
{
    double t0 = now_sec(); unsigned long long c0 = tsc();
    while (now_sec() - t0 < 0.2) {}
    double t1 = now_sec(); unsigned long long c1 = tsc();
    g_ns_per_tick = (t1 - t0) * 1e9 / (double)(c1 - c0);
    unsigned long long s[2001];
    for (int k = 0; k < 2001; k++) { unsigned long long a = tsc(); unsigned long long b = tsc(); s[k] = b - a; }
    qsort(s, 2001, sizeof s[0], cmp_u64);
    g_tsc_overhead = (double)s[1000];
}

/* ===================================================================== */
/* Part A: original benchmark_scale.c code, instrumented                 */
/* ===================================================================== */
#define D0 5
enum { S_MALLOC, S_COMPUTE, S_SORT, S_CHECK, S_RELEASE, S_QUEUE, S_FREE, S_TOTAL, S_N };
static const char *SNAME[S_N] = {"malloc (per-process rows)", "Need/Max_Need/Work compute", "SRQ sort (insertion)",
                                  "per-process check", "release (Available += Alloc)", "queue rebuild per cycle",
                                  "free", "TOTAL"};
static double g_sec[S_N];
static long g_ent[S_N];
#define T_BEGIN(s) (_t0 = tsc())
#define T_END(s) (g_sec[s] += (double)(tsc() - _t0), g_ent[s]++)
#define TOT_BEGIN() unsigned long long _t0, _tt = tsc()
#define TOT_END() (g_sec[S_TOTAL] += (double)(tsc() - _tt), g_ent[S_TOTAL]++)

static long g_cmp;
static int orig_dbdaa_check_one(const int Need_i[D0], const int Available[D0])
{
    int marked[D0] = {0};
    int k = 1;
    while (1) {
        if (k <= D0 / 2) {
            int maxneed = -1, L1 = -1, mina = -1, L2 = -1;
            for (int j = 0; j < D0; j++) {
                if (marked[j]) continue;
                if (Need_i[j] > maxneed) { maxneed = Need_i[j]; L1 = j; }
                if (mina == -1 || Available[j] < mina) { mina = Available[j]; L2 = j; }
            }
            g_cmp++;
            if (maxneed <= mina) return 1;
            g_cmp++; int cond1 = Need_i[L1] > Available[L1];
            g_cmp++; int cond2 = Need_i[L2] > Available[L2];
            if (cond1 || cond2) return 0;
            marked[L1] = 1; marked[L2] = 1; k++;
            continue;
        } else {
            int L3 = -1;
            for (int j = 0; j < D0; j++) if (!marked[j]) { L3 = j; break; }
            if (L3 == -1) return 1;
            g_cmp++;
            if (Need_i[L3] > Available[L3]) return 0;
            return 1;
        }
    }
}

/* original dbdaa(): inputs given as Maximum/Allocation/Resource like the original */
static int orig_dbdaa(int n, int **Maximum, int **Allocation, const int Resource[D0])
{
    TOT_BEGIN();
    T_BEGIN(S_MALLOC);
    int **Need = malloc(n * sizeof(int *));
    int *Max_Need = malloc(n * sizeof(int));
    T_END(S_MALLOC);
    int Available[D0];
    T_BEGIN(S_COMPUTE);
    for (int j = 0; j < D0; j++) {
        int s = 0;
        for (int i = 0; i < n; i++) s += Allocation[i][j];
        Available[j] = Resource[j] - s;
    }
    T_END(S_COMPUTE);
    for (int i = 0; i < n; i++) {
        T_BEGIN(S_MALLOC);
        Need[i] = malloc(D0 * sizeof(int));
        T_END(S_MALLOC);
        T_BEGIN(S_COMPUTE);
        int mx = -1;
        for (int j = 0; j < D0; j++) {
            Need[i][j] = Maximum[i][j] - Allocation[i][j];
            if (Need[i][j] > mx) mx = Need[i][j];
        }
        Max_Need[i] = mx;
        T_END(S_COMPUTE);
    }
    T_BEGIN(S_MALLOC);
    int *srq = malloc(n * sizeof(int));
    int *queue = malloc(n * sizeof(int));
    int *next_queue = malloc(n * sizeof(int));
    T_END(S_MALLOC);
    T_BEGIN(S_SORT);
    for (int i = 0; i < n; i++) srq[i] = i;
    for (int a = 1; a < n; a++) {
        int key = srq[a], kv = Max_Need[key], b = a - 1;
        while (b >= 0 && Max_Need[srq[b]] > kv) { srq[b + 1] = srq[b]; b--; }
        srq[b + 1] = key;
    }
    T_END(S_SORT);
    g_cmp = 0;
    T_BEGIN(S_QUEUE);
    int qlen = n;
    for (int i = 0; i < n; i++) queue[i] = srq[i];
    T_END(S_QUEUE);
    int done = 0, safety_cap = n + 5;
    while (qlen > 0 && safety_cap-- > 0) {
        int next_len = 0, progressed = 0;
        for (int q = 0; q < qlen; q++) {
            int i = queue[q];
            T_BEGIN(S_CHECK);
            int ok = orig_dbdaa_check_one(Need[i], Available);
            T_END(S_CHECK);
            if (ok) {
                T_BEGIN(S_RELEASE);
                for (int j = 0; j < D0; j++) Available[j] += Allocation[i][j];
                T_END(S_RELEASE);
                done++; progressed = 1;
            } else {
                next_queue[next_len++] = i;
            }
        }
        if (!progressed) break;
        T_BEGIN(S_QUEUE);
        for (int i = 0; i < next_len; i++) queue[i] = next_queue[i];
        T_END(S_QUEUE);
        qlen = next_len;
    }
    T_BEGIN(S_FREE);
    for (int i = 0; i < n; i++) free(Need[i]);
    free(Need); free(Max_Need); free(srq); free(queue); free(next_queue);
    T_END(S_FREE);
    TOT_END();
    return done == n;
}

/* original classic_banker() (full-scan), instrumented */
static int orig_classic(int n, int **Maximum, int **Allocation, const int Resource[D0])
{
    TOT_BEGIN();
    T_BEGIN(S_MALLOC);
    int **Need = malloc(n * sizeof(int *));
    int *Finish = calloc(n, sizeof(int));
    T_END(S_MALLOC);
    int Work[D0];
    for (int i = 0; i < n; i++) { T_BEGIN(S_MALLOC); Need[i] = malloc(D0 * sizeof(int)); T_END(S_MALLOC); }
    T_BEGIN(S_COMPUTE);
    for (int j = 0; j < D0; j++) {
        int s = 0;
        for (int i = 0; i < n; i++) s += Allocation[i][j];
        Work[j] = Resource[j] - s;
    }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < D0; j++) Need[i][j] = Maximum[i][j] - Allocation[i][j];
    T_END(S_COMPUTE);
    g_cmp = 0;
    int done = 0, progress = 1;
    while (progress && done < n) {
        progress = 0;
        for (int i = 0; i < n; i++) {
            if (Finish[i]) continue;
            T_BEGIN(S_CHECK);
            int can_run = 1;
            for (int j = 0; j < D0; j++) { g_cmp++; if (Need[i][j] > Work[j]) can_run = 0; }
            T_END(S_CHECK);
            if (can_run) {
                T_BEGIN(S_RELEASE);
                for (int j = 0; j < D0; j++) Work[j] += Allocation[i][j];
                T_END(S_RELEASE);
                Finish[i] = 1; done++; progress = 1;
            }
        }
    }
    T_BEGIN(S_FREE);
    for (int i = 0; i < n; i++) free(Need[i]);
    free(Need); free(Finish);
    T_END(S_FREE);
    TOT_END();
    return done == n;
}

static void partA_one(FILE *f, const char *label, inst_t *b, int reps)
{
    int n = b->n;
    int **Max = malloc(n * sizeof(int *)), **Al = malloc(n * sizeof(int *));
    int Res[D0];
    for (int i = 0; i < n; i++) {
        Max[i] = malloc(D0 * sizeof(int)); Al[i] = malloc(D0 * sizeof(int));
        for (int j = 0; j < D0; j++) { Al[i][j] = b->alloc[i * D0 + j]; Max[i][j] = Al[i][j] + b->need[i * D0 + j]; }
    }
    for (int j = 0; j < D0; j++) { int s = 0; for (int i = 0; i < n; i++) s += Al[i][j]; Res[j] = b->avail[j] + s; }

    for (int alg = 0; alg < 2; alg++) {
        double *samp[S_N];
        for (int s = 0; s < S_N; s++) samp[s] = malloc(sizeof(double) * reps);
        for (int r = -10; r < reps; r++) {                    /* 10 warm-up runs */
            memset(g_sec, 0, sizeof g_sec); memset(g_ent, 0, sizeof g_ent);
            int ok = alg ? orig_dbdaa(n, Max, Al, Res) : orig_classic(n, Max, Al, Res);
            if (!ok) { printf("BUG partA\n"); exit(1); }
            if (r < 0) continue;
            for (int s = 0; s < S_N; s++) {
                double v = g_sec[s] - g_ent[s] * g_tsc_overhead;   /* remove timer cost */
                samp[s][r] = (v < 0 ? 0 : v) * g_ns_per_tick / 1000.0;
            }
        }
        double med[S_N];
        for (int s = 0; s < S_N; s++) { qsort(samp[s], reps, sizeof(double), cmp_dbl); med[s] = samp[s][reps / 2]; free(samp[s]); }
        double sum = 0;
        for (int s = 0; s < S_TOTAL; s++) sum += med[s];
        printf("  %-10s %-8s n=%-5d TOTAL %9.2f us (sections sum %.2f us)\n", label, alg ? "DBDAA" : "Classic", n,
               med[S_TOTAL], sum);
        for (int s = 0; s < S_TOTAL; s++) {
            if (!alg && (s == S_SORT || s == S_QUEUE)) continue;
            printf("      %-30s %9.2f us  %5.1f%%\n", SNAME[s], med[s], 100.0 * med[s] / sum);
            fprintf(f, "%s,%s,%d,%s,%.4f,%.2f\n", label, alg ? "dbdaa_original" : "classic_original", n, SNAME[s],
                    med[s], 100.0 * med[s] / sum);
        }
        fprintf(f, "%s,%s,%d,TOTAL,%.4f,100\n", label, alg ? "dbdaa_original" : "classic_original", n, med[S_TOTAL]);
    }
    for (int i = 0; i < n; i++) { free(Max[i]); free(Al[i]); }
    free(Max); free(Al);
}

/* ===================================================================== */
/* Part B: stage decomposition of the fair core implementation           */
/* ===================================================================== */
typedef struct {
    const dl_instance *in;
    int *ws, *maxneed, *q, *tmp, *q2, *nq, *seq;
    int stage;
} stage_ctx;
static stage_ctx g_sc;

/* plain componentwise check (same decision as dbdaa_check, no argmax/argmin) */
static int simple_check(const int *nd, const int *av, int d)
{
    for (int j = 0; j < d; j++) if (nd[j] > av[j]) return 0;
    return 1;
}

/* the DBDAA cycle loop exactly as in dl_dbdaa(), given a sorted queue */
static int cycle_loop(const dl_instance *in, const int *sorted, int *q, int *nq, int *av, int *marked, int *seq,
                      int use_paired)
{
    const int n = in->n, d = in->d;
    for (int j = 0; j < d; j++) av[j] = in->avail[j];
    for (int x = 0; x < n; x++) q[x] = sorted[x];
    int qn = n, done = 0;
    while (qn > 0) {
        int nn = 0, progressed = 0;
        for (int x = 0; x < qn; x++) {
            int i = q[x];
            const int *nd = in->need + (long)i * d;
            int ok = use_paired ? dbdaa_check_fast(nd, av, marked, d, NULL) : simple_check(nd, av, d);
            if (ok) {
                const int *al = in->alloc + (long)i * d;
                for (int j = 0; j < d; j++) av[j] += al[j];
                seq[done++] = i;
                progressed = 1;
            } else nq[nn++] = i;
        }
        int *t = q; q = nq; nq = t;
        qn = nn;
        if (qn == 0 || !progressed) break;
    }
    return done;
}

enum { ST_FULL = 10, ST_MAXNEED, ST_SORT, ST_LOOP_PAIRED, ST_LOOP_SIMPLE, ST_CLASSIC };
static long long run_stage(int alg, const dl_instance *in, int *ws, int *seq, int *aux)
{
    (void)aux;
    stage_ctx *c = &g_sc;
    const int n = in->n, d = in->d;
    int len, pl;
    switch (alg) {
    case ST_FULL: return dl_dbdaa_fast(in, ws, DL_SORT_MERGE, 0, NULL, seq, &len, c->nq, &pl) + len;
    case ST_CLASSIC: return dl_classic_fast(in, ws, 0, 1, NULL, seq, &len) + len;
    case ST_MAXNEED:
        for (int i = 0; i < n; i++) {
            const int *nd = in->need + (long)i * d;
            int mx = nd[0];
            for (int j = 1; j < d; j++) if (nd[j] > mx) mx = nd[j];
            c->maxneed[i] = mx;
        }
        return c->maxneed[n - 1];
    case ST_SORT:
        for (int i = 0; i < n; i++) c->q[i] = i;
        sort_merge_fast(c->q, c->tmp, n, c->maxneed, NULL);
        return c->q[0];
    case ST_LOOP_PAIRED: return cycle_loop(in, c->q, c->q2, c->nq, ws, ws + d, seq, 1);
    case ST_LOOP_SIMPLE: return cycle_loop(in, c->q, c->q2, c->nq, ws, ws + d, seq, 0);
    }
    return 0;
}

static void partB_one(FILE *f, const char *label, inst_t *b)
{
    int n = b->n, d = b->d;
    stage_ctx *c = &g_sc;
    c->in = &b->in;
    c->ws = malloc(sizeof(int) * dl_ws_ints(n, d));
    c->maxneed = malloc(sizeof(int) * n); c->q = malloc(sizeof(int) * n); c->tmp = malloc(sizeof(int) * n);
    c->q2 = malloc(sizeof(int) * n); c->nq = malloc(sizeof(int) * n); c->seq = malloc(sizeof(int) * n);
    /* prepare sorted queue once (stages ST_LOOP_* reuse it) */
    run_stage(ST_MAXNEED, &b->in, c->ws, c->seq, NULL);
    run_stage(ST_SORT, &b->in, c->ws, c->seq, NULL);
    /* sanity: paired and simple loops place the same processes in the same order */
    int *s1 = malloc(sizeof(int) * n), *s2 = malloc(sizeof(int) * n);
    int l1 = cycle_loop(&b->in, c->q, c->q2, c->nq, c->ws, c->ws + d, s1, 1);
    int l2 = cycle_loop(&b->in, c->q, c->q2, c->nq, c->ws, c->ws + d, s2, 0);
    if (l1 != l2 || memcmp(s1, s2, sizeof(int) * l1)) { printf("BUG: paired vs simple differ\n"); exit(1); }
    free(s1); free(s2);

    const int st[] = {ST_FULL, ST_MAXNEED, ST_SORT, ST_LOOP_PAIRED, ST_LOOP_SIMPLE, ST_CLASSIC};
    timing_t tm[6];
    measure(run_stage, st, 6, &b->in, c->ws, c->seq, NULL, 0.003, tm);
    double parts = tm[1].med + tm[2].med + tm[3].med;
    double paired_overhead = tm[3].med - tm[4].med;
    printf("  %-14s n=%-5d d=%-2d DBDAA total %9.2f us | Max_Need %7.2f (%4.1f%%)  sort %8.2f (%4.1f%%)  "
           "cycle-loop %9.2f (%4.1f%%) [of which paired argmax/argmin check %8.2f = %4.1f%% of total]  "
           "sum-of-stages %.2f (%+.1f%%) | Classic %8.2f us\n",
           label, n, d, tm[0].med, tm[1].med, 100 * tm[1].med / tm[0].med, tm[2].med, 100 * tm[2].med / tm[0].med,
           tm[3].med, 100 * tm[3].med / tm[0].med, paired_overhead, 100 * paired_overhead / tm[0].med, parts,
           100 * (parts - tm[0].med) / tm[0].med, tm[5].med);
    fprintf(f, "%s,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n", label, n, d, tm[0].med, tm[1].med, tm[2].med,
            tm[3].med, tm[4].med, paired_overhead, tm[5].med);
    free(c->ws); free(c->maxneed); free(c->q); free(c->tmp); free(c->q2); free(c->nq); free(c->seq);
}

/* ===================================================================== */
/* Part C: d-sweep on the "full path" workload                            */
/* every need fits, but the largest need is in a plentiful resource while  */
/* the scarcest resource is barely needed -> Max_Need > Min_A every round, */
/* both pair tests pass, so each check walks all floor(d/2) rounds          */
/* (exactly the behaviour of every process in the paper's Table 7).        */
/* ===================================================================== */
static void gen_fullpath(inst_t *b, int n, int d, unsigned long long seed)
{
    rng_t r = {seed};
    inst_alloc(b, n, d);
    for (int j = 0; j < d; j++) b->avail[j] = 1000 * (j + 1);   /* spacing > total releases */
    for (int i = 0; i < n; i++)
        for (int j = 0; j < d; j++) {
            b->alloc[i * d + j] = rng_int(&r, 0, 3);
            b->need[i * d + j] = rng_int(&r, 0, b->avail[j]);
        }
    for (int i = 0; i < n; i++) b->pi[i] = i;
}

int main(void)
{
    bench_setup();
    ensure_dir("results");
    ensure_dir("results/phase3");
    calibrate_tsc();
    printf("TSC: %.4f ns/tick, empty timer pair = %.1f ticks (%.1f ns), subtracted per timed region\n\n",
           g_ns_per_tick, g_tsc_overhead, g_tsc_overhead * g_ns_per_tick);

    printf("== Part A: section profile of the ORIGINAL benchmark_scale.c implementations (median of 201 runs) ==\n");
    FILE *fa = fopen("results/phase3/partA_original_sections.csv", "w");
    fprintf(fa, "workload,alg,n,section,median_us,share_pct\n");
    const int nsA[] = {100, 400, 1600};
    for (int k = 0; k < 3; k++) {
        inst_t b;
        gen_generous(&b, nsA[k], D0, 1000 * nsA[k]);
        partA_one(fa, "generous", &b, 201);
        inst_free(&b);
    }
    {
        inst_t b;
        gen_dependency(&b, 400, D0, 0.5, 31337);
        partA_one(fa, "dep_c0.5", &b, 201);
        inst_free(&b);
    }
    fclose(fa);

    printf("\n== Part B: stage decomposition of the fair core DBDAA (merge-sort SRQ, no malloc) ==\n");
    FILE *fb = fopen("results/phase3/partB_core_stages.csv", "w");
    fprintf(fb, "workload,n,d,dbdaa_total_us,maxneed_us,sort_us,loop_paired_us,loop_simple_us,paired_check_overhead_us,classic_us\n");
    const int nsB[] = {100, 400, 1600, 3200};
    const double cs[] = {0.0, 0.5, 1.0};
    for (int ci = 0; ci < 3; ci++)
        for (int k = 0; k < 4; k++) {
            if (cs[ci] == 1.0 && nsB[k] > 1600) continue;
            inst_t b;
            char label[32];
            snprintf(label, sizeof label, "dep_c%.1f", cs[ci]);
            gen_dependency(&b, nsB[k], 5, cs[ci], 777 + nsB[k]);
            partB_one(fb, label, &b);
            inst_free(&b);
        }
    for (int k = 0; k < 4; k++) {
        inst_t b;
        gen_generous(&b, nsB[k], 5, 1000 * nsB[k]);
        partB_one(fb, "generous", &b);
        inst_free(&b);
    }
    fclose(fb);

    printf("\n== Part C: d-sweep, n=400, full-path workload (paper Table 7 behaviour) ==\n");
    FILE *fc = fopen("results/phase3/partC_dsweep.csv", "w");
    fprintf(fc, "d,alg,decision_cmp_per_check,scan_cmp_per_check,total_ops_per_check,time_us,time_ns_per_process\n");
    printf("%4s | %10s %10s %10s %10s | %10s %10s %10s %10s | %7s\n", "d", "cl_dec/p", "cl_ops/p", "cl_us", "",
           "db_dec/p", "db_scan/p", "db_ops/p", "db_us", "db/cl");
    const int ds[] = {2, 4, 8, 16, 32, 64};
    for (int k = 0; k < 6; k++) {
        int d = ds[k], n = 400;
        inst_t b;
        gen_fullpath(&b, n, d, 55 + d);
        int *ws = malloc(sizeof(int) * dl_ws_ints(n, d)), *seq = malloc(sizeof(int) * n), *aux = malloc(sizeof(int) * n);
        dl_stats s[2];
        int len, pl;
        int ok1 = run_cnt(A_CLASSIC_FF, &b.in, ws, seq, &len, aux, &pl, &s[0]);
        int ok2 = run_cnt(A_DBDAA_MERGE, &b.in, ws, seq, &len, aux, &pl, &s[1]);
        if (!ok1 || !ok2) { printf("BUG partC\n"); exit(1); }
        const int algs[] = {A_CLASSIC_FF, A_DBDAA_MERGE};
        timing_t tm[2];
        measure(run_fast, algs, 2, &b.in, ws, seq, aux, 0.003, tm);
        printf("%4d | %10.2f %10.2f %10.2f %10s | %10.2f %10.2f %10.2f %10.2f | %7.2f\n", d,
               (double)s[0].decision_cmp / s[0].checks, (double)total_ops(&s[0]) / s[0].checks, tm[0].med, "",
               (double)s[1].decision_cmp / s[1].checks, (double)s[1].scan_cmp / s[1].checks,
               (double)total_ops(&s[1]) / s[1].checks, tm[1].med, tm[1].med / tm[0].med);
        for (int a = 0; a < 2; a++)
            fprintf(fc, "%d,%s,%.3f,%.3f,%.3f,%.4f,%.2f\n", d, ALG_NAME[algs[a]], (double)s[a].decision_cmp / s[a].checks,
                    (double)s[a].scan_cmp / s[a].checks, (double)total_ops(&s[a]) / s[a].checks, tm[a].med,
                    tm[a].med * 1000 / n);
        free(ws); free(seq); free(aux);
        inst_free(&b);
    }
    fclose(fc);
    return 0;
}
