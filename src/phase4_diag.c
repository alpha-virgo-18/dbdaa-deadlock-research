/*
 * phase4_diag.c - Phase 4 diagnostic: why was the first DBDAA-WQ design
 * (wait queues tested after EVERY release, "eager") slower than the
 * radix-only variant at moderate/high contention?
 *
 * Prints the full operation breakdown for: DBDAA (merge), radix-only DBDAA,
 * eager-wake DBDAA-WQ (first design) and cycle-wake DBDAA-WQ (final design)
 * on the same instances used by phase4_select.c (n=3200, d=5).
 */
#include "algs.h"

int main(void)
{
    bench_setup();
    ensure_dir("results");
    ensure_dir("results/phase4");
    FILE *f = fopen("results/phase4/diag.csv", "w");
    fprintf(f, "workload,seed,alg,decision_cmp,scan_cmp,sort_cmp,struct_cmp,aux_ops,checks,cycles,wakeups,t_med_us\n");
    const int algs[] = {A_DBDAA_MERGE, A_DBDAA_RADIX, A_WQ_EAGER, A_TIER3};
    const char *wl[] = {"moderate c=0.5", "high c=0.75"};
    const double cs[] = {0.5, 0.75};
    const int widx[] = {1, 2};                 /* same seeds as phase4_select.c */
    const int n = 3200;
    printf("%-15s %4s %-16s %9s %9s %9s %9s %9s %7s %7s %8s %9s\n", "workload", "seed", "alg", "decision", "scan",
           "sort", "struct", "aux", "checks", "cycles", "wakeups", "time_us");
    for (int w = 0; w < 2; w++)
        for (int s = 0; s < 3; s++) {
            inst_t b;
            gen_dependency(&b, n, 5, cs[w], 5550000ULL + 1000 * n + 10 * widx[w] + s);
            int *ws = malloc(sizeof(int) * dl_ws_ints(n, 5)), *seq = malloc(sizeof(int) * n),
                *aux = malloc(sizeof(int) * 2 * n);
            timing_t tm[4];
            measure(run_fast, algs, 4, &b.in, ws, seq, aux, 0.002, tm);
            for (int a = 0; a < 4; a++) {
                dl_stats st;
                int len, pl;
                run_cnt(algs[a], &b.in, ws, seq, &len, aux, &pl, &st);
                printf("%-15s %4d %-16s %9lld %9lld %9lld %9lld %9lld %7lld %7lld %8lld %9.1f\n", wl[w], s,
                       ALG_NAME[algs[a]], st.decision_cmp, st.scan_cmp, st.sort_cmp, st.struct_cmp, st.aux_ops,
                       st.checks, st.cycles, st.wakeups, tm[a].med);
                fprintf(f, "%s,%d,%s,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%.4f\n", wl[w], s, ALG_NAME[algs[a]],
                        st.decision_cmp, st.scan_cmp, st.sort_cmp, st.struct_cmp, st.aux_ops, st.checks, st.cycles,
                        st.wakeups, tm[a].med);
            }
            free(ws); free(seq); free(aux);
            inst_free(&b);
        }
    fclose(f);
    return 0;
}
