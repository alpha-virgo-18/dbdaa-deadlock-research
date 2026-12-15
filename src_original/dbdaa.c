/*
 * dbdaa.c
 * Name   : Huzaifa
 * Project: OS Research Project - Deadlock Avoidance
 * Proposed algorithm reproduced from:
 *   Zohora, M.F., Farhin, F., Kaiser, M.S. "DBDAA: A real-time approach to
 *   Dynamic Banker's Deadlock Avoidance Algorithm with optimized time
 *   complexity." PLOS ONE 19(9): e0310807 (2024).
 *
 * Core idea (my own implementation of the algorithm described in the
 * paper, not copied from it): sort processes by ascending Max_Need, then
 * check each one against Available by comparing only a PAIR of resource
 * types at a time (the process's largest remaining need vs the system's
 * scarcest resource) instead of checking every resource type individually
 * -- this is what cuts the number of comparisons down from O(n*d) per
 * process to close to O(1) per process in the best case.
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "datasets.h"

static long g_comparisons;

/* Checks one process against the current Available[] vector using the
 * paired marking strategy described in the paper.
 * Returns 1 if the process can safely complete right now, 0 if it must
 * be deferred to the Primary_Unsafe_Sequence for a later retry. */
static int safety_check_process(const int Need_i[D], const int Available[D])
{
    int marked[D] = {0};
    int marked_count = 0;
    int k = 1;

    while (1) {
        if (k <= D / 2) {
            /* find Max_Need among unmarked resources (process side)
             * and Min_A among unmarked resources (system side)        */
            int maxneed = -1, L1 = -1;
            int mina = -1, L2 = -1;
            for (int j = 0; j < D; j++) {
                if (marked[j]) continue;
                if (Need_i[j] > maxneed) { maxneed = Need_i[j]; L1 = j; }
                if (mina == -1 || Available[j] < mina) { mina = Available[j]; L2 = j; }
            }
            g_comparisons++;                       /* Max_Need <= Min_A ? */
            if (maxneed <= mina) {
                return 1;                           /* safe: go complete  */
            }
            g_comparisons++;                       /* Need[i,L1] > Available[L1] ? */
            int cond1 = Need_i[L1] > Available[L1];
            g_comparisons++;                       /* Need[i,L2] > Available[L2] ? */
            int cond2 = Need_i[L2] > Available[L2];
            if (cond1 || cond2) {
                return 0;                           /* defer: Primary_Unsafe_Sequence */
            }
            marked[L1] = 1; marked[L2] = 1; marked_count += (L1 == L2) ? 1 : 2;
            k++;
            continue;
        } else {
            /* at most one resource type left unmarked (d odd) */
            int L3 = -1;
            for (int j = 0; j < D; j++) if (!marked[j]) { L3 = j; break; }
            if (L3 == -1) return 1;                 /* nothing left: safe */
            g_comparisons++;                        /* Need[i,L3] > Available[L3] ? */
            if (Need_i[L3] > Available[L3]) return 0;
            return 1;
        }
    }
}

/* Returns 1 if a full safe sequence was found, 0 if genuinely deadlocked. */
int dbdaa_safety(const int Maximum[N][D], const int Allocation[N][D], int safe_seq[N])
{
    int Need[N][D], Max_Need[N];
    int Available[D];

    for (int j = 0; j < D; j++) {
        int sum = 0;
        for (int i = 0; i < N; i++) sum += Allocation[i][j];
        Available[j] = TOTAL_RESOURCE[j] - sum;
    }
    for (int i = 0; i < N; i++) {
        int mx = -1;
        for (int j = 0; j < D; j++) {
            Need[i][j] = Maximum[i][j] - Allocation[i][j];
            if (Need[i][j] > mx) mx = Need[i][j];
        }
        Max_Need[i] = mx;
    }

    /* SRQ: indices sorted ascending by Max_Need (simple insertion sort,
     * matching the paper's "Sort(RQ)" step) */
    int srq[N];
    for (int i = 0; i < N; i++) srq[i] = i;
    for (int a = 1; a < N; a++) {
        int key = srq[a], kv = Max_Need[key], b = a - 1;
        while (b >= 0 && Max_Need[srq[b]] > kv) { srq[b + 1] = srq[b]; b--; }
        srq[b + 1] = key;
    }

    g_comparisons = 0;
    int queue[N], qlen = N;
    for (int i = 0; i < N; i++) queue[i] = srq[i];

    int seq_len = 0;
    int rounds = 0;

    while (qlen > 0) {
        rounds++;
        int next_queue[N], next_len = 0;
        int progressed = 0;

        for (int q = 0; q < qlen; q++) {
            int i = queue[q];
            if (safety_check_process(Need[i], Available)) {
                for (int j = 0; j < D; j++) Available[j] += Allocation[i][j];
                safe_seq[seq_len++] = i;
                progressed = 1;
            } else {
                next_queue[next_len++] = i;          /* Primary_Unsafe_Sequence */
            }
        }

        if (!progressed) {
            /* a full cycle made no progress: genuinely unsafe/deadlocked */
            break;
        }
        for (int i = 0; i < next_len; i++) queue[i] = next_queue[i];
        qlen = next_len;
    }

    printf("  (resolved in %d cycle%s)\n", rounds, rounds == 1 ? "" : "s");
    return seq_len == N;
}

static void run_case(const char *name, const int Maximum[N][D], const int Allocation[N][D])
{
    int safe_seq[N];
    struct timespec t0, t1;

    clock_gettime(CLOCK_MONOTONIC, &t0);
    int ok = dbdaa_safety(Maximum, Allocation, safe_seq);
    clock_gettime(CLOCK_MONOTONIC, &t1);

    double us = (t1.tv_sec - t0.tv_sec) * 1e6 + (t1.tv_nsec - t0.tv_nsec) / 1e3;

    printf("== DBDAA : %s ==\n", name);
    if (ok) {
        printf("Safe sequence: ");
        for (int k = 0; k < N; k++) printf("P%d%s", safe_seq[k] + 1, k == N - 1 ? "\n" : ", ");
    } else {
        printf("System is UNSAFE\n");
    }
    printf("Comparisons : %ld\n", g_comparisons);
    printf("Time        : %.3f microseconds\n\n", us);
}

int main(void)
{
    run_case("Best case (Table 2)", BEST_MAX, BEST_ALLOC);
    run_case("Average case (Table 3)", AVG_MAX, AVG_ALLOC);
    run_case("Worst case (Table 4)", WORST_MAX, WORST_ALLOC);
    return 0;
}
