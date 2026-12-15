/*
 * phase4_select.c - Phase 4 design selection (evidence before choice)
 *
 * Candidate changes to DBDAA's queue discipline, each measured on every
 * regime (loose, moderate, tight, adversarial) before one is chosen:
 *   abl_dbdaa_radix  : only the SRQ comparison sort -> linear radix sort
 *   abl_dbdaa_nosort : only the SRQ sort removed (cyclic re-scan kept)
 *   abl_wq_arrival   : only wait queues (no SRQ, arrival order)
 *   abl_wq_eager     : SRQ via radix + wait queues tested after every release
 *   dbdaa_wq         : SRQ via radix + wait queues re-queued at cycle ends
 */
#include "algs.h"

int main(void)
{
    bench_setup();
    ensure_dir("results");
    ensure_dir("results/phase4");
    FILE *f = fopen("results/phase4/selection.csv", "w");
    fprintf(f, "workload,n,seed,alg,decision_cmp,total_ops,checks,t_med_us\n");
    const int algs[] = {A_CLASSIC_FF, A_DBDAA_MERGE, A_DBDAA_RADIX, A_DBDAA_NOSORT, A_WQ_ARRIVAL, A_WQ_EAGER, A_TIER3};
    const int na = 7;
    const char *wl[] = {"loose c=0", "moderate c=0.5", "high c=0.75", "tight c=1", "adversarial"};
    const double cs[] = {0.0, 0.5, 0.75, 1.0, -1};
    const int ns[] = {10, 100, 1000, 3200};
    printf("Median wall-clock time (us) and decision comparisons, mean over 3 seeds\n");
    printf("%-15s %5s |", "workload", "n");
    for (int a = 0; a < na; a++) printf(" %17s", ALG_NAME[algs[a]]);
    printf("\n");
    for (int w = 0; w < 5; w++)
        for (int k = 0; k < 4; k++) {
            int n = ns[k];
            double T[8] = {0}, C[8] = {0};
            for (int s = 0; s < 3; s++) {
                inst_t b;
                if (cs[w] >= 0) gen_dependency(&b, n, 5, cs[w], 5550000ULL + 1000 * n + 10 * w + s);
                else gen_adversarial(&b, n, 5, 5550000ULL + 1000 * n + s);
                int *ws = malloc(sizeof(int) * dl_ws_ints(n, 5)), *seq = malloc(sizeof(int) * n),
                    *aux = malloc(sizeof(int) * 2 * n);
                dl_stats st[8];
                for (int a = 0; a < na; a++) {
                    int len, pl;
                    if (!run_cnt(algs[a], &b.in, ws, seq, &len, aux, &pl, &st[a]) ||
                        !dl_validate_cnt(&b.in, seq, len, ws)) { printf("BUG\n"); return 1; }
                    C[a] += st[a].decision_cmp / 3.0;
                }
                timing_t tm[8];
                measure(run_fast, algs, na, &b.in, ws, seq, aux, 0.002, tm);
                for (int a = 0; a < na; a++) {
                    T[a] += tm[a].med / 3.0;
                    fprintf(f, "%s,%d,%d,%s,%lld,%lld,%lld,%.4f\n", wl[w], n, s, ALG_NAME[algs[a]], st[a].decision_cmp,
                            total_ops(&st[a]), st[a].checks, tm[a].med);
                }
                free(ws); free(seq); free(aux);
                inst_free(&b);
            }
            printf("%-15s %5d |", wl[w], n);
            for (int a = 0; a < na; a++) printf(" %8.1fus %7.0f", T[a], C[a]);
            printf("\n");
            fflush(stdout);
        }
    fclose(f);
    return 0;
}
