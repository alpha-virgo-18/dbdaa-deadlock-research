/*
 * banker_classic.c
 * Name   : Huzaifa
 * Project: OS Research Project - Deadlock Avoidance
 * Baseline: The classical Banker's Algorithm safety check (Silberschatz et al.)
 *
 * Standard textbook version: repeatedly scan all unfinished processes,
 * find one whose Need[i][j] <= Work[j] for every resource type j, "run"
 * it (add its allocation back to Work), and repeat until either every
 * process is finished (system is SAFE) or a full pass finds no runnable
 * process (system is UNSAFE).
 *
 * Every Need[i][j] <= Work[j] evaluation is counted as one "comparison",
 * matching the counting convention used in the paper we are reproducing
 * (Zohora, Farhin & Kaiser, PLOS ONE 2024) so the totals can be compared
 * directly against Table 8 of that paper.
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "datasets.h"

long g_comparisons;

/* Runs the classical Banker's safety algorithm.
 * fail_fast=1: stop checking a process's remaining resource types as soon
 *   as one fails (what any real implementation would do).
 * fail_fast=0: check all D resource types every time, even after one has
 *   already failed (matches how the paper counts "a comparison per
 *   resource type", giving a fairer apples-to-apples number against its
 *   reported Table 8 figures).
 * Returns 1 if a safe sequence was found (and fills safe_seq), 0 otherwise. */
int classic_banker_safety(const int Maximum[N][D], const int Allocation[N][D],
                           int safe_seq[N], int fail_fast)
{
    int Need[N][D];
    int Work[D];
    int Finish[N] = {0};
    int seq_len = 0;

    for (int j = 0; j < D; j++) {
        int allocated_sum = 0;
        for (int i = 0; i < N; i++) allocated_sum += Allocation[i][j];
        Work[j] = TOTAL_RESOURCE[j] - allocated_sum;
    }
    for (int i = 0; i < N; i++)
        for (int j = 0; j < D; j++)
            Need[i][j] = Maximum[i][j] - Allocation[i][j];

    g_comparisons = 0;

    int progress = 1;
    while (progress && seq_len < N) {
        progress = 0;
        for (int i = 0; i < N; i++) {
            if (Finish[i]) continue;

            int can_run = 1;
            for (int j = 0; j < D; j++) {
                g_comparisons++;                  /* Need[i][j] <= Work[j] */
                if (Need[i][j] > Work[j]) {
                    can_run = 0;
                    if (fail_fast) break;
                }
            }
            if (can_run) {
                for (int j = 0; j < D; j++) Work[j] += Allocation[i][j];
                Finish[i] = 1;
                safe_seq[seq_len++] = i;
                progress = 1;
            }
        }
    }
    return seq_len == N;
}

static void run_case(const char *name, const int Maximum[N][D], const int Allocation[N][D], int fail_fast)
{
    int safe_seq[N];
    struct timespec t0, t1;

    clock_gettime(CLOCK_MONOTONIC, &t0);
    int ok = classic_banker_safety(Maximum, Allocation, safe_seq, fail_fast);
    clock_gettime(CLOCK_MONOTONIC, &t1);

    double us = (t1.tv_sec - t0.tv_sec) * 1e6 + (t1.tv_nsec - t0.tv_nsec) / 1e3;

    printf("== Classic Banker's Algorithm (%s) : %s ==\n", fail_fast ? "fail-fast" : "full-scan", name);
    if (ok) {
        printf("Safe sequence: ");
        for (int k = 0; k < N; k++) printf("P%d%s", safe_seq[k] + 1, k == N - 1 ? "\n" : ", ");
    } else {
        printf("System is UNSAFE (no complete safe sequence found)\n");
    }
    printf("Comparisons : %ld\n", g_comparisons);
    printf("Time        : %.3f microseconds\n\n", us);
}

int main(void)
{
    printf("---- fail-fast (realistic) variant ----\n");
    run_case("Best case (Table 2)", BEST_MAX, BEST_ALLOC, 1);
    run_case("Average case (Table 3)", AVG_MAX, AVG_ALLOC, 1);
    run_case("Worst case (Table 4)", WORST_MAX, WORST_ALLOC, 1);

    printf("---- full-scan (paper-convention) variant ----\n");
    run_case("Best case (Table 2)", BEST_MAX, BEST_ALLOC, 0);
    run_case("Average case (Table 3)", AVG_MAX, AVG_ALLOC, 0);
    run_case("Worst case (Table 4)", WORST_MAX, WORST_ALLOC, 0);
    return 0;
}
