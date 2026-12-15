/*
 * datasets.h
 *
 * Reproduces the exact benchmark datasets published in:
 *   Zohora, M.F., Farhin, F., Kaiser, M.S. "DBDAA: A real-time approach to
 *   Dynamic Banker's Deadlock Avoidance Algorithm with optimized time
 *   complexity." PLOS ONE 19(9): e0310807 (2024).
 *
 * Three scenarios, each: 10 processes, 5 resource types.
 * Total system resources for every scenario: R1=20, R2=25, R3=30, R4=35, R5=30
 */

#ifndef DATASETS_H
#define DATASETS_H

#define N 10   /* number of processes   */
#define D 5    /* number of resource types */

static const int TOTAL_RESOURCE[D] = {20, 25, 30, 35, 30};

/* ---------------- Case 1: BEST CASE (paper's Table 2) ---------------- */
static const int BEST_MAX[N][D] = {
    { 8,  4, 11, 11,  5},  /* P1  */
    { 5,  6,  4, 12,  7},  /* P2  */
    { 7, 15, 12, 10,  5},  /* P3  */
    { 7,  8,  5,  3,  5},  /* P4  */
    {14,  8,  7,  7,  4},  /* P5  */
    { 6, 18, 10, 14,  4},  /* P6  */
    { 5,  5,  4,  5,  5},  /* P7  */
    {12, 12, 15,  9, 20},  /* P8  */
    { 2,  5,  4, 10,  5},  /* P9  */
    { 2,  3,  3,  3,  3},  /* P10 */
};
static const int BEST_ALLOC[N][D] = {
    {4, 2, 3, 4, 2},
    {0, 3, 2, 5, 3},
    {2, 1, 2, 1, 3},
    {1, 5, 3, 2, 2},
    {3, 1, 1, 3, 1},
    {1, 2, 0, 2, 0},
    {3, 2, 1, 3, 4},
    {2, 0, 2, 4, 2},
    {0, 2, 3, 5, 3},
    {0, 2, 3, 2, 2},
};

/* ---------------- Case 2: AVERAGE CASE (paper's Table 3) ---------------- */
static const int AVG_MAX[N][D] = {
    { 9, 10,  8, 12, 10},
    {10, 13, 12, 14, 14},
    {12,  9, 10,  9,  8},
    { 3,  3,  4,  4,  5},
    { 5,  7,  5,  7,  9},
    { 6,  4,  5,  6,  2},
    {16, 14, 13, 17, 14},
    {13, 12, 16, 20, 20},
    {12, 14, 14, 13, 16},
    {15, 22, 14, 15, 20},
};
static const int AVG_ALLOC[N][D] = {
    {2, 4, 2, 2, 2},
    {1, 3, 3, 3, 4},
    {3, 1, 2, 2, 2},
    {1, 1, 1, 1, 0},
    {1, 2, 3, 4, 3},
    {2, 1, 1, 1, 1},
    {1, 2, 4, 5, 4},
    {3, 0, 3, 3, 5},
    {2, 2, 4, 4, 3},
    {0, 4, 4, 2, 0},
};

/* ---------------- Case 3: WORST CASE (paper's Table 4) ---------------- */
static const int WORST_MAX[N][D] = {
    {15, 16, 17, 19, 18},
    { 8,  6,  8, 11, 10},
    { 5,  5,  5,  8,  5},
    { 9,  8, 14, 18, 15},
    {16, 19, 22, 30, 24},
    {15, 18, 23, 25, 26},
    { 6,  7, 10, 12, 11},
    {19, 20, 27, 28, 26},
    {10, 12, 13, 16, 17},
    {17, 17, 19, 26, 22},
};
static const int WORST_ALLOC[N][D] = {
    {5, 4, 2, 2, 4},
    {2, 2, 3, 4, 2},
    {4, 3, 2, 4, 3},
    {1, 1, 1, 3, 2},
    {0, 2, 2, 4, 0},
    {0, 2, 3, 2, 4},
    {1, 1, 1, 3, 3},
    {2, 3, 4, 3, 2},
    {1, 4, 3, 0, 3},
    {2, 1, 2, 2, 2},
};

#endif
