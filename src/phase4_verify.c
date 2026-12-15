/*
 * phase4_verify.c - Phase 4: correctness evidence for Tier 3 (DBDAA-WQ)
 *
 *  V1 differential test vs Classic Banker's (ground truth) on 50,000 random
 *     safe AND unsafe states: same verdict, every safe sequence valid, the
 *     reported blocked set equals the set Classic cannot finish, and every
 *     blocked process really has Need > Available on its reported resource.
 *  V2 the proven bound "at most n(d+1) checks" holds on every instance.
 *  V3 counted build and timed build produce identical sequences.
 *  V4 the paper's three datasets (Tables 2-4).
 */
#include "algs.h"
#include "../src_original/datasets.h"

int main(void)
{
    printf("== V1-V3: DBDAA-WQ differential verification against Classic Banker's ==\n");
    long tested = 0, unsafe_n = 0, fail = 0;
    double worst_ratio = 0;   /* max over instances of checks / bound, bound = n(d+2) cycle mode, n(d+1) eager */
    for (int t = 0; t < 50000; t++) {
        rng_t r = {424242 + t};
        int n = rng_int(&r, 1, 80), d = rng_int(&r, 1, 10), kind = rng_int(&r, 0, 4);
        double c = rng_int(&r, 0, 100) / 100.0;
        inst_t b;
        if (kind == 0) gen_dependency(&b, n, d, c, 7000 + t);
        else if (kind == 1) gen_unsafe(&b, n < 2 ? 2 : n, d, c, rng_int(&r, 2, 6), 7000 + t);
        else if (kind == 2) gen_generous(&b, n, d, 7000 + t);
        else if (kind == 3 && d >= 2) gen_adversarial(&b, n, d, 7000 + t);
        else {
            inst_alloc(&b, n, d);
            for (int i = 0; i < n * d; i++) { b.alloc[i] = rng_int(&r, 0, 4); b.need[i] = rng_int(&r, 0, 7); }
            for (int j = 0; j < d; j++) b.avail[j] = rng_int(&r, 0, 7);
        }
        n = b.n;
        int *ws = malloc(sizeof(int) * dl_ws_ints(n, d)), *s0 = malloc(sizeof(int) * n),
            *s1 = malloc(sizeof(int) * n), *s2 = malloc(sizeof(int) * n), *aux = malloc(sizeof(int) * 2 * n),
            *aux2 = malloc(sizeof(int) * 2 * n), *fin = calloc(n, sizeof(int)), *work = malloc(sizeof(int) * d);
        int l0, l1, l2, bl, bl2;
        dl_stats st;
        int v0 = dl_classic_cnt(&b.in, ws, 0, 1, &st, s0, &l0);
        int ok = 1;
        for (int var = 0; var < 8; var++) {
            int ord = var >> 2 & 1, ck = var >> 1 & 1, wk = var & 1;
            int v1 = dl_tier3_cnt(&b.in, ws, ord, ck, wk, &st, s1, &l1, aux, aux + n, &bl);
            int v2 = dl_tier3_fast(&b.in, ws, ord, ck, wk, NULL, s2, &l2, aux2, aux2 + n, &bl2);
            if (v1 != v0 || v2 != v1 || l1 != l2 || memcmp(s1, s2, sizeof(int) * l1)) ok = 0;
            if (!dl_validate_cnt(&b.in, s1, l1, ws)) ok = 0;
            if (l1 + bl != n) ok = 0;
            if (l1 != l0) ok = 0;                       /* same number finished as Classic */
            /* blocked set == processes Classic could not finish */
            memset(fin, 0, sizeof(int) * n);
            for (int k = 0; k < l0; k++) fin[s0[k]] = 1;
            for (int k = 0; k < bl; k++) if (fin[aux[k]]) ok = 0;
            /* each blocked process has Need > Available(final) on its resource */
            for (int j = 0; j < d; j++) work[j] = b.avail[j];
            for (int k = 0; k < l1; k++) for (int j = 0; j < d; j++) work[j] += b.alloc[s1[k] * d + j];
            for (int k = 0; k < bl; k++) {
                int p = aux[k], L = aux[n + k];
                if (!(b.need[p * d + L] > work[L])) ok = 0;
            }
            double ratio = (double)st.checks / ((double)n * (d + (wk == DL_WAKE_EAGER ? 1 : 2)));
            if (ratio > 1.0 + 1e-12) ok = 0;
            if (ratio > worst_ratio) worst_ratio = ratio;
        }
        {   /* radix SRQ must give exactly DBDAA's (merge-sort) result */
            int la, lb, pa, pb;
            dl_stats sa, sb;
            int va = dl_dbdaa_cnt(&b.in, ws, DL_SORT_MERGE, 0, &sa, s1, &la, aux, &pa);
            int vb = dl_dbdaa_cnt(&b.in, ws, DL_SORT_RADIX, 0, &sb, s2, &lb, aux2, &pb);
            if (va != vb || la != lb || memcmp(s1, s2, sizeof(int) * la) || sa.decision_cmp != sb.decision_cmp) ok = 0;
        }
        if (!ok) { fail++; if (fail < 6) printf("  FAIL t=%d n=%d d=%d kind=%d\n", t, n, d, kind); }
        tested++;
        unsafe_n += !v0;
        free(ws); free(s0); free(s1); free(s2); free(aux); free(aux2); free(fin); free(work);
        inst_free(&b);
    }
    printf("  instances: %ld (UNSAFE: %ld), 8 variants (order x check x wake mode), counted + timed builds\n", tested, unsafe_n);
    printf("  failures: %ld\n", fail);
    printf("  largest checks / bound observed: %.3f  (bound proven: checks <= n(d+2); <= n(d+1) for eager mode)\n", worst_ratio);
    printf("  -> %s\n\n", fail ? "VERIFICATION FAILED" :
           "verdicts identical to Classic, all sequences valid, blocked sets exact, bound holds");

    printf("== V4: the paper's datasets (Tables 2-4), n=10, d=5 ==\n");
    const char *names[3] = {"Best (Table 2)", "Average (Table 3)", "Worst (Table 4)"};
    const int (*MAX[3])[D] = {BEST_MAX, AVG_MAX, WORST_MAX};
    const int (*ALLOC[3])[D] = {BEST_ALLOC, AVG_ALLOC, WORST_ALLOC};
    for (int c = 0; c < 3; c++) {
        inst_t b;
        inst_from_paper(&b, N, D, &MAX[c][0][0], &ALLOC[c][0][0], TOTAL_RESOURCE);
        int ws[1024], seq[N], aux[2 * N], len, pl;
        dl_stats st;
        int v = run_cnt(A_TIER3, &b.in, ws, seq, &len, aux, &pl, &st);
        printf("  %-18s %s  seq <", names[c], v ? "SAFE" : "UNSAFE");
        for (int k = 0; k < len; k++) printf("P%d%s", seq[k] + 1, k == len - 1 ? "" : ", ");
        printf(">  valid=%s  decision_cmp=%lld checks=%lld wakeups=%lld total_ops=%lld\n",
               dl_validate_cnt(&b.in, seq, len, ws) ? "yes" : "NO", st.decision_cmp, st.checks, st.wakeups,
               total_ops(&st));
        inst_free(&b);
    }
    return fail ? 1 : 0;
}
