/* report.c: the time-window report. Reads the store only through store.h:
 * store_between hands us the records in the window, already in time order,
 * so there is nothing to sort.
 *
 * Skeleton by Claude (the ctx struct, the signatures, the steps); the
 * bodies were mine. The first design (walk every record, keep the ones in
 * the window, insertion-sort them) was Claude's. On 12-04 report_collect
 * moved to store_between (Claude's starter code, my choices in the blanks);
 * Claude then wrote print_one and the report_print that prints as it reads,
 * and made report_collect return the whole count. */

#include "report.h"
#include "clock.h"      /* clock_format, CLOCK_BUF_SIZE */
#include "fsm.h"        /* fsm_state_name */

/* what store_between passes through to keep */
typedef struct {
    time_t   t0, t1;    /* the window */
    record_t *out;      /* where kept records go */
    int      max;       /* room in out */
    int      n;         /* how many kept so far */
} window_t;

/* copies r into the window's array if there is still room; counts it either
   way, so the caller can tell if some didn't fit */
static void keep(const record_t *r, void *ctx) {
    window_t *w = ctx;
    if (w->n < w->max) {
        w->out[w->n] = *r;
    }
    w->n++;
}

int report_collect(const store_t *s, time_t t0, time_t t1, record_t *out, int max) {
    if ((s == NULL || out == NULL) || (t0 > t1)) {
        return -1;
    }

    window_t w = { t0, t1, out, max, 0 };
    store_between(s, t0, t1, keep, &w);   /* already in time order: no sort */

    return w.n;
}

/* what report_print passes through to print_one */
typedef struct {
    FILE *out;
    int   n;            /* lines printed so far */
} print_ctx_t;

/* prints one report line */
static void print_one(const record_t *r, void *ctx) {
    print_ctx_t *pc = ctx;
    char when[CLOCK_BUF_SIZE];
    clock_format(r->reading.timestamp, when, sizeof when);
    fprintf(pc->out, "%s  %-10s  %5.1f C  %5.1f %%RH\n", when,
            fsm_state_name(r->state), r->reading.temp_c, r->reading.rh_pct);
    pc->n++;
}

int report_print(const store_t *s, time_t t0, time_t t1, FILE *out) {
    if (s == NULL || out == NULL) {
        return -1;
    }

    if (t0 > t1) {
        fprintf(out, "report: t0 is after t1, nothing to report\n");

        return 0;
    }

    /* print each record as store_between hands it over: no array, so a
       window of any size works (the store can grow past REPORT_MAX) */
    print_ctx_t pc = { out, 0 };
    store_between(s, t0, t1, print_one, &pc);

    if (pc.n == 0) {
        fprintf(out, "report: no readings in the window\n");
        return 0;
    }

    return pc.n;
}
