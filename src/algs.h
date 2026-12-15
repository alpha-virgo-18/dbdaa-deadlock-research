/*
 * algs.h - algorithm registry used by every benchmark program
 */
#ifndef ALGS_H
#define ALGS_H
#include "bench_common.h"

enum {
    A_CLASSIC_FF = 0,   /* Tier 1: Classic Banker's, textbook loop, stop at first failing resource */
    A_CLASSIC_PAPER,    /* Classic Banker's as counted in the paper: restart + full scan          */
    A_DBDAA_MERGE,      /* Tier 2: DBDAA, faithful check, stable merge-sort SRQ (fairest version) */
    A_DBDAA_INS,        /* DBDAA, faithful check, insertion-sort SRQ (as our original code)       */
    A_TIER3,            /* Tier 3: DBDAA-WQ = SRQ (linear radix) + resource wait queues, cycle wake */
    A_DBDAA_NOSORT,     /* ablation: DBDAA with the SRQ sort removed, still cyclic re-scan        */
    A_TIER3_SIMPLE,     /* ablation: DBDAA-WQ with a plain componentwise check                    */
    A_WQ_ARRIVAL,       /* ablation: wait queues only, arrival order (no SRQ at all)              */
    A_DBDAA_RADIX,      /* ablation: DBDAA with only the sort replaced by radix (cyclic re-scan)  */
    A_WQ_EAGER,         /* ablation: wait queues tested after every release (first design)        */
    A_NALGS
};

static const char *ALG_NAME[A_NALGS] = {"classic_ff", "classic_paper", "dbdaa", "dbdaa_ins",
                                        "dbdaa_wq", "abl_dbdaa_nosort", "abl_wq_simplecheck",
                                        "abl_wq_arrival", "abl_dbdaa_radix", "abl_wq_eager"};

static long long run_fast(int alg, const dl_instance *in, int *ws, int *seq, int *aux)
{
    int len = 0, plen = 0, r = 0;
    switch (alg) {
    case A_CLASSIC_FF:    r = dl_classic_fast(in, ws, 0, 1, NULL, seq, &len); break;
    case A_CLASSIC_PAPER: r = dl_classic_fast(in, ws, 1, 0, NULL, seq, &len); break;
    case A_DBDAA_MERGE:   r = dl_dbdaa_fast(in, ws, DL_SORT_MERGE, 0, NULL, seq, &len, aux, &plen); break;
    case A_DBDAA_INS:     r = dl_dbdaa_fast(in, ws, DL_SORT_INSERTION, 0, NULL, seq, &len, aux, &plen); break;
    case A_DBDAA_NOSORT:  r = dl_dbdaa_fast(in, ws, DL_SORT_NONE, 0, NULL, seq, &len, aux, &plen); break;
    case A_TIER3:         r = dl_tier3_fast(in, ws, DL_ORDER_SRQ, DL_CHECK_DBDAA, DL_WAKE_CYCLE, NULL, seq, &len, aux, aux + in->n, &plen); break;
    case A_TIER3_SIMPLE:  r = dl_tier3_fast(in, ws, DL_ORDER_SRQ, DL_CHECK_SIMPLE, DL_WAKE_CYCLE, NULL, seq, &len, aux, aux + in->n, &plen); break;
    case A_WQ_ARRIVAL:    r = dl_tier3_fast(in, ws, DL_ORDER_ARRIVAL, DL_CHECK_DBDAA, DL_WAKE_CYCLE, NULL, seq, &len, aux, aux + in->n, &plen); break;
    case A_DBDAA_RADIX:   r = dl_dbdaa_fast(in, ws, DL_SORT_RADIX, 0, NULL, seq, &len, aux, &plen); break;
    case A_WQ_EAGER:      r = dl_tier3_fast(in, ws, DL_ORDER_SRQ, DL_CHECK_DBDAA, DL_WAKE_EAGER, NULL, seq, &len, aux, aux + in->n, &plen); break;
    default: break;
    }
    return r + len + (len ? seq[len - 1] : 0);
}

/* aux must hold 2n ints. Returns verdict (1 safe / 0 unsafe). */
static int run_cnt(int alg, const dl_instance *in, int *ws, int *seq, int *len, int *aux, int *plen, dl_stats *st)
{
    *plen = 0;
    switch (alg) {
    case A_CLASSIC_FF:    return dl_classic_cnt(in, ws, 0, 1, st, seq, len);
    case A_CLASSIC_PAPER: return dl_classic_cnt(in, ws, 1, 0, st, seq, len);
    case A_DBDAA_MERGE:   return dl_dbdaa_cnt(in, ws, DL_SORT_MERGE, 0, st, seq, len, aux, plen);
    case A_DBDAA_INS:     return dl_dbdaa_cnt(in, ws, DL_SORT_INSERTION, 0, st, seq, len, aux, plen);
    case A_DBDAA_NOSORT:  return dl_dbdaa_cnt(in, ws, DL_SORT_NONE, 0, st, seq, len, aux, plen);
    case A_TIER3:         return dl_tier3_cnt(in, ws, DL_ORDER_SRQ, DL_CHECK_DBDAA, DL_WAKE_CYCLE, st, seq, len, aux, aux + in->n, plen);
    case A_TIER3_SIMPLE:  return dl_tier3_cnt(in, ws, DL_ORDER_SRQ, DL_CHECK_SIMPLE, DL_WAKE_CYCLE, st, seq, len, aux, aux + in->n, plen);
    case A_WQ_ARRIVAL:    return dl_tier3_cnt(in, ws, DL_ORDER_ARRIVAL, DL_CHECK_DBDAA, DL_WAKE_CYCLE, st, seq, len, aux, aux + in->n, plen);
    case A_DBDAA_RADIX:   return dl_dbdaa_cnt(in, ws, DL_SORT_RADIX, 0, st, seq, len, aux, plen);
    case A_WQ_EAGER:      return dl_tier3_cnt(in, ws, DL_ORDER_SRQ, DL_CHECK_DBDAA, DL_WAKE_EAGER, st, seq, len, aux, aux + in->n, plen);
    default: return -1;
    }
}

static long long total_ops(const dl_stats *s)
{
    return s->decision_cmp + s->scan_cmp + s->sort_cmp + s->struct_cmp + s->aux_ops;
}
#endif
