/*
 * phase5_benchmark.c - Phase 5: three-way benchmark
 *   Classic Banker's (Tier 1)  vs  DBDAA (Tier 2)  vs  DBDAA-WQ (Tier 3, ours)
 *
 * usage: phase5_benchmark [paper|sweep|dsweep|unsafe|repeat|all]
 *   paper  : the paper's three datasets (Tables 2-4)            -> results/phase5/paper.csv
 *   sweep  : c in {0,.25,.5,.75,1} + adversarial, n = 10..6400  -> results/phase5/sweep.csv
 *   dsweep : d = 2..64 (n=400), full-path and c=0.5 workloads   -> results/phase5/dsweep.csv
 *   unsafe : unsafe-state detection and diagnostics              -> results/phase5/unsafe.csv
 *   repeat : headline speed-ups, appended per independent run   -> results/phase5/repeat.csv
 * Every result is validated (verdict agrees with Classic, sequence valid)
 * before it is timed.
 */
#include "algs.h"
#include "../src_original/datasets.h"

static const int ALGS3[3] = {A_CLASSIC_FF, A_DBDAA_MERGE, A_TIER3};
static const char *NICE[3] = {"Classic", "DBDAA", "DBDAA-WQ"};

typedef struct { int *ws, *seq, *aux; } bufs_t;
static bufs_t bufs_new(int n, int d)
{
    bufs_t b = {malloc(sizeof(int) * dl_ws_ints(n, d)), malloc(sizeof(int) * (n + 1)), malloc(sizeof(int) * (2 * n + 2))};
    return b;
}
static void bufs_free(bufs_t *b) { free(b->ws); free(b->seq); free(b->aux); }

/* run all three counted, validate, return stats; exits on any disagreement */
static void count3(const dl_instance *in, bufs_t *B, dl_stats st[3], int verdict[3])
{
    for (int a = 0; a < 3; a++) {
        int len, pl;
        verdict[a] = run_cnt(ALGS3[a], in, B->ws, B->seq, &len, B->aux, &pl, &st[a]);
        if (!dl_validate_cnt(in, B->seq, len, B->ws) || (verdict[a] && len != in->n)) {
            printf("VALIDATION FAILURE (%s)\n", NICE[a]);
            exit(1);
        }
    }
    if (verdict[0] != verdict[1] || verdict[0] != verdict[2]) { printf("VERDICT DISAGREEMENT\n"); exit(1); }
}

/* ------------------------------------------------------------------ */
static void do_paper(void)
{
    printf("== Phase 5.1: the paper's datasets (n=10, d=5) - three-way ==\n");
    FILE *f = fopen("results/phase5/paper.csv", "w");
    fprintf(f, "dataset,alg,verdict,sequence,decision_cmp,total_ops,checks,cycles,t_med_us\n");
    const char *names[3] = {"Best (Table 2)", "Average (Table 3)", "Worst (Table 4)"};
    const int (*MAX[3])[D] = {BEST_MAX, AVG_MAX, WORST_MAX};
    const int (*ALLOC[3])[D] = {BEST_ALLOC, AVG_ALLOC, WORST_ALLOC};
    for (int c = 0; c < 3; c++) {
        inst_t b;
        inst_from_paper(&b, N, D, &MAX[c][0][0], &ALLOC[c][0][0], TOTAL_RESOURCE);
        bufs_t B = bufs_new(N, D);
        dl_stats st[3];
        int v[3];
        count3(&b.in, &B, st, v);
        timing_t tm[3];
        measure(run_fast, ALGS3, 3, &b.in, B.ws, B.seq, B.aux, 0.002, tm);
        printf("%s\n", names[c]);
        for (int a = 0; a < 3; a++) {
            int len, pl;
            dl_stats tmp;
            run_cnt(ALGS3[a], &b.in, B.ws, B.seq, &len, B.aux, &pl, &tmp);
            char seq[128] = "", *p = seq;
            for (int k = 0; k < len; k++) p += sprintf(p, "P%d%s", B.seq[k] + 1, k == len - 1 ? "" : " ");
            printf("  %-9s %-6s <%s>  cmp=%-4lld all_ops=%-4lld checks=%-3lld time=%.3f us\n", NICE[a],
                   v[a] ? "SAFE" : "UNSAFE", seq, st[a].decision_cmp, total_ops(&st[a]), st[a].checks, tm[a].med);
            fprintf(f, "%s,%s,%s,%s,%lld,%lld,%lld,%lld,%.4f\n", names[c], NICE[a], v[a] ? "SAFE" : "UNSAFE", seq,
                    st[a].decision_cmp, total_ops(&st[a]), st[a].checks, st[a].cycles, tm[a].med);
        }
        bufs_free(&B);
        inst_free(&b);
    }
    fclose(f);
    printf("\n");
}

/* ------------------------------------------------------------------ */
static void do_sweep(void)
{
    printf("== Phase 5.2: contention sweep, d=5, 5 instances per point (median time per safety check) ==\n");
    FILE *f = fopen("results/phase5/sweep.csv", "w");
    fprintf(f, "workload,c,n,seed,alg,decision_cmp,total_ops,checks,cycles,t_med_us,t_p25_us,t_p75_us,reps\n");
    const int NS[] = {10, 25, 50, 100, 200, 400, 800, 1600, 3200, 6400};
    const double CS[] = {0.0, 0.25, 0.5, 0.75, 1.0, -1.0};      /* -1 = adversarial */
    printf("%-12s %5s | %12s %12s %12s | %10s %10s %10s | %8s %8s\n", "workload", "n", "Classic cmp", "DBDAA cmp",
           "WQ cmp", "Classic us", "DBDAA us", "WQ us", "WQ/DBDAA", "WQ/Cl.");
    for (int ci = 0; ci < 6; ci++)
        for (int k = 0; k < 10; k++) {
            int n = NS[k];
            double C[3] = {0}, T[3] = {0};
            const int seeds = 5;
            for (int s = 0; s < seeds; s++) {
                inst_t b;
                unsigned long long seed = 9000000ULL + 100000ULL * ci + 10ULL * n + s;
                if (CS[ci] >= 0) gen_dependency(&b, n, 5, CS[ci], seed);
                else gen_adversarial(&b, n, 5, seed);
                bufs_t B = bufs_new(n, 5);
                dl_stats st[3];
                int v[3];
                count3(&b.in, &B, st, v);
                timing_t tm[3];
                measure(run_fast, ALGS3, 3, &b.in, B.ws, B.seq, B.aux, 0.002, tm);
                for (int a = 0; a < 3; a++) {
                    C[a] += (double)st[a].decision_cmp / seeds;
                    T[a] += tm[a].med / seeds;
                    fprintf(f, "%s,%.2f,%d,%d,%s,%lld,%lld,%lld,%lld,%.4f,%.4f,%.4f,%ld\n",
                            CS[ci] >= 0 ? "dependency" : "adversarial", CS[ci] >= 0 ? CS[ci] : -1, n, s,
                            ALG_NAME[ALGS3[a]], st[a].decision_cmp, total_ops(&st[a]), st[a].checks, st[a].cycles,
                            tm[a].med, tm[a].p25, tm[a].p75, tm[a].reps);
                }
                bufs_free(&B);
                inst_free(&b);
            }
            char wl[16];
            if (CS[ci] >= 0) snprintf(wl, sizeof wl, "c=%.2f", CS[ci]); else snprintf(wl, sizeof wl, "adversarial");
            printf("%-12s %5d | %12.0f %12.0f %12.0f | %10.2f %10.2f %10.2f | %7.2fx %7.2fx\n", wl, n, C[0], C[1], C[2],
                   T[0], T[1], T[2], T[1] / T[2], T[0] / T[2]);
            fflush(stdout);
        }
    fclose(f);
    printf("  (WQ/DBDAA and WQ/Cl. = speed-up of DBDAA-WQ; >1 means DBDAA-WQ is faster)\n\n");
}

/* ------------------------------------------------------------------ */
static void gen_fullpath(inst_t *b, int n, int d, unsigned long long seed)
{
    rng_t r = {seed};
    inst_alloc(b, n, d);
    for (int j = 0; j < d; j++) b->avail[j] = 1000 * (j + 1);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < d; j++) {
            b->alloc[i * d + j] = rng_int(&r, 0, 3);
            b->need[i * d + j] = rng_int(&r, 0, b->avail[j]);
        }
}

static void do_dsweep(void)
{
    printf("== Phase 5.3: resource-type sweep d = 2..64 (n = 400) ==\n");
    FILE *f = fopen("results/phase5/dsweep.csv", "w");
    fprintf(f, "workload,d,alg,decision_cmp,total_ops,checks,t_med_us\n");
    const int ds[] = {2, 4, 8, 16, 32, 64};
    printf("%-10s %3s | %10s %10s %10s | %9s %9s %9s\n", "workload", "d", "Classic ops", "DBDAA ops", "WQ ops",
           "Classic", "DBDAA", "WQ (us)");
    for (int w = 0; w < 2; w++)
        for (int k = 0; k < 6; k++) {
            int d = ds[k], n = 400;
            inst_t b;
            if (w == 0) gen_fullpath(&b, n, d, 55 + d);
            else gen_dependency(&b, n, d, 0.5, 77 + d);
            bufs_t B = bufs_new(n, d);
            dl_stats st[3];
            int v[3];
            count3(&b.in, &B, st, v);
            timing_t tm[3];
            measure(run_fast, ALGS3, 3, &b.in, B.ws, B.seq, B.aux, 0.002, tm);
            printf("%-10s %3d | %10lld %10lld %10lld | %9.2f %9.2f %9.2f\n", w ? "dep c=0.5" : "full-path", d,
                   total_ops(&st[0]), total_ops(&st[1]), total_ops(&st[2]), tm[0].med, tm[1].med, tm[2].med);
            for (int a = 0; a < 3; a++)
                fprintf(f, "%s,%d,%s,%lld,%lld,%lld,%.4f\n", w ? "dep_c0.5" : "fullpath", d, ALG_NAME[ALGS3[a]],
                        st[a].decision_cmp, total_ops(&st[a]), st[a].checks, tm[a].med);
            bufs_free(&B);
            inst_free(&b);
        }
    fclose(f);
    printf("\n");
}

/* ------------------------------------------------------------------ */
static void do_unsafe(void)
{
    printf("== Phase 5.4: unsafe states - verdict, cost and diagnostics ==\n");
    FILE *f = fopen("results/phase5/unsafe.csv", "w");
    fprintf(f, "n,stuck,alg,verdict,placed,reported_blocked,decision_cmp,total_ops,t_med_us\n");
    const int ns[] = {100, 1000, 3200};
    for (int k = 0; k < 3; k++) {
        int n = ns[k], s = n / 20;
        inst_t b;
        gen_unsafe(&b, n, 5, 0.5, s, 31000 + n);
        bufs_t B = bufs_new(n, 5);
        dl_stats st[3];
        int v[3];
        count3(&b.in, &B, st, v);
        timing_t tm[3];
        measure(run_fast, ALGS3, 3, &b.in, B.ws, B.seq, B.aux, 0.002, tm);
        printf("n=%d, %d mutually blocked processes\n", n, s);
        for (int a = 0; a < 3; a++) {
            int len, pl;
            dl_stats t2;
            run_cnt(ALGS3[a], &b.in, B.ws, B.seq, &len, B.aux, &pl, &t2);
            const char *diag = a == 0 ? "none (only 'unsafe')" : a == 1 ? "process list (PUS)" : "process + blocking resource + shortfall";
            printf("  %-9s %-6s placed=%-5d blocked_reported=%-4d cmp=%-8lld time=%9.2f us  diagnostics: %s\n", NICE[a],
                   v[a] ? "SAFE" : "UNSAFE", len, a == 0 ? 0 : pl, st[a].decision_cmp, tm[a].med, diag);
            fprintf(f, "%d,%d,%s,%s,%d,%d,%lld,%lld,%.4f\n", n, s, NICE[a], v[a] ? "SAFE" : "UNSAFE", len, a == 0 ? 0 : pl,
                    st[a].decision_cmp, total_ops(&st[a]), tm[a].med);
            if (a == 2 && k == 0) {           /* show the diagnostic DBDAA-WQ emits */
                printf("            first blocked processes reported by DBDAA-WQ:");
                int work[8];
                for (int j = 0; j < 5; j++) work[j] = b.avail[j];
                for (int q = 0; q < len; q++) for (int j = 0; j < 5; j++) work[j] += b.alloc[B.seq[q] * 5 + j];
                for (int q = 0; q < pl && q < 3; q++) {
                    int p = B.aux[q], L = B.aux[n + q];
                    printf(" P%d waits for R%d (needs %d, %d free)%s", p + 1, L + 1, b.need[p * 5 + L], work[L],
                           q < 2 && q < pl - 1 ? ";" : "");
                }
                printf("\n");
            }
        }
        bufs_free(&B);
        inst_free(&b);
    }
    fclose(f);
    printf("\n");
}

/* ------------------------------------------------------------------ */
static void do_repeat(void)
{
    /* headline points, appended so several independent process runs can be compared */
    FILE *chk = fopen("results/phase5/repeat.csv", "r");   /* header only for a new file */
    int fresh = chk == NULL;
    if (chk) fclose(chk);
    FILE *f = fopen("results/phase5/repeat.csv", "a");
    if (fresh) fprintf(f, "run_tag,workload,n,alg,t_med_us\n");
    char tag[32];
    snprintf(tag, sizeof tag, "%.0f", now_sec() * 1000);
    printf("== Phase 5.5: headline speed-ups, independent run %s (n=3200, mean of 3 instances) ==\n", tag);
    const double CS[] = {0.0, 0.5, 0.75, 1.0, -1.0};
    for (int ci = 0; ci < 5; ci++) {
        double T[3] = {0};
        for (int s = 0; s < 3; s++) {
            inst_t b;
            if (CS[ci] >= 0) gen_dependency(&b, 3200, 5, CS[ci], 123000ULL + 10 * ci + s);
            else gen_adversarial(&b, 3200, 5, 123000ULL + s);
            bufs_t B = bufs_new(3200, 5);
            dl_stats st[3];
            int v[3];
            count3(&b.in, &B, st, v);
            timing_t tm[3];
            measure(run_fast, ALGS3, 3, &b.in, B.ws, B.seq, B.aux, 0.002, tm);
            for (int a = 0; a < 3; a++) T[a] += tm[a].med / 3;
            bufs_free(&B);
            inst_free(&b);
        }
        char wl[16];
        if (CS[ci] >= 0) snprintf(wl, sizeof wl, "c=%.2f", CS[ci]); else snprintf(wl, sizeof wl, "adversarial");
        for (int a = 0; a < 3; a++) fprintf(f, "%s,%s,3200,%s,%.4f\n", tag, wl, ALG_NAME[ALGS3[a]], T[a]);
        printf("  %-12s Classic %10.1f us  DBDAA %10.1f us  DBDAA-WQ %9.1f us   WQ vs DBDAA %6.2fx   WQ vs Classic %6.2fx\n",
               wl, T[0], T[1], T[2], T[1] / T[2], T[0] / T[2]);
    }
    fclose(f);
    printf("\n");
}

int main(int argc, char **argv)
{
    bench_setup();
    ensure_dir("results");
    ensure_dir("results/phase5");
    const char *m = argc > 1 ? argv[1] : "all";
    int all = !strcmp(m, "all");
    if (all || !strcmp(m, "paper")) do_paper();
    if (all || !strcmp(m, "unsafe")) do_unsafe();
    if (all || !strcmp(m, "dsweep")) do_dsweep();
    if (all || !strcmp(m, "sweep")) do_sweep();
    if (all || !strcmp(m, "repeat")) do_repeat();
    return 0;
}
