/*
 * benchmark_scale.c
 * Name   : Huzaifa
 * Project: OS Research Project - Deadlock Avoidance
 *
 * Extends the paper's fixed n=10 evaluation to larger, randomly generated
 * systems (n = 10, 25, 50, 100, 200, 400 processes; d = 5 resource types,
 * same as the paper) to see how Classic Banker's and DBDAA scale with n.
 * The paper itself only evaluates a single fixed-size system, so this is
 * new evidence, not a reproduction of anything in the paper.
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define D 5
#define TRIALS 5

static int *g_sort_max_need_ptr;
static int cmp_by_max_need(const void *a, const void *b) {
    int ia = *(const int *)a, ib = *(const int *)b;
    return g_sort_max_need_ptr[ia] - g_sort_max_need_ptr[ib];
}

typedef struct { int *Need; int Max_Need; } ProcInfo;

static long g_cmp;

/* ---- generation: build a random, guaranteed-feasible system ---- */
static void generate(int n, int **Maximum, int **Allocation, int Resource[D], unsigned seed)
{
    srand(seed);
    int colsum[D] = {0};
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < D; j++) {
            Allocation[i][j] = rand() % 10;              /* 0..9 held      */
            Maximum[i][j] = Allocation[i][j] + rand() % 15; /* up to 14 more need */
            colsum[j] += Allocation[i][j];
        }
    }
    for (int j = 0; j < D; j++)
        Resource[j] = colsum[j] + (n * 8) + 20;          /* generous headroom -> feasible */
}

/* ---- Classic Banker's, full-scan convention, generalized to size n ---- */
static int classic_banker(int n, int **Maximum, int **Allocation, const int Resource[D])
{
    int **Need = malloc(n * sizeof(int *));
    int Work[D];
    int *Finish = calloc(n, sizeof(int));
    for (int i = 0; i < n; i++) Need[i] = malloc(D * sizeof(int));

    for (int j = 0; j < D; j++) {
        int s = 0;
        for (int i = 0; i < n; i++) s += Allocation[i][j];
        Work[j] = Resource[j] - s;
    }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < D; j++)
            Need[i][j] = Maximum[i][j] - Allocation[i][j];

    g_cmp = 0;
    int done = 0, progress = 1;
    while (progress && done < n) {
        progress = 0;
        for (int i = 0; i < n; i++) {
            if (Finish[i]) continue;
            int can_run = 1;
            for (int j = 0; j < D; j++) {
                g_cmp++;
                if (Need[i][j] > Work[j]) can_run = 0;    /* full-scan: no early break */
            }
            if (can_run) {
                for (int j = 0; j < D; j++) Work[j] += Allocation[i][j];
                Finish[i] = 1; done++; progress = 1;
            }
        }
    }
    for (int i = 0; i < n; i++) free(Need[i]);
    free(Need); free(Finish);
    return done == n;
}

/* ---- DBDAA, generalized to size n (same logic as dbdaa.c) ---- */
static int dbdaa_check_one(const int Need_i[D], const int Available[D])
{
    int marked[D] = {0};
    int k = 1;
    while (1) {
        if (k <= D / 2) {
            int maxneed = -1, L1 = -1, mina = -1, L2 = -1;
            for (int j = 0; j < D; j++) {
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
            for (int j = 0; j < D; j++) if (!marked[j]) { L3 = j; break; }
            if (L3 == -1) return 1;
            g_cmp++;
            if (Need_i[L3] > Available[L3]) return 0;
            return 1;
        }
    }
}

static int dbdaa(int n, int **Maximum, int **Allocation, const int Resource[D])
{
    int **Need = malloc(n * sizeof(int *));
    int *Max_Need = malloc(n * sizeof(int));
    int Available[D];

    for (int j = 0; j < D; j++) {
        int s = 0;
        for (int i = 0; i < n; i++) s += Allocation[i][j];
        Available[j] = Resource[j] - s;
    }
    for (int i = 0; i < n; i++) {
        Need[i] = malloc(D * sizeof(int));
        int mx = -1;
        for (int j = 0; j < D; j++) {
            Need[i][j] = Maximum[i][j] - Allocation[i][j];
            if (Need[i][j] > mx) mx = Need[i][j];
        }
        Max_Need[i] = mx;
    }

    int *srq = malloc(n * sizeof(int));
    for (int i = 0; i < n; i++) srq[i] = i;
    g_sort_max_need_ptr = Max_Need;
    qsort(srq, n, sizeof(int), cmp_by_max_need);

    g_cmp = 0;
    int *queue = malloc(n * sizeof(int));
    int *next_queue = malloc(n * sizeof(int));
    int qlen = n;
    for (int i = 0; i < n; i++) queue[i] = srq[i];

    int done = 0, safety_cap = n + 5; /* avoid infinite loop if truly unsafe */
    while (qlen > 0 && safety_cap-- > 0) {
        int next_len = 0, progressed = 0;
        for (int q = 0; q < qlen; q++) {
            int i = queue[q];
            if (dbdaa_check_one(Need[i], Available)) {
                for (int j = 0; j < D; j++) Available[j] += Allocation[i][j];
                done++; progressed = 1;
            } else {
                next_queue[next_len++] = i;
            }
        }
        if (!progressed) break;
        for (int i = 0; i < next_len; i++) queue[i] = next_queue[i];
        qlen = next_len;
    }

    for (int i = 0; i < n; i++) free(Need[i]);
    free(Need); free(Max_Need); free(srq); free(queue); free(next_queue);
    return done == n;
}

int main(void)
{
    int sizes[] = {10, 25, 50, 100, 200, 400};
    int nsizes = sizeof(sizes) / sizeof(sizes[0]);

    printf("%6s | %10s %10s %12s | %10s %10s %12s\n",
           "n", "Bnkr_cmp", "Bnkr_us", "Bnkr_ok", "DBDAA_cmp", "DBDAA_us", "DBDAA_ok");

    for (int s = 0; s < nsizes; s++) {
        int n = sizes[s];
        long cmp_b_total = 0, cmp_d_total = 0;
        double us_b_total = 0, us_d_total = 0;
        int ok_b = 1, ok_d = 1;

        for (int t = 0; t < TRIALS; t++) {
            int **Maximum = malloc(n * sizeof(int *));
            int **Allocation = malloc(n * sizeof(int *));
            for (int i = 0; i < n; i++) {
                Maximum[i] = malloc(D * sizeof(int));
                Allocation[i] = malloc(D * sizeof(int));
            }
            int Resource[D];
            generate(n, Maximum, Allocation, Resource, 1000 * n + t);

            struct timespec t0, t1;
            clock_gettime(CLOCK_MONOTONIC, &t0);
            int okb = classic_banker(n, Maximum, Allocation, Resource);
            clock_gettime(CLOCK_MONOTONIC, &t1);
            double usb = (t1.tv_sec - t0.tv_sec) * 1e6 + (t1.tv_nsec - t0.tv_nsec) / 1e3;
            long cb = g_cmp;

            clock_gettime(CLOCK_MONOTONIC, &t0);
            int okd = dbdaa(n, Maximum, Allocation, Resource);
            clock_gettime(CLOCK_MONOTONIC, &t1);
            double usd = (t1.tv_sec - t0.tv_sec) * 1e6 + (t1.tv_nsec - t0.tv_nsec) / 1e3;
            long cd = g_cmp;

            cmp_b_total += cb; us_b_total += usb; ok_b &= okb;
            cmp_d_total += cd; us_d_total += usd; ok_d &= okd;

            for (int i = 0; i < n; i++) { free(Maximum[i]); free(Allocation[i]); }
            free(Maximum); free(Allocation);
        }

        printf("%6d | %10ld %10.2f %12s | %10ld %10.2f %12s\n",
               n,
               cmp_b_total / TRIALS, us_b_total / TRIALS, ok_b ? "safe" : "UNSAFE",
               cmp_d_total / TRIALS, us_d_total / TRIALS, ok_d ? "safe" : "UNSAFE");
    }
    return 0;
}
