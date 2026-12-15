/*
 * wasm_api.c - WebAssembly build of the shared core, for the web demo.
 *
 * The demo runs EXACTLY the algorithm code that produced the benchmark
 * numbers: dl_core.c is included unchanged, three times
 *   _cnt  operation counters on      (comparison counts)
 *   _fast counters off               (browser timing)
 *   _trc  counters + event trace     (step-through playback)
 * The generators are the same logic as src/bench_common.h, with static
 * buffers instead of malloc (freestanding WebAssembly has no libc).
 *
 * build: python -m ziglang cc -target wasm32-freestanding -O2 -nostdlib
 *        -Wl,--no-entry -o web/dl_core.wasm src/wasm_api.c
 */
#define WMAXN 6400
#define WMAXD 16
#define WMAXEV 400000

/* freestanding helpers the optimizer may call */
void *memset(void *d, int c, unsigned long n)
{
    volatile unsigned char *p = d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}
void *memcpy(void *d, const void *s, unsigned long n)
{
    volatile unsigned char *p = d;
    const unsigned char *q = s;
    while (n--) *p++ = *q++;
    return d;
}

static int ev_buf[WMAXEV * 3];
static int ev_n, ev_over;
static void dl_trace_event(int ev, int a, int b)
{
    if (ev_n < WMAXEV) { ev_buf[3 * ev_n] = ev; ev_buf[3 * ev_n + 1] = a; ev_buf[3 * ev_n + 2] = b; ev_n++; }
    else ev_over = 1;
}

#define DL_COUNT 1
#define DL_SUFFIX _cnt
#include "dl_core.c"
#undef DL_COUNT
#undef DL_SUFFIX
#define DL_COUNT 0
#define DL_SUFFIX _fast
#include "dl_core.c"
#undef DL_COUNT
#undef DL_SUFFIX
#define DL_COUNT 1
#define DL_TRACE 1
#define DL_SUFFIX _trc
#include "dl_core.c"
#undef DL_COUNT
#undef DL_TRACE
#undef DL_SUFFIX

#define EXPORT(name) __attribute__((export_name(#name)))

static int B_need[WMAXN * WMAXD], B_alloc[WMAXN * WMAXD], B_avail[WMAXD];
static int B_ws[(WMAXD + 8) * WMAXN + 6 * WMAXD + 272];
static int B_seq[WMAXN], B_aux[2 * WMAXN], B_W[(WMAXN + 1) * WMAXD], B_pi[WMAXN];
static dl_stats B_st;
static int B_len, B_plen;

EXPORT(p_need) int *p_need(void) { return B_need; }
EXPORT(p_alloc) int *p_alloc(void) { return B_alloc; }
EXPORT(p_avail) int *p_avail(void) { return B_avail; }
EXPORT(p_seq) int *p_seq(void) { return B_seq; }
EXPORT(p_aux) int *p_aux(void) { return B_aux; }
EXPORT(p_ev) int *p_ev(void) { return ev_buf; }
EXPORT(seq_len) int seq_len(void) { return B_len; }
EXPORT(pus_len) int pus_len(void) { return B_plen; }
EXPORT(ev_count) int ev_count(void) { return ev_n; }
EXPORT(ev_overflow) int ev_overflow(void) { return ev_over; }
EXPORT(max_n) int max_n(void) { return WMAXN; }
EXPORT(max_d) int max_d(void) { return WMAXD; }
EXPORT(stat) double stat(int k)
{
    const long long v[8] = {B_st.decision_cmp, B_st.scan_cmp, B_st.sort_cmp, B_st.struct_cmp,
                            B_st.checks, B_st.cycles, B_st.wakeups, B_st.aux_ops};
    return (k >= 0 && k < 8) ? (double)v[k] : -1;
}

/* alg: 0 Classic (textbook, fail-fast), 1 DBDAA (faithful, merge-sort SRQ,
 *      our no-progress exit), 2 DBDAA-WQ (ours)
 * mode: 0 counted, 1 fast (timing), 2 counted + trace
 * returns 1 SAFE, 0 UNSAFE */
EXPORT(run) int run(int alg, int n, int d, int mode)
{
    dl_instance in = {n, d, B_need, B_alloc, B_avail};
    int r = 0;
    B_plen = 0;
    ev_n = 0;
    ev_over = 0;
    if (mode == 0) {
        if (alg == 0) r = dl_classic_cnt(&in, B_ws, 0, 1, &B_st, B_seq, &B_len);
        else if (alg == 1) r = dl_dbdaa_cnt(&in, B_ws, DL_SORT_MERGE, 0, &B_st, B_seq, &B_len, B_aux, &B_plen);
        else r = dl_tier3_cnt(&in, B_ws, DL_ORDER_SRQ, DL_CHECK_DBDAA, DL_WAKE_CYCLE, &B_st, B_seq, &B_len, B_aux, B_aux + n, &B_plen);
    } else if (mode == 1) {
        if (alg == 0) r = dl_classic_fast(&in, B_ws, 0, 1, 0, B_seq, &B_len);
        else if (alg == 1) r = dl_dbdaa_fast(&in, B_ws, DL_SORT_MERGE, 0, 0, B_seq, &B_len, B_aux, &B_plen);
        else r = dl_tier3_fast(&in, B_ws, DL_ORDER_SRQ, DL_CHECK_DBDAA, DL_WAKE_CYCLE, 0, B_seq, &B_len, B_aux, B_aux + n, &B_plen);
    } else {
        if (alg == 0) r = dl_classic_trc(&in, B_ws, 0, 1, &B_st, B_seq, &B_len);
        else if (alg == 1) r = dl_dbdaa_trc(&in, B_ws, DL_SORT_MERGE, 0, &B_st, B_seq, &B_len, B_aux, &B_plen);
        else r = dl_tier3_trc(&in, B_ws, DL_ORDER_SRQ, DL_CHECK_DBDAA, DL_WAKE_CYCLE, &B_st, B_seq, &B_len, B_aux, B_aux + n, &B_plen);
    }
    return r;
}

/* run the timing build `reps` times (the page times this call) */
EXPORT(bench) int bench(int alg, int n, int d, int reps)
{
    int s = 0;
    for (int k = 0; k < reps; k++) s += run(alg, n, d, 1) + B_len;
    return s;
}

EXPORT(validate) int validate(int n, int d)
{
    dl_instance in = {n, d, B_need, B_alloc, B_avail};
    return dl_validate_cnt(&in, B_seq, B_len, B_ws);
}

/* ---------------- generators: same logic as src/bench_common.h ---------------- */
static unsigned long long g_s;
static unsigned long long rng_next(void)
{
    unsigned long long z = (g_s += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
static int rng_int(int lo, int hi)
{
    if (hi <= lo) return lo;
    return lo + (int)(rng_next() % (unsigned long long)(hi - lo + 1));
}
static void rng_perm(int *p, int n)
{
    for (int i = 0; i < n; i++) p[i] = i;
    for (int i = n - 1; i > 0; i--) { int j = rng_int(0, i); int t = p[i]; p[i] = p[j]; p[j] = t; }
}
static void zero(int n, int d)
{
    for (int i = 0; i < n * d; i++) B_need[i] = B_alloc[i] = 0;
    for (int j = 0; j < d; j++) B_avail[j] = 0;
}

EXPORT(gen_dependency) void gen_dependency(int n, int d, double c, double seed)
{
    g_s = (unsigned long long)seed;
    zero(n, d);
    rng_perm(B_pi, n);
    for (int i = 0; i < n; i++) {
        int any = 0;
        for (int j = 0; j < d; j++) { B_alloc[i * d + j] = rng_int(0, 9); any |= B_alloc[i * d + j]; }
        if (!any) B_alloc[i * d + rng_int(0, d - 1)] = rng_int(1, 9);
    }
    for (int j = 0; j < d; j++) B_avail[j] = rng_int(0, 9);
    for (int j = 0; j < d; j++) B_W[j] = B_avail[j];
    for (int k = 1; k <= n; k++)
        for (int j = 0; j < d; j++) B_W[k * d + j] = B_W[(k - 1) * d + j] + B_alloc[B_pi[k - 1] * d + j];
    for (int k = 0; k < n; k++) {
        int p = B_pi[k];
        int rr = (int)(c * k);
        if (rr > k) rr = k;
        for (int j = 0; j < d; j++) B_need[p * d + j] = rng_int(0, B_W[rr * d + j]);
        if (rr >= 1) {
            int q = B_pi[rr - 1], js = -1, cnt = 0;
            for (int j = 0; j < d; j++)
                if (B_alloc[q * d + j] >= 1 && rng_int(0, cnt++) == 0) js = j;
            B_need[p * d + js] = B_W[(rr - 1) * d + js] + rng_int(1, B_alloc[q * d + js]);
        }
    }
}

EXPORT(gen_adversarial) void gen_adversarial(int n, int d, double seed)
{
    g_s = (unsigned long long)seed;
    zero(n, d);
    rng_perm(B_pi, n);
    const int BIG = 2 * n + 20;
    B_avail[0] = 0;
    if (d > 1) B_avail[1] = BIG;
    for (int j = 2; j < d; j++) B_avail[j] = 5;
    for (int k = 0; k < n; k++) {
        int p = B_pi[k];
        B_alloc[p * d + 0] = 1;
        B_need[p * d + 0] = k;
        if (d > 1) B_need[p * d + 1] = BIG - 1 - k;
        for (int j = 2; j < d; j++) B_need[p * d + j] = rng_int(0, 5);
    }
}

EXPORT(gen_unsafe) void gen_unsafe(int n, int d, double c, int s, double seed)
{
    gen_dependency(n, d, c, seed);
    if (s < 2) s = 2;
    if (s > n) s = n;
    int Wx[WMAXD];
    for (int j = 0; j < d; j++) Wx[j] = B_avail[j];
    for (int k = 0; k < n - s; k++)
        for (int j = 0; j < d; j++) Wx[j] += B_alloc[B_pi[k] * d + j];
    for (int k = n - s; k < n; k++) {
        int p = B_pi[k], js = -1;
        int other = B_pi[k == n - 1 ? n - s : k + 1];
        for (int j = 0; j < d && js < 0; j++) if (B_alloc[other * d + j] >= 1) js = j;
        B_need[p * d + js] = Wx[js] + 1;
    }
}
