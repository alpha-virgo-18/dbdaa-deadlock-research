/*
 * phase2_contention.c - Phase 2: fix the benchmark generator (Finding A)
 *
 *  E2.0 differential correctness test (Classic vs DBDAA, counted vs fast build)
 *  E2.1 Finding A reproduced with the old "generous" generator
 *  E2.2 dependency-contention sweep: c in {0,.25,.5,.75,1} x n in {10..3200}
 *  E2.3 adversarial chain against DBDAA's SRQ ordering   (flaw F4)
 *  E2.4 unsafe states: paper-literal DBDAA never reports UNSAFE (flaw F5)
 *
 * Output: results/phase2/ CSV files and a console summary.
 */
#include "algs.h"

#define D 5
static const int NS[] = {10, 25, 50, 100, 200, 400, 800, 1600, 3200};
static const int NNS = sizeof(NS) / sizeof(NS[0]);
static const double CS[] = {0.0, 0.25, 0.5, 0.75, 1.0};
static const int NCS = sizeof(CS) / sizeof(CS[0]);
#define SEEDS 5

static int *g_ws, *g_seq, *g_seq2, *g_aux;

static void alloc_bufs(int n, int d)
{
    g_ws = malloc(sizeof(int) * dl_ws_ints(n, d));
    g_seq = malloc(sizeof(int) * n);
    g_seq2 = malloc(sizeof(int) * n);
    g_aux = malloc(sizeof(int) * n);
}

/* -------------------------------------------------------------- */
static int e20_differential(void)
{
    printf("== E2.0 differential correctness test ==\n");
    long tested = 0, unsafe_cases = 0, failures = 0;
    for (int t = 0; t < 20000; t++) {
        rng_t r = {777 + t};
        int n = rng_int(&r, 1, 60), d = rng_int(&r, 1, 8);
        int kind = rng_int(&r, 0, 3);
        double c = rng_int(&r, 0, 100) / 100.0;
        inst_t b;
        if (kind == 0) gen_dependency(&b, n, d, c, 1000 + t);
        else if (kind == 1) gen_unsafe(&b, n < 2 ? 2 : n, d, c, rng_int(&r, 2, 5), 1000 + t);
        else if (kind == 2) gen_generous(&b, n, d, 1000 + t);
        else { /* fully random small state: may be safe or unsafe */
            inst_alloc(&b, n, d);
            for (int i = 0; i < n * d; i++) { b.alloc[i] = rng_int(&r, 0, 4); b.need[i] = rng_int(&r, 0, 6); }
            for (int j = 0; j < d; j++) b.avail[j] = rng_int(&r, 0, 6);
        }
        n = b.n;
        int ws_n = (int)dl_ws_ints(n, d);
        int *ws = malloc(sizeof(int) * ws_n), *s1 = malloc(sizeof(int) * n), *s2 = malloc(sizeof(int) * n),
            *s3 = malloc(sizeof(int) * n), *pus = malloc(sizeof(int) * n);
        int l1, l2, l3, pl, pl2;
        dl_stats st;
        int v1 = dl_classic_cnt(&b.in, ws, 0, 1, &st, s1, &l1);
        int v2 = dl_dbdaa_cnt(&b.in, ws, DL_SORT_MERGE, 0, &st, s2, &l2, pus, &pl);
        int v3 = dl_dbdaa_fast(&b.in, ws, DL_SORT_MERGE, 0, NULL, s3, &l3, pus, &pl2);
        int ok = (v1 == v2) && (v2 == v3) && (l2 == l3) && memcmp(s2, s3, sizeof(int) * l2) == 0 &&
                 dl_validate_cnt(&b.in, s1, l1, ws) && dl_validate_cnt(&b.in, s2, l2, ws) &&
                 (v2 ? l2 == n : l2 + pl == n);
        if (kind == 1 && v1) ok = 0;      /* generator promised UNSAFE */
        if (kind == 0 && !v1) ok = 0;     /* generator promised SAFE   */
        if (!ok) { failures++; if (failures < 5) printf("  FAIL t=%d n=%d d=%d kind=%d\n", t, n, d, kind); }
        tested++;
        unsafe_cases += !v1;
        free(ws); free(s1); free(s2); free(s3); free(pus);
        inst_free(&b);
    }
    printf("  instances: %ld (of which UNSAFE: %ld)  failures: %ld  -> %s\n\n", tested, unsafe_cases, failures,
           failures ? "FAILED" : "Classic and DBDAA verdicts identical, every sequence valid, counted==timed build");
    return failures == 0;
}

/* -------------------------------------------------------------- */
static void e21_generous(void)
{
    printf("== E2.1 Finding A: the old 'generous' generator (Available = 8n+20) ==\n");
    printf("%6s | %12s %12s | %10s %10s | %8s %8s\n", "n", "classic_ff", "classic_pap", "dbdaa_cmp", "dbdaa_ops",
           "cl/n", "db/n");
    FILE *f = fopen("results/phase2/e21_generous.csv", "w");
    fprintf(f, "n,classic_ff_cmp,classic_paper_cmp,dbdaa_cmp,dbdaa_total_ops,classic_passes,dbdaa_cycles\n");
    for (int k = 0; k < NNS; k++) {
        int n = NS[k];
        inst_t b;
        gen_generous(&b, n, D, 1000 * n);
        alloc_bufs(n, D);
        dl_stats s1, s2, s3;
        int len, pl;
        run_cnt(A_CLASSIC_FF, &b.in, g_ws, g_seq, &len, g_aux, &pl, &s1);
        run_cnt(A_CLASSIC_PAPER, &b.in, g_ws, g_seq, &len, g_aux, &pl, &s2);
        run_cnt(A_DBDAA_MERGE, &b.in, g_ws, g_seq, &len, g_aux, &pl, &s3);
        printf("%6d | %12lld %12lld | %10lld %10lld | %8.2f %8.2f\n", n, s1.decision_cmp, s2.decision_cmp,
               s3.decision_cmp, total_ops(&s3), (double)s1.decision_cmp / n, (double)s3.decision_cmp / n);
        fprintf(f, "%d,%lld,%lld,%lld,%lld,%lld,%lld\n", n, s1.decision_cmp, s2.decision_cmp, s3.decision_cmp,
                total_ops(&s3), s1.cycles, s3.cycles);
        free(g_ws); free(g_seq); free(g_seq2); free(g_aux);
        inst_free(&b);
    }
    fclose(f);
    printf("  -> Classic = exactly 5n and DBDAA = exactly n: single pass, the best case only.\n\n");
}

/* -------------------------------------------------------------- */
static void e22_sweep(void)
{
    printf("== E2.2 dependency-contention sweep (d=%d, %d seeds per point) ==\n", D, SEEDS);
    FILE *f = fopen("results/phase2/e22_sweep.csv", "w");
    fprintf(f, "c,n,seed,alg,safe,decision_cmp,scan_cmp,sort_cmp,struct_cmp,total_ops,checks,cycles,"
               "t_med_us,t_p25_us,t_p75_us,t_min_us,reps\n");
    const int talgs[] = {A_CLASSIC_FF, A_DBDAA_MERGE};
    const int calgs[] = {A_CLASSIC_FF, A_CLASSIC_PAPER, A_DBDAA_MERGE};
    printf("%5s %6s | %14s %14s %14s | %10s %10s | %9s\n", "c", "n", "classic_ff_cmp", "classic_pap_cmp",
           "dbdaa_cmp", "classic_us", "dbdaa_us", "db/cl time");
    for (int ci = 0; ci < NCS; ci++) {
        for (int k = 0; k < NNS; k++) {
            int n = NS[k];
            double sum_cmp[3] = {0}, sum_t[2] = {0};
            for (int s = 0; s < SEEDS; s++) {
                inst_t b;
                unsigned long long seed = 100000ULL * (ci + 1) + 1000ULL * n + s;
                gen_dependency(&b, n, D, CS[ci], seed);
                alloc_bufs(n, D);
                dl_stats st[3];
                for (int a = 0; a < 3; a++) {
                    int len, pl;
                    int v = run_cnt(calgs[a], &b.in, g_ws, g_seq, &len, g_aux, &pl, &st[a]);
                    if (!v || !dl_validate_cnt(&b.in, g_seq, len, g_ws)) { printf("BUG: unsafe/invalid\n"); exit(1); }
                    sum_cmp[a] += st[a].decision_cmp;
                }
                timing_t tm[2];
                measure(run_fast, talgs, 2, &b.in, g_ws, g_seq, g_aux, 0.002, tm);
                for (int a = 0; a < 2; a++) sum_t[a] += tm[a].med;
                for (int a = 0; a < 3; a++) {
                    int ti = calgs[a] == A_CLASSIC_FF ? 0 : calgs[a] == A_DBDAA_MERGE ? 1 : -1;
                    fprintf(f, "%.2f,%d,%d,%s,1,%lld,%lld,%lld,%lld,%lld,%lld,%lld,", CS[ci], n, s,
                            ALG_NAME[calgs[a]], st[a].decision_cmp, st[a].scan_cmp, st[a].sort_cmp,
                            st[a].struct_cmp, total_ops(&st[a]), st[a].checks, st[a].cycles);
                    if (ti >= 0) fprintf(f, "%.4f,%.4f,%.4f,%.4f,%ld\n", tm[ti].med, tm[ti].p25, tm[ti].p75,
                                         tm[ti].min, tm[ti].reps);
                    else fprintf(f, ",,,,\n");
                }
                free(g_ws); free(g_seq); free(g_seq2); free(g_aux);
                inst_free(&b);
            }
            printf("%5.2f %6d | %14.0f %14.0f %14.0f | %10.2f %10.2f | %9.2f\n", CS[ci], n, sum_cmp[0] / SEEDS,
                   sum_cmp[1] / SEEDS, sum_cmp[2] / SEEDS, sum_t[0] / SEEDS, sum_t[1] / SEEDS, sum_t[1] / sum_t[0]);
            fflush(stdout);
        }
    }
    fclose(f);
    printf("\n");
}

/* -------------------------------------------------------------- */
static void e23_adversarial(void)
{
    printf("== E2.3 adversarial chain vs DBDAA's SRQ ordering (flaw F4) ==\n");
    FILE *f = fopen("results/phase2/e23_adversarial.csv", "w");
    fprintf(f, "n,alg,decision_cmp,total_ops,checks,cycles,t_med_us,t_p25_us,t_p75_us\n");
    printf("%6s | %12s %8s %10s | %12s %8s %10s | %10s %10s\n", "n", "classic_chk", "passes", "cl_cmp", "dbdaa_chk",
           "cycles", "db_cmp", "classic_us", "dbdaa_us");
    const int algs[] = {A_CLASSIC_FF, A_DBDAA_MERGE};
    for (int k = 0; k < NNS; k++) {
        int n = NS[k];
        inst_t b;
        gen_adversarial(&b, n, D, 4242 + n);
        alloc_bufs(n, D);
        dl_stats st[2];
        for (int a = 0; a < 2; a++) {
            int len, pl;
            int v = run_cnt(algs[a], &b.in, g_ws, g_seq, &len, g_aux, &pl, &st[a]);
            if (!v || !dl_validate_cnt(&b.in, g_seq, len, g_ws)) { printf("BUG adversarial\n"); exit(1); }
        }
        timing_t tm[2];
        measure(run_fast, algs, 2, &b.in, g_ws, g_seq, g_aux, 0.002, tm);
        printf("%6d | %12lld %8lld %10lld | %12lld %8lld %10lld | %10.2f %10.2f\n", n, st[0].checks, st[0].cycles,
               st[0].decision_cmp, st[1].checks, st[1].cycles, st[1].decision_cmp, tm[0].med, tm[1].med);
        for (int a = 0; a < 2; a++)
            fprintf(f, "%d,%s,%lld,%lld,%lld,%lld,%.4f,%.4f,%.4f\n", n, ALG_NAME[algs[a]], st[a].decision_cmp,
                    total_ops(&st[a]), st[a].checks, st[a].cycles, tm[a].med, tm[a].p25, tm[a].p75);
        free(g_ws); free(g_seq); free(g_seq2); free(g_aux);
        inst_free(&b);
    }
    fclose(f);
    printf("  -> DBDAA needs exactly n cycles and n(n+1)/2 checks: Theta(n^2) checks, not the O(n(d+d/2)) of Table 9.\n\n");
}

/* -------------------------------------------------------------- */
static void e24_unsafe(void)
{
    printf("== E2.4 unsafe state: paper-literal DBDAA has no UNSAFE exit (flaw F5) ==\n");
    const int n = 100, s = 5;
    inst_t b;
    gen_unsafe(&b, n, D, 0.5, s, 9090);
    alloc_bufs(n, D);
    FILE *f = fopen("results/phase2/e24_unsafe.csv", "w");
    fprintf(f, "variant,cycle_cap,verdict,placed,left_in_PUS,cycles_run,decision_cmp\n");
    dl_stats st;
    int len, pl;
    int v = dl_classic_cnt(&b.in, g_ws, 0, 1, &st, g_seq, &len);
    printf("  Classic Banker's         : verdict=%s after %lld passes, %d of %d placed, %lld comparisons\n",
           v ? "SAFE" : "UNSAFE", st.cycles, len, n, st.decision_cmp);
    fprintf(f, "classic,0,%s,%d,%d,%lld,%lld\n", v ? "SAFE" : "UNSAFE", len, n - len, st.cycles, st.decision_cmp);
    v = dl_dbdaa_cnt(&b.in, g_ws, DL_SORT_MERGE, 0, &st, g_seq, &len, g_aux, &pl);
    printf("  DBDAA + our no-progress exit: verdict=%s after %lld cycles, %d placed, PUS=%d, %lld comparisons\n",
           v ? "SAFE" : "UNSAFE", st.cycles, len, pl, st.decision_cmp);
    fprintf(f, "dbdaa_fixed,0,%s,%d,%d,%lld,%lld\n", v ? "SAFE" : "UNSAFE", len, pl, st.cycles, st.decision_cmp);
    long long caps[] = {10, 100, 1000, 10000, 100000};
    for (int k = 0; k < 5; k++) {
        v = dl_dbdaa_cnt(&b.in, g_ws, DL_SORT_MERGE, caps[k], &st, g_seq, &len, g_aux, &pl);
        printf("  DBDAA paper-literal, cap=%6lld cycles: stopped only by the cap: cycles=%lld, PUS=%d still waiting, "
               "%lld comparisons, verdict never 'unsafe'\n", caps[k], st.cycles, pl, st.decision_cmp);
        fprintf(f, "dbdaa_literal,%lld,NONE(still looping),%d,%d,%lld,%lld\n", caps[k], len, pl, st.cycles,
                st.decision_cmp);
    }
    fclose(f);
    free(g_ws); free(g_seq); free(g_seq2); free(g_aux);
    inst_free(&b);
    printf("\n");
}

int main(void)
{
    bench_setup();
    ensure_dir("results");
    ensure_dir("results/phase2");
    if (!e20_differential()) return 1;
    e21_generous();
    e24_unsafe();
    e23_adversarial();
    e22_sweep();
    return 0;
}
