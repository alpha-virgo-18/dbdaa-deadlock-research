/*
 * phase1_reconcile.c
 * Project: OS Research Project - Deadlock Avoidance (Huzaifa, BSSE)
 *
 * PURPOSE
 *   Phase 1 found that our original implementations reproduce the paper's
 *   DBDAA safe sequences but NOT all of the paper's comparison counts
 *   (Table 8 of Zohora et al., PLOS ONE 19(9):e0310807, 2024), and that the
 *   Classic Banker's safe sequences for Tables 2 and 3 differ from the
 *   sequences printed in the paper's text (p.14-15).
 *
 *   This file tests two explicit, falsifiable hypotheses about the paper's
 *   (unstated) counting conventions:
 *
 *   H1 (Classic Banker's): the paper's "Original Banker's" column was produced
 *       by the variant that RESTARTS the scan from P1 after every grant, and
 *       compares all d resource types of every visited process (full-scan).
 *       Prediction: exactly 85 / 100 / 125 comparisons, and exactly the three
 *       safe sequences printed on p.14-15.
 *
 *   H2 (DBDAA): the paper counts the "||" test of Algorithm 1 line 24 with
 *       short-circuit semantics (stop after the first true operand) and its
 *       Table 8 reports ONLY THE FIRST CYCLE, i.e. before the processes in
 *       Primary_Unsafe_Sequence are re-checked.
 *       Prediction: cycle-1 counts exactly 10 / 36 / 70, and the cycle-1 safe
 *       sequences + Primary_Unsafe_Sequences printed on p.15.
 *
 *   The original source files in src_original/ are NOT modified.
 */

#include <stdio.h>
#include <string.h>
#include "../src_original/datasets.h"

/* ------------------------------------------------------------------ */
/* Classic Banker's: two scan policies x two counting policies         */
/* ------------------------------------------------------------------ */
enum { SCAN_CONTINUE = 0, SCAN_RESTART = 1 };

static long classic(const int Max[N][D], const int Alloc[N][D], int scan_policy,
                    int fail_fast, int seq[N], int *seq_len)
{
    int Need[N][D], Work[D], Finish[N] = {0};
    long cmp = 0;
    for (int j = 0; j < D; j++) {
        int s = 0;
        for (int i = 0; i < N; i++) s += Alloc[i][j];
        Work[j] = TOTAL_RESOURCE[j] - s;
    }
    for (int i = 0; i < N; i++)
        for (int j = 0; j < D; j++) Need[i][j] = Max[i][j] - Alloc[i][j];

    *seq_len = 0;
    int progress = 1;
    while (progress && *seq_len < N) {
        progress = 0;
        for (int i = 0; i < N; i++) {
            if (Finish[i]) continue;
            int ok = 1;
            for (int j = 0; j < D; j++) {
                cmp++;
                if (Need[i][j] > Work[j]) { ok = 0; if (fail_fast) break; }
            }
            if (ok) {
                for (int j = 0; j < D; j++) Work[j] += Alloc[i][j];
                Finish[i] = 1;
                seq[(*seq_len)++] = i;
                progress = 1;
                if (scan_policy == SCAN_RESTART) break; /* go back to P1 */
            }
        }
    }
    return cmp;
}

/* ------------------------------------------------------------------ */
/* DBDAA single-process check, with selectable counting of line 24     */
/* ------------------------------------------------------------------ */
static int dbdaa_check(const int Need_i[D], const int Avail[D], int short_circuit, long *cmp)
{
    int marked[D] = {0};
    for (int k = 1; ; k++) {
        if (k <= D / 2) {
            int maxneed = -1, L1 = -1, mina = 0, L2 = -1;
            for (int j = 0; j < D; j++) {
                if (marked[j]) continue;
                if (Need_i[j] > maxneed) { maxneed = Need_i[j]; L1 = j; }
                if (L2 == -1 || Avail[j] < mina) { mina = Avail[j]; L2 = j; }
            }
            (*cmp)++;                                   /* Max_Need <= Min_A ? */
            if (maxneed <= mina) return 1;
            (*cmp)++;                                   /* Need[L1] > Avail[L1] ? */
            int c1 = Need_i[L1] > Avail[L1];
            if (c1 && short_circuit) return 0;
            (*cmp)++;                                   /* Need[L2] > Avail[L2] ? */
            int c2 = Need_i[L2] > Avail[L2];
            if (c1 || c2) return 0;
            marked[L1] = marked[L2] = 1;
        } else {
            int L3 = -1;
            for (int j = 0; j < D; j++) if (!marked[j]) { L3 = j; break; }
            if (L3 == -1) return 1;
            (*cmp)++;                                   /* Need[L3] > Avail[L3] ? */
            return Need_i[L3] <= Avail[L3];
        }
    }
}

typedef struct {
    long cmp_cycle[N + 1];
    int  seq_cycle[N + 1][N], len_cycle[N + 1];
    int  pus_after_cycle1[N], pus_len1;
    int  cycles;
    long total;
} DbdaaTrace;

static void dbdaa(const int Max[N][D], const int Alloc[N][D], int short_circuit, DbdaaTrace *t)
{
    int Need[N][D], MaxNeed[N], Avail[D];
    memset(t, 0, sizeof *t);
    for (int j = 0; j < D; j++) {
        int s = 0;
        for (int i = 0; i < N; i++) s += Alloc[i][j];
        Avail[j] = TOTAL_RESOURCE[j] - s;
    }
    for (int i = 0; i < N; i++) {
        MaxNeed[i] = -1;
        for (int j = 0; j < D; j++) {
            Need[i][j] = Max[i][j] - Alloc[i][j];
            if (Need[i][j] > MaxNeed[i]) MaxNeed[i] = Need[i][j];
        }
    }
    int q[N], qn = N;
    for (int i = 0; i < N; i++) q[i] = i;
    for (int a = 1; a < N; a++) {                 /* stable insertion sort = SRQ */
        int key = q[a], b = a - 1;
        while (b >= 0 && MaxNeed[q[b]] > MaxNeed[key]) { q[b + 1] = q[b]; b--; }
        q[b + 1] = key;
    }
    while (qn > 0) {
        int c = t->cycles++;
        int nq[N], nn = 0;
        for (int x = 0; x < qn; x++) {
            int i = q[x];
            if (dbdaa_check(Need[i], Avail, short_circuit, &t->cmp_cycle[c])) {
                for (int j = 0; j < D; j++) Avail[j] += Alloc[i][j];
                t->seq_cycle[c][t->len_cycle[c]++] = i;
            } else nq[nn++] = i;
        }
        if (c == 0) { memcpy(t->pus_after_cycle1, nq, sizeof(int) * nn); t->pus_len1 = nn; }
        t->total += t->cmp_cycle[c];
        if (t->len_cycle[c] == 0) break;          /* no progress: unsafe */
        memcpy(q, nq, sizeof(int) * nn); qn = nn;
    }
}

static void print_seq(const int *s, int n)
{
    printf("<");
    for (int k = 0; k < n; k++) printf("P%d%s", s[k] + 1, k == n - 1 ? "" : ", ");
    printf(">");
}

static int seq_equals(const int *s, int n, const int *paper, int pn)
{
    if (n != pn) return 0;
    for (int k = 0; k < n; k++) if (s[k] != paper[k] - 1) return 0;
    return 1;
}

int main(void)
{
    const char *names[3] = {"Best (Table 2)", "Average (Table 3)", "Worst (Table 4)"};
    const int (*MAX[3])[D] = {BEST_MAX, AVG_MAX, WORST_MAX};
    const int (*ALLOC[3])[D] = {BEST_ALLOC, AVG_ALLOC, WORST_ALLOC};

    /* Values printed in the paper (Table 8, p.14; sequences p.14-15) */
    const long paper_classic[3] = {85, 100, 125};
    const long paper_dbdaa[3]   = {10, 36, 70};
    const int paper_classic_seq[3][N] = {
        {7, 1, 2, 4, 3, 5, 6, 8, 9, 10},
        {4, 5, 6, 1, 2, 3, 8, 7, 9, 10},
        {3, 2, 7, 4, 9, 1, 10, 5, 6, 8}};
    const int paper_dbdaa_safe[3][N] = {
        {10, 7, 9, 4, 2, 1, 5, 3, 6, 8},
        {4, 6, 5, 1, 2, 9, 8, 10},
        {3, 2, 7, 4, 9, 1, 10, 5}};
    const int paper_dbdaa_safe_len[3] = {10, 8, 8};
    const int paper_dbdaa_pus[3][2] = {{0, 0}, {3, 7}, {6, 8}};
    const int paper_dbdaa_pus_len[3] = {0, 2, 2};

    int all_ok = 1;

    printf("=====================================================================\n");
    printf(" H1: Classic Banker's - which variant reproduces the paper's Table 8?\n");
    printf("=====================================================================\n");
    printf("%-18s | %-9s | %-22s %-22s %-22s %-22s\n", "Dataset", "Paper",
           "continue+fail-fast", "continue+full-scan", "restart+fail-fast", "restart+full-scan");
    for (int c = 0; c < 3; c++) {
        int seq[N], len;
        long v[4];
        int seq_ok[4];
        int idx = 0;
        for (int sp = 0; sp < 2; sp++)
            for (int ff = 1; ff >= 0; ff--) {
                v[idx] = classic(MAX[c], ALLOC[c], sp, ff, seq, &len);
                seq_ok[idx] = seq_equals(seq, len, paper_classic_seq[c], N);
                idx++;
            }
        printf("%-18s | %-9ld |", names[c], paper_classic[c]);
        for (int k = 0; k < 4; k++) {
            char cell[40];
            snprintf(cell, sizeof cell, "%ld %s seq:%s", v[k], v[k] == paper_classic[c] ? "(=)" : "   ",
                     seq_ok[k] ? "match" : "DIFF");
            printf(" %-22s", cell);
        }
        printf("\n");
        if (v[3] != paper_classic[c] || !seq_ok[3]) all_ok = 0;
    }
    printf("\nRestart+full-scan safe sequences vs. paper text:\n");
    for (int c = 0; c < 3; c++) {
        int seq[N], len;
        classic(MAX[c], ALLOC[c], SCAN_RESTART, 0, seq, &len);
        printf("  %-18s ours ", names[c]); print_seq(seq, len);
        printf("\n  %-18s paper<", "");
        for (int k = 0; k < N; k++) printf("P%d%s", paper_classic_seq[c][k], k == N - 1 ? "" : ", ");
        printf(">  -> %s\n", seq_equals(seq, len, paper_classic_seq[c], N) ? "EXACT MATCH" : "DIFFERENT");
    }

    printf("\n=====================================================================\n");
    printf(" H2: DBDAA - per-cycle comparison counts (short-circuit '||' counting)\n");
    printf("=====================================================================\n");
    printf("%-18s | %-6s | %-8s %-8s %-8s | %-13s | %s\n", "Dataset", "Paper", "cycle1", "cycle2",
           "TOTAL", "orig.counting", "cycles");
    for (int c = 0; c < 3; c++) {
        DbdaaTrace sc, both;
        dbdaa(MAX[c], ALLOC[c], 1, &sc);
        dbdaa(MAX[c], ALLOC[c], 0, &both);
        printf("%-18s | %-6ld | %-8ld %-8ld %-8ld | %-13ld | %d   %s\n", names[c], paper_dbdaa[c],
               sc.cmp_cycle[0], sc.cmp_cycle[1], sc.total, both.total, sc.cycles,
               sc.cmp_cycle[0] == paper_dbdaa[c] ? "cycle-1 == paper (EXACT)" : "cycle-1 != paper");
        if (sc.cmp_cycle[0] != paper_dbdaa[c]) all_ok = 0;
    }
    printf("\nDBDAA cycle-1 Safe_Sequence / Primary_Unsafe_Sequence vs. paper text (p.15):\n");
    for (int c = 0; c < 3; c++) {
        DbdaaTrace t;
        dbdaa(MAX[c], ALLOC[c], 1, &t);
        int safe_ok = seq_equals(t.seq_cycle[0], t.len_cycle[0], paper_dbdaa_safe[c], paper_dbdaa_safe_len[c]);
        int pus_ok = seq_equals(t.pus_after_cycle1, t.pus_len1, paper_dbdaa_pus[c], paper_dbdaa_pus_len[c]);
        printf("  %-18s Safe ", names[c]); print_seq(t.seq_cycle[0], t.len_cycle[0]);
        printf("  PUS "); print_seq(t.pus_after_cycle1, t.pus_len1);
        printf("  -> safe:%s pus:%s\n", safe_ok ? "MATCH" : "DIFF", pus_ok ? "MATCH" : "DIFF");
        if (t.cycles > 1) {
            printf("  %-18s cycle-2 re-check resolves ", ""); print_seq(t.seq_cycle[1], t.len_cycle[1]);
            printf(" using %ld more comparisons (NOT counted in the paper's Table 8)\n", t.cmp_cycle[1]);
        }
        if (!safe_ok || !pus_ok) all_ok = 0;
    }
    printf("\nOVERALL: %s\n", all_ok ? "H1 and H2 CONFIRMED - all 6 paper numbers and all sequences reproduced exactly"
                                     : "at least one prediction FAILED (see table)");
    return all_ok ? 0 : 1;
}
